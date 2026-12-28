/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

/*!
 * \file Vault.cpp
 * \brief Implementation of Vault.h.
 */

#include "Vault.h"
#include "EncryptedDatabase.h"
#include "Log.h"

#include <system_error>

using KeyStore::SecureBytes;

Vault::Vault(EncryptedDatabase& store, std::filesystem::path dbFile, std::filesystem::path keyFile)
	: store_(store), dbFile_(std::move(dbFile)), keys_(std::move(keyFile)) {}

std::filesystem::path Vault::keyFileFor(const std::filesystem::path& dbFile) {
	std::filesystem::path p = dbFile;
	p += ".keys";
	return p;
}

Vault::Status Vault::map(KeyStore::Result r) {
	switch (r) {
	case KeyStore::Result::Ok:          return Status::Ok;
	case KeyStore::Result::WrongSecret: return Status::WrongSecret;
	case KeyStore::Result::BadInput:    return Status::BadInput;
	case KeyStore::Result::Corrupt:     return Status::Corrupt;
	case KeyStore::Result::IoError:     return Status::IoError;
	case KeyStore::Result::NoKeystore:  return Status::WrongState;
	case KeyStore::Result::CryptoError: return Status::Failed;
	}
	return Status::Failed;
}

std::filesystem::path Vault::pendingFile() const {
	std::filesystem::path p = keys_.file();
	p += ".pending";
	return p;
}

void Vault::setCosts(const KeyStore::KdfCost& admin, const KeyStore::KdfCost& recovery) {
	adminCost_ = admin;
	recoveryCost_ = recovery;
	keys_.setAdminCost(admin);
	keys_.setRecoveryCost(recovery);
}

bool Vault::hasPlainEncryptedDatabase() const {
	std::error_code ec;
	return std::filesystem::exists(dbFile_, ec) && EncryptedDatabase::isPlainFile(dbFile_);
}

Vault::State Vault::state() const {
	if (store_.isOpen()) return State::Unlocked;
	if (keys_.exists()) return State::Locked;
	std::error_code ec;
	const bool dbExists = std::filesystem::exists(dbFile_, ec) && std::filesystem::file_size(dbFile_, ec) > 0;
	if (dbExists && !EncryptedDatabase::isPlainFile(dbFile_)) return State::KeystoreMissing;
	return State::NeedsSetup;
}

// Opens the database with the DEK; a plain file of an earlier version is encrypted first.
Vault::Status Vault::openEncryptedDatabase(const SecureBytes& dek, bool tryAllFormats) {
	const SecureBytes text = KeyStore::dekKeyText(dek);
	if (!text.data()) return Status::Failed;
	const int len = static_cast<int>(text.size() - 1);
	if (hasPlainEncryptedDatabase()) {
		Log::info("Vault: encrypting the existing plain database");
		EncryptedDatabase plain;
		if (!plain.open(dbFile_, EncryptedDatabase::Mode::OpenExisting) || !plain.rekey(reinterpret_cast<const char*>(text.data()), len, cipher_)) return Status::Failed;
		plain.close();
	}
	std::error_code exists;
	const EncryptedDatabase::Mode mode = std::filesystem::exists(dbFile_, exists) ? EncryptedDatabase::Mode::OpenExisting : EncryptedDatabase::Mode::Create;
	if (!store_.open(dbFile_, mode, reinterpret_cast<const char*>(text.data()), len, cipher_, tryAllFormats, convert_)) {
		if (store_.openError() != EncryptedDatabase::OpenError::WrongKey) return Status::IoError;
		return tryAllFormats ? Status::KeyMismatch : Status::WrongFormat; // right password; wrong format - or key file and database that do not match
	}
	return Status::Ok;
}

KeyStore::Result Vault::unwrap(KeyStore::Store& keys, Secret kind, const std::string& account, const std::string& secret, SecureBytes& dek) {
	switch (kind) {
	case Secret::Recovery: return keys.unlockWithRecovery(secret, dek);
	case Secret::Account:  return keys.unlockAccount(account, secret, dek);
	default:               return keys.unlock(secret, dek);
	}
}

Vault::Status Vault::openWith(Secret kind, const std::string& account, const std::string& secret, SecureBytes* dekOut, bool tryAllFormats) {
	SecureBytes dek;
	const KeyStore::Result r = unwrap(keys_, kind, account, secret, dek);
	if (r != KeyStore::Result::Ok) return map(r);
	Status st = openEncryptedDatabase(dek, tryAllFormats);
	std::error_code ec;
	const bool pending = std::filesystem::exists(pendingFile(), ec);
	if ((st == Status::KeyMismatch || st == Status::WrongFormat) && pending) {
		// A key rotation was interrupted after the database got its new key: finish it.
		KeyStore::Store next(pendingFile());
		SecureBytes dek2;
		next.setAdminCost(adminCost_);
		const KeyStore::Result r2 = unwrap(next, kind, account, secret, dek2); // a pending file has no account slots: only admin / recovery finish it
		if (r2 == KeyStore::Result::Ok && openEncryptedDatabase(dek2, tryAllFormats) == Status::Ok && keys_.replaceWith(pendingFile()) == KeyStore::Result::Ok) {
			Log::warning("Vault: completed an interrupted key rotation");
			std::string fresh;
			if (keys_.setNewRecoveryKey(dek2, fresh) == KeyStore::Result::Ok) recoveryToShow_ = fresh; // the pending file's own key was never shown
			dek = std::move(dek2);
			st = Status::Ok;
		}
	}
	else if (st == Status::Ok && pending) std::filesystem::remove(pendingFile(), ec); // a rotation that never reached the database
	if (st == Status::Ok && dekOut) *dekOut = std::move(dek);
	return st;
}

Vault::Status Vault::setup(const std::string& adminPassword, std::string& recoveryKey) {
	if (state() != State::NeedsSetup) return Status::WrongState;
	if (KeyStore::checkPasswordStrength(adminPassword) != KeyStore::Result::Ok) return Status::WeakPassword;
	SecureBytes dek;
	if (const KeyStore::Result r = keys_.create(adminPassword, dek, recoveryKey); r != KeyStore::Result::Ok) return map(r);
	const Status st = openEncryptedDatabase(dek, false);
	if (st != Status::Ok) {
		// Nothing is stored under this key yet: do not leave a key file that would not match a later database.
		if (!hasPlainEncryptedDatabase()) keys_.remove();
		KeyStore::wipe(recoveryKey);
	}
	return st;
}

Vault::Status Vault::unlock(const std::string& adminPassword, bool tryAllFormats) {
	if (store_.isOpen()) return Status::Ok;
	if (!keys_.exists()) return Status::WrongState;
	if (adminPassword.empty()) return Status::BadInput;
	return openWith(Secret::Admin, {}, adminPassword, nullptr, tryAllFormats);
}

Vault::Status Vault::unlockAccount(const std::string& account, const std::string& password, bool tryAllFormats) {
	if (store_.isOpen()) return Status::Ok;
	if (!keys_.exists()) return Status::WrongState;
	if (password.empty()) return Status::BadInput;
	return openWith(Secret::Account, account, password, nullptr, tryAllFormats);
}

bool Vault::checkCredential(const Credential& credential) {
	if (!keys_.exists() || credential.secret.empty()) return false;
	SecureBytes dek;
	const KeyStore::Result r = credential.account.empty() ? keys_.unlock(credential.secret, dek) : keys_.unlockAccount(credential.account, credential.secret, dek);
	return r == KeyStore::Result::Ok;
}

Vault::Status Vault::setAccountPassword(const Credential& auth, const std::string& account, const std::string& newPassword) {
	if (state() != State::Unlocked) return Status::WrongState;
	if (newPassword.empty() || auth.secret.empty()) return Status::BadInput;
	SecureBytes dek;
	const KeyStore::Result r = auth.account.empty() ? keys_.unlock(auth.secret, dek) : keys_.unlockAccount(auth.account, auth.secret, dek);
	if (r != KeyStore::Result::Ok) return map(r);
	return map(keys_.setAccountPassword(dek, account, newPassword));
}

Vault::Status Vault::removeAccount(const std::string& account) {
	if (state() != State::Unlocked) return Status::WrongState;
	return map(keys_.removeAccount(account));
}

Vault::Status Vault::recover(const std::string& recoveryKey, const std::string& newAdminPassword, std::string& newRecoveryKey, bool tryAllFormats) {
	if (!keys_.exists()) return Status::WrongState;
	if (KeyStore::checkPasswordStrength(newAdminPassword) != KeyStore::Result::Ok) return Status::WeakPassword;
	lock();
	SecureBytes dek;
	if (const Status st = openWith(Secret::Recovery, {}, recoveryKey, &dek, tryAllFormats); st != Status::Ok) return st;
	if (const KeyStore::Result r = keys_.setAdminPassword(dek, newAdminPassword); r != KeyStore::Result::Ok) return map(r);
	return map(keys_.setNewRecoveryKey(dek, newRecoveryKey));
}

Vault::Status Vault::changeAdminPassword(const std::string& currentPassword, const std::string& newPassword) {
	if (state() != State::Unlocked) return Status::WrongState;
	if (KeyStore::checkPasswordStrength(newPassword) != KeyStore::Result::Ok) return Status::WeakPassword;
	SecureBytes dek;
	if (const KeyStore::Result r = keys_.unlock(currentPassword, dek); r != KeyStore::Result::Ok) return map(r);
	return map(keys_.setAdminPassword(dek, newPassword));
}

Vault::Status Vault::replaceRecoveryKey(const std::string& adminPassword, std::string& newRecoveryKey) {
	if (state() != State::Unlocked) return Status::WrongState;
	SecureBytes dek;
	if (const KeyStore::Result r = keys_.unlock(adminPassword, dek); r != KeyStore::Result::Ok) return map(r);
	return map(keys_.setNewRecoveryKey(dek, newRecoveryKey));
}

Vault::Status Vault::rotateKey(const std::string& adminPassword, std::string& newRecoveryKey) {
	if (state() != State::Unlocked) return Status::WrongState;
	SecureBytes oldDek;
	if (const KeyStore::Result r = keys_.unlock(adminPassword, oldDek); r != KeyStore::Result::Ok) return map(r);
	SecureBytes newDek(KeyStore::kKeyLen);
	if (!newDek.data()) return Status::Failed;
	KeyStore::randomBytes(newDek.data(), newDek.size());
	// Order matters (a crash must never lose the key): 1. the new key file next to the old one,
	// 2. the database gets the new key (one SQLite transaction), 3. the new key file replaces the old.
	// A crash after 2 is finished by the next unlock (see openWith()).
	std::string recovery;
	if (const KeyStore::Result r = keys_.writeRotated(pendingFile(), newDek, adminPassword, recovery); r != KeyStore::Result::Ok) return map(r);
	const SecureBytes text = KeyStore::dekKeyText(newDek);
	if (!text.data() || !store_.rekey(reinterpret_cast<const char*>(text.data()), static_cast<int>(text.size() - 1))) {
		std::error_code ec;
		std::filesystem::remove(pendingFile(), ec);
		return Status::Failed;
	}
	if (const KeyStore::Result r = keys_.replaceWith(pendingFile()); r != KeyStore::Result::Ok) {
		Log::error("Vault: the database has its new key but the new key file could not be put in place; it is finished at the next unlock");
		return map(r);
	}
	newRecoveryKey = recovery;
	return Status::Ok;
}

Vault::Status Vault::revealKey(const std::string& adminPassword, std::string& keyText) {
	if (!keys_.exists()) return Status::WrongState;
	if (adminPassword.empty()) return Status::BadInput;
	SecureBytes dek;
	if (const KeyStore::Result r = keys_.unlock(adminPassword, dek); r != KeyStore::Result::Ok) return map(r);
	const SecureBytes text = KeyStore::dekKeyText(dek);
	if (!text.data()) return Status::Failed;
	keyText.assign(reinterpret_cast<const char*>(text.data()), text.size() - 1);
	Log::warning("Vault: the database key was shown"); // never the key itself
	return Status::Ok;
}

Vault::Status Vault::changeCipher(const std::string& adminPassword, EncryptedDatabase::Cipher newCipher) {
	if (state() != State::Unlocked) return Status::WrongState;
	SecureBytes dek;
	if (const KeyStore::Result r = keys_.unlock(adminPassword, dek); r != KeyStore::Result::Ok) return map(r);
	const SecureBytes text = KeyStore::dekKeyText(dek);
	if (!text.data()) return Status::Failed;
	if (store_.cipher() != newCipher && !store_.rekey(reinterpret_cast<const char*>(text.data()), static_cast<int>(text.size() - 1), newCipher))
		return Status::Failed;
	cipher_ = newCipher;
	Log::info(std::string("Vault: database format is now ") + EncryptedDatabase::cipherId(newCipher));
	return Status::Ok;
}

void Vault::lock() { store_.close(); }

std::string Vault::takeRecoveryKeyToShow() {
	std::string out;
	out.swap(recoveryToShow_);
	return out;
}
