/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

/*!
 * \file SqlFunctions.cpp
 * \brief Implementation of SqlFunctions.h.
 */

#include "SqlFunctions.h"

#include "sqlite3mc.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace SqlFunctions {

namespace {
	/*! \brief A number of v, or false (NULL, a text that is not a number). */
	bool number(sqlite3_value* v, double& out) {
		const int t = sqlite3_value_numeric_type(v);
		if (t != SQLITE_INTEGER && t != SQLITE_FLOAT) return false;
		out = sqlite3_value_double(v);
		return true;
	}

	void result(sqlite3_context* c, double v) {
		if (std::isfinite(v)) sqlite3_result_double(c, v);
		else sqlite3_result_null(c);
	}

	// --- scalars ---

	template <double (*F)(double)>
	void unary(sqlite3_context* c, int, sqlite3_value** a) {
		double x = 0;
		if (!number(a[0], x)) { sqlite3_result_null(c); return; }
		result(c, F(x));
	}
	double sqrtOf(double x) { return x < 0 ? NAN : std::sqrt(x); }
	double expOf(double x) { return std::exp(x); }
	double lnOf(double x) { return x <= 0 ? NAN : std::log(x); }
	double log10Of(double x) { return x <= 0 ? NAN : std::log10(x); }

	void power(sqlite3_context* c, int, sqlite3_value** a) {
		double x = 0, y = 0;
		if (!number(a[0], x) || !number(a[1], y)) { sqlite3_result_null(c); return; }
		result(c, std::pow(x, y));
	}

	void logBase(sqlite3_context* c, int n, sqlite3_value** a) {
		double x = 0, b = 10;
		if (!number(a[0], x) || (n > 1 && !number(a[1], b)) || x <= 0 || b <= 0 || b == 1) { sqlite3_result_null(c); return; }
		result(c, std::log(x) / std::log(b));
	}

	/*! \brief Rounded away from zero (up) or towards zero (down) to decimals, as ROUNDUP / ROUNDDOWN of a spreadsheet. */
	template <bool Up>
	void roundTo(sqlite3_context* c, int n, sqlite3_value** a) {
		double x = 0, d = 0;
		if (!number(a[0], x) || (n > 1 && !number(a[1], d))) { sqlite3_result_null(c); return; }
		const double f = std::pow(10.0, std::clamp(std::trunc(d), -15.0, 15.0));
		// The tiny margin keeps 2.675 * 100 = 267.49999... from going the wrong way.
		const double scaled = std::abs(x) * f;
		const double r = Up ? std::ceil(scaled - 1e-9) : std::floor(scaled + 1e-9);
		result(c, std::copysign(r / f, x));
	}

	/*! \brief Each word with a capital first letter (ASCII letters; other letters are left as they are). */
	void proper(sqlite3_context* c, int, sqlite3_value** a) {
		const unsigned char* t = sqlite3_value_text(a[0]);
		if (!t) { sqlite3_result_null(c); return; }
		std::string s(reinterpret_cast<const char*>(t));
		bool start = true;
		for (char& ch : s) {
			const unsigned char u = static_cast<unsigned char>(ch);
			if (u < 0x80 && std::isalpha(u)) { ch = static_cast<char>(start ? std::toupper(u) : std::tolower(u)); start = false; }
			else start = u < 0x80 && !std::isdigit(u) && ch != '\'';
		}
		sqlite3_result_text(c, s.c_str(), static_cast<int>(s.size()), SQLITE_TRANSIENT);
	}

	double sinOf(double x) { return std::sin(x); }
	double cosOf(double x) { return std::cos(x); }
	double tanOf(double x) { return std::tan(x); }
	double asinOf(double x) { return x < -1 || x > 1 ? NAN : std::asin(x); }
	double acosOf(double x) { return x < -1 || x > 1 ? NAN : std::acos(x); }
	double atanOf(double x) { return std::atan(x); }
	double degreesOf(double x) { return x * 180.0 / 3.14159265358979323846; }
	double radiansOf(double x) { return x * 3.14159265358979323846 / 180.0; }
	/*! \brief EVEN / ODD of a spreadsheet: away from zero to the next even / odd integer. */
	double evenOf(double x) { const double r = std::ceil(std::abs(x) / 2 - 1e-12) * 2; return std::copysign(r, x); }
	double oddOf(double x) { double r = std::ceil(std::abs(x) - 1e-12); if (std::fmod(r, 2) == 0) r += 1; return std::copysign(r, x); }
	/*! \brief FACT: n! for 0 <= n <= 170 (the integer part of n). */
	double factOf(double x) {
		if (x < 0 || x > 170) return NAN;
		double r = 1;
		for (int i = 2; i <= static_cast<int>(x); ++i) r *= i;
		return r;
	}

	void atan2Of(sqlite3_context* c, int, sqlite3_value** a) {
		double x = 0, y = 0;
		if (!number(a[0], x) || !number(a[1], y) || (x == 0 && y == 0)) { sqlite3_result_null(c); return; }
		result(c, std::atan2(y, x)); // ATAN2(x, y) of a spreadsheet: x first
	}

	/*! \brief A day of a "YYYY-MM-DD..." text as a day number (Monday = 0 mod 7), or false. */
	bool dayNumber(sqlite3_value* v, int64_t& out) {
		const unsigned char* t = sqlite3_value_text(v);
		if (!t) return false;
		int y = 0, m = 0, d = 0;
		if (std::sscanf(reinterpret_cast<const char*>(t), "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 || d > 31) return false;
		// Days from civil (H. Hinnant): 1970-01-01 = 0, a Thursday.
		y -= m <= 2;
		const int64_t era = (y >= 0 ? y : y - 399) / 400;
		const int64_t yoe = y - era * 400;
		const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
		const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		out = era * 146097 + doe - 719468;
		return true;
	}
	/*! \brief NETWORKDAYS: the days Monday to Friday from d1 to d2, both counted (negative when d2 is before d1). */
	void networkDays(sqlite3_context* c, int, sqlite3_value** a) {
		int64_t d1 = 0, d2 = 0;
		if (!dayNumber(a[0], d1) || !dayNumber(a[1], d2)) { sqlite3_result_null(c); return; }
		const int sign = d2 < d1 ? -1 : 1;
		if (d2 < d1) std::swap(d1, d2);
		auto weekday = [](int64_t day) { return static_cast<int>(((day + 3) % 7 + 7) % 7); }; // 0 = Monday
		const int64_t days = d2 - d1 + 1, weeks = days / 7;
		int64_t work = weeks * 5;
		for (int64_t k = d1 + weeks * 7; k <= d2; ++k) if (weekday(k) < 5) ++work;
		sqlite3_result_int64(c, sign * work);
	}

	// --- aggregates ---

	/*! \brief The numbers of a group, kept by SQLite between the steps (allocated on the first one); k: dbt_percentile's. */
	struct Values { std::vector<double>* v; double k; };

	std::vector<double>* values(sqlite3_context* c, bool create) {
		auto* s = static_cast<Values*>(sqlite3_aggregate_context(c, create ? static_cast<int>(sizeof(Values)) : 0));
		if (!s) return nullptr;
		if (!s->v && create) s->v = new (std::nothrow) std::vector<double>();
		return s->v;
	}

	void collect(sqlite3_context* c, int, sqlite3_value** a) {
		double x = 0;
		if (!number(a[0], x)) return;
		if (std::vector<double>* v = values(c, true)) v->push_back(x);
		else sqlite3_result_error_nomem(c);
	}

	/*! \brief dbt_percentile(value, k): the numbers, and k (0 to 1) from the first row. */
	void collectK(sqlite3_context* c, int, sqlite3_value** a) {
		double x = 0, k = 0;
		if (!number(a[0], x)) return;
		std::vector<double>* v = values(c, true);
		if (!v) { sqlite3_result_error_nomem(c); return; }
		if (v->empty() && number(a[1], k)) static_cast<Values*>(sqlite3_aggregate_context(c, 0))->k = k;
		v->push_back(x);
	}

	/*! \brief PERCENTILE.INC: k between 0 and 1, linear between the two nearest values. */
	void percentileFinal(sqlite3_context* c) {
		auto* s = static_cast<Values*>(sqlite3_aggregate_context(c, 0));
		std::vector<double>* v = s ? s->v : nullptr;
		if (!v || v->empty() || s->k < 0 || s->k > 1) { sqlite3_result_null(c); delete v; return; }
		std::sort(v->begin(), v->end());
		const double pos = s->k * static_cast<double>(v->size() - 1);
		const size_t lo = static_cast<size_t>(std::floor(pos)), hi = std::min(lo + 1, v->size() - 1);
		const double r = (*v)[lo] + (pos - static_cast<double>(lo)) * ((*v)[hi] - (*v)[lo]);
		delete v;
		result(c, r);
	}

	// 0 median, 1 stdev, 2 stdevp, 3 var, 4 varp, 5 product, 6 geomean, 7 harmean, 8 avedev, 9 skew, 10 kurt, 11 mode (as the
	// spreadsheet functions: GEOMEAN / HARMEAN of positive numbers only, SKEW of 3 values or more, KURT of 4 or more, MODE of a
	// value that is there twice at least - the first one found when several are there as often)
	template <int Kind>
	void finish(sqlite3_context* c) {
		std::vector<double>* v = values(c, false);
		if (!v || v->empty()) { sqlite3_result_null(c); delete v; return; }
		const size_t n = v->size();
		const double nd = static_cast<double>(n);
		double r = NAN;
		if (Kind == 6 || Kind == 7) {
			double acc = 0;
			bool ok = true;
			for (double x : *v) { if (x <= 0) { ok = false; break; } acc += Kind == 6 ? std::log(x) : 1 / x; }
			if (ok) r = Kind == 6 ? std::exp(acc / nd) : nd / acc;
		}
		else if (Kind == 8 || Kind == 9 || Kind == 10) {
			double mean = 0;
			for (double x : *v) mean += x;
			mean /= nd;
			if (Kind == 8) { r = 0; for (double x : *v) r += std::abs(x - mean); r /= nd; }
			else if (n >= (Kind == 9 ? 3u : 4u)) {
				double ss = 0;
				for (double x : *v) ss += (x - mean) * (x - mean);
				const double sd = std::sqrt(ss / (nd - 1));
				if (sd > 0) {
					double m3 = 0, m4 = 0;
					for (double x : *v) { const double z = (x - mean) / sd; m3 += z * z * z; m4 += z * z * z * z; }
					r = Kind == 9 ? nd / ((nd - 1) * (nd - 2)) * m3
						: nd * (nd + 1) / ((nd - 1) * (nd - 2) * (nd - 3)) * m4 - 3 * (nd - 1) * (nd - 1) / ((nd - 2) * (nd - 3));
				}
			}
		}
		else if (Kind == 11) {
			std::map<double, size_t> count;
			size_t best = 1;
			for (double x : *v) best = std::max(best, ++count[x]);
			if (best > 1) for (double x : *v) if (count[x] == best) { r = x; break; }
		}
		else if (Kind == 0) {
			std::sort(v->begin(), v->end());
			r = n % 2 ? (*v)[n / 2] : ((*v)[n / 2 - 1] + (*v)[n / 2]) / 2;
		}
		else if (Kind == 5) {
			r = 1;
			for (double x : *v) r *= x;
		}
		else {
			double mean = 0;
			for (double x : *v) mean += x;
			mean /= static_cast<double>(n);
			double ss = 0;
			for (double x : *v) ss += (x - mean) * (x - mean);
			const bool sample = Kind == 1 || Kind == 3;
			if (!(sample && n < 2)) {
				const double var = ss / static_cast<double>(sample ? n - 1 : n);
				r = Kind <= 2 ? std::sqrt(var) : var;
			}
		}
		delete v;
		result(c, r);
	}

	/*! \brief dbt_list: the different texts of a group, in the order found, joined by ", " (TEXTJOIN of the values). */
	struct Texts { std::vector<std::string>* v; std::set<std::string>* seen; };

	void listStep(sqlite3_context* c, int, sqlite3_value** a) {
		const unsigned char* t = sqlite3_value_text(a[0]);
		if (!t || !*t) return;
		auto* s = static_cast<Texts*>(sqlite3_aggregate_context(c, static_cast<int>(sizeof(Texts))));
		if (!s) { sqlite3_result_error_nomem(c); return; }
		if (!s->v) { s->v = new (std::nothrow) std::vector<std::string>(); s->seen = new (std::nothrow) std::set<std::string>(); }
		if (!s->v || !s->seen) { sqlite3_result_error_nomem(c); return; }
		std::string x(reinterpret_cast<const char*>(t));
		if (s->seen->insert(x).second) s->v->push_back(std::move(x));
	}

	void listFinal(sqlite3_context* c) {
		auto* s = static_cast<Texts*>(sqlite3_aggregate_context(c, 0));
		if (!s || !s->v || s->v->empty()) sqlite3_result_null(c);
		else {
			std::string out;
			for (const std::string& x : *s->v) { if (!out.empty()) out += ", "; out += x; }
			sqlite3_result_text(c, out.c_str(), static_cast<int>(out.size()), SQLITE_TRANSIENT);
		}
		if (s) { delete s->v; delete s->seen; }
	}

	/*! \brief dbt_first / dbt_last: the value of the record with the smallest / largest key (any type of value). */
	struct Pick { bool has; sqlite3_value* key; sqlite3_value* value; };

	template <bool Last>
	void pickStep(sqlite3_context* c, int, sqlite3_value** a) {
		if (sqlite3_value_type(a[1]) == SQLITE_NULL) return;
		auto* p = static_cast<Pick*>(sqlite3_aggregate_context(c, static_cast<int>(sizeof(Pick))));
		if (!p) { sqlite3_result_error_nomem(c); return; }
		const double k = sqlite3_value_double(a[0]);
		const bool better = !p->has || (Last ? k > sqlite3_value_double(p->key) : k < sqlite3_value_double(p->key));
		if (!better) return;
		sqlite3_value_free(p->key);
		sqlite3_value_free(p->value);
		p->key = sqlite3_value_dup(a[0]);
		p->value = sqlite3_value_dup(a[1]);
		p->has = p->key && p->value;
	}

	void pickFinal(sqlite3_context* c) {
		auto* p = static_cast<Pick*>(sqlite3_aggregate_context(c, 0));
		if (!p || !p->has) sqlite3_result_null(c);
		else sqlite3_result_value(c, p->value);
		if (p) { sqlite3_value_free(p->key); sqlite3_value_free(p->value); }
	}

	void scalar(sqlite3* db, const char* name, int args, void (*f)(sqlite3_context*, int, sqlite3_value**)) {
		sqlite3_create_function_v2(db, name, args, SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS, nullptr, f, nullptr, nullptr, nullptr);
	}
	void aggregate(sqlite3* db, const char* name, int args, void (*step)(sqlite3_context*, int, sqlite3_value**), void (*final)(sqlite3_context*)) {
		sqlite3_create_function_v2(db, name, args, SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS, nullptr, nullptr, step, final, nullptr);
	}
}

void install(sqlite3* db) {
	if (!db) return;
	scalar(db, "dbt_power", 2, power);
	scalar(db, "dbt_sqrt", 1, unary<sqrtOf>);
	scalar(db, "dbt_exp", 1, unary<expOf>);
	scalar(db, "dbt_ln", 1, unary<lnOf>);
	scalar(db, "dbt_log10", 1, unary<log10Of>);
	scalar(db, "dbt_log", 1, logBase);
	scalar(db, "dbt_log", 2, logBase);
	scalar(db, "dbt_roundup", 1, roundTo<true>);
	scalar(db, "dbt_roundup", 2, roundTo<true>);
	scalar(db, "dbt_rounddown", 1, roundTo<false>);
	scalar(db, "dbt_rounddown", 2, roundTo<false>);
	scalar(db, "dbt_proper", 1, proper);
	aggregate(db, "dbt_median", 1, collect, finish<0>);
	aggregate(db, "dbt_stdev", 1, collect, finish<1>);
	aggregate(db, "dbt_stdevp", 1, collect, finish<2>);
	aggregate(db, "dbt_var", 1, collect, finish<3>);
	aggregate(db, "dbt_varp", 1, collect, finish<4>);
	aggregate(db, "dbt_product", 1, collect, finish<5>);
	aggregate(db, "dbt_geomean", 1, collect, finish<6>);
	aggregate(db, "dbt_harmean", 1, collect, finish<7>);
	aggregate(db, "dbt_avedev", 1, collect, finish<8>);
	aggregate(db, "dbt_skew", 1, collect, finish<9>);
	aggregate(db, "dbt_kurt", 1, collect, finish<10>);
	aggregate(db, "dbt_mode", 1, collect, finish<11>);
	aggregate(db, "dbt_percentile", 2, collectK, percentileFinal);
	aggregate(db, "dbt_list", 1, listStep, listFinal);
	scalar(db, "dbt_sin", 1, unary<sinOf>);
	scalar(db, "dbt_cos", 1, unary<cosOf>);
	scalar(db, "dbt_tan", 1, unary<tanOf>);
	scalar(db, "dbt_asin", 1, unary<asinOf>);
	scalar(db, "dbt_acos", 1, unary<acosOf>);
	scalar(db, "dbt_atan", 1, unary<atanOf>);
	scalar(db, "dbt_atan2", 2, atan2Of);
	scalar(db, "dbt_degrees", 1, unary<degreesOf>);
	scalar(db, "dbt_radians", 1, unary<radiansOf>);
	scalar(db, "dbt_even", 1, unary<evenOf>);
	scalar(db, "dbt_odd", 1, unary<oddOf>);
	scalar(db, "dbt_fact", 1, unary<factOf>);
	scalar(db, "dbt_networkdays", 2, networkDays);
	aggregate(db, "dbt_first", 2, pickStep<false>, pickFinal);
	aggregate(db, "dbt_last", 2, pickStep<true>, pickFinal);
}

} // namespace SqlFunctions
