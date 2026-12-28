/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <filesystem>
#include <string>

#include "EncryptedDatabase.h"
#include "KeyStore.h"

/*!
 * \file Vault.h
 * \brief Locks and unlocks a protected database: ties a EncryptedDatabase (the encrypted SQLite file) to
 * KeyStore (the file with the double wrapped key). No GUI - the dialogs only call this class.
 *
 *     Vault vault(db, "Stock.db", Vault::keyFileFor("Stock.db"));
 *     switch (vault.state()) {
 *       case Vault::State::NeedsSetup: vault.setup(adminPassword, recoveryKey); break; // show recoveryKey ONCE
 *       case Vault::State::Locked:     vault.unlock(adminPassword); break;
 *       ...
 *     }
 *     ... db can be used while state() == Unlocked ...
 *     vault.lock();
 *
 * The DEK exists in memory only for the time of one call (sodium_malloc'd, wiped); while unlocked
 * only the SQLite connection holds the key, so every sensitive action (change password, new recovery
 * key, key rotation) asks for the admin password again. Secrets passed in are UTF-8 (normalised with
 * KeyStore::normalizePassword() by the caller); wipe them afterwards with KeyStore::wipe().
 *
 * A plain (not encrypted) database is encrypted in place by setup() - its
 * data is kept.
 *
 * Accounts (an environment, see KeyStore.h): each account can have its own slot, so the database
 * opens with the account's password (unlockAccount()) and nobody needs the admin password to work.
 * Adding or replacing a slot needs the DEK, so it is authorised by a Credential - the admin
 * password or the password of an account that has a slot; removing a slot needs no secret. Which
 * account may manage which is decided by the caller (Users / Environment), not here.
 */
class Vault {
public:
	/*! \brief What the vault needs next. */
	enum class State {
		NeedsSetup,      /*!< no key file: setup() creates it (and the database, or encrypts an existing plain one) */
		Locked,          /*!< key file present, database closed: unlock() / recover() */
		Unlocked,        /*!< the database is open */
		KeystoreMissing  /*!< an encrypted database without its key file: nothing can open it */
	};

	/*! \brief Result of an operation. */
	enum class Status {
		Ok,            /*!< done */
		WrongSecret,   /*!< wrong admin password / recovery key */
		WeakPassword,  /*!< the new password is too short or too simple */
		BadInput,      /*!< empty secret, malformed recovery key */
		WrongState,    /*!< not allowed in the current state (e.g. changing the password while locked) */
		WrongFormat,   /*!< the password is right but the database did not open in the format of the settings: ask the operator, then repeat with tryAllFormats */
		KeyMismatch,   /*!< the key file and the database do not belong together (one was replaced or restored alone) */
		Corrupt,       /*!< the key file is damaged */
		IoError,       /*!< a file could not be read or written */
		Failed         /*!< any other failure (see the log) */
	};

	/*! \brief A secret that opens the key file: the admin password, or the password of an account. */
	struct Credential {
		std::string account; /*!< "" = admin password; otherwise the account name */
		std::string secret;  /*!< the password (UTF-8, normalised); the caller wipes it */
		/*! \brief The admin password. */
		static Credential admin(std::string password) { return { {}, std::move(password) }; }
		/*! \brief The password of an account. */
		static Credential of(std::string account, std::string password) { return { std::move(account), std::move(password) }; }
	};

	/*! \brief store is opened / closed by the vault; dbFile and keyFile are the two files. */
	Vault(EncryptedDatabase& store, std::filesystem::path dbFile, std::filesystem::path keyFile);
	/*! \brief The key file that belongs to a database file: "Stock.db" -> "Stock.db.keys". */
	static std::filesystem::path keyFileFor(const std::filesystem::path& dbFile);

	/*! \brief The current state. */
	State state() const;
	/*! \brief true if the database file exists and is not encrypted yet (a plain database to protect). */
	bool hasPlainEncryptedDatabase() const;

	/*! \brief First-time setup: key file, recovery key (returned - show it once), database created or encrypted; leaves the vault unlocked. */
	Status setup(const std::string& adminPassword, std::string& recoveryKey);
	/*!
	 * \brief Opens the database with the admin password, in the format of setCipher(). If the password is right but the file
	 * does not open in that format the result is Status::WrongFormat; with tryAllFormats = true (after asking the operator)
	 * every format is tried and the one that matches is converted to the wanted one (KeyMismatch if none does).
	 */
	Status unlock(const std::string& adminPassword, bool tryAllFormats = false);
	/*!
	 * \brief Opens the database with the password of an account that has a slot. A wrong password and an
	 * account without a slot both give Status::WrongSecret.
	 */
	Status unlockAccount(const std::string& account, const std::string& password, bool tryAllFormats = false);
	/*! \brief true if the credential opens the key file; nothing changes (the lock screen of an open database). */
	bool checkCredential(const Credential& credential);
	/*!
	 * \brief Gives account a slot opened by newPassword (replacing its slot if it has one). auth is the admin
	 * password or the password of an account with a slot (e.g. the account itself changing its password).
	 * The vault must be unlocked; newPassword must not be empty (the length rules are the caller's).
	 */
	Status setAccountPassword(const Credential& auth, const std::string& account, const std::string& newPassword);
	/*! \brief Removes the slot of account: its password no longer opens the database. Needs Unlocked. BadInput if it had none. */
	Status removeAccount(const std::string& account);
	/*! \brief true if account has a slot. */
	bool hasAccount(const std::string& account) const { return keys_.hasAccount(account); }
	/*! \brief Number of account slots. */
	size_t accountCount() const { return keys_.accountCount(); }
	/*!
	 * \brief Forgotten password: opens with the recovery key, sets newAdminPassword and a new recovery
	 * key (newRecoveryKey - show it once; the old one has been typed on this PC).
	 */
	Status recover(const std::string& recoveryKey, const std::string& newAdminPassword, std::string& newRecoveryKey,
		bool tryAllFormats = false);
	/*! \brief Changes the admin password (the database is not touched; the recovery key stays valid). Needs the current password. */
	Status changeAdminPassword(const std::string& currentPassword, const std::string& newPassword);
	/*! \brief Replaces the recovery key (returned - show it once). Needs the admin password. */
	Status replaceRecoveryKey(const std::string& adminPassword, std::string& newRecoveryKey);
	/*!
	 * \brief "Rotate encryption key": a new DEK re-encrypts every page of the database, and a new
	 * recovery key is made (returned). The admin password stays. Copies of the files taken before stay
	 * readable with the old secrets; everything written from now on needs the new key. Needs the
	 * admin password; the vault must be unlocked. The account slots are removed (their passwords are not
	 * known): every account then needs a new password (setAccountPassword with the admin password).
	 */
	Status rotateKey(const std::string& adminPassword, std::string& newRecoveryKey);
	/*!
	 * \brief The database key as the 64 hex characters that are the passphrase of encryptions.db (SQLCipher 4 format),
	 * for opening a copy with another tool (DB Browser for SQLite). Needs the admin password EVERY time, whether
	 * the vault is locked or already unlocked. The caller wipes keyText (KeyStore::wipe) after showing it.
	 */
	Status revealKey(const std::string& adminPassword, std::string& keyText);
	/*!
	 * \brief The format the database is written in (kept in the settings by the window). A database in another
	 * format is converted to this one when the operator agrees to look for it (unlock with tryAllFormats). Takes effect at the next unlock / setup.
	 */
	void setCipher(EncryptedDatabase::Cipher cipher) { cipher_ = cipher; }
	/*! \brief The format wanted. */
	EncryptedDatabase::Cipher cipher() const { return cipher_; }
	/*!
	 * \brief false: an unlock with tryAllFormats opens a file found in another format as it is, without
	 * converting it to cipher() (an environment opened from any PC keeps its format). Default true.
	 */
	void setConvertFormat(bool convert) { convert_ = convert; }
	/*! \brief Converts the open database to another format now (re-encrypts every page). Needs the admin password and Unlocked. */
	Status changeCipher(const std::string& adminPassword, EncryptedDatabase::Cipher newCipher);
	/*! \brief Closes the database; the key is gone from memory. */
	void lock();

	/*!
	 * \brief A recovery key made by the vault on its own (after an interrupted key rotation was
	 * completed) that the user has not seen yet; empty if none. Taking it clears it.
	 */
	std::string takeRecoveryKeyToShow();

	/*! \brief Argon2 cost of new admin / recovery slots - tests use the cheapest; default: moderate / interactive. */
	void setCosts(const KeyStore::KdfCost& admin, const KeyStore::KdfCost& recovery);
	/*! \brief The key file. */
	const std::filesystem::path& keyFile() const { return keys_.file(); }
	/*! \brief The database file. */
	const std::filesystem::path& dbFile() const { return dbFile_; }

private:
	/*! \brief Which secret openWith() / dekOf() use. */
	enum class Secret { Admin, Recovery, Account };
	KeyStore::Result unwrap(KeyStore::Store& keys, Secret kind, const std::string& account, const std::string& secret, KeyStore::SecureBytes& dek);
	Status openWith(Secret kind, const std::string& account, const std::string& secret, KeyStore::SecureBytes* dekOut, bool tryAllFormats);
	Status openEncryptedDatabase(const KeyStore::SecureBytes& dek, bool tryAllFormats);
	std::filesystem::path pendingFile() const;
	static Status map(KeyStore::Result r);

	EncryptedDatabase& store_;
	std::filesystem::path dbFile_;
	KeyStore::Store keys_;
	KeyStore::KdfCost adminCost_ = KeyStore::moderateCost();
	KeyStore::KdfCost recoveryCost_ = KeyStore::interactiveCost();
	EncryptedDatabase::Cipher cipher_ = EncryptedDatabase::Cipher::SqlCipher4;
	bool convert_ = true;
	std::string recoveryToShow_;
};
