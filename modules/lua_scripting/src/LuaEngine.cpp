/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

/*!
 * \file LuaEngine.cpp
 * \brief Implementation of LuaEngine.h.
 */

#include "LuaEngine.h"
#include "ByteAnalysis.h"
#include "HexUtils.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

#include <lua.hpp>

namespace LuaScript {

namespace {
	Engine*& owner(lua_State* L) { return *static_cast<Engine**>(lua_getextraspace(L)); }

	std::string toBytes(lua_State* L, int i) {
		size_t n = 0;
		const char* p = luaL_checklstring(L, i, &n);
		return std::string(p, n);
	}

	std::string formatNumber(double v) {
		char buf[48];
		std::snprintf(buf, sizeof buf, "%.10g", v);
		return buf;
	}

	// The part of the library written in Lua: what waits for text is built on spm._receive.
	constexpr const char* kPrelude = R"LUA(
local pending = ""
local function add(data) pending = pending .. data; if #pending > 1048576 then pending = pending:sub(-1048576) end end
function spm.receive(timeout)
	if pending ~= "" then local p = pending; pending = ""; return p end
	return spm._receive(timeout or 1000)
end
function spm.flush() pending = ""; spm._drain() end
function spm.expect(text, timeout)
	local deadline = spm.time() + (timeout or 1000)
	while true do
		local i, j = pending:find(text, 1, true)
		if i then pending = pending:sub(j + 1); return true end
		local left = deadline - spm.time()
		if left <= 0 then return false end
		local data = spm._receive(left)
		if data then add(data) end
	end
end
function spm.expect_match(pattern, timeout)
	local deadline = spm.time() + (timeout or 1000)
	while true do
		local r = { pending:find(pattern) }
		if r[1] then
			local whole = pending:sub(r[1], r[2])
			pending = pending:sub(r[2] + 1)
			if #r > 2 then return table.unpack(r, 3) end
			return whole
		end
		local left = deadline - spm.time()
		if left <= 0 then return nil end
		local data = spm._receive(left)
		if data then add(data) end
	end
end
function spm.check(condition, text)
	if condition then spm.pass(text) else spm.fail(text) end
	return condition
end
print = spm.log
)LUA";
}

struct Engine::Impl {
	static Engine& self(lua_State* L) { return *owner(L); }

	static void hook(lua_State* L, lua_Debug*) {
		Engine& e = self(L);
		e.counted_ += 1000;
		if (e.stopping_) luaL_error(L, "stopped");
		if (e.counted_ > e.limit_)
			luaL_error(L, "%d million instructions without a wait: an endless loop? (spm.wait() lets the program breathe)",
				static_cast<int>(e.limit_ / 1000000)); // lua_pushfstring knows %d, not %llu
	}

	static int send(lua_State* L) {
		const std::string data = toBytes(L, 1);
		Engine& e = self(L);
		lua_pushboolean(L, e.host_.send ? e.host_.send(data) : false);
		return 1;
	}
	static int sendhex(lua_State* L) {
		const auto bytes = Utils::Hex::parseBytes(luaL_checkstring(L, 1));
		if (!bytes) return luaL_error(L, "spm.sendhex: not hex bytes");
		Engine& e = self(L);
		lua_pushboolean(L, e.host_.send ? e.host_.send(std::string(bytes->begin(), bytes->end())) : false);
		return 1;
	}
	static int log(lua_State* L) {
		std::string text;
		const int n = lua_gettop(L);
		for (int i = 1; i <= n; ++i) {
			size_t len = 0;
			const char* s = luaL_tolstring(L, i, &len);
			if (i > 1) text += "\t";
			text.append(s, len);
			lua_pop(L, 1);
		}
		Engine& e = self(L);
		if (e.host_.log) e.host_.log(text);
		return 0;
	}
	static int time(lua_State* L) { lua_pushinteger(L, static_cast<lua_Integer>(self(L).now())); return 1; }
	static int hex(lua_State* L) {
		const std::string data = toBytes(L, 1);
		const std::string sep = luaL_optstring(L, 2, " ");
		static constexpr char k[] = "0123456789ABCDEF";
		std::string out;
		for (size_t i = 0; i < data.size(); ++i) {
			if (i) out += sep;
			const auto b = static_cast<unsigned char>(data[i]);
			out += k[b >> 4];
			out += k[b & 15];
		}
		lua_pushlstring(L, out.data(), out.size());
		return 1;
	}
	static int bytes(lua_State* L) {
		const auto b = Utils::Hex::parseBytes(luaL_checkstring(L, 1));
		if (!b) return luaL_error(L, "spm.bytes: not hex bytes");
		lua_pushlstring(L, reinterpret_cast<const char*>(b->data()), b->size());
		return 1;
	}
	static int crc(lua_State* L) {
		std::string name = luaL_checkstring(L, 1);
		const std::string data = toBytes(L, 2);
		auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
		const std::string want = lower(name);
		const auto* p = reinterpret_cast<const uint8_t*>(data.data());
		for (const Analysis::CrcSpec& c : Analysis::crcCatalogue())
			if (lower(c.name) == want) { lua_pushinteger(L, static_cast<lua_Integer>(Analysis::crc(c, p, data.size()))); return 1; }
		for (const Analysis::SumSpec& s : Analysis::sumCatalogue())
			if (lower(s.name) == want) { lua_pushinteger(L, static_cast<lua_Integer>(s.compute(p, data.size()))); return 1; }
		return luaL_error(L, "spm.crc: unknown algorithm \"%s\" (the names of the Byte Analyzer)", name.c_str());
	}
	static int decode(lua_State* L) {
		const std::string data = toBytes(L, 1);
		const std::string only = luaL_optstring(L, 2, "");
		Engine& e = self(L);
		const std::vector<Dissector::Frame> frames = e.host_.decode ? e.host_.decode(data, only) : std::vector<Dissector::Frame>();
		lua_createtable(L, static_cast<int>(frames.size()), 0);
		int i = 0;
		for (const Dissector::Frame& f : frames) {
			lua_newtable(L);
			lua_pushstring(L, f.protocol.c_str()); lua_setfield(L, -2, "protocol");
			lua_pushinteger(L, static_cast<lua_Integer>(f.offset)); lua_setfield(L, -2, "offset");
			lua_pushinteger(L, static_cast<lua_Integer>(f.size)); lua_setfield(L, -2, "size");
			lua_pushboolean(L, !f.hasChecksum || f.checksumOk); lua_setfield(L, -2, "ok");
			if (!f.error.empty()) { lua_pushstring(L, f.error.c_str()); lua_setfield(L, -2, "error"); }
			lua_pushstring(L, f.summary().c_str()); lua_setfield(L, -2, "summary");
			// values.name = the number (or the text) of every field
			lua_newtable(L);
			for (const Dissector::Field& x : f.fields) {
				if (x.number) lua_pushnumber(L, *x.number);
				else lua_pushstring(L, x.value.c_str());
				lua_setfield(L, -2, x.name.c_str());
			}
			lua_setfield(L, -2, "values");
			lua_rawseti(L, -2, ++i);
		}
		return 1;
	}
	static int pass(lua_State* L) {
		Engine& e = self(L);
		++e.passed_;
		if (e.host_.result) e.host_.result(true, luaL_optstring(L, 1, ""));
		return 0;
	}
	static int fail(lua_State* L) {
		Engine& e = self(L);
		++e.failed_;
		if (e.host_.result) e.host_.result(false, luaL_optstring(L, 1, ""));
		return 0;
	}
	static int wait(lua_State* L) {
		const lua_Integer ms = luaL_checkinteger(L, 1);
		Engine& e = self(L);
		if (!lua_isyieldable(L) || L != e.co_) return luaL_error(L, "spm.wait works only in scripts run from Tools > Lua Scripts");
		e.wait_ = Wait::Time;
		e.until_ = e.now() + static_cast<uint64_t>(std::max<lua_Integer>(0, ms));
		return lua_yield(L, 0);
	}
	static int receive(lua_State* L) {
		const lua_Integer ms = luaL_optinteger(L, 1, 1000);
		Engine& e = self(L);
		if (!e.inbox_.empty()) {
			lua_pushlstring(L, e.inbox_.data(), e.inbox_.size());
			e.inbox_.clear();
			return 1;
		}
		if (!lua_isyieldable(L) || L != e.co_) return luaL_error(L, "spm.receive works only in scripts run from Tools > Lua Scripts");
		e.wait_ = Wait::Data;
		e.until_ = e.now() + static_cast<uint64_t>(std::max<lua_Integer>(0, ms));
		return lua_yield(L, 0); // resumed with the data, or nil
	}
	static int drain(lua_State* L) { self(L).inbox_.clear(); return 0; }
	static int every(lua_State* L) {
		const lua_Integer ms = luaL_checkinteger(L, 1);
		luaL_checktype(L, 2, LUA_TFUNCTION);
		Engine& e = self(L);
		lua_pushvalue(L, 2);
		const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
		const uint64_t period = static_cast<uint64_t>(std::max<lua_Integer>(10, ms));
		e.every_.push_back({ period, e.now() + period, ref });
		return 0;
	}
	static int registerIn(lua_State* L, std::map<std::string, int>& where) {
		const std::string name = luaL_checkstring(L, 1);
		luaL_checktype(L, 2, LUA_TFUNCTION);
		if (auto it = where.find(name); it != where.end()) luaL_unref(L, LUA_REGISTRYINDEX, it->second);
		lua_pushvalue(L, 2);
		where[name] = luaL_ref(L, LUA_REGISTRYINDEX);
		return 0;
	}
	static int dissector(lua_State* L) { return registerIn(L, self(L).dissectors_); }
	static int plotter(lua_State* L) { return registerIn(L, self(L).plotters_); }

	// A protected call that counts its instructions from zero; the error message, or "".
	static std::string call(Engine& e, int args, int results) {
		e.counted_ = 0;
		if (lua_pcall(e.L_, args, results, 0) == LUA_OK) return {};
		std::string m = lua_tostring(e.L_, -1) ? lua_tostring(e.L_, -1) : "error";
		lua_pop(e.L_, 1);
		return m;
	}
};

Engine::Engine(Host host) : host_(std::move(host)) {
	L_ = luaL_newstate();
	owner(L_) = this;
	luaL_openlibs(L_);
	static const luaL_Reg lib[] = { { "send", Impl::send }, { "sendhex", Impl::sendhex }, { "log", Impl::log }, { "time", Impl::time },
		{ "hex", Impl::hex }, { "bytes", Impl::bytes }, { "crc", Impl::crc }, { "decode", Impl::decode }, { "pass", Impl::pass },
		{ "fail", Impl::fail }, { "wait", Impl::wait }, { "_receive", Impl::receive }, { "_drain", Impl::drain }, { "every", Impl::every },
		{ "dissector", Impl::dissector }, { "plotter", Impl::plotter }, { nullptr, nullptr } };
	luaL_newlib(L_, lib);
	lua_setglobal(L_, "spm");
	if (luaL_dostring(L_, kPrelude) != LUA_OK) { error_ = lua_tostring(L_, -1); lua_pop(L_, 1); }
	lua_sethook(L_, Impl::hook, LUA_MASKCOUNT, 1000);
}

Engine::~Engine() {
	if (L_) lua_close(L_);
}

uint64_t Engine::now() const {
	if (host_.nowMs) return host_.nowMs();
	return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool Engine::load(const std::string& code, const std::string& name, std::string* error) {
	if (luaL_loadbuffer(L_, code.data(), code.size(), ("=" + name).c_str()) != LUA_OK) {
		if (error) *error = lua_tostring(L_, -1);
		lua_pop(L_, 1);
		return false;
	}
	const std::string m = Impl::call(*this, 0, 0);
	if (!m.empty()) { if (error) *error = m; return false; }
	return true;
}

bool Engine::start(const std::string& code, const std::string& name, std::string* error) {
	if (run_ == Run::Running || run_ == Run::Waiting) { if (error) *error = "a script is running"; return false; }
	if (luaL_loadbuffer(L_, code.data(), code.size(), ("=" + name).c_str()) != LUA_OK) {
		error_ = lua_tostring(L_, -1);
		lua_pop(L_, 1);
		run_ = Run::Failed;
		if (error) *error = error_;
		return false;
	}
	// Stack: the function. A new thread on top, kept by a reference (which pops it); then the
	// function moves into the thread, which runs it as a coroutine.
	co_ = lua_newthread(L_);
	coRef_ = luaL_ref(L_, LUA_REGISTRYINDEX);
	lua_xmove(L_, co_, 1);
	passed_ = failed_ = 0;
	error_.clear();
	stopping_ = false;
	inbox_.clear();
	wait_ = Wait::None;
	run_ = Run::Running;
	resume(0);
	if (run_ == Run::Failed && error) *error = error_;
	return run_ != Run::Failed;
}

void Engine::resume(int args) {
	counted_ = 0;
	run_ = Run::Running;
	wait_ = Wait::None;
	int results = 0;
	const int status = lua_resume(co_, L_, args, &results);
	if (status == LUA_YIELD) {
		lua_pop(co_, results);
		run_ = stopping_ ? Run::Stopped : Run::Waiting;
		return;
	}
	if (status == LUA_OK) run_ = Run::Finished;
	else {
		const char* m = lua_tostring(co_, -1);
		luaL_traceback(L_, co_, m ? m : "error", 0);
		error_ = lua_tostring(L_, -1);
		lua_pop(L_, 1);
		run_ = stopping_ ? Run::Stopped : Run::Failed;
	}
	luaL_unref(L_, LUA_REGISTRYINDEX, coRef_);
	coRef_ = -1;
	co_ = nullptr;
}

void Engine::received(const std::string& bytes) {
	if (bytes.empty()) return;
	// A hook.
	lua_getglobal(L_, "on_receive");
	if (lua_isfunction(L_, -1)) {
		lua_pushlstring(L_, bytes.data(), bytes.size());
		const std::string m = Impl::call(*this, 1, 0);
		if (!m.empty() && host_.log) host_.log("on_receive: " + m);
	}
	else lua_pop(L_, 1);
	// A run.
	if (run_ == Run::Running || run_ == Run::Waiting) {
		inbox_ += bytes;
		if (inbox_.size() > 4 * 1048576) inbox_.erase(0, inbox_.size() - 4 * 1048576);
		if (run_ == Run::Waiting && wait_ == Wait::Data && co_) {
			lua_pushlstring(co_, inbox_.data(), inbox_.size());
			inbox_.clear();
			resume(1);
		}
	}
}

void Engine::tick() {
	const uint64_t t = now();
	if (run_ == Run::Waiting && co_) {
		if (stopping_) { run_ = Run::Stopped; luaL_unref(L_, LUA_REGISTRYINDEX, coRef_); coRef_ = -1; co_ = nullptr; }
		else if (wait_ == Wait::Time && t >= until_) resume(0);
		else if (wait_ == Wait::Data && !inbox_.empty()) { lua_pushlstring(co_, inbox_.data(), inbox_.size()); inbox_.clear(); resume(1); }
		else if (wait_ == Wait::Data && t >= until_) { lua_pushnil(co_); resume(1); }
	}
	for (size_t i = 0; i < every_.size(); ++i) {
		if (t < every_[i].next) continue;
		every_[i].next = t + every_[i].period;
		lua_rawgeti(L_, LUA_REGISTRYINDEX, every_[i].ref);
		const std::string m = Impl::call(*this, 0, 0);
		if (!m.empty() && host_.log) host_.log("spm.every: " + m);
	}
}

void Engine::stop() {
	stopping_ = true;
	if (run_ == Run::Waiting) tick();
}

bool Engine::hasFunction(const char* name) const {
	lua_getglobal(L_, name);
	const bool f = lua_isfunction(L_, -1);
	lua_pop(L_, 1);
	return f;
}

bool Engine::filterSend(std::string& data) {
	lua_getglobal(L_, "on_send");
	if (!lua_isfunction(L_, -1)) { lua_pop(L_, 1); return true; }
	lua_pushlstring(L_, data.data(), data.size());
	const std::string m = Impl::call(*this, 1, 1);
	if (!m.empty()) { if (host_.log) host_.log("on_send: " + m); return true; }
	bool send = true;
	if (lua_isstring(L_, -1)) { size_t n = 0; const char* p = lua_tolstring(L_, -1, &n); data.assign(p, n); }
	else if (lua_isboolean(L_, -1) && !lua_toboolean(L_, -1)) send = false;
	lua_pop(L_, 1);
	return send;
}

std::vector<std::string> Engine::dissectorNames() const {
	std::vector<std::string> out;
	for (const auto& [name, ref] : dissectors_) out.push_back(name);
	return out;
}

std::vector<std::string> Engine::plotterNames() const {
	std::vector<std::string> out;
	for (const auto& [name, ref] : plotters_) out.push_back(name);
	return out;
}

std::vector<Dissector::Frame> Engine::dissect(const std::string& bytes, const std::string& only) const {
	std::vector<Dissector::Frame> out;
	Engine& e = const_cast<Engine&>(*this);
	for (const auto& [name, ref] : dissectors_) {
		if (!only.empty() && only != name) continue;
		lua_rawgeti(L_, LUA_REGISTRYINDEX, ref);
		lua_pushlstring(L_, bytes.data(), bytes.size());
		const std::string m = Impl::call(e, 1, 1);
		if (!m.empty()) {
			// Once per different error, not for every message.
			if (m != e.lastDissectError_ && host_.log) host_.log("dissector " + name + ": " + m);
			e.lastDissectError_ = m;
			continue;
		}
		if (!lua_istable(L_, -1)) { lua_pop(L_, 1); continue; }
		Dissector::Frame f;
		f.protocol = name;
		f.size = bytes.size();
		const int t = lua_gettop(L_);
		if (lua_getfield(L_, t, "checksum") == LUA_TSTRING) { f.hasChecksum = true; f.checksumText = lua_tostring(L_, -1); }
		lua_pop(L_, 1);
		if (f.hasChecksum) { lua_getfield(L_, t, "ok"); f.checksumOk = lua_isnil(L_, -1) || lua_toboolean(L_, -1); lua_pop(L_, 1); }
		if (lua_getfield(L_, t, "error") == LUA_TSTRING) f.error = lua_tostring(L_, -1);
		lua_pop(L_, 1);
		const lua_Integer n = luaL_len(L_, t);
		for (lua_Integer i = 1; i <= n; ++i) {
			if (lua_rawgeti(L_, t, i) != LUA_TTABLE) { lua_pop(L_, 1); continue; }
			const int x = lua_gettop(L_);
			Dissector::Field fd;
			// { "temp", 21.5, unit = "C" }  or  { name = "temp", value = 21.5, ... }
			if (lua_getfield(L_, x, "name") != LUA_TSTRING) { lua_pop(L_, 1); lua_rawgeti(L_, x, 1); }
			fd.name = lua_tostring(L_, -1) ? lua_tostring(L_, -1) : "?";
			lua_pop(L_, 1);
			if (lua_getfield(L_, x, "value") == LUA_TNIL) { lua_pop(L_, 1); lua_rawgeti(L_, x, 2); }
			if (lua_type(L_, -1) == LUA_TNUMBER) { fd.number = lua_tonumber(L_, -1); fd.value = formatNumber(*fd.number); }
			else if (lua_isboolean(L_, -1)) fd.value = lua_toboolean(L_, -1) ? "true" : "false";
			else if (const char* s = lua_tostring(L_, -1)) fd.value = s;
			lua_pop(L_, 1);
			if (lua_getfield(L_, x, "unit") == LUA_TSTRING) fd.value += std::string(" ") + lua_tostring(L_, -1);
			lua_pop(L_, 1);
			if (lua_getfield(L_, x, "offset") == LUA_TNUMBER) fd.offset = static_cast<size_t>(lua_tointeger(L_, -1));
			lua_pop(L_, 1);
			if (lua_getfield(L_, x, "size") == LUA_TNUMBER) fd.size = static_cast<size_t>(lua_tointeger(L_, -1));
			lua_pop(L_, 1);
			lua_getfield(L_, x, "hidden"); fd.hidden = lua_toboolean(L_, -1); lua_pop(L_, 1);
			lua_getfield(L_, x, "label"); fd.label = lua_toboolean(L_, -1); lua_pop(L_, 1);
			if (fd.offset + fd.size > bytes.size()) fd.offset = fd.size = 0;
			f.fields.push_back(std::move(fd));
			lua_pop(L_, 1);
		}
		lua_pop(L_, 1);
		out.push_back(std::move(f));
		break; // the first dissector that knows the message
	}
	return out;
}

std::vector<std::pair<std::string, double>> Engine::plot(const std::string& name, const std::string& bytes) const {
	std::vector<std::pair<std::string, double>> out;
	const auto it = plotters_.find(name);
	if (it == plotters_.end()) return out;
	Engine& e = const_cast<Engine&>(*this);
	lua_rawgeti(L_, LUA_REGISTRYINDEX, it->second);
	lua_pushlstring(L_, bytes.data(), bytes.size());
	const std::string m = Impl::call(e, 1, 1);
	if (!m.empty()) {
		if (m != e.lastDissectError_ && host_.log) host_.log("plotter " + name + ": " + m);
		e.lastDissectError_ = m;
		return out;
	}
	if (lua_istable(L_, -1)) {
		lua_pushnil(L_);
		while (lua_next(L_, -2)) {
			if (lua_type(L_, -2) == LUA_TSTRING && lua_type(L_, -1) == LUA_TNUMBER) out.emplace_back(lua_tostring(L_, -2), lua_tonumber(L_, -1));
			lua_pop(L_, 1);
		}
	}
	lua_pop(L_, 1);
	std::sort(out.begin(), out.end()); // the same order (and colours) every time
	return out;
}

}
