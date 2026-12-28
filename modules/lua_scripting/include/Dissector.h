/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/*!
 * \file Dissector.h
 * \brief User-defined protocols: the layout of a device's frames written as text, used to find the
 * frames in the received bytes, check them and show every field with its meaning.
 *
 * A definition (one or more protocols, "#" starts a comment):
 *
 *     protocol "Sensor"
 *       sync AA 55                      # the frame starts with these bytes
 *       length field len + 6            # whole frame = value of len + 6 (or: length 12; or: end 0D 0A)
 *       checksum CRC-16/MODBUS from 0 to -3 at -2 little
 *       order little                    # numbers without le / be (default big)
 *       field start   bytes 2 hidden
 *       field cmd     u8 enum 1=Read 2=Write 0x81="Read reply"
 *       field len     u8
 *       when cmd == 0x81
 *         field temp  i16 scale 0.1 unit "°C"
 *         field flags u8 bits 0=ready 1=error 2-3=mode
 *       end
 *       field data    bytes len         # length from a field; bytes * = up to the trailing fields
 *       field crc     u16le hex
 *     end
 *
 * Field types: u8 i8 u16 i16 u24 i24 u32 i32 u64 i64 f32 f64 (le / be suffix), bytes N | field | *,
 * text N | field | * | zero, bcd N. Options: scale, offset, unit, hex, enum, bits, hidden.
 * "when A == v" (also !=, <, >, <=, >=, "in v1,v2") ... "end" decodes fields only in that case; "match A == v"
 * (same forms) tells protocols apart: the frame belongs to the protocol only if it holds.
 * Checksums: every CRC of the Byte Analyzer catalogue and its sums (by name, any case), the range
 * "from A to B" (negative: from the end) and the place "at C" of the value, little / big.
 *
 * tests/AnalysisSelfTest.cpp checks it.
 */
namespace Dissector {

	/*! \brief One decoded field. */
	struct Field {
		std::string name;
		size_t offset = 0, size = 0;   /*!< in the frame */
		std::string value;             /*!< as shown ("21.5 °C", "Read reply (0x81)", "01 02 03") */
		std::optional<double> number;  /*!< the value as a number (scaled), for the plotter */
		int depth = 0;                 /*!< inside how many "when" blocks */
		bool hidden = false;           /*!< not in the one-line summary */
		bool label = false;            /*!< a code more than a measure (enum, bits, hex): not plotted */
	};

	/*! \brief One frame found. */
	struct Frame {
		std::string protocol;
		size_t offset = 0, size = 0;   /*!< where in the message */
		bool hasChecksum = false, checksumOk = false;
		std::string checksumText;      /*!< "CRC-16/MODBUS 0x1234 ok" / "... expected 0x1234" */
		std::vector<Field> fields;
		std::string error;             /*!< "too short for temp" ... (the fields up to there are kept) */
		/*! \brief "Sensor: cmd=Read reply temp=21.5 °C [CRC ok]" (without the hidden and the empty fields) */
		std::string summary(size_t maxFields = 12) const;
	};

	/*! \brief A problem in a definition. */
	struct ParseError {
		int line = 0;
		std::string message;
	};

	struct Protocol; // inside Dissector.cpp

	/*! \brief A set of protocol definitions. */
	class Definitions {
	public:
		Definitions();
		~Definitions();
		Definitions(Definitions&&) noexcept;
		Definitions& operator=(Definitions&&) noexcept;
		Definitions(const Definitions&);
		Definitions& operator=(const Definitions&);

		/*! \brief Reads the text; the protocols that have errors are left out (errors() tells why). */
		bool parse(const std::string& text);
		const std::vector<ParseError>& errors() const { return errors_; }
		std::vector<std::string> names() const;
		bool empty() const { return protocols_.empty(); }

		/*!
		 * \brief The frames in one message (as the port delivered or framed it): at every place the
		 * first protocol that matches (only = one protocol by name, empty = all). Bytes that belong to no
		 * frame are skipped.
		 */
		std::vector<Frame> decode(const std::vector<uint8_t>& message, const std::string& only = {}) const;

		/*!
		 * \brief For a stream (pieces as they arrive): the complete frames; what may be the start of a
		 * frame is kept for the next call. Protocols without sync and without length / end cannot be
		 * cut from a stream: every piece is decoded as it is.
		 */
		std::vector<Frame> feed(const uint8_t* data, size_t size, const std::string& only = {});
		void clearStream() { stream_.clear(); }

	private:
		std::vector<std::shared_ptr<const Protocol>> protocols_;
		std::vector<ParseError> errors_;
		std::vector<uint8_t> stream_;
	};

	/*! \brief An example definition (shown by the editor, used by the self-test). */
	const char* example();
}
