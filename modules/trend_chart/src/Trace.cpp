/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

/*!
 * \file Trace.cpp
 * \brief Implementation of Trace.h (not traced itself).
 */

#include "Trace.h"

#include <algorithm>
#include <format>
#include <unordered_map>
#include <vector>

namespace Trace::detail {
	std::string functionName(const char* pretty) {
		// The same literal comes back on every call of a function: remember the result per thread.
		thread_local std::unordered_map<const char*, std::string> cache;
		const auto it = cache.find(pretty);
		if (it != cache.end()) return it->second;
		const std::string s = pretty;
		// the parameter list: the first '(' outside template brackets after the name
		size_t open = std::string::npos;
		int angle = 0;
		for (size_t i = 0; i < s.size(); ++i) {
			const char c = s[i];
			if (c == '<') ++angle;
			else if (c == '>' && angle > 0) --angle;
			else if (c == '(' && angle == 0) {
				// "operator()" keeps its parentheses
				if (i >= 8 && s.compare(i - 8, 8, "operator") == 0 && i + 1 < s.size() && s[i + 1] == ')') { ++i; continue; }
				open = i;
				break;
			}
		}
		std::string head = s.substr(0, open);
		// the name is the last word outside template brackets ("bool __cdecl DevicePage::connect" -> "DevicePage::connect")
		size_t start = 0;
		angle = 0;
		for (size_t i = 0; i < head.size(); ++i) {
			const char c = head[i];
			if (c == '<') ++angle;
			else if (c == '>' && angle > 0) --angle;
			else if ((c == ' ' || c == '*' || c == '&') && angle == 0) start = i + 1;
		}
		std::string name = head.substr(start);
		// "{anonymous}::" / "`anonymous namespace'::" add nothing for the reader
		for (const char* noise : { "{anonymous}::", "`anonymous namespace'::", "`anonymous-namespace'::", "(anonymous namespace)::" }) {
			const size_t p = name.find(noise);
			if (p != std::string::npos) name.erase(p, std::char_traits<char>::length(noise));
		}
		if (cache.size() > 20000) cache.clear();
		cache.emplace(pretty, name);
		return name;
	}

	namespace {
		thread_local std::vector<Frame*> t_open; // the traced calls in progress on this thread, outermost first

		std::string indent(int depth) { return std::string(static_cast<size_t>(std::min(depth, 20)) * 2, ' '); }

		struct Rate {
			std::chrono::steady_clock::time_point since;
			int calls = 0;
			long long skipped = 0;
			bool wrote = false; // a traced call of this function wrote a line in this second
			const char* function = nullptr;
		};

		void reportSkipped(Rate& r, std::chrono::steady_clock::time_point now) {
			const bool worth = r.wrote; // skipped calls of a function whose calls show nothing are not worth a line
			r.wrote = false;
			if (r.skipped == 0) return;
			if (!worth) { r.skipped = 0; return; }
			const double s = std::chrono::duration<double>(now - r.since).count();
			Log::trace(std::format("   {}: {} more call(s) in {:.1f} s not traced (more than {} a second)",
				functionName(r.function), r.skipped, s, kMaxCallsPerSecond));
			r.skipped = 0;
		}
	}

	bool admit(const char* function, Frame& frame) {
		thread_local std::unordered_map<const char*, Rate> rates;
		thread_local std::chrono::steady_clock::time_point lastSweep;
		const auto now = std::chrono::steady_clock::now();
		// functions that stopped being called still report what was skipped
		if (now - lastSweep >= std::chrono::seconds(1)) {
			lastSweep = now;
			for (auto& [f, r] : rates)
				if (r.skipped > 0 && now - r.since >= std::chrono::seconds(1)) { reportSkipped(r, now); r.since = now; r.calls = 0; }
		}
		Rate& r = rates[function];
		r.function = function;
		if (r.calls == 0 && r.skipped == 0) r.since = now;
		if (now - r.since >= std::chrono::seconds(1)) {
			reportSkipped(r, now);
			r.since = now;
			r.calls = 0;
		}
		if (r.calls >= kMaxCallsPerSecond) { ++r.skipped; return false; }
		++r.calls;
		frame.wrote = &r.wrote; // map values keep their address
		return true;
	}

	void beforeLine() {
		// something is about to be logged inside these calls: their "->" lines go first, outermost first
		for (Frame* f : t_open) {
			if (f->shown) continue;
			f->shown = true; // first: the line below comes back here
			Log::trace("-> " + indent(f->depth) + f->entry);
		}
	}

	void open(Frame& frame) {
		frame.depth = static_cast<int>(t_open.size());
		t_open.push_back(&frame);
	}

	void close(Frame& frame, double ms) {
		while (!t_open.empty()) { // LIFO; never leave a dangling frame
			Frame* top = t_open.back();
			t_open.pop_back();
			if (top == &frame) break;
		}
		const std::string time = std::format(" {:.{}f} ms", ms, ms < 10 ? 3 : 1);
		if (frame.shown) Log::trace("<- " + indent(frame.depth) + frame.name + time);
		else if (ms >= kMinSilentMs) Log::trace("-- " + indent(frame.depth) + frame.entry + time);
		else return; // a quick call that logged nothing is not worth a line
		if (frame.wrote) *frame.wrote = true;
	}
}
