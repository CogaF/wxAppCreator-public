/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/*!
 * \file KeyStore.h
 * \brief The "double wrapped" key file that protects a database ("envelope encryption").
 *
 * The database is never encrypted with a password. It is encrypted with the DEK, 32 random bytes
 * generated once. The DEK is stored in the key file (next to the database) twice, each copy locked
 * ("wrapped") by a different key-encryption key (KEK):
 *
 *     admin password  --Argon2id--> KEK_admin --XChaCha20-Poly1305--> [slot 1: wrapped DEK]
 *     recovery key    --Argon2id--> KEK_recov --XChaCha20-Poly1305--> [slot 2: wrapped DEK]
 *
 * Either secret opens the same DEK. No password or hash of a password is stored: a wrong secret is
 * detected by the authentication tag of the wrapped DEK. Changing the admin password only re-wraps
 * the DEK (the database is not touched). Everything is libsodium (Argon2id, XChaCha20-Poly1305,
 * sodium_malloc'd keys, sodium_memzero); this file has no GUI and no SQLite, so it is covered by
 * tests/VaultSelfTest.cpp.
 *
 * An environment (several databases opened by several people) adds one ACCOUNT slot per person:
 * the account's own password wraps the same DEK, so nobody needs the admin password to work, and
 * removing the slot of a locked account takes its access away. Account slots are found by an
 * account id (16 bytes: BLAKE2b of the account name - trimmed, ASCII lowercase - keyed with db_id),
 * so the file does not list the names in clear.
 *
 * File layout (little endian; nothing in it is secret - salts and nonces are public):
 *
 *     version 1 (admin + recovery only - every database key file):
 *     header: magic "TOMKEYS1" (8), version u16 = 1, db_id (16 random), slot_count u8
 *     slot  : type u8 (1 admin, 2 recovery), kdf u8 (1 Argon2id 1.3), opslimit u64, memlimit u64,
 *             salt (16), nonce (24, new at every write), wrapped (32 + 16 tag)
 *
 *     version 2 (written only while the file has account slots; removing the last one writes version 1 again):
 *     header: magic "TOMKEYS1" (8), version u16 = 2, db_id (16 random), slot_count u16
 *     slot  : type u8 (1 admin, 2 recovery, 3 account), kdf u8, opslimit u64, memlimit u64,
 *             account_id (16, zero for admin / recovery), salt (16), nonce (24), wrapped (32 + 16 tag)
 *
 * The header fields and the slot parameters are the "associated data" of the wrapping: they are
 * authenticated, so a changed salt, cost, slot type or account id makes the unwrap fail (the
 * associated data of admin and recovery slots is the same in both versions, so adding the first
 * account does not need the recovery key). The file must be backed up together with the database
 * (either alone is useless).
 *
 * Several people may change the same key file (an environment in a shared folder): the callers
 * serialise changes (Environment holds its database's write lock while writing the key file).
 */
namespace KeyStore {

	/*! \brief Length of the DEK and of the KEKs, in bytes. */
	inline constexpr size_t kKeyLen = 32;
	/*! \brief Random bytes of a recovery key (160 bits -> 32 Crockford Base32 characters). */
	inline constexpr size_t kRecoveryBytes = 20;
	/*! \brief Shortest admin password accepted (Unicode characters). */
	inline constexpr size_t kMinPasswordLength = 12;
	/*! \brief Most account slots of one key file. */
	inline constexpr size_t kMaxAccountSlots = 2000;

	/*!
	 * \brief Fixed-size secret bytes in memory locked against swapping and guarded against overflows
	 * (sodium_malloc), wiped when destroyed. Not copyable.
	 */
	class SecureBytes {
	public:
		/*! \brief An empty buffer. */
		SecureBytes() = default;
		/*! \brief A zeroed buffer of size bytes. */
		explicit SecureBytes(size_t size);
		~SecureBytes();
		SecureBytes(const SecureBytes&) = delete;
		SecureBytes& operator=(const SecureBytes&) = delete;
		SecureBytes(SecureBytes&& other) noexcept;
		SecureBytes& operator=(SecureBytes&& other) noexcept;

		/*! \brief The bytes (nullptr if empty). */
		uint8_t* data() { return data_; }
		/*! \brief The bytes (nullptr if empty). */
		const uint8_t* data() const { return data_; }
		/*! \brief Size in bytes. */
		size_t size() const { return size_; }
		/*! \brief Wipes and frees. */
		void reset();

	private:
		uint8_t* data_ = nullptr;
		size_t size_ = 0;
	};

	/*! \brief Outcome of a key file operation. */
	enum class Result {
		Ok,           /*!< done */
		NoKeystore,   /*!< the key file does not exist */
		WrongSecret,  /*!< wrong password / recovery key (or the file was tampered with) */
		Corrupt,      /*!< the key file is damaged or of an unknown version */
		IoError,      /*!< the key file could not be written / read */
		BadInput,     /*!< empty secret, malformed recovery key, too weak password */
		CryptoError   /*!< libsodium failed (out of memory, ...) */
	};

	/*! \brief Argon2id cost of a slot. */
	struct KdfCost {
		unsigned long long opslimit = 0; /*!< time cost (passes) */
		unsigned long long memlimit = 0; /*!< memory in bytes */
	};

	/*! \brief Admin password cost: libsodium "moderate" (3 passes, 256 MiB, about 0.5-1 s). */
	KdfCost moderateCost();
	/*! \brief Recovery key cost: libsodium "interactive" (2 passes, 64 MiB) - the key is fully random. */
	KdfCost interactiveCost();
	/*! \brief The cheapest allowed cost - for tests only. */
	KdfCost minimumCost();

	/*! \brief Calls sodium_init() (safe to call repeatedly); false if libsodium cannot be used. */
	bool init();

	/*! \brief Random bytes from the operating system. */
	void randomBytes(void* out, size_t size);

	/*! \brief Wipes a string's characters (sodium_memzero) and clears it. */
	void wipe(std::string& secret);

	/*! \brief Password as NFC-normalised UTF-8 (Windows: NormalizeString; elsewhere unchanged). */
	std::string normalizePassword(const std::string& utf8);
	/*! \brief Number of Unicode characters of a UTF-8 string. */
	size_t characterCount(const std::string& utf8);
	/*! \brief Result::Ok, or Result::BadInput if the password is shorter than kMinPasswordLength or nearly constant. */
	Result checkPasswordStrength(const std::string& utf8);

	/*! \brief A new random recovery key as text: 8 groups of 4 Crockford Base32 characters, "7K3M-Q9TX-...". */
	std::string newRecoveryKey();
	/*! \brief Decodes a typed recovery key (case, dashes, spaces ignored; O->0, I and L->1). Empty on error. */
	SecureBytes decodeRecoveryKey(const std::string& typed);
	/*! \brief The recovery key text of already decoded bytes (inverse of decodeRecoveryKey). */
	std::string encodeRecoveryKey(const SecureBytes& bytes);

	/*! \brief The DEK as 64 lowercase hex characters (+ NUL) in a SecureBytes: the text handed to sqlite3_key(). */
	SecureBytes dekKeyText(const SecureBytes& dek);

	/*!
	 * \brief One key file. Every operation reads the file, so several Store objects never disagree;
	 * writes are atomic (temporary file, flush, replace). No secret is kept between calls.
	 */
	class Store {
	public:
		/*! \brief A key file at path (need not exist yet). */
		explicit Store(std::filesystem::path file) : file_(std::move(file)) {}

		/*! \brief The key file. */
		const std::filesystem::path& file() const { return file_; }
		/*! \brief true if the key file exists. */
		bool exists() const;

		/*! \brief Cost used for new / re-wrapped admin slots (default moderateCost()). */
		void setAdminCost(const KdfCost& cost) { adminCost_ = cost; }
		/*! \brief Cost used for new recovery slots (default interactiveCost()). */
		void setRecoveryCost(const KdfCost& cost) { recoveryCost_ = cost; }
		/*! \brief The admin cost in use. */
		const KdfCost& adminCost() const { return adminCost_; }

		/*!
		 * \brief First-time setup: a new random DEK wrapped by the admin password and by a new recovery key.
		 * \param adminPassword UTF-8, already checked with checkPasswordStrength().
		 * \param dek           receives the new DEK.
		 * \param recoveryKey   receives the recovery key text - shown to the user once, never stored.
		 */
		Result create(const std::string& adminPassword, SecureBytes& dek, std::string& recoveryKey);

		/*! \brief Flow B: the DEK from the admin password. Re-wraps the slot if its cost is below adminCost(). */
		Result unlock(const std::string& adminPassword, SecureBytes& dek);
		/*! \brief Flow D: the DEK from the recovery key text. */
		Result unlockWithRecovery(const std::string& recoveryKey, SecureBytes& dek);

		/*! \brief Flow C: re-wraps dek with a new admin password (new salt and nonce); the recovery slot is unchanged. */
		Result setAdminPassword(const SecureBytes& dek, const std::string& newPassword);
		/*! \brief Replaces the recovery slot with a new recovery key (returned as text) wrapping dek. */
		Result setNewRecoveryKey(const SecureBytes& dek, std::string& recoveryKey);
		/*!
		 * \brief Flow E, key file part: writes a key file wrapping newDek with newAdminPassword and a new
		 * recovery key, to target (any path - the caller swaps it in once the database uses newDek).
		 * The account slots are NOT carried over (their passwords are not known): after a rotation every
		 * account needs a new password, set by someone who has the admin password or an account.
		 */
		Result writeRotated(const std::filesystem::path& target, const SecureBytes& newDek,
			const std::string& newAdminPassword, std::string& recoveryKey) const;
		/*!
		 * \brief Adds the slot of account (or replaces its existing one): password wraps dek. The cost is
		 * adminCost(). dek must be the key of this file (the caller got it by unlocking it).
		 */
		Result setAccountPassword(const SecureBytes& dek, const std::string& account, const std::string& password);
		/*!
		 * \brief The DEK from an account's password. An unknown account gives WrongSecret, like a wrong
		 * password (the answer does not tell which accounts exist). Re-wraps the slot if its cost is below adminCost().
		 */
		Result unlockAccount(const std::string& account, const std::string& password, SecureBytes& dek);
		/*! \brief Removes the slot of account (no secret needed). BadInput if it has none. */
		Result removeAccount(const std::string& account);
		/*! \brief true if account has a slot. */
		bool hasAccount(const std::string& account) const;
		/*! \brief Number of account slots (0 if the file is missing or damaged). */
		size_t accountCount() const;
		/*! \brief The format version of the file (1 or 2; 0 if missing or damaged). */
		int version() const;

		/*! \brief Replaces this key file with another one (atomic). */
		Result replaceWith(const std::filesystem::path& source);
		/*! \brief Deletes the key file (used to discard a pending rotation). */
		void remove();

	private:
		std::filesystem::path file_;
		KdfCost adminCost_ = moderateCost();
		KdfCost recoveryCost_ = interactiveCost();
	};
}
