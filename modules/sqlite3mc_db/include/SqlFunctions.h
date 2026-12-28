/*
 * Copyright (C) 2026 Fation Coga
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * This file is part of SQLite DB Tools (private source; the program's license: LICENSE.md).
 */

#pragma once

struct sqlite3;

/*!
 * \file SqlFunctions.h
 * \brief SQL functions of SQLite DB Tools, installed on every connection it opens (Database::open), for the expressions of
 * statistics and documents (Expr.h with Options::engineFunctions): what SQLite does not have on its own.
 *
 *     scalars:    dbt_power(x, y)  dbt_sqrt(x)  dbt_exp(x)  dbt_ln(x)  dbt_log10(x)  dbt_log(x, base)
 *                 dbt_roundup(x, decimals)  dbt_rounddown(x, decimals)  dbt_proper(text)
 *     aggregates: dbt_median(x)  dbt_stdev(x)  dbt_stdevp(x)  dbt_var(x)  dbt_varp(x)  dbt_product(x)
 *                 dbt_first(key, x)  dbt_last(key, x)  (the value of the record with the smallest / largest key)
 *
 * Only numbers count (NULL and texts are skipped, as in a spreadsheet); a result that does not exist (the square root of
 * a negative number, the deviation of one value) is NULL. They are never used in triggers (automations), so a database
 * stays usable by any other SQLite tool. No GUI.
 */
namespace SqlFunctions {
	/*! \brief Installs the functions on db (again on the same connection: replaced). */
	void install(sqlite3* db);
}
