/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/*!
 * \file ByteAnalysis.h
 * \brief What a few bytes of a serial message can mean: checksums and CRCs (a catalogue with the
 * published parameters and check values, plus any CRC described by its parameters), numbers in every
 * byte order (integers, IEEE-754 floats, BCD) and frames of common serial protocols (Modbus RTU and
 * ASCII, NMEA 0183). No wxWidgets: the Byte Analyzer window (ByteAnalyzer.h) shows the results and
 * tests/AnalysisSelfTest.cpp checks them.
 */
namespace Analysis {

	// --------------------------------------------------------------------------------------------
	// Checksums and CRCs
	// --------------------------------------------------------------------------------------------

	/*! \brief A CRC in the usual "Rocksoft" description (as the CRC catalogues list them). */
	struct CrcSpec {
		std::string name;   /*!< "CRC-16/MODBUS" */
		int width = 16;     /*!< bits (1-64) */
		uint64_t poly = 0;  /*!< generator polynomial, not reflected, without the top bit */
		uint64_t init = 0;  /*!< initial register value */
		bool refIn = false; /*!< bytes enter least significant bit first */
		bool refOut = false;/*!< the register is reflected before xorOut */
		uint64_t xorOut = 0;/*!< XORed into the result */
		uint64_t check = 0; /*!< the CRC of the ASCII text "123456789" */
		std::string usedBy; /*!< where it is used (English, short) */
	};
	/*! \brief Any CRC described by spec. */
	uint64_t crc(const CrcSpec& spec, const uint8_t* data, size_t size);
	/*! \brief The CRC catalogue (CRC-8 ... CRC-64), most used first in each width. */
	const std::vector<CrcSpec>& crcCatalogue();

	/*! \brief A checksum that is not a CRC (sums, XOR, Fletcher, Adler...). */
	struct SumSpec {
		std::string name;   /*!< "XOR (BCC)" */
		int width = 8;      /*!< bits of the result */
		uint64_t (*compute)(const uint8_t* data, size_t size) = nullptr;
		std::string usedBy; /*!< where it is used (English, short) */
	};
	/*! \brief The simple checksums. */
	const std::vector<SumSpec>& sumCatalogue();

	/*! \brief One checksum result, ready to show. */
	struct ChecksumResult {
		std::string name;     /*!< algorithm */
		int width = 0;        /*!< bits */
		uint64_t value = 0;   /*!< over the chosen range */
		std::string usedBy;   /*!< where it is used */
		/*! \brief "BE" / "LE" when the message ends with the checksum of the bytes before it
		 * (from the start of the range), empty otherwise. */
		std::string trailing;
	};
	/*!
	 * \brief Every catalogued checksum and CRC over data[from, to), and whether the message (data)
	 * ends with the checksum of data[from, size - its bytes) in big- or little-endian order.
	 */
	std::vector<ChecksumResult> allChecksums(const std::vector<uint8_t>& data, size_t from, size_t to);
	/*! \brief value as width bits in big-endian bytes (ceil(width / 8) of them). */
	std::vector<uint8_t> toBytesBE(uint64_t value, int width);

	// --------------------------------------------------------------------------------------------
	// Numbers
	// --------------------------------------------------------------------------------------------

	/*! \brief How the bytes of a multi-byte number are ordered on the line (A = most significant). */
	enum class ByteOrder {
		BigEndian,        /*!< ABCD - most significant byte first (network order, Modbus registers) */
		LittleEndian,     /*!< DCBA - least significant byte first (x86, ARM, CAN on many ECUs) */
		BigByteSwap,      /*!< BADC - big-endian words with their two bytes swapped */
		LittleByteSwap    /*!< CDAB - 16-bit words in little-endian order, bytes big-endian inside (Modbus "word swap") */
	};
	/*! \brief The number types an interpretation lists. */
	enum class NumberType { Int8, UInt8, Int16, UInt16, Int24, UInt24, Int32, UInt32, Int64, UInt64, Float16, Float32, Float64, Bcd16, Bcd32 };
	/*! \brief Bytes a NumberType takes. */
	int numberSize(NumberType type);
	/*! \brief English name ("Int16", "Float32 (IEEE 754)"). */
	const char* numberTypeName(NumberType type);
	/*! \brief Every NumberType, in display order. */
	const std::vector<NumberType>& numberTypes();

	/*! \brief bytes (size of them, as on the line) rearranged into big-endian order. */
	std::vector<uint8_t> toBigEndian(const uint8_t* bytes, size_t size, ByteOrder order);
	/*! \brief big-endian bytes rearranged into order (the inverse of toBigEndian()). */
	std::vector<uint8_t> fromBigEndian(const std::vector<uint8_t>& bigEndian, ByteOrder order);

	/*! \brief One number read from the bytes. */
	struct NumberValue {
		NumberType type;      /*!< what was read */
		bool available;       /*!< false if fewer bytes than needed (or invalid BCD) */
		std::string text;     /*!< the value ("-1234", "3.14159", "NaN") */
		std::string hex;      /*!< the value's bytes in big-endian order, as hex */
		double numeric = 0;   /*!< the value as a number (for scaling) */
	};
	/*! \brief Reads type from data at offset in order. */
	NumberValue readNumber(const std::vector<uint8_t>& data, size_t offset, NumberType type, ByteOrder order);
	/*!
	 * \brief The bytes of text written as type in order ("-1.5" as Float32 BE = BF C0 00 00), or
	 * nullopt with why in *error (English) if it does not fit.
	 */
	std::optional<std::vector<uint8_t>> encodeNumber(const std::string& text, NumberType type, ByteOrder order, std::string* error = nullptr);
	/*! \brief Every offset where needle appears in data. */
	std::vector<size_t> findAll(const std::vector<uint8_t>& data, const std::vector<uint8_t>& needle);
	/*! \brief IEEE 754 half precision (binary16) to double. */
	double halfToDouble(uint16_t bits);
	/*! \brief A double as text with up to digits significant digits ("NaN", "+Inf"). */
	std::string formatDouble(double value, int digits = 9);

	// --------------------------------------------------------------------------------------------
	// Protocol frames
	// --------------------------------------------------------------------------------------------

	/*! \brief A frame format the decoder knows. */
	enum class FrameProtocol { Auto, ModbusRtu, ModbusAscii, Nmea0183, Text };
	/*! \brief One line of a decoded frame: what, which bytes, the value, and whether it is fine. */
	struct FrameField {
		std::string name;     /*!< "Function", "CRC" (English) */
		size_t offset = 0;    /*!< first byte */
		size_t length = 0;    /*!< bytes */
		std::string value;    /*!< "0x03 Read Holding Registers" */
		int status = 0;       /*!< 0 = information, 1 = correct, -1 = wrong */
	};
	/*! \brief A decoded frame. */
	struct DecodedFrame {
		FrameProtocol protocol = FrameProtocol::Text; /*!< the protocol used (Auto resolved) */
		bool valid = false;            /*!< the frame checks out (checksum etc.) */
		std::string summary;           /*!< one line (English) */
		std::vector<FrameField> fields;/*!< field by field */
	};
	/*! \brief Decodes data as protocol (Auto: the first that checks out, Text otherwise). */
	DecodedFrame decodeFrame(const std::vector<uint8_t>& data, FrameProtocol protocol);
	/*! \brief English name of a Modbus function code ("Read Holding Registers"), empty if unknown. */
	std::string modbusFunctionName(uint8_t function);
}
