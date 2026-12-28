#pragma once

// Showcase panel for Compression, Archives, Structured Data, Formatting & Logging:
//   zlib, zstd, minizip-ng, nlohmann/json, yyjson, pugixml, fmt, spdlog.

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>

#if defined(APP_WITH_ZLIB) && __has_include(<zlib.h>)
#include <zlib.h>
#define SHOWCASE_HAS_ZLIB 1
#endif

#if defined(APP_WITH_ZSTD) && __has_include(<zstd.h>)
#include <zstd.h>
#define SHOWCASE_HAS_ZSTD 1
#endif

#if defined(APP_WITH_MINIZIP) && __has_include(<mz.h>) && __has_include(<mz_zip.h>) && __has_include(<mz_strm.h>) && __has_include(<mz_zip_rw.h>)
#include <mz.h>
#include <mz_strm.h>
#include <mz_zip.h>
#include <mz_zip_rw.h>
#define SHOWCASE_HAS_MINIZIP 1
#endif

#if defined(APP_WITH_BIT7Z) && __has_include(<bit7z/bit7zlibrary.hpp>) && __has_include(<bit7z/bitarchivewriter.hpp>) && __has_include(<bit7z/bitarchivereader.hpp>)
#include <bit7z/bit7zlibrary.hpp>
#include <bit7z/bitarchivereader.hpp>
#include <bit7z/bitarchivewriter.hpp>
#include <bit7z/bitexception.hpp>
#define SHOWCASE_HAS_BIT7Z 1
#endif

#if defined(APP_WITH_NLOHMANN_JSON) && __has_include(<nlohmann/json.hpp>)
#include <nlohmann/json.hpp>
#define SHOWCASE_HAS_NLOHMANN_JSON 1
#endif

#if defined(APP_WITH_YYJSON) && __has_include(<yyjson.h>)
#include <yyjson.h>
#define SHOWCASE_HAS_YYJSON 1
#endif

#if defined(APP_WITH_PUGIXML) && __has_include(<pugixml.hpp>)
#include <pugixml.hpp>
#define SHOWCASE_HAS_PUGIXML 1
#endif

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4390 4804)
#endif
#if defined(APP_WITH_FMT) && __has_include(<fmt/core.h>)
#include <fmt/core.h>
#define SHOWCASE_HAS_FMT 1
#endif

#if defined(APP_WITH_SPDLOG) && __has_include(<spdlog/spdlog.h>) && __has_include(<spdlog/sinks/ostream_sink.h>)
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>
#define SHOWCASE_HAS_SPDLOG 1
#endif
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::FormatsUI {

	class ArchivesFormatsShowcasePanel : public wxPanel {
	public:
		ArchivesFormatsShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Compression, Archives (.zip / .7z AES-256), JSON/XML, Formatting & Async Logging Suite");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* bar1 = new wxBoxSizer(wxHORIZONTAL);
			auto* compBtn = new wxButton(this, wxID_ANY, "Benchmark zlib vs zstd");
			auto* zipBtn = new wxButton(this, wxID_ANY, "minizip-ng Roundtrip");
			auto* fmtBtn = new wxButton(this, wxID_ANY, "JSON / XML / fmt / spdlog");
			auto* allBtn = new wxButton(this, wxID_ANY, "Run All Codec & Format Tests");
			zstdLvl_ = new wxSlider(this, wxID_ANY, 6, 1, 19, wxDefaultPosition, wxSize(FromDIP(110), -1), wxSL_HORIZONTAL | wxSL_VALUE_LABEL);
			bar1->Add(allBtn, 0, wxRIGHT, 6);
			bar1->Add(compBtn, 0, wxRIGHT, 6);
			bar1->Add(zipBtn, 0, wxRIGHT, 6);
			bar1->Add(fmtBtn, 0, wxRIGHT, 10);
			bar1->Add(new wxStaticText(this, wxID_ANY, "zstd Level:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			bar1->Add(zstdLvl_, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(bar1, 0, wxEXPAND | wxALL, 6);

			auto* bar7z = new wxBoxSizer(wxHORIZONTAL);
			auto* sevenZipBtn = new wxButton(this, wxID_ANY, "7z AES-256 Roundtrip");
			auto* extract7zBtn = new wxButton(this, wxID_ANY, "Open / Extract .7z...");
			pwd7z_ = new wxTextCtrl(this, wxID_ANY, "wxAppCreator-7z!", wxDefaultPosition, wxSize(FromDIP(150), -1));
			cryptHdr7z_ = new wxCheckBox(this, wxID_ANY, "Encrypt .7z headers (hide filenames)");
			cryptHdr7z_->SetValue(true);
			bar7z->Add(sevenZipBtn, 0, wxRIGHT, 6);
			bar7z->Add(extract7zBtn, 0, wxRIGHT, 10);
			bar7z->Add(new wxStaticText(this, wxID_ANY, "7z Password:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			bar7z->Add(pwd7z_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
			bar7z->Add(cryptHdr7z_, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(bar7z, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			inputIn_ = new wxTextCtrl(this, wxID_ANY,
				"<bench name=\"DAQ-1\">\n"
				"  <sensor id=\"V1\" active=\"true\" unit=\"V\">12.485</sensor>\n"
				"  <sensor id=\"I1\" active=\"true\" unit=\"mA\">184.2</sensor>\n"
				"  <sensor id=\"T1\" active=\"false\" unit=\"C\">39.1</sensor>\n"
				"</bench>",
				wxDefaultPosition, wxSize(-1, FromDIP(88)), wxTE_MULTILINE);
			inputIn_->SetFont(mono_);
			root->Add(inputIn_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			compBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCompressionBench(true); });
			zipBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runMinizipRoundtrip(true); });
			sevenZipBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runBit7zRoundtrip(true); });
			extract7zBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runBit7zInspectOrExtract(); });
			fmtBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runFormatsDemo(true); });
			allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				out_->Clear();
				runCompressionBench(false);
				runMinizipRoundtrip(false);
				runBit7zRoundtrip(false);
				runFormatsDemo(false);
			});
		}

	private:
		void appendOut(const std::string& txt, bool clearFirst) {
			if (clearFirst) out_->SetValue(wxString::FromUTF8(txt));
			else out_->AppendText(wxString::FromUTF8(txt));
		}

		void runCompressionBench(bool clearFirst) {
			std::ostringstream ss;
			// Repeat input payload ~64 KB so timing and compression ratio are meaningful
			std::string unit = std::string(inputIn_->GetValue().utf8_string());
			if (unit.empty()) unit = "wxAppCreator telemetry packet 0123456789ABCDEF ";
			std::string payload;
			while (payload.size() < 65536) payload += unit + "\n";

			ss << "[Compression Benchmark] Input size = " << payload.size() << " bytes\n";

#ifdef SHOWCASE_HAS_ZLIB
			{
				const auto t0 = std::chrono::steady_clock::now();
				uLongf bound = compressBound(static_cast<uLong>(payload.size()));
				std::vector<Bytef> comp(bound);
				const int rc = compress2(comp.data(), &bound, reinterpret_cast<const Bytef*>(payload.data()),
					static_cast<uLong>(payload.size()), Z_BEST_COMPRESSION);
				std::vector<Bytef> decomp(payload.size());
				uLongf dLen = static_cast<uLongf>(decomp.size());
				const int rc2 = uncompress(decomp.data(), &dLen, comp.data(), bound);
				const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
				const bool match = (rc == Z_OK && rc2 == Z_OK && dLen == payload.size() &&
					std::memcmp(decomp.data(), payload.data(), payload.size()) == 0);
				ss << "  - zlib (v" << ZLIB_VERSION << "): " << bound << " B ("
				   << std::fixed << std::setprecision(1) << (100.0 * bound / payload.size()) << "%), "
				   << std::setprecision(2) << ms << " ms, verify=" << (match ? "PASS" : "FAIL") << "\n";
			}
#else
			ss << "  - zlib: headers not enabled/found (VC_ZLIB)\n";
#endif

#ifdef SHOWCASE_HAS_ZSTD
			{
				const int lvl = zstdLvl_->GetValue();
				const auto t0 = std::chrono::steady_clock::now();
				const size_t bound = ZSTD_compressBound(payload.size());
				std::vector<char> comp(bound);
				const size_t cSz = ZSTD_compress(comp.data(), comp.size(), payload.data(), payload.size(), lvl);
				std::vector<char> decomp(payload.size());
				const size_t dSz = ZSTD_decompress(decomp.data(), decomp.size(), comp.data(), cSz);
				const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
				const bool match = (!ZSTD_isError(cSz) && !ZSTD_isError(dSz) && dSz == payload.size() &&
					std::memcmp(decomp.data(), payload.data(), payload.size()) == 0);
				ss << "  - zstd (v" << ZSTD_versionString() << ", lvl=" << lvl << "): " << cSz << " B ("
				   << std::fixed << std::setprecision(1) << (100.0 * cSz / payload.size()) << "%), "
				   << std::setprecision(2) << ms << " ms, verify=" << (match ? "PASS" : "FAIL") << "\n";
			}
#else
			ss << "  - zstd: headers not enabled/found (VC_ZSTD)\n";
#endif
			ss << "\n";
			appendOut(ss.str(), clearFirst);
		}

		void runMinizipRoundtrip(bool clearFirst) {
			std::ostringstream ss;
			ss << "[minizip-ng ZIP Archive Roundtrip]\n";
#ifdef SHOWCASE_HAS_MINIZIP
			const std::filesystem::path zipPath = std::filesystem::temp_directory_path() / "wxapp_minizip_demo.zip";
			std::error_code ec;
			std::filesystem::remove(zipPath, ec);
			const std::string data = std::string(inputIn_->GetValue().utf8_string());
			const std::string csv = "ch,val,unit\nV1,12.485,V\nI1,184.2,mA\n";

			void* writer = mz_zip_writer_create();
			int32_t err = mz_zip_writer_open_file(writer, zipPath.string().c_str(), 0, 0);
			if (err == MZ_OK) {
				mz_zip_writer_set_compress_method(writer, MZ_COMPRESS_METHOD_DEFLATE);
				mz_zip_writer_set_compress_level(writer, MZ_COMPRESS_LEVEL_DEFAULT);
				mz_zip_file fi{};
				fi.filename = "bench/input.xml";
				fi.compression_method = MZ_COMPRESS_METHOD_DEFLATE;
				fi.modified_date = std::time(nullptr);
				err = mz_zip_writer_add_buffer(writer, const_cast<char*>(data.data()), static_cast<int32_t>(data.size()), &fi);

				mz_zip_file fi2{};
				fi2.filename = "bench/telemetry.csv";
				fi2.compression_method = MZ_COMPRESS_METHOD_DEFLATE;
				fi2.modified_date = std::time(nullptr);
				if (err == MZ_OK) err = mz_zip_writer_add_buffer(writer, const_cast<char*>(csv.data()), static_cast<int32_t>(csv.size()), &fi2);
				mz_zip_writer_close(writer);
			}
			mz_zip_writer_delete(&writer);

			if (err == MZ_OK) {
				ss << "  Created: " << zipPath.string() << " (" << std::filesystem::file_size(zipPath, ec) << " B)\n";
				void* reader = mz_zip_reader_create();
				if (mz_zip_reader_open_file(reader, zipPath.string().c_str()) == MZ_OK) {
					err = mz_zip_reader_goto_first_entry(reader);
					while (err == MZ_OK) {
						mz_zip_file* info = nullptr;
						if (mz_zip_reader_entry_get_info(reader, &info) == MZ_OK && info) {
							ss << "  Entry: " << (info->filename ? info->filename : "")
							   << " | uncomp=" << info->uncompressed_size
							   << " B, comp=" << info->compressed_size << " B\n";
						}
						err = mz_zip_reader_goto_next_entry(reader);
					}
					mz_zip_reader_close(reader);
				}
				mz_zip_reader_delete(&reader);
			} else {
				ss << "  minizip-ng error code: " << err << "\n";
			}
			std::filesystem::remove(zipPath, ec);
#else
			ss << "  - minizip-ng headers not enabled/found (VC_MINIZIP)\n";
#endif
			ss << "\n";
			appendOut(ss.str(), clearFirst);
		}

		void runFormatsDemo(bool clearFirst) {
			std::ostringstream ss;
			ss << "[Structured Data (JSON / XML) + fmt / spdlog]\n";

#ifdef SHOWCASE_HAS_NLOHMANN_JSON
			{
				nlohmann::json doc = {
					{ "app", "wxAppCreator" },
					{ "channels", nlohmann::json::array({ "Voltage", "Harmonic", "Current" }) },
					{ "sampleRateHz", 2500.0 },
					{ "ok", true }
				};
				const std::string dumped = doc.dump();
				auto parsed = nlohmann::json::parse(dumped);
				ss << "  - nlohmann/json: serialized " << dumped.size() << " B, channels=" << parsed["channels"].size()
				   << ", sampleRateHz=" << parsed["sampleRateHz"] << "\n";
			}
#else
			ss << "  - nlohmann/json: not enabled/found (VC_NLOHMANN_JSON)\n";
#endif

#ifdef SHOWCASE_HAS_YYJSON
			{
				const char* raw = R"({"device":"DAQ-1","readings":[1.25,2.50,3.75],"active":true})";
				yyjson_doc* jdoc = yyjson_read(raw, std::strlen(raw), 0);
				if (jdoc) {
					yyjson_val* rootVal = yyjson_doc_get_root(jdoc);
					yyjson_val* dev = yyjson_obj_get(rootVal, "device");
					yyjson_val* arr = yyjson_obj_get(rootVal, "readings");
					ss << "  - yyjson: device=\"" << (yyjson_get_str(dev) ? yyjson_get_str(dev) : "")
					   << "\", readings count=" << yyjson_arr_size(arr) << "\n";
					yyjson_doc_free(jdoc);
				}
			}
#else
			ss << "  - yyjson: not enabled/found (VC_YYJSON)\n";
#endif

#ifdef SHOWCASE_HAS_PUGIXML
			{
				pugi::xml_document xdoc;
				const std::string xmlSrc = std::string(inputIn_->GetValue().utf8_string());
				pugi::xml_parse_result pr = xdoc.load_string(xmlSrc.c_str());
				if (pr) {
					auto nodes = xdoc.select_nodes("//sensor[@active='true']");
					ss << "  - pugixml: XPath //sensor[@active='true'] matched " << nodes.size() << " node(s): ";
					for (size_t i = 0; i < nodes.size(); ++i) {
						if (i > 0) ss << ", ";
						ss << nodes[i].node().attribute("id").value() << "=" << nodes[i].node().text().get()
						   << nodes[i].node().attribute("unit").value();
					}
					ss << "\n";
				} else {
					ss << "  - pugixml parse status: " << pr.description() << "\n";
				}
			}
#else
			ss << "  - pugixml: not enabled/found (VC_PUGIXML)\n";
#endif

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4390 4804)
#endif
#ifdef SHOWCASE_HAS_FMT
			ss << "  - fmt: " << fmt::format("Channel={} | Gain={:.3f}x | Samples={}", "V1", 12.5, 4096) << "\n";
#else
			ss << "  - fmt: not enabled/found (VC_FMT)\n";
#endif

#ifdef SHOWCASE_HAS_SPDLOG
			{
				std::ostringstream logStream;
				auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(logStream);
				auto logger = std::make_shared<spdlog::logger>("demo_sink", sink);
				logger->set_pattern("[%l] %v");
				logger->info("spdlog pipeline operational (v{}.{}.{})", SPDLOG_VER_MAJOR, SPDLOG_VER_MINOR, SPDLOG_VER_PATCH);
				logger->flush();
				ss << "  - spdlog: " << logStream.str();
			}
#else
			ss << "  - spdlog: not enabled/found (VC_SPDLOG)\n";
#endif
#ifdef _MSC_VER
#pragma warning(pop)
#endif
			ss << "\n";
			appendOut(ss.str(), clearFirst);
		}

		static std::string resolve7zDllPath() {
			const wxString exePath = wxStandardPaths::Get().GetExecutablePath();
			const wxString exeDir = exePath.BeforeLast('\\').IsEmpty() ? exePath.BeforeLast('/') : exePath.BeforeLast('\\');
			if (!exeDir.IsEmpty()) {
				const wxString cand1 = exeDir + "\\7za.dll";
				if (wxFileExists(cand1)) return std::string(cand1.utf8_string());
				const wxString cand2 = exeDir + "\\7z.dll";
				if (wxFileExists(cand2)) return std::string(cand2.utf8_string());
				const wxString cand3 = exeDir + "/7za.dll";
				if (wxFileExists(cand3)) return std::string(cand3.utf8_string());
				const wxString cand4 = exeDir + "/7z.dll";
				if (wxFileExists(cand4)) return std::string(cand4.utf8_string());
			}
			const wxString sys7z = "C:\\Program Files\\7-Zip\\7z.dll";
			if (wxFileExists("7za.dll")) return "7za.dll";
			if (wxFileExists("7z.dll")) return "7z.dll";
			if (wxFileExists(sys7z)) return std::string(sys7z.utf8_string());
			return "7za.dll";
		}

		void runBit7zRoundtrip(bool clearFirst) {
			std::ostringstream ss;
			ss << "[7z Archive + AES-256 Roundtrip via bit7z + 7za.dll]\n";
#ifdef SHOWCASE_HAS_BIT7Z
			std::error_code ec;
			const auto workDir = std::filesystem::temp_directory_path(ec) / "wxAppCreator_bit7z_demo";
			std::filesystem::remove_all(workDir, ec);
			std::filesystem::create_directories(workDir / "in", ec);
			std::filesystem::create_directories(workDir / "out", ec);

			const auto payloadPath = workDir / "in" / "payload.xml";
			const auto metaPath = workDir / "in" / "manifest.txt";
			const auto arcPath = workDir / "demo_encrypted.7z";

			std::string payload = std::string(inputIn_->GetValue().utf8_string());
			if (payload.empty()) payload = "wxAppCreator 7z AES-256 verification payload";
			{
				std::ofstream pf(payloadPath, std::ios::binary);
				pf.write(payload.data(), static_cast<std::streamsize>(payload.size()));
				std::ofstream mf(metaPath, std::ios::binary);
				mf << "generator=wxAppCreator\nformat=7z\ncipher=AES-256\n";
			}

			const std::string pwd = pwd7z_ ? std::string(pwd7z_->GetValue().utf8_string()) : std::string();
			const bool cryptHdr = cryptHdr7z_ && cryptHdr7z_->GetValue();
			const std::string dllPath = resolve7zDllPath();
			ss << "  - Loaded 7-Zip DLL: " << dllPath << "\n";

			try {
				const auto t0 = std::chrono::steady_clock::now();
				bit7z::Bit7zLibrary lib{ dllPath };
				bit7z::BitArchiveWriter writer{ lib, bit7z::BitFormat::SevenZip };
				writer.setSolidMode(true);
				if (!pwd.empty()) {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
					writer.setPassword(pwd, cryptHdr);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
				}
				writer.addFile(payloadPath.string());
				writer.addFile(metaPath.string());
				writer.compressTo(arcPath.string());

				const auto arcBytes = std::filesystem::file_size(arcPath, ec);
				ss << "  - Created .7z archive: " << arcBytes << " B"
				   << (pwd.empty() ? " (unencrypted)" : (cryptHdr ? " (AES-256 + encrypted headers)" : " (AES-256 data only)"))
				   << "\n";

				if (!pwd.empty()) {
					bool rejectedWrongPwd = false;
					try {
						bit7z::BitArchiveReader badReader{ lib, arcPath.string(), bit7z::BitFormat::SevenZip,
							cryptHdr ? std::string() : (pwd + "_wrong") };
						badReader.test();
					} catch (const bit7z::BitException&) {
						rejectedWrongPwd = true;
					}
					ss << "  - Wrong/missing password check: " << (rejectedWrongPwd ? "REJECTED (OK)" : "WARNING: opened without password!") << "\n";
				}

				bit7z::BitArchiveReader reader{ lib, arcPath.string(), bit7z::BitFormat::SevenZip, pwd };
				ss << "  - Archive items=" << reader.itemsCount()
				   << ", raw=" << reader.size() << " B, packed=" << reader.packSize()
				   << " B, encrypted=" << (reader.isEncrypted() ? "yes" : "no")
				   << ", solid=" << (reader.isSolid() ? "yes" : "no") << "\n";
				for (const auto& item : reader) {
					ss << "      * " << item.path() << " | raw=" << item.size() << " B | crc=0x"
					   << std::hex << item.crc() << std::dec << (item.isEncrypted() ? " [ENC]" : "") << "\n";
				}

				reader.extractTo((workDir / "out").string());
				std::string restored;
				{
					std::ifstream rf(workDir / "out" / "payload.xml", std::ios::binary);
					std::ostringstream rbuf;
					rbuf << rf.rdbuf();
					restored = rbuf.str();
				}
				const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
				ss << "  - Decrypted & extracted payload match=" << (restored == payload ? "OK" : "MISMATCH")
				   << ", elapsed=" << std::fixed << std::setprecision(2) << ms << " ms\n";
			} catch (const bit7z::BitException& ex) {
				ss << "  - bit7z error: " << ex.what() << "\n";
			}
			std::filesystem::remove_all(workDir, ec);
#else
			ss << "  - bit7z headers not enabled/found (VC_BIT7Z)\n";
#endif
			ss << "\n";
			appendOut(ss.str(), clearFirst);
		}

		void runBit7zInspectOrExtract() {
			std::ostringstream ss;
			ss << "[Open / Extract .7z File]\n";
#ifdef SHOWCASE_HAS_BIT7Z
			wxFileDialog openDlg(this, "Select a .7z archive to inspect or extract", "", "",
				"7z archives (*.7z)|*.7z|All files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
			if (openDlg.ShowModal() != wxID_OK) return;

			const std::string arcPath = std::string(openDlg.GetPath().utf8_string());
			const std::string pwd = pwd7z_ ? std::string(pwd7z_->GetValue().utf8_string()) : std::string();
			const std::string dllPath = resolve7zDllPath();
			try {
				bit7z::Bit7zLibrary lib{ dllPath };
				bit7z::BitArchiveReader reader{ lib, arcPath, bit7z::BitFormat::SevenZip, pwd };
				ss << "  - Opened: " << arcPath << "\n"
				   << "  - Items=" << reader.itemsCount()
				   << ", raw=" << reader.size() << " B, packed=" << reader.packSize()
				   << " B, encrypted=" << (reader.isEncrypted() ? "yes" : "no") << "\n";
				for (const auto& item : reader) {
					ss << "      * " << item.path() << " (" << item.size() << " B)"
					   << (item.isDir() ? " [DIR]" : "")
					   << (item.isEncrypted() ? " [ENC]" : "") << "\n";
				}
				wxDirDialog outDlg(this, "Choose destination folder to extract (or Cancel to inspect only)");
				if (outDlg.ShowModal() == wxID_OK) {
					const std::string outDir = std::string(outDlg.GetPath().utf8_string());
					reader.extractTo(outDir);
					ss << "  - Extracted " << reader.itemsCount() << " item(s) to: " << outDir << "\n";
				}
			} catch (const bit7z::BitException& ex) {
				ss << "  - Failed to open/decrypt archive: " << ex.what() << "\n";
			}
#else
			ss << "  - bit7z headers not enabled/found (VC_BIT7Z)\n";
#endif
			ss << "\n";
			appendOut(ss.str(), true);
		}

		wxColour accent_;
		wxFont mono_;
		wxSlider* zstdLvl_ = nullptr;
		wxTextCtrl* pwd7z_ = nullptr;
		wxCheckBox* cryptHdr7z_ = nullptr;
		wxTextCtrl* inputIn_ = nullptr;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::FormatsUI
