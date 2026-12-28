/*
 * Copyright (C) 2026 Coga Fation
 * SPDX-License-Identifier: LicenseRef-Proprietary-CogaFation
 * This file is part of wxHexLab - see LICENSE.md.
 */

/*!
 * \file Checksum.cpp
 * \brief Implementation of Checksum.h (algorithms written from their public specifications:
 *        RFC 1321 for MD5, FIPS 180-4 for SHA, the Rocksoft parameter model for the CRCs).
 */

#include "Checksum.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace hexlab {

namespace {

	// --- Simple sums ---------------------------------------------------------------------------

	template <typename T>
	class SumHasher : public Hasher {
	public:
		void update(const uint8_t* d, size_t n) override { for (size_t i = 0; i < n; ++i) sum_ = static_cast<T>(sum_ + d[i]); }
		std::vector<uint8_t> finish() override {
			std::vector<uint8_t> out(sizeof(T));
			for (size_t i = 0; i < sizeof(T); ++i) out[i] = static_cast<uint8_t>(sum_ >> (8 * (sizeof(T) - 1 - i)));
			return out;
		}
	private:
		T sum_ = 0;
	};

	class XorHasher : public Hasher {
	public:
		void update(const uint8_t* d, size_t n) override { for (size_t i = 0; i < n; ++i) x_ ^= d[i]; }
		std::vector<uint8_t> finish() override { return { x_ }; }
	private:
		uint8_t x_ = 0;
	};

	class Adler32Hasher : public Hasher {
	public:
		void update(const uint8_t* d, size_t n) override {
			for (size_t i = 0; i < n; ++i) { a_ = (a_ + d[i]) % 65521; b_ = (b_ + a_) % 65521; }
		}
		std::vector<uint8_t> finish() override {
			const uint32_t v = (b_ << 16) | a_;
			return { static_cast<uint8_t>(v >> 24), static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v) };
		}
	private:
		uint32_t a_ = 1, b_ = 0;
	};

	// --- CRC, any width up to 64 bits (Rocksoft model) ----------------------------------------

	uint64_t reflectBits(uint64_t v, int bits) {
		uint64_t r = 0;
		for (int i = 0; i < bits; ++i, v >>= 1) r = (r << 1) | (v & 1);
		return r;
	}

	class CrcHasher : public Hasher {
	public:
		CrcHasher(int width, uint64_t poly, uint64_t init, bool reflect, uint64_t xorOut)
			: width_(width), reflect_(reflect), xorOut_(xorOut) {
			mask_ = width == 64 ? ~0ull : ((1ull << width) - 1);
			if (reflect) {
				const uint64_t rpoly = reflectBits(poly, width);
				for (int b = 0; b < 256; ++b) {
					uint64_t c = static_cast<uint64_t>(b);
					for (int k = 0; k < 8; ++k) c = (c & 1) ? (c >> 1) ^ rpoly : c >> 1;
					table_[b] = c;
				}
				crc_ = reflectBits(init, width);
			} else {
				const uint64_t top = 1ull << (width - 1); // width >= 8 for every algorithm offered
				for (int b = 0; b < 256; ++b) {
					uint64_t c = static_cast<uint64_t>(b) << (width - 8);
					for (int k = 0; k < 8; ++k) c = (c & top) ? ((c << 1) ^ poly) & mask_ : (c << 1) & mask_;
					table_[b] = c;
				}
				crc_ = init & mask_;
			}
		}
		void update(const uint8_t* d, size_t n) override {
			if (reflect_) {
				for (size_t i = 0; i < n; ++i) crc_ = table_[(crc_ ^ d[i]) & 0xFF] ^ (crc_ >> 8);
			} else {
				for (size_t i = 0; i < n; ++i) crc_ = (table_[((crc_ >> (width_ - 8)) ^ d[i]) & 0xFF] ^ (crc_ << 8)) & mask_;
			}
		}
		std::vector<uint8_t> finish() override {
			const uint64_t v = (crc_ ^ xorOut_) & mask_;
			const int bytes = (width_ + 7) / 8;
			std::vector<uint8_t> out(static_cast<size_t>(bytes));
			for (int i = 0; i < bytes; ++i) out[static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * (bytes - 1 - i)));
			return out;
		}
	private:
		int width_;
		bool reflect_;
		uint64_t xorOut_;
		uint64_t mask_;
		uint64_t crc_ = 0;
		std::array<uint64_t, 256> table_{};
	};

	// --- Block hashes (MD5, SHA-1, SHA-256: 64-byte blocks; SHA-384/512: 128-byte blocks) -----

	template <size_t BlockSize, bool BigEndianLength>
	class BlockHasher : public Hasher {
	public:
		void update(const uint8_t* d, size_t n) override {
			total_ += n;
			while (n > 0) {
				const size_t take = std::min(n, BlockSize - used_);
				std::memcpy(block_.data() + used_, d, take);
				used_ += take; d += take; n -= take;
				if (used_ == BlockSize) { compress(block_.data()); used_ = 0; }
			}
		}
	protected:
		/*! \brief Pads (0x80, zeros, bit length) and compresses the last block(s). */
		void pad() {
			const uint64_t bits = total_ * 8;
			const size_t lengthBytes = BlockSize == 128 ? 16 : 8;
			uint8_t one = 0x80;
			update(&one, 1);
			const uint8_t zero = 0;
			while (used_ != BlockSize - lengthBytes) update(&zero, 1);
			uint8_t len[16] = {};
			for (int i = 0; i < 8; ++i) {
				const uint8_t b = static_cast<uint8_t>(bits >> (8 * i));
				if (BigEndianLength) len[lengthBytes - 1 - static_cast<size_t>(i)] = b; else len[i] = b;
			}
			update(len, lengthBytes);
		}
		virtual void compress(const uint8_t* block) = 0;
		std::array<uint8_t, BlockSize> block_{};
		size_t used_ = 0;
		uint64_t total_ = 0;
	};

	inline uint32_t rotl32(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
	inline uint32_t rotr32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
	inline uint64_t rotr64(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }

	class Md5Hasher : public BlockHasher<64, false> {
	public:
		std::vector<uint8_t> finish() override {
			pad();
			std::vector<uint8_t> out;
			for (uint32_t v : h_) for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
			return out;
		}
	private:
		void compress(const uint8_t* p) override {
			static const uint32_t K[64] = {
				0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
				0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
				0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
				0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
				0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
				0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
				0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
				0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
			static const int S[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
				5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
				4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
				6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
			uint32_t m[16];
			for (int i = 0; i < 16; ++i)
				m[i] = static_cast<uint32_t>(p[i * 4]) | (static_cast<uint32_t>(p[i * 4 + 1]) << 8) | (static_cast<uint32_t>(p[i * 4 + 2]) << 16) | (static_cast<uint32_t>(p[i * 4 + 3]) << 24);
			uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3];
			for (int i = 0; i < 64; ++i) {
				uint32_t f;
				int g;
				if (i < 16) { f = (b & c) | (~b & d); g = i; }
				else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
				else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
				else { f = c ^ (b | ~d); g = (7 * i) % 16; }
				const uint32_t t = d;
				d = c; c = b;
				b = b + rotl32(a + f + K[i] + m[g], S[i]);
				a = t;
			}
			h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d;
		}
		uint32_t h_[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
	};

	uint32_t load32be(const uint8_t* p) { return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3]; }
	uint64_t load64be(const uint8_t* p) { return (static_cast<uint64_t>(load32be(p)) << 32) | load32be(p + 4); }

	class Sha1Hasher : public BlockHasher<64, true> {
	public:
		std::vector<uint8_t> finish() override {
			pad();
			std::vector<uint8_t> out;
			for (uint32_t v : h_) for (int i = 3; i >= 0; --i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
			return out;
		}
	private:
		void compress(const uint8_t* p) override {
			uint32_t w[80];
			for (int i = 0; i < 16; ++i) w[i] = load32be(p + 4 * i);
			for (int i = 16; i < 80; ++i) w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
			uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
			for (int i = 0; i < 80; ++i) {
				uint32_t f, k;
				if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
				else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
				else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
				else { f = b ^ c ^ d; k = 0xCA62C1D6; }
				const uint32_t t = rotl32(a, 5) + f + e + k + w[i];
				e = d; d = c; c = rotl32(b, 30); b = a; a = t;
			}
			h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e;
		}
		uint32_t h_[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
	};

	class Sha256Hasher : public BlockHasher<64, true> {
	public:
		std::vector<uint8_t> finish() override {
			pad();
			std::vector<uint8_t> out;
			for (uint32_t v : h_) for (int i = 3; i >= 0; --i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
			return out;
		}
	private:
		void compress(const uint8_t* p) override {
			static const uint32_t K[64] = {
				0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
				0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
				0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
				0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
				0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
				0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
				0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
				0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
			uint32_t w[64];
			for (int i = 0; i < 16; ++i) w[i] = load32be(p + 4 * i);
			for (int i = 16; i < 64; ++i) {
				const uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
				const uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
				w[i] = w[i - 16] + s0 + w[i - 7] + s1;
			}
			uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
			for (int i = 0; i < 64; ++i) {
				const uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
				const uint32_t ch = (e & f) ^ (~e & g);
				const uint32_t t1 = h + S1 + ch + K[i] + w[i];
				const uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
				const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
				const uint32_t t2 = S0 + maj;
				h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
			}
			h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
		}
		uint32_t h_[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	};

	class Sha512Hasher : public BlockHasher<128, true> {
	public:
		explicit Sha512Hasher(bool is384) : outBytes_(is384 ? 48 : 64) {
			static const uint64_t k512[8] = { 0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull, 0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
				0x510e527fade682d1ull, 0x9b05688c2b3e6c1full, 0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull };
			static const uint64_t k384[8] = { 0xcbbb9d5dc1059ed8ull, 0x629a292a367cd507ull, 0x9159015a3070dd17ull, 0x152fecd8f70e5939ull,
				0x67332667ffc00b31ull, 0x8eb44a8768581511ull, 0xdb0c2e0d64f98fa7ull, 0x47b5481dbefa4fa4ull };
			std::memcpy(h_, is384 ? k384 : k512, sizeof(h_));
		}
		std::vector<uint8_t> finish() override {
			pad();
			std::vector<uint8_t> out;
			for (uint64_t v : h_) for (int i = 7; i >= 0; --i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
			out.resize(outBytes_);
			return out;
		}
	private:
		void compress(const uint8_t* p) override {
			static const uint64_t K[80] = {
				0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull, 0x3956c25bf348b538ull,
				0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull, 0xd807aa98a3030242ull, 0x12835b0145706fbeull,
				0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull, 0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull,
				0xc19bf174cf692694ull, 0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
				0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull, 0x983e5152ee66dfabull,
				0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull, 0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull,
				0x06ca6351e003826full, 0x142929670a0e6e70ull, 0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull,
				0x53380d139d95b3dfull, 0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
				0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull, 0xd192e819d6ef5218ull,
				0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull, 0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull,
				0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull, 0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull,
				0x682e6ff3d6b2b8a3ull, 0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
				0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull, 0xca273eceea26619cull,
				0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull, 0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull,
				0x113f9804bef90daeull, 0x1b710b35131c471bull, 0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull,
				0x431d67c49c100d4cull, 0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull };
			uint64_t w[80];
			for (int i = 0; i < 16; ++i) w[i] = load64be(p + 8 * i);
			for (int i = 16; i < 80; ++i) {
				const uint64_t s0 = rotr64(w[i - 15], 1) ^ rotr64(w[i - 15], 8) ^ (w[i - 15] >> 7);
				const uint64_t s1 = rotr64(w[i - 2], 19) ^ rotr64(w[i - 2], 61) ^ (w[i - 2] >> 6);
				w[i] = w[i - 16] + s0 + w[i - 7] + s1;
			}
			uint64_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
			for (int i = 0; i < 80; ++i) {
				const uint64_t S1 = rotr64(e, 14) ^ rotr64(e, 18) ^ rotr64(e, 41);
				const uint64_t ch = (e & f) ^ (~e & g);
				const uint64_t t1 = h + S1 + ch + K[i] + w[i];
				const uint64_t S0 = rotr64(a, 28) ^ rotr64(a, 34) ^ rotr64(a, 39);
				const uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
				const uint64_t t2 = S0 + maj;
				h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
			}
			h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
		}
		uint64_t h_[8];
		size_t outBytes_;
	};

} // namespace

const char* algorithmName(Algorithm a) {
	switch (a) {
	case Algorithm::Sum8: return "Checksum-8 (sum)";
	case Algorithm::Sum16: return "Checksum-16 (sum)";
	case Algorithm::Sum32: return "Checksum-32 (sum)";
	case Algorithm::Xor8: return "XOR-8";
	case Algorithm::Crc8: return "CRC-8";
	case Algorithm::Crc16Arc: return "CRC-16 (ARC)";
	case Algorithm::Crc16Modbus: return "CRC-16 (Modbus)";
	case Algorithm::Crc16CcittFalse: return "CRC-16 (CCITT-FALSE)";
	case Algorithm::Crc16Xmodem: return "CRC-16 (XMODEM)";
	case Algorithm::Crc32: return "CRC-32";
	case Algorithm::Crc32C: return "CRC-32C (Castagnoli)";
	case Algorithm::Crc64Ecma: return "CRC-64 (ECMA-182)";
	case Algorithm::Crc64Xz: return "CRC-64 (XZ)";
	case Algorithm::Adler32: return "Adler-32";
	case Algorithm::Md5: return "MD5";
	case Algorithm::Sha1: return "SHA-1";
	case Algorithm::Sha256: return "SHA-256";
	case Algorithm::Sha384: return "SHA-384";
	case Algorithm::Sha512: return "SHA-512";
	default: return "?";
	}
}

std::unique_ptr<Hasher> makeHasher(Algorithm a) {
	switch (a) {
	case Algorithm::Sum8: return std::make_unique<SumHasher<uint8_t>>();
	case Algorithm::Sum16: return std::make_unique<SumHasher<uint16_t>>();
	case Algorithm::Sum32: return std::make_unique<SumHasher<uint32_t>>();
	case Algorithm::Xor8: return std::make_unique<XorHasher>();
	case Algorithm::Crc8: return std::make_unique<CrcHasher>(8, 0x07, 0x00, false, 0x00);
	case Algorithm::Crc16Arc: return std::make_unique<CrcHasher>(16, 0x8005, 0x0000, true, 0x0000);
	case Algorithm::Crc16Modbus: return std::make_unique<CrcHasher>(16, 0x8005, 0xFFFF, true, 0x0000);
	case Algorithm::Crc16CcittFalse: return std::make_unique<CrcHasher>(16, 0x1021, 0xFFFF, false, 0x0000);
	case Algorithm::Crc16Xmodem: return std::make_unique<CrcHasher>(16, 0x1021, 0x0000, false, 0x0000);
	case Algorithm::Crc32: return std::make_unique<CrcHasher>(32, 0x04C11DB7, 0xFFFFFFFF, true, 0xFFFFFFFF);
	case Algorithm::Crc32C: return std::make_unique<CrcHasher>(32, 0x1EDC6F41, 0xFFFFFFFF, true, 0xFFFFFFFF);
	case Algorithm::Crc64Ecma: return std::make_unique<CrcHasher>(64, 0x42F0E1EBA9EA3693ull, 0, false, 0);
	case Algorithm::Crc64Xz: return std::make_unique<CrcHasher>(64, 0x42F0E1EBA9EA3693ull, ~0ull, true, ~0ull);
	case Algorithm::Adler32: return std::make_unique<Adler32Hasher>();
	case Algorithm::Md5: return std::make_unique<Md5Hasher>();
	case Algorithm::Sha1: return std::make_unique<Sha1Hasher>();
	case Algorithm::Sha256: return std::make_unique<Sha256Hasher>();
	case Algorithm::Sha384: return std::make_unique<Sha512Hasher>(true);
	case Algorithm::Sha512: return std::make_unique<Sha512Hasher>(false);
	default: return nullptr;
	}
}

std::string toHexString(const std::vector<uint8_t>& bytes) {
	static const char* digits = "0123456789ABCDEF";
	std::string s;
	s.reserve(bytes.size() * 2);
	for (uint8_t b : bytes) { s += digits[b >> 4]; s += digits[b & 15]; }
	return s;
}

std::vector<uint8_t> checksum(Algorithm a, const uint8_t* data, size_t n) {
	auto h = makeHasher(a);
	h->update(data, n);
	return h->finish();
}

std::vector<std::vector<uint8_t>> checksums(const Document& doc, const std::vector<Algorithm>& algorithms, Range range, const Progress& progress) {
	if (range.length == 0 && range.offset == 0) range.length = doc.size();
	if (range.offset > doc.size()) range = Range{ doc.size(), 0 };
	range.length = std::min(range.length, doc.size() - range.offset);
	std::vector<std::unique_ptr<Hasher>> hashers;
	for (Algorithm a : algorithms) hashers.push_back(makeHasher(a));
	std::vector<uint8_t> buffer(1 << 20);
	for (uint64_t done = 0; done < range.length;) {
		const size_t n = doc.read(range.offset + done, buffer.data(), static_cast<size_t>(std::min<uint64_t>(buffer.size(), range.length - done)));
		if (n == 0) break;
		for (auto& h : hashers) h->update(buffer.data(), n);
		done += n;
		if (progress && !progress(done, range.length)) return {};
	}
	std::vector<std::vector<uint8_t>> out;
	for (auto& h : hashers) out.push_back(h->finish());
	return out;
}

} // namespace hexlab
