/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

/*!
 * \file Database.h
 * \brief Minimal RAII wrapper around one SQLite database file (SQLite3 Multiple Ciphers).
 *
 *     Database db;
 *     db.open(file, EncryptedDatabase::Mode::Create);
 *     db.exec("CREATE TABLE IF NOT EXISTS events(time_ms INTEGER, text TEXT)");
 *     EncryptedDatabase::Statement ins(db, "INSERT INTO events VALUES(?, ?)");
 *     ins.bind(1, nowMs).bind(2, "started");
 *     ins.run();
 *
 * Opened in WAL mode with a busy timeout, so a reader (e.g. an export) does not block the writer - or,
 * for files in a shared network folder opened by several PCs (an environment), in the rollback
 * journal (Journal::Rollback): WAL needs memory shared by the processes of ONE machine and is not
 * safe over SMB. The rollback journal also makes one transaction over several attached files atomic.
 * open() can be given a key: the whole file (pages, journal, WAL) is then encrypted in the chosen
 * format; a wrong key is reported as OpenError::WrongKey. Temporary tables and indices are kept in
 * memory (never written in clear).
 *
 * SQL injection: VALUES are always bound with Statement::bind() - never pasted into the SQL text.
 * Names of tables and columns cannot be bound: quoteIdentifier() makes any name safe to paste, and the
 * callers only accept names that exist in the database's own schema (see Schema.h).
 *
 * Keys are handed to SQLite through sqlite3_key() only, never as SQL text, so no key can reach the
 * log; error messages carry at most the first characters of the SQL (never bound values).
 *
 * One connection may be used from several threads (SQLite's default "serialized" mode), but a
 * Statement belongs to one thread at a time. Text is UTF-8: pass wxString::utf8_string(), read back
 * with wxString::FromUTF8().
 */
/*!
 * \brief One SQLite database connection (see the file comment for an example).
 */
class EncryptedDatabase {
public:
	EncryptedDatabase() = default;
	/*! \brief Closes the database if open. */
	~EncryptedDatabase();
	EncryptedDatabase(const EncryptedDatabase&) = delete;
	EncryptedDatabase& operator=(const EncryptedDatabase&) = delete;

	/*! \brief How the file is encrypted. */
	enum class Cipher {
		SqlCipher4, /*!< AES-256-CBC + HMAC-SHA512, PBKDF2-SHA512 256000 rounds (SQLCipher 4, DB Browser for SQLite) */
		SqlCipher3, /*!< SQLCipher 3 (HMAC-SHA1, 64000 rounds) */
		SqlCipher2, /*!< SQLCipher 2 (HMAC-SHA1, 4000 rounds) */
		SqlCipher1, /*!< SQLCipher 1 (no HMAC, 4000 rounds) */
		ChaCha20,   /*!< ChaCha20-Poly1305 (SQLite3 Multiple Ciphers' default) */
		Aes256,     /*!< AES-256-CBC of SQLite3 Multiple Ciphers / wxSQLite3 */
		Aes128,     /*!< AES-128-CBC of wxSQLite3 (older) */
		Rc4,        /*!< RC4 of System.Data.SQLite (legacy, weak - only to read old files) */
		Ascon128,   /*!< Ascon-128 (SQLite3 Multiple Ciphers) */
		Aegis       /*!< AEGIS (SQLite3 Multiple Ciphers) */
	};
	/*! \brief Every cipher, in the order open() tries them when the expected one does not match. */
	/*! \brief The modern formats offered for new protected databases (the others are for reading existing files). */
	static constexpr Cipher kStrongCiphers[] = { Cipher::SqlCipher4, Cipher::ChaCha20, Cipher::Aes256 };
	static constexpr Cipher kAllCiphers[] = { Cipher::SqlCipher4, Cipher::ChaCha20, Cipher::Aes256, Cipher::SqlCipher3,
		Cipher::SqlCipher2, Cipher::SqlCipher1, Cipher::Aes128, Cipher::Ascon128, Cipher::Aegis, Cipher::Rc4 };
	/*! \brief The text saved in the settings: "sqlcipher4", "chacha20", ... */
	static const char* cipherId(Cipher cipher);
	/*! \brief The cipher of a saved text (anything unknown: SqlCipher4). */
	static Cipher parseCipher(const std::string& id);

	/*! \brief How changes are journaled (see the file comment). */
	enum class Journal {
		Wal,      /*!< write-ahead log: one PC (the default) */
		Rollback, /*!< rollback journal (journal_mode=DELETE): files shared over the network, atomic multi-file commits */
		Keep      /*!< leave the file's journal as it is (to look at a file before deciding) */
	};
	/*! \brief The journal used by the next open() (and by the companions and rekey()). Kept until changed. */
	void setJournal(Journal journal) { journal_ = journal; }
	/*! \brief The journal in use. */
	Journal journal() const { return journal_; }
	/*! \brief Busy timeout of the WAL journal (ms). */
	static constexpr int kBusyTimeoutWalMs = 3000;
	/*! \brief Busy timeout of the rollback journal (ms): writers wait for each other over the network. */
	static constexpr int kBusyTimeoutRollbackMs = 15000;

	/*! \brief Whether open() may create the file. */
	enum class Mode {
		OpenExisting, /*!< the file must exist (a mistyped path is an error, never a new empty database) */
		Create        /*!< created if missing */
	};

	/*! \brief Why open() failed. */
	enum class OpenError {
		None,       /*!< opened (or never tried) */
		NotFound,   /*!< Mode::OpenExisting and the file does not exist */
		CannotOpen, /*!< the file could not be opened / created */
		WrongKey    /*!< the key does not open the file (or the file is not a database) */
	};

	/*!
	 * \brief Opens the database file, in the journal of setJournal() (WAL with a 3 s busy timeout by default).
	 * \param file   path of the database file.
	 * \param mode   Mode::OpenExisting refuses a missing file.
	 * \param key    the passphrase bytes handed to sqlite3_key(), nullptr to open without encryption.
	 * \param keyLen length of key in bytes.
	 * \param cipher the format wanted.
	 * \param tryOtherCiphers false: only this format is tried (a wrong key / other format gives OpenError::WrongKey).
	 *               true: if the file does not open in this format, every other format is tried with the same key.
	 * \param convertToWanted with tryOtherCiphers: a file found in another format is re-encrypted in cipher.
	 * \return false (and logs why; see openError()) if it cannot be opened or the key is wrong.
	 */
	bool open(const std::filesystem::path& file, Mode mode, const char* key = nullptr, int keyLen = 0,
		Cipher cipher = Cipher::SqlCipher4, bool tryOtherCiphers = false, bool convertToWanted = true);
	/*!
	 * \brief A database file opened together with the main one (ATTACH ... AS schema), encrypted with
	 * the same key and format: created if missing, encrypted if found plain, re-keyed with the main one.
	 */
	struct Companion {
		std::string schema;           /*!< name in SQL ("ops") */
		std::filesystem::path file;   /*!< the file */
	};
	/*! \brief The companions attached by the next open() (and kept until changed). */
	void setCompanions(std::vector<Companion> companions) { companions_ = std::move(companions); }
	/*! \brief true if open() was asked to attach the companion of this schema. */
	bool wantsCompanion(const std::string& schema) const {
		for (const Companion& c : companions_) if (c.schema == schema) return true;
		return false;
	}
	/*! \brief true if the companion schema was attached by the last open() (or by attach()). */
	bool attached(const std::string& schema) const;
	/*!
	 * \brief Attaches another database file with ITS OWN key and format (ATTACH ... KEY ?, the key bound as a
	 * value): e.g. another database of an environment, for relations between files. Unlike the companions,
	 * it is never re-keyed by rekey(). Uses the journal of setJournal(). \return false (logged) if the file
	 * is missing or the key does not open it.
	 */
	bool attach(const std::filesystem::path& file, const std::string& schema, const char* key, int keyLen, Cipher cipher);
	/*! \brief Detaches a file attached by attach(). */
	void detach(const std::string& schema);

	/*! \brief The format of the open database (meaningless if not encrypted). */
	Cipher cipher() const { return cipher_; }
	/*! \brief true if the open database is encrypted. */
	bool encrypted() const { return encrypted_; }
	/*! \brief Why the last open() failed (None after a successful one). */
	OpenError openError() const { return openError_; }
	/*!
	 * \brief Changes the key of the open database: encrypts it (if it was not encrypted) or re-encrypts
	 * every page with the new key - in the format the database has (or in newCipher, which converts it).
	 * key = nullptr / keyLen = 0 removes the encryption. WAL mode is left for the operation and restored.
	 * \return false (and logs why) on error; the database is then unchanged.
	 */
	bool rekey(const char* key, int keyLen) { return rekey(key, keyLen, cipher_); }
	/*! \brief As above, changing the format to newCipher. */
	bool rekey(const char* key, int keyLen, Cipher newCipher);
	/*! \brief true if file starts with the plain "SQLite format 3" header, i.e. it is not encrypted. */
	static bool isPlainFile(const std::filesystem::path& file);
	/*! \brief true if this build of SQLite3 Multiple Ciphers knows cipher. */
	static bool cipherAvailable(Cipher cipher);
	/*! \brief Closes the database (does nothing if not open). */
	void close();
	/*! \brief true while a database is open. */
	bool isOpen() const { return db_ != nullptr; }
	/*! \brief The raw sqlite3 handle, for SQLite functions this class does not wrap. */
	sqlite3* handle() const { return db_; }
	/*! \brief The path given to open(). */
	const std::filesystem::path& file() const { return file_; }

	/*! \brief Runs one or more statements without results. Logs and returns false on error. */
	bool exec(const std::string& sql);
	/*! \brief Row id of the last INSERT on this connection. */
	int64_t lastInsertId() const;
	/*! \brief SQLite's message for the last error on this connection. */
	std::string lastError() const;
	/*! \brief SQLite's extended result code of the last error (SQLITE_CONSTRAINT_UNIQUE, ...). */
	int lastErrorCode() const;

	/*! \brief name as an SQL identifier: in double quotes, inner quotes doubled - safe to paste into SQL. */
	static std::string quoteIdentifier(const std::string& name);
	/*! \brief text as an SQL string literal: in single quotes, inner quotes doubled (only for generated scripts). */
	static std::string quoteLiteral(const std::string& text);
	/*! \brief sql shortened for a log line (first 120 characters). */
	static std::string forLog(const std::string& sql);

	/*!
	 * \brief Makes this connection refuse everything but reading (for SQL typed by the user): writes,
	 * ATTACH, PRAGMA, schema changes and loading extensions are denied by an authorizer. readOnly = false
	 * removes the guard.
	 */
	void setReadOnlyGuard(bool readOnly);
	/*!
	 * \brief An auditor's connection: SQLite itself refuses every change of data and
	 * every DROP / ALTER, except the operations log (schema "ops"), TEMP objects and the requests of the ledger (a
	 * print authorization is asked there). Stays on until close() or setAuditGuard(false); setReadOnlyGuard(false)
	 * goes back to it.
	 */
	void setAuditGuard(bool on);
	bool auditGuard() const { return auditGuard_; }
	/*!
	 * \brief Columns of tables of "main" this connection never reads (a table of sensitive data): SQLite returns
	 * NULL for them, whatever reads them - the program, SQL typed by the user, statistics, exports. Keys and values
	 * lowercase (table -> columns); empty = none.
	 */
	void setHiddenGuard(std::map<std::string, std::set<std::string>> hidden);
	/*! \brief true if column of table (main) is hidden by setHiddenGuard(). */
	bool hiddenByGuard(const std::string& table, const std::string& column) const;

	/*! \brief A prepared statement: bind (1-based), then run() once or step() through the rows. */
	class Statement {
	public:
		/*!
		 * \brief Prepares sql on db. Check ok() - a syntax error is logged and leaves it unusable.
		 * \param db  an open database.
		 * \param sql one SQL statement, with ? placeholders for bind().
		 */
		Statement(EncryptedDatabase& db, const std::string& sql);
		/*! \brief Finalizes the statement. */
		~Statement();
		Statement(const Statement&) = delete;
		Statement& operator=(const Statement&) = delete;

		/*! \brief true if the statement was prepared successfully. */
		bool ok() const { return stmt_ != nullptr; }
		/*! \brief SQLite's message if preparing failed. */
		const std::string& prepareError() const { return prepareError_; }
		/*! \brief true if the statement does not write (sqlite3_stmt_readonly). */
		bool readOnly() const;
		/*! \brief Binds an integer to placeholder index (1-based); returns *this for chaining. */
		Statement& bind(int index, int64_t value);
		/*! \brief Binds an int to placeholder index (1-based). */
		Statement& bind(int index, int value) { return bind(index, static_cast<int64_t>(value)); }
		/*! \brief Binds a floating-point value to placeholder index (1-based). */
		Statement& bind(int index, double value);
		/*! \brief Binds UTF-8 text to placeholder index (1-based); the text is copied. */
		Statement& bind(int index, const std::string& utf8);
		/*! \brief Binds UTF-8 text to placeholder index (1-based); nullptr binds "". */
		Statement& bind(int index, const char* utf8) { return bind(index, std::string(utf8 ? utf8 : "")); }
		/*! \brief Binds SQL NULL to placeholder index (1-based). */
		Statement& bindNull(int index);
		/*! \brief Binds bytes (a BLOB) to placeholder index (1-based); the bytes are copied. */
		Statement& bindBlob(int index, const std::string& bytes);

		/*! \brief Next row: true while a row is available, false when done (or on error, logged). */
		bool step();
		/*! \brief Executes a statement that returns no rows; resets it so it can be bound and run again. */
		bool run();
		/*! \brief Rewinds the statement and clears its bindings, ready to bind and run again. */
		void reset();
		/*! \brief true if the last step() / run() failed (not just "no more rows"). */
		bool failed() const { return failed_; }

		/*! \brief Number of result columns. */
		int columnCount() const;
		/*! \brief Name of result column (0-based). */
		std::string columnName(int column) const;
		/*! \brief Integer value of column (0-based) of the current row. */
		int64_t columnInt(int column) const;
		/*! \brief Floating-point value of column (0-based) of the current row. */
		double columnDouble(int column) const;
		/*! \brief UTF-8 text of column (0-based) of the current row ("" for NULL). */
		std::string columnText(int column) const;
		/*! \brief true if column (0-based) of the current row is NULL. */
		bool columnIsNull(int column) const;
		/*! \brief true if column (0-based) of the current row holds a text (not a number, a BLOB or NULL). */
		bool columnIsText(int column) const;
		/*! \brief The bytes of a BLOB column (0-based) of the current row ("" for NULL). */
		std::string columnBlob(int column) const;

	private:
		EncryptedDatabase& db_;
		sqlite3_stmt* stmt_ = nullptr;
		std::string prepareError_;
		bool failed_ = false;
	};

	/*!
	 * \brief BEGIN on construction; ROLLBACK on destruction unless commit() succeeded. Much faster for
	 * many inserts, and all-or-nothing. A failed COMMIT is rolled back at once, so the connection never
	 * stays inside a transaction. Started inside another transaction it is a SAVEPOINT: commit() releases
	 * it into the outer transaction (which still decides), rollback() undoes only this part.
	 */
	class Transaction {
	public:
		/*! \brief Starts a transaction on db (BEGIN IMMEDIATE: takes the write lock now, or fails now). */
		explicit Transaction(EncryptedDatabase& db);
		/*! \brief Rolls back unless commit() succeeded. */
		~Transaction();
		Transaction(const Transaction&) = delete;
		Transaction& operator=(const Transaction&) = delete;
		/*! \brief true if BEGIN worked. */
		bool active() const { return began_ && !done_; }
		/*! \brief Commits the transaction; returns false (and rolls back) if COMMIT failed. */
		bool commit();
		/*! \brief Rolls back now. */
		void rollback();
	private:
		EncryptedDatabase& db_;
		bool began_ = false;
		bool done_ = false;
		std::string savepoint_; //!< "" = the outer transaction
	};

private:
	void attachCompanions(const char* key, int keyLen);

	sqlite3* db_ = nullptr;
	std::filesystem::path file_;
	std::vector<Companion> companions_;
	std::vector<std::string> attached_;   //!< companions (same key as main)
	std::vector<std::string> foreign_;    //!< attach(): other files with their own keys
	Journal journal_ = Journal::Wal;
	OpenError openError_ = OpenError::None;
	Cipher cipher_ = Cipher::SqlCipher4;
	bool encrypted_ = false;
	bool auditGuard_ = false;
	bool readOnlyGuard_ = false;
	std::map<std::string, std::set<std::string>> hiddenGuard_; //!< setHiddenGuard()
	friend int guardAuthorizer(void*, int, const char*, const char*, const char*, const char*);
	void installAuthorizer();
};
