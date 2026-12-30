#pragma once

// Advanced Math, Physics & 3D Visualization Showcase Panel for ModuleShowcaseTabs.h.
// Integrates muParser (fast compiled expressions), ExprTk (toolkit), and Eigen (matrices/eigenvalues/SVD)
// with interactive 2D plots (WxGraph::GraphViewPanel or built-in fallback) and a pure-wx interactive 3D
// surface / vector-field / space-curve renderer (zero OpenGL driver/DLL dependencies).
//
// Covers:
//  1. 3D Surfaces & Multivariable Calculus (partials, gradient, Laplacian, Hessian, 2D integral)
//  2. 1D Calculus (f(x), f'(x), f''(x), cumulative & definite integral, roots, extrema, arc length)
//  3. Cauchy ODE Initial Value Problems (2nd-order y'' = F(t, y, y') via RK4 + 3D phase trajectory)
//  4. Vector Fields, Maxwell's Equations, Rotor/Divergence & Live 2D Navier-Stokes Vorticity Solver
//  5. Matrices, Eigenvalues, 2nd-Order Tensors & Complex Plane Functions (w = f(z))

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdint>
#include <format>
#include <functional>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <wx/bitmap.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/checklst.h>
#include <wx/choice.h>
#include <wx/clrpicker.h>
#include <wx/colordlg.h>
#include <wx/dcbuffer.h>
#include <wx/dcmemory.h>
#include <wx/dialog.h>
#include <wx/filedlg.h>
#include <wx/frame.h>
#include <wx/geometry.h>
#include <wx/graphics.h>
#include <wx/image.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/radiobox.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/spinctrl.h>
#include <wx/splitter.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/utils.h>
#include <wx/wrapsizer.h>

#if defined(APP_WITH_MUPARSER) && __has_include(<muParser.h>)
#include <muParser.h>
#define SHOWCASE_HAS_MUPARSER 1
#endif

#if defined(APP_WITH_EXPRTK) && __has_include(<exprtk.hpp>)
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <exprtk.hpp>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#define SHOWCASE_HAS_EXPRTK 1
#endif

#if defined(APP_WITH_EIGEN) && __has_include(<Eigen/Dense>)
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <Eigen/Dense>
#include <Eigen/Eigenvalues>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#define SHOWCASE_HAS_EIGEN 1
#endif

#if defined(APP_WITH_POCKETFFT) && __has_include(<pocketfft_hdronly.h>)
#include <pocketfft_hdronly.h>
#define SHOWCASE_HAS_POCKETFFT 1
#endif

#if defined(APP_WITH_KISSFFT) && __has_include(<kiss_fftr.h>)
#include <kiss_fftr.h>
#define SHOWCASE_HAS_KISSFFT 1
#endif

#if defined(APP_WITH_SPECTRA) && defined(SHOWCASE_HAS_EIGEN) && __has_include(<Spectra/SymEigsSolver.h>) && __has_include(<Spectra/MatOp/DenseSymMatProd.h>)
#include <Spectra/MatOp/DenseSymMatProd.h>
#include <Spectra/SymEigsSolver.h>
#define SHOWCASE_HAS_SPECTRA 1
#endif

#if defined(APP_WITH_GLM) && __has_include(<glm/glm.hpp>) && __has_include(<glm/gtc/matrix_transform.hpp>) && __has_include(<glm/gtc/quaternion.hpp>)
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#define SHOWCASE_HAS_GLM 1
#endif

#if defined(APP_WITH_WXGRAPH) && __has_include(<wxGraph/GraphViewPanel.h>)
#include <wxGraph/GraphViewPanel.h>
#define SHOWCASE_HAS_MATH_WXGRAPH 1
#endif

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4100 4127 4244 4267 4458 4996)
#endif
#if defined(APP_WITH_OPENCV) && __has_include(<opencv2/core.hpp>) && __has_include(<opencv2/imgproc.hpp>)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#define SHOWCASE_HAS_MATH_OPENCV 1
#endif
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::MathUI {

	inline constexpr double kPi = 3.14159265358979323846;
	inline constexpr double kTwoPi = 2.0 * kPi;

	inline std::string trim(const std::string& s) {
		size_t a = 0;
		while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
		size_t b = s.size();
		while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
		return s.substr(a, b - a);
	}

	inline std::string lowerStr(std::string s) {
		for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return s;
	}

	inline double parseNum(const wxString& s, double def) {
		double v = 0.0;
		if (s.ToCDouble(&v) && std::isfinite(v)) return v;
		return def;
	}

	inline double evalNthRoot(double val, double root) {
		if (!std::isfinite(val) || !std::isfinite(root) || std::abs(root) < 1e-15) {
			return std::numeric_limits<double>::quiet_NaN();
		}
		if (val >= 0.0) {
			return std::pow(val, 1.0 / root);
		}
		const double rounded = std::round(root);
		if (std::abs(root - rounded) < 1e-9) {
			const long long n = static_cast<long long>(rounded);
			if (n != 0 && (n % 2 != 0)) {
				return -std::pow(-val, 1.0 / static_cast<double>(n));
			}
		}
		return std::numeric_limits<double>::quiet_NaN();
	}

	// --------------------------------------------------------------------------------------------
	// Unified Expression Evaluator: uses muParser, ExprTk, or lightweight built-in recursive parser
	// --------------------------------------------------------------------------------------------
	class FallbackExpr {
	public:
		bool compile(const std::string& expr, std::string& err) {
			src_ = expr;
			err.clear();
			double x = 0.0, y = 0.0, z = 0.0, t = 0.0;
			eval(x, y, z, t, &err);
			return err.empty();
		}
		double eval(double x, double y, double z = 0.0, double t = 0.0, std::string* err = nullptr) const {
			const double r = std::hypot(x, y);
			const double theta = std::atan2(y, x);
			const double rho = std::sqrt(x * x + y * y + z * z);
			const double phi = (rho > 1e-15) ? std::acos(std::clamp(z / rho, -1.0, 1.0)) : 0.0;
			return evalParametric(x, y, z, t, r, theta, phi, rho, err);
		}
		double evalParametric(double x, double y, double z, double t, double r, double theta, double phi, double rho, std::string* err = nullptr) const {
			x_ = x; y_ = y; z_ = z; t_ = t;
			r_ = r; theta_ = theta; phi_ = phi; rho_ = rho;
			pos_ = 0;
			err_ = nullptr;
			std::string localErr;
			err_ = err ? err : &localErr;
			const double v = parseExpr();
			skipWs();
			if (pos_ < src_.size() && err_->empty()) *err_ = "Unexpected trailing token";
			return v;
		}
	private:
		void skipWs() const {
			while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) ++pos_;
		}
		bool match(char c) const {
			skipWs();
			if (pos_ < src_.size() && src_[pos_] == c) { ++pos_; return true; }
			return false;
		}
		double parseExpr() const {
			double v = parseTerm();
			for (;;) {
				if (match('+')) v += parseTerm();
				else if (match('-')) v -= parseTerm();
				else break;
			}
			return v;
		}
		double parseTerm() const {
			double v = parsePow();
			for (;;) {
				if (match('*')) v *= parsePow();
				else if (match('/')) { const double d = parsePow(); v = (std::abs(d) > 1e-15) ? (v / d) : std::numeric_limits<double>::quiet_NaN(); }
				else break;
			}
			return v;
		}
		double parsePow() const {
			double base = parseUnary();
			if (match('^')) return std::pow(base, parsePow());
			return base;
		}
		double parseUnary() const {
			if (match('-')) return -parseUnary();
			if (match('+')) return parseUnary();
			return parsePrimary();
		}
		double parsePrimary() const {
			skipWs();
			if (match('(')) {
				const double v = parseExpr();
				if (!match(')') && err_->empty()) *err_ = "Missing ')'";
				return v;
			}
			if (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.')) {
				const char* start = src_.c_str() + pos_;
				char* end = nullptr;
				const double v = std::strtod(start, &end);
				pos_ = static_cast<size_t>(end - src_.c_str());
				return v;
			}
			if (pos_ < src_.size() && (std::isalpha(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) {
				const size_t st = pos_;
				while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) ++pos_;
				const std::string id = lowerStr(src_.substr(st, pos_ - st));
				if (match('(')) {
					std::vector<double> args;
					args.push_back(parseExpr());
					while (match(',')) args.push_back(parseExpr());
					if (!match(')') && err_->empty()) *err_ = "Missing ')' after function";
					const double a = args[0];
					const double b = args.size() > 1 ? args[1] : 0.0;
					const double c = args.size() > 2 ? args[2] : 0.0;
					auto needArgs = [&](size_t n) -> bool {
						if (args.size() < n) {
							if (err_->empty()) *err_ = id + "(...) requires " + std::to_string(n) + " arguments";
							return false;
						}
						return true;
					};
					if (id == "sin") return std::sin(a);
					if (id == "cos") return std::cos(a);
					if (id == "tan") return std::tan(a);
					if (id == "asin") return std::asin(a);
					if (id == "acos") return std::acos(a);
					if (id == "atan") return std::atan(a);
					if (id == "atan2") return needArgs(2) ? std::atan2(a, b) : 0.0;
					if (id == "sinh") return std::sinh(a);
					if (id == "cosh") return std::cosh(a);
					if (id == "tanh") return std::tanh(a);
					if (id == "asinh") return std::asinh(a);
					if (id == "acosh") return std::acosh(a);
					if (id == "atanh") return std::atanh(a);
					if (id == "exp") return std::exp(a);
					if (id == "log" || id == "ln") return std::log(a);
					if (id == "log10") return std::log10(a);
					if (id == "log2") return std::log2(a);
					if (id == "sqrt") return std::sqrt(a);
					if (id == "cbrt" || id == "crt") return std::cbrt(a);
					if (id == "nthroot" || id == "root") return needArgs(2) ? evalNthRoot(a, b) : 0.0;
					if (id == "abs" || id == "fabs") return std::abs(a);
					if (id == "sign" || id == "sgn") return (a > 0.0 ? 1.0 : (a < 0.0 ? -1.0 : 0.0));
					if (id == "floor") return std::floor(a);
					if (id == "ceil") return std::ceil(a);
					if (id == "round") return std::round(a);
					if (id == "hypot") return needArgs(2) ? std::hypot(a, b) : 0.0;
					if (id == "min") return needArgs(2) ? (std::min)(a, b) : a;
					if (id == "max") return needArgs(2) ? (std::max)(a, b) : a;
					if (id == "pow") return needArgs(2) ? std::pow(a, b) : 0.0;
					if (id == "clamp") return needArgs(3) ? (std::min)((std::max)(a, b), c) : a;
					if (err_->empty()) *err_ = "Unknown function: " + id;
					return 0.0;
				}
				if (id == "x") return x_;
				if (id == "y" || id == "yp") return y_;
				if (id == "z") return z_;
				if (id == "t") return t_;
				if (id == "r") return r_;
				if (id == "theta") return theta_;
				if (id == "phi") return phi_;
				if (id == "rho") return rho_;
				if (id == "pi") return kPi;
				if (id == "e") return 2.71828182845904523536;
				if (err_->empty()) *err_ = "Unknown variable: " + id;
				return 0.0;
			}
			if (err_->empty()) *err_ = "Syntax error in expression";
			return 0.0;
		}
		std::string src_;
		mutable size_t pos_ = 0;
		mutable double x_ = 0.0, y_ = 0.0, z_ = 0.0, t_ = 0.0;
		mutable double r_ = 0.0, theta_ = 0.0, phi_ = 0.0, rho_ = 0.0;
		mutable std::string* err_ = nullptr;
	};

	class MathEvaluator {
	public:
		enum class Engine { Auto = 0, MuParser, ExprTk, Builtin };

		bool compile(const std::string& expr, Engine eng, std::string& outErr, std::string& usedEngine) {
			outErr.clear();
			expr_ = expr;
			active_ = Engine::Builtin;
			usedEngine = "Built-in C++";

#ifdef SHOWCASE_HAS_MUPARSER
			if (eng == Engine::Auto || eng == Engine::MuParser) {
				try {
					ensureMuFunctions();
					muP_.ClearVar();
					muP_.ClearConst();
					muP_.DefineConst(toMu("pi"), kPi);
					muP_.DefineConst(toMu("e"), 2.71828182845904523536);
					muP_.DefineVar(toMu("x"), &vx_);
					muP_.DefineVar(toMu("y"), &vy_);
					muP_.DefineVar(toMu("z"), &vz_);
					muP_.DefineVar(toMu("t"), &vt_);
					muP_.DefineVar(toMu("yp"), &vz_);
					muP_.DefineVar(toMu("r"), &vr_);
					muP_.DefineVar(toMu("theta"), &vtheta_);
					muP_.DefineVar(toMu("phi"), &vphi_);
					muP_.DefineVar(toMu("rho"), &vrho_);
					muP_.SetExpr(toMu(expr));
					(void)muP_.Eval();
					active_ = Engine::MuParser;
					usedEngine = "muParser (Compiled)";
					return true;
				} catch (const mu::Parser::exception_type& e) {
					if (eng == Engine::MuParser) {
						outErr = fromMu(e.GetMsg());
						return false;
					}
				}
			}
#endif

#ifdef SHOWCASE_HAS_EXPRTK
			if (eng == Engine::Auto || eng == Engine::ExprTk) {
				etSym_.clear();
				etSym_.add_constants();
				etSym_.add_variable("x", vx_);
				etSym_.add_variable("y", vy_);
				etSym_.add_variable("z", vz_);
				etSym_.add_variable("t", vt_);
				etSym_.add_variable("yp", vz_);
				etSym_.add_variable("r", vr_);
				etSym_.add_variable("theta", vtheta_);
				etSym_.add_variable("phi", vphi_);
				etSym_.add_variable("rho", vrho_);
				(void)etSym_.add_function("cbrt", etCbrt_);
				(void)etSym_.add_function("crt", etCbrt_);
				(void)etSym_.add_function("nthroot", etNthRoot_);
				(void)etSym_.add_function("ln", etLn_);
				(void)etSym_.add_function("sign", etSign_);
				etExpr_.register_symbol_table(etSym_);
				exprtk::parser<double> parser;
				if (parser.compile(expr, etExpr_)) {
					active_ = Engine::ExprTk;
					usedEngine = "ExprTk (MIT)";
					return true;
				}
				if (eng == Engine::ExprTk) {
					outErr = parser.error();
					return false;
				}
			}
#endif
			FallbackExpr fb;
			if (!fb.compile(expr, outErr)) return false;
			fb_ = std::move(fb);
			active_ = Engine::Builtin;
			return true;
		}

		double eval(double x, double y = 0.0, double z = 0.0, double t = 0.0) {
			const double r = std::hypot(x, y);
			const double theta = std::atan2(y, x);
			const double rho = std::sqrt(x * x + y * y + z * z);
			const double phi = (rho > 1e-15) ? std::acos(std::clamp(z / rho, -1.0, 1.0)) : 0.0;
			return evalParametric(x, y, z, t, r, theta, phi, rho);
		}

		double evalParametric(double x, double y, double z, double t, double r, double theta, double phi, double rho) {
			vx_ = x; vy_ = y; vz_ = z; vt_ = t;
			vr_ = r; vtheta_ = theta; vphi_ = phi; vrho_ = rho;
#ifdef SHOWCASE_HAS_MUPARSER
			if (active_ == Engine::MuParser) {
				try { return muP_.Eval(); } catch (...) { return std::numeric_limits<double>::quiet_NaN(); }
			}
#endif
#ifdef SHOWCASE_HAS_EXPRTK
			if (active_ == Engine::ExprTk) {
				return etExpr_.value();
			}
#endif
			return fb_.evalParametric(x, y, z, t, r, theta, phi, rho);
		}

	private:
#ifdef SHOWCASE_HAS_MUPARSER
		static mu::value_type muCbrt(mu::value_type v) { return std::cbrt(v); }
		static mu::value_type muNthRoot(mu::value_type val, mu::value_type root) { return evalNthRoot(val, root); }
		static mu::value_type muPow(mu::value_type base, mu::value_type exp) { return std::pow(base, exp); }
		static mu::value_type muAtan2(mu::value_type y, mu::value_type x) { return std::atan2(y, x); }
		static mu::value_type muFloor(mu::value_type v) { return std::floor(v); }
		static mu::value_type muCeil(mu::value_type v) { return std::ceil(v); }
		static mu::value_type muRound(mu::value_type v) { return std::round(v); }
		static mu::value_type muHypot(mu::value_type a, mu::value_type b) { return std::hypot(a, b); }
		static mu::value_type muClamp(mu::value_type v, mu::value_type lo, mu::value_type hi) { return (std::min)((std::max)(v, lo), hi); }

		template <typename Fn>
		void tryDefineMuFun(const char* name, Fn fn) {
			try {
				muP_.DefineFun(toMu(name), fn, true);
			} catch (const mu::Parser::exception_type&) {
			}
		}

		void ensureMuFunctions() {
			if (muFuncsInit_) return;
			muFuncsInit_ = true;
			tryDefineMuFun("cbrt", &muCbrt);
			tryDefineMuFun("crt", &muCbrt);
			tryDefineMuFun("nthroot", &muNthRoot);
			tryDefineMuFun("root", &muNthRoot);
			tryDefineMuFun("pow", &muPow);
			tryDefineMuFun("atan2", &muAtan2);
			tryDefineMuFun("floor", &muFloor);
			tryDefineMuFun("ceil", &muCeil);
			tryDefineMuFun("round", &muRound);
			tryDefineMuFun("hypot", &muHypot);
			tryDefineMuFun("clamp", &muClamp);
		}

		static mu::string_type toMu(const std::string& s) {
#if defined(_UNICODE)
			return wxString::FromUTF8(s).ToStdWstring();
#else
			return s;
#endif
		}
		static std::string fromMu(const mu::string_type& s) {
#if defined(_UNICODE)
			return wxString(s).ToStdString();
#else
			return s;
#endif
		}
		mu::Parser muP_;
		bool muFuncsInit_ = false;
#endif
#ifdef SHOWCASE_HAS_EXPRTK
		struct EtCbrt final : public exprtk::ifunction<double> {
			EtCbrt() : exprtk::ifunction<double>(1) {}
			using exprtk::ifunction<double>::operator();
			double operator()(const double& v) override { return std::cbrt(v); }
		};
		struct EtNthRoot final : public exprtk::ifunction<double> {
			EtNthRoot() : exprtk::ifunction<double>(2) {}
			using exprtk::ifunction<double>::operator();
			double operator()(const double& val, const double& root) override { return evalNthRoot(val, root); }
		};
		struct EtLn final : public exprtk::ifunction<double> {
			EtLn() : exprtk::ifunction<double>(1) {}
			using exprtk::ifunction<double>::operator();
			double operator()(const double& v) override { return std::log(v); }
		};
		struct EtSign final : public exprtk::ifunction<double> {
			EtSign() : exprtk::ifunction<double>(1) {}
			using exprtk::ifunction<double>::operator();
			double operator()(const double& v) override { return (v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0)); }
		};
		EtCbrt etCbrt_;
		EtNthRoot etNthRoot_;
		EtLn etLn_;
		EtSign etSign_;
		exprtk::symbol_table<double> etSym_;
		exprtk::expression<double> etExpr_;
#endif
		FallbackExpr fb_;
		Engine active_ = Engine::Builtin;
		std::string expr_;
		double vx_ = 0.0, vy_ = 0.0, vz_ = 0.0, vt_ = 0.0;
		double vr_ = 0.0, vtheta_ = 0.0, vphi_ = 0.0, vrho_ = 0.0;
	};

	// --------------------------------------------------------------------------------------------
	// High-Accuracy 8-Point Composite Gauss-Legendre Quadrature + Complex Expression & Root Tools
	// --------------------------------------------------------------------------------------------
	template <typename Fn>
	inline double gaussLegendreIntegrate(Fn&& fn, double a, double b, int panels = 64) {
		if (!(b > a)) return (b < a) ? -gaussLegendreIntegrate(fn, b, a, panels) : 0.0;
		static constexpr double kNodes[8] = {
			-0.96028985649753623, -0.79666647741362674, -0.52553240991632899, -0.18343464249564980,
			 0.18343464249564980,  0.52553240991632899,  0.79666647741362674,  0.96028985649753623
		};
		static constexpr double kWeights[8] = {
			0.10122853629037626, 0.22238103445337447, 0.31370664587788729, 0.36268378337836198,
			0.36268378337836198, 0.31370664587788729, 0.22238103445337447, 0.10122853629037626
		};
		const int P = (std::max)(1, panels);
		const double h = (b - a) / P;
		double sum = 0.0;
		for (int p = 0; p < P; ++p) {
			const double x0 = a + p * h;
			const double mid = x0 + 0.5 * h;
			const double half = 0.5 * h;
			double ps = 0.0;
			for (int k = 0; k < 8; ++k) {
				const double val = fn(mid + half * kNodes[k]);
				if (!std::isfinite(val)) return std::numeric_limits<double>::quiet_NaN();
				ps += kWeights[k] * val;
			}
			sum += half * ps;
		}
		return sum;
	}

	class ComplexExpr {
	public:
		bool compile(const std::string& expr, std::string& err) {
			src_ = expr;
			err.clear();
			eval(std::complex<double>(1.0, 0.5), &err);
			return err.empty();
		}
		std::complex<double> eval(std::complex<double> z, std::string* err = nullptr) const {
			z_ = z;
			pos_ = 0;
			std::string localErr;
			err_ = err ? err : &localErr;
			const std::complex<double> v = parseExpr();
			skipWs();
			if (pos_ < src_.size() && err_->empty()) *err_ = "Unexpected trailing token";
			return v;
		}
	private:
		void skipWs() const {
			while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) ++pos_;
		}
		bool match(char c) const {
			skipWs();
			if (pos_ < src_.size() && src_[pos_] == c) { ++pos_; return true; }
			return false;
		}
		std::complex<double> parseExpr() const {
			auto v = parseTerm();
			for (;;) {
				if (match('+')) v += parseTerm();
				else if (match('-')) v -= parseTerm();
				else break;
			}
			return v;
		}
		std::complex<double> parseTerm() const {
			auto v = parsePow();
			for (;;) {
				if (match('*')) v *= parsePow();
				else if (match('/')) {
					const auto d = parsePow();
					v = (std::abs(d) > 1e-15) ? (v / d) : std::complex<double>(std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN());
				} else break;
			}
			return v;
		}
		std::complex<double> parsePow() const {
			auto base = parseUnary();
			if (match('^')) return std::pow(base, parsePow());
			return base;
		}
		std::complex<double> parseUnary() const {
			if (match('-')) return -parseUnary();
			if (match('+')) return parseUnary();
			return parsePrimary();
		}
		std::complex<double> parsePrimary() const {
			skipWs();
			if (match('(')) {
				const auto v = parseExpr();
				if (!match(')') && err_->empty()) *err_ = "Missing ')'";
				return v;
			}
			if (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.')) {
				const char* start = src_.c_str() + pos_;
				char* end = nullptr;
				const double v = std::strtod(start, &end);
				pos_ = static_cast<size_t>(end - src_.c_str());
				skipWs();
				if (pos_ < src_.size() && (src_[pos_] == 'i' || src_[pos_] == 'I' || src_[pos_] == 'j' || src_[pos_] == 'J')) {
					if (pos_ + 1 >= src_.size() || !std::isalpha(static_cast<unsigned char>(src_[pos_ + 1]))) {
						++pos_;
						return { 0.0, v };
					}
				}
				return { v, 0.0 };
			}
			if (pos_ < src_.size() && (std::isalpha(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) {
				const size_t st = pos_;
				while (pos_ < src_.size() && (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) ++pos_;
				const std::string id = lowerStr(src_.substr(st, pos_ - st));
				if (match('(')) {
					std::vector<std::complex<double>> args;
					args.push_back(parseExpr());
					while (match(',')) args.push_back(parseExpr());
					if (!match(')') && err_->empty()) *err_ = "Missing ')' after complex function";
					const auto a = args[0];
					const auto b = args.size() > 1 ? args[1] : std::complex<double>(0.0, 0.0);
					if (id == "sin") return std::sin(a);
					if (id == "cos") return std::cos(a);
					if (id == "tan") return std::tan(a);
					if (id == "asin") return std::asin(a);
					if (id == "acos") return std::acos(a);
					if (id == "atan") return std::atan(a);
					if (id == "sinh") return std::sinh(a);
					if (id == "cosh") return std::cosh(a);
					if (id == "tanh") return std::tanh(a);
					if (id == "exp") return std::exp(a);
					if (id == "log" || id == "ln") return std::log(a);
					if (id == "log10") return std::log10(a);
					if (id == "sqrt") return std::sqrt(a);
					if (id == "cbrt" || id == "crt") return std::pow(a, 1.0 / 3.0);
					if (id == "nthroot" || id == "root") {
						const double n = std::abs(b.real()) > 1e-15 ? b.real() : 1.0;
						return std::pow(a, 1.0 / n);
					}
					if (id == "pow") return std::pow(a, b);
					if (id == "abs" || id == "mag" || id == "norm") return { std::abs(a), 0.0 };
					if (id == "arg" || id == "angle") return { std::arg(a), 0.0 };
					if (id == "conj") return std::conj(a);
					if (id == "re" || id == "real") return { a.real(), 0.0 };
					if (id == "im" || id == "imag") return { a.imag(), 0.0 };
					if (err_->empty()) *err_ = "Unknown complex function: " + id;
					return {};
				}
				if (id == "z") return z_;
				if (id == "x") return { z_.real(), 0.0 };
				if (id == "y") return { z_.imag(), 0.0 };
				if (id == "i" || id == "j") return { 0.0, 1.0 };
				if (id == "pi") return { kPi, 0.0 };
				if (id == "e") return { 2.71828182845904523536, 0.0 };
				if (err_->empty()) *err_ = "Unknown complex identifier: " + id;
				return {};
			}
			if (err_->empty()) *err_ = "Syntax error in complex expression";
			return {};
		}
		std::string src_;
		mutable size_t pos_ = 0;
		mutable std::complex<double> z_{ 0.0, 0.0 };
		mutable std::string* err_ = nullptr;
	};

	inline bool parseComplexText(const std::string& raw, std::complex<double>& out) {
		std::string s = trim(raw);
		if (s.empty()) return false;
		const size_t atPos = s.find('@');
		if (atPos != std::string::npos) {
			double r = 0.0, deg = 0.0;
			if (wxString::FromUTF8(trim(s.substr(0, atPos))).ToCDouble(&r)
				&& wxString::FromUTF8(trim(s.substr(atPos + 1))).ToCDouble(&deg)) {
				const double rad = deg * (kPi / 180.0);
				out = std::polar(r, rad);
				return true;
			}
		}
		const size_t commaPos = s.find(',');
		if (commaPos != std::string::npos) {
			double re = 0.0, im = 0.0;
			if (wxString::FromUTF8(trim(s.substr(0, commaPos))).ToCDouble(&re)
				&& wxString::FromUTF8(trim(s.substr(commaPos + 1))).ToCDouble(&im)) {
				out = { re, im };
				return true;
			}
		}
		ComplexExpr ce;
		std::string err;
		if (!ce.compile(s, err)) return false;
		out = ce.eval({ 0.0, 0.0 }, &err);
		return err.empty() && std::isfinite(out.real()) && std::isfinite(out.imag());
	}

	inline std::string fmtRealClean(double v, int prec = 6) {
		if (!std::isfinite(v)) return "nan";
		if (std::abs(v) < 1e-11) v = 0.0;
		std::ostringstream ss;
		ss << std::fixed << std::setprecision(prec) << v;
		std::string s = ss.str();
		if (s.find('.') != std::string::npos) {
			while (!s.empty() && s.back() == '0') s.pop_back();
			if (!s.empty() && s.back() == '.') s.pop_back();
		}
		if (s == "-0") s = "0";
		return s;
	}

	inline std::string formatComplexRect(std::complex<double> z, int prec = 5) {
		const double re = std::abs(z.real()) < 1e-10 ? 0.0 : z.real();
		const double im = std::abs(z.imag()) < 1e-10 ? 0.0 : z.imag();
		if (im == 0.0) return fmtRealClean(re, prec);
		if (re == 0.0) return fmtRealClean(im, prec) + "i";
		return fmtRealClean(re, prec) + (im >= 0.0 ? " + " : " - ") + fmtRealClean(std::abs(im), prec) + "i";
	}

	inline std::string formatComplexTrig(std::complex<double> z, int prec = 5) {
		const double r = std::abs(z);
		if (r < 1e-12) return "0 * (cos(0) + i*sin(0))";
		const double th = std::arg(z);
		const double deg = th * 180.0 / kPi;
		return fmtRealClean(r, prec) + " * (cos(" + fmtRealClean(th, 4) + ") + i*sin(" + fmtRealClean(th, 4) + ")) [" + fmtRealClean(deg, 2) + " deg]";
	}

	inline std::string formatComplexExp(std::complex<double> z, int prec = 5) {
		const double r = std::abs(z);
		if (r < 1e-12) return "0";
		const double th = std::arg(z);
		return fmtRealClean(r, prec) + " * exp(" + fmtRealClean(th, 4) + "i)";
	}

	inline std::vector<std::complex<double>> solvePolynomialDurandKerner(std::vector<std::complex<double>> coeffsDesc) {
		size_t firstNz = 0;
		while (firstNz < coeffsDesc.size() && std::abs(coeffsDesc[firstNz]) < 1e-14) ++firstNz;
		if (firstNz > 0) coeffsDesc.erase(coeffsDesc.begin(), coeffsDesc.begin() + static_cast<std::vector<std::complex<double>>::difference_type>(firstNz));
		if (coeffsDesc.size() < 2) return {};

		const auto lead = coeffsDesc[0];
		for (auto& c : coeffsDesc) c /= lead;
		const size_t n = coeffsDesc.size() - 1;

		auto evalPoly = [&](std::complex<double> z) {
			std::complex<double> acc = coeffsDesc[0];
			for (size_t i = 1; i < coeffsDesc.size(); ++i) acc = acc * z + coeffsDesc[i];
			return acc;
		};

		double maxRatio = 1.0;
		for (size_t i = 1; i < coeffsDesc.size(); ++i) {
			maxRatio = (std::max)(maxRatio, std::pow(std::abs(coeffsDesc[i]) + 1.0, 1.0 / static_cast<double>(i)));
		}
		const double rad0 = (std::min)(50.0, 0.5 + 0.5 * maxRatio);
		std::vector<std::complex<double>> roots(n);
		for (size_t k = 0; k < n; ++k) {
			const double ang = kTwoPi * static_cast<double>(k) / static_cast<double>(n) + 0.37123;
			roots[k] = std::polar(rad0, ang);
		}
		for (int iter = 0; iter < 450; ++iter) {
			double maxStep = 0.0;
			for (size_t k = 0; k < n; ++k) {
				std::complex<double> denom(1.0, 0.0);
				for (size_t j = 0; j < n; ++j) {
					if (j != k) {
						auto diff = roots[k] - roots[j];
						if (std::abs(diff) < 1e-14) diff = { 1e-12, 1e-12 };
						denom *= diff;
					}
				}
				const auto step = evalPoly(roots[k]) / denom;
				roots[k] -= step;
				maxStep = (std::max)(maxStep, std::abs(step));
			}
			if (maxStep < 1e-13) break;
		}
		return roots;
	}

	// --------------------------------------------------------------------------------------------
	// Math Function Catalog (shared by the Add Math Function builder dialog)
	// --------------------------------------------------------------------------------------------
	struct MathFuncParamSpec {
		const char* name = "";
		const char* defaultVal = "x";
		const char* hint = "";
		bool mandatory = true;
	};

	struct MathFuncSpec {
		const char* name = "";
		const char* category = "";
		const char* signature = "";
		const char* description = "";
		std::vector<MathFuncParamSpec> params;
	};

	inline const std::vector<MathFuncSpec>& mathFunctionCatalog() {
		static const std::vector<MathFuncSpec> kCatalog = {
			{ "sqrt", "Roots & Powers", "sqrt(val)",
			  "Square root sqrt(val) for val >= 0.",
			  { { "val", "x^2 + y^2", "Radicand expression (val >= 0)", true } } },
			{ "cbrt", "Roots & Powers", "cbrt(val)",
			  "Cube root val^(1/3); supports negative values (alias: crt).",
			  { { "val", "x^3 + y^3", "Value or expression to take the cube root of", true } } },
			{ "nthroot", "Roots & Powers", "nthroot(val, root)",
			  "General n-th root of val; supports negative val for odd integer roots.",
			  { { "val", "x^3 + y^3", "Base / radicand expression", true },
			    { "root", "3", "Root degree n (e.g. 3 for cube root, 4 for 4th root)", true } } },
			{ "pow", "Roots & Powers", "pow(base, exp)",
			  "Raises base to exponent exp (same as base^exp).",
			  { { "base", "x", "Base expression", true },
			    { "exp", "2", "Exponent expression (e.g. 2 or 1/3)", true } } },
			{ "exp", "Roots & Powers", "exp(x)",
			  "Natural exponential e^x.",
			  { { "x", "-0.15*(x^2+y^2)", "Exponent expression", true } } },
			{ "ln", "Logarithms", "ln(x)",
			  "Natural logarithm base e (x > 0).",
			  { { "x", "abs(x) + 1", "Positive argument (x > 0)", true } } },
			{ "log", "Logarithms", "log(x)",
			  "Natural logarithm base e (same as ln(x), x > 0).",
			  { { "x", "abs(x) + 1", "Positive argument (x > 0)", true } } },
			{ "log10", "Logarithms", "log10(x)",
			  "Common logarithm base 10 (x > 0).",
			  { { "x", "abs(x) + 1", "Positive argument (x > 0)", true } } },
			{ "log2", "Logarithms", "log2(x)",
			  "Binary logarithm base 2 (x > 0).",
			  { { "x", "abs(x) + 1", "Positive argument (x > 0)", true } } },
			{ "sin", "Trigonometry", "sin(x)",
			  "Sine of angle x in radians.",
			  { { "x", "x", "Angle in radians", true } } },
			{ "cos", "Trigonometry", "cos(x)",
			  "Cosine of angle x in radians.",
			  { { "x", "y", "Angle in radians", true } } },
			{ "tan", "Trigonometry", "tan(x)",
			  "Tangent of angle x in radians.",
			  { { "x", "x", "Angle in radians", true } } },
			{ "asin", "Trigonometry", "asin(x)",
			  "Inverse sine in radians, domain [-1, 1].",
			  { { "x", "x/6", "Value in [-1, 1]", true } } },
			{ "acos", "Trigonometry", "acos(x)",
			  "Inverse cosine in radians, domain [-1, 1].",
			  { { "x", "x/6", "Value in [-1, 1]", true } } },
			{ "atan", "Trigonometry", "atan(x)",
			  "Inverse tangent in radians (-pi/2 .. pi/2).",
			  { { "x", "x", "Input expression", true } } },
			{ "atan2", "Trigonometry", "atan2(y, x)",
			  "Four-quadrant inverse tangent of y/x in [-pi, pi].",
			  { { "y", "y", "Y coordinate expression", true },
			    { "x", "x", "X coordinate expression", true } } },
			{ "sinh", "Hyperbolic", "sinh(x)",
			  "Hyperbolic sine (e^x - e^-x) / 2.",
			  { { "x", "0.3*x", "Input expression", true } } },
			{ "cosh", "Hyperbolic", "cosh(x)",
			  "Hyperbolic cosine (e^x + e^-x) / 2.",
			  { { "x", "0.3*x", "Input expression", true } } },
			{ "tanh", "Hyperbolic", "tanh(x)",
			  "Hyperbolic tangent, smoothly bounded in (-1, 1).",
			  { { "x", "x", "Input expression", true } } },
			{ "asinh", "Hyperbolic", "asinh(x)",
			  "Inverse hyperbolic sine.",
			  { { "x", "x", "Input expression", true } } },
			{ "acosh", "Hyperbolic", "acosh(x)",
			  "Inverse hyperbolic cosine (x >= 1).",
			  { { "x", "abs(x) + 1", "Input >= 1", true } } },
			{ "atanh", "Hyperbolic", "atanh(x)",
			  "Inverse hyperbolic tangent (|x| < 1).",
			  { { "x", "0.5*tanh(x)", "Input in (-1, 1)", true } } },
			{ "abs", "Rounding & Bounds", "abs(x)",
			  "Absolute value |x|.",
			  { { "x", "x", "Input expression", true } } },
			{ "sign", "Rounding & Bounds", "sign(x)",
			  "Signum function: -1 for x < 0, 0 for x = 0, +1 for x > 0.",
			  { { "x", "x", "Input expression", true } } },
			{ "floor", "Rounding & Bounds", "floor(x)",
			  "Greatest integer <= x (step function).",
			  { { "x", "x", "Input expression", true } } },
			{ "ceil", "Rounding & Bounds", "ceil(x)",
			  "Smallest integer >= x.",
			  { { "x", "x", "Input expression", true } } },
			{ "round", "Rounding & Bounds", "round(x)",
			  "Nearest integer to x.",
			  { { "x", "x", "Input expression", true } } },
			{ "min", "Rounding & Bounds", "min(a, b)",
			  "Minimum of expressions a and b.",
			  { { "a", "x", "First expression", true },
			    { "b", "y", "Second expression", true } } },
			{ "max", "Rounding & Bounds", "max(a, b)",
			  "Maximum of expressions a and b.",
			  { { "a", "x", "First expression", true },
			    { "b", "y", "Second expression", true } } },
			{ "hypot", "Rounding & Bounds", "hypot(a, b)",
			  "Euclidean distance sqrt(a^2 + b^2).",
			  { { "a", "x", "First component", true },
			    { "b", "y", "Second component", true } } },
			{ "clamp", "Rounding & Bounds", "clamp(val, lo, hi)",
			  "Clamps val into the closed interval [lo, hi].",
			  { { "val", "x + y", "Value to clamp", true },
			    { "lo", "-2", "Lower bound", true },
			    { "hi", "2", "Upper bound", true } } }
		};
		return kCatalog;
	}

	// --------------------------------------------------------------------------------------------
	// Pure-wx Interactive 3D Canvas (Multi-layer Surfaces, Curves, Vectors, Pins, Alpha, Ops)
	// Drag to orbit Yaw/Pitch, Mouse wheel to zoom, Double-click to reset view, Right-click for menu.
	// --------------------------------------------------------------------------------------------
	struct Vec3 { double x = 0, y = 0, z = 0; };

	struct VectorArrow3D {
		Vec3 pos;
		Vec3 dir;
		wxColour color;
	};

	struct CurvePoint3D {
		Vec3 pt;
	};

	class Math3DCanvas : public wxPanel {
	public:
		enum class ShadeMode { ShadedEdges = 0, SmoothSolid, Wireframe };
		enum class AutoRotMode { Off = 0, YawOnly, PitchOnly, TwoAxis };
		enum class LayerKind { Surface = 0, Curve, Vectors };
		enum class CoordGridMode { Cartesian = 0, Cylindrical, Spherical };

		struct SurfaceLayer {
			wxString label;
			double domMinX = 0.0, domMaxX = 0.0;
			std::vector<double> gx, gy, gz, gcol;
			bool parametric = false;
			size_t nx = 0, ny = 0;
			std::vector<double> px, py, pz;
			bool visible = true;
			int palette = 0;
			bool useCustomColor = false;
			wxColour customColor;
			int transparencyPct = 0; // 0 = solid opaque, 100 = fully transparent
		};

		struct CurveLayer {
			wxString label;
			std::vector<Vec3> pts;
			bool visible = true;
			wxColour color;
			int width = 2;
			int transparencyPct = 0;
		};

		struct VectorLayer {
			wxString label;
			std::vector<VectorArrow3D> arrows;
			double arrowScale = 1.0;
			bool visible = true;
			wxColour color;
			int transparencyPct = 0;
		};

		struct PinPoint3D {
			wxString name;
			Vec3 pos;
			wxColour color;
			bool visible = true;
		};

		struct LayerInfo {
			LayerKind kind = LayerKind::Surface;
			size_t subIndex = 0;
			wxString tag;
			wxString label;
			wxColour color;
			bool visible = true;
			int transparencyPct = 0;
		};

		std::function<void()> onSceneChanged;
		std::function<void()> onToggleDetachRequested;
		std::function<void(const wxString&)> onStatusMessage;

		void setUseOpenCv(bool on) { useOpenCv_ = on; Refresh(false); }
		bool useOpenCv() const noexcept { return useOpenCv_; }

		explicit Math3DCanvas(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE | wxFULL_REPAINT_ON_RESIZE),
			  accent_(accent),
			  autoRotTimer_(this) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			Bind(wxEVT_PAINT, &Math3DCanvas::onPaint, this);
			Bind(wxEVT_SIZE, [this](wxSizeEvent& e) { Refresh(false); e.Skip(); });
			Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) {
				SetFocus();
				if (infoRect_.Contains(e.GetPosition())) {
					showHelpWindow();
					return;
				}
				dragging_ = true;
				lastMouse_ = e.GetPosition();
				if (!HasCapture()) CaptureMouse();
			});
			Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
				if (dragging_) {
					dragging_ = false;
					if (!panDragging_ && HasCapture()) ReleaseMouse();
				}
			});
			Bind(wxEVT_MIDDLE_DOWN, [this](wxMouseEvent& e) {
				SetFocus();
				panDragging_ = true;
				lastMouse_ = e.GetPosition();
				if (!HasCapture()) CaptureMouse();
			});
			Bind(wxEVT_MIDDLE_UP, [this](wxMouseEvent&) {
				if (panDragging_) {
					panDragging_ = false;
					if (!dragging_ && HasCapture()) ReleaseMouse();
				}
			});
			Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
				dragging_ = false;
				panDragging_ = false;
			});
			Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
				const bool leftActive = dragging_ && e.LeftIsDown();
				const bool midActive = panDragging_ && e.MiddleIsDown();
				if (!leftActive && !midActive) {
					SetCursor(infoRect_.Contains(e.GetPosition()) ? wxCursor(wxCURSOR_HAND) : wxNullCursor);
					return;
				}
				const wxPoint d = e.GetPosition() - lastMouse_;
				lastMouse_ = e.GetPosition();
				if (midActive || e.ControlDown()) {
					panX_ += d.x;
					panY_ += d.y;
				} else {
					yawDeg_ -= d.x * 0.6;
					pitchDeg_ = std::clamp(pitchDeg_ - d.y * 0.5, -89.0, 89.0);
				}
				Refresh(false);
			});
			Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
				const double factor = (e.GetWheelRotation() > 0) ? 1.12 : (1.0 / 1.12);
				const bool kx = !e.ControlDown() && !e.AltDown() && wxGetKeyState(static_cast<wxKeyCode>('X'));
				const bool ky = !e.ControlDown() && !e.AltDown() && wxGetKeyState(static_cast<wxKeyCode>('Y'));
				const bool kz = !e.ControlDown() && !e.AltDown() && wxGetKeyState(static_cast<wxKeyCode>('Z'));
				if (kx || ky || kz) {
					if (kx) zoomX_ = std::clamp(zoomX_ * factor, 0.15, 40.0);
					if (ky) zoomY_ = std::clamp(zoomY_ * factor, 0.15, 40.0);
					if (kz) zoomZ_ = std::clamp(zoomZ_ * factor, 0.15, 40.0);
					if (refreshAxisZoomFn_) refreshAxisZoomFn_();
				} else {
					const double oldZoom = zoom_;
					zoom_ = std::clamp(zoom_ * factor, 0.20, 50.0);
					if (oldZoom > 0.0) {
						const double ratio = zoom_ / oldZoom;
						panX_ *= ratio;
						panY_ *= ratio;
					}
				}
				Refresh(false);
			});
			Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent& e) {
				if (infoRect_.Contains(e.GetPosition())) return;
				setCamera(38.0, 28.0, 1.0, true);
			});
			Bind(wxEVT_CONTEXT_MENU, &Math3DCanvas::onContextMenu, this);
			Bind(wxEVT_TIMER, [this](wxTimerEvent&) { onAutoRotateTick(); }, autoRotTimer_.GetId());
			Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == this) {
					autoRotTimer_.Stop();
					closeToolDialogs();
				}
				e.Skip();
			});
		}

		void setDetachedState(bool detached) { detached_ = detached; Refresh(false); }
		bool isDetached() const noexcept { return detached_; }

		void setCamera(double yaw, double pitch, double zoom = -1.0, bool resetPanAndAxis = false) {
			yawDeg_ = yaw; pitchDeg_ = pitch;
			if (zoom > 0.0) zoom_ = zoom;
			if (resetPanAndAxis) {
				panX_ = 0.0;
				panY_ = 0.0;
				zoomX_ = 1.0;
				zoomY_ = 1.0;
				zoomZ_ = 1.0;
				if (refreshAxisZoomFn_) refreshAxisZoomFn_();
			}
			Refresh(false);
		}
		void resetPan() {
			panX_ = 0.0;
			panY_ = 0.0;
			Refresh(false);
		}
		void resetAxisZoom() {
			zoomX_ = 1.0;
			zoomY_ = 1.0;
			zoomZ_ = 1.0;
			if (refreshAxisZoomFn_) refreshAxisZoomFn_();
			Refresh(false);
		}
		void setWireframe(bool wf) {
			shadeMode_ = wf ? ShadeMode::Wireframe : ShadeMode::ShadedEdges;
			Refresh(false);
		}
		void setShadeMode(ShadeMode m) { shadeMode_ = m; Refresh(false); }
		ShadeMode shadeMode() const noexcept { return shadeMode_; }

		void setShowLegend(bool show) { showLegend_ = show; Refresh(false); }
		bool showLegend() const noexcept { return showLegend_; }

		void setAxisLabels(std::string lx, std::string ly, std::string lz) {
			lx_ = std::move(lx); ly_ = std::move(ly); lz_ = std::move(lz);
		}
		void setCoordGridMode(CoordGridMode m) { coordGridMode_ = m; Refresh(false); }
		CoordGridMode coordGridMode() const noexcept { return coordGridMode_; }
		void setTitle(wxString t) { title_ = std::move(t); Refresh(false); }

		void setAutoRotate(AutoRotMode mode, double yawDegPerSec = 36.0, double pitchDegPerSec = 14.0) {
			autoRotMode_ = mode;
			autoYawSpeed_ = yawDegPerSec;
			autoPitchSpeed_ = pitchDegPerSec;
			if (mode == AutoRotMode::Off) {
				autoRotTimer_.Stop();
			} else {
				if (autoPitchDir_ == 0) autoPitchDir_ = 1;
				autoRotTimer_.Start(33);
			}
			Refresh(false);
		}
		void stopAutoRotate() { setAutoRotate(AutoRotMode::Off, autoYawSpeed_, autoPitchSpeed_); }
		AutoRotMode autoRotateMode() const noexcept { return autoRotMode_; }

		bool hasMatchingSurface(const wxString& label, double domMinX, double domMaxX, size_t* outIndex = nullptr) const {
			for (size_t i = 0; i < layers_.size(); ++i) {
				if (layers_[i].label == label
					&& std::abs(layers_[i].domMinX - domMinX) < 1e-9
					&& std::abs(layers_[i].domMaxX - domMaxX) < 1e-9) {
					if (outIndex) *outIndex = i;
					return true;
				}
			}
			return false;
		}

		void setSurface(std::vector<double> gridX, std::vector<double> gridY, std::vector<double> gridZ,
			std::vector<double> colorMetric = {}, wxString label = "Surface 1", const wxColour& baseColor = wxNullColour,
			double domMinX = 0.0, double domMaxX = 0.0) {
			clearGraphLayers();
			nextPalette_ = 0;
			addSurfaceInternal(std::move(gridX), std::move(gridY), std::move(gridZ),
				std::move(label), std::move(colorMetric), baseColor, domMinX, domMaxX);
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		size_t addSurface(std::vector<double> gridX, std::vector<double> gridY, std::vector<double> gridZ,
			wxString label, std::vector<double> colorMetric = {}, const wxColour& baseColor = wxNullColour,
			double domMinX = 0.0, double domMaxX = 0.0) {
			const size_t idx = addSurfaceInternal(std::move(gridX), std::move(gridY), std::move(gridZ),
				std::move(label), std::move(colorMetric), baseColor, domMinX, domMaxX);
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return idx;
		}

		void setParametricSurface(size_t nx, size_t ny,
			std::vector<double> px, std::vector<double> py, std::vector<double> pz,
			std::vector<double> colorMetric = {}, wxString label = "Parametric Surface",
			const wxColour& baseColor = wxNullColour, double domMinX = 0.0, double domMaxX = 0.0) {
			clearGraphLayers();
			nextPalette_ = 0;
			addParametricSurfaceInternal(nx, ny, std::move(px), std::move(py), std::move(pz),
				std::move(label), std::move(colorMetric), baseColor, domMinX, domMaxX);
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		size_t addParametricSurface(size_t nx, size_t ny,
			std::vector<double> px, std::vector<double> py, std::vector<double> pz,
			wxString label, std::vector<double> colorMetric = {},
			const wxColour& baseColor = wxNullColour, double domMinX = 0.0, double domMaxX = 0.0) {
			const size_t idx = addParametricSurfaceInternal(nx, ny, std::move(px), std::move(py), std::move(pz),
				std::move(label), std::move(colorMetric), baseColor, domMinX, domMaxX);
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return idx;
		}

		void setVectors(std::vector<VectorArrow3D> arrows, double scale = 1.0, wxString label = "Vector Field") {
			clearGraphLayers();
			nextPalette_ = 0;
			addVectors(std::move(arrows), scale, std::move(label), accent_);
		}

		void setSurfaceAndVectors(std::vector<double> gridX, std::vector<double> gridY, std::vector<double> gridZ,
			std::vector<VectorArrow3D> arrows, double arrowScale = 1.0, wxString label = "Magnitude Plane",
			const wxColour& baseColor = wxNullColour) {
			clearGraphLayers();
			nextPalette_ = 0;
			addSurfaceInternal(std::move(gridX), std::move(gridY), std::move(gridZ),
				label, {}, baseColor);
			addVectorsInternal(std::move(arrows), arrowScale, label + " Vectors",
				baseColor.IsOk() ? baseColor : accent_);
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		size_t addVectors(std::vector<VectorArrow3D> arrows, double arrowScale = 1.0,
			wxString label = "Vector Field", const wxColour& baseColor = wxNullColour) {
			const size_t idx = addVectorsInternal(std::move(arrows), arrowScale, std::move(label),
				baseColor.IsOk() ? baseColor : nextColorSuggestion());
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return idx;
		}

		void setCurve(std::vector<Vec3> pts, wxString label = "3D Curve", const wxColour& baseColor = wxNullColour, int width = 2) {
			clearGraphLayers();
			nextPalette_ = 0;
			addCurve(std::move(pts), std::move(label), baseColor.IsOk() ? baseColor : accent_, width);
		}

		size_t addCurve(std::vector<Vec3> pts, wxString label = "3D Curve",
			const wxColour& baseColor = wxNullColour, int width = 2) {
			CurveLayer cl;
			cl.label = label.empty() ? wxString::Format("Curve %zu", curves_.size() + 1) : std::move(label);
			cl.pts = std::move(pts);
			cl.visible = true;
			cl.color = baseColor.IsOk() ? baseColor : nextColorSuggestion();
			cl.width = width;
			const size_t idx = curves_.size();
			curves_.push_back(std::move(cl));
			++nextPalette_;
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return idx;
		}

		void clearSurfaces() {
			clearGraphLayers();
			nextPalette_ = 0;
			title_.clear();
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		void setLayerVisible(size_t flatIdx, bool visible) {
			setAnyLayerVisible(flatIdx, visible);
		}

		void setAllLayersVisible(bool visible) {
			for (auto& l : layers_) l.visible = visible;
			for (auto& c : curves_) c.visible = visible;
			for (auto& v : vectorLayers_) v.visible = visible;
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		void setSurfaceColor(size_t idx, const wxColour& col) {
			if (idx >= layers_.size() || !col.IsOk()) return;
			layers_[idx].useCustomColor = true;
			layers_[idx].customColor = col;
			Refresh(false);
			notifyChanged();
		}

		bool setAnyLayerVisible(size_t flatIdx, bool visible) {
			auto items = allLayers();
			if (flatIdx >= items.size()) return false;
			const auto& it = items[flatIdx];
			if (it.kind == LayerKind::Surface) layers_[it.subIndex].visible = visible;
			else if (it.kind == LayerKind::Curve) curves_[it.subIndex].visible = visible;
			else vectorLayers_[it.subIndex].visible = visible;
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return true;
		}

		bool setAnyLayerColor(size_t flatIdx, const wxColour& col) {
			if (!col.IsOk()) return false;
			auto items = allLayers();
			if (flatIdx >= items.size()) return false;
			const auto& it = items[flatIdx];
			if (it.kind == LayerKind::Surface) {
				layers_[it.subIndex].useCustomColor = true;
				layers_[it.subIndex].customColor = col;
			} else if (it.kind == LayerKind::Curve) {
				curves_[it.subIndex].color = col;
			} else {
				vectorLayers_[it.subIndex].color = col;
				for (auto& a : vectorLayers_[it.subIndex].arrows) a.color = col;
			}
			Refresh(false);
			notifyChanged();
			return true;
		}

		bool setAnyLayerTransparency(size_t flatIdx, int pct) {
			pct = std::clamp(pct, 0, 100);
			auto items = allLayers();
			if (flatIdx >= items.size()) return false;
			const auto& it = items[flatIdx];
			if (it.kind == LayerKind::Surface) layers_[it.subIndex].transparencyPct = pct;
			else if (it.kind == LayerKind::Curve) curves_[it.subIndex].transparencyPct = pct;
			else vectorLayers_[it.subIndex].transparencyPct = pct;
			Refresh(false);
			notifyChanged();
			return true;
		}

		bool removeLayer(size_t flatIdx) {
			auto items = allLayers();
			if (flatIdx >= items.size()) return false;
			const auto& it = items[flatIdx];
			if (it.kind == LayerKind::Surface) {
				layers_.erase(layers_.begin() + static_cast<std::ptrdiff_t>(it.subIndex));
			} else if (it.kind == LayerKind::Curve) {
				curves_.erase(curves_.begin() + static_cast<std::ptrdiff_t>(it.subIndex));
			} else {
				vectorLayers_.erase(vectorLayers_.begin() + static_cast<std::ptrdiff_t>(it.subIndex));
			}
			recomputeBounds();
			Refresh(false);
			notifyChanged();
			return true;
		}

		std::vector<LayerInfo> allLayers() const {
			std::vector<LayerInfo> out;
			out.reserve(layers_.size() + curves_.size() + vectorLayers_.size());
			for (size_t i = 0; i < layers_.size(); ++i) {
				out.push_back({ LayerKind::Surface, i, "Surf", layers_[i].label,
					layerEffectiveColor(i), layers_[i].visible, layers_[i].transparencyPct });
			}
			for (size_t i = 0; i < curves_.size(); ++i) {
				out.push_back({ LayerKind::Curve, i, "Curve", curves_[i].label,
					curves_[i].color, curves_[i].visible, curves_[i].transparencyPct });
			}
			for (size_t i = 0; i < vectorLayers_.size(); ++i) {
				out.push_back({ LayerKind::Vectors, i, "Vec", vectorLayers_[i].label,
					vectorLayers_[i].color, vectorLayers_[i].visible, vectorLayers_[i].transparencyPct });
			}
			return out;
		}

		wxColour layerEffectiveColor(size_t idx) const {
			if (idx >= layers_.size()) return palettePreviewColor(0);
			const auto& l = layers_[idx];
			return l.useCustomColor ? l.customColor : palettePreviewColor(l.palette);
		}

		const std::vector<SurfaceLayer>& layers() const noexcept { return layers_; }
		const std::vector<CurveLayer>& curves() const noexcept { return curves_; }
		const std::vector<VectorLayer>& vectorLayers() const noexcept { return vectorLayers_; }
		const std::vector<PinPoint3D>& pins() const noexcept { return pins_; }

		wxColour nextColorSuggestion() const { return palettePreviewColor(nextPalette_); }

		// Pin points management
		wxString nextPinDefaultName() const {
			int maxN = 0;
			for (const auto& p : pins_) {
				const std::string s = trim(p.name.ToStdString());
				if (s.size() >= 2 && (s[0] == 'P' || s[0] == 'p')) {
					bool allDigits = true;
					for (size_t i = 1; i < s.size(); ++i) {
						if (!std::isdigit(static_cast<unsigned char>(s[i]))) { allDigits = false; break; }
					}
					if (allDigits) {
						try { maxN = (std::max)(maxN, std::stoi(s.substr(1))); } catch (...) {}
					}
				}
			}
			return wxString::Format("P%d", maxN + 1);
		}

		void addOrUpdatePin(const wxString& rawName, Vec3 pos, const wxColour& col) {
			wxString nm = wxString::FromUTF8(trim(rawName.ToStdString()));
			if (nm.empty()) nm = nextPinDefaultName();
			const wxColour c = col.IsOk() ? col : wxColour(239, 68, 68);
			for (auto& p : pins_) {
				if (p.name.CmpNoCase(nm) == 0) {
					p.name = nm;
					p.pos = pos;
					p.color = c;
					p.visible = true;
					recomputeBounds();
					Refresh(false);
					notifyChanged();
					return;
				}
			}
			pins_.push_back({ nm, pos, c, true });
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		bool removePinByName(const wxString& name) {
			const wxString target = wxString::FromUTF8(trim(name.ToStdString()));
			for (size_t i = 0; i < pins_.size(); ++i) {
				if (pins_[i].name.CmpNoCase(target) == 0) {
					pins_.erase(pins_.begin() + static_cast<std::ptrdiff_t>(i));
					recomputeBounds();
					Refresh(false);
					notifyChanged();
					return true;
				}
			}
			return false;
		}

		void clearPins() {
			if (pins_.empty()) return;
			pins_.clear();
			recomputeBounds();
			Refresh(false);
			notifyChanged();
		}

		bool sampleFirstVisibleSurfaceZ(double x, double y, double& outZ) const {
			for (const auto& l : layers_) {
				if (l.visible && evalLayerBilinear(l, x, y, outZ)) return true;
			}
			for (const auto& l : layers_) {
				if (evalLayerBilinear(l, x, y, outZ)) return true;
			}
			return false;
		}

		static wxColour palettePreviewColor(int palette) {
			switch (((palette % 7) + 7) % 7) {
			case 0: return wxColour(32, 168, 148);   // Viridis Teal
			case 1: return wxColour(217, 59, 107);   // Plasma Magenta
			case 2: return wxColour(33, 150, 243);   // Ocean Azure
			case 3: return wxColour(16, 185, 129);   // Emerald Green
			case 4: return wxColour(245, 158, 11);   // Amber Gold
			case 5: return wxColour(139, 92, 246);   // Royal Violet
			default: return wxColour(239, 68, 68);   // Crimson Red
			}
		}

		// Public non-blocking (modeless) tool windows (also callable from toolbars)
		void showAddPinDialog() {
			if (addPinDlg_) { addPinDlg_->Raise(); return; }
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "Add 3D Pin Point", wxDefaultPosition, wxDefaultSize,
				wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			bindModelessLifecycle(dlg, addPinDlg_);

			auto* top = new wxBoxSizer(wxVERTICAL);
			auto* fg = new wxFlexGridSizer(2, 6, 8);
			fg->AddGrowableCol(1, 1);

			auto* nameCtrl = new wxTextCtrl(dlg, wxID_ANY, nextPinDefaultName());
			auto* xCtrl = new wxTextCtrl(dlg, wxID_ANY, "0.0");
			auto* yCtrl = new wxTextCtrl(dlg, wxID_ANY, "0.0");
			auto* zCtrl = new wxTextCtrl(dlg, wxID_ANY, "0.0");
			double sz0 = 0.0;
			if (sampleFirstVisibleSurfaceZ(0.0, 0.0, sz0)) {
				zCtrl->SetValue(wxString::FromCDouble(sz0, 4));
			}
			auto* colCtrl = new wxColourPickerCtrl(dlg, wxID_ANY, wxColour(244, 63, 94));

			fg->Add(new wxStaticText(dlg, wxID_ANY, "Pin Name:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(nameCtrl, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "X:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(xCtrl, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Y:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(yCtrl, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Z:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* zRow = new wxBoxSizer(wxHORIZONTAL);
			auto* snapBtn = new wxButton(dlg, wxID_ANY, "Sample Z", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
			zRow->Add(zCtrl, 1, wxRIGHT, 4);
			zRow->Add(snapBtn, 0);
			fg->Add(zRow, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Color:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(colCtrl, 0, wxALIGN_LEFT);

			snapBtn->Enable(!layers_.empty());
			snapBtn->Bind(wxEVT_BUTTON, [this, dlg, xCtrl, yCtrl, zCtrl](wxCommandEvent&) {
				const double x = parseNum(xCtrl->GetValue(), 0.0);
				const double y = parseNum(yCtrl->GetValue(), 0.0);
				double z = 0.0;
				if (sampleFirstVisibleSurfaceZ(x, y, z)) {
					zCtrl->SetValue(wxString::FromCDouble(z, 5));
				} else {
					wxMessageBox("Point (X, Y) is outside active surface domain bounds.", "Sample Z", wxOK | wxICON_INFORMATION, dlg);
				}
			});

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* addBtn = new wxButton(dlg, wxID_ANY, "Add / Update Pin");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			addBtn->SetDefault();
			btnBar->AddStretchSpacer(1);
			btnBar->Add(addBtn, 0, wxRIGHT, 8);
			btnBar->Add(closeBtn, 0);

			addBtn->Bind(wxEVT_BUTTON, [this, nameCtrl, xCtrl, yCtrl, zCtrl, colCtrl](wxCommandEvent&) {
				addOrUpdatePin(
					nameCtrl->GetValue(),
					{ parseNum(xCtrl->GetValue(), 0.0), parseNum(yCtrl->GetValue(), 0.0), parseNum(zCtrl->GetValue(), 0.0) },
					colCtrl->GetColour());
				nameCtrl->SetValue(nextPinDefaultName());
			});
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			top->Add(fg, 1, wxEXPAND | wxALL, 12);
			top->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
			dlg->SetSizerAndFit(top);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void showRemovePinByNameDialog() {
			if (removePinDlg_) {
				if (refreshRemPinDlgFn_) refreshRemPinDlgFn_();
				removePinDlg_->Raise();
				return;
			}
			if (pins_.empty()) {
				wxMessageBox("No pins are currently placed.", "Remove Pin", wxOK | wxICON_INFORMATION, this);
				return;
			}
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "Remove Pin by Name", wxDefaultPosition, wxDefaultSize,
				wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			bindModelessLifecycle(dlg, removePinDlg_, &refreshRemPinDlgFn_);

			auto* top = new wxBoxSizer(wxVERTICAL);
			top->Add(new wxStaticText(dlg, wxID_ANY, "Enter pin name to remove (e.g. P1):"), 0, wxLEFT | wxRIGHT | wxTOP, 12);
			auto* hint = new wxStaticText(dlg, wxID_ANY, "");
			top->Add(hint, 0, wxLEFT | wxRIGHT | wxTOP, 12);
			auto* nameCtrl = new wxTextCtrl(dlg, wxID_ANY, pins_.back().name);
			top->Add(nameCtrl, 0, wxEXPAND | wxALL, 12);

			refreshRemPinDlgFn_ = [this, dlg, hint, nameCtrl]() {
				wxString namesList;
				for (size_t i = 0; i < pins_.size(); ++i) {
					if (i > 0) namesList += ", ";
					namesList += pins_[i].name;
				}
				hint->SetLabel(namesList.empty() ? "Current pins: (none)" : std::format("Current pins: {}", namesList.ToStdString()));
				if (!pins_.empty() && nameCtrl->GetValue().empty()) nameCtrl->SetValue(pins_.back().name);
				dlg->Layout();
			};
			refreshRemPinDlgFn_();

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* remBtn = new wxButton(dlg, wxID_ANY, "Remove Pin");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			remBtn->SetDefault();
			btnBar->AddStretchSpacer(1);
			btnBar->Add(remBtn, 0, wxRIGHT, 8);
			btnBar->Add(closeBtn, 0);

			remBtn->Bind(wxEVT_BUTTON, [this, dlg, nameCtrl](wxCommandEvent&) {
				if (!removePinByName(nameCtrl->GetValue())) {
					wxMessageBox("Pin '" + nameCtrl->GetValue() + "' was not found.", "Remove Pin", wxOK | wxICON_WARNING, dlg);
				} else if (!pins_.empty()) {
					nameCtrl->SetValue(pins_.back().name);
				} else {
					nameCtrl->Clear();
				}
			});
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			top->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
			dlg->SetSizerAndFit(top);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void showTransparencyDialog() {
			if (transparencyDlg_) {
				if (refreshTransDlgFn_) refreshTransDlgFn_();
				transparencyDlg_->Raise();
				return;
			}
			const auto items = allLayers();
			if (items.empty()) {
				wxMessageBox("No 3D graphs are currently loaded.", "Transparency", wxOK | wxICON_INFORMATION, this);
				return;
			}
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "3D Graph Transparency (0 = Solid, 100 = Invisible)",
				wxDefaultPosition, wxSize(470, 340), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			bindModelessLifecycle(dlg, transparencyDlg_, &refreshTransDlgFn_);

			auto* root = new wxBoxSizer(wxVERTICAL);
			auto* scroll = new wxScrolledWindow(dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
			scroll->SetScrollRate(0, 12);
			auto* rowsSizer = new wxBoxSizer(wxVERTICAL);
			scroll->SetSizer(rowsSizer);

			struct TransRow { wxSlider* slider = nullptr; wxStaticText* pctLbl = nullptr; };
			auto rows = std::make_shared<std::vector<TransRow>>();

			auto populateRows = [this, scroll, rowsSizer, rows]() {
				scroll->DestroyChildren();
				rowsSizer->Clear();
				rows->clear();
				const auto cur = allLayers();
				rows->reserve(cur.size());
				for (size_t i = 0; i < cur.size(); ++i) {
					auto* row = new wxBoxSizer(wxHORIZONTAL);
					auto* swatch = new wxPanel(scroll, wxID_ANY, wxDefaultPosition, wxSize(14, 14), wxBORDER_SIMPLE);
					swatch->SetBackgroundColour(cur[i].color);
					auto* nameLbl = new wxStaticText(scroll, wxID_ANY,
						wxString::Format("[%s] %s", cur[i].tag, cur[i].label),
						wxDefaultPosition, wxSize(175, -1), wxST_ELLIPSIZE_END);
					auto* slider = new wxSlider(scroll, wxID_ANY, cur[i].transparencyPct, 0, 100,
						wxDefaultPosition, wxSize(150, -1), wxSL_HORIZONTAL);
					auto* pctLbl = new wxStaticText(scroll, wxID_ANY,
						wxString::Format("%3d%%", cur[i].transparencyPct),
						wxDefaultPosition, wxSize(42, -1), wxALIGN_RIGHT);

					row->Add(swatch, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
					row->Add(nameLbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
					row->Add(slider, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
					row->Add(pctLbl, 0, wxALIGN_CENTER_VERTICAL);
					rowsSizer->Add(row, 0, wxEXPAND | wxALL, 6);

					rows->push_back({ slider, pctLbl });

					slider->Bind(wxEVT_SLIDER, [this, i, slider, pctLbl](wxCommandEvent&) {
						const int val = slider->GetValue();
						pctLbl->SetLabel(wxString::Format("%3d%%", val));
						setAnyLayerTransparency(i, val);
					});
				}
				rowsSizer->FitInside(scroll);
				scroll->Layout();
			};

			populateRows();

			refreshTransDlgFn_ = [this, rows, populateRows]() {
				const auto cur = allLayers();
				if (cur.size() != rows->size()) {
					populateRows();
					return;
				}
				for (size_t i = 0; i < cur.size(); ++i) {
					if ((*rows)[i].slider->GetValue() != cur[i].transparencyPct) {
						(*rows)[i].slider->SetValue(cur[i].transparencyPct);
						(*rows)[i].pctLbl->SetLabel(wxString::Format("%3d%%", cur[i].transparencyPct));
					}
				}
			};

			root->Add(scroll, 1, wxEXPAND | wxALL, 8);

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* resetBtn = new wxButton(dlg, wxID_ANY, "Reset All to 0% (Solid)");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			btnBar->Add(resetBtn, 0, wxRIGHT, 8);
			btnBar->AddStretchSpacer(1);
			btnBar->Add(closeBtn, 0);
			root->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

			resetBtn->Bind(wxEVT_BUTTON, [this, rows](wxCommandEvent&) {
				for (size_t i = 0; i < rows->size(); ++i) {
					(*rows)[i].slider->SetValue(0);
					(*rows)[i].pctLbl->SetLabel("  0%");
					setAnyLayerTransparency(i, 0);
				}
			});
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			dlg->SetSizer(root);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void showSurfaceOpsDialog() {
			if (surfaceOpsDlg_) {
				if (refreshOpsDlgFn_) refreshOpsDlgFn_();
				surfaceOpsDlg_->Raise();
				return;
			}
			if (layers_.size() < 2) {
				wxMessageBox("Add at least 2 3D surfaces first (using '+ Add Draw' or '+ Add Surface') to perform Intersection, Union, or Exclusion operations.",
					"Surface Compare & Operations", wxOK | wxICON_INFORMATION, this);
				return;
			}
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "Surface Compare & Region Operations",
				wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			bindModelessLifecycle(dlg, surfaceOpsDlg_, &refreshOpsDlgFn_);

			auto* top = new wxBoxSizer(wxVERTICAL);
			auto* fg = new wxFlexGridSizer(2, 6, 8);
			fg->AddGrowableCol(1, 1);

			auto* aChoice = new wxChoice(dlg, wxID_ANY);
			auto* bChoice = new wxChoice(dlg, wxID_ANY);

			refreshOpsDlgFn_ = [this, aChoice, bChoice]() {
				const int prevA = aChoice->GetSelection();
				const int prevB = bChoice->GetSelection();
				aChoice->Clear();
				bChoice->Clear();
				for (size_t i = 0; i < layers_.size(); ++i) {
					const wxString lbl = wxString::Format("#%zu: %s", i + 1, layers_[i].label);
					aChoice->Append(lbl);
					bChoice->Append(lbl);
				}
				if (!layers_.empty()) {
					aChoice->SetSelection((prevA >= 0 && static_cast<size_t>(prevA) < layers_.size()) ? prevA : 0);
					const int defB = layers_.size() > 1 ? 1 : 0;
					bChoice->SetSelection((prevB >= 0 && static_cast<size_t>(prevB) < layers_.size()) ? prevB : defB);
				}
			};
			refreshOpsDlgFn_();

			auto* opChoice = new wxChoice(dlg, wxID_ANY);
			opChoice->Append("Intersection: Crossing Curve + Overlap Band (A ∩ B)");
			opChoice->Append("Upper Union: max(A, B)");
			opChoice->Append("Lower Envelope: min(A, B)");
			opChoice->Append("Exclusion: A Outside B (|A - B| > tol)");
			opChoice->Append("Exclusion: A Above B (A > B)");
			opChoice->Append("Exclusion: A Below B (A < B)");
			opChoice->Append("Difference: A - B");
			opChoice->Append("Sum: A + B");
			opChoice->SetSelection(0);

			auto* tolCtrl = new wxTextCtrl(dlg, wxID_ANY, "0.25");
			auto* colCtrl = new wxColourPickerCtrl(dlg, wxID_ANY, wxColour(250, 204, 21));
			auto* nameCtrl = new wxTextCtrl(dlg, wxID_ANY, "Intersect(#1, #2)");
			auto* hideSourcesChk = new wxCheckBox(dlg, wxID_ANY, "Make source surfaces semi-transparent (60%) for clarity");

			fg->Add(new wxStaticText(dlg, wxID_ANY, "Surface A:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(aChoice, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Surface B:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(bChoice, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Operation:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(opChoice, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Band Tolerance (tol):"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(tolCtrl, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Output Color:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(colCtrl, 0, wxALIGN_LEFT);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Output Layer Name:"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(nameCtrl, 1, wxEXPAND);

			auto updateSuggestedName = [aChoice, bChoice, opChoice, nameCtrl]() {
				const int ia = aChoice->GetSelection() + 1;
				const int ib = bChoice->GetSelection() + 1;
				static const char* kShort[] = {
					"Intersect", "UnionMax", "EnvelopeMin",
					"ExclOutside", "ExclAbove", "ExclBelow", "Diff", "Sum"
				};
				const int op = std::clamp(opChoice->GetSelection(), 0, 7);
				nameCtrl->SetValue(wxString::Format("%s(#%d, #%d)", kShort[op], ia, ib));
			};
			aChoice->Bind(wxEVT_CHOICE, [updateSuggestedName](wxCommandEvent&) { updateSuggestedName(); });
			bChoice->Bind(wxEVT_CHOICE, [updateSuggestedName](wxCommandEvent&) { updateSuggestedName(); });
			opChoice->Bind(wxEVT_CHOICE, [updateSuggestedName](wxCommandEvent&) { updateSuggestedName(); });

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* applyBtn = new wxButton(dlg, wxID_ANY, "Apply Operation");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			applyBtn->SetDefault();
			btnBar->AddStretchSpacer(1);
			btnBar->Add(applyBtn, 0, wxRIGHT, 8);
			btnBar->Add(closeBtn, 0);

			applyBtn->Bind(wxEVT_BUTTON, [this, dlg, aChoice, bChoice, opChoice, tolCtrl, colCtrl, nameCtrl, hideSourcesChk](wxCommandEvent&) {
				const size_t ia = static_cast<size_t>((std::max)(0, aChoice->GetSelection()));
				const size_t ib = static_cast<size_t>((std::max)(0, bChoice->GetSelection()));
				if (ia >= layers_.size() || ib >= layers_.size() || ia == ib) {
					wxMessageBox("Choose two distinct surfaces A and B.", "Surface Operations", wxOK | wxICON_WARNING, dlg);
					return;
				}
				const int op = opChoice->GetSelection();
				const double tol = (std::max)(1e-5, parseNum(tolCtrl->GetValue(), 0.25));
				const wxColour outCol = colCtrl->GetColour();
				const wxString outLabel = nameCtrl->GetValue().empty() ? wxString("Op Result") : nameCtrl->GetValue();

				const SurfaceLayer surfA = layers_[ia];
				const SurfaceLayer surfB = layers_[ib];
				const size_t nx = surfA.gx.size(), ny = surfA.gy.size();
				if (nx < 2 || ny < 2) return;

				const double qNaN = std::numeric_limits<double>::quiet_NaN();
				std::vector<double> resZ(nx * ny, qNaN);
				std::vector<double> diffZ(nx * ny, qNaN);
				size_t validCount = 0;

				for (size_t r = 0; r < ny; ++r) {
					for (size_t c = 0; c < nx; ++c) {
						const size_t idx = r * nx + c;
						const double za = surfA.gz[idx];
						double zb = 0.0;
						if (!std::isfinite(za) || !evalLayerBilinear(surfB, surfA.gx[c], surfA.gy[r], zb)) continue;
						const double d = za - zb;
						diffZ[idx] = d;
						double v = qNaN;
						if (op == 0) {
							if (std::abs(d) <= tol) v = 0.5 * (za + zb);
						} else if (op == 1) {
							v = (std::max)(za, zb);
						} else if (op == 2) {
							v = (std::min)(za, zb);
						} else if (op == 3) {
							if (std::abs(d) > tol) v = za;
						} else if (op == 4) {
							if (za > zb) v = za;
						} else if (op == 5) {
							if (za < zb) v = za;
						} else if (op == 6) {
							v = za - zb;
						} else {
							v = za + zb;
						}
						if (std::isfinite(v)) {
							resZ[idx] = v;
							++validCount;
						}
					}
				}

				if (hideSourcesChk->GetValue()) {
					layers_[ia].transparencyPct = 60;
					layers_[ib].transparencyPct = 60;
				}

				if (op == 0) {
					// Build explicit 3D zero-crossing intersection contour segments between A and B
					std::vector<Vec3> crossPts;
					auto testSeg = [&](size_t r0, size_t c0, size_t r1, size_t c1) {
						const size_t i0 = r0 * nx + c0, i1 = r1 * nx + c1;
						const double d0 = diffZ[i0], d1 = diffZ[i1];
						if (!std::isfinite(d0) || !std::isfinite(d1)) return false;
						if ((d0 <= 0.0 && d1 >= 0.0) || (d0 >= 0.0 && d1 <= 0.0)) {
							const double denom = (d0 - d1);
							const double t = (std::abs(denom) > 1e-12) ? std::clamp(d0 / denom, 0.0, 1.0) : 0.5;
							const double x = surfA.gx[c0] + t * (surfA.gx[c1] - surfA.gx[c0]);
							const double y = surfA.gy[r0] + t * (surfA.gy[r1] - surfA.gy[r0]);
							const double z = surfA.gz[i0] + t * (surfA.gz[i1] - surfA.gz[i0]);
							crossPts.push_back({ x, y, z });
							return true;
						}
						return false;
					};
					for (size_t r = 0; r + 1 < ny; ++r) {
						for (size_t c = 0; c + 1 < nx; ++c) {
							const size_t before = crossPts.size();
							testSeg(r, c, r, c + 1);
							testSeg(r, c + 1, r + 1, c + 1);
							testSeg(r + 1, c + 1, r + 1, c);
							testSeg(r + 1, c, r, c);
							const size_t added = crossPts.size() - before;
							if (added >= 2) {
								// Pair first two crossings as a clean segment separator using NaN marker
								crossPts.push_back({ qNaN, qNaN, qNaN });
							} else if (added == 1) {
								crossPts.pop_back();
							}
						}
					}
					if (validCount > 0) {
						addSurface(surfA.gx, surfA.gy, std::move(resZ), outLabel + " Band", {}, outCol, surfA.domMinX, surfA.domMaxX);
					}
					if (!crossPts.empty()) {
						addCurve(std::move(crossPts), outLabel + " Curve", outCol, 3);
					}
					if (validCount == 0 && crossPts.empty()) {
						wxMessageBox("Surfaces A and B did not cross or fall within tolerance on their shared domain.",
							"Intersection", wxOK | wxICON_INFORMATION, dlg);
					}
				} else {
					if (validCount == 0) {
						wxMessageBox("Operation produced an empty region on the shared domain (try increasing tolerance or check domain overlap).",
							"Surface Operations", wxOK | wxICON_INFORMATION, dlg);
						return;
					}
					addSurface(surfA.gx, surfA.gy, std::move(resZ), outLabel, {}, outCol, surfA.domMinX, surfA.domMaxX);
				}
			});
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			top->Add(fg, 1, wxEXPAND | wxALL, 12);
			top->Add(hideSourcesChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);
			top->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
			dlg->SetSizerAndFit(top);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void showCustomAutoRotateDialog() {
			if (autoRotDlg_) { autoRotDlg_->Raise(); return; }
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "Autorotate Settings", wxDefaultPosition, wxDefaultSize,
				wxDEFAULT_DIALOG_STYLE);
			bindModelessLifecycle(dlg, autoRotDlg_);

			auto* top = new wxBoxSizer(wxVERTICAL);
			wxArrayString choices;
			choices.Add("Off");
			choices.Add("1-Axis (Yaw spin)");
			choices.Add("1-Axis (Pitch oscillation)");
			choices.Add("2-Axis (Yaw + Pitch)");
			auto* modeBox = new wxRadioBox(dlg, wxID_ANY, "Axis Mode", wxDefaultPosition, wxDefaultSize, choices, 1, wxRA_SPECIFY_COLS);
			modeBox->SetSelection(static_cast<int>(autoRotMode_));

			auto* fg = new wxFlexGridSizer(2, 6, 8);
			fg->AddGrowableCol(1, 1);
			auto* yawCtrl = new wxTextCtrl(dlg, wxID_ANY, wxString::FromCDouble(autoYawSpeed_, 2));
			auto* pitchCtrl = new wxTextCtrl(dlg, wxID_ANY, wxString::FromCDouble(autoPitchSpeed_, 2));
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Yaw speed (deg/s):"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(yawCtrl, 1, wxEXPAND);
			fg->Add(new wxStaticText(dlg, wxID_ANY, "Pitch speed (deg/s):"), 0, wxALIGN_CENTER_VERTICAL);
			fg->Add(pitchCtrl, 1, wxEXPAND);

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* applyBtn = new wxButton(dlg, wxID_ANY, "Apply");
			auto* stopBtn = new wxButton(dlg, wxID_ANY, "Stop");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			applyBtn->SetDefault();
			btnBar->Add(stopBtn, 0, wxRIGHT, 8);
			btnBar->AddStretchSpacer(1);
			btnBar->Add(applyBtn, 0, wxRIGHT, 8);
			btnBar->Add(closeBtn, 0);

			applyBtn->Bind(wxEVT_BUTTON, [this, modeBox, yawCtrl, pitchCtrl](wxCommandEvent&) {
				setAutoRotate(
					static_cast<AutoRotMode>(modeBox->GetSelection()),
					parseNum(yawCtrl->GetValue(), 36.0),
					parseNum(pitchCtrl->GetValue(), 14.0));
			});
			stopBtn->Bind(wxEVT_BUTTON, [this, modeBox](wxCommandEvent&) {
				stopAutoRotate();
				modeBox->SetSelection(0);
			});
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			top->Add(modeBox, 0, wxEXPAND | wxALL, 10);
			top->Add(fg, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
			top->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
			dlg->SetSizerAndFit(top);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void showAxisZoomDialog() {
			if (axisZoomDlg_) {
				if (refreshAxisZoomFn_) refreshAxisZoomFn_();
				axisZoomDlg_->Raise();
				return;
			}
			auto* dlg = new wxDialog(toolParent(), wxID_ANY, "3D Axis Zoom / Stretch (X, Y, Z)",
				wxDefaultPosition, wxSize(420, 220), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			bindModelessLifecycle(dlg, axisZoomDlg_, &refreshAxisZoomFn_);

			auto* root = new wxBoxSizer(wxVERTICAL);
			auto* fg = new wxFlexGridSizer(3, 6, 8);
			fg->AddGrowableCol(1, 1);

			auto makeRow = [&](const wxString& label, double& targetZoom) {
				auto* lbl = new wxStaticText(dlg, wxID_ANY, label);
				const int initV = std::clamp(static_cast<int>(std::lround(targetZoom * 100.0)), 15, 800);
				auto* sl = new wxSlider(dlg, wxID_ANY, initV, 15, 800, wxDefaultPosition, wxSize(190, -1), wxSL_HORIZONTAL);
				auto* valLbl = new wxStaticText(dlg, wxID_ANY, wxString::Format("%.2fx", targetZoom),
					wxDefaultPosition, wxSize(52, -1), wxALIGN_RIGHT);
				fg->Add(lbl, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(sl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
				fg->Add(valLbl, 0, wxALIGN_CENTER_VERTICAL);
				sl->Bind(wxEVT_SLIDER, [this, &targetZoom, sl, valLbl](wxCommandEvent&) {
					targetZoom = sl->GetValue() / 100.0;
					valLbl->SetLabel(wxString::Format("%.2fx", targetZoom));
					Refresh(false);
				});
				return std::pair<wxSlider*, wxStaticText*>(sl, valLbl);
			};

			auto rx = makeRow("X Scale (hold X + Wheel):", zoomX_);
			auto ry = makeRow("Y Scale (hold Y + Wheel):", zoomY_);
			auto rz = makeRow("Z Scale (hold Z + Wheel):", zoomZ_);

			refreshAxisZoomFn_ = [this, rx, ry, rz]() {
				auto sync = [](std::pair<wxSlider*, wxStaticText*> p, double v) {
					const int iv = std::clamp(static_cast<int>(std::lround(v * 100.0)), 15, 800);
					if (p.first->GetValue() != iv) p.first->SetValue(iv);
					p.second->SetLabel(wxString::Format("%.2fx", v));
				};
				sync(rx, zoomX_);
				sync(ry, zoomY_);
				sync(rz, zoomZ_);
			};

			auto* btnBar = new wxBoxSizer(wxHORIZONTAL);
			auto* resetBtn = new wxButton(dlg, wxID_ANY, "Reset 1:1:1");
			auto* closeBtn = new wxButton(dlg, wxID_CANCEL, "Close");
			btnBar->Add(resetBtn, 0, wxRIGHT, 8);
			btnBar->AddStretchSpacer(1);
			btnBar->Add(closeBtn, 0);

			resetBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { resetAxisZoom(); });
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Close(); });

			root->Add(fg, 1, wxEXPAND | wxALL, 12);
			root->Add(btnBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
			dlg->SetSizerAndFit(root);
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		// Always-on-top, non-blocking floating shortcut/control reference (same pattern as PlotCanvas::showHelpWindow).
		// IMPORTANT MAINTENANCE RULE: Whenever ANY new 3D shortcut, gesture, tool window, or feature is added,
		// add a corresponding entry to `rows[]` below so the circled 'i' popup stays complete.
		void showHelpWindow() {
			if (helpFrame_) { helpFrame_->Raise(); return; }
			wxFrame* f = new wxFrame(toolParent(), wxID_ANY, "3D View - Mouse, Keys & Shortcuts",
				wxDefaultPosition, wxDefaultSize,
				wxFRAME_FLOAT_ON_PARENT | wxSTAY_ON_TOP | wxCAPTION | wxCLOSE_BOX | wxFRAME_TOOL_WINDOW);
			helpFrame_ = f;
			f->Bind(wxEVT_CLOSE_WINDOW, [f](wxCloseEvent&) { f->Destroy(); });
			f->Bind(wxEVT_DESTROY, [this, f](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == f && helpFrame_ == f) helpFrame_ = nullptr;
				e.Skip();
			});

			const wxColour bg = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const bool dark = ((bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000) < 128;
			const wxColour panelBg = dark ? wxColour(24, 27, 34) : wxColour(250, 251, 253);
			const wxColour ink = dark ? wxColour(226, 232, 240) : wxColour(30, 41, 59);
			const wxColour muted = dark ? wxColour(160, 172, 192) : wxColour(71, 85, 105);

			auto* p = new wxPanel(f);
			p->SetBackgroundColour(panelBg);
			p->SetForegroundColour(ink);
			auto* grid = new wxFlexGridSizer(2, p->FromDIP(7), p->FromDIP(14));
			grid->AddGrowableCol(1);

			struct Row { const char* k; const char* w; };
			const Row rows[] = {
				{ "Left Drag",              "Rotate 3D view (Yaw and Pitch)." },
				{ "Ctrl + Left Drag",       "Pan 3D view without rotation (also Middle-Mouse Drag), useful when zoomed in." },
				{ "Mouse Wheel",            "Zoom entire 3D view (0.25x - 10x) while keeping centered features locked." },
				{ "X / Y / Z + Wheel",      "Zoom/stretch X, Y, or Z axis independently (click plot first if typing; hold multiple axis keys together)." },
				{ "Double-Click",           "Reset rotation, global zoom, pan offset, and axis scales (1:1:1)." },
				{ "Right-Click Menu",       "Autorotate, Pin Points, Transparency sliders, Group/Surface Ops, Coordinate Axes, Camera & Axis Zoom, Legend toggle, Detach 3D, Export PNG." },
				{ "Coordinate Axes",        "Right-Click -> Coordinate Axes: switch 3D reference grid between Cartesian (X,Y,Z), Cylindrical (r,theta,Z), and Spherical (rho,theta,phi)." },
				{ "Autorotate",             "Right-Click -> Autorotate: 1-Axis Yaw (Slow/Med/Fast), 2-Axis Yaw+Pitch, Custom speed, or Stop." },
				{ "Pin Points",             "Right-Click -> Pin Points: add named (P1, P2...) colored (X, Y, Z) markers with Sample Z, remove by name, or clear all." },
				{ "Transparency (0-100%)",  "Right-Click -> Transparency: per-graph live sliders (alpha blended)." },
				{ "Group / Surface Ops",    "Right-Click -> Group / Surface Operations: Intersection curve + band, Upper Union, Lower Envelope, Exclusions, Diff, Sum." },
				{ "Toggle Legend",          "Right-Click -> Remove Legend / Show Legend for the top-right legend box." },
				{ "Detach 3D Window",       "Open 3D view in an independent non-blocking window; closing it or clicking Anchor Back re-docks cleanly." },
				{ "Non-Blocking Tools",     "All 3D tool windows (Transparency, Surface Ops, Pins, Autorotate, Axis Zoom, Help) float without blocking 3D interaction." },
			};
			for (const auto& r : rows) {
				auto* k = new wxStaticText(p, wxID_ANY, r.k);
				k->SetFont(k->GetFont().Bold());
				k->SetForegroundColour(ink);
				auto* w = new wxStaticText(p, wxID_ANY, wxString::FromUTF8(r.w));
				w->Wrap(p->FromDIP(460));
				w->SetForegroundColour(muted);
				grid->Add(k, 0, wxALIGN_TOP);
				grid->Add(w, 1, wxALIGN_TOP);
			}
			auto* s = new wxBoxSizer(wxVERTICAL);
			s->Add(grid, 1, wxEXPAND | wxALL, p->FromDIP(14));
			p->SetSizerAndFit(s);
			f->SetClientSize(p->GetBestSize());
			f->CentreOnParent();
			f->Show();
			f->Raise();
		}

		void exportPng() {
			if (!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxImage::AddHandler(new wxPNGHandler());
			wxFileDialog dlg(this, "Export 3D View as PNG", "", "math3d.png",
				"PNG image (*.png)|*.png", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
			if (dlg.ShowModal() != wxID_OK) return;
			const wxSize sz = GetClientSize();
			if (sz.x < 10 || sz.y < 10) return;
			wxBitmap bmp(sz.x, sz.y, 32);
			wxMemoryDC mdc(bmp);
			paintToDC(mdc, [&mdc]() { return wxGraphicsContext::Create(mdc); }, sz);
			mdc.SelectObject(wxNullBitmap);
			if (bmp.SaveFile(dlg.GetPath(), wxBITMAP_TYPE_PNG)) {
				if (onStatusMessage) onStatusMessage("Exported 3D PNG: " + dlg.GetPath());
			} else {
				wxMessageBox("Failed to save PNG file.", "Export 3D PNG", wxOK | wxICON_ERROR, this);
			}
		}

	private:
		wxWindow* toolParent() {
			wxWindow* top = wxGetTopLevelParent(this);
			return top ? top : static_cast<wxWindow*>(this);
		}

		void bindModelessLifecycle(wxDialog* dlg, wxDialog*& slot, std::function<void()>* refreshSlot = nullptr) {
			slot = dlg;
			dlg->Bind(wxEVT_CLOSE_WINDOW, [dlg](wxCloseEvent&) { dlg->Destroy(); });
			dlg->Bind(wxEVT_DESTROY, [this, dlg, &slot, refreshSlot](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == dlg && slot == dlg) {
					slot = nullptr;
					if (refreshSlot) *refreshSlot = nullptr;
				}
				e.Skip();
			});
		}

		void closeToolDialogs() {
			refreshTransDlgFn_ = nullptr;
			refreshOpsDlgFn_ = nullptr;
			refreshRemPinDlgFn_ = nullptr;
			refreshAxisZoomFn_ = nullptr;
			wxDialog* dlgs[] = { addPinDlg_, removePinDlg_, transparencyDlg_, surfaceOpsDlg_, autoRotDlg_, axisZoomDlg_ };
			addPinDlg_ = removePinDlg_ = transparencyDlg_ = surfaceOpsDlg_ = autoRotDlg_ = axisZoomDlg_ = nullptr;
			for (wxDialog* d : dlgs) {
				if (d && !d->IsBeingDeleted()) d->Destroy();
			}
			if (helpFrame_) {
				wxFrame* hf = helpFrame_;
				helpFrame_ = nullptr;
				if (!hf->IsBeingDeleted()) hf->Destroy();
			}
		}

		void notifyChanged() {
			if (onSceneChanged) onSceneChanged();
			if (refreshTransDlgFn_) refreshTransDlgFn_();
			if (refreshOpsDlgFn_) refreshOpsDlgFn_();
			if (refreshRemPinDlgFn_) refreshRemPinDlgFn_();
		}

		void clearGraphLayers() {
			layers_.clear();
			curves_.clear();
			vectorLayers_.clear();
		}

		size_t addSurfaceInternal(std::vector<double> gridX, std::vector<double> gridY, std::vector<double> gridZ,
			wxString label, std::vector<double> colorMetric = {}, const wxColour& baseColor = wxNullColour,
			double domMinX = 0.0, double domMaxX = 0.0) {
			SurfaceLayer layer;
			const size_t idx = layers_.size();
			layer.label = label.empty() ? wxString::Format("Surface %zu", idx + 1) : std::move(label);
			if (domMaxX <= domMinX && gridX.size() >= 2) {
				domMinX = gridX.front();
				domMaxX = gridX.back();
			}
			layer.domMinX = domMinX;
			layer.domMaxX = domMaxX;
			layer.gx = std::move(gridX);
			layer.gy = std::move(gridY);
			layer.gz = std::move(gridZ);
			layer.gcol = std::move(colorMetric);
			layer.visible = true;
			layer.palette = nextPalette_++;
			if (baseColor.IsOk()) {
				layer.useCustomColor = true;
				layer.customColor = baseColor;
			}
			layers_.push_back(std::move(layer));
			return idx;
		}

		size_t addParametricSurfaceInternal(size_t nx, size_t ny,
			std::vector<double> px, std::vector<double> py, std::vector<double> pz,
			wxString label, std::vector<double> colorMetric = {}, const wxColour& baseColor = wxNullColour,
			double domMinX = 0.0, double domMaxX = 0.0) {
			SurfaceLayer layer;
			const size_t idx = layers_.size();
			layer.label = label.empty() ? wxString::Format("Surface %zu", idx + 1) : std::move(label);
			layer.domMinX = domMinX;
			layer.domMaxX = domMaxX;
			layer.parametric = true;
			layer.nx = nx;
			layer.ny = ny;
			layer.px = std::move(px);
			layer.py = std::move(py);
			layer.pz = std::move(pz);
			layer.gcol = std::move(colorMetric);
			layer.visible = true;
			layer.palette = nextPalette_++;
			if (baseColor.IsOk()) {
				layer.useCustomColor = true;
				layer.customColor = baseColor;
			}
			layers_.push_back(std::move(layer));
			return idx;
		}

		size_t addVectorsInternal(std::vector<VectorArrow3D> arrows, double scale, wxString label, const wxColour& col) {
			VectorLayer vl;
			vl.label = label.empty() ? wxString::Format("Vector Field %zu", vectorLayers_.size() + 1) : std::move(label);
			vl.arrows = std::move(arrows);
			vl.arrowScale = scale;
			vl.visible = true;
			vl.color = col.IsOk() ? col : accent_;
			const size_t idx = vectorLayers_.size();
			vectorLayers_.push_back(std::move(vl));
			++nextPalette_;
			return idx;
		}

		static bool evalLayerBilinear(const SurfaceLayer& layer, double x, double y, double& outZ) {
			const size_t nx = layer.gx.size(), ny = layer.gy.size();
			if (nx < 2 || ny < 2 || layer.gz.size() != nx * ny) return false;
			if (x < layer.gx.front() - 1e-9 || x > layer.gx.back() + 1e-9) return false;
			if (y < layer.gy.front() - 1e-9 || y > layer.gy.back() + 1e-9) return false;
			x = std::clamp(x, layer.gx.front(), layer.gx.back());
			y = std::clamp(y, layer.gy.front(), layer.gy.back());
			auto itX = std::upper_bound(layer.gx.begin(), layer.gx.end(), x);
			size_t c1 = static_cast<size_t>(itX - layer.gx.begin());
			if (c1 == 0) c1 = 1;
			if (c1 >= nx) c1 = nx - 1;
			const size_t c0 = c1 - 1;

			auto itY = std::upper_bound(layer.gy.begin(), layer.gy.end(), y);
			size_t r1 = static_cast<size_t>(itY - layer.gy.begin());
			if (r1 == 0) r1 = 1;
			if (r1 >= ny) r1 = ny - 1;
			const size_t r0 = r1 - 1;

			const double dx = layer.gx[c1] - layer.gx[c0];
			const double dy = layer.gy[r1] - layer.gy[r0];
			const double tx = (std::abs(dx) > 1e-12) ? (x - layer.gx[c0]) / dx : 0.0;
			const double ty = (std::abs(dy) > 1e-12) ? (y - layer.gy[r0]) / dy : 0.0;

			const double z00 = layer.gz[r0 * nx + c0];
			const double z10 = layer.gz[r0 * nx + c1];
			const double z01 = layer.gz[r1 * nx + c0];
			const double z11 = layer.gz[r1 * nx + c1];
			if (!std::isfinite(z00) || !std::isfinite(z10) || !std::isfinite(z01) || !std::isfinite(z11)) return false;
			const double z0 = z00 + tx * (z10 - z00);
			const double z1 = z01 + tx * (z11 - z01);
			outZ = z0 + ty * (z1 - z0);
			return std::isfinite(outZ);
		}

		void onAutoRotateTick() {
			if (dragging_ || autoRotMode_ == AutoRotMode::Off) return;
			const double dt = 0.033;
			if (autoRotMode_ == AutoRotMode::YawOnly || autoRotMode_ == AutoRotMode::TwoAxis) {
				yawDeg_ += autoYawSpeed_ * dt;
				if (yawDeg_ >= 360.0) yawDeg_ -= 360.0;
				else if (yawDeg_ < 0.0) yawDeg_ += 360.0;
			}
			if (autoRotMode_ == AutoRotMode::PitchOnly || autoRotMode_ == AutoRotMode::TwoAxis) {
				pitchDeg_ += autoPitchDir_ * std::abs(autoPitchSpeed_) * dt;
				if (pitchDeg_ >= 78.0) { pitchDeg_ = 78.0; autoPitchDir_ = -1; }
				else if (pitchDeg_ <= -78.0) { pitchDeg_ = -78.0; autoPitchDir_ = 1; }
			}
			Refresh(false);
		}

		void onContextMenu(wxContextMenuEvent&) {
			wxMenu menu;
			enum {
				ID_AR_STOP = wxID_HIGHEST + 4100,
				ID_AR_YAW_SLOW, ID_AR_YAW_MED, ID_AR_YAW_FAST,
				ID_AR_BOTH_SLOW, ID_AR_BOTH_MED, ID_AR_BOTH_FAST,
				ID_AR_CUSTOM,
				ID_PIN_ADD, ID_PIN_REM_NAME, ID_PIN_CLEAR_ALL,
				ID_TRANSPARENCY,
				ID_SURFACE_OPS,
				ID_CAM_ISO, ID_CAM_TOP, ID_CAM_FRONT, ID_CAM_CENTER,
				ID_CAM_AXIS_ZOOM, ID_CAM_AXIS_RESET,
				ID_SHADE_EDGES, ID_SHADE_SMOOTH, ID_SHADE_WIRE,
				ID_COORD_CART, ID_COORD_CYL, ID_COORD_SPH,
				ID_TOGGLE_LEGEND,
				ID_TOGGLE_DETACH,
				ID_HELP_SHORTCUTS,
				ID_EXPORT_PNG,
				ID_PIN_REM_BASE
			};

			// 1. Autorotate
			auto* arMenu = new wxMenu();
			if (autoRotMode_ != AutoRotMode::Off) {
				arMenu->Append(ID_AR_STOP, "Stop Autorotate");
				arMenu->AppendSeparator();
			}
			arMenu->Append(ID_AR_YAW_SLOW, "1-Axis Yaw (Slow)");
			arMenu->Append(ID_AR_YAW_MED,  "1-Axis Yaw (Medium)");
			arMenu->Append(ID_AR_YAW_FAST, "1-Axis Yaw (Fast)");
			arMenu->AppendSeparator();
			arMenu->Append(ID_AR_BOTH_SLOW, "2-Axis Yaw + Pitch (Slow)");
			arMenu->Append(ID_AR_BOTH_MED,  "2-Axis Yaw + Pitch (Medium)");
			arMenu->Append(ID_AR_BOTH_FAST, "2-Axis Yaw + Pitch (Fast)");
			arMenu->AppendSeparator();
			arMenu->Append(ID_AR_CUSTOM, "Custom Axis / Speed...");
			menu.AppendSubMenu(arMenu, autoRotMode_ == AutoRotMode::Off ? "Autorotate" : "Autorotate [ON]");

			// 2. Pin Points
			auto* pinMenu = new wxMenu();
			pinMenu->Append(ID_PIN_ADD, "Add Pin Point...");
			if (!pins_.empty()) {
				auto* remSub = new wxMenu();
				for (size_t i = 0; i < pins_.size() && i < 32; ++i) {
					remSub->Append(ID_PIN_REM_BASE + static_cast<int>(i),
						wxString::Format("%s (%.3g, %.3g, %.3g)", pins_[i].name, pins_[i].pos.x, pins_[i].pos.y, pins_[i].pos.z));
				}
				remSub->AppendSeparator();
				remSub->Append(ID_PIN_REM_NAME, "Remove by Name...");
				pinMenu->AppendSubMenu(remSub, "Remove Pin");
				pinMenu->Append(ID_PIN_CLEAR_ALL, "Clear All Pins");
			}
			menu.AppendSubMenu(pinMenu, "Pin Points");

			// 3. Transparency & Surface Operations
			menu.Append(ID_TRANSPARENCY, "Transparency (0-100%)...");
			menu.Append(ID_SURFACE_OPS, "Group / Surface Operations (Intersect, Union, Exclude)...");
			menu.AppendSeparator();

			// 4. Camera & Shading & Coordinate Axes & Legend
			auto* viewMenu = new wxMenu();
			viewMenu->Append(ID_CAM_ISO, "Reset View (3D Iso)");
			viewMenu->Append(ID_CAM_TOP, "Top XY");
			viewMenu->Append(ID_CAM_FRONT, "Front XZ");
			viewMenu->Append(ID_CAM_CENTER, "Center / Reset Pan");
			viewMenu->AppendSeparator();
			viewMenu->Append(ID_CAM_AXIS_ZOOM, "Axis Zoom (X / Y / Z)...");
			viewMenu->Append(ID_CAM_AXIS_RESET, "Reset Axis Zoom (1:1:1)");
			viewMenu->AppendSeparator();
			viewMenu->AppendRadioItem(ID_SHADE_EDGES,  "Solid + Grid Edges")->Check(shadeMode_ == ShadeMode::ShadedEdges);
			viewMenu->AppendRadioItem(ID_SHADE_SMOOTH, "Smooth Solid (No Edges)")->Check(shadeMode_ == ShadeMode::SmoothSolid);
			viewMenu->AppendRadioItem(ID_SHADE_WIRE,   "Wireframe")->Check(shadeMode_ == ShadeMode::Wireframe);
			menu.AppendSubMenu(viewMenu, "Camera && Shading");

			auto* coordMenu = new wxMenu();
			coordMenu->AppendRadioItem(ID_COORD_CART, "Cartesian (X, Y, Z)")->Check(coordGridMode_ == CoordGridMode::Cartesian);
			coordMenu->AppendRadioItem(ID_COORD_CYL,  "Cylindrical (r, theta, Z)")->Check(coordGridMode_ == CoordGridMode::Cylindrical);
			coordMenu->AppendRadioItem(ID_COORD_SPH,  "Spherical (rho, theta, phi)")->Check(coordGridMode_ == CoordGridMode::Spherical);
			menu.AppendSubMenu(coordMenu, "Coordinate Axes");

			menu.Append(ID_TOGGLE_LEGEND, showLegend_ ? "Remove Legend" : "Show Legend");
			menu.AppendSeparator();
			if (onToggleDetachRequested) {
				menu.Append(ID_TOGGLE_DETACH, detached_ ? "Anchor Back to Panel" : "Detach 3D Window");
			}
			menu.Append(ID_HELP_SHORTCUTS, "3D Shortcuts && Controls...");
			menu.Append(ID_EXPORT_PNG, "Export 3D PNG...");

			const int sel = GetPopupMenuSelectionFromUser(menu);
			if (sel == wxID_NONE) return;
			if (sel == ID_AR_STOP) stopAutoRotate();
			else if (sel == ID_AR_YAW_SLOW) setAutoRotate(AutoRotMode::YawOnly, 18.0, 0.0);
			else if (sel == ID_AR_YAW_MED)  setAutoRotate(AutoRotMode::YawOnly, 40.0, 0.0);
			else if (sel == ID_AR_YAW_FAST) setAutoRotate(AutoRotMode::YawOnly, 80.0, 0.0);
			else if (sel == ID_AR_BOTH_SLOW) setAutoRotate(AutoRotMode::TwoAxis, 18.0, 8.0);
			else if (sel == ID_AR_BOTH_MED)  setAutoRotate(AutoRotMode::TwoAxis, 38.0, 15.0);
			else if (sel == ID_AR_BOTH_FAST) setAutoRotate(AutoRotMode::TwoAxis, 75.0, 28.0);
			else if (sel == ID_AR_CUSTOM) showCustomAutoRotateDialog();
			else if (sel == ID_PIN_ADD) showAddPinDialog();
			else if (sel == ID_PIN_REM_NAME) showRemovePinByNameDialog();
			else if (sel == ID_PIN_CLEAR_ALL) clearPins();
			else if (sel == ID_TRANSPARENCY) showTransparencyDialog();
			else if (sel == ID_SURFACE_OPS) showSurfaceOpsDialog();
			else if (sel == ID_CAM_ISO) setCamera(38.0, 28.0, 1.0, true);
			else if (sel == ID_CAM_TOP) setCamera(0.0, 89.0, 1.0, true);
			else if (sel == ID_CAM_FRONT) setCamera(0.0, 0.0, 1.0, true);
			else if (sel == ID_CAM_CENTER) resetPan();
			else if (sel == ID_CAM_AXIS_ZOOM) showAxisZoomDialog();
			else if (sel == ID_CAM_AXIS_RESET) resetAxisZoom();
			else if (sel == ID_SHADE_EDGES) setShadeMode(ShadeMode::ShadedEdges);
			else if (sel == ID_SHADE_SMOOTH) setShadeMode(ShadeMode::SmoothSolid);
			else if (sel == ID_SHADE_WIRE) setShadeMode(ShadeMode::Wireframe);
			else if (sel == ID_COORD_CART) setCoordGridMode(CoordGridMode::Cartesian);
			else if (sel == ID_COORD_CYL) setCoordGridMode(CoordGridMode::Cylindrical);
			else if (sel == ID_COORD_SPH) setCoordGridMode(CoordGridMode::Spherical);
			else if (sel == ID_TOGGLE_LEGEND) setShowLegend(!showLegend_);
			else if (sel == ID_TOGGLE_DETACH && onToggleDetachRequested) onToggleDetachRequested();
			else if (sel == ID_HELP_SHORTCUTS) showHelpWindow();
			else if (sel == ID_EXPORT_PNG) exportPng();
			else if (sel >= ID_PIN_REM_BASE && sel < ID_PIN_REM_BASE + 32) {
				const size_t idx = static_cast<size_t>(sel - ID_PIN_REM_BASE);
				if (idx < pins_.size()) {
					const wxString nm = pins_[idx].name;
					removePinByName(nm);
				}
			}
		}

		static wxString fmtCoord(double v) {
			if (std::abs(v) < 1e-9) return "0";
			std::ostringstream ss;
			ss << std::fixed << std::setprecision(std::abs(v) >= 100.0 ? 0 : (std::abs(v) >= 10.0 ? 1 : 2)) << v;
			std::string s = ss.str();
			if (s.find('.') != std::string::npos) {
				while (!s.empty() && s.back() == '0') s.pop_back();
				if (!s.empty() && s.back() == '.') s.pop_back();
			}
			if (s == "-0") s = "0";
			return wxString::FromUTF8(s);
		}

		static wxColour shadedCustomColor(double t, const wxColour& base) {
			t = std::clamp(t, 0.0, 1.0);
			const double r0 = base.Red(), g0 = base.Green(), b0 = base.Blue();
			int r, g, b;
			if (t < 0.5) {
				const double k = 0.38 + (t / 0.5) * 0.62;
				r = static_cast<int>(r0 * k);
				g = static_cast<int>(g0 * k);
				b = static_cast<int>(b0 * k);
			} else {
				const double u = (t - 0.5) / 0.5 * 0.45;
				r = static_cast<int>(r0 + (255.0 - r0) * u);
				g = static_cast<int>(g0 + (255.0 - g0) * u);
				b = static_cast<int>(b0 + (255.0 - b0) * u);
			}
			return wxColour(
				static_cast<unsigned char>(std::clamp(r, 0, 255)),
				static_cast<unsigned char>(std::clamp(g, 0, 255)),
				static_cast<unsigned char>(std::clamp(b, 0, 255)));
		}

		static wxColour heightColor(double t, int palette = 0) {
			t = std::clamp(t, 0.0, 1.0);
			struct Stop { double t; int r, g, b; };
			static constexpr Stop kPalettes[7][5] = {
				{ { 0.00, 56, 36, 132 }, { 0.25, 39, 108, 178 }, { 0.50, 32, 168, 148 }, { 0.75, 134, 212, 74 }, { 1.00, 252, 224, 58 } },
				{ { 0.00, 74, 12, 128 }, { 0.25, 148, 30, 146 }, { 0.50, 217, 59, 107 }, { 0.75, 248, 128, 60 }, { 1.00, 252, 206, 56 } },
				{ { 0.00, 20, 44, 110 }, { 0.25, 25, 95, 185 }, { 0.50, 33, 150, 243 }, { 0.75, 96, 208, 248 }, { 1.00, 206, 248, 255 } },
				{ { 0.00, 16, 68, 42 }, { 0.25, 14, 116, 78 }, { 0.50, 16, 185, 129 }, { 0.75, 110, 224, 104 }, { 1.00, 210, 248, 114 } },
				{ { 0.00, 96, 48, 8 }, { 0.25, 180, 96, 12 }, { 0.50, 245, 158, 11 }, { 0.75, 252, 208, 84 }, { 1.00, 254, 243, 199 } },
				{ { 0.00, 52, 22, 104 }, { 0.25, 94, 48, 178 }, { 0.50, 139, 92, 246 }, { 0.75, 186, 156, 252 }, { 1.00, 237, 233, 254 } },
				{ { 0.00, 110, 18, 24 }, { 0.25, 185, 36, 42 }, { 0.50, 239, 68, 68 }, { 0.75, 252, 136, 112 }, { 1.00, 254, 226, 226 } }
			};
			const auto* stops = kPalettes[((palette % 7) + 7) % 7];
			for (int i = 0; i < 4; ++i) {
				if (t <= stops[i + 1].t) {
					const double u = (t - stops[i].t) / (stops[i + 1].t - stops[i].t);
					const int r = static_cast<int>(stops[i].r + u * (stops[i + 1].r - stops[i].r));
					const int g = static_cast<int>(stops[i].g + u * (stops[i + 1].g - stops[i].g));
					const int b = static_cast<int>(stops[i].b + u * (stops[i + 1].b - stops[i].b));
					return wxColour(static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b));
				}
			}
			return wxColour(static_cast<unsigned char>(stops[4].r), static_cast<unsigned char>(stops[4].g), static_cast<unsigned char>(stops[4].b));
		}

		void recomputeBounds() {
			minB_ = { 1e9, 1e9, 1e9 }; maxB_ = { -1e9, -1e9, -1e9 };
			auto acc = [&](double x, double y, double z) {
				if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
				minB_.x = (std::min)(minB_.x, x); maxB_.x = (std::max)(maxB_.x, x);
				minB_.y = (std::min)(minB_.y, y); maxB_.y = (std::max)(maxB_.y, y);
				minB_.z = (std::min)(minB_.z, z); maxB_.z = (std::max)(maxB_.z, z);
			};
			bool anyVisibleGraph = false;
			for (const auto& l : layers_) if (l.visible) { anyVisibleGraph = true; break; }
			if (!anyVisibleGraph) for (const auto& c : curves_) if (c.visible) { anyVisibleGraph = true; break; }
			if (!anyVisibleGraph) for (const auto& v : vectorLayers_) if (v.visible) { anyVisibleGraph = true; break; }

			for (const auto& layer : layers_) {
				if (anyVisibleGraph && !layer.visible) continue;
				if (layer.parametric) {
					const size_t n = (std::min)(layer.px.size(), (std::min)(layer.py.size(), layer.pz.size()));
					for (size_t i = 0; i < n; ++i) acc(layer.px[i], layer.py[i], layer.pz[i]);
				} else {
					const size_t nx = (std::max<size_t>)(1, layer.gx.size());
					for (size_t i = 0; i < layer.gz.size(); ++i) {
						const size_t r = i / nx;
						const size_t c = i % nx;
						if (r < layer.gy.size() && c < layer.gx.size()) acc(layer.gx[c], layer.gy[r], layer.gz[i]);
					}
				}
			}
			for (const auto& c : curves_) {
				if (anyVisibleGraph && !c.visible) continue;
				for (const auto& p : c.pts) acc(p.x, p.y, p.z);
			}
			for (const auto& vl : vectorLayers_) {
				if (anyVisibleGraph && !vl.visible) continue;
				for (const auto& a : vl.arrows) acc(a.pos.x, a.pos.y, a.pos.z);
			}
			for (const auto& pin : pins_) {
				if (pin.visible) acc(pin.pos.x, pin.pos.y, pin.pos.z);
			}
			if (minB_.x > maxB_.x) { minB_ = { -1, -1, -1 }; maxB_ = { 1, 1, 1 }; }
			if (std::abs(maxB_.x - minB_.x) < 1e-9) { minB_.x -= 1; maxB_.x += 1; }
			if (std::abs(maxB_.y - minB_.y) < 1e-9) { minB_.y -= 1; maxB_.y += 1; }
			if (std::abs(maxB_.z - minB_.z) < 1e-9) { minB_.z -= 1; maxB_.z += 1; }
		}

		struct Proj { double sx, sy, depth; };
		Proj project(const Vec3& p, const wxSize& sz, double yaw, double pitch) const {
			const double cx = (minB_.x + maxB_.x) * 0.5;
			const double cy = (minB_.y + maxB_.y) * 0.5;
			const double cz = (minB_.z + maxB_.z) * 0.5;
			const double rx = (maxB_.x - minB_.x) * 0.5;
			const double ry = (maxB_.y - minB_.y) * 0.5;
			const double rz = (maxB_.z - minB_.z) * 0.5;

			const double nx = ((p.x - cx) / rx) * zoomX_;
			const double ny = ((p.y - cy) / ry) * zoomY_;
			const double nz = ((p.z - cz) / rz) * zoomZ_;

			const double cyaw = std::cos(yaw), syaw = std::sin(yaw);
			const double cp = std::cos(pitch), sp = std::sin(pitch);

			const double x1 = nx * cyaw - ny * syaw;
			const double y1 = nx * syaw + ny * cyaw;
			const double z1 = nz;

			const double y2 = y1 * cp - z1 * sp;
			const double z2 = y1 * sp + z1 * cp;

			const double span = (std::min)(sz.x, sz.y) * 0.34 * zoom_;
			const double persp = 4.2 / (std::max)(0.6, 4.2 - y2 * 0.35);
			return { sz.x * 0.5 + panX_ + x1 * span * persp, sz.y * 0.53 + panY_ - z2 * span * persp, y2 };
		}

		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			paintToDC(dc, [&dc]() { return wxGraphicsContext::Create(dc); }, GetClientSize());
		}

		void paintToDC(wxDC& dc, const std::function<wxGraphicsContext*()>& makeGc, const wxSize& sz) {
			const wxColour bg = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const bool dark = ((bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000) < 128;
			const wxColour canvasBg = dark ? wxColour(24, 27, 34) : wxColour(250, 251, 253);
			const wxColour gridCol = dark ? wxColour(64, 72, 88) : wxColour(205, 213, 225);
			const wxColour axisCol = dark ? wxColour(118, 128, 148) : wxColour(120, 132, 150);
			const wxColour ink = dark ? wxColour(226, 232, 240) : wxColour(30, 41, 59);

#ifdef SHOWCASE_HAS_MATH_OPENCV
			if (useOpenCv_) {
				paintWithOpenCv(dc, sz, dark, canvasBg, gridCol, axisCol, ink);
				return;
			}
#endif
			dc.SetBackground(wxBrush(canvasBg));
			dc.Clear();

			if (sz.x < 40 || sz.y < 40) return;

			const double yaw = yawDeg_ * (kPi / 180.0);
			const double pitch = pitchDeg_ * (kPi / 180.0);

			// 3D bounding box + minimum 5 divisions per axis with coordinate labels
			static constexpr int kDivs = 5;
			const Vec3 c000{ minB_.x, minB_.y, minB_.z };
			const Vec3 c100{ maxB_.x, minB_.y, minB_.z };
			const Vec3 c010{ minB_.x, maxB_.y, minB_.z };
			const Vec3 c001{ minB_.x, minB_.y, maxB_.z };
			auto line3 = [&](const Vec3& a, const Vec3& b) {
				const Proj pa = project(a, sz, yaw, pitch), pb = project(b, sz, yaw, pitch);
				dc.DrawLine(static_cast<int>(pa.sx), static_cast<int>(pa.sy), static_cast<int>(pb.sx), static_cast<int>(pb.sy));
			};

			// Coordinate system reference grid
			dc.SetPen(wxPen(gridCol, 1, wxPENSTYLE_DOT));
			if (coordGridMode_ == CoordGridMode::Cartesian) {
				for (int i = 0; i <= kDivs; ++i) {
					const double fx = minB_.x + (maxB_.x - minB_.x) * i / kDivs;
					const double fy = minB_.y + (maxB_.y - minB_.y) * i / kDivs;
					line3({ fx, minB_.y, minB_.z }, { fx, maxB_.y, minB_.z });
					line3({ minB_.x, fy, minB_.z }, { maxB_.x, fy, minB_.z });
				}
				for (int i = 1; i <= kDivs; ++i) {
					const double fz = minB_.z + (maxB_.z - minB_.z) * i / kDivs;
					line3({ minB_.x, minB_.y, fz }, { maxB_.x, minB_.y, fz });
					line3({ minB_.x, minB_.y, fz }, { minB_.x, maxB_.y, fz });
				}
			} else if (coordGridMode_ == CoordGridMode::Cylindrical) {
				const double cx0 = (minB_.x <= 0.0 && maxB_.x >= 0.0) ? 0.0 : 0.5 * (minB_.x + maxB_.x);
				const double cy0 = (minB_.y <= 0.0 && maxB_.y >= 0.0) ? 0.0 : 0.5 * (minB_.y + maxB_.y);
				const double rad = 0.5 * (std::max)(maxB_.x - minB_.x, maxB_.y - minB_.y);
				for (int ir = 1; ir <= 4; ++ir) {
					const double rr = rad * ir / 4.0;
					constexpr int kSegs = 48;
					for (int s = 0; s < kSegs; ++s) {
						const double a0 = kTwoPi * s / kSegs;
						const double a1 = kTwoPi * (s + 1) / kSegs;
						line3({ cx0 + rr * std::cos(a0), cy0 + rr * std::sin(a0), minB_.z },
							  { cx0 + rr * std::cos(a1), cy0 + rr * std::sin(a1), minB_.z });
					}
				}
				for (int sp = 0; sp < 12; ++sp) {
					const double a = kTwoPi * sp / 12.0;
					line3({ cx0, cy0, minB_.z }, { cx0 + rad * std::cos(a), cy0 + rad * std::sin(a), minB_.z });
				}
				line3({ cx0, cy0, minB_.z }, { cx0, cy0, maxB_.z });
			} else { // Spherical
				const double cx0 = (minB_.x <= 0.0 && maxB_.x >= 0.0) ? 0.0 : 0.5 * (minB_.x + maxB_.x);
				const double cy0 = (minB_.y <= 0.0 && maxB_.y >= 0.0) ? 0.0 : 0.5 * (minB_.y + maxB_.y);
				const double cz0 = (minB_.z <= 0.0 && maxB_.z >= 0.0) ? 0.0 : 0.5 * (minB_.z + maxB_.z);
				const double rad = 0.5 * (std::max)({ maxB_.x - minB_.x, maxB_.y - minB_.y, maxB_.z - minB_.z });
				constexpr int kSegs = 48;
				for (int s = 0; s < kSegs; ++s) {
					const double a0 = kTwoPi * s / kSegs;
					const double a1 = kTwoPi * (s + 1) / kSegs;
					// Equator XY + half-radius XY
					line3({ cx0 + rad * std::cos(a0), cy0 + rad * std::sin(a0), cz0 },
						  { cx0 + rad * std::cos(a1), cy0 + rad * std::sin(a1), cz0 });
					line3({ cx0 + 0.5 * rad * std::cos(a0), cy0 + 0.5 * rad * std::sin(a0), cz0 },
						  { cx0 + 0.5 * rad * std::cos(a1), cy0 + 0.5 * rad * std::sin(a1), cz0 });
					// Meridians XZ and YZ
					line3({ cx0 + rad * std::cos(a0), cy0, cz0 + rad * std::sin(a0) },
						  { cx0 + rad * std::cos(a1), cy0, cz0 + rad * std::sin(a1) });
					line3({ cx0, cy0 + rad * std::cos(a0), cz0 + rad * std::sin(a0) },
						  { cx0, cy0 + rad * std::cos(a1), cz0 + rad * std::sin(a1) });
				}
				line3({ cx0 - rad, cy0, cz0 }, { cx0 + rad, cy0, cz0 });
				line3({ cx0, cy0 - rad, cz0 }, { cx0, cy0 + rad, cz0 });
				line3({ cx0, cy0, cz0 - rad }, { cx0, cy0, cz0 + rad });
			}

			// Primary axes
			dc.SetPen(wxPen(axisCol, 1, wxPENSTYLE_SOLID));
			line3(c000, c100);
			line3(c000, c010);
			line3(c000, c001);

			wxFont tickF = GetFont();
			tickF.SetPointSize((std::max)(7, tickF.GetPointSize() - 2));
			dc.SetFont(tickF);
			dc.SetTextForeground(dark ? wxColour(160, 172, 192) : wxColour(82, 94, 112));
			const double tickDX = (maxB_.x - minB_.x) * 0.025;
			const double tickDY = (maxB_.y - minB_.y) * 0.025;
			for (int i = 0; i <= kDivs; ++i) {
				const double u = static_cast<double>(i) / kDivs;
				const double vx = minB_.x + (maxB_.x - minB_.x) * u;
				const double vy = minB_.y + (maxB_.y - minB_.y) * u;
				const double vz = minB_.z + (maxB_.z - minB_.z) * u;

				const Proj qx = project({ vx, minB_.y - tickDY, minB_.z }, sz, yaw, pitch);
				dc.DrawText(fmtCoord(vx), static_cast<int>(qx.sx) - 10, static_cast<int>(qx.sy) + 2);

				if (i > 0) {
					const Proj qy = project({ minB_.x - tickDX, vy, minB_.z }, sz, yaw, pitch);
					dc.DrawText(fmtCoord(vy), static_cast<int>(qy.sx) - 18, static_cast<int>(qy.sy) - 5);

					const Proj qz = project({ minB_.x - tickDX, minB_.y, vz }, sz, yaw, pitch);
					dc.DrawText(fmtCoord(vz), static_cast<int>(qz.sx) - 24, static_cast<int>(qz.sy) - 6);
				}
			}

			// Axis names
			wxFont axFont = GetFont();
			axFont.MakeBold();
			dc.SetFont(axFont);
			dc.SetTextForeground(ink);
			auto lbl3 = [&](const Vec3& p, const std::string& t) {
				const Proj q = project(p, sz, yaw, pitch);
				dc.DrawText(wxString::FromUTF8(t), static_cast<int>(q.sx) + 6, static_cast<int>(q.sy) - 8);
			};
			lbl3({ maxB_.x + tickDX * 2.0, minB_.y, minB_.z }, lx_);
			lbl3({ minB_.x, maxB_.y + tickDY * 2.0, minB_.z }, ly_);
			lbl3({ minB_.x, minB_.y, maxB_.z + (maxB_.z - minB_.z) * 0.06 }, lz_);

			// Collect all 3D geometry primitives sorted back-to-front (surfaces + curves + vectors + pins)
			struct DrawPrim {
				enum Type { Quad = 0, Seg, Arrow, Pin } type = Quad;
				double depth = 0.0;
				wxPoint2DDouble pts[4];
				wxColour fill;
				wxColour edge;
				int lineWidth = 1;
				wxPoint2DDouble p2; // Pin floor drop anchor
			};
			std::vector<DrawPrim> prims;
			size_t est = 0;
			for (const auto& l : layers_) {
				if (!l.visible || l.transparencyPct >= 100) continue;
				const size_t lnx = l.parametric ? l.nx : l.gx.size();
				const size_t lny = l.parametric ? l.ny : l.gy.size();
				if (lnx >= 2 && lny >= 2) est += (lnx - 1) * (lny - 1);
			}
			for (const auto& c : curves_) if (c.visible && c.transparencyPct < 100) est += c.pts.size();
			for (const auto& v : vectorLayers_) if (v.visible && v.transparencyPct < 100) est += v.arrows.size();
			est += pins_.size();
			prims.reserve(est);

			const wxColour edgeBase = dark ? wxColour(20, 24, 30) : wxColour(50, 60, 72);
			for (const auto& layer : layers_) {
				if (!layer.visible || layer.transparencyPct >= 100) continue;
				const size_t nx = layer.parametric ? layer.nx : layer.gx.size();
				const size_t ny = layer.parametric ? layer.ny : layer.gy.size();
				if (nx < 2 || ny < 2) continue;
				if (layer.parametric) {
					if (layer.px.size() != nx * ny || layer.py.size() != nx * ny || layer.pz.size() != nx * ny) continue;
				} else {
					if (layer.gz.size() != nx * ny) continue;
				}

				const auto& valsZ = layer.parametric ? layer.pz : layer.gz;
				double mMin = 1e18, mMax = -1e18;
				const bool hasCustomCol = (layer.gcol.size() == nx * ny);
				const auto& metric = hasCustomCol ? layer.gcol : valsZ;
				for (double v : metric) {
					if (!std::isfinite(v)) continue;
					mMin = (std::min)(mMin, v); mMax = (std::max)(mMax, v);
				}
				if (mMin >= mMax) { mMin -= 1.0; mMax += 1.0; }

				const unsigned char alpha = static_cast<unsigned char>(
					std::clamp<long>(std::lround(255.0 * (100 - layer.transparencyPct) / 100.0), 0L, 255L));
				const unsigned char edgeAlpha = static_cast<unsigned char>(
					(std::min<int>)(alpha, layer.transparencyPct > 0 ? 150 : 255));

				auto pointAt = [&](size_t r, size_t c) -> Vec3 {
					if (layer.parametric) {
						const size_t k = r * nx + c;
						return { layer.px[k], layer.py[k], layer.pz[k] };
					}
					return { layer.gx[c], layer.gy[r], layer.gz[r * nx + c] };
				};

				for (size_t r = 0; r + 1 < ny; ++r) {
					for (size_t c = 0; c + 1 < nx; ++c) {
						const size_t i00 = r * nx + c;
						const size_t i10 = r * nx + c + 1;
						const size_t i11 = (r + 1) * nx + c + 1;
						const size_t i01 = (r + 1) * nx + c;
						const Vec3 v00 = pointAt(r, c);
						const Vec3 v10 = pointAt(r, c + 1);
						const Vec3 v11 = pointAt(r + 1, c + 1);
						const Vec3 v01 = pointAt(r + 1, c);
						if (!std::isfinite(v00.x) || !std::isfinite(v00.y) || !std::isfinite(v00.z)
							|| !std::isfinite(v10.x) || !std::isfinite(v10.y) || !std::isfinite(v10.z)
							|| !std::isfinite(v11.x) || !std::isfinite(v11.y) || !std::isfinite(v11.z)
							|| !std::isfinite(v01.x) || !std::isfinite(v01.y) || !std::isfinite(v01.z)) continue;
						const Proj p00 = project(v00, sz, yaw, pitch);
						const Proj p10 = project(v10, sz, yaw, pitch);
						const Proj p11 = project(v11, sz, yaw, pitch);
						const Proj p01 = project(v01, sz, yaw, pitch);
						const double avgM = 0.25 * (metric[i00] + metric[i10] + metric[i11] + metric[i01]);
						const double normM = (avgM - mMin) / (mMax - mMin);
						const wxColour baseFill = layer.useCustomColor
							? shadedCustomColor(normM, layer.customColor)
							: heightColor(normM, layer.palette);

						DrawPrim dp;
						dp.type = DrawPrim::Quad;
						dp.pts[0] = wxPoint2DDouble(p00.sx, p00.sy);
						dp.pts[1] = wxPoint2DDouble(p10.sx, p10.sy);
						dp.pts[2] = wxPoint2DDouble(p11.sx, p11.sy);
						dp.pts[3] = wxPoint2DDouble(p01.sx, p01.sy);
						dp.depth = 0.25 * (p00.depth + p10.depth + p11.depth + p01.depth);
						dp.fill = wxColour(baseFill.Red(), baseFill.Green(), baseFill.Blue(), alpha);
						dp.edge = (shadeMode_ == ShadeMode::Wireframe)
							? dp.fill
							: wxColour(edgeBase.Red(), edgeBase.Green(), edgeBase.Blue(), edgeAlpha);
						prims.push_back(dp);
					}
				}
			}

			for (const auto& cl : curves_) {
				if (!cl.visible || cl.transparencyPct >= 100 || cl.pts.size() < 2) continue;
				const unsigned char alpha = static_cast<unsigned char>(
					std::clamp<long>(std::lround(255.0 * (100 - cl.transparencyPct) / 100.0), 0L, 255L));
				const wxColour col(cl.color.Red(), cl.color.Green(), cl.color.Blue(), alpha);
				for (size_t i = 1; i < cl.pts.size(); ++i) {
					const Vec3& a = cl.pts[i - 1], & b = cl.pts[i];
					if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z)
						|| !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) continue;
					const Proj pa = project(a, sz, yaw, pitch);
					const Proj pb = project(b, sz, yaw, pitch);
					DrawPrim dp;
					dp.type = DrawPrim::Seg;
					dp.pts[0] = wxPoint2DDouble(pa.sx, pa.sy);
					dp.pts[1] = wxPoint2DDouble(pb.sx, pb.sy);
					dp.depth = 0.5 * (pa.depth + pb.depth) + 0.002;
					dp.fill = col;
					dp.lineWidth = cl.width;
					prims.push_back(dp);
				}
			}

			for (const auto& vl : vectorLayers_) {
				if (!vl.visible || vl.transparencyPct >= 100) continue;
				const unsigned char alpha = static_cast<unsigned char>(
					std::clamp<long>(std::lround(255.0 * (100 - vl.transparencyPct) / 100.0), 0L, 255L));
				for (const auto& a : vl.arrows) {
					const Vec3 tip{ a.pos.x + a.dir.x * vl.arrowScale, a.pos.y + a.dir.y * vl.arrowScale, a.pos.z + a.dir.z * vl.arrowScale };
					const Proj p0 = project(a.pos, sz, yaw, pitch);
					const Proj p1 = project(tip, sz, yaw, pitch);
					DrawPrim dp;
					dp.type = DrawPrim::Arrow;
					dp.pts[0] = wxPoint2DDouble(p0.sx, p0.sy);
					dp.pts[1] = wxPoint2DDouble(p1.sx, p1.sy);
					dp.depth = 0.5 * (p0.depth + p1.depth) + 0.002;
					dp.fill = wxColour(a.color.Red(), a.color.Green(), a.color.Blue(), alpha);
					prims.push_back(dp);
				}
			}

			struct PinHud { wxString text; double sx, sy; wxColour col; };
			std::vector<PinHud> pinHuds;
			for (const auto& pin : pins_) {
				if (!pin.visible) continue;
				const Proj p = project(pin.pos, sz, yaw, pitch);
				const Proj pf = project({ pin.pos.x, pin.pos.y, minB_.z }, sz, yaw, pitch);
				DrawPrim dp;
				dp.type = DrawPrim::Pin;
				dp.pts[0] = wxPoint2DDouble(p.sx, p.sy);
				dp.p2 = wxPoint2DDouble(pf.sx, pf.sy);
				dp.depth = p.depth + 0.004;
				dp.fill = pin.color;
				dp.edge = ink;
				prims.push_back(dp);
				pinHuds.push_back({
					wxString::Format("%s (%s, %s, %s)", pin.name, fmtCoord(pin.pos.x), fmtCoord(pin.pos.y), fmtCoord(pin.pos.z)),
					p.sx, p.sy, pin.color
				});
			}

			if (!prims.empty()) {
				std::sort(prims.begin(), prims.end(), [](const DrawPrim& a, const DrawPrim& b) { return a.depth < b.depth; });
				std::unique_ptr<wxGraphicsContext> gc(makeGc ? makeGc() : nullptr);
				if (gc) {
					for (const auto& q : prims) {
						if (q.type == DrawPrim::Quad) {
							wxGraphicsPath path = gc->CreatePath();
							path.MoveToPoint(q.pts[0].m_x, q.pts[0].m_y);
							path.AddLineToPoint(q.pts[1].m_x, q.pts[1].m_y);
							path.AddLineToPoint(q.pts[2].m_x, q.pts[2].m_y);
							path.AddLineToPoint(q.pts[3].m_x, q.pts[3].m_y);
							path.CloseSubpath();
							if (shadeMode_ == ShadeMode::Wireframe) {
								gc->SetPen(wxPen(q.edge, 1));
								gc->StrokePath(path);
							} else if (shadeMode_ == ShadeMode::SmoothSolid) {
								gc->SetPen(*wxTRANSPARENT_PEN);
								gc->SetBrush(wxBrush(q.fill));
								gc->FillPath(path);
							} else {
								gc->SetPen(wxPen(q.edge, 1));
								gc->SetBrush(wxBrush(q.fill));
								gc->DrawPath(path);
							}
						} else if (q.type == DrawPrim::Seg) {
							gc->SetPen(wxPen(q.fill, q.lineWidth));
							gc->StrokeLine(q.pts[0].m_x, q.pts[0].m_y, q.pts[1].m_x, q.pts[1].m_y);
						} else if (q.type == DrawPrim::Arrow) {
							const double dx = q.pts[1].m_x - q.pts[0].m_x;
							const double dy = q.pts[1].m_y - q.pts[0].m_y;
							const double len = std::hypot(dx, dy);
							if (len > 2.5) {
								const double ux = dx / len, uy = dy / len;
								const double px = -uy, py = ux;
								const double hl = (std::min)(8.5, (std::max)(4.5, len * 0.34));
								const double hw = hl * 0.44;
								const double bx = q.pts[1].m_x - ux * hl * 0.72;
								const double by = q.pts[1].m_y - uy * hl * 0.72;
								gc->SetPen(wxPen(q.fill, 2));
								gc->StrokeLine(q.pts[0].m_x, q.pts[0].m_y, bx, by);
								wxGraphicsPath head = gc->CreatePath();
								head.MoveToPoint(q.pts[1].m_x, q.pts[1].m_y);
								head.AddLineToPoint(q.pts[1].m_x - ux * hl + px * hw, q.pts[1].m_y - uy * hl + py * hw);
								head.AddLineToPoint(q.pts[1].m_x - ux * hl - px * hw, q.pts[1].m_y - uy * hl - py * hw);
								head.CloseSubpath();
								gc->SetPen(*wxTRANSPARENT_PEN);
								gc->SetBrush(wxBrush(q.fill));
								gc->FillPath(head);
							} else {
								gc->SetPen(*wxTRANSPARENT_PEN);
								gc->SetBrush(wxBrush(q.fill));
								gc->DrawEllipse(q.pts[1].m_x - 2.0, q.pts[1].m_y - 2.0, 4.0, 4.0);
							}
						} else if (q.type == DrawPrim::Pin) {
							gc->SetPen(wxPen(wxColour(q.fill.Red(), q.fill.Green(), q.fill.Blue(), 160), 1, wxPENSTYLE_SHORT_DASH));
							gc->StrokeLine(q.p2.m_x, q.p2.m_y, q.pts[0].m_x, q.pts[0].m_y);
							gc->SetPen(wxPen(q.edge, 2));
							gc->SetBrush(wxBrush(q.fill));
							gc->DrawEllipse(q.pts[0].m_x - 5.0, q.pts[0].m_y - 5.0, 10.0, 10.0);
						}
					}
				} else {
					for (const auto& q : prims) {
						if (q.type == DrawPrim::Quad) {
							wxPoint ipts[4] = {
								{ static_cast<int>(q.pts[0].m_x), static_cast<int>(q.pts[0].m_y) },
								{ static_cast<int>(q.pts[1].m_x), static_cast<int>(q.pts[1].m_y) },
								{ static_cast<int>(q.pts[2].m_x), static_cast<int>(q.pts[2].m_y) },
								{ static_cast<int>(q.pts[3].m_x), static_cast<int>(q.pts[3].m_y) }
							};
							dc.SetPen(shadeMode_ == ShadeMode::SmoothSolid ? *wxTRANSPARENT_PEN : wxPen(q.edge, 1));
							dc.SetBrush(shadeMode_ == ShadeMode::Wireframe ? *wxTRANSPARENT_BRUSH : wxBrush(q.fill));
							dc.DrawPolygon(4, ipts);
						} else if (q.type == DrawPrim::Seg) {
							dc.SetPen(wxPen(q.fill, q.lineWidth));
							dc.DrawLine(static_cast<int>(q.pts[0].m_x), static_cast<int>(q.pts[0].m_y),
								static_cast<int>(q.pts[1].m_x), static_cast<int>(q.pts[1].m_y));
						} else if (q.type == DrawPrim::Arrow) {
							const double dx = q.pts[1].m_x - q.pts[0].m_x;
							const double dy = q.pts[1].m_y - q.pts[0].m_y;
							const double len = std::hypot(dx, dy);
							if (len > 2.5) {
								const double ux = dx / len, uy = dy / len;
								const double px = -uy, py = ux;
								const double hl = (std::min)(8.5, (std::max)(4.5, len * 0.34));
								const double hw = hl * 0.44;
								const double bx = q.pts[1].m_x - ux * hl * 0.72;
								const double by = q.pts[1].m_y - uy * hl * 0.72;
								dc.SetPen(wxPen(q.fill, 2));
								dc.DrawLine(static_cast<int>(q.pts[0].m_x), static_cast<int>(q.pts[0].m_y),
									static_cast<int>(bx), static_cast<int>(by));
								wxPoint tri[3] = {
									{ static_cast<int>(std::lround(q.pts[1].m_x)), static_cast<int>(std::lround(q.pts[1].m_y)) },
									{ static_cast<int>(std::lround(q.pts[1].m_x - ux * hl + px * hw)), static_cast<int>(std::lround(q.pts[1].m_y - uy * hl + py * hw)) },
									{ static_cast<int>(std::lround(q.pts[1].m_x - ux * hl - px * hw)), static_cast<int>(std::lround(q.pts[1].m_y - uy * hl - py * hw)) }
								};
								dc.SetPen(*wxTRANSPARENT_PEN);
								dc.SetBrush(wxBrush(q.fill));
								dc.DrawPolygon(3, tri);
							} else {
								dc.SetPen(*wxTRANSPARENT_PEN);
								dc.SetBrush(wxBrush(q.fill));
								dc.DrawCircle(static_cast<int>(q.pts[1].m_x), static_cast<int>(q.pts[1].m_y), 2);
							}
						} else if (q.type == DrawPrim::Pin) {
							dc.SetPen(wxPen(q.fill, 1, wxPENSTYLE_DOT));
							dc.DrawLine(static_cast<int>(q.p2.m_x), static_cast<int>(q.p2.m_y),
								static_cast<int>(q.pts[0].m_x), static_cast<int>(q.pts[0].m_y));
							dc.SetPen(wxPen(q.edge, 2));
							dc.SetBrush(wxBrush(q.fill));
							dc.DrawCircle(static_cast<int>(q.pts[0].m_x), static_cast<int>(q.pts[0].m_y), 5);
						}
					}
				}
			}

			// Pin labels drawn crisp over geometry
			if (!pinHuds.empty()) {
				wxFont pf = GetFont();
				pf.SetPointSize((std::max)(7, pf.GetPointSize() - 1));
				pf.MakeBold();
				dc.SetFont(pf);
				for (const auto& ph : pinHuds) {
					const int lx = static_cast<int>(ph.sx) + 8;
					const int ly = static_cast<int>(ph.sy) - 9;
					const wxSize tw = dc.GetTextExtent(ph.text);
					dc.SetPen(wxPen(ph.col, 1));
					dc.SetBrush(wxBrush(dark ? wxColour(18, 22, 28) : wxColour(255, 255, 255)));
					dc.DrawRectangle(lx - 3, ly - 1, tw.x + 6, tw.y + 2);
					dc.SetTextForeground(ink);
					dc.DrawText(ph.text, lx, ly);
				}
			}

			// Title top-left
			dc.SetTextForeground(ink);
			wxFont f = GetFont();
			f.MakeBold();
			dc.SetFont(f);
			if (!title_.empty()) dc.DrawText(title_, 10, 8);

			// Top-right toggleable legend
			wxFont smallF = GetFont();
			smallF.SetPointSize((std::max)(7, smallF.GetPointSize() - 1));
			dc.SetFont(smallF);
			const auto items = allLayers();
			if (showLegend_ && (!items.empty() || !pins_.empty())) {
				struct Entry { wxString text; wxColour col; bool vis; bool isPin; };
				std::vector<Entry> entries;
				for (const auto& it : items) {
					wxString txt = it.label;
					if (it.transparencyPct > 0) txt += wxString::Format(" (%d%% tr)", it.transparencyPct);
					entries.push_back({ txt, it.color, it.visible, false });
				}
				for (const auto& p : pins_) {
					entries.push_back({
						wxString::Format("%s (%s,%s,%s)", p.name, fmtCoord(p.pos.x), fmtCoord(p.pos.y), fmtCoord(p.pos.z)),
						p.color, p.visible, true
					});
				}
				int maxW = 0;
				for (const auto& e : entries) {
					maxW = (std::max)(maxW, dc.GetTextExtent(e.text).x);
				}
				const int maxBoxW = (std::max)(80, (sz.x * 46) / 100);
				const int boxW = (std::min)(maxBoxW, maxW + 28);
				const int boxH = static_cast<int>(entries.size()) * 16 + 8;
				const int bx = sz.x - boxW - 10;
				const int by = 10;
				dc.SetPen(wxPen(gridCol, 1));
				dc.SetBrush(wxBrush(dark ? wxColour(20, 24, 32) : wxColour(244, 247, 251)));
				dc.DrawRoundedRectangle(bx, by, boxW, boxH, 4);

				int ly = by + 5;
				for (const auto& e : entries) {
					dc.SetPen(wxPen(e.vis ? e.col : gridCol, 1));
					dc.SetBrush(e.vis ? wxBrush(e.col) : *wxTRANSPARENT_BRUSH);
					if (e.isPin) dc.DrawCircle(bx + 11, ly + 7, 4);
					else dc.DrawRectangle(bx + 6, ly + 2, 10, 10);
					dc.SetTextForeground(e.vis ? ink : gridCol);
					dc.SetClippingRegion(bx + 20, ly, (std::max)(1, boxW - 24), 16);
					dc.DrawText(e.text, bx + 22, ly);
					dc.DestroyClippingRegion();
					ly += 16;
				}
				dc.SetTextForeground(ink);
			}

			const int maxFooterW = (std::max)(60, sz.x - 42);
			static const char* kFooters[] = {
				"Drag: Rotate | Ctrl+Drag: Pan | Wheel: Zoom | X/Y/Z+Wheel: Axis | Dbl-Click: Reset | Right-Click: Menu",
				"Drag: Rotate | Ctrl+Drag: Pan | Wheel/X,Y,Z: Zoom | Right-Click: Menu",
				"Drag: Rot | Ctrl: Pan | Wheel: Zoom | Right-Click: Menu",
				"Right-Click: Menu"
			};
			wxString footer = kFooters[3];
			for (const char* cand : kFooters) {
				if (dc.GetTextExtent(cand).x <= maxFooterW) {
					footer = cand;
					break;
				}
			}
			const int fy = sz.y - 20;
			dc.SetTextForeground(dark ? wxColour(160, 172, 192) : wxColour(90, 102, 120));
			dc.DrawText(footer, 10, fy);
			const wxSize fw = dc.GetTextExtent(footer);

			// Circled 'i' info button immediately after the word "Menu"
			const int icx = 10 + fw.x + 12;
			const int icy = fy + fw.y / 2;
			const int ir = 7;
			infoRect_ = wxRect(icx - ir - 3, icy - ir - 3, (ir + 3) * 2, (ir + 3) * 2);
			dc.SetPen(wxPen(accent_, 1));
			dc.SetBrush(wxBrush(dark ? wxColour(34, 42, 56) : wxColour(232, 239, 250)));
			dc.DrawCircle(icx, icy, ir);
			wxFont infoF = smallF;
			infoF.MakeBold();
			dc.SetFont(infoF);
			dc.SetTextForeground(accent_);
			const wxSize iw = dc.GetTextExtent("i");
			dc.DrawText("i", icx - iw.x / 2, icy - iw.y / 2);

			int extraX = icx + ir + 8;
			dc.SetFont(smallF);
			if ((std::abs(zoomX_ - 1.0) > 0.01 || std::abs(zoomY_ - 1.0) > 0.01 || std::abs(zoomZ_ - 1.0) > 0.01) && extraX + 40 < sz.x) {
				const wxString axTxt = wxString::Format("| Scale X:%.2g Y:%.2g Z:%.2g", zoomX_, zoomY_, zoomZ_);
				dc.SetTextForeground(dark ? wxColour(160, 172, 192) : wxColour(90, 102, 120));
				dc.DrawText(axTxt, extraX, fy);
				extraX += dc.GetTextExtent(axTxt).x + 6;
			}
			if (autoRotMode_ != AutoRotMode::Off && extraX + 40 < sz.x) {
				dc.SetTextForeground(accent_);
				dc.DrawText("| [AUTOROTATE ON]", extraX, fy);
			}
		}

#ifdef SHOWCASE_HAS_MATH_OPENCV
		void paintWithOpenCv(wxDC& dc, const wxSize& sz, bool dark,
			const wxColour& canvasBg, const wxColour& gridCol,
			const wxColour& axisCol, const wxColour& ink) {
			if (sz.x < 40 || sz.y < 40) {
				dc.SetBackground(wxBrush(canvasBg));
				dc.Clear();
				return;
			}
			auto toBgr = [](const wxColour& c) -> cv::Scalar {
				return cv::Scalar(c.Blue(), c.Green(), c.Red());
			};
			auto toPt = [](double x, double y) -> cv::Point {
				return cv::Point(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
			};

			cv::Mat img(sz.y, sz.x, CV_8UC3, toBgr(canvasBg));
			const double yaw = yawDeg_ * (kPi / 180.0);
			const double pitch = pitchDeg_ * (kPi / 180.0);

			auto line3 = [&](const Vec3& a, const Vec3& b, const cv::Scalar& col, int thick) {
				const Proj pa = project(a, sz, yaw, pitch), pb = project(b, sz, yaw, pitch);
				cv::line(img, toPt(pa.sx, pa.sy), toPt(pb.sx, pb.sy), col, thick, cv::LINE_AA);
			};

			static constexpr int kDivs = 5;
			const cv::Scalar cvGrid = toBgr(gridCol);
			const cv::Scalar cvAxis = toBgr(axisCol);
			const cv::Scalar cvInk = toBgr(ink);

			if (coordGridMode_ == CoordGridMode::Cartesian) {
				for (int i = 0; i <= kDivs; ++i) {
					const double fx = minB_.x + (maxB_.x - minB_.x) * i / kDivs;
					const double fy = minB_.y + (maxB_.y - minB_.y) * i / kDivs;
					line3({ fx, minB_.y, minB_.z }, { fx, maxB_.y, minB_.z }, cvGrid, 1);
					line3({ minB_.x, fy, minB_.z }, { maxB_.x, fy, minB_.z }, cvGrid, 1);
				}
				for (int i = 1; i <= kDivs; ++i) {
					const double fz = minB_.z + (maxB_.z - minB_.z) * i / kDivs;
					line3({ minB_.x, minB_.y, fz }, { maxB_.x, minB_.y, fz }, cvGrid, 1);
					line3({ minB_.x, minB_.y, fz }, { minB_.x, maxB_.y, fz }, cvGrid, 1);
				}
			} else if (coordGridMode_ == CoordGridMode::Cylindrical) {
				const double cx0 = (minB_.x <= 0.0 && maxB_.x >= 0.0) ? 0.0 : 0.5 * (minB_.x + maxB_.x);
				const double cy0 = (minB_.y <= 0.0 && maxB_.y >= 0.0) ? 0.0 : 0.5 * (minB_.y + maxB_.y);
				const double rad = 0.5 * (std::max)(maxB_.x - minB_.x, maxB_.y - minB_.y);
				for (int ir = 1; ir <= 4; ++ir) {
					const double rr = rad * ir / 4.0;
					constexpr int kSegs = 48;
					for (int s = 0; s < kSegs; ++s) {
						const double a0 = kTwoPi * s / kSegs, a1 = kTwoPi * (s + 1) / kSegs;
						line3({ cx0 + rr * std::cos(a0), cy0 + rr * std::sin(a0), minB_.z },
							  { cx0 + rr * std::cos(a1), cy0 + rr * std::sin(a1), minB_.z }, cvGrid, 1);
					}
				}
				for (int sp = 0; sp < 12; ++sp) {
					const double a = kTwoPi * sp / 12.0;
					line3({ cx0, cy0, minB_.z }, { cx0 + rad * std::cos(a), cy0 + rad * std::sin(a), minB_.z }, cvGrid, 1);
				}
			} else {
				const double cx0 = 0.5 * (minB_.x + maxB_.x);
				const double cy0 = 0.5 * (minB_.y + maxB_.y);
				const double cz0 = 0.5 * (minB_.z + maxB_.z);
				const double rad = 0.5 * (std::max)({ maxB_.x - minB_.x, maxB_.y - minB_.y, maxB_.z - minB_.z });
				constexpr int kSegs = 48;
				for (int lat = -2; lat <= 2; ++lat) {
					const double phi = lat * (kPi / 6.0);
					const double rr = rad * std::cos(phi);
					const double zz = cz0 + rad * std::sin(phi);
					for (int s = 0; s < kSegs; ++s) {
						const double a0 = kTwoPi * s / kSegs, a1 = kTwoPi * (s + 1) / kSegs;
						line3({ cx0 + rr * std::cos(a0), cy0 + rr * std::sin(a0), zz },
							  { cx0 + rr * std::cos(a1), cy0 + rr * std::sin(a1), zz }, cvGrid, 1);
					}
				}
				for (int lon = 0; lon < 6; ++lon) {
					const double th = lon * (kPi / 6.0);
					for (int s = 0; s < kSegs; ++s) {
						const double p0 = kTwoPi * s / kSegs, p1 = kTwoPi * (s + 1) / kSegs;
						line3({ cx0 + rad * std::cos(p0) * std::cos(th), cy0 + rad * std::cos(p0) * std::sin(th), cz0 + rad * std::sin(p0) },
							  { cx0 + rad * std::cos(p1) * std::cos(th), cy0 + rad * std::cos(p1) * std::sin(th), cz0 + rad * std::sin(p1) }, cvGrid, 1);
					}
				}
			}

			// Bounding box & primary axes
			const Vec3 c000{ minB_.x, minB_.y, minB_.z }, c100{ maxB_.x, minB_.y, minB_.z };
			const Vec3 c010{ minB_.x, maxB_.y, minB_.z }, c001{ minB_.x, minB_.y, maxB_.z };
			line3(c000, c100, cvAxis, 1);
			line3(c000, c010, cvAxis, 1);
			line3(c000, c001, cvAxis, 1);
			line3(c100, { maxB_.x, maxB_.y, minB_.z }, cvAxis, 1);
			line3(c010, { maxB_.x, maxB_.y, minB_.z }, cvAxis, 1);
			line3(c001, { maxB_.x, minB_.y, maxB_.z }, cvAxis, 1);
			line3(c001, { minB_.x, maxB_.y, maxB_.z }, cvAxis, 1);
			line3(c100, { maxB_.x, minB_.y, maxB_.z }, cvAxis, 1);
			line3(c010, { minB_.x, maxB_.y, maxB_.z }, cvAxis, 1);

			struct CvAxisLabel { wxString text; int x; int y; };
			std::vector<CvAxisLabel> axisLabels;
			const double tickDX = (maxB_.x - minB_.x) * 0.03;
			const double tickDY = (maxB_.y - minB_.y) * 0.03;
			for (int i = 0; i <= kDivs; ++i) {
				const double u = static_cast<double>(i) / kDivs;
				const double vx = minB_.x + (maxB_.x - minB_.x) * u;
				const double vy = minB_.y + (maxB_.y - minB_.y) * u;
				const double vz = minB_.z + (maxB_.z - minB_.z) * u;
				const Proj qx = project({ vx, minB_.y - tickDY, minB_.z }, sz, yaw, pitch);
				axisLabels.push_back({ fmtCoord(vx), static_cast<int>(std::lround(qx.sx)) - 10, static_cast<int>(std::lround(qx.sy)) + 2 });
				if (i > 0) {
					const Proj qy = project({ minB_.x - tickDX, vy, minB_.z }, sz, yaw, pitch);
					axisLabels.push_back({ fmtCoord(vy), static_cast<int>(std::lround(qy.sx)) - 20, static_cast<int>(std::lround(qy.sy)) - 6 });
					const Proj qz = project({ minB_.x - tickDX, minB_.y, vz }, sz, yaw, pitch);
					axisLabels.push_back({ fmtCoord(vz), static_cast<int>(std::lround(qz.sx)) - 24, static_cast<int>(std::lround(qz.sy)) - 6 });
				}
			}
			auto lbl3 = [&](const Vec3& p, const std::string& t) {
				const Proj q = project(p, sz, yaw, pitch);
				axisLabels.push_back({ wxString::FromUTF8(t), static_cast<int>(std::lround(q.sx)) + 6, static_cast<int>(std::lround(q.sy)) - 6 });
			};
			lbl3({ maxB_.x + tickDX * 2.0, minB_.y, minB_.z }, lx_);
			lbl3({ minB_.x, maxB_.y + tickDY * 2.0, minB_.z }, ly_);
			lbl3({ minB_.x, minB_.y, maxB_.z + (maxB_.z - minB_.z) * 0.06 }, lz_);

			// Bake crisp wxWidgets axis labels onto the base canvas before drawing 3D geometry
			// so opaque 3D surfaces occlude coordinates behind them (matching native wxWidgets).
			if (!axisLabels.empty()) {
				cv::Mat rgbBase;
				cv::cvtColor(img, rgbBase, cv::COLOR_BGR2RGB);
				if (!rgbBase.isContinuous()) rgbBase = rgbBase.clone();
				wxImage baseImg(rgbBase.cols, rgbBase.rows, rgbBase.data, true);
				wxBitmap baseBmp(baseImg);
				{
					wxMemoryDC memDc(baseBmp);
					wxFont af = GetFont();
					af.SetPointSize((std::max)(7, af.GetPointSize() - 2));
					memDc.SetFont(af);
					memDc.SetTextForeground(ink);
					for (const auto& al : axisLabels) {
						memDc.DrawText(al.text, al.x, al.y);
					}
					memDc.SelectObject(wxNullBitmap);
				}
				wxImage bakedImg = baseBmp.ConvertToImage();
				if (bakedImg.IsOk() && bakedImg.GetData() &&
					bakedImg.GetWidth() == sz.x && bakedImg.GetHeight() == sz.y) {
					cv::Mat bakedRgb(sz.y, sz.x, CV_8UC3, bakedImg.GetData());
					cv::cvtColor(bakedRgb, img, cv::COLOR_RGB2BGR);
				}
			}

			struct CvPrim {
				enum Type { Quad = 0, Seg, Arrow, Pin } type = Quad;
				double depth = 0.0;
				cv::Point pts[4];
				cv::Point p2;
				cv::Scalar fill;
				cv::Scalar edge;
				unsigned char alpha = 255;
				int lineWidth = 1;
			};
			std::vector<CvPrim> prims;
			const wxColour edgeBase = dark ? wxColour(20, 24, 30) : wxColour(50, 60, 72);

			for (const auto& layer : layers_) {
				if (!layer.visible || layer.transparencyPct >= 100) continue;
				const size_t nx = layer.parametric ? layer.nx : layer.gx.size();
				const size_t ny = layer.parametric ? layer.ny : layer.gy.size();
				if (nx < 2 || ny < 2) continue;
				if (layer.parametric) {
					if (layer.px.size() != nx * ny || layer.py.size() != nx * ny || layer.pz.size() != nx * ny) continue;
				} else {
					if (layer.gz.size() != nx * ny) continue;
				}
				const auto& valsZ = layer.parametric ? layer.pz : layer.gz;
				const bool hasCustomCol = (layer.gcol.size() == nx * ny);
				const auto& metric = hasCustomCol ? layer.gcol : valsZ;
				double mMin = 1e18, mMax = -1e18;
				for (double v : metric) {
					if (!std::isfinite(v)) continue;
					mMin = (std::min)(mMin, v); mMax = (std::max)(mMax, v);
				}
				if (mMin >= mMax) { mMin -= 1.0; mMax += 1.0; }
				const unsigned char alpha = static_cast<unsigned char>(
					std::clamp<long>(std::lround(255.0 * (100 - layer.transparencyPct) / 100.0), 0L, 255L));
				auto pointAt = [&](size_t r, size_t c) -> Vec3 {
					if (layer.parametric) {
						const size_t k = r * nx + c;
						return { layer.px[k], layer.py[k], layer.pz[k] };
					}
					return { layer.gx[c], layer.gy[r], layer.gz[r * nx + c] };
				};
				for (size_t r = 0; r + 1 < ny; ++r) {
					for (size_t c = 0; c + 1 < nx; ++c) {
						const size_t i00 = r * nx + c, i10 = r * nx + c + 1, i11 = (r + 1) * nx + c + 1, i01 = (r + 1) * nx + c;
						const Vec3 v00 = pointAt(r, c), v10 = pointAt(r, c + 1), v11 = pointAt(r + 1, c + 1), v01 = pointAt(r + 1, c);
						if (!std::isfinite(v00.x) || !std::isfinite(v00.y) || !std::isfinite(v00.z)
							|| !std::isfinite(v10.x) || !std::isfinite(v10.y) || !std::isfinite(v10.z)
							|| !std::isfinite(v11.x) || !std::isfinite(v11.y) || !std::isfinite(v11.z)
							|| !std::isfinite(v01.x) || !std::isfinite(v01.y) || !std::isfinite(v01.z)) continue;
						const Proj p00 = project(v00, sz, yaw, pitch), p10 = project(v10, sz, yaw, pitch);
						const Proj p11 = project(v11, sz, yaw, pitch), p01 = project(v01, sz, yaw, pitch);
						const double avgM = 0.25 * (metric[i00] + metric[i10] + metric[i11] + metric[i01]);
						const double normM = (avgM - mMin) / (mMax - mMin);
						const wxColour baseFill = layer.useCustomColor
							? shadedCustomColor(normM, layer.customColor)
							: heightColor(normM, layer.palette);
						CvPrim dp;
						dp.type = CvPrim::Quad;
						dp.pts[0] = toPt(p00.sx, p00.sy); dp.pts[1] = toPt(p10.sx, p10.sy);
						dp.pts[2] = toPt(p11.sx, p11.sy); dp.pts[3] = toPt(p01.sx, p01.sy);
						dp.depth = 0.25 * (p00.depth + p10.depth + p11.depth + p01.depth);
						dp.fill = toBgr(baseFill);
						dp.edge = (shadeMode_ == ShadeMode::Wireframe) ? dp.fill : toBgr(edgeBase);
						dp.alpha = alpha;
						prims.push_back(dp);
					}
				}
			}

			for (const auto& cl : curves_) {
				if (!cl.visible || cl.transparencyPct >= 100 || cl.pts.size() < 2) continue;
				const cv::Scalar col = toBgr(cl.color);
				for (size_t i = 1; i < cl.pts.size(); ++i) {
					const Vec3& a = cl.pts[i - 1], & b = cl.pts[i];
					if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(a.z)
						|| !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.z)) continue;
					const Proj pa = project(a, sz, yaw, pitch), pb = project(b, sz, yaw, pitch);
					CvPrim dp;
					dp.type = CvPrim::Seg;
					dp.pts[0] = toPt(pa.sx, pa.sy); dp.pts[1] = toPt(pb.sx, pb.sy);
					dp.depth = 0.5 * (pa.depth + pb.depth) + 0.002;
					dp.fill = col;
					dp.lineWidth = cl.width;
					prims.push_back(dp);
				}
			}

			for (const auto& vl : vectorLayers_) {
				if (!vl.visible || vl.transparencyPct >= 100) continue;
				for (const auto& a : vl.arrows) {
					const Vec3 tip{ a.pos.x + a.dir.x * vl.arrowScale, a.pos.y + a.dir.y * vl.arrowScale, a.pos.z + a.dir.z * vl.arrowScale };
					const Proj p0 = project(a.pos, sz, yaw, pitch), p1 = project(tip, sz, yaw, pitch);
					CvPrim dp;
					dp.type = CvPrim::Arrow;
					dp.pts[0] = toPt(p0.sx, p0.sy); dp.pts[1] = toPt(p1.sx, p1.sy);
					dp.depth = 0.5 * (p0.depth + p1.depth) + 0.002;
					dp.fill = toBgr(a.color);
					prims.push_back(dp);
				}
			}

			struct PinHud { std::string text; cv::Point pt; cv::Scalar col; };
			std::vector<PinHud> pinHuds;
			for (const auto& pin : pins_) {
				if (!pin.visible) continue;
				const Proj p = project(pin.pos, sz, yaw, pitch);
				const Proj pf = project({ pin.pos.x, pin.pos.y, minB_.z }, sz, yaw, pitch);
				CvPrim dp;
				dp.type = CvPrim::Pin;
				dp.pts[0] = toPt(p.sx, p.sy); dp.p2 = toPt(pf.sx, pf.sy);
				dp.depth = p.depth + 0.004;
				dp.fill = toBgr(pin.color);
				dp.edge = cvInk;
				prims.push_back(dp);
				pinHuds.push_back({
					wxString::Format("%s (%s, %s, %s)", pin.name, fmtCoord(pin.pos.x), fmtCoord(pin.pos.y), fmtCoord(pin.pos.z)).ToStdString(),
					dp.pts[0], dp.fill
				});
			}

			if (!prims.empty()) {
				std::sort(prims.begin(), prims.end(), [](const CvPrim& a, const CvPrim& b) { return a.depth < b.depth; });
				for (const auto& q : prims) {
					if (q.type == CvPrim::Quad) {
						std::vector<cv::Point> poly = { q.pts[0], q.pts[1], q.pts[2], q.pts[3] };
						if (shadeMode_ == ShadeMode::Wireframe) {
							cv::polylines(img, poly, true, q.edge, 1, cv::LINE_AA);
						} else {
							if (q.alpha >= 250) {
								cv::fillConvexPoly(img, poly, q.fill, cv::LINE_AA);
							} else {
								int minX = img.cols, minY = img.rows, maxX = -1, maxY = -1;
								for (const auto& pt : poly) {
									minX = (std::min)(minX, pt.x); minY = (std::min)(minY, pt.y);
									maxX = (std::max)(maxX, pt.x); maxY = (std::max)(maxY, pt.y);
								}
								minX = (std::max)(0, minX); minY = (std::max)(0, minY);
								maxX = (std::min)(img.cols - 1, maxX); maxY = (std::min)(img.rows - 1, maxY);
								if (maxX >= minX && maxY >= minY) {
									const cv::Rect bb(minX, minY, maxX - minX + 1, maxY - minY + 1);
									cv::Mat roi = img(bb);
									cv::Mat ov = roi.clone();
									std::vector<cv::Point> locPoly;
									for (const auto& pt : poly) locPoly.emplace_back(pt.x - bb.x, pt.y - bb.y);
									cv::fillConvexPoly(ov, locPoly, q.fill, cv::LINE_AA);
									const double a = q.alpha / 255.0;
									cv::addWeighted(ov, a, roi, 1.0 - a, 0.0, roi);
								}
							}
							if (shadeMode_ == ShadeMode::ShadedEdges) {
								cv::polylines(img, poly, true, q.edge, 1, cv::LINE_AA);
							}
						}
					} else if (q.type == CvPrim::Seg) {
						cv::line(img, q.pts[0], q.pts[1], q.fill, q.lineWidth, cv::LINE_AA);
					} else if (q.type == CvPrim::Arrow) {
						cv::arrowedLine(img, q.pts[0], q.pts[1], q.fill, 2, cv::LINE_AA, 0, 0.28);
					} else if (q.type == CvPrim::Pin) {
						cv::line(img, q.p2, q.pts[0], q.fill, 1, cv::LINE_AA);
						cv::circle(img, q.pts[0], 5, q.fill, -1, cv::LINE_AA);
						cv::circle(img, q.pts[0], 5, q.edge, 2, cv::LINE_AA);
					}
				}
			}

			cv::Mat rgb;
			cv::cvtColor(img, rgb, cv::COLOR_BGR2RGB);
			if (!rgb.isContinuous()) rgb = rgb.clone();
			wxImage wxImg(rgb.cols, rgb.rows, rgb.data, true);
			wxBitmap bmp(wxImg);
			dc.DrawBitmap(bmp, 0, 0, false);

			// Pin labels drawn crisp over geometry with contrasting background boxes
			if (!pinHuds.empty()) {
				wxFont pf = GetFont();
				pf.SetPointSize((std::max)(7, pf.GetPointSize() - 1));
				pf.MakeBold();
				dc.SetFont(pf);
				for (const auto& ph : pinHuds) {
					const int lx = ph.pt.x + 8;
					const int ly = ph.pt.y - 9;
					const wxString ptxt = wxString::FromUTF8(ph.text);
					const wxSize tw = dc.GetTextExtent(ptxt);
					dc.SetPen(wxPen(wxColour(static_cast<unsigned char>(ph.col[2]), static_cast<unsigned char>(ph.col[1]), static_cast<unsigned char>(ph.col[0])), 1));
					dc.SetBrush(wxBrush(dark ? wxColour(18, 22, 28) : wxColour(255, 255, 255)));
					dc.DrawRectangle(lx - 3, ly - 1, tw.x + 6, tw.y + 2);
					dc.SetTextForeground(ink);
					dc.DrawText(ptxt, lx, ly);
				}
			}

			// Overlay crisp wxWidgets title, legend, and footer/info button
			dc.SetTextForeground(ink);
			wxFont f = GetFont();
			f.MakeBold();
			dc.SetFont(f);
			const wxString hdrTitle = title_.empty() ? wxString("[OpenCV cv::Mat]") : (title_ + " [OpenCV cv::Mat]");
			dc.DrawText(hdrTitle, 10, 8);

			wxFont smallF = GetFont();
			smallF.SetPointSize((std::max)(7, smallF.GetPointSize() - 1));
			dc.SetFont(smallF);
			const auto items = allLayers();
			if (showLegend_ && (!items.empty() || !pins_.empty())) {
				struct Entry { wxString text; wxColour col; bool vis; bool isPin; };
				std::vector<Entry> entries;
				for (const auto& it : items) {
					wxString txt = it.label;
					if (it.transparencyPct > 0) txt += wxString::Format(" (%d%% tr)", it.transparencyPct);
					entries.push_back({ txt, it.color, it.visible, false });
				}
				for (const auto& p : pins_) {
					entries.push_back({
						wxString::Format("%s (%s,%s,%s)", p.name, fmtCoord(p.pos.x), fmtCoord(p.pos.y), fmtCoord(p.pos.z)),
						p.color, p.visible, true
					});
				}
				int maxW = 0;
				for (const auto& e : entries) maxW = (std::max)(maxW, dc.GetTextExtent(e.text).x);
				const int maxBoxW = (std::max)(80, (sz.x * 46) / 100);
				const int boxW = (std::min)(maxBoxW, maxW + 28);
				const int boxH = static_cast<int>(entries.size()) * 16 + 8;
				const int bx = sz.x - boxW - 10;
				const int by = 10;
				dc.SetPen(wxPen(gridCol, 1));
				dc.SetBrush(wxBrush(dark ? wxColour(20, 24, 32) : wxColour(244, 247, 251)));
				dc.DrawRoundedRectangle(bx, by, boxW, boxH, 4);

				int ly = by + 5;
				for (const auto& e : entries) {
					dc.SetPen(wxPen(e.vis ? e.col : gridCol, 1));
					dc.SetBrush(e.vis ? wxBrush(e.col) : *wxTRANSPARENT_BRUSH);
					if (e.isPin) dc.DrawCircle(bx + 11, ly + 7, 4);
					else dc.DrawRectangle(bx + 6, ly + 2, 10, 10);
					dc.SetTextForeground(e.vis ? ink : gridCol);
					dc.SetClippingRegion(bx + 20, ly, (std::max)(1, boxW - 24), 16);
					dc.DrawText(e.text, bx + 22, ly);
					dc.DestroyClippingRegion();
					ly += 16;
				}
				dc.SetTextForeground(ink);
			}

			const int maxFooterW = (std::max)(60, sz.x - 42);
			static const char* kFooters[] = {
				"Drag: Rotate | Ctrl+Drag: Pan | Wheel: Zoom | X/Y/Z+Wheel: Axis | Dbl-Click: Reset | Right-Click: Menu",
				"Drag: Rotate | Ctrl+Drag: Pan | Wheel/X,Y,Z: Zoom | Right-Click: Menu",
				"Drag: Rot | Ctrl: Pan | Wheel: Zoom | Right-Click: Menu",
				"Right-Click: Menu"
			};
			wxString footer = kFooters[3];
			for (const char* cand : kFooters) {
				if (dc.GetTextExtent(cand).x <= maxFooterW) {
					footer = cand;
					break;
				}
			}
			const int fy = sz.y - 20;
			dc.SetTextForeground(dark ? wxColour(160, 172, 192) : wxColour(90, 102, 120));
			dc.DrawText(footer, 10, fy);
			const wxSize fw = dc.GetTextExtent(footer);
			const int icx = 10 + fw.x + 12, icy = fy + fw.y / 2, ir = 7;
			infoRect_ = wxRect(icx - ir - 3, icy - ir - 3, (ir + 3) * 2, (ir + 3) * 2);
			dc.SetPen(wxPen(accent_, 1));
			dc.SetBrush(wxBrush(dark ? wxColour(34, 42, 56) : wxColour(232, 239, 250)));
			dc.DrawCircle(icx, icy, ir);
			wxFont infoF = smallF; infoF.MakeBold(); dc.SetFont(infoF);
			dc.SetTextForeground(accent_);
			const wxSize iw = dc.GetTextExtent("i");
			dc.DrawText("i", icx - iw.x / 2, icy - iw.y / 2);

			int extraX = icx + ir + 8;
			dc.SetFont(smallF);
			if ((std::abs(zoomX_ - 1.0) > 0.01 || std::abs(zoomY_ - 1.0) > 0.01 || std::abs(zoomZ_ - 1.0) > 0.01) && extraX + 40 < sz.x) {
				const wxString axTxt = wxString::Format("| Scale X:%.2g Y:%.2g Z:%.2g", zoomX_, zoomY_, zoomZ_);
				dc.SetTextForeground(dark ? wxColour(160, 172, 192) : wxColour(90, 102, 120));
				dc.DrawText(axTxt, extraX, fy);
				extraX += dc.GetTextExtent(axTxt).x + 6;
			}
			if (autoRotMode_ != AutoRotMode::Off && extraX + 40 < sz.x) {
				dc.SetTextForeground(accent_);
				dc.DrawText("| [AUTOROTATE ON]", extraX, fy);
			}
		}
#endif // SHOWCASE_HAS_MATH_OPENCV

		wxColour accent_;
		bool useOpenCv_ = false;
		double yawDeg_ = 38.0, pitchDeg_ = 28.0, zoom_ = 1.0, panX_ = 0.0, panY_ = 0.0;
		double zoomX_ = 1.0, zoomY_ = 1.0, zoomZ_ = 1.0;
		bool dragging_ = false, panDragging_ = false, showLegend_ = true, detached_ = false;
		ShadeMode shadeMode_ = ShadeMode::ShadedEdges;
		CoordGridMode coordGridMode_ = CoordGridMode::Cartesian;
		AutoRotMode autoRotMode_ = AutoRotMode::Off;
		double autoYawSpeed_ = 36.0, autoPitchSpeed_ = 14.0;
		int autoPitchDir_ = 1;
		wxTimer autoRotTimer_;
		wxPoint lastMouse_;
		wxRect infoRect_;
		wxString title_;
		std::string lx_ = "X", ly_ = "Y", lz_ = "Z";
		Vec3 minB_{ -1, -1, -1 }, maxB_{ 1, 1, 1 };
		int nextPalette_ = 0;
		std::vector<SurfaceLayer> layers_;
		std::vector<CurveLayer> curves_;
		std::vector<VectorLayer> vectorLayers_;
		std::vector<PinPoint3D> pins_;

		// Design rules for Math3DCanvas:
		// 1. All graph tool windows MUST be non-blocking (modeless / float-on-parent) so users can rotate/pan/zoom live.
		// 2. Whenever future 3D shortcuts or interactive features are added, list them in showHelpWindow().
		wxDialog* addPinDlg_ = nullptr;
		wxDialog* removePinDlg_ = nullptr;
		wxDialog* transparencyDlg_ = nullptr;
		wxDialog* surfaceOpsDlg_ = nullptr;
		wxDialog* autoRotDlg_ = nullptr;
		wxDialog* axisZoomDlg_ = nullptr;
		wxFrame* helpFrame_ = nullptr;
		std::function<void()> refreshTransDlgFn_;
		std::function<void()> refreshOpsDlgFn_;
		std::function<void()> refreshRemPinDlgFn_;
		std::function<void()> refreshAxisZoomFn_;
	};

	// Lightweight 2D Plotter fallback when wxGraph is disabled
	class Fallback2DPlot : public wxPanel {
	public:
		struct Series {
			wxString name;
			wxColour color;
			std::vector<std::pair<double, double>> pts;
			bool pointsOnly = false;
		};
		explicit Fallback2DPlot(wxWindow* p)
			: wxPanel(p, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE | wxFULL_REPAINT_ON_RESIZE) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			Bind(wxEVT_PAINT, &Fallback2DPlot::onPaint, this);
			Bind(wxEVT_SIZE, [this](wxSizeEvent& e) { Refresh(false); e.Skip(); });
		}
		void setUseOpenCv(bool on) { useOpenCv_ = on; Refresh(false); }
		void setSeries(std::vector<Series> s) { series_ = std::move(s); Refresh(false); }
		void appendSeries(std::vector<Series> extra) {
			for (auto& e : extra) series_.push_back(std::move(e));
			Refresh(false);
		}
	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxColour bg = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const wxSize sz = GetClientSize();
			if (sz.x < 40 || sz.y < 40 || series_.empty()) {
				dc.SetBackground(wxBrush(bg));
				dc.Clear();
				return;
			}
			double xmin = 1e18, xmax = -1e18, ymin = 1e18, ymax = -1e18;
			for (const auto& s : series_) {
				for (const auto& pt : s.pts) {
					if (!std::isfinite(pt.first) || !std::isfinite(pt.second)) continue;
					xmin = (std::min)(xmin, pt.first); xmax = (std::max)(xmax, pt.first);
					ymin = (std::min)(ymin, pt.second); ymax = (std::max)(ymax, pt.second);
				}
			}
			if (xmin >= xmax || ymin >= ymax) {
				dc.SetBackground(wxBrush(bg));
				dc.Clear();
				return;
			}
			const int pad = 30;
			auto mapX = [&](double x) { return pad + static_cast<int>((x - xmin) / (xmax - xmin) * (sz.x - 2 * pad)); };
			auto mapY = [&](double y) { return sz.y - pad - static_cast<int>((y - ymin) / (ymax - ymin) * (sz.y - 2 * pad)); };

#ifdef SHOWCASE_HAS_MATH_OPENCV
			if (useOpenCv_) {
				cv::Mat img(sz.y, sz.x, CV_8UC3, cv::Scalar(bg.Blue(), bg.Green(), bg.Red()));
				const cv::Scalar grid(140, 128, 120);
				if (ymin < 0.0 && ymax > 0.0) cv::line(img, { pad, mapY(0) }, { sz.x - pad, mapY(0) }, grid, 1, cv::LINE_AA);
				if (xmin < 0.0 && xmax > 0.0) cv::line(img, { mapX(0), pad }, { mapX(0), sz.y - pad }, grid, 1, cv::LINE_AA);
				struct CvLegendItem { wxString text; int x; wxColour col; };
				std::vector<CvLegendItem> legendItems;
				int lx = 10;
				for (const auto& s : series_) {
					if (s.pts.empty()) continue;
					const cv::Scalar col(s.color.Blue(), s.color.Green(), s.color.Red());
					if (s.pointsOnly) {
						for (const auto& pt : s.pts) {
							if (!std::isfinite(pt.first) || !std::isfinite(pt.second)) continue;
							cv::circle(img, { mapX(pt.first), mapY(pt.second) }, 4, col, -1, cv::LINE_AA);
						}
					} else if (s.pts.size() >= 2) {
						for (size_t i = 1; i < s.pts.size(); ++i) {
							if (!std::isfinite(s.pts[i - 1].second) || !std::isfinite(s.pts[i].second)) continue;
							cv::line(img, { mapX(s.pts[i - 1].first), mapY(s.pts[i - 1].second) },
								{ mapX(s.pts[i].first), mapY(s.pts[i].second) }, col, 2, cv::LINE_AA);
						}
					}
					legendItems.push_back({ s.name, lx, s.color });
					lx += 110;
				}
				cv::Mat rgb;
				cv::cvtColor(img, rgb, cv::COLOR_BGR2RGB);
				if (!rgb.isContinuous()) rgb = rgb.clone();
				wxImage wxImg(rgb.cols, rgb.rows, rgb.data, true);
				wxBitmap bmp(wxImg);
				dc.DrawBitmap(bmp, 0, 0, false);
				for (const auto& li : legendItems) {
					dc.SetTextForeground(li.col);
					dc.DrawText(li.text, li.x, 6);
				}
				return;
			}
#endif

			dc.SetBackground(wxBrush(bg));
			dc.Clear();
			dc.SetPen(wxPen(wxColour(120, 128, 140), 1, wxPENSTYLE_DOT));
			if (ymin < 0.0 && ymax > 0.0) dc.DrawLine(pad, mapY(0), sz.x - pad, mapY(0));
			if (xmin < 0.0 && xmax > 0.0) dc.DrawLine(mapX(0), pad, mapX(0), sz.y - pad);
			int lx = 10;
			for (const auto& s : series_) {
				if (s.pts.empty()) continue;
				if (s.pointsOnly) {
					dc.SetPen(wxPen(s.color, 2));
					dc.SetBrush(wxBrush(s.color));
					for (const auto& pt : s.pts) {
						if (!std::isfinite(pt.first) || !std::isfinite(pt.second)) continue;
						dc.DrawCircle(mapX(pt.first), mapY(pt.second), 4);
					}
				} else if (s.pts.size() >= 2) {
					dc.SetPen(wxPen(s.color, 2));
					for (size_t i = 1; i < s.pts.size(); ++i) {
						if (!std::isfinite(s.pts[i - 1].second) || !std::isfinite(s.pts[i].second)) continue;
						dc.DrawLine(mapX(s.pts[i - 1].first), mapY(s.pts[i - 1].second), mapX(s.pts[i].first), mapY(s.pts[i].second));
					}
				}
				dc.SetTextForeground(s.color);
				dc.DrawText(s.name, lx, 6);
				lx += 110;
			}
		}
		bool useOpenCv_ = false;
		std::vector<Series> series_;
	};

	// --------------------------------------------------------------------------------------------
	// Main Math & 3D Laboratory Panel
	// --------------------------------------------------------------------------------------------
	class MathShowcasePanel : public wxPanel {
	public:
		MathShowcasePanel(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY), accent_(accent), nsTimer_(this) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			// Top status strip showing active math libraries & 3D view controls (wraps cleanly on narrow windows)
			auto* infoBar = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			std::ostringstream cap;
			cap << "Math Backends: ";
#ifdef SHOWCASE_HAS_MUPARSER
			cap << "[muParser OK] ";
#else
			cap << "[muParser N/A] ";
#endif
#ifdef SHOWCASE_HAS_EXPRTK
			cap << "[ExprTk OK] ";
#else
			cap << "[ExprTk N/A] ";
#endif
#ifdef SHOWCASE_HAS_EIGEN
			cap << "[Eigen OK] ";
#else
			cap << "[Eigen N/A] ";
#endif
			cap << "  |  Engine:";
			auto* hdr = new wxStaticText(this, wxID_ANY, wxString::FromUTF8(cap.str()));
			hdr->SetFont(hdr->GetFont().Bold());
			engineChoice_ = new wxChoice(this, wxID_ANY);
			engineChoice_->Append("Auto");
			engineChoice_->Append("muParser");
			engineChoice_->Append("ExprTk");
			engineChoice_->Append("Built-in Fallback");
			engineChoice_->SetSelection(0);

			auto* camIso = lockBtn(new wxButton(this, wxID_ANY, "3D Iso", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* camTop = lockBtn(new wxButton(this, wxID_ANY, "Top XY", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* camFront = lockBtn(new wxButton(this, wxID_ANY, "Front XZ", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			wireChk_ = new wxCheckBox(this, wxID_ANY, "Wireframe");
			detachBtn_ = lockBtn(new wxButton(this, wxID_ANY, "Detach 3D", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));

			infoBar->Add(hdr, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
			infoBar->Add(engineChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 10);
#ifdef SHOWCASE_HAS_MATH_OPENCV
			auto* rendLbl = new wxStaticText(this, wxID_ANY, "Render:");
			renderChoice_ = new wxChoice(this, wxID_ANY);
			renderChoice_->Append("wxWidgets (Native)");
			renderChoice_->Append("OpenCV (cv::Mat)");
			renderChoice_->SetSelection(0);
			renderChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
				const bool useCv = (renderChoice_->GetSelection() == 1);
				if (canvas3D_) canvas3D_->setUseOpenCv(useCv);
#ifndef SHOWCASE_HAS_MATH_WXGRAPH
				if (plot2D_) plot2D_->setUseOpenCv(useCv);
#endif
			});
			infoBar->Add(rendLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 4);
			infoBar->Add(renderChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 10);
#endif
			infoBar->Add(camIso, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 3);
			infoBar->Add(camTop, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 3);
			infoBar->Add(camFront, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
			infoBar->Add(wireChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
			infoBar->Add(detachBtn_, 0, wxALIGN_CENTER_VERTICAL | wxBOTTOM, 6);
			root->Add(infoBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			// Left: Scrollable domain notebooks + Shared Active 3D Layers + Diagnostics | Right: Dual 3D + 2D visual canvas
			auto* mainSplit = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
			mainSplit->SetMinimumPaneSize(FromDIP(160));
			mainSplit->SetSashGravity(0.37);

			auto* leftPanel = new wxScrolledWindow(mainSplit, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			leftPanel->SetScrollRate(FromDIP(12), FromDIP(12));
			auto* leftSizer = new wxBoxSizer(wxVERTICAL);
			domainBook_ = new wxNotebook(leftPanel, wxID_ANY);
			buildSurfaceCalcPage();
			buildCalculusStudyPage();
			buildOdeCauchyPage();
			buildVectorPhysicsPage();
			buildMatrixTensorComplexPage();
			buildComplexRootsPage();
			buildExtraLibsPage();
			domainBook_->SetMinSize(wxSize(FromDIP(300), FromDIP(225)));
			leftSizer->Add(domainBook_, 1, wxEXPAND);

			// Shared Active 3D Layers section visible across ALL tabs
			auto* layersHdrRow = new wxBoxSizer(wxHORIZONTAL);
			auto* layersLbl = new wxStaticText(leftPanel, wxID_ANY, "Active 3D Layers (all tabs):");
			layersLbl->SetFont(layersLbl->GetFont().Bold());
			nextColorCtrl_ = new wxColourPickerCtrl(leftPanel, wxID_ANY, Math3DCanvas::palettePreviewColor(0),
				wxDefaultPosition, wxDefaultSize, wxCLRP_DEFAULT_STYLE);
			nextColorCtrl_->SetToolTip("Color for next Plot / + Add across any tab");
			layersHdrRow->Add(layersLbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			layersHdrRow->Add(new wxStaticText(leftPanel, wxID_ANY, "Next Color:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			layersHdrRow->Add(nextColorCtrl_, 0, wxALIGN_CENTER_VERTICAL);
			leftSizer->Add(layersHdrRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			layersList_ = new wxCheckListBox(leftPanel, wxID_ANY, wxDefaultPosition, wxSize(-1, FromDIP(88)));
			layersList_->SetMinSize(wxSize(-1, FromDIP(80)));
			leftSizer->Add(layersList_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			auto* layerBtns = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* selAllBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "All", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* deselAllBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "None", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* colBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "Color...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* opacBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "Opacity...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* opsBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "Ops...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* remBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "Remove", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* clrAllBtn = lockBtn(new wxButton(leftPanel, wxID_ANY, "Clear", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			layerBtns->Add(selAllBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(deselAllBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(colBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(opacBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(opsBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(remBtn, 0, wxRIGHT | wxBOTTOM, 3);
			layerBtns->Add(clrAllBtn, 0, wxBOTTOM, 3);
			leftSizer->Add(layerBtns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			const wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
			outCtrl_ = new wxTextCtrl(leftPanel, wxID_ANY, "", wxDefaultPosition, wxSize(-1, FromDIP(135)), wxTE_MULTILINE | wxTE_READONLY);
			outCtrl_->SetMinSize(wxSize(-1, FromDIP(110)));
			outCtrl_->SetFont(mono);
			leftSizer->Add(outCtrl_, 0, wxEXPAND | wxTOP, 6);
			leftPanel->SetSizer(leftSizer);
			leftSizer->FitInside(leftPanel);
			leftPanel->SetMinSize(wxSize(FromDIP(160), FromDIP(160)));
			leftPanel->Bind(wxEVT_SIZE, [leftPanel](wxSizeEvent& e) {
				leftPanel->FitInside();
				e.Skip();
			});

			rightSplit_ = new wxSplitterWindow(mainSplit, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
			rightSplit_->SetMinimumPaneSize(FromDIP(140));
			rightSplit_->SetSashGravity(0.55);

			canvas3D_ = new Math3DCanvas(rightSplit_, accent_);
			canvas3D_->onSceneChanged = [this]() { syncLayersUI(); };
			canvas3D_->onToggleDetachRequested = [this]() { toggleDetach3D(); };
			canvas3D_->onStatusMessage = [this](const wxString& msg) {
				if (outCtrl_) outCtrl_->AppendText("\n" + msg);
			};

			// Hidden placeholder swapped in when 3D view is detached
			detachedPlaceholder_ = new wxPanel(rightSplit_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE);
			auto* phSizer = new wxBoxSizer(wxVERTICAL);
			phSizer->AddStretchSpacer(1);
			auto* phTitle = new wxStaticText(detachedPlaceholder_, wxID_ANY, "3D View is detached in a separate window",
				wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL);
			phTitle->SetFont(phTitle->GetFont().Bold());
			auto* phSub = new wxStaticText(detachedPlaceholder_, wxID_ANY,
				"All '+ Add' operations, pins, transparency, and autorotate still apply to it.",
				wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL);
			auto* anchorBtn = lockBtn(new wxButton(detachedPlaceholder_, wxID_ANY, "Anchor 3D View Back"));
			phSizer->Add(phTitle, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 6);
			phSizer->Add(phSub, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 12);
			phSizer->Add(anchorBtn, 0, wxALIGN_CENTER_HORIZONTAL);
			phSizer->AddStretchSpacer(1);
			detachedPlaceholder_->SetSizer(phSizer);
			detachedPlaceholder_->Hide();
			anchorBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { reattach3DCanvas(); });

#ifdef SHOWCASE_HAS_MATH_WXGRAPH
			gv2D_ = new WxGraph::GraphViewPanel(rightSplit_);
			rightSplit_->SplitHorizontally(canvas3D_, gv2D_, FromDIP(270));
#else
			plot2D_ = new Fallback2DPlot(rightSplit_);
			rightSplit_->SplitHorizontally(canvas3D_, plot2D_, FromDIP(270));
#endif
			mainSplit->SplitVertically(leftPanel, rightSplit_, FromDIP(410));
			root->Add(mainSplit, 1, wxEXPAND | wxALL, 6);
			SetSizer(root);

			// Bind shared toolbar + layer controls
			camIso->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(38.0, 28.0, 1.0, true); });
			camTop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(0.0, 89.0, 1.0, true); });
			camFront->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(0.0, 0.0, 1.0, true); });
			wireChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { canvas3D_->setWireframe(wireChk_->GetValue()); });
			detachBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { toggleDetach3D(); });

			nextColorCtrl_->Bind(wxEVT_COLOURPICKER_CHANGED, [this](wxColourPickerEvent&) {
				nextColorPickedByUser_ = true;
			});
			layersList_->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent& e) {
				const int idx = e.GetInt();
				if (idx >= 0) canvas3D_->setAnyLayerVisible(static_cast<size_t>(idx), layersList_->IsChecked(static_cast<unsigned int>(idx)));
			});
			selAllBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setAllLayersVisible(true); });
			deselAllBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setAllLayersVisible(false); });
			colBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				const auto items = canvas3D_->allLayers();
				if (items.empty()) return;
				int sel = layersList_->GetSelection();
				if (sel == wxNOT_FOUND) sel = 0;
				wxColourData data;
				data.SetChooseFull(true);
				data.SetColour(items[static_cast<size_t>(sel)].color);
				wxColourDialog dlg(this, &data);
				if (dlg.ShowModal() == wxID_OK) {
					canvas3D_->setAnyLayerColor(static_cast<size_t>(sel), dlg.GetColourData().GetColour());
					if (static_cast<unsigned int>(sel) < layersList_->GetCount()) layersList_->SetSelection(sel);
				}
			});
			opacBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->showTransparencyDialog(); });
			opsBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->showSurfaceOpsDialog(); });
			remBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				const int sel = layersList_->GetSelection();
				if (sel != wxNOT_FOUND) canvas3D_->removeLayer(static_cast<size_t>(sel));
			});
			clrAllBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->clearSurfaces(); });

			Bind(wxEVT_TIMER, [this](wxTimerEvent&) { stepNavierStokes(); }, nsTimer_.GetId());
			Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == this) {
					nsTimer_.Stop();
					if (canvas3D_) canvas3D_->stopAutoRotate();
					if (addFuncDlg_) {
						wxDialog* d = addFuncDlg_;
						addFuncDlg_ = nullptr;
						d->Destroy();
					}
					if (detachedFrame_) {
						reattaching_ = true;
						wxFrame* f = detachedFrame_;
						detachedFrame_ = nullptr;
						f->Destroy();
					}
				}
				e.Skip();
			});

			runSurfaceAndCalculus(false);
		}

	private:
		static wxButton* lockBtn(wxButton* b) {
			if (!b) return b;
			const wxSize best = b->GetBestSize();
			b->SetMinSize(wxSize((std::max)(best.x, 28), (std::max)(best.y, 24)));
			return b;
		}

		MathEvaluator::Engine selectedEngine() const {
			return static_cast<MathEvaluator::Engine>(engineChoice_->GetSelection());
		}

		wxColour consumeNextChosenColor() {
			const wxColour c = (nextColorCtrl_ && nextColorPickedByUser_) ? nextColorCtrl_->GetColour() : wxNullColour;
			nextColorPickedByUser_ = false;
			return c;
		}

		void toggleDetach3D() {
			if (detachedFrame_) reattach3DCanvas();
			else detach3DCanvas();
		}

		void detach3DCanvas() {
			if (detachedFrame_ || !canvas3D_ || !rightSplit_ || !detachedPlaceholder_) return;
			savedRightSash_ = rightSplit_->GetSashPosition();
			auto* frame = new wxFrame(wxGetTopLevelParent(this), wxID_ANY, "Math 3D View (Detached)",
				wxDefaultPosition, wxSize(FromDIP(760), FromDIP(560)),
				wxDEFAULT_FRAME_STYLE);
			auto* fSizer = new wxBoxSizer(wxVERTICAL);

			auto* tb = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* ancBtn = lockBtn(new wxButton(frame, wxID_ANY, "Anchor Back", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* isoBtn = lockBtn(new wxButton(frame, wxID_ANY, "3D Iso", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* topBtn = lockBtn(new wxButton(frame, wxID_ANY, "Top XY", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* frnBtn = lockBtn(new wxButton(frame, wxID_ANY, "Front XZ", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* pinBtn = lockBtn(new wxButton(frame, wxID_ANY, "+ Pin...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* trBtn  = lockBtn(new wxButton(frame, wxID_ANY, "Transparency...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* opBtn  = lockBtn(new wxButton(frame, wxID_ANY, "Surface Ops...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* legBtn = lockBtn(new wxButton(frame, wxID_ANY, "Legend", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			tb->Add(ancBtn, 0, wxRIGHT | wxBOTTOM, 6);
			tb->Add(isoBtn, 0, wxRIGHT | wxBOTTOM, 3);
			tb->Add(topBtn, 0, wxRIGHT | wxBOTTOM, 3);
			tb->Add(frnBtn, 0, wxRIGHT | wxBOTTOM, 6);
			tb->Add(pinBtn, 0, wxRIGHT | wxBOTTOM, 3);
			tb->Add(trBtn,  0, wxRIGHT | wxBOTTOM, 3);
			tb->Add(opBtn,  0, wxRIGHT | wxBOTTOM, 3);
			tb->Add(legBtn, 0, wxBOTTOM, 3);
			fSizer->Add(tb, 0, wxEXPAND | wxALL, 6);

			canvas3D_->Reparent(frame);
			detachedPlaceholder_->Show();
			rightSplit_->ReplaceWindow(canvas3D_, detachedPlaceholder_);
			rightSplit_->Layout();

			fSizer->Add(canvas3D_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			frame->SetSizer(fSizer);
			detachedFrame_ = frame;

			canvas3D_->setDetachedState(true);
			if (detachBtn_) detachBtn_->SetLabel("Anchor 3D");

			ancBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { reattach3DCanvas(); });
			isoBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(38.0, 28.0, 1.0, true); });
			topBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(0.0, 89.0, 1.0, true); });
			frnBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setCamera(0.0, 0.0, 1.0, true); });
			pinBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->showAddPinDialog(); });
			trBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->showTransparencyDialog(); });
			opBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->showSurfaceOpsDialog(); });
			legBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { canvas3D_->setShowLegend(!canvas3D_->showLegend()); });

			frame->Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
				reattach3DCanvas();
			});

			frame->CentreOnParent();
			frame->Show();
		}

		void reattach3DCanvas() {
			if (reattaching_ || !detachedFrame_ || !canvas3D_ || !rightSplit_ || !detachedPlaceholder_) return;
			reattaching_ = true;
			wxFrame* f = detachedFrame_;
			detachedFrame_ = nullptr;

			canvas3D_->Reparent(rightSplit_);
			canvas3D_->Show();
			rightSplit_->ReplaceWindow(detachedPlaceholder_, canvas3D_);
			detachedPlaceholder_->Hide();
			if (savedRightSash_ > 40) rightSplit_->SetSashPosition(savedRightSash_);
			rightSplit_->Layout();

			canvas3D_->setDetachedState(false);
			if (detachBtn_) detachBtn_->SetLabel("Detach 3D");

			f->Destroy();
			reattaching_ = false;
		}

		struct Curve2DSpec {
			std::string name;
			std::string unit;
			wxColour color;
			std::vector<std::pair<double, double>> pts;
			bool pointsOnly = false;
		};

		void set2DCurvesStyled(const std::vector<Curve2DSpec>& curves, bool append = false) {
#ifdef SHOWCASE_HAS_MATH_WXGRAPH
			if (!append) gv2D_->clearSeries();
			for (const auto& c : curves) {
				auto* s = gv2D_->addSeries("Math", c.name, c.unit, c.color);
				if (s) {
					if (c.pointsOnly) {
						s->setDrawMode(WxGraph::DataCollector::DRAW_MODE_XL_POINTS);
						s->setPointStyle(WxGraph::PointStyle::O);
					}
					for (const auto& pt : c.pts) s->addValue(pt.first, pt.second);
				}
			}
			gv2D_->seriesList()->entriesChanged();
			gv2D_->refreshPlot();
			gv2D_->fitAll();
#else
			std::vector<Fallback2DPlot::Series> fs;
			for (const auto& c : curves) {
				fs.push_back({ wxString::FromUTF8(c.name), c.color, c.pts, c.pointsOnly });
			}
			if (append) plot2D_->appendSeries(std::move(fs));
			else plot2D_->setSeries(std::move(fs));
#endif
		}

		void set2DCurves(const std::vector<std::tuple<std::string, std::string, wxColour, std::vector<std::pair<double, double>>>>& curves, bool append = false) {
			std::vector<Curve2DSpec> styled;
			styled.reserve(curves.size());
			for (const auto& c : curves) {
				styled.push_back({ std::get<0>(c), std::get<1>(c), std::get<2>(c), std::get<3>(c), false });
			}
			set2DCurvesStyled(styled, append);
		}

		// ---------------- Page 1: 3D Surface & Coordinate Systems ----------------
		void buildSurfaceCalcPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* pChoice = new wxChoice(p, wxID_ANY);
			pChoice->Append("Sinc Ripple (Cartesian): sin(sqrt(x^2+y^2))/(sqrt(x^2+y^2)+0.25)");
			pChoice->Append("Hyperbolic Saddle (Cartesian): 0.25*(x^2 - y^2)");
			pChoice->Append("Damped Wave Packet (Cartesian): exp(-0.12*(x^2+y^2))*cos(2*x)*cos(2*y)");
			pChoice->Append("Cylindrical Ripple z(r, theta): cos(2*r)*exp(-0.15*r) + 0.2*sin(3*theta)");
			pChoice->Append("Cylindrical Shell r(theta, z): 2.0 + 0.6*cos(4*theta)*cos(z)");
			pChoice->Append("Spherical Harmonic rho(theta, phi): 2.0 + 0.55*sin(3*theta)*sin(2*phi)");
			pChoice->Append("Polar Rose r(theta): 2.0 + 1.2*cos(5*theta)");
			pChoice->SetSelection(0);
			s->Add(pChoice, 0, wxEXPAND | wxALL, 6);

			auto* coordRow = new wxBoxSizer(wxHORIZONTAL);
			coordRow->Add(new wxStaticText(p, wxID_ANY, "Coordinate System:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			surfCoordChoice_ = new wxChoice(p, wxID_ANY);
			surfCoordChoice_->Append("Cartesian 3D: z = f(x, y)");
			surfCoordChoice_->Append("Cylindrical 3D: z = f(r, theta)");
			surfCoordChoice_->Append("Cylindrical Radial: r = f(theta, z)");
			surfCoordChoice_->Append("Spherical 3D: rho = f(theta, phi)");
			surfCoordChoice_->Append("Polar 2D + 3D: r = f(theta)");
			surfCoordChoice_->SetSelection(0);
			coordRow->Add(surfCoordChoice_, 1, wxALIGN_CENTER_VERTICAL);
			s->Add(coordRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			surfExprLbl_ = new wxStaticText(p, wxID_ANY, "3D f(x, y) & 1D slice f(x) (uses y=0 for 1D):");
			s->Add(surfExprLbl_, 0, wxLEFT | wxRIGHT, 6);
			auto* exprRow = new wxBoxSizer(wxHORIZONTAL);
			exprXY_ = new wxTextCtrl(p, wxID_ANY, "sin(sqrt(x^2+y^2))/(sqrt(x^2+y^2)+0.25)");
			auto* addFnBtn = lockBtn(new wxButton(p, wxID_ANY, "Add Math Function...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			addFnBtn->SetToolTip("Browse all math functions, enter parameters, and insert one or more functions");
			exprRow->Add(exprXY_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			exprRow->Add(addFnBtn, 0, wxALIGN_CENTER_VERTICAL);
			s->Add(exprRow, 0, wxEXPAND | wxALL, 6);

			auto* grid = new wxFlexGridSizer(2, 4, 6);
			grid->AddGrowableCol(1, 1);
			grid->Add(new wxStaticText(p, wxID_ANY, "Domain [a, b]:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* domRow = new wxBoxSizer(wxHORIZONTAL);
			xMinIn_ = new wxTextCtrl(p, wxID_ANY, "-6", wxDefaultPosition, wxSize(FromDIP(55), -1));
			xMaxIn_ = new wxTextCtrl(p, wxID_ANY, "6", wxDefaultPosition, wxSize(FromDIP(55), -1));
			domRow->Add(xMinIn_, 1, wxRIGHT, 4); domRow->Add(xMaxIn_, 1);
			grid->Add(domRow, 1, wxEXPAND);

			grid->Add(new wxStaticText(p, wxID_ANY, "Probe (x0, y0):"), 0, wxALIGN_CENTER_VERTICAL);
			auto* prRow = new wxBoxSizer(wxHORIZONTAL);
			x0In_ = new wxTextCtrl(p, wxID_ANY, "1.2", wxDefaultPosition, wxSize(FromDIP(55), -1));
			y0In_ = new wxTextCtrl(p, wxID_ANY, "0.5", wxDefaultPosition, wxSize(FromDIP(55), -1));
			prRow->Add(x0In_, 1, wxRIGHT, 4); prRow->Add(y0In_, 1);
			grid->Add(prRow, 1, wxEXPAND);
			s->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);

			auto* runRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* runBtn = lockBtn(new wxButton(p, wxID_ANY, "Plot / Replace 3D"));
			auto* addBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add Draw"));
			runRow->Add(runBtn, 0, wxRIGHT | wxBOTTOM, 4);
			runRow->Add(addBtn, 0, wxBOTTOM, 4);
			s->Add(runRow, 0, wxEXPAND | wxALL, 6);

			auto syncCoordHint = [this]() {
				const int cm = surfCoordChoice_->GetSelection();
				if (cm == 0) {
					surfExprLbl_->SetLabel("Cartesian z = f(x, y) (also supports r, theta):");
					canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cartesian);
				} else if (cm == 1) {
					surfExprLbl_->SetLabel("Cylindrical z = f(r, theta) on r in [0, |b|], theta in [0, 2pi]:");
					canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				} else if (cm == 2) {
					surfExprLbl_->SetLabel("Cylindrical r = f(theta, z) on theta in [0, 2pi], z in [a, b]:");
					canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				} else if (cm == 3) {
					surfExprLbl_->SetLabel("Spherical rho = f(theta, phi) on theta in [0, 2pi], phi in [0, pi]:");
					canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Spherical);
				} else {
					surfExprLbl_->SetLabel("Polar r = f(theta) on theta in [0, 2pi]:");
					canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				}
			};

			surfCoordChoice_->Bind(wxEVT_CHOICE, [this, syncCoordHint](wxCommandEvent&) {
				syncCoordHint();
				runSurfaceAndCalculus(false);
			});

			pChoice->Bind(wxEVT_CHOICE, [this, pChoice, syncCoordHint](wxCommandEvent&) {
				const int i = pChoice->GetSelection();
				if (i == 0) { surfCoordChoice_->SetSelection(0); exprXY_->SetValue("sin(sqrt(x^2+y^2))/(sqrt(x^2+y^2)+0.25)"); }
				else if (i == 1) { surfCoordChoice_->SetSelection(0); exprXY_->SetValue("0.25*(x^2 - y^2)"); }
				else if (i == 2) { surfCoordChoice_->SetSelection(0); exprXY_->SetValue("exp(-0.12*(x^2+y^2))*cos(2*x)*cos(2*y)"); }
				else if (i == 3) { surfCoordChoice_->SetSelection(1); exprXY_->SetValue("cos(2*r)*exp(-0.15*r) + 0.2*sin(3*theta)"); }
				else if (i == 4) { surfCoordChoice_->SetSelection(2); exprXY_->SetValue("2.0 + 0.6*cos(4*theta)*cos(z)"); }
				else if (i == 5) { surfCoordChoice_->SetSelection(3); exprXY_->SetValue("2.0 + 0.55*sin(3*theta)*sin(2*phi)"); }
				else if (i == 6) { surfCoordChoice_->SetSelection(4); exprXY_->SetValue("2.0 + 1.2*cos(5*theta)"); }
				syncCoordHint();
				if (canvas3D_->allLayers().empty()) {
					runSurfaceAndCalculus(false);
				} else {
					outCtrl_->AppendText("\nLoaded preset into formula - click '+ Add Draw' to overlay or 'Plot / Replace 3D' to replace.\n");
				}
			});
			addFnBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				showAddMathFunctionDialog(exprXY_, [this]() { runSurfaceAndCalculus(false); });
			});
			runBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runSurfaceAndCalculus(false); });
			addBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runSurfaceAndCalculus(true); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "3D & Coords");
		}

		void showAddMathFunctionDialog(wxTextCtrl* targetCtrl = nullptr, std::function<void()> onRun = nullptr) {
			addFuncTarget_ = targetCtrl ? targetCtrl : exprXY_;
			addFuncOnRun_ = onRun ? std::move(onRun) : std::function<void()>([this]() { runSurfaceAndCalculus(false); });
			if (addFuncDlg_) {
				addFuncDlg_->Raise();
				return;
			}
			wxWindow* topParent = wxGetTopLevelParent(this);
			auto* dlg = new wxDialog(topParent ? topParent : static_cast<wxWindow*>(this), wxID_ANY,
				"Add Math Function", wxDefaultPosition, FromDIP(wxSize(780, 660)),
				wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
			addFuncDlg_ = dlg;
			dlg->Bind(wxEVT_CLOSE_WINDOW, [dlg](wxCloseEvent&) { dlg->Destroy(); });
			dlg->Bind(wxEVT_DESTROY, [this, dlg](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == dlg && addFuncDlg_ == dlg) addFuncDlg_ = nullptr;
				e.Skip();
			});

			struct StagedMathFunc {
				size_t catalogIdx = 0;
				std::array<wxString, 3> args;
				wxString coeff;
			};

			struct ParamRowUI {
				wxStaticText* nameLbl = nullptr;
				wxCheckBox* mandChk = nullptr;
				wxTextCtrl* inputCtrl = nullptr;
				wxStaticText* statusLbl = nullptr;
			};

			struct BuilderState {
				std::vector<StagedMathFunc> staged;
				StagedMathFunc draft;
				size_t activeStagedIdx = 0;
				size_t activeCatalogIdx = 0;
				bool updatingUI = false;

				static StagedMathFunc makeDefault(size_t catIdx) {
					const auto& cat = mathFunctionCatalog();
					StagedMathFunc st;
					st.catalogIdx = (catIdx < cat.size()) ? catIdx : 0;
					const auto& spec = cat[st.catalogIdx];
					for (size_t i = 0; i < spec.params.size() && i < st.args.size(); ++i) {
						st.args[i] = wxString::FromUTF8(spec.params[i].defaultVal);
					}
					return st;
				}

				static wxString trimWx(const wxString& s) {
					wxString out = s;
					out.Trim(true);
					out.Trim(false);
					return out;
				}

				static wxString formatCallWithOverride(const StagedMathFunc& st, const wxString* firstArgOverride = nullptr) {
					const auto& cat = mathFunctionCatalog();
					if (st.catalogIdx >= cat.size()) return "";
					const auto& spec = cat[st.catalogIdx];
					wxString call = wxString::FromUTF8(spec.name) + "(";
					for (size_t i = 0; i < spec.params.size() && i < st.args.size(); ++i) {
						if (i > 0) call += ", ";
						wxString arg = (i == 0 && firstArgOverride) ? *firstArgOverride : trimWx(st.args[i]);
						if (arg.empty()) arg = wxString::FromUTF8(spec.params[i].name);
						call += arg;
					}
					call += ")";
					const wxString c = trimWx(st.coeff);
					if (!c.empty() && c != "1") {
						const bool needsParens = (c.Find('+') != wxNOT_FOUND || c.Find('-') != wxNOT_FOUND ||
							c.Find('/') != wxNOT_FOUND || c.Find(' ') != wxNOT_FOUND);
						call = (needsParens ? ("(" + c + ")") : c) + "*" + call;
					}
					return call;
				}

				static bool isValid(const StagedMathFunc& st) {
					const auto& cat = mathFunctionCatalog();
					if (st.catalogIdx >= cat.size()) return false;
					const auto& spec = cat[st.catalogIdx];
					for (size_t i = 0; i < spec.params.size() && i < st.args.size(); ++i) {
						if (spec.params[i].mandatory && trimWx(st.args[i]).empty()) return false;
					}
					return true;
				}

				wxString buildCombined(int combineMode) const {
					if (staged.empty()) return formatCallWithOverride(draft);
					if (combineMode == 4) { // Nest f2(f1)
						wxString cur = formatCallWithOverride(staged[0]);
						for (size_t i = 1; i < staged.size(); ++i) {
							cur = formatCallWithOverride(staged[i], &cur);
						}
						return cur;
					}
					wxString sep = " + ";
					if (combineMode == 1) sep = " * ";
					else if (combineMode == 2) sep = " - ";
					else if (combineMode == 3) sep = " / ";
					wxString out;
					for (size_t i = 0; i < staged.size(); ++i) {
						wxString part = formatCallWithOverride(staged[i]);
						if (i > 0) {
							if (combineMode == 3) part = "(" + part + ")";
							out += sep;
						}
						out += part;
					}
					return out;
				}

				bool allValid() const {
					if (staged.empty()) return isValid(draft);
					for (const auto& s : staged) {
						if (!isValid(s)) return false;
					}
					return true;
				}
			};

			auto state = std::make_shared<BuilderState>();
			state->draft = BuilderState::makeDefault(0);

			auto* root = new wxBoxSizer(wxVERTICAL);

			// 1. Filter bar + Scrolling Catalog List
			auto* filterRow = new wxBoxSizer(wxHORIZONTAL);
			filterRow->Add(new wxStaticText(dlg, wxID_ANY, "Search:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			auto* searchCtrl = new wxTextCtrl(dlg, wxID_ANY, "");
			searchCtrl->SetHint("Filter by name or description (e.g. root, sin, log)...");
			filterRow->Add(searchCtrl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);

			filterRow->Add(new wxStaticText(dlg, wxID_ANY, "Category:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			auto* catFilter = new wxChoice(dlg, wxID_ANY);
			catFilter->Append("All");
			catFilter->Append("Roots & Powers");
			catFilter->Append("Logarithms");
			catFilter->Append("Trigonometry");
			catFilter->Append("Hyperbolic");
			catFilter->Append("Rounding & Bounds");
			catFilter->SetSelection(0);
			filterRow->Add(catFilter, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(filterRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

			auto* catList = new wxListCtrl(dlg, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 185)),
				wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SIMPLE);
			catList->InsertColumn(0, "Function", wxLIST_FORMAT_LEFT, FromDIP(155));
			catList->InsertColumn(1, "Category", wxLIST_FORMAT_LEFT, FromDIP(115));
			catList->InsertColumn(2, "Params Needed", wxLIST_FORMAT_LEFT, FromDIP(150));
			catList->InsertColumn(3, "Description", wxLIST_FORMAT_LEFT, FromDIP(315));
			catList->SetMinSize(FromDIP(wxSize(-1, 165)));
			root->Add(catList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

			auto* catActionRow = new wxBoxSizer(wxHORIZONTAL);
			auto* catDescLbl = new wxStaticText(dlg, wxID_ANY, "");
			auto* addToQueueBtn = lockBtn(new wxButton(dlg, wxID_ANY, "+ Add Function to Selection", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			addToQueueBtn->SetToolTip("Add this function to the Selected Functions list (can add multiple or repeat the same function)");
			catActionRow->Add(catDescLbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			catActionRow->Add(addToQueueBtn, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(catActionRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(8));

			// 2. Selected Functions Queue (supports multiple & repeated functions)
			auto* queueBox = new wxStaticBoxSizer(wxVERTICAL, dlg, "Selected Functions (add multiple or the same function more than once)");
			auto* queueMainRow = new wxBoxSizer(wxHORIZONTAL);
			auto* stagedList = new wxListBox(queueBox->GetStaticBox(), wxID_ANY, wxDefaultPosition,
				FromDIP(wxSize(-1, 88)), 0, nullptr, wxLB_SINGLE | wxBORDER_SIMPLE);
			stagedList->SetMinSize(FromDIP(wxSize(-1, 80)));
			queueMainRow->Add(stagedList, 1, wxEXPAND | wxRIGHT, FromDIP(8));

			auto* queueBtnCol = new wxBoxSizer(wxVERTICAL);
			auto* dupBtn = lockBtn(new wxButton(queueBox->GetStaticBox(), wxID_ANY, "Duplicate", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* upBtn = lockBtn(new wxButton(queueBox->GetStaticBox(), wxID_ANY, "Up", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* downBtn = lockBtn(new wxButton(queueBox->GetStaticBox(), wxID_ANY, "Down", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* remBtn = lockBtn(new wxButton(queueBox->GetStaticBox(), wxID_ANY, "Remove", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			auto* clrBtn = lockBtn(new wxButton(queueBox->GetStaticBox(), wxID_ANY, "Clear", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			queueBtnCol->Add(dupBtn, 0, wxEXPAND | wxBOTTOM, 3);
			auto* moveRow = new wxBoxSizer(wxHORIZONTAL);
			moveRow->Add(upBtn, 1, wxRIGHT, 3);
			moveRow->Add(downBtn, 1);
			queueBtnCol->Add(moveRow, 0, wxEXPAND | wxBOTTOM, 3);
			auto* delRow = new wxBoxSizer(wxHORIZONTAL);
			delRow->Add(remBtn, 1, wxRIGHT, 3);
			delRow->Add(clrBtn, 1);
			queueBtnCol->Add(delRow, 0, wxEXPAND);
			queueMainRow->Add(queueBtnCol, 0, wxALIGN_TOP);
			queueBox->Add(queueMainRow, 1, wxEXPAND | wxALL, FromDIP(6));

			auto* combRow = new wxBoxSizer(wxHORIZONTAL);
			combRow->Add(new wxStaticText(queueBox->GetStaticBox(), wxID_ANY, "Combine selected as:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			auto* combineChoice = new wxChoice(queueBox->GetStaticBox(), wxID_ANY);
			combineChoice->Append("Sum: f1 + f2 + ...");
			combineChoice->Append("Product: f1 * f2 * ...");
			combineChoice->Append("Difference: f1 - f2 - ...");
			combineChoice->Append("Ratio: f1 / f2 / ...");
			combineChoice->Append("Nest: f2(f1) into 1st param");
			combineChoice->SetSelection(0);
			combRow->Add(combineChoice, 1, wxALIGN_CENTER_VERTICAL);
			queueBox->Add(combRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
			root->Add(queueBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

			// 3. Dedicated Parameter Area & Live Text Preview under the list
			auto* paramBox = new wxStaticBoxSizer(wxVERTICAL, dlg, "Parameters && Text Preview (for Selected Function)");
			auto* paramParent = paramBox->GetStaticBox();

			auto* editHdrLbl = new wxStaticText(paramParent, wxID_ANY, "");
			editHdrLbl->SetFont(editHdrLbl->GetFont().Bold());
			paramBox->Add(editHdrLbl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(6));

			auto* paramGrid = new wxFlexGridSizer(4, FromDIP(5), FromDIP(8));
			paramGrid->AddGrowableCol(2, 1);
			std::array<ParamRowUI, 4> paramRows;
			for (size_t r = 0; r < paramRows.size(); ++r) {
				auto& pr = paramRows[r];
				pr.nameLbl = new wxStaticText(paramParent, wxID_ANY, "param:", wxDefaultPosition, FromDIP(wxSize(95, -1)));
				pr.mandChk = new wxCheckBox(paramParent, wxID_ANY, "Mandatory");
				pr.mandChk->SetValue(r < 3);
				pr.mandChk->Enable(false);
				pr.inputCtrl = new wxTextCtrl(paramParent, wxID_ANY, "");
				pr.statusLbl = new wxStaticText(paramParent, wxID_ANY, "OK", wxDefaultPosition, FromDIP(wxSize(78, -1)));
				paramGrid->Add(pr.nameLbl, 0, wxALIGN_CENTER_VERTICAL);
				paramGrid->Add(pr.mandChk, 0, wxALIGN_CENTER_VERTICAL);
				paramGrid->Add(pr.inputCtrl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
				paramGrid->Add(pr.statusLbl, 0, wxALIGN_CENTER_VERTICAL);
			}
			paramBox->Add(paramGrid, 0, wxEXPAND | wxALL, FromDIP(6));

			const wxFont monoFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
			auto* prevGrid = new wxFlexGridSizer(2, FromDIP(4), FromDIP(8));
			prevGrid->AddGrowableCol(1, 1);
			prevGrid->Add(new wxStaticText(paramParent, wxID_ANY, "Selected as text:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* selPreviewCtrl = new wxTextCtrl(paramParent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
			selPreviewCtrl->SetFont(monoFont);
			prevGrid->Add(selPreviewCtrl, 1, wxEXPAND);

			prevGrid->Add(new wxStaticText(paramParent, wxID_ANY, "Combined expression:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* combPreviewCtrl = new wxTextCtrl(paramParent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
			combPreviewCtrl->SetFont(monoFont);
			prevGrid->Add(combPreviewCtrl, 1, wxEXPAND);
			paramBox->Add(prevGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
			root->Add(paramBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

			// 4. Bottom Action Bar
			auto* bottomRow = new wxBoxSizer(wxHORIZONTAL);
			bottomRow->Add(new wxStaticText(dlg, wxID_ANY, "Target:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			auto* insertModeChoice = new wxChoice(dlg, wxID_ANY);
			insertModeChoice->Append("Replace f(x, y)");
			insertModeChoice->Append("Append (+ ...)");
			insertModeChoice->Append("Insert at cursor");
			insertModeChoice->SetSelection(0);
			bottomRow->Add(insertModeChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
			bottomRow->AddStretchSpacer(1);
			auto* insertOnlyBtn = lockBtn(new wxButton(dlg, wxID_ANY, "Insert into f(x, y)"));
			auto* insertPlotBtn = lockBtn(new wxButton(dlg, wxID_ANY, "Insert && Plot / Integral"));
			auto* closeBtn = lockBtn(new wxButton(dlg, wxID_CANCEL, "Close"));
			insertPlotBtn->SetDefault();
			bottomRow->Add(insertOnlyBtn, 0, wxRIGHT, 6);
			bottomRow->Add(insertPlotBtn, 0, wxRIGHT, 6);
			bottomRow->Add(closeBtn, 0);
			root->Add(bottomRow, 0, wxEXPAND | wxALL, FromDIP(10));

			// Synchronize helper lambdas
			auto updatePreviewsAndButtons = [state, stagedList, combineChoice, paramRows, selPreviewCtrl, combPreviewCtrl, insertOnlyBtn, insertPlotBtn, dupBtn, upBtn, downBtn, remBtn, clrBtn]() {
				const StagedMathFunc& cur = (!state->staged.empty() && state->activeStagedIdx < state->staged.size())
					? state->staged[state->activeStagedIdx]
					: state->draft;
				const auto& cat = mathFunctionCatalog();
				const auto& spec = cat[cur.catalogIdx];
				for (size_t i = 0; i < 3; ++i) {
					if (i < spec.params.size()) {
						const bool filled = !BuilderState::trimWx(cur.args[i]).empty();
						if (spec.params[i].mandatory) {
							paramRows[i].statusLbl->SetLabel(filled ? wxString::FromUTF8("\xE2\x9C\x93 OK") : wxString("! Required"));
							paramRows[i].statusLbl->SetForegroundColour(filled ? wxColour(22, 163, 74) : wxColour(220, 38, 38));
						} else {
							paramRows[i].statusLbl->SetLabel("Optional");
							paramRows[i].statusLbl->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
						}
						paramRows[i].statusLbl->Refresh();
					}
				}
				selPreviewCtrl->SetValue(BuilderState::formatCallWithOverride(cur));
				combPreviewCtrl->SetValue(state->buildCombined(combineChoice->GetSelection()));

				const bool valid = state->allValid();
				insertOnlyBtn->Enable(valid);
				insertPlotBtn->Enable(valid);

				const bool hasStaged = !state->staged.empty();
				const int sel = stagedList->GetSelection();
				dupBtn->Enable(hasStaged && sel != wxNOT_FOUND);
				upBtn->Enable(hasStaged && sel > 0);
				downBtn->Enable(hasStaged && sel != wxNOT_FOUND && static_cast<unsigned int>(sel + 1) < stagedList->GetCount());
				remBtn->Enable(hasStaged && sel != wxNOT_FOUND);
				clrBtn->Enable(hasStaged);
			};

			auto refreshParamEditor = [state, dlg, paramBox, editHdrLbl, paramRows, updatePreviewsAndButtons]() {
				state->updatingUI = true;
				const bool hasStaged = !state->staged.empty() && state->activeStagedIdx < state->staged.size();
				const StagedMathFunc& cur = hasStaged ? state->staged[state->activeStagedIdx] : state->draft;
				const auto& cat = mathFunctionCatalog();
				const auto& spec = cat[cur.catalogIdx];

				if (hasStaged) {
					editHdrLbl->SetLabel(wxString::Format("Editing Selected #%zu: %s",
						state->activeStagedIdx + 1, wxString::FromUTF8(spec.signature)));
				} else {
					editHdrLbl->SetLabel(wxString::Format("Previewing %s (click '+ Add Function to Selection' to stage multiple, or Insert directly):",
						wxString::FromUTF8(spec.signature)));
				}

				for (size_t i = 0; i < 3; ++i) {
					auto& pr = paramRows[i];
					const bool vis = (i < spec.params.size());
					pr.nameLbl->Show(vis);
					pr.mandChk->Show(vis);
					pr.inputCtrl->Show(vis);
					pr.statusLbl->Show(vis);
					if (vis) {
						const auto& ps = spec.params[i];
						pr.nameLbl->SetLabel(wxString::FromUTF8(ps.name) + ":");
						pr.mandChk->SetValue(ps.mandatory);
						pr.inputCtrl->ChangeValue(cur.args[i]);
						pr.inputCtrl->SetHint(wxString::FromUTF8(ps.hint));
						pr.inputCtrl->SetToolTip(wxString::FromUTF8(ps.hint));
					}
				}
				// Row 3: optional multiplier k
				paramRows[3].nameLbl->SetLabel("Multiplier k:");
				paramRows[3].mandChk->SetValue(false);
				paramRows[3].inputCtrl->ChangeValue(cur.coeff);
				paramRows[3].inputCtrl->SetHint("Optional scale factor (e.g. 2.5); leave blank for 1");
				paramRows[3].statusLbl->SetLabel("Optional");
				paramRows[3].statusLbl->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));

				paramBox->Layout();
				dlg->Layout();
				state->updatingUI = false;
				updatePreviewsAndButtons();
			};

			auto rebuildStagedList = [state, stagedList, refreshParamEditor]() {
				stagedList->Clear();
				for (size_t i = 0; i < state->staged.size(); ++i) {
					stagedList->Append(wxString::Format("#%zu  %s", i + 1, BuilderState::formatCallWithOverride(state->staged[i])));
				}
				if (!state->staged.empty()) {
					if (state->activeStagedIdx >= state->staged.size()) state->activeStagedIdx = state->staged.size() - 1;
					stagedList->SetSelection(static_cast<int>(state->activeStagedIdx));
				}
				refreshParamEditor();
			};

			auto populateCatalog = [state, catList, searchCtrl, catFilter, catDescLbl, refreshParamEditor]() {
				const wxString q = searchCtrl->GetValue().Lower();
				const int catSel = catFilter->GetSelection();
				const wxString wantedCat = (catSel > 0) ? catFilter->GetStringSelection() : wxString();
				const auto& cat = mathFunctionCatalog();

				catList->Freeze();
				catList->DeleteAllItems();
				long selectRow = -1;
				for (size_t i = 0; i < cat.size(); ++i) {
					const auto& f = cat[i];
					const wxString fCat = wxString::FromUTF8(f.category);
					if (!wantedCat.empty() && fCat != wantedCat) continue;
					const wxString fSig = wxString::FromUTF8(f.signature);
					const wxString fDesc = wxString::FromUTF8(f.description);
					if (!q.empty() &&
						fSig.Lower().Find(q) == wxNOT_FOUND &&
						fDesc.Lower().Find(q) == wxNOT_FOUND &&
						fCat.Lower().Find(q) == wxNOT_FOUND) {
						continue;
					}
					wxString paramsSummary;
					for (size_t p = 0; p < f.params.size(); ++p) {
						if (p > 0) paramsSummary += ", ";
						paramsSummary += wxString::FromUTF8(f.params[p].name);
						if (f.params[p].mandatory) paramsSummary += "*";
					}
					const long row = catList->InsertItem(catList->GetItemCount(), fSig);
					catList->SetItem(row, 1, fCat);
					catList->SetItem(row, 2, paramsSummary);
					catList->SetItem(row, 3, fDesc);
					catList->SetItemData(row, static_cast<long>(i));
					if (i == state->activeCatalogIdx) selectRow = row;
				}
				if (catList->GetItemCount() > 0) {
					if (selectRow < 0) selectRow = 0;
					catList->SetItemState(selectRow, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
					catList->EnsureVisible(selectRow);
					const size_t idx = static_cast<size_t>(catList->GetItemData(selectRow));
					state->activeCatalogIdx = idx;
					catDescLbl->SetLabel(wxString::Format("%s - %s",
						wxString::FromUTF8(cat[idx].signature),
						wxString::FromUTF8(cat[idx].description)));
					if (state->staged.empty()) state->draft = BuilderState::makeDefault(idx);
				} else {
					catDescLbl->SetLabel("No functions match the current filter.");
				}
				catList->Thaw();
				refreshParamEditor();
			};

			auto addCurrentCatalogToQueue = [state, rebuildStagedList]() {
				StagedMathFunc item = state->staged.empty() && state->draft.catalogIdx == state->activeCatalogIdx
					? state->draft
					: BuilderState::makeDefault(state->activeCatalogIdx);
				state->staged.push_back(std::move(item));
				state->activeStagedIdx = state->staged.size() - 1;
				rebuildStagedList();
			};

			// Bind events
			searchCtrl->Bind(wxEVT_TEXT, [populateCatalog](wxCommandEvent&) { populateCatalog(); });
			catFilter->Bind(wxEVT_CHOICE, [populateCatalog](wxCommandEvent&) { populateCatalog(); });

			catList->Bind(wxEVT_LIST_ITEM_SELECTED, [state, catList, catDescLbl, refreshParamEditor](wxListEvent& e) {
				const long row = e.GetIndex();
				if (row < 0) return;
				const size_t idx = static_cast<size_t>(catList->GetItemData(row));
				const auto& cat = mathFunctionCatalog();
				if (idx >= cat.size()) return;
				state->activeCatalogIdx = idx;
				catDescLbl->SetLabel(wxString::Format("%s - %s",
					wxString::FromUTF8(cat[idx].signature),
					wxString::FromUTF8(cat[idx].description)));
				if (state->staged.empty()) {
					state->draft = BuilderState::makeDefault(idx);
					refreshParamEditor();
				}
			});
			catList->Bind(wxEVT_LIST_ITEM_ACTIVATED, [addCurrentCatalogToQueue](wxListEvent&) {
				addCurrentCatalogToQueue();
			});
			addToQueueBtn->Bind(wxEVT_BUTTON, [addCurrentCatalogToQueue](wxCommandEvent&) {
				addCurrentCatalogToQueue();
			});

			stagedList->Bind(wxEVT_LISTBOX, [state, stagedList, refreshParamEditor](wxCommandEvent&) {
				const int sel = stagedList->GetSelection();
				if (sel != wxNOT_FOUND && static_cast<size_t>(sel) < state->staged.size()) {
					state->activeStagedIdx = static_cast<size_t>(sel);
					refreshParamEditor();
				}
			});

			dupBtn->Bind(wxEVT_BUTTON, [state, rebuildStagedList](wxCommandEvent&) {
				if (state->staged.empty() || state->activeStagedIdx >= state->staged.size()) return;
				StagedMathFunc copy = state->staged[state->activeStagedIdx];
				using Diff = std::vector<StagedMathFunc>::difference_type;
				state->staged.insert(state->staged.begin() + static_cast<Diff>(state->activeStagedIdx + 1), std::move(copy));
				state->activeStagedIdx += 1;
				rebuildStagedList();
			});
			upBtn->Bind(wxEVT_BUTTON, [state, rebuildStagedList](wxCommandEvent&) {
				if (state->activeStagedIdx == 0 || state->activeStagedIdx >= state->staged.size()) return;
				std::swap(state->staged[state->activeStagedIdx - 1], state->staged[state->activeStagedIdx]);
				state->activeStagedIdx -= 1;
				rebuildStagedList();
			});
			downBtn->Bind(wxEVT_BUTTON, [state, rebuildStagedList](wxCommandEvent&) {
				if (state->activeStagedIdx + 1 >= state->staged.size()) return;
				std::swap(state->staged[state->activeStagedIdx], state->staged[state->activeStagedIdx + 1]);
				state->activeStagedIdx += 1;
				rebuildStagedList();
			});
			remBtn->Bind(wxEVT_BUTTON, [state, rebuildStagedList](wxCommandEvent&) {
				if (state->staged.empty() || state->activeStagedIdx >= state->staged.size()) return;
				using Diff = std::vector<StagedMathFunc>::difference_type;
				state->staged.erase(state->staged.begin() + static_cast<Diff>(state->activeStagedIdx));
				if (state->activeStagedIdx >= state->staged.size() && !state->staged.empty()) {
					state->activeStagedIdx = state->staged.size() - 1;
				}
				rebuildStagedList();
			});
			clrBtn->Bind(wxEVT_BUTTON, [state, rebuildStagedList](wxCommandEvent&) {
				state->staged.clear();
				state->activeStagedIdx = 0;
				state->draft = BuilderState::makeDefault(state->activeCatalogIdx);
				rebuildStagedList();
			});

			combineChoice->Bind(wxEVT_CHOICE, [updatePreviewsAndButtons](wxCommandEvent&) {
				updatePreviewsAndButtons();
			});

			for (size_t r = 0; r < paramRows.size(); ++r) {
				paramRows[r].inputCtrl->Bind(wxEVT_TEXT, [state, r, stagedList, paramRows, updatePreviewsAndButtons](wxCommandEvent&) {
					if (state->updatingUI) return;
					const wxString val = paramRows[r].inputCtrl->GetValue();
					if (!state->staged.empty() && state->activeStagedIdx < state->staged.size()) {
						auto& st = state->staged[state->activeStagedIdx];
						if (r < 3) st.args[r] = val;
						else st.coeff = val;
						stagedList->SetString(static_cast<unsigned int>(state->activeStagedIdx),
							wxString::Format("#%zu  %s", state->activeStagedIdx + 1, BuilderState::formatCallWithOverride(st)));
					} else {
						if (r < 3) state->draft.args[r] = val;
						else state->draft.coeff = val;
					}
					updatePreviewsAndButtons();
				});
			}

			auto applyExpression = [this, state, combineChoice, insertModeChoice](bool runPlot) {
				wxTextCtrl* target = addFuncTarget_ ? addFuncTarget_ : exprXY_;
				if (!target || !state->allValid()) return;
				const wxString built = state->buildCombined(combineChoice->GetSelection());
				if (built.empty()) return;
				const int mode = insertModeChoice->GetSelection();
				if (mode == 0) {
					target->SetValue(built);
				} else if (mode == 1) {
					const wxString cur = BuilderState::trimWx(target->GetValue());
					target->SetValue(cur.empty() ? built : (cur + " + " + built));
				} else {
					target->WriteText(built);
				}
				if (runPlot && addFuncOnRun_) addFuncOnRun_();
			};

			insertOnlyBtn->Bind(wxEVT_BUTTON, [applyExpression](wxCommandEvent&) { applyExpression(false); });
			insertPlotBtn->Bind(wxEVT_BUTTON, [applyExpression](wxCommandEvent&) { applyExpression(true); });
			closeBtn->Bind(wxEVT_BUTTON, [dlg](wxCommandEvent&) { dlg->Destroy(); });

			populateCatalog();
			dlg->SetSizer(root);
			dlg->Layout();
			dlg->CentreOnParent();
			dlg->Show();
			dlg->Raise();
		}

		void syncLayersUI() {
			if (!layersList_ || !canvas3D_) return;
			const int prevSel = layersList_->GetSelection();
			layersList_->Clear();
			const auto items = canvas3D_->allLayers();
			for (size_t i = 0; i < items.size(); ++i) {
				wxString item = wxString::Format("#%zu [%s %s]: %s",
					i + 1, items[i].tag, items[i].color.GetAsString(wxC2S_HTML_SYNTAX), items[i].label);
				if (items[i].transparencyPct > 0) item += wxString::Format(" (%d%% tr)", items[i].transparencyPct);
				layersList_->Append(item);
				layersList_->Check(static_cast<unsigned int>(i), items[i].visible);
			}
			if (prevSel != wxNOT_FOUND && static_cast<unsigned int>(prevSel) < layersList_->GetCount()) {
				layersList_->SetSelection(prevSel);
			}
			if (nextColorCtrl_ && !nextColorPickedByUser_) {
				nextColorCtrl_->SetColour(canvas3D_->nextColorSuggestion());
			}
		}

		void runSurfaceAndCalculus(bool appendLayer = false) {
			nsTimer_.Stop();
			MathEvaluator ev;
			std::string err, engName;
			if (!ev.compile(exprXY_->GetValue().ToStdString(), selectedEngine(), err, engName)) {
				outCtrl_->SetValue(wxString::FromUTF8("Expression error: " + err));
				return;
			}
			const double a = parseNum(xMinIn_->GetValue(), -6.0);
			double b = parseNum(xMaxIn_->GetValue(), 6.0);
			if (b <= a) b = a + 2.0;
			const double x0 = parseNum(x0In_->GetValue(), 1.2);
			const double y0 = parseNum(y0In_->GetValue(), 0.5);
			const int coordMode = surfCoordChoice_ ? surfCoordChoice_->GetSelection() : 0;
			const wxColour chosenCol = consumeNextChosenColor();

			if (coordMode == 0) {
				// Cartesian 3D: z = f(x, y)
				const int N3 = 28;
				std::vector<double> gx(N3), gy(N3), gz(static_cast<size_t>(N3) * N3);
				for (int i = 0; i < N3; ++i) {
					gx[i] = a + (b - a) * i / (N3 - 1);
					gy[i] = a + (b - a) * i / (N3 - 1);
				}
				for (int r = 0; r < N3; ++r)
					for (int c = 0; c < N3; ++c)
						gz[static_cast<size_t>(r) * N3 + c] = ev.eval(gx[c], gy[r]);

				const wxString exprLabel = wxString::FromUTF8("z = " + exprXY_->GetValue().ToStdString());
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cartesian);
				canvas3D_->setAxisLabels("X", "Y", "Z");
				bool duplicateSkipped = false;
				if (appendLayer && !canvas3D_->allLayers().empty()) {
					size_t existingIdx = 0;
					if (canvas3D_->hasMatchingSurface(exprLabel, a, b, &existingIdx)) {
						duplicateSkipped = true;
						if (chosenCol.IsOk()) canvas3D_->setSurfaceColor(existingIdx, chosenCol);
						canvas3D_->setAnyLayerVisible(existingIdx, true);
					} else {
						canvas3D_->addSurface(std::move(gx), std::move(gy), std::move(gz), exprLabel, {}, chosenCol, a, b);
						canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
					}
				} else {
					canvas3D_->setTitle(exprLabel);
					canvas3D_->setSurface(std::move(gx), std::move(gy), std::move(gz), {}, exprLabel, chosenCol, a, b);
				}
				syncLayersUI();

				// 1D Calculus slice (f(x, y0), f'(x), integral(a..x))
				const int N1 = 240;
				const double h = (b - a) / N1;
				std::vector<std::pair<double, double>> fxPts, dfPts, intPts;
				double cumInt = 0.0, arcLen = 0.0, prevFx = ev.eval(a, y0);
				std::vector<double> roots;
				for (int i = 0; i <= N1; ++i) {
					const double x = a + i * h;
					const double fv = ev.eval(x, y0);
					const double df = (ev.eval(x + 1e-4, y0) - ev.eval(x - 1e-4, y0)) / 2e-4;
					if (i > 0) {
						cumInt += 0.5 * (prevFx + fv) * h;
						arcLen += std::hypot(h, fv - prevFx);
						if ((prevFx <= 0.0 && fv > 0.0) || (prevFx >= 0.0 && fv < 0.0)) {
							double lo = x - h, hi = x, flo = prevFx;
							for (int k = 0; k < 24; ++k) {
								const double mid = 0.5 * (lo + hi);
								const double fmid = ev.eval(mid, y0);
								if ((flo <= 0.0 && fmid <= 0.0) || (flo >= 0.0 && fmid >= 0.0)) { lo = mid; flo = fmid; }
								else hi = mid;
							}
							roots.push_back(0.5 * (lo + hi));
						}
					}
					fxPts.push_back({ x, fv });
					dfPts.push_back({ x, df });
					intPts.push_back({ x, cumInt });
					prevFx = fv;
				}
				set2DCurves({
					{ "f(x, y0)", "", accent_, fxPts },
					{ "f'(x, y0)", "", wxColour(22, 163, 74), dfPts },
					{ "Integral F(x)", "", wxColour(234, 122, 18), intPts }
				}, false);

				const double eps = 1e-4;
				const double f0 = ev.eval(x0, y0);
				const double fx = (ev.eval(x0 + eps, y0) - ev.eval(x0 - eps, y0)) / (2 * eps);
				const double fy = (ev.eval(x0, y0 + eps) - ev.eval(x0, y0 - eps)) / (2 * eps);
				const double fxx = (ev.eval(x0 + eps, y0) - 2 * f0 + ev.eval(x0 - eps, y0)) / (eps * eps);
				const double fyy = (ev.eval(x0, y0 + eps) - 2 * f0 + ev.eval(x0, y0 - eps)) / (eps * eps);
				const double fxy = (ev.eval(x0 + eps, y0 + eps) - ev.eval(x0 + eps, y0 - eps) - ev.eval(x0 - eps, y0 + eps) + ev.eval(x0 - eps, y0 - eps)) / (4 * eps * eps);
				const double detH = fxx * fyy - fxy * fxy;

				const int NI = 30;
				const double dh = (b - a) / NI;
				double dblInt = 0.0;
				for (int i = 0; i <= NI; ++i) {
					const double wx = (i == 0 || i == NI) ? 1.0 : (i % 2 == 1 ? 4.0 : 2.0);
					for (int j = 0; j <= NI; ++j) {
						const double wy = (j == 0 || j == NI) ? 1.0 : (j % 2 == 1 ? 4.0 : 2.0);
						dblInt += wx * wy * ev.eval(a + i * dh, a + j * dh);
					}
				}
				dblInt *= (dh * dh / 9.0);

				std::ostringstream ss;
				if (duplicateSkipped) {
					ss << "[Note] '" << exprLabel.ToStdString() << "' on [" << a << ", " << b
					   << "] is already plotted (not duplicated).\n";
				}
				ss << "Engine: " << engName << "  |  Coords: Cartesian (X, Y, Z)\n"
				   << "Probe (" << x0 << ", " << y0 << "):  f=" << f0 << "  |  grad=(" << fx << ", " << fy << ")\n"
				   << "Laplacian nabla^2 f = " << (fxx + fyy) << "  |  Hessian det = " << detH
				   << (detH < -1e-6 ? " (Saddle)" : (fxx > 0 ? " (Convex / Min-type)" : " (Concave / Max-type)")) << "\n"
				   << "1D Definite Integral [" << a << ".." << b << "] (at y0): " << cumInt << "  |  Arc length: " << arcLen << "\n"
				   << "2D Double Integral on [" << a << "," << b << "]^2: " << dblInt << "\n"
				   << "Roots along y=y0 (" << roots.size() << "): ";
				for (size_t i = 0; i < (std::min<size_t>)(roots.size(), 6); ++i) ss << (i ? ", " : "") << roots[i];
				if (roots.empty()) ss << "none found";
				outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
				return;
			}

			// Cylindrical, Spherical, and Polar parametric coordinate modes
			const size_t NU = 36, NV = 28;
			std::vector<double> px(NU * NV), py(NU * NV), pz(NU * NV), colM(NU * NV);
			std::vector<std::pair<double, double>> sliceA, sliceB;
			wxString lbl;
			std::ostringstream ss;
			ss << "Engine: " << engName << "  |  ";

			if (coordMode == 1) {
				// Cylindrical z = f(r, theta)
				const double rMin = (a >= 0.0) ? a : 0.0;
				const double rMax = (std::max)(rMin + 0.5, (std::max)(std::abs(a), std::abs(b)));
				for (size_t iv = 0; iv < NV; ++iv) {
					const double rr = rMin + (rMax - rMin) * static_cast<double>(iv) / static_cast<double>(NV - 1);
					for (size_t iu = 0; iu < NU; ++iu) {
						const double th = kTwoPi * static_cast<double>(iu) / static_cast<double>(NU - 1);
						const double z = ev.evalParametric(rr, th, 0.0, 0.0, rr, th, 0.0, rr);
						const size_t idx = iv * NU + iu;
						px[idx] = rr * std::cos(th);
						py[idx] = rr * std::sin(th);
						pz[idx] = z;
						colM[idx] = z;
					}
				}
				for (int i = 0; i <= 180; ++i) {
					const double rr = rMin + (rMax - rMin) * i / 180.0;
					sliceA.push_back({ rr, ev.evalParametric(rr, y0, 0.0, 0.0, rr, y0, 0.0, rr) });
				}
				const double rProbe = std::clamp(std::abs(x0), rMin, rMax);
				for (int i = 0; i <= 180; ++i) {
					const double th = kTwoPi * i / 180.0;
					sliceB.push_back({ th * 180.0 / kPi, ev.evalParametric(rProbe, th, 0.0, 0.0, rProbe, th, 0.0, rProbe) });
				}
				const double cylVol = gaussLegendreIntegrate([&](double rr) {
					return rr * gaussLegendreIntegrate([&](double th) {
						return ev.evalParametric(rr, th, 0.0, 0.0, rr, th, 0.0, rr);
					}, 0.0, kTwoPi, 16);
				}, rMin, rMax, 24);
				lbl = wxString::FromUTF8("Cyl z = " + exprXY_->GetValue().ToStdString());
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				canvas3D_->setAxisLabels("X=r*cos(th)", "Y=r*sin(th)", "Z");
				set2DCurves({
					{ "z(r, theta=y0)", "", accent_, sliceA },
					{ "z(r=|x0|, deg)", "", wxColour(22, 163, 74), sliceB }
				}, false);
				ss << "Coords: Cylindrical z = f(r, theta)\n"
				   << "  r in [" << rMin << ", " << rMax << "], theta in [0, 2pi]\n"
				   << "  Cylindrical Volume Integral (r dr dtheta): " << cylVol;
			} else if (coordMode == 2) {
				// Cylindrical Radial r = f(theta, z)
				for (size_t iv = 0; iv < NV; ++iv) {
					const double zz = a + (b - a) * static_cast<double>(iv) / static_cast<double>(NV - 1);
					for (size_t iu = 0; iu < NU; ++iu) {
						const double th = kTwoPi * static_cast<double>(iu) / static_cast<double>(NU - 1);
						const double rr = ev.evalParametric(th, zz, zz, 0.0, 0.0, th, 0.0, 0.0);
						const size_t idx = iv * NU + iu;
						px[idx] = rr * std::cos(th);
						py[idx] = rr * std::sin(th);
						pz[idx] = zz;
						colM[idx] = rr;
					}
				}
				for (int i = 0; i <= 180; ++i) {
					const double zz = a + (b - a) * i / 180.0;
					sliceA.push_back({ zz, ev.evalParametric(y0, zz, zz, 0.0, 0.0, y0, 0.0, 0.0) });
				}
				lbl = wxString::FromUTF8("Cyl r = " + exprXY_->GetValue().ToStdString());
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				canvas3D_->setAxisLabels("X=r*cos(th)", "Y=r*sin(th)", "Z");
				set2DCurves({ { "r(theta=y0, z)", "", accent_, sliceA } }, false);
				ss << "Coords: Cylindrical Radial r = f(theta, z)\n"
				   << "  theta in [0, 2pi], z in [" << a << ", " << b << "]";
			} else if (coordMode == 3) {
				// Spherical rho = f(theta, phi)
				for (size_t iv = 0; iv < NV; ++iv) {
					const double ph = kPi * static_cast<double>(iv) / static_cast<double>(NV - 1);
					const double sph = std::sin(ph), cph = std::cos(ph);
					for (size_t iu = 0; iu < NU; ++iu) {
						const double th = kTwoPi * static_cast<double>(iu) / static_cast<double>(NU - 1);
						const double rho = ev.evalParametric(th, ph, 0.0, 0.0, 0.0, th, ph, 0.0);
						const size_t idx = iv * NU + iu;
						px[idx] = rho * sph * std::cos(th);
						py[idx] = rho * sph * std::sin(th);
						pz[idx] = rho * cph;
						colM[idx] = rho;
					}
				}
				for (int i = 0; i <= 180; ++i) {
					const double th = kTwoPi * i / 180.0;
					sliceA.push_back({ th * 180.0 / kPi, ev.evalParametric(th, kPi * 0.5, 0.0, 0.0, 0.0, th, kPi * 0.5, 0.0) });
				}
				for (int i = 0; i <= 180; ++i) {
					const double ph = kPi * i / 180.0;
					sliceB.push_back({ ph * 180.0 / kPi, ev.evalParametric(x0, ph, 0.0, 0.0, 0.0, x0, ph, 0.0) });
				}
				const double sphVol = (1.0 / 3.0) * gaussLegendreIntegrate([&](double ph) {
					const double sph = std::sin(ph);
					return sph * gaussLegendreIntegrate([&](double th) {
						const double rho = ev.evalParametric(th, ph, 0.0, 0.0, 0.0, th, ph, 0.0);
						return rho * rho * rho;
					}, 0.0, kTwoPi, 16);
				}, 0.0, kPi, 20);
				lbl = wxString::FromUTF8("Sph rho = " + exprXY_->GetValue().ToStdString());
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Spherical);
				canvas3D_->setAxisLabels("X", "Y", "Z");
				set2DCurves({
					{ "Equator rho(th deg, pi/2)", "", accent_, sliceA },
					{ "Meridian rho(x0, phi deg)", "", wxColour(22, 163, 74), sliceB }
				}, false);
				ss << "Coords: Spherical rho = f(theta, phi)\n"
				   << "  theta in [0, 2pi], phi in [0, pi]\n"
				   << "  Enclosed Spherical Volume (1/3 int rho^3 sin(phi) dth dphi): " << sphVol;
			} else {
				// Polar 2D + 3D Cone: r = f(theta)
				for (size_t iv = 0; iv < NV; ++iv) {
					const double s = static_cast<double>(iv) / static_cast<double>(NV - 1);
					for (size_t iu = 0; iu < NU; ++iu) {
						const double th = kTwoPi * static_cast<double>(iu) / static_cast<double>(NU - 1);
						const double rr = ev.evalParametric(th, 0.0, 0.0, 0.0, 0.0, th, 0.0, 0.0);
						const size_t idx = iv * NU + iu;
						px[idx] = s * rr * std::cos(th);
						py[idx] = s * rr * std::sin(th);
						pz[idx] = (1.0 - s) * std::abs(rr);
						colM[idx] = rr;
					}
				}
				std::vector<Vec3> polarRim;
				for (int i = 0; i <= 240; ++i) {
					const double th = kTwoPi * i / 240.0;
					const double rr = ev.evalParametric(th, 0.0, 0.0, 0.0, 0.0, th, 0.0, 0.0);
					sliceA.push_back({ th * 180.0 / kPi, rr });
					polarRim.push_back({ rr * std::cos(th), rr * std::sin(th), 0.0 });
				}
				const double polarArea = 0.5 * gaussLegendreIntegrate([&](double th) {
					const double rr = ev.evalParametric(th, 0.0, 0.0, 0.0, 0.0, th, 0.0, 0.0);
					return rr * rr;
				}, 0.0, kTwoPi, 48);
				const double polarLen = gaussLegendreIntegrate([&](double th) {
					const double rr = ev.evalParametric(th, 0.0, 0.0, 0.0, 0.0, th, 0.0, 0.0);
					const double dr = (ev.evalParametric(th + 1e-4, 0.0, 0.0, 0.0, 0.0, th + 1e-4, 0.0, 0.0)
						- ev.evalParametric(th - 1e-4, 0.0, 0.0, 0.0, 0.0, th - 1e-4, 0.0, 0.0)) / 2e-4;
					return std::hypot(rr, dr);
				}, 0.0, kTwoPi, 48);
				lbl = wxString::FromUTF8("Polar r = " + exprXY_->GetValue().ToStdString());
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				canvas3D_->setAxisLabels("X=r*cos(th)", "Y=r*sin(th)", "|r|");
				if (appendLayer && !canvas3D_->allLayers().empty()) {
					canvas3D_->addParametricSurface(NU, NV, std::move(px), std::move(py), std::move(pz), lbl, std::move(colM), chosenCol);
				} else {
					canvas3D_->setTitle(lbl);
					canvas3D_->setParametricSurface(NU, NV, std::move(px), std::move(py), std::move(pz), std::move(colM), lbl, chosenCol);
				}
				canvas3D_->addCurve(std::move(polarRim), "Polar Curve (z=0)", wxColour(234, 122, 18), 3);
				syncLayersUI();
				set2DCurves({ { "r(theta deg)", "", accent_, sliceA } }, false);
				ss << "Coords: Polar r = f(theta) on [0, 2pi]\n"
				   << "  Polar Area (1/2 int r^2 dtheta) = " << polarArea << "  |  Arc Length = " << polarLen;
				outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
				return;
			}

			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addParametricSurface(NU, NV, std::move(px), std::move(py), std::move(pz), lbl, std::move(colM), chosenCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
			} else {
				canvas3D_->setTitle(lbl);
				canvas3D_->setParametricSurface(NU, NV, std::move(px), std::move(py), std::move(pz), std::move(colM), lbl, chosenCol);
			}
			syncLayersUI();
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// ---------------- Page 2: Calculus & Full Study of Functions ----------------
		void buildCalculusStudyPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* pChoice = new wxChoice(p, wxID_ANY);
			pChoice->Append("Rational + Vertical/Oblique Asymptote: (x^2 - 1)/(x - 2)");
			pChoice->Append("Cubic Extrema & Inflection: x^3 - 3*x + 1");
			pChoice->Append("Damped Gaussian: exp(-0.2*x^2)*cos(2*x)");
			pChoice->Append("Removable Singularity (Sinc): sin(x)/x");
			pChoice->Append("Logarithmic Bell: ln(x^2 + 1) - 0.1*x^2");
			pChoice->SetSelection(0);
			s->Add(pChoice, 0, wxEXPAND | wxALL, 6);

			s->Add(new wxStaticText(p, wxID_ANY, "1D Function f(x) (study, limits, integrals, Taylor):"), 0, wxLEFT | wxRIGHT, 6);
			auto* exprRow = new wxBoxSizer(wxHORIZONTAL);
			calcExpr_ = new wxTextCtrl(p, wxID_ANY, "(x^2 - 1)/(x - 2)");
			auto* addFnBtn = lockBtn(new wxButton(p, wxID_ANY, "Add Math Function...", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT));
			exprRow->Add(calcExpr_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			exprRow->Add(addFnBtn, 0, wxALIGN_CENTER_VERTICAL);
			s->Add(exprRow, 0, wxEXPAND | wxALL, 6);

			auto* g = new wxFlexGridSizer(2, 4, 6);
			g->AddGrowableCol(1, 1);

			g->Add(new wxStaticText(p, wxID_ANY, "Study Domain [a, b]:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* domRow = new wxBoxSizer(wxHORIZONTAL);
			calcAIn_ = new wxTextCtrl(p, wxID_ANY, "-6", wxDefaultPosition, wxSize(FromDIP(55), -1));
			calcBIn_ = new wxTextCtrl(p, wxID_ANY, "6", wxDefaultPosition, wxSize(FromDIP(55), -1));
			domRow->Add(calcAIn_, 1, wxRIGHT, 4); domRow->Add(calcBIn_, 1);
			g->Add(domRow, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "Integral Bounds [c, d]:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* intRow = new wxBoxSizer(wxHORIZONTAL);
			calcIntCIn_ = new wxTextCtrl(p, wxID_ANY, "-2", wxDefaultPosition, wxSize(FromDIP(55), -1));
			calcIntDIn_ = new wxTextCtrl(p, wxID_ANY, "1.5", wxDefaultPosition, wxSize(FromDIP(55), -1));
			intRow->Add(calcIntCIn_, 1, wxRIGHT, 4); intRow->Add(calcIntDIn_, 1);
			g->Add(intRow, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "Limit x -> c  &  Taylor x0:"), 0, wxALIGN_CENTER_VERTICAL);
			auto* limRow = new wxBoxSizer(wxHORIZONTAL);
			calcLimCIn_ = new wxTextCtrl(p, wxID_ANY, "2.0", wxDefaultPosition, wxSize(FromDIP(55), -1));
			calcTaylorX0In_ = new wxTextCtrl(p, wxID_ANY, "0.0", wxDefaultPosition, wxSize(FromDIP(55), -1));
			limRow->Add(calcLimCIn_, 1, wxRIGHT, 4); limRow->Add(calcTaylorX0In_, 1);
			g->Add(limRow, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "Taylor Degree N:"), 0, wxALIGN_CENTER_VERTICAL);
			calcTaylorDegSpin_ = new wxSpinCtrl(p, wxID_ANY, "5", wxDefaultPosition, wxSize(FromDIP(70), -1), wxSP_ARROW_KEYS, 1, 10, 5);
			g->Add(calcTaylorDegSpin_, 0, wxALIGN_LEFT);
			s->Add(g, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);

			auto* btnRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* studyBtn = lockBtn(new wxButton(p, wxID_ANY, "Full Study of f(x)"));
			auto* limBtn = lockBtn(new wxButton(p, wxID_ANY, "Limits & Asymptotes"));
			auto* intBtn = lockBtn(new wxButton(p, wxID_ANY, "Integrals & 3D Solid"));
			auto* tayBtn = lockBtn(new wxButton(p, wxID_ANY, "Taylor Series"));
			btnRow->Add(studyBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(limBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(intBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(tayBtn, 0, wxBOTTOM, 4);
			s->Add(btnRow, 0, wxEXPAND | wxALL, 6);

			pChoice->Bind(wxEVT_CHOICE, [this, pChoice](wxCommandEvent&) {
				const int i = pChoice->GetSelection();
				if (i == 0) { calcExpr_->SetValue("(x^2 - 1)/(x - 2)"); calcLimCIn_->SetValue("2.0"); calcIntCIn_->SetValue("-2"); calcIntDIn_->SetValue("1.5"); }
				else if (i == 1) { calcExpr_->SetValue("x^3 - 3*x + 1"); calcLimCIn_->SetValue("0.0"); calcIntCIn_->SetValue("-2"); calcIntDIn_->SetValue("2"); }
				else if (i == 2) { calcExpr_->SetValue("exp(-0.2*x^2)*cos(2*x)"); calcLimCIn_->SetValue("0.0"); calcIntCIn_->SetValue("-3"); calcIntDIn_->SetValue("3"); }
				else if (i == 3) { calcExpr_->SetValue("sin(x)/x"); calcLimCIn_->SetValue("0.0"); calcIntCIn_->SetValue("-6"); calcIntDIn_->SetValue("6"); }
				else if (i == 4) { calcExpr_->SetValue("ln(x^2 + 1) - 0.1*x^2"); calcLimCIn_->SetValue("0.0"); calcIntCIn_->SetValue("-3"); calcIntDIn_->SetValue("3"); }
				runCalculusStudy(0);
			});
			addFnBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				showAddMathFunctionDialog(calcExpr_, [this]() { runCalculusStudy(0); });
			});
			studyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCalculusStudy(0); });
			limBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCalculusStudy(1); });
			intBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCalculusStudy(2); });
			tayBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCalculusStudy(3); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "Calculus & Study");
		}

		void runCalculusStudy(int mode) {
			nsTimer_.Stop();
			MathEvaluator ev;
			std::string err, engName;
			if (!ev.compile(calcExpr_->GetValue().ToStdString(), selectedEngine(), err, engName)) {
				outCtrl_->SetValue(wxString::FromUTF8("Expression error: " + err));
				return;
			}
			const double a = parseNum(calcAIn_->GetValue(), -6.0);
			double b = parseNum(calcBIn_->GetValue(), 6.0);
			if (b <= a) b = a + 2.0;
			const double cInt = parseNum(calcIntCIn_->GetValue(), -2.0);
			const double dInt = parseNum(calcIntDIn_->GetValue(), 2.0);
			const double limC = parseNum(calcLimCIn_->GetValue(), 0.0);
			const double tx0 = parseNum(calcTaylorX0In_->GetValue(), 0.0);
			const int tDeg = calcTaylorDegSpin_ ? calcTaylorDegSpin_->GetValue() : 5;

			auto evalF = [&](double x) { return ev.eval(x, 0.0); };
			auto evalD1 = [&](double x) {
				const double h = 1e-4 * (std::max)(1.0, std::abs(x));
				return (evalF(x + h) - evalF(x - h)) / (2.0 * h);
			};
			auto evalD2 = [&](double x) {
				const double h = 5e-4 * (std::max)(1.0, std::abs(x));
				return (evalF(x + h) - 2.0 * evalF(x) + evalF(x - h)) / (h * h);
			};

			// One-sided limit probe helper
			auto analyzeOneSided = [&](double c, double dir) -> std::string {
				static constexpr double kH[6] = { 1e-2, 1e-3, 1e-4, 1e-5, 1e-6, 1e-7 };
				double vals[6] = {};
				int nFin = 0;
				for (int k = 0; k < 6; ++k) {
					vals[k] = evalF(c + dir * kH[k]);
					if (std::isfinite(vals[k])) ++nFin;
				}
				if (nFin == 0) return "undefined";
				if (std::isfinite(vals[4]) && std::isfinite(vals[5]) && std::abs(vals[5]) > 1e4 && std::abs(vals[5]) > std::abs(vals[3]) * 5.0) {
					return (vals[5] > 0.0) ? "+infinity" : "-infinity";
				}
				if (std::isfinite(vals[3]) && std::isfinite(vals[4]) && std::abs(vals[4] - vals[3]) < 1e-3 * (1.0 + std::abs(vals[4]))) {
					return fmtRealClean(vals[4], 5);
				}
				if (std::isfinite(vals[2]) && std::isfinite(vals[3]) && std::abs(vals[3] - vals[2]) < 1e-2 * (1.0 + std::abs(vals[3]))) {
					return fmtRealClean(vals[3], 4);
				}
				return std::isfinite(vals[4]) ? ("~" + fmtRealClean(vals[4], 4) + " (osc/steep)") : "undefined";
			};

			// Limits at +/-infinity and horizontal/oblique asymptotes
			auto analyzeInf = [&](double sgn) -> std::string {
				static constexpr double kX[4] = { 100.0, 500.0, 2500.0, 10000.0 };
				double vals[4] = {};
				for (int k = 0; k < 4; ++k) vals[k] = evalF(sgn * kX[k]);
				if (!std::isfinite(vals[3])) return "undefined / domain-limited";
				if (std::abs(vals[3] - vals[2]) < 1e-3 * (1.0 + std::abs(vals[3]))) {
					return fmtRealClean(vals[3], 5) + " (Horizontal asymptote y = " + fmtRealClean(vals[3], 4) + ")";
				}
				const double m2 = vals[2] / (sgn * kX[2]);
				const double m3 = vals[3] / (sgn * kX[3]);
				if (std::isfinite(m3) && std::abs(m3) > 1e-6 && std::abs(m3 - m2) < 1e-3 * (1.0 + std::abs(m3))) {
					const double q2 = vals[2] - m3 * (sgn * kX[2]);
					const double q3 = vals[3] - m3 * (sgn * kX[3]);
					if (std::abs(q3 - q2) < 1e-2 * (1.0 + std::abs(q3))) {
						return std::string(m3 * sgn > 0 ? "+inf" : "-inf")
							+ " (Oblique asymptote y = " + fmtRealClean(m3, 4) + "*x + " + fmtRealClean(q3, 4) + ")";
					}
				}
				if (std::abs(vals[3]) > std::abs(vals[2]) * 1.5 && std::abs(vals[3]) > 50.0) {
					return (vals[3] > 0.0) ? "+infinity" : "-infinity";
				}
				return "oscillating / unbounded (~" + fmtRealClean(vals[3], 3) + ")";
			};

			// Compute Taylor coefficients around tx0 using M=28 orthogonal Chebyshev nodes on [tx0-R, tx0+R]
			auto computeTaylor = [&](int deg, double x0) -> std::vector<double> {
				const int D = std::clamp(deg, 1, 10);
				const int K = (std::max)(D + 6, 14);
				const double R = (D <= 6) ? 0.5 : 0.35;
				constexpr int M = 28;
				std::vector<double> cheb(static_cast<size_t>(K) + 1, 0.0);
				for (int m = 0; m < M; ++m) {
					const double u = std::cos(kPi * (static_cast<double>(m) + 0.5) / static_cast<double>(M));
					const double fv = evalF(x0 + R * u);
					if (!std::isfinite(fv)) return {};
					double t0 = 1.0, t1 = u;
					cheb[0] += fv * t0;
					cheb[1] += fv * t1;
					for (int k = 2; k <= K; ++k) {
						const double tk = 2.0 * u * t1 - t0;
						cheb[static_cast<size_t>(k)] += fv * tk;
						t0 = t1; t1 = tk;
					}
				}
				cheb[0] /= static_cast<double>(M);
				for (int k = 1; k <= K; ++k) cheb[static_cast<size_t>(k)] *= (2.0 / static_cast<double>(M));

				// Convert Chebyshev basis T_k(u) -> monomial basis in u (up to D), then divide by R^k
				std::vector<double> mono(static_cast<size_t>(D) + 1, 0.0);
				std::vector<double> p0(static_cast<size_t>(D) + 1, 0.0), p1(static_cast<size_t>(D) + 1, 0.0);
				p0[0] = 1.0;
				mono[0] += cheb[0];
				if (D >= 1) {
					p1[1] = 1.0;
					mono[1] += cheb[1];
				}
				for (int k = 2; k <= K; ++k) {
					std::vector<double> pk(static_cast<size_t>(D) + 1, 0.0);
					for (int j = 1; j <= D; ++j) pk[static_cast<size_t>(j)] += 2.0 * p1[static_cast<size_t>(j - 1)];
					for (int j = 0; j <= D; ++j) pk[static_cast<size_t>(j)] -= p0[static_cast<size_t>(j)];
					for (int j = 0; j <= D; ++j) mono[static_cast<size_t>(j)] += cheb[static_cast<size_t>(k)] * pk[static_cast<size_t>(j)];
					p0 = std::move(p1);
					p1 = std::move(pk);
				}
				double rPow = 1.0;
				for (int k = 0; k <= D; ++k) {
					mono[static_cast<size_t>(k)] /= rPow;
					rPow *= R;
				}
				return mono;
			};

			auto evalTaylor = [](const std::vector<double>& c, double x, double x0) {
				if (c.empty()) return std::numeric_limits<double>::quiet_NaN();
				const double dx = x - x0;
				double acc = c.back();
				for (size_t k = c.size() - 1; k-- > 0;) acc = acc * dx + c[k];
				return acc;
			};

			// Scan [a, b] for domain, singularities, roots, critical points, inflections, min/max, parity
			const int NS = 480;
			const double hs = (b - a) / NS;
			std::vector<double> xs(static_cast<size_t>(NS) + 1), ys(static_cast<size_t>(NS) + 1), d1s(static_cast<size_t>(NS) + 1), d2s(static_cast<size_t>(NS) + 1);
			std::vector<double> finiteAbs;
			for (int i = 0; i <= NS; ++i) {
				const double x = a + i * hs;
				xs[static_cast<size_t>(i)] = x;
				ys[static_cast<size_t>(i)] = evalF(x);
				d1s[static_cast<size_t>(i)] = evalD1(x);
				d2s[static_cast<size_t>(i)] = evalD2(x);
				if (std::isfinite(ys[static_cast<size_t>(i)])) finiteAbs.push_back(std::abs(ys[static_cast<size_t>(i)]));
			}
			double yScale = 10.0;
			if (!finiteAbs.empty()) {
				std::sort(finiteAbs.begin(), finiteAbs.end());
				yScale = (std::max)(10.0, 25.0 * finiteAbs[finiteAbs.size() * 85 / 100]);
			}

			std::vector<double> roots, vertAsym, mins, maxs, inflections;
			double gMin = 1e18, gMax = -1e18, gMinX = a, gMaxX = a;
			size_t finCount = 0;
			auto pushUnique = [](std::vector<double>& v, double x, double tol) {
				for (double e : v) if (std::abs(e - x) < tol) return;
				v.push_back(x);
			};
			auto refineZero = [&](const auto& fn, double lo, double hi, double flo) {
				for (int k = 0; k < 32; ++k) {
					const double mid = 0.5 * (lo + hi);
					const double fm = fn(mid);
					if (!std::isfinite(fm)) break;
					if ((flo <= 0.0 && fm <= 0.0) || (flo >= 0.0 && fm >= 0.0)) { lo = mid; flo = fm; }
					else hi = mid;
				}
				return 0.5 * (lo + hi);
			};

			for (int i = 0; i <= NS; ++i) {
				const size_t idx = static_cast<size_t>(i);
				const double y = ys[idx];
				if (std::isfinite(y) && std::abs(y) <= yScale) {
					++finCount;
					if (y < gMin) { gMin = y; gMinX = xs[idx]; }
					if (y > gMax) { gMax = y; gMaxX = xs[idx]; }
				}
				if (i == 0) continue;
				const double y0 = ys[idx - 1], x0s = xs[idx - 1], x1s = xs[idx];
				const bool poleJump = (!std::isfinite(y0) != !std::isfinite(y))
					|| (std::isfinite(y0) && std::isfinite(y) && std::abs(y - y0) > yScale * 0.8 && (y0 * y <= 0.0 || std::abs(y) > yScale * 0.5 || std::abs(y0) > yScale * 0.5));
				if (poleJump) {
					auto invF = [&](double x) {
						const double v = evalF(x);
						return std::isfinite(v) && std::abs(v) > 1e-12 ? (1.0 / v) : 0.0;
					};
					const double v0 = invF(x0s);
					const double xv = refineZero(invF, x0s, x1s, v0);
					if (std::abs(evalF(xv + 1e-4)) > 50.0 || !std::isfinite(evalF(xv))) {
						pushUnique(vertAsym, xv, hs * 3.0);
					}
					continue;
				}
				if (std::isfinite(y0) && std::isfinite(y) && ((y0 <= 0.0 && y > 0.0) || (y0 >= 0.0 && y < 0.0))) {
					const double zr = refineZero(evalF, x0s, x1s, y0);
					if (std::abs(evalF(zr)) < 1e-2) pushUnique(roots, zr, hs * 2.0);
				}
				const double d1a = d1s[idx - 1], d1b = d1s[idx];
				if (std::isfinite(d1a) && std::isfinite(d1b) && ((d1a <= 0.0 && d1b > 0.0) || (d1a >= 0.0 && d1b < 0.0))) {
					const double xc = refineZero(evalD1, x0s, x1s, d1a);
					if (std::isfinite(evalF(xc)) && std::abs(evalF(xc)) < yScale) {
						if (d1a < 0.0 && d1b > 0.0) pushUnique(mins, xc, hs * 2.0);
						else pushUnique(maxs, xc, hs * 2.0);
					}
				}
				const double d2a = d2s[idx - 1], d2b = d2s[idx];
				if (std::isfinite(d2a) && std::isfinite(d2b) && ((d2a <= 0.0 && d2b > 0.0) || (d2a >= 0.0 && d2b < 0.0))) {
					const double xi = refineZero(evalD2, x0s, x1s, d2a);
					if (std::isfinite(evalF(xi)) && std::abs(evalF(xi)) < yScale) pushUnique(inflections, xi, hs * 2.0);
				}
			}

			// Parity check
			bool evenOk = true, oddOk = true;
			int parityTested = 0;
			for (int k = 1; k <= 12; ++k) {
				const double xp = (b - a) * 0.04 * k;
				const double fp = evalF(xp), fn = evalF(-xp);
				if (std::isfinite(fp) && std::isfinite(fn)) {
					++parityTested;
					if (std::abs(fp - fn) > 1e-4 * (1.0 + std::abs(fp))) evenOk = false;
					if (std::abs(fp + fn) > 1e-4 * (1.0 + std::abs(fp))) oddOk = false;
				}
			}
			const std::string parityStr = (parityTested < 3) ? "Undetermined"
				: (evenOk ? "Even (f(-x) = f(x))" : (oddOk ? "Odd (f(-x) = -f(x))" : "Neither even nor odd"));

			// Integrals on [cInt, dInt]
			const double loI = (std::min)(cInt, dInt), hiI = (std::max)(cInt, dInt);
			const double signI = (dInt >= cInt) ? 1.0 : -1.0;
			const double glDef = signI * gaussLegendreIntegrate(evalF, loI, hiI, 64);
			const double glAbs = gaussLegendreIntegrate([&](double x) { return std::abs(evalF(x)); }, loI, hiI, 64);
			const double glSq = gaussLegendreIntegrate([&](double x) { const double v = evalF(x); return v * v; }, loI, hiI, 64);
			const double arcLen = gaussLegendreIntegrate([&](double x) { return std::hypot(1.0, evalD1(x)); }, loI, hiI, 64);
			const double volRev = kPi * glSq;
			const double surfRev = 2.0 * kPi * gaussLegendreIntegrate([&](double x) {
				return std::abs(evalF(x)) * std::hypot(1.0, evalD1(x));
			}, loI, hiI, 64);
			const double spanI = hiI - loI;
			const double avgVal = (spanI > 1e-12) ? (glDef / spanI) : 0.0;
			const double rmsVal = (spanI > 1e-12 && glSq >= 0.0) ? std::sqrt(glSq / spanI) : std::numeric_limits<double>::quiet_NaN();

			// Build safe clamped 2D plot curves (breaking cleanly across poles)
			const double qNaN = std::numeric_limits<double>::quiet_NaN();
			std::vector<std::pair<double, double>> fPts, d1Pts, d2Pts, fIntPts, tayPts, markerPts;
			const auto tCoeffs = computeTaylor(tDeg, tx0);
			double cumInt = 0.0, taylorMaxErr = 0.0;
			for (int i = 0; i <= NS; ++i) {
				const size_t idx = static_cast<size_t>(i);
				const double y = (std::isfinite(ys[idx]) && std::abs(ys[idx]) <= yScale) ? ys[idx] : qNaN;
				const double d1 = (std::isfinite(d1s[idx]) && std::abs(d1s[idx]) <= yScale * 2.0) ? d1s[idx] : qNaN;
				const double d2 = (std::isfinite(d2s[idx]) && std::abs(d2s[idx]) <= yScale * 4.0) ? d2s[idx] : qNaN;
				fPts.push_back({ xs[idx], y });
				d1Pts.push_back({ xs[idx], d1 });
				d2Pts.push_back({ xs[idx], d2 });
				if (i > 0 && std::isfinite(ys[idx - 1]) && std::isfinite(ys[idx]) && std::abs(ys[idx - 1]) <= yScale && std::abs(ys[idx]) <= yScale) {
					cumInt += 0.5 * (ys[idx - 1] + ys[idx]) * hs;
				}
				fIntPts.push_back({ xs[idx], cumInt });
				const double tv = evalTaylor(tCoeffs, xs[idx], tx0);
				tayPts.push_back({ xs[idx], (std::isfinite(tv) && std::abs(tv) <= yScale) ? tv : qNaN });
				if (std::isfinite(y) && std::isfinite(tv)) taylorMaxErr = (std::max)(taylorMaxErr, std::abs(y - tv));
			}
			for (double r : roots) markerPts.push_back({ r, 0.0 });
			for (double xm : mins) markerPts.push_back({ xm, evalF(xm) });
			for (double xM : maxs) markerPts.push_back({ xM, evalF(xM) });
			for (double xi : inflections) markerPts.push_back({ xi, evalF(xi) });

			// 2D & 3D plotting per mode
			const wxColour chosenCol = consumeNextChosenColor();
			if (mode == 2) {
				// Plot 3D Solid of Revolution around X-axis
				const size_t NX = 40, NT = 28;
				std::vector<double> px(NX * NT), py(NX * NT), pz(NX * NT), colM(NX * NT);
				for (size_t ix = 0; ix < NX; ++ix) {
					const double x = loI + (hiI - loI) * static_cast<double>(ix) / static_cast<double>(NX - 1);
					const double rv = evalF(x);
					const double rad = (std::isfinite(rv) && std::abs(rv) <= yScale) ? rv : qNaN;
					for (size_t it = 0; it < NT; ++it) {
						const double th = kTwoPi * static_cast<double>(it) / static_cast<double>(NT - 1);
						const size_t k = ix * NT + it;
						px[k] = x;
						py[k] = rad * std::cos(th);
						pz[k] = rad * std::sin(th);
						colM[k] = std::abs(rad);
					}
				}
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
				canvas3D_->setAxisLabels("X", "Y=f(x)cos(th)", "Z=f(x)sin(th)");
				canvas3D_->setTitle(wxString::FromUTF8("Solid of Revolution: " + calcExpr_->GetValue().ToStdString()));
				canvas3D_->setParametricSurface(NX, NT, std::move(px), std::move(py), std::move(pz), std::move(colM),
					"Solid of Revolution", chosenCol);
				set2DCurves({
					{ "f(x)", "", accent_, fPts },
					{ "Integral F(x)", "", wxColour(234, 122, 18), fIntPts }
				}, false);
			} else if (mode == 3) {
				std::vector<Curve2DSpec> cs = {
					{ "f(x)", "", accent_, fPts },
					{ "Taylor T_N(x)", "", wxColour(22, 163, 74), tayPts }
				};
				set2DCurvesStyled(cs, false);
				std::vector<Vec3> curve3;
				for (size_t i = 0; i < fPts.size(); ++i) {
					if (std::isfinite(fPts[i].second)) curve3.push_back({ fPts[i].first, fPts[i].second, std::isfinite(tayPts[i].second) ? tayPts[i].second : 0.0 });
				}
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cartesian);
				canvas3D_->setAxisLabels("x", "f(x)", "T_N(x)");
				canvas3D_->setTitle("f(x) vs Taylor T_N(x)");
				canvas3D_->setCurve(std::move(curve3), "Taylor Curve", chosenCol.IsOk() ? chosenCol : accent_, 3);
			} else {
				std::vector<Curve2DSpec> cs = {
					{ "f(x)", "", accent_, fPts },
					{ "f'(x)", "", wxColour(22, 163, 74), d1Pts },
					{ "f''(x)", "", wxColour(168, 85, 247), d2Pts },
					{ "Integral F(x)", "", wxColour(234, 122, 18), fIntPts }
				};
				if (!markerPts.empty()) cs.push_back({ "Roots/Extrema/Infl", "", wxColour(239, 68, 68), markerPts, true });
				set2DCurvesStyled(cs, false);

				std::vector<Vec3> curve3;
				for (size_t i = 0; i <= static_cast<size_t>(NS); ++i) {
					if (std::isfinite(ys[i]) && std::abs(ys[i]) <= yScale && std::isfinite(d1s[i]) && std::abs(d1s[i]) <= yScale * 2.0) {
						curve3.push_back({ xs[i], ys[i], d1s[i] });
					}
				}
				canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cartesian);
				canvas3D_->setAxisLabels("x", "f(x)", "f'(x)");
				canvas3D_->setTitle(wxString::FromUTF8("Study Phase Curve: " + calcExpr_->GetValue().ToStdString()));
				canvas3D_->setCurve(std::move(curve3), "Calculus (x, f, f')", chosenCol.IsOk() ? chosenCol : accent_, 3);
				canvas3D_->clearPins();
				int pn = 1;
				for (double r : roots) {
					if (pn > 8) break;
					canvas3D_->addOrUpdatePin(wxString::Format("Root%d", pn++), { r, 0.0, evalD1(r) }, wxColour(239, 68, 68));
				}
				for (double xm : mins) {
					if (pn > 12) break;
					canvas3D_->addOrUpdatePin(wxString::Format("Min%d", pn++), { xm, evalF(xm), 0.0 }, wxColour(34, 197, 94));
				}
				for (double xM : maxs) {
					if (pn > 16) break;
					canvas3D_->addOrUpdatePin(wxString::Format("Max%d", pn++), { xM, evalF(xM), 0.0 }, wxColour(245, 158, 11));
				}
			}
			syncLayersUI();

			auto fmtList = [](const std::vector<double>& v, size_t maxN = 8) {
				if (v.empty()) return std::string("none");
				std::ostringstream o;
				for (size_t i = 0; i < (std::min)(v.size(), maxN); ++i) o << (i ? ", " : "") << fmtRealClean(v[i], 4);
				if (v.size() > maxN) o << ", ...";
				return o.str();
			};

			std::ostringstream ss;
			ss << "=== Calculus & Study of f(x) (" << engName << ") ===\n";
			if (mode == 0 || mode == 1) {
				ss << "LIMITS & ASYMPTOTES:\n"
				   << "  At x -> " << fmtRealClean(limC, 4) << ":  Left = " << analyzeOneSided(limC, -1.0)
				   << "  |  Right = " << analyzeOneSided(limC, 1.0)
				   << "  |  f(c) = " << fmtRealClean(evalF(limC), 5) << "\n"
				   << "  As x -> -inf: " << analyzeInf(-1.0) << "\n"
				   << "  As x -> +inf: " << analyzeInf(1.0) << "\n"
				   << "  Vertical Asymptotes / Poles on [" << a << ", " << b << "]: " << fmtList(vertAsym) << "\n";
			}
			if (mode == 0) {
				ss << "FUNCTION STUDY on [" << a << ", " << b << "] (valid samples: " << finCount << "/" << (NS + 1) << "):\n"
				   << "  Parity: " << parityStr << "  |  y-intercept f(0) = " << fmtRealClean(evalF(0.0), 5) << "\n"
				   << "  Roots (Zeros f(x)=0): " << fmtList(roots) << "\n"
				   << "  Local Minima (f'=0, f''>0): " << fmtList(mins) << "\n"
				   << "  Local Maxima (f'=0, f''<0): " << fmtList(maxs) << "\n"
				   << "  Inflection Points (f''=0): " << fmtList(inflections) << "\n"
				   << "  Sampled Range: min=" << fmtRealClean(gMin, 4) << " (@ " << fmtRealClean(gMinX, 3)
				   << "), max=" << fmtRealClean(gMax, 4) << " (@ " << fmtRealClean(gMaxX, 3) << ")\n";
			}
			if (mode == 0 || mode == 2) {
				ss << "INTEGRALS & GEOMETRY on [" << cInt << ", " << dInt << "] (8-pt Gauss-Legendre):\n"
				   << "  Definite Integral int f(x)dx = " << fmtRealClean(glDef, 6)
				   << "  |  Geometric Area int |f(x)|dx = " << fmtRealClean(glAbs, 6) << "\n"
				   << "  Mean = " << fmtRealClean(avgVal, 5) << "  |  RMS = " << fmtRealClean(rmsVal, 5)
				   << "  |  Arc Length = " << fmtRealClean(arcLen, 6) << "\n"
				   << "  Volume of Revolution (X-axis) = " << fmtRealClean(volRev, 6)
				   << "  |  Surface Area = " << fmtRealClean(surfRev, 6) << "\n";
			}
			if (mode == 0 || mode == 3) {
				ss << "TAYLOR POLYNOMIAL T_" << tDeg << "(x) around x0 = " << fmtRealClean(tx0, 4) << ":\n";
				if (tCoeffs.empty()) {
					ss << "  (Could not expand around x0; check domain near x0)\n";
				} else {
					ss << "  T_" << tDeg << "(x) = ";
					bool anyTerm = false;
					for (size_t k = 0; k < tCoeffs.size(); ++k) {
						const double ck = tCoeffs[k];
						if (std::abs(ck) < 1e-8) continue;
						if (anyTerm) ss << (ck >= 0.0 ? " + " : " - ");
						else if (ck < 0.0) ss << "-";
						ss << fmtRealClean(std::abs(ck), 5);
						if (k == 1) ss << "*(x" << (tx0 >= 0.0 ? "-" : "+") << fmtRealClean(std::abs(tx0), 3) << ")";
						else if (k > 1) ss << "*(x" << (tx0 >= 0.0 ? "-" : "+") << fmtRealClean(std::abs(tx0), 3) << ")^" << k;
						anyTerm = true;
					}
					if (!anyTerm) ss << "0";
					ss << "\n  Max |f(x) - T_N(x)| on [" << a << ", " << b << "] = " << fmtRealClean(taylorMaxErr, 6) << "\n";
				}
			}
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// ---------------- Page 2: Differential Equations & Cauchy IVP ----------------
		void buildOdeCauchyPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* pChoice = new wxChoice(p, wxID_ANY);
			pChoice->Append("Damped Harmonic Oscillator: -0.35*y' - 4.0*y");
			pChoice->Append("Van der Pol Limit Cycle: 1.4*(1 - y^2)*y' - y");
			pChoice->Append("Driven Duffing Resonance: -0.2*y' + y - y^3 + 0.4*cos(1.2*t)");
			pChoice->Append("Nonlinear Pendulum: -9.81*sin(y) - 0.15*y'");
			pChoice->SetSelection(0);
			s->Add(pChoice, 0, wxEXPAND | wxALL, 6);

			s->Add(new wxStaticText(p, wxID_ANY, "Cauchy IVP   y'' = F(t, y, yp)   (use y, yp, t):"), 0, wxLEFT | wxRIGHT, 6);
			odeExpr_ = new wxTextCtrl(p, wxID_ANY, "-0.35*yp - 4.0*y");
			s->Add(odeExpr_, 0, wxEXPAND | wxALL, 6);

			auto* g = new wxFlexGridSizer(2, 4, 6);
			g->AddGrowableCol(1, 1);
			g->Add(new wxStaticText(p, wxID_ANY, "y(0), y'(0):"), 0, wxALIGN_CENTER_VERTICAL);
			auto* icRow = new wxBoxSizer(wxHORIZONTAL);
			odeY0_ = new wxTextCtrl(p, wxID_ANY, "2.0", wxDefaultPosition, wxSize(FromDIP(55), -1));
			odeV0_ = new wxTextCtrl(p, wxID_ANY, "0.0", wxDefaultPosition, wxSize(FromDIP(55), -1));
			icRow->Add(odeY0_, 1, wxRIGHT, 4); icRow->Add(odeV0_, 1);
			g->Add(icRow, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "tEnd:"), 0, wxALIGN_CENTER_VERTICAL);
			odeTend_ = new wxTextCtrl(p, wxID_ANY, "18.0");
			g->Add(odeTend_, 1, wxEXPAND);
			s->Add(g, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);

			auto* btnRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* runBtn = lockBtn(new wxButton(p, wxID_ANY, "Solve Cauchy (Replace 3D)"));
			auto* addBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add Curve"));
			btnRow->Add(runBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(addBtn, 0, wxBOTTOM, 4);
			s->Add(btnRow, 0, wxEXPAND | wxALL, 6);

			pChoice->Bind(wxEVT_CHOICE, [this, pChoice](wxCommandEvent&) {
				const int i = pChoice->GetSelection();
				if (i == 0) { odeExpr_->SetValue("-0.35*yp - 4.0*y"); odeY0_->SetValue("2.0"); odeV0_->SetValue("0.0"); odeTend_->SetValue("18.0"); }
				else if (i == 1) { odeExpr_->SetValue("1.4*(1 - y^2)*yp - y"); odeY0_->SetValue("0.2"); odeV0_->SetValue("0.0"); odeTend_->SetValue("25.0"); }
				else if (i == 2) { odeExpr_->SetValue("-0.2*yp + y - y^3 + 0.4*cos(1.2*t)"); odeY0_->SetValue("0.5"); odeV0_->SetValue("0.0"); odeTend_->SetValue("35.0"); }
				else if (i == 3) { odeExpr_->SetValue("-9.81*sin(y) - 0.15*yp"); odeY0_->SetValue("2.6"); odeV0_->SetValue("0.0"); odeTend_->SetValue("16.0"); }
				if (canvas3D_->allLayers().empty()) runOdeCauchy(false);
				else outCtrl_->AppendText("\nLoaded ODE preset - click '+ Add Curve' to overlay or 'Solve Cauchy (Replace 3D)'.\n");
			});
			runBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runOdeCauchy(false); });
			addBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runOdeCauchy(true); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "ODE / Cauchy");
		}

		void runOdeCauchy(bool appendLayer = false) {
			nsTimer_.Stop();
			std::string raw = odeExpr_->GetValue().ToStdString();
			MathEvaluator ev;
			std::string err, eng;
			if (!ev.compile(raw, selectedEngine(), err, eng)) {
				outCtrl_->SetValue(wxString::FromUTF8("ODE Error: " + err + " (use 'yp' for y')"));
				return;
			}
			double y = parseNum(odeY0_->GetValue(), 2.0);
			double yp = parseNum(odeV0_->GetValue(), 0.0);
			const double tEnd = (std::max)(1.0, parseNum(odeTend_->GetValue(), 18.0));
			const int steps = 500;
			const double dt = tEnd / steps;

			std::vector<std::pair<double, double>> yPts, vPts;
			std::vector<Vec3> curve3D;
			double yMin = y, yMax = y;
			for (int i = 0; i <= steps; ++i) {
				const double t = i * dt;
				yPts.push_back({ t, y });
				vPts.push_back({ t, yp });
				curve3D.push_back({ t, y, yp });
				yMin = (std::min)(yMin, y); yMax = (std::max)(yMax, y);
				auto rhs = [&](double tt, double yy, double vv) { return ev.eval(tt, yy, vv, tt); };
				const double k1y = yp, k1v = rhs(t, y, yp);
				const double k2y = yp + 0.5 * dt * k1v, k2v = rhs(t + 0.5 * dt, y + 0.5 * dt * k1y, k2y);
				const double k3y = yp + 0.5 * dt * k2v, k3v = rhs(t + 0.5 * dt, y + 0.5 * dt * k2y, k3y);
				const double k4y = yp + dt * k3v,       k4v = rhs(t + dt,       y + dt * k3y,       k4y);
				y += (dt / 6.0) * (k1y + 2 * k2y + 2 * k3y + k4y);
				yp += (dt / 6.0) * (k1v + 2 * k2v + 2 * k3v + k4v);
				if (!std::isfinite(y) || std::abs(y) > 1e6) break;
			}

			const wxColour chosenCol = consumeNextChosenColor();
			const wxColour col2d = chosenCol.IsOk() ? chosenCol : accent_;
			const wxString label = wxString::FromUTF8("ODE: " + raw);

			canvas3D_->setAxisLabels("t", "y(t)", "y'(t)");
			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addCurve(std::move(curve3D), label, chosenCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
				set2DCurves({
					{ "y(t) [" + raw + "]", "", col2d, yPts }
				}, true);
			} else {
				canvas3D_->setTitle(wxString::FromUTF8("3D Cauchy Trajectory (t, y, y')"));
				canvas3D_->setCurve(std::move(curve3D), label, chosenCol);
				set2DCurves({
					{ "y(t)", "", col2d, yPts },
					{ "y'(t)", "", wxColour(22, 163, 74), vPts }
				}, false);
			}
			syncLayersUI();

			std::ostringstream ss;
			ss << "Cauchy IVP Solver (RK4 via " << eng << ")\n"
			   << "y'' = " << raw << "   |   IC: y(0)=" << odeY0_->GetValue().ToStdString() << ", y'(0)=" << odeV0_->GetValue().ToStdString() << "\n"
			   << "End state at t=" << tEnd << ": y=" << y << ", y'=" << yp << "\n"
			   << "Envelope range: y in [" << yMin << ", " << yMax << "]";
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// ---------------- Page 3: Vector Fields, Maxwell, Rotor/Div, Navier-Stokes ----------------
		void buildVectorPhysicsPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			vfPreset_ = new wxChoice(p, wxID_ANY);
			vfPreset_->Append("Rotor / Vortex: (-y, x, 0.35*sin(x))");
			vfPreset_->Append("Maxwell EM Wave & Poynting Flux E=(0,cos(x),0), B=(0,0,cos(x))");
			vfPreset_->Append("Electrostatic Dipole / Point Charge (Divergence)");
			vfPreset_->Append("Navier-Stokes 2D Incompressible Vorticity Simulator");
			vfPreset_->SetSelection(0);
			s->Add(vfPreset_, 0, wxEXPAND | wxALL, 6);

			auto* fg = new wxFlexGridSizer(2, 4, 6);
			fg->AddGrowableCol(1, 1);
			fg->Add(new wxStaticText(p, wxID_ANY, "Fx(x,y,z):"), 0, wxALIGN_CENTER_VERTICAL);
			fxIn_ = new wxTextCtrl(p, wxID_ANY, "-y"); fg->Add(fxIn_, 1, wxEXPAND);
			fg->Add(new wxStaticText(p, wxID_ANY, "Fy(x,y,z):"), 0, wxALIGN_CENTER_VERTICAL);
			fyIn_ = new wxTextCtrl(p, wxID_ANY, "x"); fg->Add(fyIn_, 1, wxEXPAND);
			fg->Add(new wxStaticText(p, wxID_ANY, "Fz(x,y,z):"), 0, wxALIGN_CENTER_VERTICAL);
			fzIn_ = new wxTextCtrl(p, wxID_ANY, "0.35*sin(x)"); fg->Add(fzIn_, 1, wxEXPAND);
			s->Add(fg, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);

			auto* btnRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* evalBtn = lockBtn(new wxButton(p, wxID_ANY, "Plot Field (Replace)"));
			auto* addVecBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add Field"));
			nsAnimBtn_ = lockBtn(new wxButton(p, wxID_ANY, "Pause NS"));
			nsAnimBtn_->SetLabel("Start NS");
			btnRow->Add(evalBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(addVecBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(nsAnimBtn_, 0, wxBOTTOM, 4);
			s->Add(btnRow, 0, wxEXPAND | wxALL, 6);

			vfPreset_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
				const int i = vfPreset_->GetSelection();
				if (i == 0) { fxIn_->SetValue("-y"); fyIn_->SetValue("x"); fzIn_->SetValue("0.35*sin(x)"); if (canvas3D_->allLayers().empty()) runVectorField(false); }
				else if (i == 1) { fxIn_->SetValue("0"); fyIn_->SetValue("cos(x)"); fzIn_->SetValue("0"); if (canvas3D_->allLayers().empty()) runVectorField(false); }
				else if (i == 2) { fxIn_->SetValue("x/(x^2+y^2+z^2+0.4)^1.5"); fyIn_->SetValue("y/(x^2+y^2+z^2+0.4)^1.5"); fzIn_->SetValue("z/(x^2+y^2+z^2+0.4)^1.5"); if (canvas3D_->allLayers().empty()) runVectorField(false); }
				else if (i == 3) { initNavierStokes(); stepNavierStokes(); }
			});
			evalBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				if (vfPreset_->GetSelection() == 3) { initNavierStokes(); stepNavierStokes(); }
				else runVectorField(false);
			});
			addVecBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				if (vfPreset_->GetSelection() == 3) { initNavierStokes(); stepNavierStokes(); }
				else runVectorField(true);
			});
			nsAnimBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				if (nsTimer_.IsRunning()) {
					nsTimer_.Stop();
					nsAnimBtn_->SetLabel("Start NS");
				} else {
					vfPreset_->SetSelection(3);
					if (nsU_.empty()) initNavierStokes();
					nsTimer_.Start(65);
					nsAnimBtn_->SetLabel("Pause NS");
				}
			});

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "Maxwell / Fluid");
		}

		void runVectorField(bool appendLayer = false) {
			nsTimer_.Stop();
			nsAnimBtn_->SetLabel("Start NS");
			MathEvaluator ex, ey, ez;
			std::string err, eng;
			if (!ex.compile(fxIn_->GetValue().ToStdString(), selectedEngine(), err, eng)
				|| !ey.compile(fyIn_->GetValue().ToStdString(), selectedEngine(), err, eng)
				|| !ez.compile(fzIn_->GetValue().ToStdString(), selectedEngine(), err, eng)) {
				outCtrl_->SetValue(wxString::FromUTF8("Vector field error: " + err));
				return;
			}

			const double px = 0.7, py = 0.4, pz = 0.2, h = 1e-4;
			const double dFx_dx = (ex.eval(px + h, py, pz) - ex.eval(px - h, py, pz)) / (2 * h);
			const double dFx_dy = (ex.eval(px, py + h, pz) - ex.eval(px, py - h, pz)) / (2 * h);
			const double dFx_dz = (ex.eval(px, py, pz + h) - ex.eval(px, py, pz - h)) / (2 * h);
			const double dFy_dx = (ey.eval(px + h, py, pz) - ey.eval(px - h, py, pz)) / (2 * h);
			const double dFy_dy = (ey.eval(px, py + h, pz) - ey.eval(px, py - h, pz)) / (2 * h);
			const double dFy_dz = (ey.eval(px, py, pz + h) - ey.eval(px, py, pz - h)) / (2 * h);
			const double dFz_dx = (ez.eval(px + h, py, pz) - ez.eval(px - h, py, pz)) / (2 * h);
			const double dFz_dy = (ez.eval(px, py + h, pz) - ez.eval(px, py - h, pz)) / (2 * h);
			const double dFz_dz = (ez.eval(px, py, pz + h) - ez.eval(px, py, pz - h)) / (2 * h);

			const double divF = dFx_dx + dFy_dy + dFz_dz;
			const Vec3 curlF{ dFz_dy - dFy_dz, dFx_dz - dFz_dx, dFy_dx - dFx_dy };

			const wxColour chosenCol = consumeNextChosenColor();
			const wxColour arrBaseCol = chosenCol.IsOk() ? chosenCol : accent_;

			std::vector<VectorArrow3D> arrows;
			for (int ix = -2; ix <= 2; ++ix) {
				for (int iy = -2; iy <= 2; ++iy) {
					for (int iz = -1; iz <= 1; ++iz) {
						const double x = ix * 1.1, y = iy * 1.1, z = iz * 1.1;
						Vec3 d{ ex.eval(x, y, z), ey.eval(x, y, z), ez.eval(x, y, z) };
						const double mag = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
						if (mag > 1e-6) {
							const double s = (std::min)(1.0, mag) / mag;
							d.x *= s; d.y *= s; d.z *= s;
						}
						arrows.push_back({ { x, y, z }, d, iz == 0 ? arrBaseCol : wxColour(22, 163, 74) });
					}
				}
			}
			const int N2 = 18;
			std::vector<double> gx(N2), gy(N2), gz(static_cast<size_t>(N2) * N2);
			std::vector<std::pair<double, double>> sliceEx, sliceRot;
			for (int i = 0; i < N2; ++i) {
				gx[i] = -2.5 + 5.0 * i / (N2 - 1);
				gy[i] = gx[i];
				const double x = gx[i];
				sliceEx.push_back({ x, ey.eval(x, 0.0, 0.0) });
				sliceRot.push_back({ x, (ey.eval(x + h, 0, 0) - ey.eval(x - h, 0, 0)) / (2 * h) });
			}
			for (int r = 0; r < N2; ++r) {
				for (int c = 0; c < N2; ++c) {
					const double u = ex.eval(gx[c], gy[r], 0.0);
					const double v = ey.eval(gx[c], gy[r], 0.0);
					const double w = ez.eval(gx[c], gy[r], 0.0);
					gz[static_cast<size_t>(r) * N2 + c] = std::sqrt(u * u + v * v + w * w);
				}
			}

			const wxString lbl = wxString::FromUTF8("F=(" + fxIn_->GetValue().ToStdString() + "," + fyIn_->GetValue().ToStdString() + "," + fzIn_->GetValue().ToStdString() + ")");
			canvas3D_->setAxisLabels("X", "Y", "|F| & Vectors");
			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addSurface(gx, gy, gz, lbl + " |F|", {}, chosenCol);
				canvas3D_->addVectors(std::move(arrows), 0.55, lbl + " Vec", arrBaseCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
				set2DCurves({ { "Fy(x,0,0)", "", arrBaseCol, sliceEx } }, true);
			} else {
				canvas3D_->setTitle("3D Vector Field F(x,y,z) + |F| Plane");
				canvas3D_->setSurfaceAndVectors(std::move(gx), std::move(gy), std::move(gz), std::move(arrows), 0.55, lbl + " |F|", chosenCol);
				set2DCurves({
					{ "Fy(x,0,0)", "", arrBaseCol, sliceEx },
					{ "dFy/dx (Curl-Z)", "", wxColour(234, 122, 18), sliceRot }
				}, false);
			}
			syncLayersUI();

			std::ostringstream ss;
			ss << "Vector Calculus @ probe (0.7, 0.4, 0.2):\n"
			   << "  Divergence  nabla . F  = " << divF << "\n"
			   << "  Rotor / Curl nabla x F = (" << curlF.x << ", " << curlF.y << ", " << curlF.z << ")\n";
			if (vfPreset_->GetSelection() == 1) {
				const double Ex = 0, Ey = std::cos(px), Ez = 0;
				const double Bx = 0, By = 0, Bz = std::cos(px);
				const Vec3 S{ Ey * Bz - Ez * By, Ez * Bx - Ex * Bz, Ex * By - Ey * Bx };
				ss << "Maxwell Plane Wave: div(E)=0, div(B)=0\n"
				   << "  Faraday: curl(E) = -dB/dt = (0, 0, " << -std::sin(px) << ")\n"
				   << "  Poynting Flux S = E x B = (" << S.x << ", " << S.y << ", " << S.z << ")";
			}
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// Minimal 2D incompressible Navier-Stokes Chorin Projection Solver
		static constexpr int kNsN = 20;
		void initNavierStokes() {
			nsTime_ = 0.0;
			nsU_.assign(kNsN * kNsN, 0.0);
			nsV_.assign(kNsN * kNsN, 0.0);
			nsP_.assign(kNsN * kNsN, 0.0);
			for (int j = 0; j < kNsN; ++j) {
				const double y = kPi * (j + 0.5) / kNsN;
				for (int i = 0; i < kNsN; ++i) {
					const double x = kPi * (i + 0.5) / kNsN;
					nsU_[j * kNsN + i] = std::sin(2 * x) * std::cos(2 * y);
					nsV_[j * kNsN + i] = -std::cos(2 * x) * std::sin(2 * y);
				}
			}
		}

		void stepNavierStokes() {
			if (nsU_.empty()) initNavierStokes();
			const int N = kNsN;
			const double h = kPi / N;
			const double dt = 0.025, nu = 0.04;
			std::vector<double> u1 = nsU_, v1 = nsV_;
			auto idx = [&](int i, int j) {
				const int wi = (i % N + N) % N;
				const int wj = (j % N + N) % N;
				return wj * N + wi;
			};
			for (int j = 0; j < N; ++j) {
				for (int i = 0; i < N; ++i) {
					const int k = idx(i, j);
					const double u = nsU_[k], v = nsV_[k];
					const double dudx = (nsU_[idx(i + 1, j)] - nsU_[idx(i - 1, j)]) / (2 * h);
					const double dudy = (nsU_[idx(i, j + 1)] - nsU_[idx(i, j - 1)]) / (2 * h);
					const double dvdx = (nsV_[idx(i + 1, j)] - nsV_[idx(i - 1, j)]) / (2 * h);
					const double dvdy = (nsV_[idx(i, j + 1)] - nsV_[idx(i, j - 1)]) / (2 * h);
					const double lapU = (nsU_[idx(i + 1, j)] + nsU_[idx(i - 1, j)] + nsU_[idx(i, j + 1)] + nsU_[idx(i, j - 1)] - 4 * u) / (h * h);
					const double lapV = (nsV_[idx(i + 1, j)] + nsV_[idx(i - 1, j)] + nsV_[idx(i, j + 1)] + nsV_[idx(i, j - 1)] - 4 * v) / (h * h);
					u1[k] = u + dt * (-(u * dudx + v * dudy) + nu * lapU);
					v1[k] = v + dt * (-(u * dvdx + v * dvdy) + nu * lapV);
				}
			}
			std::vector<double> div(N * N, 0.0);
			for (int j = 0; j < N; ++j)
				for (int i = 0; i < N; ++i)
					div[j * N + i] = ((u1[idx(i + 1, j)] - u1[idx(i - 1, j)]) + (v1[idx(i, j + 1)] - v1[idx(i, j - 1)])) / (2 * h * dt);
			for (int it = 0; it < 20; ++it) {
				std::vector<double> nextP = nsP_;
				for (int j = 0; j < N; ++j)
					for (int i = 0; i < N; ++i)
						nextP[j * N + i] = 0.25 * (nsP_[idx(i + 1, j)] + nsP_[idx(i - 1, j)] + nsP_[idx(i, j + 1)] + nsP_[idx(i, j - 1)] - div[j * N + i] * h * h);
				nsP_ = std::move(nextP);
			}
			double ke = 0.0, maxW = 0.0, maxDiv = 0.0;
			std::vector<double> gx(N), gy(N), gz(N * N);
			std::vector<VectorArrow3D> arrows;
			std::vector<std::pair<double, double>> sliceW;
			for (int i = 0; i < N; ++i) { gx[i] = i * h; gy[i] = i * h; }
			for (int j = 0; j < N; ++j) {
				for (int i = 0; i < N; ++i) {
					const int k = idx(i, j);
					nsU_[k] = u1[k] - dt * (nsP_[idx(i + 1, j)] - nsP_[idx(i - 1, j)]) / (2 * h);
					nsV_[k] = v1[k] - dt * (nsP_[idx(i, j + 1)] - nsP_[idx(i, j - 1)]) / (2 * h);
					ke += 0.5 * (nsU_[k] * nsU_[k] + nsV_[k] * nsV_[k]) * h * h;
					const double w = (nsV_[idx(i + 1, j)] - nsV_[idx(i - 1, j)] - (nsU_[idx(i, j + 1)] - nsU_[idx(i, j - 1)])) / (2 * h);
					gz[k] = w;
					maxW = (std::max)(maxW, std::abs(w));
					if (j == N / 4) sliceW.push_back({ gx[i], w });
					if (i % 3 == 0 && j % 3 == 0) {
						arrows.push_back({ { gx[i], gy[j], w * 0.25 }, { nsU_[k], nsV_[k], 0.0 }, accent_ });
					}
				}
			}
			for (int j = 0; j < N; ++j)
				for (int i = 0; i < N; ++i)
					maxDiv = (std::max)(maxDiv, std::abs((nsU_[idx(i + 1, j)] - nsU_[idx(i - 1, j)] + nsV_[idx(i, j + 1)] - nsV_[idx(i, j - 1)]) / (2 * h)));
			nsTime_ += dt;

			canvas3D_->setAxisLabels("X", "Y", "Vorticity w");
			canvas3D_->setTitle(wxString::Format("Navier-Stokes Chorin Projection (t=%.2fs)", nsTime_));
			canvas3D_->setSurfaceAndVectors(std::move(gx), std::move(gy), std::move(gz), std::move(arrows), 0.35, "NS Vorticity");
			set2DCurves({ { "Vorticity w(x, pi/4)", "", wxColour(234, 122, 18), sliceW } }, false);

			std::ostringstream ss;
			ss << "Incompressible Navier-Stokes (Chorin Projection 20x20 periodic, nu=0.04):\n"
			   << "  t = " << nsTime_ << " s   |   Kinetic Energy = " << ke << "\n"
			   << "  max |Vorticity| = " << maxW << "   |   max |div(u)| = " << maxDiv;
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// ---------------- Page 4: Matrix, Eigenvalues, Tensors & Complex f(z) ----------------
		void buildMatrixTensorComplexPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			s->Add(new wxStaticText(p, wxID_ANY, "3x3 Matrix / Stress Tensor rows (comma or space sep):"), 0, wxLEFT | wxRIGHT | wxTOP, 6);
			matRow0_ = new wxTextCtrl(p, wxID_ANY, "4.0, 1.0, 0.5");
			matRow1_ = new wxTextCtrl(p, wxID_ANY, "1.0, 3.0, -0.4");
			matRow2_ = new wxTextCtrl(p, wxID_ANY, "0.5, -0.4, 2.0");
			matRhs_  = new wxTextCtrl(p, wxID_ANY, "1.0, 2.0, -1.0");
			s->Add(matRow0_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);
			s->Add(matRow1_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 2);
			s->Add(matRow2_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 2);
			auto* bRow = new wxBoxSizer(wxHORIZONTAL);
			bRow->Add(new wxStaticText(p, wxID_ANY, "RHS b:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			bRow->Add(matRhs_, 1, wxEXPAND);
			s->Add(bRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			auto* matBtnRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* eigBtn = lockBtn(new wxButton(p, wxID_ANY, "Eigen / Solve Ax=b"));
			auto* tenBtn = lockBtn(new wxButton(p, wxID_ANY, "Tensor"));
			auto* addMatBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add Matrix"));
			matBtnRow->Add(eigBtn, 0, wxRIGHT | wxBOTTOM, 4);
			matBtnRow->Add(tenBtn, 0, wxRIGHT | wxBOTTOM, 4);
			matBtnRow->Add(addMatBtn, 0, wxBOTTOM, 4);
			s->Add(matBtnRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			s->Add(new wxStaticText(p, wxID_ANY, "Complex Analysis w = f(z), z = x + i*y:"), 0, wxLEFT | wxRIGHT | wxTOP, 4);
			complexChoice_ = new wxChoice(p, wxID_ANY);
			complexChoice_->Append("Meromorphic Poles: 1 / (z^2 + 1)");
			complexChoice_->Append("Complex Sine: sin(z)");
			complexChoice_->Append("Joukowsky Airfoil Map: z + 0.6/z");
			complexChoice_->Append("Complex Exponential: exp(z)");
			complexChoice_->Append("Cube Roots: z^3 - 1");
			complexChoice_->SetSelection(0);
			s->Add(complexChoice_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);
			auto* cplxRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* cplxBtn = lockBtn(new wxButton(p, wxID_ANY, "Plot |f(z)| (Replace)"));
			auto* addCplxBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add |f(z)|"));
			cplxRow->Add(cplxBtn, 0, wxRIGHT | wxBOTTOM, 4);
			cplxRow->Add(addCplxBtn, 0, wxBOTTOM, 4);
			s->Add(cplxRow, 0, wxEXPAND | wxALL, 6);

			eigBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runMatrixEigen(false, false); });
			tenBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runMatrixEigen(true, false); });
			addMatBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runMatrixEigen(false, true); });
			cplxBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexAnalysis(false); });
			addCplxBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexAnalysis(true); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "Matrix/Tensor/Z");
		}

		std::array<double, 3> parseRow3(const wxTextCtrl* tc) const {
			std::string s = tc->GetValue().ToStdString();
			for (char& c : s) if (c == ',' || c == ';') c = ' ';
			std::istringstream is(s);
			std::array<double, 3> r{ 0.0, 0.0, 0.0 };
			is >> r[0] >> r[1] >> r[2];
			return r;
		}

		void runMatrixEigen(bool tensorMode, bool appendLayer = false) {
			nsTimer_.Stop();
			const auto r0 = parseRow3(matRow0_);
			const auto r1 = parseRow3(matRow1_);
			const auto r2 = parseRow3(matRow2_);
			const auto bv = parseRow3(matRhs_);
			double A[3][3] = { { r0[0], r0[1], r0[2] }, { r1[0], r1[1], r1[2] }, { r2[0], r2[1], r2[2] } };

			std::ostringstream ss;
#ifdef SHOWCASE_HAS_EIGEN
			Eigen::Matrix3d M;
			M << A[0][0], A[0][1], A[0][2],
			     A[1][0], A[1][1], A[1][2],
			     A[2][0], A[2][1], A[2][2];
			Eigen::Vector3d b(bv[0], bv[1], bv[2]);
			const double det = M.determinant();
			const double tr = M.trace();
			Eigen::JacobiSVD<Eigen::Matrix3d> svd(M);
			const auto sv = svd.singularValues();
			Eigen::EigenSolver<Eigen::Matrix3d> es(M);
			const auto evals = es.eigenvalues();
			const Eigen::Vector3d x = M.fullPivLu().solve(b);

			ss << "[Eigen] Matrix / Tensor Diagnostics:\n"
			   << "  det(A) = " << det << "  |  trace(A) = " << tr << "  |  cond = " << (sv(2) > 1e-12 ? sv(0) / sv(2) : 0.0) << "\n"
			   << "  Eigenvalues: ";
			for (int i = 0; i < 3; ++i) {
				ss << (i ? ", " : "") << evals(i).real();
				if (std::abs(evals(i).imag()) > 1e-9) ss << (evals(i).imag() >= 0 ? "+" : "") << evals(i).imag() << "i";
			}
			ss << "\n  Singular Values: (" << sv(0) << ", " << sv(1) << ", " << sv(2) << ")\n"
			   << "  Solution Ax=b: x = (" << x(0) << ", " << x(1) << ", " << x(2) << ")\n";
#else
			const double tr = A[0][0] + A[1][1] + A[2][2];
			const double det = A[0][0] * (A[1][1] * A[2][2] - A[1][2] * A[2][1])
				- A[0][1] * (A[1][0] * A[2][2] - A[1][2] * A[2][0])
				+ A[0][2] * (A[1][0] * A[2][1] - A[1][1] * A[2][0]);
			ss << "[Built-in] trace=" << tr << "  det=" << det << " (enable VC_EIGEN for full SVD/EigenSolver)\n";
#endif
			if (tensorMode) {
				double S[3][3], W[3][3], dev[3][3];
				const double p = tr / 3.0;
				double dblCon = 0.0;
				for (int i = 0; i < 3; ++i) {
					for (int j = 0; j < 3; ++j) {
						S[i][j] = 0.5 * (A[i][j] + A[j][i]);
						W[i][j] = 0.5 * (A[i][j] - A[j][i]);
						dev[i][j] = S[i][j] - (i == j ? p : 0.0);
						dblCon += dev[i][j] * dev[i][j];
					}
				}
				const double vonMises = std::sqrt(1.5 * dblCon);
				ss << "  Tensor Symmetric S_ij = (T+T^T)/2, Spin W_ij = (T-T^T)/2\n"
				   << "  Invariants: I1=" << tr << ",  J2(dev)=" << (0.5 * dblCon) << ",  Von Mises=" << vonMises;
			}
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));

			const int NU = 24, NV = 24;
			std::vector<double> gx(NU), gy(NU), gz(NU * NV);
			std::vector<Vec3> curve;
			for (int i = 0; i < NU; ++i) {
				const double th = kPi * i / (NU - 1);
				gx[i] = -2.0 + 4.0 * i / (NU - 1);
				gy[i] = gx[i];
				for (int j = 0; j < NV; ++j) {
					const double ph = 2 * kPi * j / (NV - 1);
					const double ux = std::sin(th) * std::cos(ph);
					const double uy = std::sin(th) * std::sin(ph);
					const double uz = std::cos(th);
					const double q = (A[0][0] * ux + A[0][1] * uy + A[0][2] * uz) * ux
						+ (A[1][0] * ux + A[1][1] * uy + A[1][2] * uz) * uy
						+ (A[2][0] * ux + A[2][1] * uy + A[2][2] * uz) * uz;
					gz[i * NV + j] = q;
					if (i == NU / 2) {
						curve.push_back({
							A[0][0] * ux + A[0][1] * uy + A[0][2] * uz,
							A[1][0] * ux + A[1][1] * uy + A[1][2] * uz,
							A[2][0] * ux + A[2][1] * uy + A[2][2] * uz
						});
					}
				}
			}
			const wxColour chosenCol = consumeNextChosenColor();
			const wxString surfLbl = tensorMode ? "Tensor u^T T u" : "Matrix u^T A u";
			canvas3D_->setAxisLabels("theta", "phi", "u^T A u");
			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addSurface(std::move(gx), std::move(gy), std::move(gz), surfLbl, {}, chosenCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
			} else {
				canvas3D_->setTitle(tensorMode ? "Tensor Quadratic Surface u^T T u" : "Matrix Quadratic Form u^T A u");
				canvas3D_->setSurface(std::move(gx), std::move(gy), std::move(gz), {}, surfLbl, chosenCol);
			}
			syncLayersUI();
			std::vector<std::pair<double, double>> eqCurve;
			for (size_t i = 0; i < curve.size(); ++i) eqCurve.push_back({ static_cast<double>(i) * 360.0 / curve.size(), curve[i].x });
			set2DCurves({ { "Transformed Equator X(deg)", "", chosenCol.IsOk() ? chosenCol : accent_, eqCurve } }, appendLayer);
		}

		void runComplexAnalysis(bool appendLayer = false) {
			nsTimer_.Stop();
			const int mode = complexChoice_->GetSelection();
			auto evalC = [&](std::complex<double> z) -> std::complex<double> {
				if (mode == 0) return 1.0 / (z * z + std::complex<double>(1.0, 0.0));
				if (mode == 1) return std::sin(z);
				if (mode == 2) return (std::abs(z) > 0.15) ? (z + 0.6 / z) : std::complex<double>(4.0, 0.0);
				if (mode == 3) return std::exp(z);
				return z * z * z - 1.0;
			};
			const int N = 28;
			std::vector<double> gx(N), gy(N), gz(N * N), gphase(N * N);
			std::vector<std::pair<double, double>> rePts, imPts;
			for (int i = 0; i < N; ++i) {
				const double v = -2.2 + 4.4 * i / (N - 1);
				gx[i] = v; gy[i] = v;
				const auto cv = evalC({ v, 0.5 });
				rePts.push_back({ v, std::clamp(cv.real(), -8.0, 8.0) });
				imPts.push_back({ v, std::clamp(cv.imag(), -8.0, 8.0) });
			}
			for (int r = 0; r < N; ++r) {
				for (int c = 0; c < N; ++c) {
					const auto w = evalC({ gx[c], gy[r] });
					gz[r * N + c] = (std::min)(5.5, std::abs(w));
					gphase[r * N + c] = std::arg(w);
				}
			}
			const wxColour chosenCol = consumeNextChosenColor();
			const wxString lbl = complexChoice_->GetStringSelection();
			canvas3D_->setAxisLabels("Re(z)", "Im(z)", "|f(z)|");
			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addSurface(std::move(gx), std::move(gy), std::move(gz), lbl, std::move(gphase), chosenCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
			} else {
				canvas3D_->setTitle(lbl + " (height=|f|, color=arg)");
				canvas3D_->setSurface(std::move(gx), std::move(gy), std::move(gz), std::move(gphase), lbl, chosenCol);
			}
			syncLayersUI();
			set2DCurves({
				{ "Re(f(x + 0.5i))", "", chosenCol.IsOk() ? chosenCol : accent_, rePts },
				{ "Im(f(x + 0.5i))", "", wxColour(234, 122, 18), imPts }
			}, appendLayer);
			const auto probe = evalC({ 1.0, 0.5 });
			std::ostringstream ss;
			ss << "Complex Analysis: " << lbl.ToStdString() << "\n"
			   << "  At z = 1.0 + 0.5i:  w = " << probe.real() << (probe.imag() >= 0 ? " + " : " - ") << std::abs(probe.imag()) << "i\n"
			   << "  |w| = " << std::abs(probe) << "  |  arg(w) = " << (std::arg(probe) * 180.0 / kPi) << " deg";
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		// ---------------- Page 6: Complex Numbers, Representations & Roots ----------------
		void buildComplexRootsPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* pChoice = new wxChoice(p, wxID_ANY);
			pChoice->Append("Cube Roots of Unity: z1 = 1, n = 3 (z^3 - 1 = 0)");
			pChoice->Append("Cube Roots of -8: z1 = -8, n = 3");
			pChoice->Append("6th Roots of 1 + 1.732i: n = 6");
			pChoice->Append("Quartic Complex Roots: z^4 + 4 = 0 (1, 0, 0, 0, 4)");
			pChoice->Append("Complex Coeffs: z^2 - 2i*z - 1 = 0 (1, -2i, -1)");
			pChoice->SetSelection(0);
			s->Add(pChoice, 0, wxEXPAND | wxALL, 6);

			auto* g = new wxFlexGridSizer(2, 4, 6);
			g->AddGrowableCol(1, 1);

			g->Add(new wxStaticText(p, wxID_ANY, "z1 (a+bi or r@deg):"), 0, wxALIGN_CENTER_VERTICAL);
			cplxZ1In_ = new wxTextCtrl(p, wxID_ANY, "1 + 1.73205i");
			g->Add(cplxZ1In_, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "z2 (for z1 op z2):"), 0, wxALIGN_CENTER_VERTICAL);
			cplxZ2In_ = new wxTextCtrl(p, wxID_ANY, "2 - i");
			g->Add(cplxZ2In_, 1, wxEXPAND);

			g->Add(new wxStaticText(p, wxID_ANY, "Root / Power Degree n:"), 0, wxALIGN_CENTER_VERTICAL);
			cplxNSpin_ = new wxSpinCtrl(p, wxID_ANY, "3", wxDefaultPosition, wxSize(FromDIP(70), -1), wxSP_ARROW_KEYS, 2, 24, 3);
			g->Add(cplxNSpin_, 0, wxALIGN_LEFT);

			g->Add(new wxStaticText(p, wxID_ANY, "Poly Coeffs (an..a0):"), 0, wxALIGN_CENTER_VERTICAL);
			cplxPolyIn_ = new wxTextCtrl(p, wxID_ANY, "1, 0, 0, -1");
			g->Add(cplxPolyIn_, 1, wxEXPAND);
			s->Add(g, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);

			auto* btnRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* calcBtn = lockBtn(new wxButton(p, wxID_ANY, "Representations & Ops"));
			auto* nthBtn = lockBtn(new wxButton(p, wxID_ANY, "Solve z1^(1/n) Roots"));
			auto* polyBtn = lockBtn(new wxButton(p, wxID_ANY, "Solve Poly Roots"));
			btnRow->Add(calcBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(nthBtn, 0, wxRIGHT | wxBOTTOM, 4);
			btnRow->Add(polyBtn, 0, wxBOTTOM, 4);
			s->Add(btnRow, 0, wxEXPAND | wxALL, 6);

			s->Add(new wxStaticText(p, wxID_ANY, "Free-form Complex Function w = f(z) (sin, cos, exp, ln, sqrt, cbrt, ^, i):"), 0, wxLEFT | wxRIGHT, 6);
			cplxExprIn_ = new wxTextCtrl(p, wxID_ANY, "z^3 - 1");
			s->Add(cplxExprIn_, 0, wxEXPAND | wxALL, 6);
			auto* fzRow = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* fzBtn = lockBtn(new wxButton(p, wxID_ANY, "Plot |f(z)| (Replace)"));
			auto* fzAddBtn = lockBtn(new wxButton(p, wxID_ANY, "+ Add |f(z)|"));
			fzRow->Add(fzBtn, 0, wxRIGHT | wxBOTTOM, 4);
			fzRow->Add(fzAddBtn, 0, wxBOTTOM, 4);
			s->Add(fzRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			pChoice->Bind(wxEVT_CHOICE, [this, pChoice](wxCommandEvent&) {
				const int i = pChoice->GetSelection();
				if (i == 0) { cplxZ1In_->SetValue("1"); cplxNSpin_->SetValue(3); cplxPolyIn_->SetValue("1, 0, 0, -1"); cplxExprIn_->SetValue("z^3 - 1"); runComplexNthRoots(); }
				else if (i == 1) { cplxZ1In_->SetValue("-8"); cplxNSpin_->SetValue(3); cplxPolyIn_->SetValue("1, 0, 0, 8"); cplxExprIn_->SetValue("z^3 + 8"); runComplexNthRoots(); }
				else if (i == 2) { cplxZ1In_->SetValue("1 + 1.73205i"); cplxNSpin_->SetValue(6); cplxPolyIn_->SetValue("1, 0, 0, 0, 0, 0, -1-1.73205i"); cplxExprIn_->SetValue("z^6 - (1 + 1.73205i)"); runComplexNthRoots(); }
				else if (i == 3) { cplxPolyIn_->SetValue("1, 0, 0, 0, 4"); cplxExprIn_->SetValue("z^4 + 4"); runComplexPolyRoots(); }
				else if (i == 4) { cplxPolyIn_->SetValue("1, -2i, -1"); cplxExprIn_->SetValue("z^2 - 2*i*z - 1"); runComplexPolyRoots(); }
			});
			calcBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexCalculator(); });
			nthBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexNthRoots(); });
			polyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexPolyRoots(); });
			fzBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexExprPlot(false); });
			fzAddBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runComplexExprPlot(true); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "Complex & Roots");
		}

		void plotComplexRootsGraphic(const std::vector<std::complex<double>>& roots,
			const std::function<std::complex<double>(std::complex<double>)>& evalP,
			const wxString& title, double refRadius = -1.0) {
			if (roots.empty()) return;
			double maxR = (refRadius > 0.0) ? refRadius : 1.0;
			for (const auto& w : roots) maxR = (std::max)(maxR, std::abs(w));
			const double dom = (std::max)(1.8, maxR * 1.65);

			// 3D Landscape |P(z)| colored by arg(P(z))
			const int N = 30;
			std::vector<double> gx(N), gy(N), gz(static_cast<size_t>(N) * N), gphase(static_cast<size_t>(N) * N);
			for (int i = 0; i < N; ++i) {
				gx[i] = -dom + (2.0 * dom) * i / (N - 1);
				gy[i] = gx[i];
			}
			double maxH = 0.0;
			for (int r = 0; r < N; ++r) {
				for (int c = 0; c < N; ++c) {
					const auto val = evalP({ gx[c], gy[r] });
					const double mag = std::abs(val);
					maxH = (std::max)(maxH, std::isfinite(mag) ? mag : 0.0);
				}
			}
			const double capH = (std::max)(2.0, (std::min)(12.0, maxH * 0.45));
			for (int r = 0; r < N; ++r) {
				for (int c = 0; c < N; ++c) {
					const auto val = evalP({ gx[c], gy[r] });
					const double mag = std::abs(val);
					gz[static_cast<size_t>(r) * N + c] = std::isfinite(mag) ? (std::min)(capH, mag) : capH;
					gphase[static_cast<size_t>(r) * N + c] = std::arg(val);
				}
			}
			const wxColour chosenCol = consumeNextChosenColor();
			canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
			canvas3D_->setAxisLabels("Re(z)", "Im(z)", "|P(z)|");
			canvas3D_->setTitle(title);
			canvas3D_->setSurface(std::move(gx), std::move(gy), std::move(gz), std::move(gphase), title, chosenCol, -dom, dom);

			// 3D Root polygon + 3D Pins at every root
			std::vector<Vec3> poly3;
			for (const auto& w : roots) poly3.push_back({ w.real(), w.imag(), 0.0 });
			if (roots.size() >= 2) poly3.push_back({ roots.front().real(), roots.front().imag(), 0.0 });
			canvas3D_->addCurve(std::move(poly3), "Root Polygon (z=0)", wxColour(250, 204, 21), 3);

			if (refRadius > 1e-9) {
				std::vector<Vec3> circ3;
				for (int i = 0; i <= 72; ++i) {
					const double a = kTwoPi * i / 72.0;
					circ3.push_back({ refRadius * std::cos(a), refRadius * std::sin(a), 0.0 });
				}
				canvas3D_->addCurve(std::move(circ3), "Argand Circle |w|", wxColour(56, 189, 248), 2);
			}

			canvas3D_->clearPins();
			for (size_t k = 0; k < roots.size() && k < 24; ++k) {
				canvas3D_->addOrUpdatePin(wxString::Format("w%zu", k), { roots[k].real(), roots[k].imag(), 0.0 }, wxColour(239, 68, 68));
			}
			syncLayersUI();

			// 2D Argand Plane (WxGraph sorts by X, so circle uses upper/lower semicircles and spokes/edges are 2-pt segments)
			std::vector<Curve2DSpec> cs;
			if (refRadius > 1e-9) {
				std::vector<std::pair<double, double>> upperC, lowerC;
				for (int i = 0; i <= 120; ++i) {
					const double x = -refRadius + (2.0 * refRadius) * i / 120.0;
					const double y = std::sqrt((std::max)(0.0, refRadius * refRadius - x * x));
					upperC.push_back({ x, y });
					lowerC.push_back({ x, -y });
				}
				cs.push_back({ "Circle +|w|", "", wxColour(56, 189, 248), upperC, false });
				cs.push_back({ "Circle -|w|", "", wxColour(56, 189, 248), lowerC, false });
			}
			if (roots.size() <= 12) {
				for (size_t k = 0; k < roots.size(); ++k) {
					cs.push_back({
						"Vec w" + std::to_string(k), "", accent_,
						{ { 0.0, 0.0 }, { roots[k].real(), roots[k].imag() } }, false
					});
					if (roots.size() >= 2) {
						const size_t nxt = (k + 1) % roots.size();
						cs.push_back({
							"Edge " + std::to_string(k), "", wxColour(234, 122, 18),
							{ { roots[k].real(), roots[k].imag() }, { roots[nxt].real(), roots[nxt].imag() } }, false
						});
					}
				}
			}
			std::vector<std::pair<double, double>> rootPts;
			for (const auto& w : roots) rootPts.push_back({ w.real(), w.imag() });
			cs.push_back({ "Roots w_k (Re, Im)", "", wxColour(239, 68, 68), rootPts, true });
			set2DCurvesStyled(cs, false);
		}

		void runComplexCalculator() {
			nsTimer_.Stop();
			std::complex<double> z1, z2;
			if (!parseComplexText(cplxZ1In_->GetValue().ToStdString(), z1)) {
				outCtrl_->SetValue("Could not parse z1. Examples: '1 + 1.73205i', '-8', '2, -3', or '4@60' (polar r@deg).");
				return;
			}
			if (!parseComplexText(cplxZ2In_->GetValue().ToStdString(), z2)) z2 = { 1.0, 0.0 };
			const int n = cplxNSpin_ ? cplxNSpin_->GetValue() : 3;

			const auto zPowN = std::pow(z1, n);
			const auto zInv = (std::abs(z1) > 1e-15) ? (1.0 / z1) : std::complex<double>(std::numeric_limits<double>::quiet_NaN(), 0.0);
			const auto zDiv = (std::abs(z2) > 1e-15) ? (z1 / z2) : std::complex<double>(std::numeric_limits<double>::quiet_NaN(), 0.0);

			std::ostringstream ss;
			ss << "=== Complex Number Representations & Algebra ===\n"
			   << "z1:\n"
			   << "  Algebraic / Rectangular: " << formatComplexRect(z1) << "\n"
			   << "  Trigonometric:           " << formatComplexTrig(z1) << "\n"
			   << "  Exponential (Euler):     " << formatComplexExp(z1) << "\n"
			   << "  |z1| = " << fmtRealClean(std::abs(z1), 6)
			   << "  |  arg(z1) = " << fmtRealClean(std::arg(z1), 5) << " rad (" << fmtRealClean(std::arg(z1) * 180.0 / kPi, 3) << " deg)\n"
			   << "  Conjugate conj(z1) = " << formatComplexRect(std::conj(z1)) << "  |  1/z1 = " << formatComplexRect(zInv) << "\n"
			   << "  z1^" << n << " (De Moivre) = " << formatComplexRect(zPowN) << "  [" << formatComplexExp(zPowN, 4) << "]\n"
			   << "  exp(z1) = " << formatComplexRect(std::exp(z1)) << "  |  ln(z1) = " << formatComplexRect(std::log(z1)) << "\n"
			   << "  sin(z1) = " << formatComplexRect(std::sin(z1)) << "  |  cos(z1) = " << formatComplexRect(std::cos(z1)) << "\n"
			   << "Binary Operations with z2 = " << formatComplexRect(z2) << ":\n"
			   << "  z1 + z2 = " << formatComplexRect(z1 + z2) << "  |  z1 - z2 = " << formatComplexRect(z1 - z2) << "\n"
			   << "  z1 * z2 = " << formatComplexRect(z1 * z2) << "  |  z1 / z2 = " << formatComplexRect(zDiv) << "\n"
			   << "  z1 ^ z2 = " << formatComplexRect(std::pow(z1, z2));
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));

			// Show z1, z2, z1+z2, z1*z2 on 2D Argand plane + 3D pins
			set2DCurvesStyled({
				{ "z1", "", accent_, { { 0.0, 0.0 }, { z1.real(), z1.imag() } }, false },
				{ "z2", "", wxColour(22, 163, 74), { { 0.0, 0.0 }, { z2.real(), z2.imag() } }, false },
				{ "z1 + z2", "", wxColour(234, 122, 18), { { 0.0, 0.0 }, { (z1 + z2).real(), (z1 + z2).imag() } }, false },
				{ "z1 * z2", "", wxColour(168, 85, 247), { { 0.0, 0.0 }, { (z1 * z2).real(), (z1 * z2).imag() } }, false },
				{ "Points", "", wxColour(239, 68, 68), { { z1.real(), z1.imag() }, { z2.real(), z2.imag() }, { (z1 + z2).real(), (z1 + z2).imag() }, { (z1 * z2).real(), (z1 * z2).imag() } }, true }
			}, false);

			canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cylindrical);
			canvas3D_->setAxisLabels("Re", "Im", "|z|");
			canvas3D_->setTitle("Argand Vectors: z1, z2, z1+z2, z1*z2");
			canvas3D_->setCurve({ { 0, 0, 0 }, { z1.real(), z1.imag(), 0 } }, "z1", accent_, 3);
			canvas3D_->addCurve({ { 0, 0, 0 }, { z2.real(), z2.imag(), 0 } }, "z2", wxColour(22, 163, 74), 3);
			canvas3D_->addCurve({ { 0, 0, 0 }, { (z1 + z2).real(), (z1 + z2).imag(), 0 } }, "z1+z2", wxColour(234, 122, 18), 3);
			canvas3D_->clearPins();
			canvas3D_->addOrUpdatePin("z1", { z1.real(), z1.imag(), 0.0 }, accent_);
			canvas3D_->addOrUpdatePin("z2", { z2.real(), z2.imag(), 0.0 }, wxColour(22, 163, 74));
			canvas3D_->addOrUpdatePin("z1+z2", { (z1 + z2).real(), (z1 + z2).imag(), 0.0 }, wxColour(234, 122, 18));
			canvas3D_->addOrUpdatePin("z1*z2", { (z1 * z2).real(), (z1 * z2).imag(), 0.0 }, wxColour(168, 85, 247));
			syncLayersUI();
		}

		void runComplexNthRoots() {
			nsTimer_.Stop();
			std::complex<double> z1;
			if (!parseComplexText(cplxZ1In_->GetValue().ToStdString(), z1)) {
				outCtrl_->SetValue("Could not parse z1. Examples: '1 + 1.73205i', '-8', '2, -3', or '4@60'.");
				return;
			}
			const int n = cplxNSpin_ ? cplxNSpin_->GetValue() : 3;
			const double r = std::abs(z1);
			const double th = std::arg(z1);
			const double rootR = (r > 0.0) ? std::pow(r, 1.0 / static_cast<double>(n)) : 0.0;

			std::vector<std::complex<double>> roots;
			roots.reserve(static_cast<size_t>(n));
			std::ostringstream ss;
			ss << "=== Complex " << n << "-th Roots of z1 = " << formatComplexRect(z1) << " ===\n"
			   << "Source z1: " << formatComplexTrig(z1) << "  |  " << formatComplexExp(z1) << "\n"
			   << "Modulus of each root |w_k| = " << fmtRealClean(rootR, 6) << "\n";
			for (int k = 0; k < n; ++k) {
				const double ang = (th + kTwoPi * static_cast<double>(k)) / static_cast<double>(n);
				const auto wk = std::polar(rootR, ang);
				roots.push_back(wk);
				ss << "  w_" << k << ":  " << formatComplexRect(wk)
				   << "   |   " << formatComplexTrig(wk, 4)
				   << "   |   " << formatComplexExp(wk, 4) << "\n";
			}
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));

			plotComplexRootsGraphic(
				roots,
				[n, z1](std::complex<double> z) { return std::pow(z, n) - z1; },
				wxString::Format("Complex %d-th Roots of %s", n, wxString::FromUTF8(formatComplexRect(z1, 3))),
				rootR);
		}

		void runComplexPolyRoots() {
			nsTimer_.Stop();
			std::string raw = cplxPolyIn_->GetValue().ToStdString();
			std::vector<std::complex<double>> coeffs;
			std::stringstream split(raw);
			std::string tok;
			while (std::getline(split, tok, ',')) {
				std::complex<double> cv;
				if (!parseComplexText(tok, cv)) {
					outCtrl_->SetValue(wxString::FromUTF8("Invalid polynomial coefficient: '" + tok + "'. Separate coefficients from highest degree to constant with commas, e.g. '1, 0, 0, -1'."));
					return;
				}
				coeffs.push_back(cv);
			}
			if (coeffs.size() < 2) {
				outCtrl_->SetValue("Enter at least 2 coefficients (degree >= 1), e.g. '1, 0, 0, -1' for z^3 - 1 = 0.");
				return;
			}
			auto roots = solvePolynomialDurandKerner(coeffs);
			if (roots.empty()) {
				outCtrl_->SetValue("Leading coefficient is zero; enter a non-zero leading coefficient.");
				return;
			}
			auto evalP = [coeffs](std::complex<double> z) {
				std::complex<double> acc = coeffs[0];
				for (size_t i = 1; i < coeffs.size(); ++i) acc = acc * z + coeffs[i];
				return acc;
			};

			std::ostringstream ss;
			ss << "=== Complex Polynomial Roots (Degree " << roots.size() << ", Durand-Kerner) ===\n";
			for (size_t k = 0; k < roots.size(); ++k) {
				const auto wk = roots[k];
				ss << "  z_" << k << ":  " << formatComplexRect(wk)
				   << "   |   " << formatComplexTrig(wk, 4)
				   << "   |   |P(z_" << k << ")|=" << fmtRealClean(std::abs(evalP(wk)), 8) << "\n";
			}
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));

			plotComplexRootsGraphic(roots, evalP, wxString::Format("Polynomial Roots (deg %zu)", roots.size()), -1.0);
		}

		void runComplexExprPlot(bool appendLayer = false) {
			nsTimer_.Stop();
			ComplexExpr ce;
			std::string err;
			const std::string expr = cplxExprIn_->GetValue().ToStdString();
			if (!ce.compile(expr, err)) {
				outCtrl_->SetValue(wxString::FromUTF8("Complex expression error: " + err));
				return;
			}
			const int N = 30;
			std::vector<double> gx(N), gy(N), gz(static_cast<size_t>(N) * N), gphase(static_cast<size_t>(N) * N);
			std::vector<std::pair<double, double>> rePts, imPts;
			for (int i = 0; i < N; ++i) {
				const double v = -2.4 + 4.8 * i / (N - 1);
				gx[i] = v; gy[i] = v;
				const auto cv = ce.eval({ v, 0.5 });
				rePts.push_back({ v, std::isfinite(cv.real()) ? std::clamp(cv.real(), -10.0, 10.0) : 0.0 });
				imPts.push_back({ v, std::isfinite(cv.imag()) ? std::clamp(cv.imag(), -10.0, 10.0) : 0.0 });
			}
			for (int r = 0; r < N; ++r) {
				for (int c = 0; c < N; ++c) {
					const auto w = ce.eval({ gx[c], gy[r] });
					const double mag = std::abs(w);
					gz[static_cast<size_t>(r) * N + c] = std::isfinite(mag) ? (std::min)(6.0, mag) : 6.0;
					gphase[static_cast<size_t>(r) * N + c] = std::isfinite(w.real()) && std::isfinite(w.imag()) ? std::arg(w) : 0.0;
				}
			}
			const wxColour chosenCol = consumeNextChosenColor();
			const wxString lbl = wxString::FromUTF8("w = " + expr);
			canvas3D_->setCoordGridMode(Math3DCanvas::CoordGridMode::Cartesian);
			canvas3D_->setAxisLabels("Re(z)", "Im(z)", "|f(z)|");
			if (appendLayer && !canvas3D_->allLayers().empty()) {
				canvas3D_->addSurface(std::move(gx), std::move(gy), std::move(gz), lbl, std::move(gphase), chosenCol);
				canvas3D_->setTitle(wxString::Format("%zu 3D Layers Overlaid", canvas3D_->allLayers().size()));
			} else {
				canvas3D_->setTitle(lbl + " (height=|f|, color=arg)");
				canvas3D_->setSurface(std::move(gx), std::move(gy), std::move(gz), std::move(gphase), lbl, chosenCol);
			}
			syncLayersUI();
			set2DCurves({
				{ "Re(f(x + 0.5i))", "", chosenCol.IsOk() ? chosenCol : accent_, rePts },
				{ "Im(f(x + 0.5i))", "", wxColour(234, 122, 18), imPts }
			}, appendLayer);

			std::complex<double> zProbe(1.0, 0.5);
			(void)parseComplexText(cplxZ1In_->GetValue().ToStdString(), zProbe);
			const auto probe = ce.eval(zProbe);
			std::ostringstream ss;
			ss << "Complex Function w = " << expr << "\n"
			   << "  At z1 = " << formatComplexRect(zProbe) << ":\n"
			   << "    Rectangular:   " << formatComplexRect(probe) << "\n"
			   << "    Trigonometric: " << formatComplexTrig(probe) << "\n"
			   << "    Exponential:   " << formatComplexExp(probe);
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
		}

		void buildExtraLibsPage() {
			auto* p = new wxScrolledWindow(domainBook_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL);
			p->SetScrollRate(FromDIP(10), FromDIP(10));
			auto* s = new wxBoxSizer(wxVERTICAL);

			auto* pLbl = new wxStaticText(p, wxID_ANY, "pocketfft / KissFFT (Multi-Tone r2c FFT):");
			pLbl->SetFont(pLbl->GetFont().Bold());
			s->Add(pLbl, 0, wxLEFT | wxRIGHT | wxTOP, 6);
			auto* fftBtn = lockBtn(new wxButton(p, wxID_ANY, "Compute 256-pt Signal & Plot Spectrum (pocketfft)"));
			s->Add(fftBtn, 0, wxEXPAND | wxALL, 6);
			auto* kissBtn = lockBtn(new wxButton(p, wxID_ANY, "Compute 256-pt Signal & Plot Spectrum (KissFFT)"));
			s->Add(kissBtn, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			auto* sLbl = new wxStaticText(p, wxID_ANY, "Spectra (Large N=80 Sparse/Sym Eigensolver):");
			sLbl->SetFont(sLbl->GetFont().Bold());
			s->Add(sLbl, 0, wxLEFT | wxRIGHT | wxTOP, 4);
			auto* specBtn = lockBtn(new wxButton(p, wxID_ANY, "Solve N=80 Laplacian Modes (Spectra + Eigen)"));
			s->Add(specBtn, 0, wxEXPAND | wxALL, 6);

			auto* gLbl = new wxStaticText(p, wxID_ANY, "GLM (Quaternion + Perspective MVP Transform):");
			gLbl->SetFont(gLbl->GetFont().Bold());
			s->Add(gLbl, 0, wxLEFT | wxRIGHT | wxTOP, 4);
			auto* glmBtn = lockBtn(new wxButton(p, wxID_ANY, "Run GLM 3D Camera + Quaternion Test"));
			s->Add(glmBtn, 0, wxEXPAND | wxALL, 6);

			fftBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runPocketFftDemo(); });
			kissBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runKissFftDemo(); });
			specBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runSpectraDemo(); });
			glmBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runGlmDemo(); });

			p->SetSizer(s);
			s->FitInside(p);
			p->SetMinSize(wxSize(FromDIP(140), FromDIP(120)));
			domainBook_->AddPage(p, "FFT/Sparse/GLM");
		}

		void runPocketFftDemo() {
			nsTimer_.Stop();
#ifdef SHOWCASE_HAS_POCKETFFT
			const size_t N = 256;
			const double fs = 256.0;
			std::vector<double> sig(N);
			std::vector<std::pair<double, double>> timePts, specPts;
			for (size_t i = 0; i < N; ++i) {
				const double t = static_cast<double>(i) / fs;
				sig[i] = 2.0 * std::sin(kTwoPi * 12.0 * t) + 1.1 * std::cos(kTwoPi * 37.0 * t) + 0.6 * std::sin(kTwoPi * 75.0 * t);
				timePts.push_back({ t, sig[i] });
			}
			pocketfft::shape_t shape{ N };
			pocketfft::stride_t strideIn{ sizeof(double) };
			pocketfft::stride_t strideOut{ sizeof(std::complex<double>) };
			std::vector<std::complex<double>> out(N / 2 + 1);
			pocketfft::r2c(shape, strideIn, strideOut, 0, pocketfft::FORWARD, sig.data(), out.data(), 1.0);

			double peakMag = 0.0, peakFreq = 0.0;
			for (size_t k = 0; k < out.size(); ++k) {
				const double mag = (2.0 / N) * std::abs(out[k]);
				const double fk = static_cast<double>(k) * (fs / N);
				specPts.push_back({ fk, mag });
				if (mag > peakMag) { peakMag = mag; peakFreq = fk; }
			}
			set2DCurves({ { "pocketfft |X(f)|", "amp", accent_, specPts } }, false);
			std::ostringstream ss;
			ss << "[pocketfft] 256-pt Real-to-Complex FFT (fs = 256 Hz)\n"
			   << "  Signal: 2.0*sin(12Hz) + 1.1*cos(37Hz) + 0.6*sin(75Hz)\n"
			   << "  Dominant Peak: " << peakFreq << " Hz (mag = " << peakMag << ")\n"
			   << "  Bin 37 Hz mag = " << ((2.0 / N) * std::abs(out[37]))
			   << "  |  Bin 75 Hz mag = " << ((2.0 / N) * std::abs(out[75]));
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
#else
			outCtrl_->SetValue("pocketfft headers not enabled/found (VC_POCKETFFT).");
#endif
		}

		void runKissFftDemo() {
			nsTimer_.Stop();
#ifdef SHOWCASE_HAS_KISSFFT
			const int N = 256;
			const double fs = 256.0;
			std::vector<kiss_fft_scalar> sig(N);
			for (int i = 0; i < N; ++i) {
				const double t = static_cast<double>(i) / fs;
				sig[i] = static_cast<kiss_fft_scalar>(
					2.0 * std::sin(kTwoPi * 12.0 * t) + 1.1 * std::cos(kTwoPi * 37.0 * t) + 0.6 * std::sin(kTwoPi * 75.0 * t));
			}
			kiss_fftr_cfg cfg = kiss_fftr_alloc(N, 0, nullptr, nullptr);
			std::vector<kiss_fft_cpx> out(N / 2 + 1);
			kiss_fftr(cfg, sig.data(), out.data());
			kiss_fftr_free(cfg);

			std::vector<std::pair<double, double>> specPts;
			double peakMag = 0.0, peakFreq = 0.0;
			for (int k = 0; k < N / 2 + 1; ++k) {
				const double mag = (2.0 / N) * std::hypot(static_cast<double>(out[k].r), static_cast<double>(out[k].i));
				const double fk = static_cast<double>(k) * (fs / N);
				specPts.push_back({ fk, mag });
				if (mag > peakMag) { peakMag = mag; peakFreq = fk; }
			}
			set2DCurves({ { "KissFFT |X(f)|", "amp", wxColour(46, 204, 113), specPts } }, false);
			std::ostringstream ss;
			ss << "[KissFFT] 256-pt Real-to-Complex FFT (fs = 256 Hz)\n"
			   << "  Signal: 2.0*sin(12Hz) + 1.1*cos(37Hz) + 0.6*sin(75Hz)\n"
			   << "  Dominant Peak: " << peakFreq << " Hz (mag = " << peakMag << ")\n"
			   << "  Bin 37 Hz mag = " << ((2.0 / N) * std::hypot(out[37].r, out[37].i))
			   << "  |  Bin 75 Hz mag = " << ((2.0 / N) * std::hypot(out[75].r, out[75].i));
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
#else
			outCtrl_->SetValue("KissFFT headers not enabled/found (VC_KISSFFT).");
#endif
		}

		void runSpectraDemo() {
			nsTimer_.Stop();
#ifdef SHOWCASE_HAS_SPECTRA
			const int N = 80;
			Eigen::MatrixXd L = Eigen::MatrixXd::Zero(N, N);
			for (int i = 0; i < N; ++i) {
				L(i, i) = 2.0;
				if (i + 1 < N) { L(i, i + 1) = -1.0; L(i + 1, i) = -1.0; }
			}
			Spectra::DenseSymMatProd<double> op(L);
			Spectra::SymEigsSolver<Spectra::DenseSymMatProd<double>> eigs(op, 3, 18);
			eigs.init();
			eigs.compute(Spectra::SortRule::SmallestAlge);
			if (eigs.info() != Spectra::CompInfo::Successful) {
				outCtrl_->SetValue("Spectra eigensolver did not converge.");
				return;
			}
			const Eigen::VectorXd evals = eigs.eigenvalues();
			const Eigen::MatrixXd evecs = eigs.eigenvectors();
			std::vector<std::pair<double, double>> m0, m1, m2;
			for (int i = 0; i < N; ++i) {
				m0.push_back({ static_cast<double>(i), evecs(i, 0) });
				m1.push_back({ static_cast<double>(i), evecs(i, 1) });
				m2.push_back({ static_cast<double>(i), evecs(i, 2) });
			}
			set2DCurves({
				{ "Mode 1", "", accent_, m0 },
				{ "Mode 2", "", wxColour(22, 163, 74), m1 },
				{ "Mode 3", "", wxColour(234, 122, 18), m2 }
			}, false);
			std::ostringstream ss;
			ss << "[Spectra + Eigen] 1D Dirichlet Laplacian (N=" << N << ")\n"
			   << "  Smallest 3 eigenvalues: " << evals(0) << ", " << evals(1) << ", " << evals(2) << "\n"
			   << "  Exact mode-1 = " << (4.0 * std::pow(std::sin(kPi / (2.0 * (N + 1))), 2));
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
#else
			outCtrl_->SetValue("Spectra / Eigen headers not enabled/found (VC_SPECTRA + VC_EIGEN).");
#endif
		}

		void runGlmDemo() {
			nsTimer_.Stop();
#ifdef SHOWCASE_HAS_GLM
			const glm::quat q = glm::angleAxis(glm::radians(45.0f), glm::normalize(glm::vec3(0.0f, 1.0f, 0.5f)));
			const glm::mat4 model = glm::mat4_cast(q);
			const glm::mat4 view = glm::lookAt(glm::vec3(3.0f, 2.0f, 4.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
			const glm::mat4 proj = glm::perspective(glm::radians(45.0f), 16.0f / 9.0f, 0.1f, 100.0f);
			const glm::vec4 pt(1.0f, 0.5f, -0.5f, 1.0f);
			const glm::vec4 worldPt = model * pt;
			const glm::vec4 clipPt = proj * view * worldPt;
			const glm::vec3 ndc = glm::vec3(clipPt) / clipPt.w;

			std::ostringstream ss;
			ss << "[GLM] 3D Quaternion + LookAt + Perspective Transform\n"
			   << "  Input p     = (1.0, 0.5, -0.5)\n"
			   << "  Rotated p'  = (" << worldPt.x << ", " << worldPt.y << ", " << worldPt.z << ")\n"
			   << "  Clip-space  = (" << clipPt.x << ", " << clipPt.y << ", " << clipPt.z << ", w=" << clipPt.w << ")\n"
			   << "  NDC coords  = (" << ndc.x << ", " << ndc.y << ", " << ndc.z << ")";
			outCtrl_->SetValue(wxString::FromUTF8(ss.str()));
#else
			outCtrl_->SetValue("GLM headers not enabled/found (VC_GLM).");
#endif
		}

		wxColour accent_;
		wxChoice* engineChoice_ = nullptr;
#ifdef SHOWCASE_HAS_MATH_OPENCV
		wxChoice* renderChoice_ = nullptr;
#endif
		wxCheckBox* wireChk_ = nullptr;
		wxButton* detachBtn_ = nullptr;
		wxNotebook* domainBook_ = nullptr;
		wxTextCtrl* outCtrl_ = nullptr;
		wxSplitterWindow* rightSplit_ = nullptr;
		Math3DCanvas* canvas3D_ = nullptr;
		wxPanel* detachedPlaceholder_ = nullptr;
		wxFrame* detachedFrame_ = nullptr;
		int savedRightSash_ = 270;
		bool reattaching_ = false;
#ifdef SHOWCASE_HAS_MATH_WXGRAPH
		WxGraph::GraphViewPanel* gv2D_ = nullptr;
#else
		Fallback2DPlot* plot2D_ = nullptr;
#endif

		// Shared layer controls
		wxCheckListBox* layersList_ = nullptr;
		wxColourPickerCtrl* nextColorCtrl_ = nullptr;
		bool nextColorPickedByUser_ = false;

		// Page 1 (3D & Coords)
		wxChoice* surfCoordChoice_ = nullptr;
		wxStaticText* surfExprLbl_ = nullptr;
		wxTextCtrl* exprXY_ = nullptr;
		wxDialog* addFuncDlg_ = nullptr;
		wxTextCtrl* addFuncTarget_ = nullptr;
		std::function<void()> addFuncOnRun_;
		wxTextCtrl* xMinIn_ = nullptr;
		wxTextCtrl* xMaxIn_ = nullptr;
		wxTextCtrl* x0In_ = nullptr;
		wxTextCtrl* y0In_ = nullptr;

		// Page 2 (Calculus & Study)
		wxTextCtrl* calcExpr_ = nullptr;
		wxTextCtrl* calcAIn_ = nullptr;
		wxTextCtrl* calcBIn_ = nullptr;
		wxTextCtrl* calcIntCIn_ = nullptr;
		wxTextCtrl* calcIntDIn_ = nullptr;
		wxTextCtrl* calcLimCIn_ = nullptr;
		wxTextCtrl* calcTaylorX0In_ = nullptr;
		wxSpinCtrl* calcTaylorDegSpin_ = nullptr;

		// Page 3 (ODE)
		wxTextCtrl* odeExpr_ = nullptr;
		wxTextCtrl* odeY0_ = nullptr;
		wxTextCtrl* odeV0_ = nullptr;
		wxTextCtrl* odeTend_ = nullptr;

		// Page 4 (Vector / Fluid)
		wxChoice* vfPreset_ = nullptr;
		wxTextCtrl* fxIn_ = nullptr;
		wxTextCtrl* fyIn_ = nullptr;
		wxTextCtrl* fzIn_ = nullptr;
		wxButton* nsAnimBtn_ = nullptr;
		wxTimer nsTimer_;
		std::vector<double> nsU_, nsV_, nsP_;
		double nsTime_ = 0.0;

		// Page 5 (Matrix / Tensor / Z)
		wxTextCtrl* matRow0_ = nullptr;
		wxTextCtrl* matRow1_ = nullptr;
		wxTextCtrl* matRow2_ = nullptr;
		wxTextCtrl* matRhs_ = nullptr;
		wxChoice* complexChoice_ = nullptr;

		// Page 6 (Complex & Roots)
		wxTextCtrl* cplxZ1In_ = nullptr;
		wxTextCtrl* cplxZ2In_ = nullptr;
		wxSpinCtrl* cplxNSpin_ = nullptr;
		wxTextCtrl* cplxPolyIn_ = nullptr;
		wxTextCtrl* cplxExprIn_ = nullptr;
	};

} // namespace ModuleShowcase::MathUI
