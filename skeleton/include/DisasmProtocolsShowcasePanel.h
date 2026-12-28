#pragma once

// Showcase panel for Binary Disassembly, Industrial Protocols & Network Transfers:
//   Capstone, nanoMODBUS (RTU/TCP), libcurl (Schannel TLS).

#if defined(_WIN32) && !defined(WIN32_LEAN_AND_MEAN)
#define WIN32_LEAN_AND_MEAN
#endif

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/choice.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#if defined(APP_WITH_CAPSTONE) && __has_include(<capstone/capstone.h>)
#include <capstone/capstone.h>
#define SHOWCASE_HAS_CAPSTONE 1
#endif

#if defined(APP_WITH_NANOMODBUS) && __has_include(<nanomodbus.h>)
#include <nanomodbus.h>
#define SHOWCASE_HAS_NANOMODBUS 1
#endif

#if defined(APP_WITH_CURL) && __has_include(<curl/curl.h>)
#include <curl/curl.h>
#define SHOWCASE_HAS_CURL 1
#endif

namespace ModuleShowcase::ToolsProtoUI {

	class DisasmProtocolsShowcasePanel : public wxPanel {
	public:
		DisasmProtocolsShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Disassembler (Capstone) + Modbus (nanoMODBUS) + HTTP/TLS (libcurl)");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			// Row 1: Capstone disassembler controls
			auto* r1 = new wxBoxSizer(wxHORIZONTAL);
			archChoice_ = new wxChoice(this, wxID_ANY);
			archChoice_->Append("x86-64 (Prolog/Ret)");
			archChoice_->Append("x86-32 (Add/Ret)");
			archChoice_->Append("ARM32 (LE)");
			archChoice_->Append("ARM64 / AArch64");
			archChoice_->Append("RISC-V 64");
			archChoice_->SetSelection(0);
			hexIn_ = new wxTextCtrl(this, wxID_ANY, "55 48 89 E5 48 83 EC 20 89 7D FC B8 2A 00 00 00 C9 C3");
			hexIn_->SetFont(mono_);
			auto* disBtn = new wxButton(this, wxID_ANY, "Disassemble");
			r1->Add(archChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			r1->Add(hexIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			r1->Add(disBtn, 0);
			root->Add(r1, 0, wxEXPAND | wxALL, 6);

			// Row 2: nanoMODBUS + libcurl controls
			auto* r2 = new wxBoxSizer(wxHORIZONTAL);
			mbModeChoice_ = new wxChoice(this, wxID_ANY);
			mbModeChoice_->Append("Modbus RTU (CRC-16)");
			mbModeChoice_->Append("Modbus TCP (MBAP)");
			mbModeChoice_->SetSelection(0);
			auto* mbBtn = new wxButton(this, wxID_ANY, "Run nanoMODBUS Roundtrip");
			curlUrlIn_ = new wxTextCtrl(this, wxID_ANY, "https://example.com");
			auto* curlInfoBtn = new wxButton(this, wxID_ANY, "curl Caps");
			auto* curlGetBtn = new wxButton(this, wxID_ANY, "curl GET");
			r2->Add(mbModeChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r2->Add(mbBtn, 0, wxRIGHT, 10);
			r2->Add(curlUrlIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r2->Add(curlInfoBtn, 0, wxRIGHT, 4);
			r2->Add(curlGetBtn, 0);
			root->Add(r2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			archChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
				const char* samples[] = {
					"55 48 89 E5 48 83 EC 20 89 7D FC B8 2A 00 00 00 C9 C3",
					"55 89 E5 8B 45 08 03 45 0C 5D C3",
					"04 E0 2D E5 00 00 A0 E3 04 F0 9D E4",
					"FD 7B BF A9 FD 03 00 91 40 05 80 52 FD 7B C1 A8 C0 03 5F D6",
					"13 01 01 FE 23 3C 11 00 67 80 00 00"
				};
				const int idx = archChoice_->GetSelection();
				if (idx >= 0 && idx < 5) hexIn_->SetValue(samples[idx]);
			});
			disBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCapstoneDisasm(); });
			mbBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runNanoModbusRoundtrip(); });
			curlInfoBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { showCurlCaps(); });
			curlGetBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCurlGet(); });
		}

	private:
		static std::vector<uint8_t> parseHexBytes(const std::string& raw) {
			std::vector<uint8_t> out;
			std::string hex;
			for (unsigned char c : raw) {
				if (std::isxdigit(c)) hex.push_back(static_cast<char>(c));
			}
			for (size_t i = 0; i + 1 < hex.size(); i += 2) {
				unsigned int b = 0;
				std::istringstream iss(hex.substr(i, 2));
				iss >> std::hex >> b;
				out.push_back(static_cast<uint8_t>(b));
			}
			return out;
		}

		static std::string toHexStr(const uint8_t* p, size_t n) {
			std::ostringstream ss;
			ss << std::hex << std::uppercase << std::setfill('0');
			for (size_t i = 0; i < n; ++i) {
				if (i > 0) ss << ' ';
				ss << std::setw(2) << static_cast<unsigned int>(p[i]);
			}
			return ss.str();
		}

		void runCapstoneDisasm() {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_CAPSTONE
			const std::vector<uint8_t> bytes = parseHexBytes(std::string(hexIn_->GetValue().utf8_string()));
			if (bytes.empty()) {
				out_->SetValue("Enter valid hexadecimal machine-code bytes.");
				return;
			}
			csh handle = 0;
			cs_err err = CS_ERR_ARCH;
			switch (archChoice_->GetSelection()) {
			case 0: err = cs_open(CS_ARCH_X86, CS_MODE_64, &handle); break;
			case 1: err = cs_open(CS_ARCH_X86, CS_MODE_32, &handle); break;
			case 2: err = cs_open(CS_ARCH_ARM, CS_MODE_ARM, &handle); break;
#ifdef CS_ARCH_AARCH64
			case 3: err = cs_open(CS_ARCH_AARCH64, CS_MODE_ARM, &handle); break;
#elif defined(CS_ARCH_ARM64)
			case 3: err = cs_open(CS_ARCH_ARM64, CS_MODE_ARM, &handle); break;
#endif
#ifdef CS_ARCH_RISCV
			case 4: err = cs_open(CS_ARCH_RISCV, CS_MODE_RISCV64, &handle); break;
#endif
			default: break;
			}
			if (err != CS_ERR_OK) {
				out_->SetValue(wxString::Format("cs_open failed (%d): %s", err, cs_strerror(err)));
				return;
			}
			cs_insn* insn = nullptr;
			const size_t count = cs_disasm(handle, bytes.data(), bytes.size(), 0x1000, 0, &insn);
			ss << "[Capstone Disassembly] (" << bytes.size() << " input bytes, " << count << " instructions)\n\n";
			for (size_t i = 0; i < count; ++i) {
				ss << "  0x" << std::hex << std::uppercase << std::setw(6) << std::setfill('0') << insn[i].address
				   << "  " << std::left << std::setw(24) << std::setfill(' ') << toHexStr(insn[i].bytes, insn[i].size)
				   << "  " << std::setw(8) << insn[i].mnemonic << " " << insn[i].op_str << "\n";
			}
			if (count > 0) cs_free(insn, count);
			cs_close(&handle);
#else
			ss << "Capstone headers not enabled/found (VC_CAPSTONE).\n";
#endif
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		void runNanoModbusRoundtrip() {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_NANOMODBUS
			const bool isTcp = (mbModeChoice_->GetSelection() == 1);
			struct PipeState {
				std::vector<uint8_t> reqWire;
				std::vector<uint8_t> respWire;
				size_t reqPos = 0;
				size_t respPos = 0;
				bool serverMode = false;
			} pipe;

			auto readFn = [](uint8_t* buf, uint16_t count, int32_t, void* arg) -> int32_t {
				auto* st = static_cast<PipeState*>(arg);
				auto& src = st->serverMode ? st->reqWire : st->respWire;
				size_t& pos = st->serverMode ? st->reqPos : st->respPos;
				const size_t avail = pos < src.size() ? (src.size() - pos) : 0;
				const size_t take = (std::min)(static_cast<size_t>(count), avail);
				if (take > 0) {
					std::memcpy(buf, src.data() + pos, take);
					pos += take;
				}
				return static_cast<int32_t>(take);
			};
			auto writeFn = [](const uint8_t* buf, uint16_t count, int32_t, void* arg) -> int32_t {
				auto* st = static_cast<PipeState*>(arg);
				auto& dst = st->serverMode ? st->respWire : st->reqWire;
				dst.insert(dst.end(), buf, buf + count);
				return static_cast<int32_t>(count);
			};

			// Build mock slave holding registers & callbacks
			static uint16_t slaveRegs[8] = { 1200, 2405, 3610, 4815, 0xCAFE, 0xBEEF, 42, 99 };
			nmbs_platform_conf srvConf;
			nmbs_platform_conf_create(&srvConf);
			srvConf.transport = isTcp ? NMBS_TRANSPORT_TCP : NMBS_TRANSPORT_RTU;
			srvConf.read = readFn;
			srvConf.write = writeFn;
			srvConf.arg = &pipe;

			nmbs_callbacks srvCb;
			nmbs_callbacks_create(&srvCb);
			srvCb.read_holding_registers = [](uint16_t address, uint16_t quantity, uint16_t* registers_out, uint8_t, void*) -> nmbs_error {
				for (uint16_t i = 0; i < quantity; ++i) {
					registers_out[i] = (address + i < 8) ? slaveRegs[address + i] : 0;
				}
				return NMBS_ERROR_NONE;
			};

			nmbs_t srv{};
			nmbs_server_create(&srv, isTcp ? 0 : 1, &srvConf, &srvCb);

			// Client platform: flush writes, then run server poll once before client reads reply
			nmbs_platform_conf cliConf;
			nmbs_platform_conf_create(&cliConf);
			cliConf.transport = isTcp ? NMBS_TRANSPORT_TCP : NMBS_TRANSPORT_RTU;
			cliConf.read = readFn;
			cliConf.write = writeFn;
			cliConf.arg = &pipe;

			struct SharedCtx {
				PipeState* p;
				nmbs_t* s;
				bool polled = false;
			};
			SharedCtx sctx{ &pipe, &srv, false };
			cliConf.read = [](uint8_t* buf, uint16_t count, int32_t, void* arg) -> int32_t {
				auto* ctx = static_cast<SharedCtx*>(arg);
				if (!ctx->polled) {
					ctx->p->serverMode = true;
					nmbs_server_poll(ctx->s);
					ctx->p->serverMode = false;
					ctx->polled = true;
				}
				const size_t avail = ctx->p->respPos < ctx->p->respWire.size() ? (ctx->p->respWire.size() - ctx->p->respPos) : 0;
				const size_t take = (std::min)(static_cast<size_t>(count), avail);
				if (take > 0) {
					std::memcpy(buf, ctx->p->respWire.data() + ctx->p->respPos, take);
					ctx->p->respPos += take;
				}
				return static_cast<int32_t>(take);
			};
			cliConf.write = [](const uint8_t* buf, uint16_t count, int32_t, void* arg) -> int32_t {
				auto* ctx = static_cast<SharedCtx*>(arg);
				ctx->p->reqWire.insert(ctx->p->reqWire.end(), buf, buf + count);
				return static_cast<int32_t>(count);
			};
			cliConf.arg = &sctx;

			nmbs_t cli{};
			nmbs_client_create(&cli, &cliConf);
			nmbs_set_destination_rtu_address(&cli, 1);

			uint16_t regsOut[4] = {};
			const nmbs_error err = nmbs_read_holding_registers(&cli, 0, 4, regsOut);
			ss << "[nanoMODBUS " << (isTcp ? "TCP (MBAP)" : "RTU (CRC-16)") << " In-Memory Roundtrip]\n"
			   << "  Status: " << nmbs_strerror(err) << "\n"
			   << "  Request  ADU (" << pipe.reqWire.size() << " B): " << toHexStr(pipe.reqWire.data(), pipe.reqWire.size()) << "\n"
			   << "  Response ADU (" << pipe.respWire.size() << " B): " << toHexStr(pipe.respWire.data(), pipe.respWire.size()) << "\n"
			   << "  Decoded Holding Regs [0..3]: " << regsOut[0] << ", " << regsOut[1] << ", " << regsOut[2] << ", " << regsOut[3] << "\n";
#else
			ss << "nanoMODBUS headers not enabled/found (VC_NANOMODBUS).\n";
#endif
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		void showCurlCaps() {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_CURL
			const curl_version_info_data* vi = curl_version_info(CURLVERSION_NOW);
			ss << "[libcurl Capabilities]\n"
			   << "  Version : " << (vi && vi->version ? vi->version : "?") << "\n"
			   << "  SSL     : " << (vi && vi->ssl_version ? vi->ssl_version : "none") << "\n"
			   << "  Protocols: ";
			if (vi && vi->protocols) {
				for (const char* const* p = vi->protocols; *p; ++p) ss << *p << " ";
			}
			ss << "\n";
#else
			ss << "libcurl headers not enabled/found (VC_CURL).\n";
#endif
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		void runCurlGet() {
			std::ostringstream ss;
#ifdef SHOWCASE_HAS_CURL
			CURL* curl = curl_easy_init();
			if (!curl) {
				out_->SetValue("curl_easy_init failed.");
				return;
			}
			const std::string url = std::string(curlUrlIn_->GetValue().utf8_string());
			std::string body;
			curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
			curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
			curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);
			curl_easy_setopt(curl, CURLOPT_USERAGENT, "wxAppCreator-Showcase/1.0");
			curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
				static_cast<size_t(*)(char*, size_t, size_t, void*)>(
					[](char* ptr, size_t sz, size_t nmemb, void* ud) -> size_t {
						auto* s = static_cast<std::string*>(ud);
						const size_t bytes = sz * nmemb;
						if (s->size() < 4096) s->append(ptr, (std::min)(bytes, 4096 - s->size()));
						return bytes;
					}));
			curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
			const CURLcode res = curl_easy_perform(curl);
			long httpCode = 0;
			double totalSec = 0.0;
			curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
			curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &totalSec);
			ss << "[libcurl GET] " << url << "\n"
			   << "  Result: " << curl_easy_strerror(res) << " | HTTP " << httpCode
			   << " | Time: " << std::fixed << std::setprecision(3) << totalSec << " s\n\n"
			   << body.substr(0, 1200) << "\n";
			curl_easy_cleanup(curl);
#else
			ss << "libcurl headers not enabled/found (VC_CURL).\n";
#endif
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		wxColour accent_;
		wxFont mono_;
		wxChoice* archChoice_ = nullptr;
		wxTextCtrl* hexIn_ = nullptr;
		wxChoice* mbModeChoice_ = nullptr;
		wxTextCtrl* curlUrlIn_ = nullptr;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::ToolsProtoUI
