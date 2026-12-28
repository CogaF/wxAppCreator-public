/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

#pragma once

/*!
 * \file Trace.h
 * \brief Function tracing for the log level Trace.
 *
 * MGP_TRACE() at the top of a function writes, at the Trace level only, one line for a call that
 * wrote nothing else but took at least kMinSilentMs (quicker silent calls - helpers, conversions,
 * getters - are not written at all):
 *     -- SerialLink::open(port="COM5", baud=115200) 1.20 ms
 * and an entry / exit pair, indented by the call depth, around a call inside which a line was written:
 *     -> DevicePage::connect()
 *       -- SerialLink::open(port="COM5", baud=115200) 1.20 ms
 *     <- DevicePage::connect 1.84 ms
 * (the "->" line of a call is written only when something inside it is logged).
 * MGP_TRACE_ARGS(pin, value) adds the arguments with their values. Below Trace both cost one relaxed
 * check of the level. Values are formatted with operator<< when the type has one (numbers, std::string,
 * wxString...), byte vectors as hex (first 32 bytes), other containers by their size, pointers as an
 * address, enums as their number; arguments with nothing readable to show (GUI events...) are left out.
 * A function called more than kMaxCallsPerSecond times in a second is not traced for the rest of that
 * second (one line later says how many calls were skipped, if its calls write anything), so a busy
 * loop cannot bury the rest.
 * Logging from inside a traced call that is itself made by the logger is suppressed (no recursion).
 * Secrets (passwords, license keys) must never be passed to MGP_TRACE_ARGS.
 */

#include "Log.h"

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Trace {
	namespace detail {
		template <class T, class = void> struct Streamable : std::false_type {};
		template <class T> struct Streamable<T, std::void_t<decltype(std::declval<std::ostream&>() << std::declval<const T&>())>> : std::true_type {};
		template <class T, class = void> struct Utf8 : std::false_type {};
		template <class T> struct Utf8<T, std::void_t<decltype(std::declval<const T&>().utf8_string())>> : std::true_type {};
		template <class T, class = void> struct Sized : std::false_type {};
		template <class T> struct Sized<T, std::void_t<decltype(std::declval<const T&>().size())>> : std::true_type {};

		inline void quoted(std::ostream& os, const std::string& s) {
			os << '"';
			for (size_t i = 0; i < s.size() && i < 120; ++i) {
				const char c = s[i];
				if (c == '\n') os << "\\n";
				else if (c == '\r') os << "\\r";
				else if (static_cast<unsigned char>(c) < 32) os << '.';
				else os << c;
			}
			if (s.size() > 120) os << "...(" << s.size() << ")";
			os << '"';
		}

		/*! \brief true if value() has something readable to show for this type (not "{...}"). */
		template <class T> constexpr bool shown() {
			using U = std::decay_t<T>;
			return std::is_arithmetic_v<U> || std::is_enum_v<U> || std::is_pointer_v<U> || std::is_same_v<U, std::string> ||
				Utf8<U>::value || Streamable<U>::value || Sized<U>::value;
		}

		template <class T> void value(std::ostream& os, const T& v) {
			using U = std::decay_t<T>;
			if constexpr (std::is_same_v<U, bool>) os << (v ? "true" : "false");
			else if constexpr (std::is_same_v<U, char>) os << '\'' << v << '\'';
			else if constexpr (std::is_same_v<U, uint8_t> || std::is_same_v<U, int8_t>) os << static_cast<int>(v);
			else if constexpr (std::is_enum_v<U>) os << static_cast<long long>(v);
			else if constexpr (std::is_same_v<U, std::string>) quoted(os, v);
			else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) { if (v) quoted(os, v); else os << "null"; }
			else if constexpr (std::is_same_v<U, std::vector<uint8_t>>) {
				os << '[' << v.size() << " B";
				for (size_t i = 0; i < v.size() && i < 32; ++i) os << ' ' << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(v[i]) << std::dec;
				os << (v.size() > 32 ? " ...]" : "]");
			} else if constexpr (Utf8<U>::value) quoted(os, v.utf8_string());
			else if constexpr (std::is_pointer_v<U>) { if (v) os << static_cast<const void*>(v); else os << "null"; }
			else if constexpr (std::is_arithmetic_v<U>) os << v;
			else if constexpr (Streamable<U>::value) os << v;
			else if constexpr (Sized<U>::value) os << "{" << v.size() << " items}";
			else os << "{...}";
		}

		inline void args(std::ostream&, const char*, bool) {}
		template <class T, class... R> void args(std::ostream& os, const char* names, bool first, const T& value1, const R&... rest) {
			// names = "a, b, c": the stringized argument list
			const char* end = names;
			int depth = 0;
			while (*end && !(*end == ',' && depth == 0)) {
				if (*end == '(' || *end == '<' || *end == '[' || *end == '{') ++depth;
				else if (*end == ')' || *end == '>' || *end == ']' || *end == '}') --depth;
				++end;
			}
			while (*names == ' ') ++names;
			if constexpr (shown<T>()) {
				if (!first) os << ", ";
				os << std::string(names, end) << '=';
				value(os, value1);
				first = false;
			}
			if constexpr (sizeof...(rest) > 0) args(os, *end ? end + 1 : end, first, rest...);
		}

		/*! \brief true while the logger itself runs on this thread (its own calls are not traced). */
		inline bool& busy() {
			thread_local bool b = false;
			return b;
		}

		/*! \brief > 0 while a Quiet scope is open on this thread: nothing is traced. */
		inline int& quiet() {
			thread_local int q = 0;
			return q;
		}

		/*! \brief "DevicePage::connect" out of __FUNCTION__ / __PRETTY_FUNCTION__. */
		std::string functionName(const char* pretty);

		/*! \brief What an open traced call needs to write its lines. */
		struct Frame {
			std::string name;   /*!< "DevicePage::connect" */
			std::string entry;  /*!< "DevicePage::connect(a=1)" */
			int depth = 0;      /*!< nesting, for the indentation */
			bool shown = false; /*!< the "->" line was written (something was logged inside the call) */
			bool* wrote = nullptr; /*!< set when the call writes a line (rate bookkeeping of its function) */
		};
		/*! \brief false if this function already had kMaxCallsPerSecond traced calls in the current second. */
		bool admit(const char* function, Frame& frame);
		/*! \brief Opens the call on this thread; its "->" line waits until something is logged inside it. */
		void open(Frame& frame);
		/*! \brief Writes the single "--" line or the "<-" line and closes the frame. */
		void close(Frame& frame, double ms);
		/*! \brief Called by Log::write() before any line: writes the "->" lines still waiting on this thread. */
		void beforeLine();
	}

	/*! \brief A function is traced at most this many times a second (per thread). */
	inline constexpr int kMaxCallsPerSecond = 5;
	/*! \brief A call that logged nothing is written only if it took at least this long (ms). */
	inline constexpr double kMinSilentMs = 0.2;

	/*! \brief Traces one call: see the file description. */
	class Scope {
	public:
		template <class... A> Scope(const char* function, const char* names, const A&... a) {
			if (!Log::isEnabled(LogLevel::Trace) || detail::busy() || detail::quiet() > 0 || !detail::admit(function, frame_)) return;
			detail::busy() = true;
			frame_.name = detail::functionName(function);
			std::ostringstream os;
			os << frame_.name << '(';
			if constexpr (sizeof...(a) > 0) detail::args(os, names, true, a...);
			os << ')';
			frame_.entry = os.str();
			detail::busy() = false;
			detail::open(frame_);
			on_ = true;
			start_ = std::chrono::steady_clock::now();
		}
		~Scope() {
			if (!on_) return;
			detail::close(frame_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count());
		}
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		bool on_ = false;
		detail::Frame frame_;
		std::chrono::steady_clock::time_point start_;
	};

	/*!
	 * \brief While it lives nothing is traced on this thread: wraps the handling of events that come all
	 * the time (mouse moves, repaints, resizes, timer ticks), so everything they call stays out of the log.
	 */
	class Quiet {
	public:
		Quiet() { ++detail::quiet(); }
		~Quiet() { --detail::quiet(); }
		Quiet(const Quiet&) = delete;
		Quiet& operator=(const Quiet&) = delete;
	};

	/*! \brief One Trace line with values: MGP_TRACE_VALUES("after parse", count, text). */
	template <class... A> void values(const char* function, const char* what, const char* names, const A&... a) {
		if (!Log::isEnabled(LogLevel::Trace) || detail::busy() || detail::quiet() > 0) return;
		detail::busy() = true;
		std::ostringstream os;
		os << "   " << detail::functionName(function) << ": " << what;
		if constexpr (sizeof...(a) > 0) { os << " - "; detail::args(os, names, true, a...); }
		Log::trace(os.str());
		detail::busy() = false;
	}
}

#if defined(_MSC_VER)
#define MGP_TRACE_FUNC __FUNCSIG__
#else
#define MGP_TRACE_FUNC __PRETTY_FUNCTION__
#endif

/*! \brief Traces the function (entry, exit, time) at the Trace level. */
#define MGP_TRACE() const Trace::Scope mgpTraceScope_(MGP_TRACE_FUNC, "")
/*! \brief Traces the function with the values of its arguments: MGP_TRACE_ARGS(pin, level). */
#define MGP_TRACE_ARGS(...) const Trace::Scope mgpTraceScope_(MGP_TRACE_FUNC, #__VA_ARGS__, __VA_ARGS__)
/*! \brief One Trace line inside a function: MGP_TRACE_VALUES("parsed", count). */
#define MGP_TRACE_VALUES(what, ...) Trace::values(MGP_TRACE_FUNC, what, #__VA_ARGS__, __VA_ARGS__)
