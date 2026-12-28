/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

/*!
 * \file KeyStore.cpp
 * \brief Implementation of KeyStore.h.
 */

#include "KeyStore.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <set>
#include <sodium.h>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#pragma comment(lib, "Normaliz.lib")
#else
#include <unistd.h>
#endif

namespace KeyStore {

namespace {
	constexpr char kMagic[8] = { 'T', 'O', 'M', 'K', 'E', 'Y', 'S', '1' };
	constexpr uint16_t kVersion1 = 1;    // admin + recovery
	constexpr uint16_t kVersion2 = 2;    // + account slots
	constexpr uint16_t kAdVersion = 1;   // the version in the associated data: unchanged, so slots survive 1 <-> 2
	constexpr uint8_t kSlotAdmin = 1;
	constexpr uint8_t kSlotRecovery = 2;
	constexpr uint8_t kSlotAccount = 3;
	constexpr uint8_t kKdfArgon2id13 = 1;
	constexpr size_t kSaltLen = crypto_pwhash_SALTBYTES;                       // 16
	constexpr size_t kNonceLen = crypto_aead_xchacha20poly1305_ietf_NPUBBYTES; // 24
	constexpr size_t kWrappedLen = kKeyLen + crypto_aead_xchacha20poly1305_ietf_ABYTES; // 48
	constexpr size_t kDbIdLen = 16;
	constexpr size_t kAccountIdLen = 16;
	constexpr size_t kHeaderLen = 8 + 2 + kDbIdLen + 1;      // version 1
	constexpr size_t kHeaderLen2 = 8 + 2 + kDbIdLen + 2;     // version 2
	constexpr size_t kSlotLen = 1 + 1 + 8 + 8 + kSaltLen + kNonceLen + kWrappedLen;
	constexpr size_t kSlotLen2 = kSlotLen + kAccountIdLen;
	constexpr size_t kMaxSlots2 = kMaxAccountSlots + 2;
	constexpr size_t kMaxFileLen = kHeaderLen2 + kMaxSlots2 * kSlotLen2;
	// A tampered file must not make us allocate gigabytes before the authentication can fail.
	constexpr unsigned long long kMaxOps = 50;
	constexpr unsigned long long kMaxMem = 1ull << 30;
	constexpr char kCrockford[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

	struct Slot {
		uint8_t type = 0;
		uint8_t kdf = kKdfArgon2id13;
		uint64_t ops = 0;
		uint64_t mem = 0;
		std::array<uint8_t, kAccountIdLen> account{}; // account slots only
		std::array<uint8_t, kSaltLen> salt{};
		std::array<uint8_t, kNonceLen> nonce{};
		std::array<uint8_t, kWrappedLen> wrapped{};
	};

	struct File {
		std::array<uint8_t, kDbIdLen> dbId{};
		std::vector<Slot> slots;
		Slot* find(uint8_t type) { for (Slot& s : slots) if (s.type == type) return &s; return nullptr; }
		Slot* findAccount(const std::array<uint8_t, kAccountIdLen>& id) {
			for (Slot& s : slots) if (s.type == kSlotAccount && s.account == id) return &s;
			return nullptr;
		}
		size_t accounts() const { size_t n = 0; for (const Slot& s : slots) n += s.type == kSlotAccount; return n; }
		/*! \brief Version 2 only while there are account slots: database key files stay readable by older builds. */
		uint16_t version() const { return accounts() ? kVersion2 : kVersion1; }
	};

	/*! \brief The account id of a name: trimmed, ASCII lowercase (as SQLite's NOCASE), BLAKE2b keyed with the file's db_id. */
	bool accountId(const File& f, const std::string& name, std::array<uint8_t, kAccountIdLen>& id) {
		size_t b = 0, e = name.size();
		auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
		while (b < e && space(name[b])) ++b;
		while (e > b && space(name[e - 1])) --e;
		if (b == e) return false;
		std::string canonical = name.substr(b, e - b);
		for (char& c : canonical) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
		return crypto_generichash(id.data(), id.size(), reinterpret_cast<const unsigned char*>(canonical.data()), canonical.size(),
			f.dbId.data(), f.dbId.size()) == 0;
	}

	void putLe(std::vector<uint8_t>& out, uint64_t v, int bytes) {
		for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
	}
	uint64_t getLe(const uint8_t* p, int bytes) {
		uint64_t v = 0;
		for (int i = 0; i < bytes; ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
		return v;
	}

	/*! \brief Associated data: what is authenticated with the wrapped DEK (not the nonce, not the ciphertext). */
	std::vector<uint8_t> associatedData(const File& f, const Slot& s) {
		std::vector<uint8_t> ad(kMagic, kMagic + sizeof kMagic);
		putLe(ad, kAdVersion, 2);
		ad.insert(ad.end(), f.dbId.begin(), f.dbId.end());
		ad.push_back(s.type);
		ad.push_back(s.kdf);
		putLe(ad, s.ops, 8);
		putLe(ad, s.mem, 8);
		ad.insert(ad.end(), s.salt.begin(), s.salt.end());
		if (s.type == kSlotAccount) ad.insert(ad.end(), s.account.begin(), s.account.end());
		return ad;
	}

	std::vector<uint8_t> serialize(const File& f) {
		const uint16_t version = f.version();
		std::vector<uint8_t> out(kMagic, kMagic + sizeof kMagic);
		putLe(out, version, 2);
		out.insert(out.end(), f.dbId.begin(), f.dbId.end());
		putLe(out, f.slots.size(), version == kVersion1 ? 1 : 2);
		for (const Slot& s : f.slots) {
			out.push_back(s.type);
			out.push_back(s.kdf);
			putLe(out, s.ops, 8);
			putLe(out, s.mem, 8);
			if (version == kVersion2) out.insert(out.end(), s.account.begin(), s.account.end());
			out.insert(out.end(), s.salt.begin(), s.salt.end());
			out.insert(out.end(), s.nonce.begin(), s.nonce.end());
			out.insert(out.end(), s.wrapped.begin(), s.wrapped.end());
		}
		return out;
	}

	Result parse(const std::vector<uint8_t>& in, File& f) {
		if (in.size() < kHeaderLen || std::memcmp(in.data(), kMagic, sizeof kMagic) != 0) return Result::Corrupt;
		const uint16_t version = static_cast<uint16_t>(getLe(in.data() + 8, 2));
		if (version != kVersion1 && version != kVersion2) return Result::Corrupt;
		const bool v2 = version == kVersion2;
		const size_t headerLen = v2 ? kHeaderLen2 : kHeaderLen;
		const size_t slotLen = v2 ? kSlotLen2 : kSlotLen;
		if (in.size() < headerLen) return Result::Corrupt;
		std::memcpy(f.dbId.data(), in.data() + 10, kDbIdLen);
		const size_t count = static_cast<size_t>(getLe(in.data() + 10 + kDbIdLen, v2 ? 2 : 1));
		if (count == 0 || count > (v2 ? kMaxSlots2 : 8) || in.size() != headerLen + count * slotLen) return Result::Corrupt;
		f.slots.clear();
		const uint8_t* p = in.data() + headerLen;
		int admins = 0, recoveries = 0;
		for (size_t i = 0; i < count; ++i, p += slotLen) {
			Slot s;
			s.type = p[0];
			s.kdf = p[1];
			s.ops = getLe(p + 2, 8);
			s.mem = getLe(p + 10, 8);
			const uint8_t* q = p + 18;
			if (v2) { std::memcpy(s.account.data(), q, kAccountIdLen); q += kAccountIdLen; }
			std::memcpy(s.salt.data(), q, kSaltLen);
			std::memcpy(s.nonce.data(), q + kSaltLen, kNonceLen);
			std::memcpy(s.wrapped.data(), q + kSaltLen + kNonceLen, kWrappedLen);
			if (s.kdf != kKdfArgon2id13 || s.ops < 1 || s.ops > kMaxOps || s.mem < crypto_pwhash_MEMLIMIT_MIN || s.mem > kMaxMem)
				return Result::Corrupt;
			switch (s.type) {
			case kSlotAdmin: ++admins; break;
			case kSlotRecovery: ++recoveries; break;
			case kSlotAccount: if (!v2 || f.findAccount(s.account)) return Result::Corrupt; break; // one slot per account
			default: return Result::Corrupt;
			}
			if (s.type != kSlotAccount && std::any_of(s.account.begin(), s.account.end(), [](uint8_t b) { return b != 0; })) return Result::Corrupt;
			f.slots.push_back(s);
		}
		if (admins > 1 || recoveries > 1) return Result::Corrupt;
		if (v2 && f.accounts() == 0) return Result::Corrupt; // version 2 is written only with account slots
		return Result::Ok;
	}

	Result readFile(const std::filesystem::path& path, File& f) {
		std::error_code ec;
		if (!std::filesystem::exists(path, ec)) return Result::NoKeystore;
#ifdef _WIN32
		std::FILE* fp = _wfopen(path.c_str(), L"rb");
#else
		std::FILE* fp = std::fopen(path.c_str(), "rb");
#endif
		if (!fp) return Result::IoError;
		std::vector<uint8_t> bytes;
		uint8_t buffer[4096];
		size_t n;
		while ((n = std::fread(buffer, 1, sizeof buffer, fp)) > 0 && bytes.size() <= kMaxFileLen) bytes.insert(bytes.end(), buffer, buffer + n);
		std::fclose(fp);
		return parse(bytes, f);
	}

	/*! \brief Temporary file, flush to disk, then replace target - a crash never leaves half a key file. */
	Result writeFile(const std::filesystem::path& target, const File& f) {
		const std::vector<uint8_t> bytes = serialize(f);
		std::filesystem::path temp = target;
		temp += ".tmp";
#ifdef _WIN32
		std::FILE* fp = _wfopen(temp.c_str(), L"wb");
#else
		std::FILE* fp = std::fopen(temp.c_str(), "wb");
#endif
		if (!fp) return Result::IoError;
		bool ok = std::fwrite(bytes.data(), 1, bytes.size(), fp) == bytes.size() && std::fflush(fp) == 0;
#ifdef _WIN32
		ok = ok && _commit(_fileno(fp)) == 0;
#else
		ok = ok && fsync(fileno(fp)) == 0;
#endif
		ok = (std::fclose(fp) == 0) && ok;
		if (!ok) { std::error_code ec; std::filesystem::remove(temp, ec); return Result::IoError; }
#ifdef _WIN32
		if (!MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return Result::IoError;
#else
		std::error_code ec;
		std::filesystem::rename(temp, target, ec);
		if (ec) return Result::IoError;
#endif
		return Result::Ok;
	}

	bool deriveKek(SecureBytes& kek, const uint8_t* secret, size_t secretLen, const Slot& s) {
		kek = SecureBytes(kKeyLen);
		if (!kek.data()) return false;
		return crypto_pwhash(kek.data(), kKeyLen, reinterpret_cast<const char*>(secret), secretLen, s.salt.data(),
			s.ops, static_cast<size_t>(s.mem), crypto_pwhash_ALG_ARGON2ID13) == 0;
	}

	/*! \brief Fills slot s: new salt, the cost, KEK from the secret, new nonce, DEK wrapped. */
	bool wrapSlot(const File& f, Slot& s, uint8_t type, const KdfCost& cost, const uint8_t* secret, size_t secretLen, const SecureBytes& dek) {
		s.type = type;
		s.kdf = kKdfArgon2id13;
		s.ops = cost.opslimit;
		s.mem = cost.memlimit;
		randombytes_buf(s.salt.data(), s.salt.size());
		SecureBytes kek;
		if (!deriveKek(kek, secret, secretLen, s)) return false;
		randombytes_buf(s.nonce.data(), s.nonce.size()); // a new nonce at every wrap
		const std::vector<uint8_t> ad = associatedData(f, s);
		unsigned long long clen = 0;
		return crypto_aead_xchacha20poly1305_ietf_encrypt(s.wrapped.data(), &clen, dek.data(), kKeyLen, ad.data(), ad.size(),
			nullptr, s.nonce.data(), kek.data()) == 0;
	}

	/*! \brief false = wrong secret OR tampered file (the tag does not verify). */
	Result unwrapSlot(const File& f, const Slot& s, const uint8_t* secret, size_t secretLen, SecureBytes& dek) {
		SecureBytes kek;
		if (!deriveKek(kek, secret, secretLen, s)) return Result::CryptoError;
		SecureBytes out(kKeyLen);
		if (!out.data()) return Result::CryptoError;
		const std::vector<uint8_t> ad = associatedData(f, s);
		unsigned long long mlen = 0;
		if (crypto_aead_xchacha20poly1305_ietf_decrypt(out.data(), &mlen, nullptr, s.wrapped.data(), s.wrapped.size(),
			ad.data(), ad.size(), s.nonce.data(), kek.data()) != 0 || mlen != kKeyLen)
			return Result::WrongSecret;
		dek = std::move(out);
		return Result::Ok;
	}

	/*! \brief The slots of a fresh file for dek. */
	Result buildFile(File& f, const KdfCost& adminCost, const KdfCost& recoveryCost, const SecureBytes& dek,
		const std::string& adminPassword, std::string& recoveryText) {
		f.slots.assign(2, Slot());
		const SecureBytes recovery = decodeRecoveryKey(recoveryText = newRecoveryKey());
		if (!recovery.data()) return Result::CryptoError;
		if (!wrapSlot(f, f.slots[0], kSlotAdmin, adminCost, reinterpret_cast<const uint8_t*>(adminPassword.data()), adminPassword.size(), dek)
			|| !wrapSlot(f, f.slots[1], kSlotRecovery, recoveryCost, recovery.data(), recovery.size(), dek))
			return Result::CryptoError;
		return Result::Ok;
	}

	std::vector<uint32_t> codePoints(const std::string& s) {
		std::vector<uint32_t> out;
		for (size_t i = 0; i < s.size();) {
			const uint8_t c = static_cast<uint8_t>(s[i]);
			const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
			uint32_t cp = n == 1 ? c : (c & (0xFF >> (n + 1)));
			for (int k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<uint8_t>(s[i + k]) & 0x3F);
			out.push_back(cp);
			i += n;
		}
		return out;
	}
}

// --- SecureBytes ---

SecureBytes::SecureBytes(size_t size) {
	if (!init()) return;
	data_ = static_cast<uint8_t*>(sodium_malloc(size));
	if (data_) { size_ = size; sodium_memzero(data_, size_); }
}
SecureBytes::~SecureBytes() { reset(); }
SecureBytes::SecureBytes(SecureBytes&& o) noexcept : data_(o.data_), size_(o.size_) { o.data_ = nullptr; o.size_ = 0; }
SecureBytes& SecureBytes::operator=(SecureBytes&& o) noexcept {
	if (this != &o) { reset(); data_ = o.data_; size_ = o.size_; o.data_ = nullptr; o.size_ = 0; }
	return *this;
}
void SecureBytes::reset() {
	if (data_) sodium_free(data_);
	data_ = nullptr;
	size_ = 0;
}

// --- helpers ---

KdfCost moderateCost() { return { crypto_pwhash_OPSLIMIT_MODERATE, crypto_pwhash_MEMLIMIT_MODERATE }; }
KdfCost interactiveCost() { return { crypto_pwhash_OPSLIMIT_INTERACTIVE, crypto_pwhash_MEMLIMIT_INTERACTIVE }; }
KdfCost minimumCost() { return { crypto_pwhash_OPSLIMIT_MIN, crypto_pwhash_MEMLIMIT_MIN }; }

bool init() { return sodium_init() >= 0; }

void randomBytes(void* out, size_t size) { if (init()) randombytes_buf(out, size); }

void wipe(std::string& secret) {
	if (!secret.empty()) sodium_memzero(&secret[0], secret.size());
	secret.clear();
}

std::string normalizePassword(const std::string& utf8) {
#ifdef _WIN32
	if (utf8.empty()) return utf8;
	const int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
	if (wlen <= 0) return utf8;
	std::wstring wide(static_cast<size_t>(wlen), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &wide[0], wlen);
	std::wstring norm(static_cast<size_t>(wlen) * 2 + 8, L'\0'); // NFC never grows a string beyond this
	const int nlen = NormalizeString(NormalizationC, wide.data(), wlen, &norm[0], static_cast<int>(norm.size()));
	std::string out;
	if (nlen > 0) {
		const int blen = WideCharToMultiByte(CP_UTF8, 0, norm.data(), nlen, nullptr, 0, nullptr, nullptr);
		out.assign(static_cast<size_t>(blen), '\0');
		WideCharToMultiByte(CP_UTF8, 0, norm.data(), nlen, &out[0], blen, nullptr, nullptr);
	}
	SecureZeroMemory(&wide[0], wide.size() * sizeof(wchar_t));
	SecureZeroMemory(&norm[0], norm.size() * sizeof(wchar_t));
	return out.empty() ? utf8 : out;
#else
	return utf8;
#endif
}

size_t characterCount(const std::string& utf8) { return codePoints(utf8).size(); }

Result checkPasswordStrength(const std::string& utf8) {
	const std::vector<uint32_t> cps = codePoints(utf8);
	if (cps.size() < kMinPasswordLength) return Result::BadInput;
	if (std::set<uint32_t>(cps.begin(), cps.end()).size() < 5) return Result::BadInput; // "aaaaaaaaaaaaaa", "abababababab"
	return Result::Ok;
}

std::string newRecoveryKey() {
	uint8_t raw[kRecoveryBytes];
	randomBytes(raw, sizeof raw);
	SecureBytes bytes(kRecoveryBytes);
	std::memcpy(bytes.data(), raw, sizeof raw);
	sodium_memzero(raw, sizeof raw);
	return encodeRecoveryKey(bytes);
}

std::string encodeRecoveryKey(const SecureBytes& bytes) {
	std::string out;
	uint32_t buffer = 0;
	int bits = 0;
	int chars = 0;
	for (size_t i = 0; i < bytes.size(); ++i) {
		buffer = (buffer << 8) | bytes.data()[i];
		bits += 8;
		while (bits >= 5) {
			if (chars > 0 && chars % 4 == 0) out += '-';
			out += kCrockford[(buffer >> (bits - 5)) & 31];
			bits -= 5;
			++chars;
		}
		buffer &= (1u << bits) - 1;
	}
	return out;
}

SecureBytes decodeRecoveryKey(const std::string& typed) {
	SecureBytes bytes(kRecoveryBytes);
	if (!bytes.data()) return {};
	uint32_t buffer = 0;
	int bits = 0;
	size_t chars = 0;
	size_t written = 0;
	for (char raw : typed) {
		char c = raw;
		if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
		if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
		if (c == 'O') c = '0';
		if (c == 'I' || c == 'L') c = '1';
		const char* pos = c ? std::strchr(kCrockford, c) : nullptr;
		if (!pos) return {};
		buffer = (buffer << 5) | static_cast<uint32_t>(pos - kCrockford);
		bits += 5;
		++chars;
		if (bits >= 8) {
			if (written >= kRecoveryBytes) return {};
			bytes.data()[written++] = static_cast<uint8_t>((buffer >> (bits - 8)) & 0xFF);
			bits -= 8;
			buffer &= (1u << bits) - 1;
		}
	}
	if (chars != kRecoveryBytes * 8 / 5 || written != kRecoveryBytes) return {};
	return bytes;
}

SecureBytes dekKeyText(const SecureBytes& dek) {
	SecureBytes text(dek.size() * 2 + 1);
	if (!text.data() || !dek.data()) return {};
	sodium_bin2hex(reinterpret_cast<char*>(text.data()), text.size(), dek.data(), dek.size());
	return text;
}

// --- Store ---

bool Store::exists() const {
	std::error_code ec;
	return std::filesystem::exists(file_, ec);
}

Result Store::create(const std::string& adminPassword, SecureBytes& dek, std::string& recoveryKey) {
	if (!init()) return Result::CryptoError;
	if (adminPassword.empty()) return Result::BadInput;
	SecureBytes newDek(kKeyLen);
	if (!newDek.data()) return Result::CryptoError;
	randombytes_buf(newDek.data(), kKeyLen);
	File f;
	randombytes_buf(f.dbId.data(), f.dbId.size());
	const Result r = buildFile(f, adminCost_, recoveryCost_, newDek, adminPassword, recoveryKey);
	if (r != Result::Ok) return r;
	if (const Result w = writeFile(file_, f); w != Result::Ok) return w;
	dek = std::move(newDek);
	return Result::Ok;
}

Result Store::unlock(const std::string& adminPassword, SecureBytes& dek) {
	if (!init()) return Result::CryptoError;
	if (adminPassword.empty()) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	Slot* slot = f.find(kSlotAdmin);
	if (!slot) return Result::Corrupt;
	const Result r = unwrapSlot(f, *slot, reinterpret_cast<const uint8_t*>(adminPassword.data()), adminPassword.size(), dek);
	if (r != Result::Ok) return r;
	// A slot written with a lower cost than today's: re-wrap it stronger now that the password is known.
	if (slot->ops < adminCost_.opslimit || slot->mem < adminCost_.memlimit) {
		Slot upgraded = *slot;
		if (wrapSlot(f, upgraded, kSlotAdmin, adminCost_, reinterpret_cast<const uint8_t*>(adminPassword.data()), adminPassword.size(), dek)) {
			*slot = upgraded;
			writeFile(file_, f); // best effort: the unlock itself succeeded
		}
	}
	return Result::Ok;
}

Result Store::unlockWithRecovery(const std::string& recoveryKey, SecureBytes& dek) {
	if (!init()) return Result::CryptoError;
	const SecureBytes recovery = decodeRecoveryKey(recoveryKey);
	if (!recovery.data()) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	const Slot* slot = f.find(kSlotRecovery);
	if (!slot) return Result::Corrupt;
	return unwrapSlot(f, *slot, recovery.data(), recovery.size(), dek);
}

Result Store::setAdminPassword(const SecureBytes& dek, const std::string& newPassword) {
	if (!init()) return Result::CryptoError;
	if (newPassword.empty() || dek.size() != kKeyLen) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	Slot* slot = f.find(kSlotAdmin);
	if (!slot) return Result::Corrupt;
	Slot fresh;
	if (!wrapSlot(f, fresh, kSlotAdmin, adminCost_, reinterpret_cast<const uint8_t*>(newPassword.data()), newPassword.size(), dek))
		return Result::CryptoError;
	*slot = fresh;
	return writeFile(file_, f);
}

Result Store::setNewRecoveryKey(const SecureBytes& dek, std::string& recoveryKey) {
	if (!init()) return Result::CryptoError;
	if (dek.size() != kKeyLen) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	Slot* slot = f.find(kSlotRecovery);
	if (!slot) return Result::Corrupt;
	const std::string text = newRecoveryKey();
	const SecureBytes recovery = decodeRecoveryKey(text);
	Slot fresh;
	if (!recovery.data() || !wrapSlot(f, fresh, kSlotRecovery, recoveryCost_, recovery.data(), recovery.size(), dek)) return Result::CryptoError;
	*slot = fresh;
	if (const Result w = writeFile(file_, f); w != Result::Ok) return w;
	recoveryKey = text;
	return Result::Ok;
}

Result Store::writeRotated(const std::filesystem::path& target, const SecureBytes& newDek,
	const std::string& newAdminPassword, std::string& recoveryKey) const {
	if (!init()) return Result::CryptoError;
	if (newAdminPassword.empty() || newDek.size() != kKeyLen) return Result::BadInput;
	File f;
	randombytes_buf(f.dbId.data(), f.dbId.size()); // a new key file identity: the old slots can never be mixed in
	const Result r = buildFile(f, adminCost_, recoveryCost_, newDek, newAdminPassword, recoveryKey);
	if (r != Result::Ok) return r;
	return writeFile(target, f);
}

Result Store::setAccountPassword(const SecureBytes& dek, const std::string& account, const std::string& password) {
	if (!init()) return Result::CryptoError;
	if (password.empty() || dek.size() != kKeyLen) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	std::array<uint8_t, kAccountIdLen> id{};
	if (!accountId(f, account, id)) return Result::BadInput;
	Slot fresh;
	fresh.account = id;
	if (!wrapSlot(f, fresh, kSlotAccount, adminCost_, reinterpret_cast<const uint8_t*>(password.data()), password.size(), dek))
		return Result::CryptoError;
	if (Slot* existing = f.findAccount(id)) *existing = fresh;
	else {
		if (f.accounts() >= kMaxAccountSlots) return Result::BadInput;
		f.slots.push_back(fresh);
	}
	return writeFile(file_, f);
}

Result Store::unlockAccount(const std::string& account, const std::string& password, SecureBytes& dek) {
	if (!init()) return Result::CryptoError;
	if (password.empty()) return Result::BadInput;
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	std::array<uint8_t, kAccountIdLen> id{};
	if (!accountId(f, account, id)) return Result::BadInput;
	Slot* slot = f.findAccount(id);
	if (!slot) {
		// The same work as a real attempt, so the time taken does not tell whether the account exists.
		Slot decoy;
		decoy.type = kSlotAccount;
		decoy.ops = adminCost_.opslimit;
		decoy.mem = adminCost_.memlimit;
		SecureBytes kek;
		deriveKek(kek, reinterpret_cast<const uint8_t*>(password.data()), password.size(), decoy);
		return Result::WrongSecret;
	}
	const Result r = unwrapSlot(f, *slot, reinterpret_cast<const uint8_t*>(password.data()), password.size(), dek);
	if (r != Result::Ok) return r;
	if (slot->ops < adminCost_.opslimit || slot->mem < adminCost_.memlimit) {
		Slot upgraded = *slot;
		if (wrapSlot(f, upgraded, kSlotAccount, adminCost_, reinterpret_cast<const uint8_t*>(password.data()), password.size(), dek)) {
			*slot = upgraded;
			writeFile(file_, f); // best effort: the unlock itself succeeded
		}
	}
	return Result::Ok;
}

Result Store::removeAccount(const std::string& account) {
	File f;
	if (const Result r = readFile(file_, f); r != Result::Ok) return r;
	std::array<uint8_t, kAccountIdLen> id{};
	if (!accountId(f, account, id)) return Result::BadInput;
	const auto it = std::find_if(f.slots.begin(), f.slots.end(), [&](const Slot& s) { return s.type == kSlotAccount && s.account == id; });
	if (it == f.slots.end()) return Result::BadInput;
	f.slots.erase(it);
	return writeFile(file_, f);
}

bool Store::hasAccount(const std::string& account) const {
	File f;
	std::array<uint8_t, kAccountIdLen> id{};
	return readFile(file_, f) == Result::Ok && accountId(f, account, id) && f.findAccount(id);
}

size_t Store::accountCount() const {
	File f;
	return readFile(file_, f) == Result::Ok ? f.accounts() : 0;
}

int Store::version() const {
	File f;
	return readFile(file_, f) == Result::Ok ? f.version() : 0;
}

Result Store::replaceWith(const std::filesystem::path& source) {
	std::error_code ec;
	if (!std::filesystem::exists(source, ec)) return Result::NoKeystore;
#ifdef _WIN32
	if (!MoveFileExW(source.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return Result::IoError;
#else
	std::filesystem::rename(source, file_, ec);
	if (ec) return Result::IoError;
#endif
	return Result::Ok;
}

void Store::remove() {
	std::error_code ec;
	std::filesystem::remove(file_, ec);
}

} // namespace KeyStore
