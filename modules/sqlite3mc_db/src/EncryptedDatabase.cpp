/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

/*!
 * \file Database.cpp
 * \brief Implementation of Database.h.
 */

#include "EncryptedDatabase.h"
#include "Log.h"

#include "sqlite3.h"
#include "sqlite3mc.h" // sqlite3_key(), sqlite3_rekey(), sqlite3mc_config()
#include "SqlFunctions.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <system_error>

EncryptedDatabase::~EncryptedDatabase() { close(); }

namespace {
	using Cipher = EncryptedDatabase::Cipher;

	/*! \brief sqlite3mc's name of a cipher and its "legacy" setting (0 = the current format). */
	struct CipherSpec { const char* name; int legacy; const char* id; };

	CipherSpec spec(Cipher cipher) {
		switch (cipher) {
		case Cipher::SqlCipher4: return { "sqlcipher", 4, "sqlcipher4" };
		case Cipher::SqlCipher3: return { "sqlcipher", 3, "sqlcipher3" };
		case Cipher::SqlCipher2: return { "sqlcipher", 2, "sqlcipher2" };
		case Cipher::SqlCipher1: return { "sqlcipher", 1, "sqlcipher1" };
		case Cipher::ChaCha20:   return { "chacha20", 0, "chacha20" };
		case Cipher::Aes256:     return { "aes256cbc", 0, "aes256" };
		case Cipher::Aes128:     return { "aes128cbc", 0, "aes128" };
		case Cipher::Rc4:        return { "rc4", 1, "rc4" };
		case Cipher::Ascon128:   return { "ascon128", 0, "ascon128" };
		case Cipher::Aegis:      return { "aegis", 0, "aegis" };
		}
		return { "sqlcipher", 4, "sqlcipher4" };
	}

	/*!
	 * \brief Selects the cipher of a connection (before sqlite3_key / sqlite3_rekey). "legacy" is what makes sqlite3mc
	 * read and write exactly the SQLCipher 1-4 formats, so that SQLCipher tools open the file with the same passphrase.
	 */
	bool applyCipher(sqlite3* db, Cipher cipher) {
		const CipherSpec s = spec(cipher);
		const int index = sqlite3mc_cipher_index(s.name);
		if (index <= 0 || sqlite3mc_config(db, "cipher", index) != index) return false;
		return s.legacy == 0 || sqlite3mc_config_cipher(db, s.name, "legacy", s.legacy) == s.legacy;
	}

	/*!
	 * \brief The cipher databases ATTACHed on this connection get: ATTACH ... KEY uses the connection's
	 * defaults ("default:" parameters), not the cipher configured for main.
	 */
	bool applyDefaultCipher(sqlite3* db, Cipher cipher) {
		const CipherSpec s = spec(cipher);
		const int index = sqlite3mc_cipher_index(s.name);
		if (index <= 0 || sqlite3mc_config(db, "default:cipher", index) != index) return false;
		return sqlite3mc_config_cipher(db, s.name, "default:legacy", s.legacy) == s.legacy;
	}

	enum class Probe { Ok, CannotOpen, WrongKey };

	int openFlags(EncryptedDatabase::Mode mode) {
		// FULLMUTEX: a connection may be used by a worker thread (Background::run) while the GUI thread paints;
		// SQLite then serializes the calls, whatever the library was compiled with.
		return SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX | (mode == EncryptedDatabase::Mode::Create ? SQLITE_OPEN_CREATE : 0);
	}

	/*! \brief Opens the file on db and proves the key with a read. */
	Probe openWithKey(const std::string& utf8, EncryptedDatabase::Mode mode, const char* key, int keyLen, Cipher cipher, sqlite3*& db) {
		if (sqlite3_open_v2(utf8.c_str(), &db, openFlags(mode), nullptr) != SQLITE_OK) {
			Log::error("Database: cannot open " + utf8 + ": " + (db ? sqlite3_errmsg(db) : "out of memory"));
			return Probe::CannotOpen;
		}
		// The key first, before anything reads the file; then a read that fails with NOTADB when it is wrong.
		if (!applyCipher(db, cipher) || sqlite3_key(db, key, keyLen) != SQLITE_OK) {
			Log::error("Database: cannot set the encryption key of " + utf8);
			return Probe::CannotOpen;
		}
		sqlite3_stmt* stmt = nullptr;
		const int rc = sqlite3_prepare_v2(db, "SELECT count(*) FROM sqlite_master", -1, &stmt, nullptr);
		const int step = rc == SQLITE_OK ? sqlite3_step(stmt) : rc;
		if (stmt) sqlite3_finalize(stmt);
		return step == SQLITE_ROW ? Probe::Ok : Probe::WrongKey;
	}

	/*! \brief Authorizer of setReadOnlyGuard(): reading only. */
	int readOnlyAuthorizer(void*, int action, const char*, const char*, const char*, const char*) {
		switch (action) {
		case SQLITE_SELECT:
		case SQLITE_READ:
		case SQLITE_FUNCTION:
		case SQLITE_RECURSIVE:
			return SQLITE_OK;
		default:
			return SQLITE_DENY;
		}
	}

	/*! \brief Authorizer of setAuditGuard(): reading, the operations log, TEMP objects and the ledger's requests. */
	int auditAuthorizer(void*, int action, const char* a1, const char*, const char* dbName, const char* trigger) {
		if (trigger) return SQLITE_OK; // inside a trigger of a write already allowed
		const std::string schema = dbName ? dbName : "";
		const std::string object = a1 ? a1 : "";
		switch (action) {
		case SQLITE_INSERT:
		case SQLITE_UPDATE:
		case SQLITE_DELETE:
			if (schema == "ops" || schema == "temp") return SQLITE_OK;
			if (schema == "ledger" && sqlite3_stricmp(object.c_str(), "requests") == 0) return SQLITE_OK;
			return SQLITE_DENY;
		case SQLITE_DROP_INDEX:
		case SQLITE_DROP_TABLE:
		case SQLITE_DROP_TRIGGER:
		case SQLITE_DROP_VIEW:
		case SQLITE_DROP_VTABLE:
		case SQLITE_ALTER_TABLE:
		case SQLITE_REINDEX:
		case SQLITE_ANALYZE:
			return schema == "temp" ? SQLITE_OK : SQLITE_DENY;
		default:
			// Reading, functions, transactions, PRAGMA and ATTACH done by the program, TEMP objects, and CREATE ... IF NOT
			// EXISTS of the program's tables (they hold no data: nothing written into them is allowed).
			return SQLITE_OK;
		}
	}

	std::string utf8Of(const std::filesystem::path& p) { return std::string(reinterpret_cast<const char*>(p.u8string().c_str())); }
}

/*! \brief The authorizer of a connection: read-only (user SQL), the auditor's guard, and the hidden columns read as NULL. */
int guardAuthorizer(void* self, int action, const char* a1, const char* a2, const char* dbName, const char* trigger) {
	const EncryptedDatabase& d = *static_cast<const EncryptedDatabase*>(self);
	if (action == SQLITE_READ && !d.hiddenGuard_.empty() && a1 && a2 && (!dbName || std::string(dbName) == "main") && d.hiddenByGuard(a1, a2))
		return SQLITE_IGNORE;
	if (d.readOnlyGuard_) return readOnlyAuthorizer(nullptr, action, a1, a2, dbName, trigger);
	if (d.auditGuard_) return auditAuthorizer(nullptr, action, a1, a2, dbName, trigger);
	return SQLITE_OK;
}

void EncryptedDatabase::installAuthorizer() {
	if (!db_) return;
	const bool any = readOnlyGuard_ || auditGuard_ || !hiddenGuard_.empty();
	sqlite3_set_authorizer(db_, any ? guardAuthorizer : nullptr, any ? this : nullptr);
}

void EncryptedDatabase::setHiddenGuard(std::map<std::string, std::set<std::string>> hidden) {
	hiddenGuard_ = std::move(hidden);
	installAuthorizer();
}

bool EncryptedDatabase::hiddenByGuard(const std::string& table, const std::string& column) const {
	auto lower = [](std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a'); return s; };
	const auto it = hiddenGuard_.find(lower(table));
	return it != hiddenGuard_.end() && it->second.count(lower(column)) > 0;
}

const char* EncryptedDatabase::cipherId(Cipher cipher) { return spec(cipher).id; }

EncryptedDatabase::Cipher EncryptedDatabase::parseCipher(const std::string& id) {
	for (Cipher c : kAllCiphers) if (id == cipherId(c)) return c;
	return Cipher::SqlCipher4;
}

bool EncryptedDatabase::cipherAvailable(Cipher cipher) { return sqlite3mc_cipher_index(spec(cipher).name) > 0; }

bool EncryptedDatabase::open(const std::filesystem::path& file, Mode mode, const char* key, int keyLen, Cipher cipher, bool tryOtherCiphers,
	bool convertToWanted) {
	close();
	openError_ = OpenError::None;
	encrypted_ = false;
	const std::string utf8 = utf8Of(file);
	std::error_code ec;
	if (mode == Mode::OpenExisting && !std::filesystem::is_regular_file(file, ec)) {
		Log::warning("Database: " + utf8 + " does not exist");
		openError_ = OpenError::NotFound;
		return false;
	}
	bool convert = false;
	Cipher found = cipher;
	if (key && keyLen > 0) {
		Probe probe = openWithKey(utf8, mode, key, keyLen, cipher, db_);
		if (probe == Probe::WrongKey && tryOtherCiphers) {
			// Not the expected format: same key, every other cipher.
			for (Cipher other : kAllCiphers) {
				if (other == cipher || !cipherAvailable(other)) continue;
				sqlite3_close_v2(db_);
				db_ = nullptr;
				probe = openWithKey(utf8, mode, key, keyLen, other, db_);
				if (probe == Probe::Ok) { convert = convertToWanted; found = other; break; }
				if (probe == Probe::CannotOpen) break;
			}
		}
		if (probe != Probe::Ok) {
			if (probe == Probe::WrongKey) Log::error("Database: " + utf8 + " did not open: key mismatch");
			close();
			openError_ = probe == Probe::WrongKey ? OpenError::WrongKey : OpenError::CannotOpen;
			return false;
		}
		encrypted_ = true;
	}
	else {
		if (sqlite3_open_v2(utf8.c_str(), &db_, openFlags(mode), nullptr) != SQLITE_OK) {
			Log::error("Database: cannot open " + utf8 + ": " + (db_ ? sqlite3_errmsg(db_) : "out of memory"));
			close();
			openError_ = OpenError::CannotOpen;
			return false;
		}
		// An encrypted file opened without a key only fails at the first read: check now.
		sqlite3_stmt* stmt = nullptr;
		const int rc = sqlite3_prepare_v2(db_, "SELECT count(*) FROM sqlite_master", -1, &stmt, nullptr);
		const int step = rc == SQLITE_OK ? sqlite3_step(stmt) : rc;
		if (stmt) sqlite3_finalize(stmt);
		if (step != SQLITE_ROW) {
			Log::warning("Database: " + utf8 + " is encrypted or not a database");
			close();
			openError_ = OpenError::WrongKey;
			return false;
		}
	}
	file_ = file;
	cipher_ = found;
	const bool wal = journal_ == Journal::Wal;
	sqlite3_busy_timeout(db_, wal ? kBusyTimeoutWalMs : kBusyTimeoutRollbackMs);
	SqlFunctions::install(db_); // median, power, ... for statistics and documents (never in triggers)
	// temp_store: sort / index temporaries of a query must not reach the disk in clear.
	// Rollback journal: synchronous=FULL, so a committed transaction survives a crash of the PC or the network.
	exec(wal ? "PRAGMA temp_store=MEMORY; PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA foreign_keys=ON;"
		: journal_ == Journal::Rollback ? "PRAGMA temp_store=MEMORY; PRAGMA journal_mode=DELETE; PRAGMA synchronous=FULL; PRAGMA foreign_keys=ON;"
		: "PRAGMA temp_store=MEMORY; PRAGMA foreign_keys=ON;");
	if (convert) {
		Log::info(std::string("Database: converting ") + utf8 + " from " + cipherId(found) + " to " + cipherId(cipher));
		if (!rekey(key, keyLen, cipher)) { close(); openError_ = OpenError::CannotOpen; return false; }
	}
	attachCompanions(encrypted_ ? key : nullptr, encrypted_ ? keyLen : 0);
	Log::info(std::string("Database: opened ") + utf8 + (encrypted_ ? std::string(" (encrypted, ") + cipherId(cipher_) + ")" : std::string()));
	return true;
}

bool EncryptedDatabase::rekey(const char* key, int keyLen, Cipher newCipher) {
	if (!db_) return false;
	const bool removing = !key || keyLen <= 0;
	if (removing && !encrypted_) return true;
	// Rekeying needs the rollback journal: leave WAL for the operation (main and companions).
	std::vector<std::string> schemas = { "main" };
	schemas.insert(schemas.end(), attached_.begin(), attached_.end());
	for (const std::string& s : schemas) exec("PRAGMA " + quoteIdentifier(s) + ".journal_mode=DELETE");
	bool ok = true;
	for (const std::string& s : schemas) {
		// The companions always get the same key and format as the main database.
		const bool done = removing ? sqlite3_rekey_v2(db_, s.c_str(), nullptr, 0) == SQLITE_OK
			: applyCipher(db_, newCipher) && sqlite3_rekey_v2(db_, s.c_str(), key, keyLen) == SQLITE_OK;
		if (!done) {
			Log::error("Database: rekey of " + s + " failed: " + lastError());
			ok = false;
			if (s == "main") break;
		}
	}
	if (ok) {
		encrypted_ = !removing;
		if (!removing) cipher_ = newCipher;
	}
	if (journal_ == Journal::Wal) for (const std::string& s : schemas) exec("PRAGMA " + quoteIdentifier(s) + ".journal_mode=WAL");
	return ok;
}

bool EncryptedDatabase::attached(const std::string& schema) const {
	return std::find(attached_.begin(), attached_.end(), schema) != attached_.end()
		|| std::find(foreign_.begin(), foreign_.end(), schema) != foreign_.end();
}

bool EncryptedDatabase::attach(const std::filesystem::path& file, const std::string& schema, const char* key, int keyLen, Cipher cipher) {
	if (!db_) return false;
	const std::string path = utf8Of(file);
	std::error_code ec;
	if (!std::filesystem::is_regular_file(file, ec)) { Log::warning("Database: cannot attach " + path + ": not found"); return false; }
	const bool encrypted = key && keyLen > 0;
	if (encrypted && !applyDefaultCipher(db_, cipher)) { Log::error("Database: cannot select the cipher to attach " + path); return false; }
	sqlite3_stmt* st = nullptr;
	const std::string sql = "ATTACH DATABASE ? AS " + quoteIdentifier(schema) + " KEY ?";
	if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) { Log::error("Database: cannot attach " + path + ": " + lastError()); return false; }
	sqlite3_bind_text(st, 1, path.c_str(), static_cast<int>(path.size()), SQLITE_TRANSIENT);
	if (encrypted) sqlite3_bind_blob(st, 2, key, keyLen, SQLITE_TRANSIENT);
	else sqlite3_bind_text(st, 2, "", 0, SQLITE_STATIC);
	const int rc = sqlite3_step(st);
	sqlite3_finalize(st);
	if (encrypted) applyDefaultCipher(db_, cipher_); // the companions' default again
	if (rc != SQLITE_DONE) { Log::error("Database: cannot attach " + path + ": " + lastError()); return false; }
	sqlite3_stmt* probe = nullptr;
	const std::string check = "SELECT count(*) FROM " + quoteIdentifier(schema) + ".sqlite_master";
	const int prc = sqlite3_prepare_v2(db_, check.c_str(), -1, &probe, nullptr);
	const int step = prc == SQLITE_OK ? sqlite3_step(probe) : prc;
	if (probe) sqlite3_finalize(probe);
	if (step != SQLITE_ROW) {
		Log::warning("Database: " + path + " does not open with its key - not attached");
		exec("DETACH DATABASE " + quoteIdentifier(schema));
		return false;
	}
	if (journal_ != Journal::Keep) exec("PRAGMA " + quoteIdentifier(schema) + (journal_ == Journal::Wal ? ".journal_mode=WAL" : ".journal_mode=DELETE"));
	foreign_.push_back(schema);
	return true;
}

void EncryptedDatabase::detach(const std::string& schema) {
	const auto it = std::find(foreign_.begin(), foreign_.end(), schema);
	if (it == foreign_.end() || !db_) return;
	exec("DETACH DATABASE " + quoteIdentifier(schema));
	foreign_.erase(it);
}

void EncryptedDatabase::attachCompanions(const char* key, int keyLen) {
	attached_.clear();
	if (key && !applyDefaultCipher(db_, cipher_)) Log::warning("Database: cannot select the cipher of the companions");
	for (const Companion& c : companions_) {
		const std::string path = utf8Of(c.file);
		std::error_code ec;
		// A companion not there yet (a database made by another program, opened for the first time) is created empty: ATTACH
		// cannot create it, the connection was opened without SQLITE_OPEN_CREATE (it must never create the main file).
		if (!std::filesystem::exists(c.file, ec)) {
			std::ofstream(c.file, std::ios::binary).flush();
			if (std::filesystem::exists(c.file, ec)) Log::info("Database: " + path + " created");
		}
		const bool exists = std::filesystem::exists(c.file, ec) && std::filesystem::file_size(c.file, ec) > 0;
		const bool plainFile = exists && isPlainFile(c.file);
		// The key is bound as a parameter of ATTACH ... KEY ?, never written into the SQL text.
		sqlite3_stmt* st = nullptr;
		const std::string sql = "ATTACH DATABASE ? AS " + quoteIdentifier(c.schema) + " KEY ?";
		if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) { Log::error("Database: cannot attach " + path + ": " + lastError()); continue; }
		sqlite3_bind_text(st, 1, path.c_str(), static_cast<int>(path.size()), SQLITE_TRANSIENT);
		const bool encryptLater = key && plainFile; // a plain companion of an encrypted database: encrypted now
		if (key && !encryptLater) sqlite3_bind_blob(st, 2, key, keyLen, SQLITE_TRANSIENT);
		else sqlite3_bind_text(st, 2, "", 0, SQLITE_STATIC);
		const int rc = sqlite3_step(st);
		sqlite3_finalize(st);
		if (rc != SQLITE_DONE) { Log::error("Database: cannot attach " + path + ": " + lastError()); continue; }
		// Prove the key with a read, as for the main file.
		sqlite3_stmt* probe = nullptr;
		const std::string check = "SELECT count(*) FROM " + quoteIdentifier(c.schema) + ".sqlite_master";
		const int prc = sqlite3_prepare_v2(db_, check.c_str(), -1, &probe, nullptr);
		const int step = prc == SQLITE_OK ? sqlite3_step(probe) : prc;
		if (probe) sqlite3_finalize(probe);
		if (step != SQLITE_ROW) {
			Log::error("Database: " + path + " does not open with the key of the database - not used");
			exec("DETACH DATABASE " + quoteIdentifier(c.schema));
			continue;
		}
		if (encryptLater) {
			exec("PRAGMA " + quoteIdentifier(c.schema) + ".journal_mode=DELETE");
			if (!applyCipher(db_, cipher_) || sqlite3_rekey_v2(db_, c.schema.c_str(), key, keyLen) != SQLITE_OK) {
				Log::error("Database: cannot encrypt " + path + ": " + lastError());
				exec("DETACH DATABASE " + quoteIdentifier(c.schema));
				continue;
			}
			Log::info("Database: " + path + " encrypted like the database");
		}
		if (journal_ != Journal::Keep) exec("PRAGMA " + quoteIdentifier(c.schema) + (journal_ == Journal::Wal ? ".journal_mode=WAL" : ".journal_mode=DELETE"));
		attached_.push_back(c.schema);
	}
}

bool EncryptedDatabase::isPlainFile(const std::filesystem::path& file) {
	std::ifstream in(file, std::ios::binary);
	char header[16] = {};
	in.read(header, sizeof header);
	return in.gcount() == 16 && std::memcmp(header, "SQLite format 3", 16) == 0; // the 16th byte is NUL
}

void EncryptedDatabase::close() {
	if (db_) sqlite3_close_v2(db_);
	db_ = nullptr;
	auditGuard_ = false;
	readOnlyGuard_ = false;
	hiddenGuard_.clear();
	encrypted_ = false;
	attached_.clear();
	foreign_.clear();
}

bool EncryptedDatabase::exec(const std::string& sql) {
	if (!db_) return false;
	char* err = nullptr;
	if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
		Log::error("Database: " + std::string(err ? err : "error") + " in: " + forLog(sql));
		sqlite3_free(err);
		return false;
	}
	return true;
}

int64_t EncryptedDatabase::lastInsertId() const { return db_ ? sqlite3_last_insert_rowid(db_) : 0; }
std::string EncryptedDatabase::lastError() const { return db_ ? sqlite3_errmsg(db_) : "not open"; }
int EncryptedDatabase::lastErrorCode() const { return db_ ? sqlite3_extended_errcode(db_) : SQLITE_MISUSE; }

std::string EncryptedDatabase::quoteIdentifier(const std::string& name) {
	std::string out = "\"";
	for (char c : name) {
		if (c == '"') out += "\"\"";
		else if (c != '\0') out += c;
	}
	return out + "\"";
}

std::string EncryptedDatabase::quoteLiteral(const std::string& text) {
	std::string out = "'";
	for (char c : text) {
		if (c == '\'') out += "''";
		else if (c != '\0') out += c;
	}
	return out + "'";
}

std::string EncryptedDatabase::forLog(const std::string& sql) {
	constexpr size_t kMax = 120;
	return sql.size() <= kMax ? sql : sql.substr(0, kMax) + "...";
}

void EncryptedDatabase::setReadOnlyGuard(bool readOnly) {
	readOnlyGuard_ = readOnly;
	installAuthorizer();
}

void EncryptedDatabase::setAuditGuard(bool on) {
	auditGuard_ = on;
	installAuthorizer();
}

// --- Statement ---

EncryptedDatabase::Statement::Statement(EncryptedDatabase& db, const std::string& sql) : db_(db) {
	if (!db.db_) { prepareError_ = "not open"; return; }
	if (sqlite3_prepare_v2(db.db_, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK) {
		prepareError_ = db.lastError();
		Log::error("Database: cannot prepare \"" + forLog(sql) + "\": " + prepareError_);
		if (stmt_) sqlite3_finalize(stmt_);
		stmt_ = nullptr;
	}
}

EncryptedDatabase::Statement::~Statement() { if (stmt_) sqlite3_finalize(stmt_); }

bool EncryptedDatabase::Statement::readOnly() const { return stmt_ && sqlite3_stmt_readonly(stmt_) != 0; }

EncryptedDatabase::Statement& EncryptedDatabase::Statement::bind(int index, int64_t value) { if (stmt_) sqlite3_bind_int64(stmt_, index, value); return *this; }
EncryptedDatabase::Statement& EncryptedDatabase::Statement::bind(int index, double value) { if (stmt_) sqlite3_bind_double(stmt_, index, value); return *this; }
EncryptedDatabase::Statement& EncryptedDatabase::Statement::bind(int index, const std::string& utf8) {
	if (stmt_) sqlite3_bind_text(stmt_, index, utf8.c_str(), static_cast<int>(utf8.size()), SQLITE_TRANSIENT);
	return *this;
}
EncryptedDatabase::Statement& EncryptedDatabase::Statement::bindNull(int index) { if (stmt_) sqlite3_bind_null(stmt_, index); return *this; }
EncryptedDatabase::Statement& EncryptedDatabase::Statement::bindBlob(int index, const std::string& bytes) {
	if (stmt_) sqlite3_bind_blob64(stmt_, index, bytes.data(), bytes.size(), SQLITE_TRANSIENT);
	return *this;
}

bool EncryptedDatabase::Statement::step() {
	if (!stmt_) { failed_ = true; return false; }
	const int rc = sqlite3_step(stmt_);
	if (rc == SQLITE_ROW) return true;
	failed_ = rc != SQLITE_DONE;
	if (failed_) Log::error("Database: step failed: " + db_.lastError());
	return false;
}

bool EncryptedDatabase::Statement::run() {
	if (!stmt_) { failed_ = true; return false; }
	const int rc = sqlite3_step(stmt_);
	failed_ = rc != SQLITE_DONE && rc != SQLITE_ROW;
	if (failed_) Log::error("Database: statement failed: " + db_.lastError()); // before reset(), which may change the message
	reset();
	return !failed_;
}

void EncryptedDatabase::Statement::reset() {
	if (!stmt_) return;
	sqlite3_reset(stmt_);
	sqlite3_clear_bindings(stmt_);
}

int EncryptedDatabase::Statement::columnCount() const { return stmt_ ? sqlite3_column_count(stmt_) : 0; }
std::string EncryptedDatabase::Statement::columnName(int column) const {
	const char* n = stmt_ ? sqlite3_column_name(stmt_, column) : nullptr;
	return n ? std::string(n) : std::string();
}
int64_t EncryptedDatabase::Statement::columnInt(int column) const { return stmt_ ? sqlite3_column_int64(stmt_, column) : 0; }
double EncryptedDatabase::Statement::columnDouble(int column) const { return stmt_ ? sqlite3_column_double(stmt_, column) : 0.0; }
std::string EncryptedDatabase::Statement::columnText(int column) const {
	if (!stmt_) return {};
	const unsigned char* t = sqlite3_column_text(stmt_, column);
	return t ? std::string(reinterpret_cast<const char*>(t), static_cast<size_t>(sqlite3_column_bytes(stmt_, column))) : std::string();
}
bool EncryptedDatabase::Statement::columnIsNull(int column) const { return !stmt_ || sqlite3_column_type(stmt_, column) == SQLITE_NULL; }
bool EncryptedDatabase::Statement::columnIsText(int column) const { return stmt_ && sqlite3_column_type(stmt_, column) == SQLITE_TEXT; }
std::string EncryptedDatabase::Statement::columnBlob(int column) const {
	if (!stmt_) return {};
	const void* b = sqlite3_column_blob(stmt_, column);
	return b ? std::string(static_cast<const char*>(b), static_cast<size_t>(sqlite3_column_bytes(stmt_, column))) : std::string();
}

// --- Transaction ---

EncryptedDatabase::Transaction::Transaction(EncryptedDatabase& db) : db_(db) {
	// Inside a transaction already (an operation of several writes): a savepoint, so this part can still be undone alone.
	if (db_.handle() && !sqlite3_get_autocommit(db_.handle())) {
		static int counter = 0;
		savepoint_ = "_dbt_sp_" + std::to_string(++counter);
		began_ = db_.exec("SAVEPOINT " + savepoint_);
	}
	else began_ = db_.exec("BEGIN IMMEDIATE");
}
EncryptedDatabase::Transaction::~Transaction() { if (began_ && !done_) rollback(); }

bool EncryptedDatabase::Transaction::commit() {
	if (!began_ || done_) return false;
	if (db_.exec(savepoint_.empty() ? std::string("COMMIT") : "RELEASE " + savepoint_)) { done_ = true; return true; }
	rollback(); // a failed COMMIT (e.g. busy) leaves the transaction open: end it
	return false;
}

void EncryptedDatabase::Transaction::rollback() {
	if (!began_ || done_) return;
	done_ = true;
	if (!db_.handle() || sqlite3_get_autocommit(db_.handle())) return;
	if (savepoint_.empty()) db_.exec("ROLLBACK");
	else db_.exec("ROLLBACK TO " + savepoint_ + "; RELEASE " + savepoint_); // the outer transaction goes on
}
