/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Dissector.h"

struct lua_State;

/*!
 * \file LuaEngine.h
 * \brief Lua 5.4 scripts (DEPENDENCIES.md: VC_LUA). One Engine is one Lua state with the library
 * "spm" (below); the program gives it what it may do through Host. Used for:
 *  - scripts run from Tools > Lua Scripts (and SerialPM --lua): the script runs as a coroutine, so
 *    spm.wait / spm.receive / spm.expect wait without stopping the program - tick() and received()
 *    resume it;
 *  - the hook of a tab: on_receive(data), on_send(data) (return a string to send that instead, false
 *    to send nothing), spm.every(ms, fn);
 *  - the library (library.lua): spm.dissector(name, fn) decodes messages like the protocol
 *    definitions, spm.plotter(name, fn) gives the plotter named values.
 *
 * The library "spm" (data are Lua strings of bytes; string.pack / string.unpack read numbers):
 *   spm.send(data)  spm.sendhex("AA 55")  spm.log(...) (print too)  spm.time() (ms)
 *   spm.hex(data [, sep])  spm.bytes("AA 55")  spm.crc(name, data)  spm.decode(data [, protocol])
 *   spm.wait(ms)  spm.receive(timeout) -> data | nil  spm.expect(text, timeout) -> true | false
 *   spm.expect_match(pattern, timeout) -> captures | nil  spm.flush()
 *   spm.pass(text)  spm.fail(text)  spm.check(condition, text)  spm.every(ms, fn)
 *   spm.dissector(name, fn(data) -> fields | nil)  spm.plotter(name, fn(data) -> {name = value})
 * A script that runs 20 million instructions without waiting is stopped (an endless loop).
 *
 * tests/LuaSelfTest.cpp checks it.
 */
namespace LuaScript {

	/*! \brief What scripts may do (each one optional). */
	struct Host {
		std::function<bool(const std::string& bytes)> send;          /*!< false: not sent */
		std::function<void(const std::string& text)> log;
		std::function<void(bool pass, const std::string& text)> result;
		std::function<uint64_t()> nowMs;                             /*!< default: a steady clock */
		std::function<std::vector<Dissector::Frame>(const std::string& bytes, const std::string& protocol)> decode;
	};

	/*! \brief Where a script run is. */
	enum class Run { Idle, Running, Waiting, Finished, Failed, Stopped };

	class Engine {
	public:
		explicit Engine(Host host);
		~Engine();
		Engine(const Engine&) = delete;
		Engine& operator=(const Engine&) = delete;

		/*!
		 * \brief Loads code and runs its top level at once (a hook or the library: defines functions,
		 * registers dissectors). False and why if it does not compile or fails.
		 */
		bool load(const std::string& code, const std::string& name, std::string* error);

		// --- a script run (Tools > Lua Scripts) -------------------------------------------------
		/*! \brief Starts code as a coroutine and runs it up to its first wait. */
		bool start(const std::string& code, const std::string& name, std::string* error);
		/*! \brief Bytes received by the port (for spm.receive / spm.expect; hooks: on_receive). */
		void received(const std::string& bytes);
		/*! \brief Called often (every 20 ms or so): resumes a wait that is over, runs spm.every. */
		void tick();
		/*! \brief Stops the run at the next instruction. */
		void stop();
		Run state() const { return run_; }
		const std::string& error() const { return error_; }
		int passed() const { return passed_; }
		int failed() const { return failed_; }

		// --- a tab hook -------------------------------------------------------------------------
		bool hasFunction(const char* name) const;
		/*!
		 * \brief on_send(data): true and data unchanged / replaced, or false = do not send. Without
		 * on_send, or if it fails (the error goes to log), data goes as it is.
		 */
		bool filterSend(std::string& data);

		// --- the library ------------------------------------------------------------------------
		std::vector<std::string> dissectorNames() const;
		std::vector<std::string> plotterNames() const;
		/*! \brief The dissectors (all, or one by name) on one message: the frames they return. */
		std::vector<Dissector::Frame> dissect(const std::string& bytes, const std::string& only) const;
		/*! \brief A plotter on received bytes: the named values (none if it returns nothing). */
		std::vector<std::pair<std::string, double>> plot(const std::string& name, const std::string& bytes) const;

		/*! \brief The instructions without a wait before a run is stopped (default 20 million). */
		void setInstructionLimit(uint64_t n) { limit_ = n; }

		// For the C functions of the library.
		struct Impl;
	private:
		void resume(int args);
		uint64_t now() const;

		Host host_;
		lua_State* L_ = nullptr;
		lua_State* co_ = nullptr;     // the coroutine of a run
		int coRef_ = -1;
		Run run_ = Run::Idle;
		std::string error_;
		int passed_ = 0, failed_ = 0;
		uint64_t limit_ = 20000000, counted_ = 0;
		bool stopping_ = false;
		// What the run waits for.
		enum class Wait { None, Time, Data } wait_ = Wait::None;
		uint64_t until_ = 0;
		std::string inbox_;           // received, not yet given to spm.receive
		struct Every { uint64_t period, next; int ref; };
		std::vector<Every> every_;
		std::map<std::string, int> dissectors_, plotters_; // name -> function reference
		std::string lastDissectError_;                     // told once, not for every message
		friend struct Impl;
	};
}
