#pragma once

// Showcase panel for Systems, Parallelism, JIT Compilers, Wasm, AST & Security:
//   Taskflow, oneTBB, Abseil, mimalloc, CLI11, doctest, nanobench,
//   Wasmtime, Tree-sitter, AsmJit, YARA, LLVM.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif

#if defined(APP_WITH_TASKFLOW) && __has_include(<taskflow/taskflow.hpp>)
#include <taskflow/taskflow.hpp>
#define SHOWCASE_HAS_TASKFLOW 1
#endif

#if defined(APP_WITH_ONETBB) && __has_include(<oneapi/tbb.h>)
#ifndef __TBB_NO_IMPLICIT_LINKAGE
#define __TBB_NO_IMPLICIT_LINKAGE 1
#endif
#include <oneapi/tbb.h>
#define SHOWCASE_HAS_TBB 1
#endif

#if defined(APP_WITH_ABSEIL) && __has_include(<absl/container/flat_hash_map.h>) && __has_include(<absl/strings/str_format.h>)
#include <absl/container/flat_hash_map.h>
#include <absl/strings/str_format.h>
#define SHOWCASE_HAS_ABSEIL 1
#endif

#if defined(APP_WITH_MIMALLOC) && __has_include(<mimalloc.h>)
#include <mimalloc.h>
#define SHOWCASE_HAS_MIMALLOC 1
#endif

#if defined(APP_WITH_CLI11) && __has_include(<CLI/CLI.hpp>)
#include <CLI/CLI.hpp>
#define SHOWCASE_HAS_CLI11 1
#endif

#if defined(APP_WITH_DOCTEST) && __has_include(<doctest/doctest.h>)
#ifndef DOCTEST_CONFIG_IMPLEMENT
#define DOCTEST_CONFIG_IMPLEMENT
#endif
#include <doctest/doctest.h>
#define SHOWCASE_HAS_DOCTEST 1
#endif

#if defined(APP_WITH_NANOBENCH) && __has_include(<nanobench.h>)
#ifndef ANKERL_NANOBENCH_IMPLEMENT
#define ANKERL_NANOBENCH_IMPLEMENT
#endif
#include <nanobench.h>
#define SHOWCASE_HAS_NANOBENCH 1
#endif

#if defined(APP_WITH_WASMTIME) && __has_include(<wasmtime.h>)
#include <wasmtime.h>
#define SHOWCASE_HAS_WASMTIME 1
#endif

#if defined(APP_WITH_TREESITTER) && __has_include(<tree_sitter/api.h>)
extern "C" {
#include <tree_sitter/api.h>
}
#define SHOWCASE_HAS_TREESITTER 1
#endif

#if defined(APP_WITH_ASMJIT) && __has_include(<asmjit/asmjit.h>)
#include <asmjit/asmjit.h>
#define SHOWCASE_HAS_ASMJIT 1
#endif

#if defined(APP_WITH_YARA) && __has_include(<yara.h>)
extern "C" {
#include <yara.h>
}
#define SHOWCASE_HAS_YARA 1
#endif

#if defined(APP_WITH_LLVM) && __has_include(<llvm/IR/LLVMContext.h>) && __has_include(<llvm/IR/Module.h>) && __has_include(<llvm/IR/IRBuilder.h>)
#ifdef _MSC_VER
#pragma push_macro("ERROR")
#pragma push_macro("BLACK")
#pragma push_macro("RED")
#pragma push_macro("GREEN")
#pragma push_macro("YELLOW")
#pragma push_macro("BLUE")
#pragma push_macro("MAGENTA")
#pragma push_macro("CYAN")
#pragma push_macro("WHITE")
#pragma push_macro("BRIGHT_BLACK")
#pragma push_macro("BRIGHT_RED")
#pragma push_macro("BRIGHT_GREEN")
#pragma push_macro("BRIGHT_YELLOW")
#pragma push_macro("BRIGHT_BLUE")
#pragma push_macro("BRIGHT_MAGENTA")
#pragma push_macro("BRIGHT_CYAN")
#pragma push_macro("BRIGHT_WHITE")
#pragma push_macro("SAVEDCOLOR")
#pragma push_macro("RESET")
#endif
#undef ERROR
#undef BLACK
#undef RED
#undef GREEN
#undef YELLOW
#undef BLUE
#undef MAGENTA
#undef CYAN
#undef WHITE
#undef BRIGHT_BLACK
#undef BRIGHT_RED
#undef BRIGHT_GREEN
#undef BRIGHT_YELLOW
#undef BRIGHT_BLUE
#undef BRIGHT_MAGENTA
#undef BRIGHT_CYAN
#undef BRIGHT_WHITE
#undef SAVEDCOLOR
#undef RESET
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>
#ifdef _MSC_VER
#pragma pop_macro("RESET")
#pragma pop_macro("SAVEDCOLOR")
#pragma pop_macro("BRIGHT_WHITE")
#pragma pop_macro("BRIGHT_CYAN")
#pragma pop_macro("BRIGHT_MAGENTA")
#pragma pop_macro("BRIGHT_BLUE")
#pragma pop_macro("BRIGHT_YELLOW")
#pragma pop_macro("BRIGHT_GREEN")
#pragma pop_macro("BRIGHT_RED")
#pragma pop_macro("BRIGHT_BLACK")
#pragma pop_macro("WHITE")
#pragma pop_macro("CYAN")
#pragma pop_macro("MAGENTA")
#pragma pop_macro("BLUE")
#pragma pop_macro("YELLOW")
#pragma pop_macro("GREEN")
#pragma pop_macro("RED")
#pragma pop_macro("BLACK")
#pragma pop_macro("ERROR")
#endif
#define SHOWCASE_HAS_LLVM 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#ifdef SHOWCASE_HAS_DOCTEST
TEST_CASE("wxAppCreator built-in doctest sanity") {
	CHECK(6 * 7 == 42);
	CHECK(std::string("wxAppCreator").size() == 12);
}
#endif

namespace ModuleShowcase::SystemsPerfUI {

#ifdef SHOWCASE_HAS_YARA
	inline int yaraDemoCallback(YR_SCAN_CONTEXT* ctx, int message, void* messageData, void* userData) {
		(void)ctx;
		if (message == CALLBACK_MSG_RULE_MATCHING && messageData && userData) {
			auto* rule = static_cast<YR_RULE*>(messageData);
			auto* hits = static_cast<std::vector<std::string>*>(userData);
			if (rule->identifier) hits->emplace_back(rule->identifier);
		}
		return CALLBACK_CONTINUE;
	}
#endif

	class SystemsPerfShowcasePanel : public wxPanel {
	public:
		SystemsPerfShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Concurrency (Taskflow / oneTBB / Abseil / mimalloc), CLI / Test / Bench, Wasm / JIT / AST / YARA / LLVM");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* btns = new wxBoxSizer(wxHORIZONTAL);
			auto* allBtn = new wxButton(this, wxID_ANY, "Run All Systems & Compiler Demos");
			auto* parBtn = new wxButton(this, wxID_ANY, "Taskflow / TBB / Abseil / mimalloc");
			auto* toolBtn = new wxButton(this, wxID_ANY, "CLI11 / doctest / nanobench");
			auto* vmBtn = new wxButton(this, wxID_ANY, "Wasmtime / AsmJit / Tree-sitter / YARA / LLVM");
			btns->Add(allBtn, 0, wxRIGHT, 6);
			btns->Add(parBtn, 0, wxRIGHT, 6);
			btns->Add(toolBtn, 0, wxRIGHT, 6);
			btns->Add(vmBtn, 0);
			root->Add(btns, 0, wxEXPAND | wxALL, 6);

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAll(); });
			parBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runParallelDemo())); });
			toolBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runCliTestBenchDemo())); });
			vmBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runVmJitSecurityDemo())); });

			runAll();
		}

	private:
		void runAll() {
			std::ostringstream ss;
			ss << runParallelDemo() << "\n"
			   << runCliTestBenchDemo() << "\n"
			   << runVmJitSecurityDemo();
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		std::string runParallelDemo() const {
			std::ostringstream ss;
			ss << "=== Parallelism, Containers & Allocator ===\n";
#ifdef SHOWCASE_HAS_TASKFLOW
			{
				tf::Executor ex;
				tf::Taskflow tf("DiamondDAG");
				int val = 0;
				auto [a, b, c, d] = tf.emplace(
					[&]() { val = 10; },
					[&]() { val += 5; },
					[&]() { val += 7; },
					[&]() { val *= 2; }
				);
				a.precede(b, c);
				d.succeed(b, c);
				ex.run(tf).wait();
				ss << "[Taskflow] DAG workers=" << ex.num_workers() << " result=" << val << "\n";
			}
#else
			ss << "[Taskflow] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_TBB
			{
				const auto sum = tbb::parallel_reduce(
					tbb::blocked_range<int64_t>(1, 100001), int64_t{ 0 },
					[](const tbb::blocked_range<int64_t>& r, int64_t init) {
						for (int64_t i = r.begin(); i < r.end(); ++i) init += i;
						return init;
					},
					std::plus<int64_t>{});
				ss << "[oneTBB] threads=" << tbb::info::default_concurrency() << " parallel_reduce(1..100000)=" << sum << "\n";
			}
#else
			ss << "[oneTBB] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_ABSEIL
#if defined(_MSC_VER) && defined(_DEBUG)
			ss << absl::StrFormat("[Abseil] StrFormat OK (flat_hash_map skipped in MSVC Debug to avoid Release Abseil ABI mismatch).\n");
#else
			{
				absl::flat_hash_map<std::string, int> m;
				m["alpha"] = 100;
				m["beta"] = 200;
				ss << absl::StrFormat("[Abseil] flat_hash_map size=%zu sum=%d\n", m.size(), m["alpha"] + m["beta"]);
			}
#endif
#else
			ss << "[Abseil] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_MIMALLOC
			{
				size_t totalUsable = 0;
				void* ptrs[16] = {};
				for (int i = 0; i < 16; ++i) {
					ptrs[i] = mi_malloc(4096);
					if (ptrs[i]) {
						std::memset(ptrs[i], 0x5A, 4096);
						totalUsable += mi_usable_size(ptrs[i]);
					}
				}
				for (void* ptr : ptrs) mi_free(ptr);
				ss << "[mimalloc v" << mi_version() << "] 16x4KB alloc/free OK (usable=" << totalUsable << " B)\n";
			}
#else
			ss << "[mimalloc] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runCliTestBenchDemo() const {
			std::ostringstream ss;
			ss << "=== CLI11 / doctest / nanobench ===\n";
#ifdef SHOWCASE_HAS_CLI11
			try {
				CLI::App app("DemoCLI");
				std::string host = "localhost";
				int port = 8080;
				app.add_option("--host", host);
				app.add_option("--port", port);
				std::vector<std::string> args = { "--port=9090", "--host=10.0.0.5" };
				app.parse(args);
				ss << "[CLI11] parsed host=" << host << ", port=" << port << "\n";
			} catch (const std::exception& ex) {
				ss << "[CLI11] error: " << ex.what() << "\n";
			}
#else
			ss << "[CLI11] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_DOCTEST
			{
				doctest::Context ctx;
				std::ostringstream docOut;
				ctx.setCout(&docOut);
				ctx.setOption("no-exitcode", true);
				ctx.setOption("no-colors", true);
				ctx.setOption("no-intro", true);
				const int rc = ctx.run();
				ss << "[doctest v" << DOCTEST_VERSION_STR << "] run rc=" << rc << "\n" << docOut.str();
			}
#else
			ss << "[doctest] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_NANOBENCH
			{
				std::ostringstream nbOut;
				uint64_t sink = 0;
				ankerl::nanobench::Bench().epochs(3).minEpochIterations(5000).output(&nbOut).run("std::accumulate(256)", [&] {
					std::vector<int> v(256, 3);
					sink += std::accumulate(v.begin(), v.end(), 0);
					ankerl::nanobench::doNotOptimizeAway(sink);
				});
				ss << "[nanobench]\n" << nbOut.str();
			}
#else
			ss << "[nanobench] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runVmJitSecurityDemo() const {
			std::ostringstream ss;
			ss << "=== Wasmtime / AsmJit / Tree-sitter / YARA / LLVM ===\n";
#ifdef SHOWCASE_HAS_WASMTIME
			{
				wasm_engine_t* engine = wasm_engine_new();
				wasmtime_store_t* store = engine ? wasmtime_store_new(engine, nullptr, nullptr) : nullptr;
				if (store) {
					wasmtime_context_t* ctx = wasmtime_store_context(store);
					const char* wat = "(module (func (export \"add\") (param i32 i32) (result i32) local.get 0 local.get 1 i32.add))";
					wasm_byte_vec_t wasmBytes{};
					wasmtime_error_t* err = wasmtime_wat2wasm(wat, std::strlen(wat), &wasmBytes);
					if (!err) {
						wasmtime_module_t* mod = nullptr;
						err = wasmtime_module_new(engine, reinterpret_cast<const uint8_t*>(wasmBytes.data), wasmBytes.size, &mod);
						wasm_byte_vec_delete(&wasmBytes);
						if (!err && mod) {
							wasmtime_instance_t inst{};
							wasm_trap_t* trap = nullptr;
							err = wasmtime_instance_new(ctx, mod, nullptr, 0, &inst, &trap);
							if (!err && !trap) {
								wasmtime_extern_t item{};
								if (wasmtime_instance_export_get(ctx, &inst, "add", 3, &item) && item.kind == WASMTIME_EXTERN_FUNC) {
									wasmtime_val_t params[2]{};
									params[0].kind = WASMTIME_I32; params[0].of.i32 = 19;
									params[1].kind = WASMTIME_I32; params[1].of.i32 = 23;
									wasmtime_val_t results[1]{};
									err = wasmtime_func_call(ctx, &item.of.func, params, 2, results, 1, &trap);
									if (!err && !trap) {
										ss << "[Wasmtime] sandboxed wasm add(19, 23) = " << results[0].of.i32 << "\n";
									}
								}
							}
							if (trap) wasm_trap_delete(trap);
							wasmtime_module_delete(mod);
						}
					}
					if (err) {
						wasm_byte_vec_t msg{};
						wasmtime_error_message(err, &msg);
						ss << "[Wasmtime] error: " << std::string(msg.data, msg.size) << "\n";
						wasm_byte_vec_delete(&msg);
						wasmtime_error_delete(err);
					}
					wasmtime_store_delete(store);
				}
				if (engine) wasm_engine_delete(engine);
			}
#else
			ss << "[Wasmtime] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_ASMJIT
			{
				asmjit::JitRuntime rt;
				asmjit::CodeHolder code;
				code.init(rt.environment(), rt.cpuFeatures());
#if defined(_M_X64) || defined(__x86_64__)
				asmjit::x86::Assembler a(&code);
#ifdef _WIN32
				a.imul(asmjit::x86::eax, asmjit::x86::ecx, 3);
				a.add(asmjit::x86::eax, asmjit::x86::edx);
#else
				a.imul(asmjit::x86::eax, asmjit::x86::edi, 3);
				a.add(asmjit::x86::eax, asmjit::x86::esi);
#endif
				a.ret();
				using JitFn = int (*)(int, int);
				JitFn fn = nullptr;
				const asmjit::Error err = rt.add(&fn, &code);
				if (err == asmjit::kErrorOk && fn) {
					ss << "[AsmJit] native x64 JIT f(10, 12) = 10*3+12 = " << fn(10, 12)
					   << " (" << code.codeSize() << " bytes generated)\n";
					rt.release(fn);
				}
#else
				ss << "[AsmJit] JIT initialized (non-x64 target skipped)\n";
#endif
			}
#else
			ss << "[AsmJit] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_TREESITTER
			{
				TSParser* parser = ts_parser_new();
				if (parser) {
					ts_parser_reset(parser);
					const TSLanguage* lang = ts_parser_language(parser);
					ss << "[Tree-sitter] parser created OK (ABI v" << TREE_SITTER_LANGUAGE_VERSION
					   << ", min_compat=" << TREE_SITTER_MIN_COMPATIBLE_LANGUAGE_VERSION
					   << ", lang=" << (lang ? "set" : "none") << ")\n";
					ts_parser_delete(parser);
				}
			}
#else
			ss << "[Tree-sitter] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_YARA
			{
				if (yr_initialize() == ERROR_SUCCESS) {
					YR_COMPILER* comp = nullptr;
					if (yr_compiler_create(&comp) == ERROR_SUCCESS && comp) {
						const char* ruleSrc = "rule DemoSignature { strings: $s = \"wxAppCreator\" condition: $s }";
						if (yr_compiler_add_string(comp, ruleSrc, nullptr) == 0) {
							YR_RULES* rules = nullptr;
							if (yr_compiler_get_rules(comp, &rules) == ERROR_SUCCESS && rules) {
								const std::string sample = "Header payload for wxAppCreator YARA rule test.";
								std::vector<std::string> hits;
								yr_rules_scan_mem(rules, reinterpret_cast<const uint8_t*>(sample.data()),
									sample.size(), 0, yaraDemoCallback, &hits, 0);
								ss << "[YARA " << YR_VERSION << "] matched " << hits.size() << " rule(s): "
								   << (hits.empty() ? "none" : hits[0]) << "\n";
								yr_rules_destroy(rules);
							}
						}
						yr_compiler_destroy(comp);
					}
					yr_finalize();
				}
			}
#else
			ss << "[YARA] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_LLVM
#if defined(_MSC_VER) && defined(_DEBUG)
			ss << "[LLVM] skipped in MSVC Debug build (LLVM libs are Release /MD; run Release config to execute IRBuilder).\n";
#else
			{
				llvm::LLVMContext ctx;
				llvm::Module mod("wxAppCreatorDemo", ctx);
				llvm::IRBuilder<> builder(ctx);
				auto* i32 = builder.getInt32Ty();
				auto* fty = llvm::FunctionType::get(i32, { i32, i32 }, false);
				auto* fn = llvm::Function::Create(fty, llvm::Function::ExternalLinkage, "demo_mul_add", mod);
				auto* bb = llvm::BasicBlock::Create(ctx, "entry", fn);
				builder.SetInsertPoint(bb);
				auto* arg0 = fn->getArg(0);
				auto* arg1 = fn->getArg(1);
				auto* sum = builder.CreateAdd(builder.CreateMul(arg0, arg0, "sq"), arg1, "res");
				builder.CreateRet(sum);
				std::string ir;
				llvm::raw_string_ostream rso(ir);
				mod.print(rso, nullptr);
				ss << "[LLVM] generated IR (" << ir.size() << " chars):\n" << ir << "\n";
			}
#endif
#else
			ss << "[LLVM] not enabled/installed\n";
#endif
			return ss.str();
		}

		wxColour accent_;
		wxFont mono_;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::SystemsPerfUI
