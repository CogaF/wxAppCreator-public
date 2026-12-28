/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SerialPortManager - see LICENSE.md.
 */

/*!
 * \file Cli.cpp
 * \brief Implementation of Cli.h.
 */

#include "Cli.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace Cli {

bool wanted(const std::vector<std::string>& args) {
	for (const std::string& a : args)
		if (a == "--run" || a == "--lua" || a == "--help" || a == "-h" || a == "/?") return true;
	return false;
}

std::string usage() {
	return "SerialPortManager - running a test sequence or a Lua script without windows\n\n"
		"  SerialPM --run SCRIPT --port PORT [--baud 9600] [--frame 8N1] [--flow none|rtscts|xonxoff]\n"
		"           [--junit REPORT.xml] [--csv LOG.csv] [--max-seconds N] [--quiet]\n"
		"  SerialPM --lua SCRIPT.lua --port PORT  (the same options; spm.check / pass / fail are the results)\n\n"
		"  PORT      COM3, /dev/ttyUSB0, tcp://host:port, rfc2217://host:port\n"
		"  --frame   data bits, parity (N E O M S), stop bits (1, 1.5, 2): 8N1, 7E1, 8N2 ...\n"
		"  --junit   a JUnit XML report (a test case per expect)\n"
		"  --csv     everything sent and received, with the time\n"
		"  --quiet   only the result line\n\n"
		"Exit code: 0 passed, 1 failed, 2 wrong arguments or script, 3 port error, 4 not licensed.\n"
		"From cmd.exe:  start /wait \"\" SerialPM.exe --run test.seq --port COM3   (then %ERRORLEVEL%)\n";
}

std::optional<Options> parse(const std::vector<std::string>& args, std::string& error) {
	Options o;
	auto value = [&](size_t& i) -> std::optional<std::string> {
		if (i + 1 >= args.size()) { error = args[i] + " needs a value"; return std::nullopt; }
		return args[++i];
	};
	for (size_t i = 0; i < args.size(); ++i) {
		const std::string& a = args[i];
		if (a == "--help" || a == "-h" || a == "/?") { o.help = true; continue; }
		if (a == "--quiet") { o.quiet = true; continue; }
		std::optional<std::string> v;
		if (a == "--run" || a == "--lua" || a == "--port" || a == "--baud" || a == "--frame" || a == "--flow" || a == "--junit" || a == "--csv" || a == "--max-seconds") {
			v = value(i);
			if (!v) return std::nullopt;
		}
		else { error = "unknown argument " + a; return std::nullopt; }
		if (a == "--run" || a == "--lua") { o.script = *v; o.lua = a == "--lua"; }
		else if (a == "--port") o.port = *v;
		else if (a == "--junit") o.junit = *v;
		else if (a == "--csv") o.csv = *v;
		else if (a == "--baud" || a == "--max-seconds") {
			char* end = nullptr;
			const long n = std::strtol(v->c_str(), &end, 10);
			if (*end != '\0' || n <= 0 || (a == "--max-seconds" && n > 864000)) { error = a + ": a positive number"; return std::nullopt; }
			if (a == "--baud") o.baud = static_cast<uint32_t>(n);
			else o.maxSeconds = static_cast<int>(n);
		}
		else if (a == "--flow") {
			if (*v != "none" && *v != "rtscts" && *v != "xonxoff") { error = "--flow: none, rtscts or xonxoff"; return std::nullopt; }
			o.flow = *v;
		}
		else if (a == "--frame") {
			const std::string& f = *v; // 8N1, 7E1, 8N1.5, 8N2
			if (f.size() < 3 || f[0] < '5' || f[0] > '8') { error = "--frame: like 8N1 or 7E1"; return std::nullopt; }
			const char p = static_cast<char>(std::toupper(static_cast<unsigned char>(f[1])));
			const std::string stop = f.substr(2);
			if (std::string("NEOMS").find(p) == std::string::npos || (stop != "1" && stop != "1.5" && stop != "2")) { error = "--frame: like 8N1 or 7E1"; return std::nullopt; }
			o.dataBits = f[0] - '0';
			o.parity = p;
			o.stopBits = stop == "1" ? 1 : stop == "2" ? 2 : 1.5;
		}
	}
	if (o.help) return o;
	if (o.script.empty()) { error = "--run SCRIPT (or --lua SCRIPT.lua) is missing"; return std::nullopt; }
	if (o.port.empty()) { error = "--port PORT is missing"; return std::nullopt; }
	return o;
}

std::string xmlEscape(const std::string& text) {
	std::string out;
	for (const char c : text) {
		switch (c) {
		case '&': out += "&amp;"; break;
		case '<': out += "&lt;"; break;
		case '>': out += "&gt;"; break;
		case '"': out += "&quot;"; break;
		case '\'': out += "&apos;"; break;
		default:
			if (static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\t') {
				char buf[8];
				std::snprintf(buf, sizeof buf, "\\x%02X", static_cast<unsigned char>(c));
				out += buf;
			}
			else out += c;
		}
	}
	return out;
}

std::string junitXml(const std::string& suite, const std::vector<Result>& results, uint64_t totalMs, const std::string& error) {
	int failures = 0;
	for (const Result& r : results) failures += r.passed ? 0 : 1;
	char seconds[32];
	std::snprintf(seconds, sizeof seconds, "%.3f", totalMs / 1000.0);
	std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	out += "<testsuites>\n  <testsuite name=\"" + xmlEscape(suite) + "\" tests=\"" + std::to_string(results.size() + (error.empty() ? 0 : 1))
		+ "\" failures=\"" + std::to_string(failures) + "\" errors=\"" + (error.empty() ? "0" : "1") + "\" time=\"" + seconds + "\">\n";
	for (const Result& r : results) {
		out += "    <testcase classname=\"" + xmlEscape(suite) + "\" name=\"" + xmlEscape(r.name) + "\"";
		if (r.passed) out += "/>\n";
		else out += ">\n      <failure message=\"" + xmlEscape(r.message) + "\"/>\n    </testcase>\n";
	}
	if (!error.empty()) out += "    <testcase classname=\"" + xmlEscape(suite) + "\" name=\"run\">\n      <error message=\"" + xmlEscape(error) + "\"/>\n    </testcase>\n";
	out += "  </testsuite>\n</testsuites>\n";
	return out;
}

}
