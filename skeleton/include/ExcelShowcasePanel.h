#pragma once

// Excel (.xlsx via OpenXLSX-NX & .xls via libxls) showcase panel for ModuleShowcaseTabs.h.
// Compact, non-bulky inspector ribbons + virtual wxGrid table view (view-only by default,
// double-click / right-click to edit .xlsx cells, insert functions, or follow formula relations).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/cursor.h>
#include <wx/dataobj.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/graphics.h>
#include <wx/grid.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/print.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/textdlg.h>

#if defined(APP_WITH_OPENXLSX) && __has_include(<OpenXLSX/OpenXLSX.hpp>)
#include <OpenXLSX/OpenXLSX.hpp>
#if __has_include(<OpenXLSX/headers/XLMergeCells.hpp>)
#include <OpenXLSX/headers/XLMergeCells.hpp>
#endif
#define SHOWCASE_HAS_OPENXLSX 1
#elif defined(APP_WITH_OPENXLSX) && __has_include(<OpenXLSX.hpp>)
#include <OpenXLSX.hpp>
#if __has_include(<headers/XLMergeCells.hpp>)
#include <headers/XLMergeCells.hpp>
#endif
#define SHOWCASE_HAS_OPENXLSX 1
#endif

#if defined(APP_WITH_LIBXLS) && __has_include(<xls.h>)
#include <xls.h>
#define SHOWCASE_HAS_LIBXLS 1
#endif

#if defined(APP_WITH_PDF) && __has_include(<podofo/podofo.h>)
#include <podofo/podofo.h>
#define SHOWCASE_EXCEL_HAS_PODOFO 1
#endif

namespace ModuleShowcase::ExcelUI {

	enum class WorkbookKind { None, Xlsx, Xls };

	struct CellData {
		std::string value;
		std::string formula; // with leading '=' if formula text is known
		std::string typeTag = "Empty";
		std::string mergeRange;
		bool isFormula = false;
		bool isCrossSheet = false;
		bool edited = false;
	};

	struct SheetData {
		std::string name;
		int rows = 0;
		int cols = 0;
		std::vector<std::vector<CellData>> cells;
		std::vector<std::string> merges;
	};

	struct RelationEntry {
		enum class Kind { Formula, CrossSheet, Merge };
		Kind kind = Kind::Formula;
		int sheetIdx = 0;
		int row = 0;
		int col = 0;
		int targetSheetIdx = -1;
		int targetRow1 = 0;
		int targetCol1 = 0;
		int targetRow2 = 0;
		int targetCol2 = 0;
		std::string location;
		std::string target;
		std::string expression;
	};

	struct WorkbookData {
		WorkbookKind kind = WorkbookKind::None;
		std::filesystem::path filePath;
		std::vector<SheetData> sheets;
		std::vector<RelationEntry> relations;

		bool empty() const { return kind == WorkbookKind::None || sheets.empty(); }
		bool editable() const {
#ifdef SHOWCASE_HAS_OPENXLSX
			return kind == WorkbookKind::Xlsx;
#else
			return false;
#endif
		}
	};

	inline std::string trimStr(const std::string& s) {
		size_t a = 0;
		while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
		size_t b = s.size();
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
		return s.substr(a, b - a);
	}

	inline std::string lowerAscii(std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	}

	inline std::string colLetter(int col0) {
		if (col0 < 0) return "?";
		std::string out;
		int c = col0 + 1;
		while (c > 0) {
			const int rem = (c - 1) % 26;
			out.insert(out.begin(), static_cast<char>('A' + rem));
			c = (c - 1) / 26;
		}
		return out;
	}

	inline std::string cellRefName(int row0, int col0) {
		return colLetter(col0) + std::to_string(row0 + 1);
	}

	inline std::string formatDoubleClean(double v) {
		if (!std::isfinite(v)) return "";
		if (std::abs(v - std::round(v)) < 1e-9 && std::abs(v) < 1e15) {
			return std::to_string(static_cast<long long>(std::llround(v)));
		}
		std::ostringstream ss;
		ss << std::fixed << std::setprecision(6) << v;
		std::string s = ss.str();
		auto dot = s.find('.');
		if (dot != std::string::npos) {
			while (!s.empty() && s.back() == '0') s.pop_back();
			if (!s.empty() && s.back() == '.') s.pop_back();
		}
		return s;
	}

	inline bool parseCellRef(const std::string& raw, int& row0, int& col0) {
		std::string s;
		for (char c : raw) {
			if (c != '$') s.push_back(c);
		}
		if (s.size() < 2) return false;
		size_t i = 0;
		int col = 0;
		while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) {
			const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
			if (up < 'A' || up > 'Z') return false;
			col = col * 26 + (up - 'A' + 1);
			++i;
			if (col > 16384) return false;
		}
		if (i == 0 || i >= s.size()) return false;
		int row = 0;
		while (i < s.size()) {
			if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
			row = row * 10 + (s[i] - '0');
			++i;
			if (row > 1048576) return false;
		}
		if (row <= 0 || col <= 0) return false;
		row0 = row - 1;
		col0 = col - 1;
		return true;
	}

	inline bool parseRangeRef(const std::string& raw, int& r1, int& c1, int& r2, int& c2) {
		const auto colon = raw.find(':');
		if (colon == std::string::npos) {
			if (!parseCellRef(raw, r1, c1)) return false;
			r2 = r1;
			c2 = c1;
			return true;
		}
		if (!parseCellRef(raw.substr(0, colon), r1, c1)) return false;
		if (!parseCellRef(raw.substr(colon + 1), r2, c2)) return false;
		if (r1 > r2) std::swap(r1, r2);
		if (c1 > c2) std::swap(c1, c2);
		return true;
	}

	inline int findSheetIndex(const std::vector<SheetData>& sheets, const std::string& name) {
		std::string clean = trimStr(name);
		if (clean.size() >= 2 && clean.front() == '\'' && clean.back() == '\'') {
			clean = clean.substr(1, clean.size() - 2);
		}
		const std::string targetLow = lowerAscii(clean);
		for (size_t i = 0; i < sheets.size(); ++i) {
			if (lowerAscii(sheets[i].name) == targetLow) return static_cast<int>(i);
		}
		return -1;
	}

	struct ParsedRefTarget {
		int sheetIdx = 0;
		int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
		std::string label;
		bool crossSheet = false;
	};

	inline std::vector<ParsedRefTarget> extractFormulaRefs(const std::string& formula, int curSheet,
		const std::vector<SheetData>& sheets) {
		std::vector<ParsedRefTarget> out;
		if (formula.empty()) return out;
		size_t i = 0;
		const size_t n = formula.size();
		while (i < n) {
			if (formula[i] == '"') {
				++i;
				while (i < n && formula[i] != '"') ++i;
				if (i < n) ++i;
				continue;
			}
			// Optional quoted or unquoted sheet prefix before '!'
			int refSheet = curSheet;
			bool cross = false;
			if (formula[i] == '\'') {
				const size_t closeQ = formula.find('\'', i + 1);
				if (closeQ != std::string::npos && closeQ + 1 < n && formula[closeQ + 1] == '!') {
					const std::string sname = formula.substr(i + 1, closeQ - i - 1);
					const int idx = findSheetIndex(sheets, sname);
					if (idx >= 0) {
						refSheet = idx;
						cross = (idx != curSheet);
						i = closeQ + 2;
					}
				}
			}
			if (i < n && (std::isalpha(static_cast<unsigned char>(formula[i])) || formula[i] == '$' || formula[i] == '_')) {
				const size_t start = i;
				while (i < n && (std::isalnum(static_cast<unsigned char>(formula[i])) || formula[i] == '_' || formula[i] == '$')) ++i;
				std::string tok = formula.substr(start, i - start);
				if (i < n && formula[i] == '!') {
					const int idx = findSheetIndex(sheets, tok);
					if (idx >= 0) {
						refSheet = idx;
						cross = (idx != curSheet);
						++i;
						const size_t refStart = i;
						while (i < n && (std::isalnum(static_cast<unsigned char>(formula[i])) || formula[i] == '$' || formula[i] == ':')) ++i;
						tok = formula.substr(refStart, i - refStart);
					}
				} else if (i < n && formula[i] == ':') {
					++i;
					while (i < n && (std::isalnum(static_cast<unsigned char>(formula[i])) || formula[i] == '$')) ++i;
					tok = formula.substr(start, i - start);
				} else if (i < n && formula[i] == '(') {
					continue; // function name like SUM(
				}
				int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
				if (parseRangeRef(tok, r1, c1, r2, c2)) {
					std::string lbl;
					if (cross && refSheet >= 0 && static_cast<size_t>(refSheet) < sheets.size()) {
						lbl = sheets[static_cast<size_t>(refSheet)].name + "!";
					}
					lbl += cellRefName(r1, c1);
					if (r1 != r2 || c1 != c2) lbl += ":" + cellRefName(r2, c2);
					out.push_back({ refSheet, r1, c1, r2, c2, lbl, cross });
					continue;
				}
			}
			++i;
		}
		return out;
	}

	inline void rebuildRelations(WorkbookData& wb) {
		wb.relations.clear();
		for (size_t s = 0; s < wb.sheets.size(); ++s) {
			SheetData& sh = wb.sheets[s];
			for (const auto& m : sh.merges) {
				int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
				if (parseRangeRef(m, r1, c1, r2, c2)) {
					for (int r = r1; r <= r2 && r < sh.rows; ++r) {
						for (int c = c1; c <= c2 && c < sh.cols; ++c) {
							sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].mergeRange = m;
						}
					}
					wb.relations.push_back({
						RelationEntry::Kind::Merge,
						static_cast<int>(s), r1, c1, static_cast<int>(s), r1, c1, r2, c2,
						sh.name + "!" + m,
						sh.name + "!" + m,
						"Merged " + std::to_string(r2 - r1 + 1) + "x" + std::to_string(c2 - c1 + 1)
					});
				}
			}
			for (int r = 0; r < sh.rows; ++r) {
				for (int c = 0; c < sh.cols; ++c) {
					CellData& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
					cd.isCrossSheet = false;
					if (!cd.isFormula && cd.formula.empty()) continue;
					const auto refs = extractFormulaRefs(cd.formula, static_cast<int>(s), wb.sheets);
					if (refs.empty()) {
						wb.relations.push_back({
							RelationEntry::Kind::Formula,
							static_cast<int>(s), r, c, static_cast<int>(s), r, c, r, c,
							sh.name + "!" + cellRefName(r, c),
							"(cached / expression)",
							cd.formula.empty() ? cd.value : cd.formula
						});
					} else {
						for (const auto& ref : refs) {
							if (ref.crossSheet) cd.isCrossSheet = true;
							wb.relations.push_back({
								ref.crossSheet ? RelationEntry::Kind::CrossSheet : RelationEntry::Kind::Formula,
								static_cast<int>(s), r, c, ref.sheetIdx, ref.r1, ref.c1, ref.r2, ref.c2,
								sh.name + "!" + cellRefName(r, c),
								ref.label,
								cd.formula
							});
						}
					}
				}
			}
		}
	}

	inline bool tryParseNumber(const std::string& s, double& out) {
		const std::string t = trimStr(s);
		if (t.empty()) return false;
		char* end = nullptr;
		out = std::strtod(t.c_str(), &end);
		return end != t.c_str() && *end == '\0' && std::isfinite(out);
	}

	inline std::string evaluateSimpleFormulaPreview(const WorkbookData& wb, int curSheet, const std::string& rawFormula) {
		std::string expr = trimStr(rawFormula);
		if (!expr.empty() && expr[0] == '=') expr = trimStr(expr.substr(1));
		if (expr.empty()) return "";
		const auto lp = expr.find('(');
		const auto rp = expr.rfind(')');
		if (lp != std::string::npos && rp != std::string::npos && rp > lp) {
			const std::string fn = lowerAscii(trimStr(expr.substr(0, lp)));
			const std::string arg = trimStr(expr.substr(lp + 1, rp - lp - 1));
			int targetSheet = curSheet;
			std::string rangeTok = arg;
			const auto bang = arg.find('!');
			if (bang != std::string::npos) {
				const int idx = findSheetIndex(wb.sheets, arg.substr(0, bang));
				if (idx >= 0) targetSheet = idx;
				rangeTok = trimStr(arg.substr(bang + 1));
			}
			int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
			if (targetSheet >= 0 && static_cast<size_t>(targetSheet) < wb.sheets.size() && parseRangeRef(rangeTok, r1, c1, r2, c2)) {
				const SheetData& sh = wb.sheets[static_cast<size_t>(targetSheet)];
				std::vector<double> vals;
				for (int r = r1; r <= r2 && r < sh.rows; ++r) {
					for (int c = c1; c <= c2 && c < sh.cols; ++c) {
						double v = 0.0;
						if (tryParseNumber(sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value, v)) {
							vals.push_back(v);
						}
					}
				}
				if (fn == "count") return std::to_string(vals.size());
				if (vals.empty()) return "0";
				double sum = 0.0, mn = vals[0], mx = vals[0];
				for (double v : vals) {
					sum += v;
					mn = (std::min)(mn, v);
					mx = (std::max)(mx, v);
				}
				if (fn == "sum") return formatDoubleClean(sum);
				if (fn == "average" || fn == "avg") return formatDoubleClean(sum / static_cast<double>(vals.size()));
				if (fn == "min") return formatDoubleClean(mn);
				if (fn == "max") return formatDoubleClean(mx);
			}
		}
		// Simple direct reference (=A1 or =Summary!B2)
		int targetSheet = curSheet;
		std::string tok = expr;
		const auto bang = expr.find('!');
		if (bang != std::string::npos) {
			const int idx = findSheetIndex(wb.sheets, expr.substr(0, bang));
			if (idx >= 0) targetSheet = idx;
			tok = trimStr(expr.substr(bang + 1));
		}
		int r = 0, c = 0;
		if (targetSheet >= 0 && static_cast<size_t>(targetSheet) < wb.sheets.size() && parseCellRef(tok, r, c)) {
			const SheetData& sh = wb.sheets[static_cast<size_t>(targetSheet)];
			if (r < sh.rows && c < sh.cols) return sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value;
		}
		return "(formula saved for Excel)";
	}

	inline bool loadWorkbookFromFile(const std::filesystem::path& path, WorkbookData& out, std::string& error) {
		out = WorkbookData{};
		std::string ext = lowerAscii(path.extension().string());

#ifdef SHOWCASE_HAS_OPENXLSX
		if (ext == ".xlsx" || ext == ".xlsm") {
			try {
				OpenXLSX::XLDocument doc;
				doc.open(path.string());
				auto wb = doc.workbook();
				const auto names = wb.worksheetNames();
				if (names.empty()) {
					error = "Workbook has no worksheets.";
					return false;
				}
				out.kind = WorkbookKind::Xlsx;
				out.filePath = path;
				for (const auto& sname : names) {
					auto wks = wb.worksheet(sname);
					SheetData sh;
					sh.name = sname;
					sh.rows = static_cast<int>((std::min<uint32_t>)(wks.rowCount(), 4000));
					sh.cols = static_cast<int>((std::min<uint16_t>)(wks.columnCount(), 128));
					sh.rows = (std::max)(sh.rows, 1);
					sh.cols = (std::max)(sh.cols, 1);
					sh.cells.assign(static_cast<size_t>(sh.rows), std::vector<CellData>(static_cast<size_t>(sh.cols)));

					const auto& merges = wks.merges();
					for (size_t mi = 0; mi < merges.count(); ++mi) {
						const char* mr = merges.merge(mi);
						if (mr && *mr) sh.merges.emplace_back(mr);
					}

					const uint32_t maxR = (std::min<uint32_t>)(wks.rowCount(), 4000);
					const uint16_t maxC = (std::min<uint16_t>)(wks.columnCount(), 128);
					for (uint32_t r = 1; r <= maxR; ++r) {
						for (uint16_t c = 1; c <= maxC; ++c) {
							const auto cell = wks.cell(r, c);
							CellData& cd = sh.cells[static_cast<size_t>(r - 1)][static_cast<size_t>(c - 1)];
							if (cell.hasFormula()) {
								cd.isFormula = true;
								std::string f = cell.formula().get();
								if (!f.empty() && f[0] != '=') f = "=" + f;
								cd.formula = f;
							}
							const auto& val = cell.value();
							switch (val.type()) {
							case OpenXLSX::XLValueType::Empty:
								cd.typeTag = cd.isFormula ? "Formula" : "Empty";
								break;
							case OpenXLSX::XLValueType::Boolean:
								cd.typeTag = cd.isFormula ? "Formula" : "Bool";
								cd.value = val.get<bool>() ? "TRUE" : "FALSE";
								break;
							case OpenXLSX::XLValueType::Integer:
								cd.typeTag = cd.isFormula ? "Formula" : "Int";
								cd.value = std::to_string(val.get<int64_t>());
								break;
							case OpenXLSX::XLValueType::Float:
								cd.typeTag = cd.isFormula ? "Formula" : "Float";
								cd.value = formatDoubleClean(val.get<double>());
								break;
							case OpenXLSX::XLValueType::Error:
								cd.typeTag = "Error";
								cd.value = val.get<std::string>();
								break;
							case OpenXLSX::XLValueType::String:
								cd.typeTag = cd.isFormula ? "Formula" : "Text";
								cd.value = val.get<std::string>();
								break;
							case OpenXLSX::XLValueType::RichText:
								cd.typeTag = cd.isFormula ? "Formula" : "Text";
								cd.value = val.get<OpenXLSX::XLRichText>().plainText();
								break;
							}
							if (cd.isFormula && cd.value.empty() && !cd.formula.empty()) {
								cd.value = cd.formula;
							}
						}
					}
					out.sheets.push_back(std::move(sh));
				}
				doc.close();
				rebuildRelations(out);
				// Evaluate missing cached values for formulas when created cleanly without Excel calc
				for (size_t s = 0; s < out.sheets.size(); ++s) {
					auto& sh = out.sheets[s];
					for (int r = 0; r < sh.rows; ++r) {
						for (int c = 0; c < sh.cols; ++c) {
							auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
							if (cd.isFormula && !cd.formula.empty() && cd.value == cd.formula) {
								const std::string prev = evaluateSimpleFormulaPreview(out, static_cast<int>(s), cd.formula);
								if (!prev.empty() && prev[0] != '(') cd.value = prev;
							}
						}
					}
				}
				return true;
			} catch (const std::exception& ex) {
				error = std::string("OpenXLSX failed: ") + ex.what();
				return false;
			}
		}
#endif

#ifdef SHOWCASE_HAS_LIBXLS
		if (ext == ".xls") {
			xls::xls_error_t xerr = xls::LIBXLS_OK;
			xls::xlsWorkBook* wb = xls::xls_open_file(path.string().c_str(), "UTF-8", &xerr);
			if (!wb) {
				error = std::string("libxls failed: ") + (xls::xls_getError(xerr) ? xls::xls_getError(xerr) : "open error");
				return false;
			}
			out.kind = WorkbookKind::Xls;
			out.filePath = path;
			for (uint32_t si = 0; si < wb->sheets.count; ++si) {
				xls::xlsWorkSheet* ws = xls::xls_getWorkSheet(wb, static_cast<int>(si));
				if (!ws) continue;
				xls::xls_parseWorkSheet(ws);
				SheetData sh;
				sh.name = wb->sheets.sheet[si].name ? wb->sheets.sheet[si].name : ("Sheet" + std::to_string(si + 1));
				sh.rows = static_cast<int>((std::min<xls::DWORD>)(ws->rows.lastrow + 1, 4000));
				sh.cols = static_cast<int>((std::min<xls::WORD>)(ws->rows.lastcol + 1, 128));
				sh.rows = (std::max)(sh.rows, 1);
				sh.cols = (std::max)(sh.cols, 1);
				sh.cells.assign(static_cast<size_t>(sh.rows), std::vector<CellData>(static_cast<size_t>(sh.cols)));

				for (int r = 0; r < sh.rows; ++r) {
					for (int c = 0; c < sh.cols; ++c) {
						xls::xlsCell* xc = xls::xls_cell(ws, static_cast<xls::WORD>(r), static_cast<xls::WORD>(c));
						if (!xc) continue;
						CellData& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
						if ((xc->rowspan > 1 || xc->colspan > 1) && !xc->isHidden) {
							const int r2 = (std::min)(sh.rows - 1, r + static_cast<int>(xc->rowspan) - 1);
							const int c2 = (std::min)(sh.cols - 1, c + static_cast<int>(xc->colspan) - 1);
							sh.merges.push_back(cellRefName(r, c) + ":" + cellRefName(r2, c2));
						}
						if (xc->isHidden) continue;
						const bool isF = (xc->id == XLS_RECORD_FORMULA || xc->id == XLS_RECORD_FORMULA_ALT);
						if (isF) {
							cd.isFormula = true;
							cd.typeTag = "Formula";
							cd.formula = "[BIFF8 formula - cached result]";
						}
						if (xc->str && *xc->str) {
							cd.value = xc->str;
							if (!isF) cd.typeTag = "Text";
						} else if (xc->id == XLS_RECORD_NUMBER || xc->id == XLS_RECORD_RK || xc->id == XLS_RECORD_MULRK || isF) {
							cd.value = formatDoubleClean(xc->d);
							if (!isF) cd.typeTag = "Float";
						}
					}
				}
				out.sheets.push_back(std::move(sh));
				xls::xls_close_WS(ws);
			}
			xls::xls_close_WB(wb);
			if (out.sheets.empty()) {
				error = "No worksheets found in .xls file.";
				return false;
			}
			rebuildRelations(out);
			return true;
		}
#endif

		error = "Unsupported extension or library disabled for '" + ext + "'.";
		return false;
	}

	inline bool saveWorkbookToXlsx(const WorkbookData& data, const std::filesystem::path& dest, std::string& error) {
#ifndef SHOWCASE_HAS_OPENXLSX
		(void)data; (void)dest;
		error = "OpenXLSX is not enabled in this build.";
		return false;
#else
		try {
			OpenXLSX::XLDocument doc;
			doc.create(dest.string(), OpenXLSX::XLForceOverwrite);
			auto wb = doc.workbook();
			for (size_t i = 0; i < data.sheets.size(); ++i) {
				const auto& sh = data.sheets[i];
				std::string sname = sh.name.empty() ? ("Sheet" + std::to_string(i + 1)) : sh.name;
				if (i == 0) {
					const auto existing = wb.worksheetNames();
					if (!existing.empty()) wb.worksheet(existing[0]).setName(sname);
					else wb.addWorksheet(sname);
				} else {
					wb.addWorksheet(sname);
				}
				auto wks = wb.worksheet(sname);
				for (int r = 0; r < sh.rows; ++r) {
					for (int c = 0; c < sh.cols; ++c) {
						const auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
						if (cd.value.empty() && !cd.isFormula) continue;
						auto cell = wks.cell(static_cast<uint32_t>(r + 1), static_cast<uint16_t>(c + 1));
						if (cd.isFormula && !cd.formula.empty() && cd.formula[0] == '=') {
							cell.formula() = cd.formula.substr(1);
							double num = 0.0;
							if (tryParseNumber(cd.value, num)) cell.value() = num;
						} else {
							double num = 0.0;
							const std::string low = lowerAscii(trimStr(cd.value));
							if (low == "true" || low == "false") {
								cell.value() = (low == "true");
							} else if (tryParseNumber(cd.value, num)) {
								if (cd.value.find('.') == std::string::npos && cd.value.find('e') == std::string::npos && cd.value.find('E') == std::string::npos) {
									try { cell.value() = static_cast<int64_t>(std::stoll(cd.value)); }
									catch (...) { cell.value() = num; }
								} else {
									cell.value() = num;
								}
							} else {
								cell.value() = cd.value;
							}
						}
					}
				}
				for (const auto& m : sh.merges) {
					try { wks.mergeCells(m); } catch (...) {}
				}
			}
			doc.save();
			doc.close();
			return true;
		} catch (const std::exception& ex) {
			error = std::string("Save failed: ") + ex.what();
			return false;
		}
#endif
	}

	inline bool createDemoXlsx(const std::filesystem::path& dest, std::string& error) {
		WorkbookData demo;
		demo.kind = WorkbookKind::Xlsx;
		demo.filePath = dest;

		SheetData sales;
		sales.name = "Sales";
		sales.rows = 7;
		sales.cols = 5;
		sales.cells.assign(7, std::vector<CellData>(5));
		sales.merges.push_back("A1:E1");

		auto setStr = [](SheetData& s, int r, int c, const std::string& v) {
			s.cells[static_cast<size_t>(r)][static_cast<size_t>(c)] = { v, "", "Text", "", false, false, false };
		};
		auto setNum = [](SheetData& s, int r, int c, const std::string& v) {
			s.cells[static_cast<size_t>(r)][static_cast<size_t>(c)] = { v, "", "Float", "", false, false, false };
		};
		auto setForm = [](SheetData& s, int r, int c, const std::string& v, const std::string& f) {
			s.cells[static_cast<size_t>(r)][static_cast<size_t>(c)] = { v, f, "Formula", "", true, f.find('!') != std::string::npos, false };
		};

		setStr(sales, 0, 0, "Quarterly Product Sales & Pricing");
		setStr(sales, 1, 0, "Item");
		setStr(sales, 1, 1, "Qty");
		setStr(sales, 1, 2, "Unit Price");
		setStr(sales, 1, 3, "Tax Factor");
		setStr(sales, 1, 4, "Total");

		setStr(sales, 2, 0, "Sensor Module A"); setNum(sales, 2, 1, "12"); setNum(sales, 2, 2, "45.5");
		setForm(sales, 2, 3, "1.22", "=Rates!B2");
		setForm(sales, 2, 4, "666.12", "=B3*C3*D3");

		setStr(sales, 3, 0, "Controller X2"); setNum(sales, 3, 1, "5"); setNum(sales, 3, 2, "180");
		setForm(sales, 3, 3, "1.22", "=Rates!B2");
		setForm(sales, 3, 4, "1098", "=B4*C4*D4");

		setStr(sales, 4, 0, "USB-C Probe"); setNum(sales, 4, 1, "20"); setNum(sales, 4, 2, "19.25");
		setForm(sales, 4, 3, "1.10", "=Rates!B3");
		setForm(sales, 4, 4, "423.5", "=B5*C5*D5");

		setStr(sales, 5, 0, "TOTALS");
		setForm(sales, 5, 1, "37", "=SUM(B3:B5)");
		setForm(sales, 5, 2, "81.58", "=AVERAGE(C3:C5)");
		setForm(sales, 5, 4, "2187.62", "=SUM(E3:E5)");

		setStr(sales, 6, 0, "Hint: Double-click any row to edit, or right-click to insert =SUM / =AVERAGE or Follow Reference.");

		SheetData rates;
		rates.name = "Rates";
		rates.rows = 4;
		rates.cols = 3;
		rates.cells.assign(4, std::vector<CellData>(3));
		setStr(rates, 0, 0, "Rate Code"); setStr(rates, 0, 1, "Multiplier"); setStr(rates, 0, 2, "Notes");
		setStr(rates, 1, 0, "STD_VAT");   setNum(rates, 1, 1, "1.22");       setStr(rates, 1, 2, "Referenced by Sales!D3:D4");
		setStr(rates, 2, 0, "RED_VAT");   setNum(rates, 2, 1, "1.10");       setStr(rates, 2, 2, "Referenced by Sales!D5");
		setStr(rates, 3, 0, "GRAND");     setForm(rates, 3, 1, "2187.62", "=Sales!E6"); setStr(rates, 3, 2, "Cross-sheet total");

		demo.sheets.push_back(std::move(sales));
		demo.sheets.push_back(std::move(rates));
		return saveWorkbookToXlsx(demo, dest, error);
	}

	// --------------------------------------------------------------------------------------------
	// Sleek painted header & inspector bars (non-bulky UiKit / TestBench Studio feel)
	// --------------------------------------------------------------------------------------------
	struct ExcelPalette {
		wxColour bg, surface, chipBg, ink, muted, border, accent, ok, warn, formula, cross;
	};

	inline ExcelPalette currentPalette(const wxWindow* w, const wxColour& accentCol) {
		const wxColour bg = w ? w->GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
		const int lum = (bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000;
		const bool dark = lum < 128;
		ExcelPalette p;
		p.bg = bg;
		p.surface = dark ? wxColour(40, 44, 52) : wxColour(246, 248, 251);
		p.chipBg = dark ? wxColour(52, 57, 68) : wxColour(236, 240, 246);
		p.ink = dark ? wxColour(234, 238, 245) : wxColour(28, 33, 41);
		p.muted = dark ? wxColour(158, 166, 178) : wxColour(100, 110, 125);
		p.border = dark ? wxColour(72, 78, 92) : wxColour(210, 218, 228);
		p.accent = accentCol;
		p.ok = dark ? wxColour(52, 211, 153) : wxColour(16, 148, 88);
		p.warn = dark ? wxColour(251, 191, 36) : wxColour(190, 115, 10);
		p.formula = dark ? wxColour(96, 165, 250) : wxColour(37, 99, 235);
		p.cross = dark ? wxColour(192, 132, 252) : wxColour(124, 58, 237);
		return p;
	}

	inline void drawChip(wxGraphicsContext* gc, double& x, double y, double h,
		const wxString& text, const wxColour& fg, const wxColour& bgFill, const wxColour& borderCol, const wxFont& fnt) {
		gc->SetFont(fnt, fg);
		double tw = 0, th = 0, td = 0, te = 0;
		gc->GetTextExtent(text, &tw, &th, &td, &te);
		const double w = tw + 16.0;
		gc->SetBrush(wxBrush(bgFill));
		gc->SetPen(wxPen(borderCol, 1.0));
		gc->DrawRoundedRectangle(x, y, w, h, h * 0.45);
		gc->DrawText(text, x + 8.0, y + (h - th) * 0.5);
		x += w + 6.0;
	}

	class ExcelStatusStrip : public wxPanel {
	public:
		ExcelStatusStrip(wxWindow* parent, wxColour accent) : wxPanel(parent, wxID_ANY), accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(-1, FromDIP(28)));
			Bind(wxEVT_PAINT, &ExcelStatusStrip::onPaint, this);
		}
		void setState(wxString fileLabel, wxString modeLabel, bool viewOnly, int dirtyCount,
			int rows, int cols, int formulas, int merges, int crossRefs) {
			fileLabel_ = std::move(fileLabel);
			modeLabel_ = std::move(modeLabel);
			viewOnly_ = viewOnly;
			dirtyCount_ = dirtyCount;
			rows_ = rows; cols_ = cols; formulas_ = formulas; merges_ = merges; crossRefs_ = crossRefs;
			Refresh();
		}
	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const auto pal = currentPalette(this, accent_);
			dc.SetBackground(wxBrush(pal.bg));
			dc.Clear();
			std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
			if (!gc) return;
			const wxSize sz = GetClientSize();
			const wxFont fnt = GetFont();
			wxFont boldFnt = fnt;
			boldFnt.MakeBold();

			double x = 2.0;
			const double y = 3.0;
			const double h = (std::max)(18.0, static_cast<double>(sz.y) - 6.0);
			drawChip(gc.get(), x, y, h, modeLabel_.empty() ? wxString("READY") : modeLabel_,
				dirtyCount_ > 0 ? pal.ok : (viewOnly_ ? pal.warn : pal.formula), pal.chipBg, pal.border, boldFnt);
			if (dirtyCount_ > 0) {
				drawChip(gc.get(), x, y, h, wxString::Format("%d modified", dirtyCount_),
					pal.ok, pal.chipBg, pal.ok, boldFnt);
			}
			if (rows_ > 0) {
				drawChip(gc.get(), x, y, h, wxString::Format("%dx%d", rows_, cols_), pal.ink, pal.chipBg, pal.border, fnt);
				drawChip(gc.get(), x, y, h, wxString::Format("%d formulas", formulas_), pal.formula, pal.chipBg, pal.border, fnt);
				if (crossRefs_ > 0) {
					drawChip(gc.get(), x, y, h, wxString::Format("%d cross-sheet", crossRefs_), pal.cross, pal.chipBg, pal.border, fnt);
				}
				if (merges_ > 0) {
					drawChip(gc.get(), x, y, h, wxString::Format("%d merges", merges_), pal.muted, pal.chipBg, pal.border, fnt);
				}
			}
			if (!fileLabel_.empty() && x + 40 < sz.x) {
				gc->SetFont(fnt, pal.muted);
				double tw = 0, th = 0;
				gc->GetTextExtent(fileLabel_, &tw, &th);
				gc->DrawText(fileLabel_, x + 4.0, y + (h - th) * 0.5);
			}
		}
		wxColour accent_;
		wxString fileLabel_, modeLabel_;
		bool viewOnly_ = true;
		int dirtyCount_ = 0, rows_ = 0, cols_ = 0, formulas_ = 0, merges_ = 0, crossRefs_ = 0;
	};

	class ExcelInspectorRibbon : public wxPanel {
	public:
		ExcelInspectorRibbon(wxWindow* parent, wxColour accent) : wxPanel(parent, wxID_ANY), accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(-1, FromDIP(30)));
			Bind(wxEVT_PAINT, &ExcelInspectorRibbon::onPaint, this);
		}
		void setCellInfo(wxString ref, wxString kind, wxString expr, wxString val, wxString relSummary, bool hasFormula, bool isCross) {
			ref_ = std::move(ref);
			kind_ = std::move(kind);
			expr_ = std::move(expr);
			val_ = std::move(val);
			rel_ = std::move(relSummary);
			hasFormula_ = hasFormula;
			isCross_ = isCross;
			Refresh();
		}
	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const auto pal = currentPalette(this, accent_);
			dc.SetBackground(wxBrush(pal.bg));
			dc.Clear();
			std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
			if (!gc) return;
			const wxSize sz = GetClientSize();
			gc->SetBrush(wxBrush(pal.surface));
			gc->SetPen(wxPen(pal.border, 1.0));
			gc->DrawRoundedRectangle(0.5, 1.5, sz.x - 1.0, sz.y - 3.0, 5.0);

			const wxFont fnt = GetFont();
			wxFont boldFnt = fnt;
			boldFnt.MakeBold();

			double x = 6.0;
			const double y = 4.0;
			const double h = (std::max)(18.0, static_cast<double>(sz.y) - 8.0);
			drawChip(gc.get(), x, y, h, ref_.empty() ? wxString("--") : ref_, pal.accent, pal.chipBg, pal.accent, boldFnt);
			const wxColour kindCol = isCross_ ? pal.cross : (hasFormula_ ? pal.formula : pal.muted);
			drawChip(gc.get(), x, y, h, kind_.empty() ? wxString("EMPTY") : kind_, kindCol, pal.chipBg, pal.border, boldFnt);

			wxString text = expr_.empty() ? val_ : (expr_ + (val_.empty() ? wxString() : ("   ->   " + val_)));
			if (!rel_.empty()) text += "   |   " + rel_;
			if (text.empty()) text = "(empty)";

			gc->Clip(x, 2.0, (std::max)(10.0, sz.x - x - 8.0), sz.y - 4.0);
			gc->SetFont(fnt, pal.ink);
			double tw = 0, th = 0;
			gc->GetTextExtent(text, &tw, &th);
			gc->DrawText(text, x + 2.0, (sz.y - th) * 0.5);
			gc->ResetClip();
		}
		wxColour accent_;
		wxString ref_, kind_, expr_, val_, rel_;
		bool hasFormula_ = false, isCross_ = false;
	};

	class ExcelSheetBar : public wxPanel {
	public:
		ExcelSheetBar(wxWindow* parent, wxColour accent, std::function<void(int)> onSelect)
			: wxPanel(parent, wxID_ANY), accent_(accent), onSelect_(std::move(onSelect)) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(-1, FromDIP(28)));
			Bind(wxEVT_PAINT, &ExcelSheetBar::onPaint, this);
			Bind(wxEVT_LEFT_DOWN, &ExcelSheetBar::onClick, this);
			Bind(wxEVT_MOTION, &ExcelSheetBar::onMotion, this);
			Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) {
				if (hover_ != -1) { hover_ = -1; Refresh(); }
			});
		}

		void setSheets(std::vector<std::string> names, int active) {
			names_ = std::move(names);
			active_ = active;
			hover_ = -1;
			Refresh();
		}

		void setActive(int active) {
			if (active_ != active) {
				active_ = active;
				Refresh();
			}
		}

	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const auto pal = currentPalette(this, accent_);
			dc.SetBackground(wxBrush(pal.bg));
			dc.Clear();
			rects_.clear();
			if (names_.empty()) return;

			std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
			if (!gc) return;
			const wxSize sz = GetClientSize();
			const wxFont fnt = GetFont();
			wxFont boldFnt = fnt;
			boldFnt.MakeBold();

			double x = 2.0;
			const double y = 3.0;
			const double h = (std::max)(18.0, static_cast<double>(sz.y) - 6.0);

			gc->SetFont(boldFnt, pal.muted);
			double lw = 0, lh = 0;
			gc->GetTextExtent("Sheets:", &lw, &lh);
			gc->DrawText("Sheets:", x, y + (h - lh) * 0.5);
			x += lw + 10.0;

			for (size_t i = 0; i < names_.size(); ++i) {
				const wxString label = wxString::FromUTF8(names_[i]);
				const bool isAct = (static_cast<int>(i) == active_);
				const bool isHov = (static_cast<int>(i) == hover_);
				// Always measure using boldFnt so switching active never clips or shifts tabs
				gc->SetFont(boldFnt, pal.ink);
				double tw = 0, th = 0;
				gc->GetTextExtent(label, &tw, &th);
				const double pw = tw + 20.0;

				wxRect rc(static_cast<int>(x), static_cast<int>(y), static_cast<int>(pw), static_cast<int>(h));
				rects_.push_back(rc);

				const wxColour fill = isAct ? pal.chipBg : (isHov ? pal.surface : pal.bg);
				const wxColour border = isAct ? pal.accent : pal.border;
				const wxColour fg = isAct ? pal.ink : (isHov ? pal.ink : pal.muted);

				gc->SetBrush(wxBrush(fill));
				gc->SetPen(wxPen(border, isAct ? 1.5 : 1.0));
				gc->DrawRoundedRectangle(x, y, pw, h, 5.0);

				gc->SetFont(isAct ? boldFnt : fnt, fg);
				double aw = 0, ah = 0;
				gc->GetTextExtent(label, &aw, &ah);
				gc->DrawText(label, x + (pw - aw) * 0.5, y + (h - ah) * 0.5);

				x += pw + 6.0;
			}
		}

		int hitTest(const wxPoint& pt) const {
			for (size_t i = 0; i < rects_.size(); ++i) {
				if (rects_[i].Contains(pt)) return static_cast<int>(i);
			}
			return -1;
		}

		void onClick(wxMouseEvent& e) {
			const int idx = hitTest(e.GetPosition());
			if (idx >= 0 && onSelect_) onSelect_(idx);
		}

		void onMotion(wxMouseEvent& e) {
			const int idx = hitTest(e.GetPosition());
			if (idx != hover_) {
				hover_ = idx;
				SetCursor(idx >= 0 ? wxCursor(wxCURSOR_HAND) : wxCursor(wxCURSOR_ARROW));
				Refresh();
			}
		}

		wxColour accent_;
		std::function<void(int)> onSelect_;
		std::vector<std::string> names_;
		std::vector<wxRect> rects_;
		int active_ = 0;
		int hover_ = -1;
	};

	// --------------------------------------------------------------------------------------------
	// Virtual wxGridTableBase: View-only by default, per-row unlock on double-click / F2 (DB_Tools style)
	// --------------------------------------------------------------------------------------------
	class ExcelGridTable : public wxGridTableBase {
	public:
		ExcelGridTable(WorkbookData& wb, int& activeSheet, wxColour accent)
			: wb_(wb), activeSheet_(activeSheet), accent_(accent) {}

		int GetNumberRows() override {
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return 0;
			return wb_.sheets[static_cast<size_t>(activeSheet_)].rows;
		}
		int GetNumberCols() override {
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return 0;
			return wb_.sheets[static_cast<size_t>(activeSheet_)].cols;
		}
		bool IsEmptyCell(int r, int c) override { return GetValue(r, c).empty(); }
		wxString GetValue(int r, int c) override {
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return {};
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			if (r < 0 || r >= sh.rows || c < 0 || c >= sh.cols) return {};
			const auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
			if (isRowEditing(r) && cd.isFormula && !cd.formula.empty() && cd.formula[0] == '=') {
				return wxString::FromUTF8(cd.formula);
			}
			return wxString::FromUTF8(cd.value);
		}
		void SetValue(int r, int c, const wxString& val) override {
			if (!wb_.editable()) return;
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return;
			auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			if (r < 0 || r >= sh.rows || c < 0 || c >= sh.cols) return;
			auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
			const std::string utf = trimStr(val.ToStdString());
			if (!utf.empty() && utf[0] == '=') {
				cd.isFormula = true;
				cd.formula = utf;
				cd.typeTag = "Formula";
				cd.value = evaluateSimpleFormulaPreview(wb_, activeSheet_, utf);
			} else {
				cd.isFormula = false;
				cd.formula.clear();
				cd.value = val.ToStdString();
				double num = 0.0;
				const std::string low = lowerAscii(utf);
				if (utf.empty()) cd.typeTag = "Empty";
				else if (low == "true" || low == "false") cd.typeTag = "Bool";
				else if (tryParseNumber(utf, num)) cd.typeTag = (utf.find('.') == std::string::npos) ? "Int" : "Float";
				else cd.typeTag = "Text";
			}
			cd.edited = true;
			dirty_ = true;
			rebuildRelations(wb_);
		}
		wxString GetColLabelValue(int c) override { return wxString::FromAscii(colLetter(c).c_str()); }
		wxString GetRowLabelValue(int r) override { return wxString::Format("%d", r + 1); }

		bool CanHaveAttributes() override { return true; }
		wxGridCellAttr* GetAttr(int r, int c, wxGridCellAttr::wxAttrKind) override {
			auto* attr = new wxGridCellAttr();
			const bool rowEdit = wb_.editable() && isRowEditing(r);
			attr->SetReadOnly(!rowEdit);
			if (activeSheet_ >= 0 && static_cast<size_t>(activeSheet_) < wb_.sheets.size()) {
				const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
				if (r >= 0 && r < sh.rows && c >= 0 && c < sh.cols) {
					const auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
					const wxWindow* v = GetView();
					const wxColour bg = v ? v->GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
					const bool dark = ((bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000) < 128;

					if (cd.edited) {
						attr->SetBackgroundColour(dark ? wxColour(32, 68, 44) : wxColour(220, 250, 228));
					} else if (rowEdit) {
						attr->SetBackgroundColour(dark ? wxColour(62, 56, 36) : wxColour(255, 250, 224));
					} else if (cd.isCrossSheet) {
						attr->SetBackgroundColour(dark ? wxColour(52, 38, 72) : wxColour(243, 235, 255));
						attr->SetTextColour(dark ? wxColour(208, 175, 255) : wxColour(109, 40, 217));
					} else if (cd.isFormula) {
						attr->SetBackgroundColour(dark ? wxColour(34, 48, 72) : wxColour(235, 244, 255));
						attr->SetTextColour(dark ? wxColour(147, 197, 253) : wxColour(29, 78, 216));
					} else if (!cd.mergeRange.empty()) {
						attr->SetBackgroundColour(dark ? wxColour(44, 48, 56) : wxColour(241, 245, 249));
					} else if (r % 2 == 1) {
						attr->SetBackgroundColour(dark ? wxColour(33, 36, 43) : wxColour(250, 251, 253));
					}
					if (cd.typeTag == "Int" || cd.typeTag == "Float") {
						attr->SetAlignment(wxALIGN_RIGHT, wxALIGN_CENTER);
					}
				}
			}
			return attr;
		}

		bool isRowEditing(int row) const {
			return editingRows_.count({ activeSheet_, row }) > 0;
		}
		void startEditRow(int row) {
			if (wb_.editable() && row >= 0) editingRows_.insert({ activeSheet_, row });
		}
		void endEditRow(int row) {
			editingRows_.erase({ activeSheet_, row });
		}
		void clearEditing() {
			editingRows_.clear();
			dirty_ = false;
		}
		bool dirty() const { return dirty_; }
		void markClean() {
			dirty_ = false;
			editingRows_.clear();
			for (auto& sh : wb_.sheets)
				for (auto& row : sh.cells)
					for (auto& c : row) c.edited = false;
		}
		int editedCellCount() const {
			int n = 0;
			for (const auto& sh : wb_.sheets)
				for (const auto& row : sh.cells)
					for (const auto& c : row)
						if (c.edited) ++n;
			return n;
		}

	private:
		WorkbookData& wb_;
		int& activeSheet_;
		wxColour accent_;
		std::set<std::pair<int, int>> editingRows_;
		bool dirty_ = false;
	};

	// --------------------------------------------------------------------------------------------
	// Main self-contained Excel showcase tab panel
	// --------------------------------------------------------------------------------------------
	class ExcelShowcasePanel : public wxPanel {
	public:
		ExcelShowcasePanel(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY), accent_(accent) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			// Row 1: Compact action bar + painted status strip
			auto* topBar = new wxBoxSizer(wxHORIZONTAL);
			auto* openBtn = new wxButton(this, wxID_ANY, "Open (.xlsx / .xls)...");
			auto* demoBtn = new wxButton(this, wxID_ANY, "Demo Workbook");
			saveBtn_ = new wxButton(this, wxID_ANY, "Save .xlsx");
			saveAsBtn_ = new wxButton(this, wxID_ANY, "Save As .xlsx...");
			discardBtn_ = new wxButton(this, wxID_ANY, "Discard Edits");
			pdfBtn_ = new wxButton(this, wxID_ANY, "Export PDF...");
			printBtn_ = new wxButton(this, wxID_ANY, "Print...");
			searchIn_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(FromDIP(145), -1), wxTE_PROCESS_ENTER);
			searchIn_->SetHint("Find text...");
			topBar->Add(openBtn, 0, wxRIGHT, 4);
			topBar->Add(demoBtn, 0, wxRIGHT, 4);
			topBar->Add(saveBtn_, 0, wxRIGHT, 4);
			topBar->Add(saveAsBtn_, 0, wxRIGHT, 4);
			topBar->Add(discardBtn_, 0, wxRIGHT, 4);
			topBar->Add(pdfBtn_, 0, wxRIGHT, 4);
			topBar->Add(printBtn_, 0, wxRIGHT, 8);
			topBar->AddStretchSpacer(1);
			topBar->Add(searchIn_, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(topBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			statusStrip_ = new ExcelStatusStrip(this, accent_);
			root->Add(statusStrip_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			// Row 2: Custom-drawn sheet pill switcher bar
			sheetBar_ = new ExcelSheetBar(this, accent_, [this](int idx) { selectSheet(idx); });
			root->Add(sheetBar_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			// Row 3: Sleek painted selected-cell & relations inspector ribbon
			inspector_ = new ExcelInspectorRibbon(this, accent_);
			root->Add(inspector_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			// Row 4: Splitter with compact wxGrid on top & Workbook Relations list on bottom
			splitter_ = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
			splitter_->SetMinimumPaneSize(FromDIP(85));
			splitter_->SetSashGravity(0.75);

			grid_ = new wxGrid(splitter_, wxID_ANY);
			grid_->SetDefaultRowSize(FromDIP(22), true);
			grid_->SetRowLabelSize(FromDIP(46));
			grid_->SetColLabelSize(FromDIP(24));
			grid_->EnableDragRowSize(false);

			relList_ = new wxListCtrl(splitter_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_THEME);
			relList_->AppendColumn("Relation", wxLIST_FORMAT_LEFT, FromDIP(95));
			relList_->AppendColumn("Cell", wxLIST_FORMAT_LEFT, FromDIP(115));
			relList_->AppendColumn("Target / Range", wxLIST_FORMAT_LEFT, FromDIP(140));
			relList_->AppendColumn("Formula / Details", wxLIST_FORMAT_LEFT, FromDIP(300));

			splitter_->SplitHorizontally(grid_, relList_, -FromDIP(115));
			root->Add(splitter_, 1, wxEXPAND | wxALL, 6);
			SetSizer(root);

			// Events
			openBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onOpenFile(); });
			demoBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onCreateDemo(); });
			saveBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onSave(false); });
			saveAsBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onSave(true); });
			discardBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onDiscard(); });
			pdfBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onExportPdf(); });
			printBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onPrintSheet(); });
			searchIn_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { onFindNext(); });

			grid_->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& e) {
				e.Skip();
				CallAfter([this] { updateInspectorForCursor(); });
			});
			grid_->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent& e) { onCellDClick(e); });
			grid_->Bind(wxEVT_GRID_CELL_RIGHT_CLICK, [this](wxGridEvent& e) { onCellRightClick(e); });
			grid_->Bind(wxEVT_GRID_LABEL_RIGHT_CLICK, [this](wxGridEvent& e) { if (e.GetRow() >= 0) onCellRightClick(e); });
			grid_->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& e) {
				e.Skip();
				CallAfter([this] {
					rebuildRelationsList();
					updateInspectorForCursor();
					updateButtonsAndStatus();
				});
			});
			grid_->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& e) {
				if (grid_->IsCellEditControlEnabled()) { e.Skip(); return; }
				const int row = grid_->GetGridCursorRow();
				const int col = grid_->GetGridCursorCol();
				const int key = e.GetKeyCode();
				if (key == WXK_F2 && row >= 0 && col >= 0 && table_ && wb_.editable()) {
					beginEditCell(row, col);
					return;
				}
				if ((key == 'S' || key == 's') && e.ControlDown()) { onSave(false); return; }
				if ((key == 'C' || key == 'c') && e.ControlDown()) { copySelectedCells(false); return; }
				if (key == WXK_ESCAPE && row >= 0 && table_ && table_->isRowEditing(row)) {
					endEditRowAndRefresh(row);
					return;
				}
				e.Skip();
			});

			relList_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent& e) {
				const long idx = e.GetIndex();
				if (idx >= 0 && static_cast<size_t>(idx) < wb_.relations.size()) {
					navigateToRelation(wb_.relations[static_cast<size_t>(idx)], true);
				}
			});
			relList_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent& e) {
				const long idx = e.GetIndex();
				if (idx >= 0 && static_cast<size_t>(idx) < wb_.relations.size()) {
					navigateToRelation(wb_.relations[static_cast<size_t>(idx)], false);
				}
			});

#ifndef SHOWCASE_HAS_OPENXLSX
			demoBtn->Enable(false);
#endif
			updateButtonsAndStatus();
		}

	private:
		void onOpenFile() {
			wxString filter;
#if defined(SHOWCASE_HAS_OPENXLSX) && defined(SHOWCASE_HAS_LIBXLS)
			filter = "Excel Workbooks (*.xlsx;*.xlsm;*.xls)|*.xlsx;*.xlsm;*.xls|Excel 2007+ (*.xlsx;*.xlsm)|*.xlsx;*.xlsm|Legacy Excel 97-2003 (*.xls)|*.xls";
#elif defined(SHOWCASE_HAS_OPENXLSX)
			filter = "Excel Workbooks (*.xlsx;*.xlsm)|*.xlsx;*.xlsm";
#elif defined(SHOWCASE_HAS_LIBXLS)
			filter = "Legacy Excel 97-2003 (*.xls)|*.xls";
#endif
			wxFileDialog dlg(this, "Open Excel Workbook", "", "", filter, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
			if (dlg.ShowModal() != wxID_OK) return;
			loadPath(std::filesystem::path(dlg.GetPath().ToStdWstring()));
		}

		void onCreateDemo() {
			const auto demoPath = std::filesystem::temp_directory_path() / "wxappcreator_excel_demo.xlsx";
			std::string err;
			if (!createDemoXlsx(demoPath, err)) {
				wxMessageBox(wxString::FromUTF8(err), "Excel Demo", wxOK | wxICON_ERROR, this);
				return;
			}
			loadPath(demoPath);
		}

		void loadPath(const std::filesystem::path& p) {
			WorkbookData next;
			std::string err;
			if (!loadWorkbookFromFile(p, next, err)) {
				wxMessageBox(wxString::FromUTF8(err), "Open Excel File", wxOK | wxICON_ERROR, this);
				return;
			}
			wb_ = std::move(next);
			activeSheet_ = 0;
			rebuildSheetTabs();
			bindGridToActiveSheet();
			rebuildRelationsList();
			updateButtonsAndStatus();
			updateInspectorForCursor();
		}

		void rebuildSheetTabs() {
			std::vector<std::string> names;
			names.reserve(wb_.sheets.size());
			for (const auto& s : wb_.sheets) names.push_back(s.name);
			sheetBar_->setSheets(std::move(names), activeSheet_);
			Layout();
		}

		void selectSheet(int idx) {
			if (idx < 0 || static_cast<size_t>(idx) >= wb_.sheets.size()) return;
			if (idx == activeSheet_) return;
			activeSheet_ = idx;
			sheetBar_->setActive(activeSheet_);
			bindGridToActiveSheet();
			updateButtonsAndStatus();
			updateInspectorForCursor();
		}

		void beginEditCell(int row, int col) {
			if (!table_ || !wb_.editable() || row < 0 || col < 0) return;
			table_->startEditRow(row);
			grid_->SetGridCursor(row, col);
			for (int c = 0; c < grid_->GetNumberCols(); ++c) {
				grid_->RefreshAttr(row, c);
			}
			grid_->ForceRefresh();
			if (grid_->CanEnableCellControl()) {
				grid_->EnableCellEditControl();
			}
			updateButtonsAndStatus();
		}

		void endEditRowAndRefresh(int row) {
			if (!table_ || row < 0) return;
			table_->endEditRow(row);
			for (int c = 0; c < grid_->GetNumberCols(); ++c) {
				grid_->RefreshAttr(row, c);
			}
			grid_->ForceRefresh();
			updateButtonsAndStatus();
		}

		void bindGridToActiveSheet() {
			grid_->SetTable(nullptr);
			table_ = new ExcelGridTable(wb_, activeSheet_, accent_);
			grid_->SetTable(table_, true);
			grid_->SetSelectionMode(wxGrid::wxGridSelectCells);
			if (activeSheet_ >= 0 && static_cast<size_t>(activeSheet_) < wb_.sheets.size()) {
				const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
				for (int c = 0; c < sh.cols; ++c) {
					int best = FromDIP(68);
					for (int r = 0; r < (std::min)(sh.rows, 60); ++r) {
						const int px = static_cast<int>(sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value.size()) * FromDIP(7) + FromDIP(18);
						if (px > best) best = px;
					}
					grid_->SetColSize(c, (std::min)(best, FromDIP(240)));
				}
			}
			grid_->ForceRefresh();
		}

		void rebuildRelationsList() {
			relList_->DeleteAllItems();
			for (size_t i = 0; i < wb_.relations.size(); ++i) {
				const auto& rel = wb_.relations[i];
				const wxString kindStr = rel.kind == RelationEntry::Kind::CrossSheet ? "Cross-Sheet"
					: (rel.kind == RelationEntry::Kind::Formula ? "Formula" : "Merge");
				const long rowIdx = relList_->InsertItem(static_cast<long>(i), kindStr);
				relList_->SetItem(rowIdx, 1, wxString::FromUTF8(rel.location));
				relList_->SetItem(rowIdx, 2, wxString::FromUTF8(rel.target));
				relList_->SetItem(rowIdx, 3, wxString::FromUTF8(rel.expression));
			}
		}

		void navigateToRelation(const RelationEntry& rel, bool goToTarget) {
			const int destSheet = goToTarget ? rel.targetSheetIdx : rel.sheetIdx;
			if (destSheet >= 0 && destSheet != activeSheet_) selectSheet(destSheet);
			const int r1 = goToTarget ? rel.targetRow1 : rel.row;
			const int c1 = goToTarget ? rel.targetCol1 : rel.col;
			const int r2 = goToTarget ? rel.targetRow2 : rel.row;
			const int c2 = goToTarget ? rel.targetCol2 : rel.col;
			if (r1 >= 0 && c1 >= 0 && r1 < grid_->GetNumberRows() && c1 < grid_->GetNumberCols()) {
				grid_->SetGridCursor(r1, c1);
				grid_->SelectBlock(r1, c1, (std::min)(r2, grid_->GetNumberRows() - 1), (std::min)(c2, grid_->GetNumberCols() - 1));
				grid_->MakeCellVisible(r1, c1);
				updateInspectorForCursor();
			}
		}

		void updateInspectorForCursor() {
			if (!inspector_) return;
			if (wb_.empty() || activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) {
				inspector_->setCellInfo("--", "EMPTY", "", "Open an .xlsx / .xls file or click Demo Workbook.", "", false, false);
				return;
			}
			const int r = (std::max)(0, grid_->GetGridCursorRow());
			const int c = (std::max)(0, grid_->GetGridCursorCol());
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			if (r >= sh.rows || c >= sh.cols) return;
			const auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];

			// Precedents + Dependents summary
			std::vector<std::string> uses, usedBy;
			for (const auto& rel : wb_.relations) {
				if (rel.kind == RelationEntry::Kind::Merge) continue;
				if (rel.sheetIdx == activeSheet_ && rel.row == r && rel.col == c) {
					uses.push_back(rel.target);
				}
				if (rel.targetSheetIdx == activeSheet_ && r >= rel.targetRow1 && r <= rel.targetRow2 && c >= rel.targetCol1 && c <= rel.targetCol2) {
					usedBy.push_back(rel.location);
				}
			}
			std::ostringstream relText;
			if (!cd.mergeRange.empty()) relText << "Merge " << cd.mergeRange;
			if (!uses.empty()) {
				if (relText.tellp() > 0) relText << "  |  ";
				relText << "Uses: ";
				for (size_t i = 0; i < uses.size() && i < 3; ++i) relText << (i ? ", " : "") << uses[i];
				if (uses.size() > 3) relText << " ...";
			}
			if (!usedBy.empty()) {
				if (relText.tellp() > 0) relText << "  |  ";
				relText << "Used by: ";
				for (size_t i = 0; i < usedBy.size() && i < 3; ++i) relText << (i ? ", " : "") << usedBy[i];
				if (usedBy.size() > 3) relText << " ...";
			}

			wxString refLbl = wxString::FromUTF8(sh.name + "!" + cellRefName(r, c));
			wxString kindLbl = wxString::FromAscii(cd.isCrossSheet ? "CROSS-SHEET" : lowerAscii(cd.typeTag).c_str()).Upper();
			inspector_->setCellInfo(refLbl, kindLbl, wxString::FromUTF8(cd.formula), wxString::FromUTF8(cd.value),
				wxString::FromUTF8(relText.str()), cd.isFormula, cd.isCrossSheet);
		}

		void updateButtonsAndStatus() {
			const bool hasWb = !wb_.empty();
			const bool dirty = table_ && table_->dirty();
			saveBtn_->Enable(wb_.editable() && dirty);
#ifdef SHOWCASE_HAS_OPENXLSX
			saveAsBtn_->Enable(hasWb);
#else
			saveAsBtn_->Enable(false);
#endif
			discardBtn_->Enable(wb_.editable() && dirty);
			pdfBtn_->Enable(hasWb);
			printBtn_->Enable(hasWb);

			if (!hasWb) {
				statusStrip_->setState("", "READY", true, 0, 0, 0, 0, 0, 0);
				return;
			}
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			int fCount = 0, xCount = 0;
			for (const auto& row : sh.cells) {
				for (const auto& c : row) {
					if (c.isFormula) ++fCount;
					if (c.isCrossSheet) ++xCount;
				}
			}
			wxString mode;
			if (wb_.kind == WorkbookKind::Xls) mode = "VIEW-ONLY (.xls libxls)";
			else if (table_ && table_->editedCellCount() > 0) mode = "XLSX EDIT MODE";
			else mode = "VIEW-ONLY (.xlsx - Dbl-Click row to edit)";
			statusStrip_->setState(wxString::FromUTF8(wb_.filePath.filename().string()), mode,
				wb_.kind == WorkbookKind::Xls, table_ ? table_->editedCellCount() : 0,
				sh.rows, sh.cols, fCount, static_cast<int>(sh.merges.size()), xCount);
		}

		void onCellDClick(wxGridEvent& e) {
			const int row = e.GetRow();
			const int col = e.GetCol();
			if (row < 0 || col < 0 || !table_) { e.Skip(); return; }
			if (wb_.editable()) {
				beginEditCell(row, col);
			} else if (!wb_.empty()) {
				showCellRelationsDialog(row, col);
			}
		}

		std::string detectSmartRangeForFunction(int clickedRow, int clickedCol) const {
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return "A1";
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			// 1. Selected range excluding clicked cell if multiple cells are selected
			const auto tl = grid_->GetSelectionBlockTopLeft();
			const auto br = grid_->GetSelectionBlockBottomRight();
			if (!tl.empty() && !br.empty()) {
				const int r1 = tl[0].GetRow(), c1 = tl[0].GetCol(), r2 = br[0].GetRow(), c2 = br[0].GetCol();
				if (r2 > r1 || c2 > c1) {
					return cellRefName(r1, c1) + ":" + cellRefName(r2, c2);
				}
			}
			// 2. Contiguous numeric cells directly above clicked cell
			int top = clickedRow - 1;
			while (top >= 0) {
				double dummy = 0.0;
				if (!tryParseNumber(sh.cells[static_cast<size_t>(top)][static_cast<size_t>(clickedCol)].value, dummy)) break;
				--top;
			}
			++top;
			if (top <= clickedRow - 1) {
				return cellRefName(top, clickedCol) + ":" + cellRefName(clickedRow - 1, clickedCol);
			}
			// 3. Contiguous numeric cells directly left on the same row
			int left = clickedCol - 1;
			while (left >= 0) {
				double dummy = 0.0;
				if (!tryParseNumber(sh.cells[static_cast<size_t>(clickedRow)][static_cast<size_t>(left)].value, dummy)) break;
				--left;
			}
			++left;
			if (left <= clickedCol - 1) {
				return cellRefName(clickedRow, left) + ":" + cellRefName(clickedRow, clickedCol - 1);
			}
			return "B2:B5";
		}

		void applyFormulaToCell(int row, int col, const std::string& formulaText) {
			if (!wb_.editable() || !table_) return;
			table_->startEditRow(row);
			table_->SetValue(row, col, wxString::FromUTF8(formulaText));
			grid_->RefreshAttr(row, col);
			grid_->ForceRefresh();
			rebuildRelationsList();
			updateInspectorForCursor();
			updateButtonsAndStatus();
		}

		void onCellRightClick(wxGridEvent& e) {
			if (wb_.empty() || !table_) return;
			const int row = e.GetRow();
			const int col = (std::max)(0, e.GetCol());
			if (row < 0) return;
			grid_->SetGridCursor(row, col);

			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			const auto& cd = sh.cells[static_cast<size_t>(row)][static_cast<size_t>(col)];
			const bool editable = wb_.editable();
			const bool rowEditing = table_->isRowEditing(row);

			enum {
				ID_EDIT_ROW = 1001, ID_DONE_ROW, ID_FN_SUM, ID_FN_AVG, ID_FN_MIN, ID_FN_MAX, ID_FN_COUNT,
				ID_FN_CUSTOM, ID_FOLLOW_REF, ID_INSPECT_REL, ID_COPY_VAL, ID_COPY_FORMULA, ID_COPY_SEL,
				ID_CLEAR_CELL, ID_EXPORT_CSV, ID_EXPORT_PDF, ID_PRINT_SHEET, ID_CONVERT_XLSX
			};

			wxMenu menu;
			if (editable) {
				if (rowEditing) {
					menu.Append(ID_DONE_ROW, "Finish Editing This Row");
				} else {
					menu.Append(ID_EDIT_ROW, "Edit Row / Cell\tF2");
				}
				auto* fnMenu = new wxMenu();
				const wxString smartRngWx = wxString::FromUTF8(detectSmartRangeForFunction(row, col));
				fnMenu->Append(ID_FN_SUM, wxString::Format("=SUM(%s)", smartRngWx));
				fnMenu->Append(ID_FN_AVG, wxString::Format("=AVERAGE(%s)", smartRngWx));
				fnMenu->Append(ID_FN_MIN, wxString::Format("=MIN(%s)", smartRngWx));
				fnMenu->Append(ID_FN_MAX, wxString::Format("=MAX(%s)", smartRngWx));
				fnMenu->Append(ID_FN_COUNT, wxString::Format("=COUNT(%s)", smartRngWx));
				fnMenu->AppendSeparator();
				fnMenu->Append(ID_FN_CUSTOM, "Custom Formula (=...)...");
				menu.AppendSubMenu(fnMenu, "Insert Function");
				menu.Append(ID_CLEAR_CELL, "Clear Cell");
			} else {
				menu.Append(wxID_NONE, "View-Only (.xls read via libxls)")->Enable(false);
#ifdef SHOWCASE_HAS_OPENXLSX
				menu.Append(ID_CONVERT_XLSX, "Convert to .xlsx to Edit...");
#endif
			}

			// First relation from this cell (if any)
			int followRelIdx = -1;
			for (size_t i = 0; i < wb_.relations.size(); ++i) {
				const auto& rel = wb_.relations[i];
				if (rel.kind != RelationEntry::Kind::Merge && rel.sheetIdx == activeSheet_ && rel.row == row && rel.col == col) {
					followRelIdx = static_cast<int>(i);
					break;
				}
			}

			menu.AppendSeparator();
			if (followRelIdx >= 0) {
				menu.Append(ID_FOLLOW_REF, wxString::Format("Follow Reference -> %s",
					wxString::FromUTF8(wb_.relations[static_cast<size_t>(followRelIdx)].target)));
			}
			menu.Append(ID_INSPECT_REL, "Inspect Cell Relations...");
			menu.AppendSeparator();
			menu.Append(ID_COPY_VAL, "Copy Value");
			if (!cd.formula.empty()) menu.Append(ID_COPY_FORMULA, "Copy Formula");
			menu.Append(ID_COPY_SEL, "Copy Selection (TSV)\tCtrl+C");
			menu.Append(ID_EXPORT_CSV, "Export Sheet to CSV...");
			menu.Append(ID_EXPORT_PDF, "Export Sheet to PDF...");
			menu.Append(ID_PRINT_SHEET, "Print Sheet...");

			const int choice = GetPopupMenuSelectionFromUser(menu);
			const std::string smartRng = detectSmartRangeForFunction(row, col);
			switch (choice) {
			case ID_EDIT_ROW:
				beginEditCell(row, col);
				break;
			case ID_DONE_ROW:
				endEditRowAndRefresh(row);
				break;
			case ID_FN_SUM: applyFormulaToCell(row, col, "=SUM(" + smartRng + ")"); break;
			case ID_FN_AVG: applyFormulaToCell(row, col, "=AVERAGE(" + smartRng + ")"); break;
			case ID_FN_MIN: applyFormulaToCell(row, col, "=MIN(" + smartRng + ")"); break;
			case ID_FN_MAX: applyFormulaToCell(row, col, "=MAX(" + smartRng + ")"); break;
			case ID_FN_COUNT: applyFormulaToCell(row, col, "=COUNT(" + smartRng + ")"); break;
			case ID_FN_CUSTOM: {
				const wxString initial = cd.isFormula ? wxString::FromUTF8(cd.formula) : ("=SUM(" + wxString::FromUTF8(smartRng) + ")");
				wxTextEntryDialog td(this, "Enter Excel formula (starts with '='):", "Insert Formula", initial);
				if (td.ShowModal() == wxID_OK) {
					std::string f = trimStr(td.GetValue().ToStdString());
					if (!f.empty() && f[0] != '=') f = "=" + f;
					if (!f.empty()) applyFormulaToCell(row, col, f);
				}
				break;
			}
			case ID_CLEAR_CELL:
				applyFormulaToCell(row, col, "");
				break;
			case ID_FOLLOW_REF:
				if (followRelIdx >= 0) navigateToRelation(wb_.relations[static_cast<size_t>(followRelIdx)], true);
				break;
			case ID_INSPECT_REL:
				showCellRelationsDialog(row, col);
				break;
			case ID_COPY_VAL:
				if (wxTheClipboard->Open()) {
					wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(cd.value)));
					wxTheClipboard->Close();
				}
				break;
			case ID_COPY_FORMULA:
				if (wxTheClipboard->Open()) {
					wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(cd.formula)));
					wxTheClipboard->Close();
				}
				break;
			case ID_COPY_SEL:
				copySelectedCells(false);
				break;
			case ID_EXPORT_CSV:
				exportActiveSheetCsv();
				break;
			case ID_EXPORT_PDF:
				onExportPdf();
				break;
			case ID_PRINT_SHEET:
				onPrintSheet();
				break;
			case ID_CONVERT_XLSX:
				onSave(true);
				break;
			default:
				break;
			}
		}

		void showCellRelationsDialog(int row, int col) {
			if (activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return;
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			const auto& cd = sh.cells[static_cast<size_t>(row)][static_cast<size_t>(col)];
			std::ostringstream ss;
			ss << "Cell: " << sh.name << "!" << cellRefName(row, col) << "\n"
			   << "Type: " << cd.typeTag << (wb_.kind == WorkbookKind::Xls ? " (View-Only .xls)" : " (.xlsx)") << "\n"
			   << "Value: " << (cd.value.empty() ? "<empty>" : cd.value) << "\n";
			if (!cd.formula.empty()) ss << "Formula: " << cd.formula << "\n";
			if (!cd.mergeRange.empty()) ss << "Merged Region: " << cd.mergeRange << "\n";

			ss << "\nPrecedents (cells referenced by this cell):\n";
			bool anyUse = false;
			for (const auto& rel : wb_.relations) {
				if (rel.kind != RelationEntry::Kind::Merge && rel.sheetIdx == activeSheet_ && rel.row == row && rel.col == col) {
					ss << "  -> " << rel.target << "\n";
					anyUse = true;
				}
			}
			if (!anyUse) ss << "  (none)\n";

			ss << "\nDependents (cells that reference this cell):\n";
			bool anyDep = false;
			for (const auto& rel : wb_.relations) {
				if (rel.kind != RelationEntry::Kind::Merge && rel.targetSheetIdx == activeSheet_
					&& row >= rel.targetRow1 && row <= rel.targetRow2 && col >= rel.targetCol1 && col <= rel.targetCol2) {
					ss << "  <- " << rel.location << " (" << rel.expression << ")\n";
					anyDep = true;
				}
			}
			if (!anyDep) ss << "  (none)\n";

#ifdef SHOWCASE_HAS_OPENXLSX
			if (wb_.kind == WorkbookKind::Xls) {
				ss << "\nTip: Click 'Convert to .xlsx' via Save As .xlsx... (or Yes below) to create an editable .xlsx copy.";
				if (wxMessageBox(wxString::FromUTF8(ss.str()) + "\n\nConvert workbook to .xlsx now?", "Cell & Relation Inspector",
					wxYES_NO | wxNO_DEFAULT | wxICON_INFORMATION, this) == wxYES) {
					onSave(true);
				}
				return;
			}
#endif
			wxMessageBox(wxString::FromUTF8(ss.str()), "Cell & Relation Inspector", wxOK | wxICON_INFORMATION, this);
		}

		void copySelectedCells(bool copyHeaders) {
			(void)copyHeaders;
			const int r = (std::max)(0, grid_->GetGridCursorRow());
			const int c = (std::max)(0, grid_->GetGridCursorCol());
			int r1 = r, c1 = c, r2 = r, c2 = c;
			const auto tl = grid_->GetSelectionBlockTopLeft();
			const auto br = grid_->GetSelectionBlockBottomRight();
			if (!tl.empty() && !br.empty()) {
				r1 = tl[0].GetRow(); c1 = tl[0].GetCol();
				r2 = br[0].GetRow(); c2 = br[0].GetCol();
			}
			std::ostringstream ss;
			for (int rr = r1; rr <= r2 && rr < grid_->GetNumberRows(); ++rr) {
				for (int cc = c1; cc <= c2 && cc < grid_->GetNumberCols(); ++cc) {
					if (cc > c1) ss << '\t';
					ss << grid_->GetCellValue(rr, cc).ToStdString();
				}
				if (rr < r2) ss << '\n';
			}
			if (wxTheClipboard->Open()) {
				wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(ss.str())));
				wxTheClipboard->Close();
			}
		}

		void onFindNext() {
			const std::string needle = lowerAscii(trimStr(searchIn_->GetValue().ToStdString()));
			if (needle.empty() || wb_.empty()) return;
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			const int startR = (std::max)(0, grid_->GetGridCursorRow());
			const int startC = (std::max)(0, grid_->GetGridCursorCol());
			const int total = sh.rows * sh.cols;
			const int startIdx = startR * sh.cols + startC + 1;
			for (int step = 0; step < total; ++step) {
				const int idx = (startIdx + step) % total;
				const int r = idx / sh.cols;
				const int c = idx % sh.cols;
				const auto& cd = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)];
				if (lowerAscii(cd.value).find(needle) != std::string::npos || lowerAscii(cd.formula).find(needle) != std::string::npos) {
					grid_->SetGridCursor(r, c);
					grid_->SelectBlock(r, c, r, c);
					grid_->MakeCellVisible(r, c);
					updateInspectorForCursor();
					return;
				}
			}
		}

		void onSave(bool saveAs) {
			if (wb_.empty()) return;
			std::filesystem::path target = wb_.filePath;
			if (saveAs || wb_.kind != WorkbookKind::Xlsx || target.empty()) {
				std::string stem = target.stem().string();
				if (stem.empty()) stem = "workbook";
				wxFileDialog dlg(this, "Save as .xlsx", "", wxString::FromUTF8(stem + ".xlsx"),
					"Excel Workbook (*.xlsx)|*.xlsx", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
				if (dlg.ShowModal() != wxID_OK) return;
				target = std::filesystem::path(dlg.GetPath().ToStdWstring());
			}
			std::string err;
			if (!saveWorkbookToXlsx(wb_, target, err)) {
				wxMessageBox(wxString::FromUTF8(err), "Save .xlsx", wxOK | wxICON_ERROR, this);
				return;
			}
			wb_.kind = WorkbookKind::Xlsx;
			wb_.filePath = target;
			if (table_) table_->markClean();
			grid_->ForceRefresh();
			updateButtonsAndStatus();
			updateInspectorForCursor();
		}

		void onDiscard() {
			if (wb_.filePath.empty() || !std::filesystem::exists(wb_.filePath)) return;
			loadPath(wb_.filePath);
		}

		void exportActiveSheetCsv() {
			if (wb_.empty() || activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return;
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			wxFileDialog dlg(this, "Export Sheet to CSV", "", wxString::FromUTF8(sh.name + ".csv"),
				"CSV File (*.csv)|*.csv", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
			if (dlg.ShowModal() != wxID_OK) return;
			std::ofstream f(std::filesystem::path(dlg.GetPath().ToStdWstring()), std::ios::binary);
			if (!f) {
				wxMessageBox("Could not write CSV file.", "Export CSV", wxOK | wxICON_ERROR, this);
				return;
			}
			for (int r = 0; r < sh.rows; ++r) {
				for (int c = 0; c < sh.cols; ++c) {
					if (c > 0) f << ',';
					const std::string& val = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value;
					const bool needQ = val.find_first_of(",\"\r\n") != std::string::npos;
					if (needQ) f << '"';
					for (char ch : val) {
						if (ch == '"') f << "\"\"";
						else f << ch;
					}
					if (needQ) f << '"';
				}
				f << "\r\n";
			}
		}

		void onExportPdf() {
			if (wb_.empty() || activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return;
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			wxFileDialog dlg(this, "Export Sheet to PDF", "", wxString::FromUTF8(sh.name + ".pdf"),
				"PDF document (*.pdf)|*.pdf", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
			if (dlg.ShowModal() != wxID_OK) return;

			// Compute non-empty active column & row bounds (always at least 1x1)
			int maxCols = (std::min)(sh.cols, 26);
			int usedCols = 1;
			int usedRows = 1;
			for (int r = 0; r < sh.rows; ++r) {
				for (int c = 0; c < maxCols; ++c) {
					if (!sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value.empty()) {
						usedRows = (std::max)(usedRows, r + 1);
						usedCols = (std::max)(usedCols, c + 1);
					}
				}
			}

			// Escape PDF Type1 literal string (ASCII-safe printable range)
			auto pdfEsc = [](const std::string& raw, size_t maxLen) {
				std::string out;
				out.reserve((std::min)(raw.size(), maxLen) + 4);
				size_t count = 0;
				for (unsigned char ch : raw) {
					if (count >= maxLen) { out += ".."; break; }
					if (ch == '\\' || ch == '(' || ch == ')') { out.push_back('\\'); out.push_back(static_cast<char>(ch)); }
					else if (ch >= 32 && ch <= 126) out.push_back(static_cast<char>(ch));
					else if (ch >= 128) { out.push_back('?'); }
					++count;
				}
				return out;
			};

			const double pageW = 842.0, pageH = 595.0; // A4 Landscape
			const double marginL = 28.0, marginR = 28.0, marginTop = 28.0, marginBot = 28.0;
			const double availW = pageW - marginL - marginR;
			const double rowNumW = 28.0;
			const double hdrBannerH = 26.0;
			const double rowH = 16.0;
			const double tableStartY = pageH - marginTop - hdrBannerH - 4.0;
			const int rowsPerPage = (std::max)(1, static_cast<int>((tableStartY - marginBot - rowH) / rowH));

			// Compute column widths clamped cleanly to page width
			std::vector<double> colW(static_cast<size_t>(usedCols), 55.0);
			double sumW = rowNumW;
			for (int c = 0; c < usedCols; ++c) {
				int maxChars = 4;
				for (int r = 0; r < (std::min)(usedRows, 150); ++r) {
					const int len = static_cast<int>(sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value.size());
					maxChars = (std::max)(maxChars, (std::min)(len, 28));
				}
				colW[static_cast<size_t>(c)] = (std::max)(38.0, 12.0 + maxChars * 4.7);
				sumW += colW[static_cast<size_t>(c)];
			}
			if (sumW > availW) {
				const double scale = (availW - rowNumW) / (std::max)(1.0, sumW - rowNumW);
				for (double& w : colW) w = (std::max)(24.0, w * scale);
			}

			const int totalPages = (std::max)(1, (usedRows + rowsPerPage - 1) / rowsPerPage);
			std::vector<std::string> pageStreams;
			pageStreams.reserve(static_cast<size_t>(totalPages));

			const std::string titleBase = (wb_.filePath.empty() ? std::string("Workbook") : wb_.filePath.filename().string())
				+ "  |  Sheet: " + sh.name;

			for (int pg = 0; pg < totalPages; ++pg) {
				std::ostringstream cs;
				cs << std::fixed << std::setprecision(2);
				// Header banner
				cs << "0.14 0.34 0.62 rg " << marginL << " " << (pageH - marginTop - hdrBannerH)
				   << " " << availW << " " << hdrBannerH << " re f\n";
				cs << "1 1 1 rg BT /F2 11 Tf " << (marginL + 8.0) << " " << (pageH - marginTop - 17.0)
				   << " Td (" << pdfEsc(titleBase, 85) << ") Tj ET\n";
				cs << "1 1 1 rg BT /F1 9 Tf " << (pageW - marginR - 86.0) << " " << (pageH - marginTop - 16.5)
				   << " Td (Page " << (pg + 1) << " / " << totalPages << ") Tj ET\n";

				// Column header row
				double y = tableStartY;
				cs << "0.90 0.93 0.97 rg " << marginL << " " << (y - rowH) << " " << availW << " " << rowH << " re f\n";
				cs << "0.20 0.24 0.30 rg BT /F2 8 Tf " << (marginL + 5.0) << " " << (y - rowH + 5.0) << " Td (#) Tj ET\n";
				double cx = marginL + rowNumW;
				for (int c = 0; c < usedCols; ++c) {
					const double cw = colW[static_cast<size_t>(c)];
					const size_t charsFit = static_cast<size_t>((std::max)(3, static_cast<int>((cw - 6.0) / 4.4)));
					cs << "0.20 0.24 0.30 rg BT /F2 8 Tf " << (cx + 4.0) << " " << (y - rowH + 5.0)
					   << " Td (" << pdfEsc(colLetter(c), charsFit) << ") Tj ET\n";
					cx += cw;
				}

				const int rStart = pg * rowsPerPage;
				const int rEnd = (std::min)(usedRows, rStart + rowsPerPage);
				for (int r = rStart; r < rEnd; ++r) {
					y -= rowH;
					if ((r % 2) == 1) {
						cs << "0.97 0.98 0.99 rg " << marginL << " " << (y - rowH) << " " << availW << " " << rowH << " re f\n";
					}
					cs << "0.45 0.48 0.55 rg BT /F1 8 Tf " << (marginL + 5.0) << " " << (y - rowH + 5.0)
					   << " Td (" << (r + 1) << ") Tj ET\n";
					double x = marginL + rowNumW;
					for (int c = 0; c < usedCols; ++c) {
						const double cw = colW[static_cast<size_t>(c)];
						const std::string& val = sh.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value;
						if (!val.empty()) {
							const size_t charsFit = static_cast<size_t>((std::max)(2, static_cast<int>((cw - 6.0) / 4.3)));
							cs << "0.10 0.12 0.16 rg BT /F1 8 Tf " << (x + 4.0) << " " << (y - rowH + 5.0)
							   << " Td (" << pdfEsc(val, charsFit) << ") Tj ET\n";
						}
						x += cw;
					}
				}

				// Grid lines
				const double tableBotY = y - rowH;
				cs << "0.80 0.84 0.89 RG 0.4 w\n";
				for (double ly = tableStartY; ly >= tableBotY - 0.1; ly -= rowH) {
					cs << marginL << " " << ly << " m " << (marginL + availW) << " " << ly << " l S\n";
				}
				double vx = marginL;
				cs << vx << " " << tableStartY << " m " << vx << " " << tableBotY << " l S\n";
				vx += rowNumW;
				for (int c = 0; c < usedCols; ++c) {
					cs << vx << " " << tableStartY << " m " << vx << " " << tableBotY << " l S\n";
					vx += colW[static_cast<size_t>(c)];
				}
				cs << (marginL + availW) << " " << tableStartY << " m " << (marginL + availW) << " " << tableBotY << " l S\n";
				pageStreams.push_back(cs.str());
			}

			// Write standard multi-page PDF 1.4 file
			// Objects: 1=Catalog, 2=Pages, 3=Helvetica(/F1), 4=Helvetica-Bold(/F2), then per page: (5+2i)=Page, (6+2i)=Contents
			std::ofstream out(std::filesystem::path(dlg.GetPath().ToStdWstring()), std::ios::binary);
			if (!out) {
				wxMessageBox("Could not write PDF file.", "Export PDF", wxOK | wxICON_ERROR, this);
				return;
			}
			const size_t nPages = pageStreams.size();
			const size_t totalObjs = 5 + 2 * nPages;
			std::vector<size_t> offsets(totalObjs, 0);
			auto writeStr = [&](const std::string& s) {
				out.write(s.data(), static_cast<std::streamsize>(s.size()));
			};
			writeStr("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");

			offsets[1] = static_cast<size_t>(out.tellp());
			writeStr("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");

			offsets[2] = static_cast<size_t>(out.tellp());
			{
				std::ostringstream pk;
				pk << "2 0 obj\n<< /Type /Pages /Count " << nPages << " /Kids [";
				for (size_t i = 0; i < nPages; ++i) {
					if (i > 0) pk << " ";
					pk << (5 + 2 * i) << " 0 R";
				}
				pk << "] >>\nendobj\n";
				writeStr(pk.str());
			}

			offsets[3] = static_cast<size_t>(out.tellp());
			writeStr("3 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>\nendobj\n");
			offsets[4] = static_cast<size_t>(out.tellp());
			writeStr("4 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold >>\nendobj\n");

			for (size_t i = 0; i < nPages; ++i) {
				const size_t pageObj = 5 + 2 * i;
				const size_t contObj = 6 + 2 * i;
				offsets[pageObj] = static_cast<size_t>(out.tellp());
				{
					std::ostringstream po;
					po << pageObj << " 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 842 595] "
					   << "/Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents " << contObj << " 0 R >>\nendobj\n";
					writeStr(po.str());
				}
				offsets[contObj] = static_cast<size_t>(out.tellp());
				{
					std::ostringstream co;
					co << contObj << " 0 obj\n<< /Length " << pageStreams[i].size() << " >>\nstream\n"
					   << pageStreams[i] << "endstream\nendobj\n";
					writeStr(co.str());
				}
			}

			const size_t xrefPos = static_cast<size_t>(out.tellp());
			{
				std::ostringstream xr;
				xr << "xref\n0 " << totalObjs << "\n0000000000 65535 f \n";
				for (size_t i = 1; i < totalObjs; ++i) {
					xr << std::setw(10) << std::setfill('0') << offsets[i] << " 00000 n \n";
				}
				xr << "trailer\n<< /Size " << totalObjs << " /Root 1 0 R >>\nstartxref\n" << xrefPos << "\n%%EOF\n";
				writeStr(xr.str());
			}
		}

		void onPrintSheet() {
			if (wb_.empty() || activeSheet_ < 0 || static_cast<size_t>(activeSheet_) >= wb_.sheets.size()) return;
			const auto& sh = wb_.sheets[static_cast<size_t>(activeSheet_)];
			const std::string titleBase = (wb_.filePath.empty() ? std::string("Workbook") : wb_.filePath.filename().string())
				+ " - " + sh.name;

			class SheetPrintout : public wxPrintout {
			public:
				SheetPrintout(const SheetData& sheet, const wxString& title)
					: wxPrintout(title), sheet_(sheet), title_(title) {
					usedCols_ = 1;
					usedRows_ = 1;
					const int maxCols = (std::min)(sheet_.cols, 20);
					for (int r = 0; r < sheet_.rows; ++r) {
						for (int c = 0; c < maxCols; ++c) {
							if (!sheet_.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value.empty()) {
								usedRows_ = (std::max)(usedRows_, r + 1);
								usedCols_ = (std::max)(usedCols_, c + 1);
							}
						}
					}
				}
				bool HasPage(int page) override { return page >= 1 && page <= pageCount_; }
				void GetPageInfo(int* minPage, int* maxPage, int* selFrom, int* selTo) override {
					computePages();
					*minPage = 1; *maxPage = pageCount_; *selFrom = 1; *selTo = pageCount_;
				}
				bool OnPrintPage(int page) override {
					wxDC* dc = GetDC();
					if (!dc) return false;
					computePages();
					if (page < 1 || page > pageCount_) return false;
					const wxSize sz = dc->GetSize();
					const int margin = (std::max)(24, sz.x / 30);
					const int availW = (std::max)(200, sz.x - 2 * margin);
					const int rowH = (std::max)(20, sz.y / (rowsPerPage_ + 5));
					const int rowNumW = (std::max)(32, availW / 24);
					const int colW = (std::max)(24, (availW - rowNumW) / usedCols_);

					wxFont hdrF = wxFont(wxFontInfo(11).Bold().Family(wxFONTFAMILY_SWISS));
					wxFont cellF = wxFont(wxFontInfo(9).Family(wxFONTFAMILY_SWISS));
					FitThisSizeToPage(wxSize(availW + 2 * margin, (rowsPerPage_ + 4) * rowH + 2 * margin));
					const wxRect fit = GetLogicalPageRect();
					(void)fit;

					dc->SetFont(hdrF);
					dc->SetTextForeground(*wxBLACK);
					dc->DrawText(wxString::Format("%s   (Page %d / %d)", title_, page, pageCount_), margin, margin);

					int y = margin + rowH + rowH / 2;
					dc->SetBrush(wxBrush(wxColour(232, 238, 248)));
					dc->SetPen(wxPen(wxColour(170, 180, 195), 1));
					dc->DrawRectangle(margin, y, availW, rowH);
					dc->DrawText("#", margin + 4, y + 3);
					for (int c = 0; c < usedCols_; ++c) {
						const int x = margin + rowNumW + c * colW;
						dc->DrawLine(x, y, x, y + rowH);
						dc->DrawText(wxString::FromUTF8(colLetter(c)), x + 4, y + 3);
					}

					dc->SetFont(cellF);
					const int rStart = (page - 1) * rowsPerPage_;
					const int rEnd = (std::min)(usedRows_, rStart + rowsPerPage_);
					for (int r = rStart; r < rEnd; ++r) {
						y += rowH;
						dc->SetBrush((r % 2 == 1) ? wxBrush(wxColour(248, 250, 252)) : *wxWHITE_BRUSH);
						dc->DrawRectangle(margin, y, availW, rowH);
						dc->DrawText(wxString::Format("%d", r + 1), margin + 4, y + 3);
						for (int c = 0; c < usedCols_; ++c) {
							const int x = margin + rowNumW + c * colW;
							dc->DrawLine(x, y, x, y + rowH);
							const std::string& val = sheet_.cells[static_cast<size_t>(r)][static_cast<size_t>(c)].value;
							if (!val.empty()) {
								dc->SetClippingRegion(x + 2, y + 1, (std::max)(4, colW - 4), (std::max)(4, rowH - 2));
								dc->DrawText(wxString::FromUTF8(val), x + 4, y + 3);
								dc->DestroyClippingRegion();
							}
						}
					}
					return true;
				}
			private:
				void computePages() {
					rowsPerPage_ = 38;
					pageCount_ = (std::max)(1, (usedRows_ + rowsPerPage_ - 1) / rowsPerPage_);
				}
				const SheetData& sheet_;
				wxString title_;
				int usedCols_ = 1, usedRows_ = 1, rowsPerPage_ = 38, pageCount_ = 1;
			};

			wxPrintDialogData pdData;
			pdData.GetPrintData().SetOrientation(wxLANDSCAPE);
			wxPrinter printer(&pdData);
			SheetPrintout printout(sh, wxString::FromUTF8(titleBase));
			printer.Print(this, &printout, true);
		}

		wxColour accent_;
		WorkbookData wb_;
		int activeSheet_ = 0;

		wxButton* saveBtn_ = nullptr;
		wxButton* saveAsBtn_ = nullptr;
		wxButton* discardBtn_ = nullptr;
		wxButton* pdfBtn_ = nullptr;
		wxButton* printBtn_ = nullptr;
		wxTextCtrl* searchIn_ = nullptr;
		ExcelStatusStrip* statusStrip_ = nullptr;
		ExcelSheetBar* sheetBar_ = nullptr;
		ExcelInspectorRibbon* inspector_ = nullptr;
		wxSplitterWindow* splitter_ = nullptr;
		wxGrid* grid_ = nullptr;
		ExcelGridTable* table_ = nullptr;
		wxListCtrl* relList_ = nullptr;
	};

} // namespace ModuleShowcase::ExcelUI
