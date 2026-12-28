#pragma once

// Showcase panel for Analytics Databases, KV Stores, Binary & Config Serialization:
//   DuckDB, LMDB, RocksDB, Protocol Buffers, FlatBuffers, toml++, yaml-cpp.

#include <chrono>
#include <filesystem>
#include <memory>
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

#if defined(APP_WITH_DUCKDB) && __has_include(<duckdb.hpp>)
#include <duckdb.hpp>
#define SHOWCASE_HAS_DUCKDB 1
#endif

#if defined(APP_WITH_LMDB) && __has_include(<lmdb.h>)
extern "C" {
#include <lmdb.h>
}
#define SHOWCASE_HAS_LMDB 1
#endif

#if defined(APP_WITH_ROCKSDB) && __has_include(<rocksdb/db.h>)
#include <rocksdb/db.h>
#define SHOWCASE_HAS_ROCKSDB 1
#endif

#if defined(APP_WITH_PROTOBUF) && __has_include(<google/protobuf/descriptor.pb.h>) && __has_include(<google/protobuf/dynamic_message.h>)
#include <google/protobuf/descriptor.h>
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/dynamic_message.h>
#define SHOWCASE_HAS_PROTOBUF 1
#endif

#if defined(APP_WITH_FLATBUFFERS) && __has_include(<flatbuffers/flatbuffers.h>)
#include <flatbuffers/flatbuffers.h>
#define SHOWCASE_HAS_FLATBUFFERS 1
#endif

#if defined(APP_WITH_TOMLPLUSPLUS) && __has_include(<toml++/toml.hpp>)
#include <toml++/toml.hpp>
#define SHOWCASE_HAS_TOMLPP 1
#endif

#if defined(APP_WITH_YAML_CPP) && __has_include(<yaml-cpp/yaml.h>)
#ifndef YAML_CPP_STATIC_DEFINE
#define YAML_CPP_STATIC_DEFINE 1
#endif
#include <yaml-cpp/yaml.h>
#define SHOWCASE_HAS_YAML_CPP 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::DataDbUI {

	class DataDbShowcasePanel : public wxPanel {
	public:
		DataDbShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Analytics & Key-Value Stores (DuckDB / LMDB / RocksDB) + Binary/Config (Protobuf / FlatBuffers / TOML / YAML)");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* btns = new wxBoxSizer(wxHORIZONTAL);
			auto* allBtn = new wxButton(this, wxID_ANY, "Run All Data Demos");
			auto* duckBtn = new wxButton(this, wxID_ANY, "DuckDB OLAP Query");
			auto* kvBtn = new wxButton(this, wxID_ANY, "LMDB + RocksDB KV");
			auto* binBtn = new wxButton(this, wxID_ANY, "Protobuf + FlatBuffers");
			auto* cfgBtn = new wxButton(this, wxID_ANY, "toml++ & yaml-cpp");
			btns->Add(allBtn, 0, wxRIGHT, 6);
			btns->Add(duckBtn, 0, wxRIGHT, 6);
			btns->Add(kvBtn, 0, wxRIGHT, 6);
			btns->Add(binBtn, 0, wxRIGHT, 6);
			btns->Add(cfgBtn, 0);
			root->Add(btns, 0, wxEXPAND | wxALL, 6);

			sqlIn_ = new wxTextCtrl(this, wxID_ANY,
				"SELECT (range % 4) AS bucket, COUNT(*) AS rows, ROUND(AVG(range * range), 2) AS avg_sq FROM range(50000) GROUP BY 1 ORDER BY 1;");
			sqlIn_->SetFont(mono_);
			root->Add(sqlIn_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAll(); });
			duckBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runDuckDb())); });
			kvBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runKvStores())); });
			binBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runBinarySerialization())); });
			cfgBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runConfigFormats())); });

			runAll();
		}

	private:
		void runAll() {
			std::ostringstream ss;
			ss << runDuckDb() << "\n"
			   << runKvStores() << "\n"
			   << runBinarySerialization() << "\n"
			   << runConfigFormats();
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		std::string runDuckDb() const {
			std::ostringstream ss;
			ss << "=== DuckDB Analytical Engine ===\n";
#ifdef SHOWCASE_HAS_DUCKDB
			try {
				const auto t0 = std::chrono::steady_clock::now();
				duckdb::DuckDB db(nullptr);
				duckdb::Connection con(db);
				const std::string q = std::string(sqlIn_->GetValue().utf8_string());
				auto result = con.Query(q);
				const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
				if (result->HasError()) {
					ss << "[DuckDB] Query error: " << result->GetError() << "\n";
				}
				else {
					ss << "[DuckDB] Executed in " << us << " us (" << result->RowCount() << " rows):\n";
					for (duckdb::idx_t c = 0; c < result->ColumnCount(); ++c) {
						if (c > 0) ss << " | ";
						ss << result->ColumnName(c);
					}
					ss << "\n";
					const duckdb::idx_t limit = (result->RowCount() < 12) ? result->RowCount() : 12;
					for (duckdb::idx_t r = 0; r < limit; ++r) {
						for (duckdb::idx_t c = 0; c < result->ColumnCount(); ++c) {
							if (c > 0) ss << " | ";
							ss << result->GetValue(c, r).ToString();
						}
						ss << "\n";
					}
				}
			} catch (const std::exception& ex) {
				ss << "[DuckDB] exception: " << ex.what() << "\n";
			}
#else
			ss << "[DuckDB] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runKvStores() const {
			std::ostringstream ss;
			ss << "=== Key-Value Stores (LMDB & RocksDB) ===\n";
			std::error_code ec;
#ifdef SHOWCASE_HAS_LMDB
			{
				const auto dir = std::filesystem::temp_directory_path(ec) / "wac_lmdb_demo";
				std::filesystem::remove_all(dir, ec);
				std::filesystem::create_directories(dir, ec);
				MDB_env* env = nullptr;
				if (mdb_env_create(&env) == 0 && mdb_env_open(env, dir.string().c_str(), 0, 0664) == 0) {
					MDB_txn* txn = nullptr;
					MDB_dbi dbi = 0;
					if (mdb_txn_begin(env, nullptr, 0, &txn) == 0 && mdb_dbi_open(txn, nullptr, 0, &dbi) == 0) {
						std::string k = "sensor:v1";
						std::string v = "12.485V";
						MDB_val key{ k.size(), k.data() };
						MDB_val val{ v.size(), v.data() };
						mdb_put(txn, dbi, &key, &val, 0);
						mdb_txn_commit(txn);

						MDB_txn* rtxn = nullptr;
						if (mdb_txn_begin(env, nullptr, MDB_RDONLY, &rtxn) == 0) {
							MDB_val outVal{};
							if (mdb_get(rtxn, dbi, &key, &outVal) == 0) {
								ss << "[LMDB " << mdb_version(nullptr, nullptr, nullptr) << "] read '" << k << "' -> '"
								   << std::string(static_cast<const char*>(outVal.mv_data), outVal.mv_size) << "'\n";
							}
							mdb_txn_abort(rtxn);
						}
					}
					mdb_env_close(env);
				}
				std::filesystem::remove_all(dir, ec);
			}
#else
			ss << "[LMDB] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_ROCKSDB
			{
				const auto dir = std::filesystem::temp_directory_path(ec) / "wac_rocksdb_demo";
				std::filesystem::remove_all(dir, ec);
				std::unique_ptr<rocksdb::DB> db;
				rocksdb::Options opt;
				opt.create_if_missing = true;
				const rocksdb::Status st = rocksdb::DB::Open(opt, dir.string(), &db);
				if (st.ok() && db) {
					db->Put(rocksdb::WriteOptions(), "metric:latency_us", "42");
					std::string val;
					db->Get(rocksdb::ReadOptions(), "metric:latency_us", &val);
					ss << "[RocksDB] Put/Get 'metric:latency_us' -> '" << val << "'\n";
				}
				else {
					ss << "[RocksDB] Open failed: " << st.ToString() << "\n";
				}
				std::filesystem::remove_all(dir, ec);
			}
#else
			ss << "[RocksDB] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runBinarySerialization() const {
			std::ostringstream ss;
			ss << "=== Binary Serialization (Protobuf & FlatBuffers) ===\n";
#ifdef SHOWCASE_HAS_PROTOBUF
			{
				google::protobuf::FileDescriptorProto fileProto;
				fileProto.set_name("demo.proto");
				fileProto.set_syntax("proto3");
				auto* msgProto = fileProto.add_message_type();
				msgProto->set_name("Telemetry");
				auto* f1 = msgProto->add_field();
				f1->set_name("device"); f1->set_number(1);
				f1->set_label(google::protobuf::FieldDescriptorProto::LABEL_OPTIONAL);
				f1->set_type(google::protobuf::FieldDescriptorProto::TYPE_STRING);
				auto* f2 = msgProto->add_field();
				f2->set_name("value"); f2->set_number(2);
				f2->set_label(google::protobuf::FieldDescriptorProto::LABEL_OPTIONAL);
				f2->set_type(google::protobuf::FieldDescriptorProto::TYPE_DOUBLE);

				google::protobuf::DescriptorPool pool;
				const auto* fd = pool.BuildFile(fileProto);
				if (fd) {
					const auto* desc = fd->FindMessageTypeByName("Telemetry");
					google::protobuf::DynamicMessageFactory factory;
					std::unique_ptr<google::protobuf::Message> msg(factory.GetPrototype(desc)->New());
					const auto* refl = msg->GetReflection();
					refl->SetString(msg.get(), desc->FindFieldByName("device"), "TEC-8A");
					refl->SetDouble(msg.get(), desc->FindFieldByName("value"), 24.75);
					std::string wire;
					const bool serOk = msg->SerializeToString(&wire);
					std::unique_ptr<google::protobuf::Message> decoded(factory.GetPrototype(desc)->New());
					const bool parOk = serOk && decoded->ParseFromString(wire);
					ss << "[Protobuf v" << GOOGLE_PROTOBUF_VERSION << "] wire=" << wire.size()
					   << " B (ok=" << (parOk ? "true" : "false") << ") -> device='"
					   << decoded->GetReflection()->GetString(*decoded, desc->FindFieldByName("device")) << "', value="
					   << decoded->GetReflection()->GetDouble(*decoded, desc->FindFieldByName("value")) << "\n";
				}
			}
#else
			ss << "[Protobuf] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_FLATBUFFERS
			{
				flatbuffers::FlatBufferBuilder fbb(256);
				const auto labelOff = fbb.CreateString("wxAppCreator-ZeroCopy");
				const auto vecOff = fbb.CreateVector(std::vector<int32_t>{ 10, 20, 30, 40 });
				const auto rootStart = fbb.StartTable();
				fbb.AddOffset(4, labelOff);
				fbb.AddOffset(6, vecOff);
				const auto rootOff = fbb.EndTable(rootStart);
				fbb.Finish(flatbuffers::Offset<flatbuffers::Table>(rootOff));
				const auto* tbl = flatbuffers::GetRoot<flatbuffers::Table>(fbb.GetBufferPointer());
				const auto* s = tbl->GetPointer<const flatbuffers::String*>(4);
				ss << "[FlatBuffers] zero-copy buffer=" << fbb.GetSize() << " B -> label='"
				   << (s ? s->c_str() : "") << "'\n";
			}
#else
			ss << "[FlatBuffers] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runConfigFormats() const {
			std::ostringstream ss;
			ss << "=== Config Parsing (toml++ & yaml-cpp) ===\n";
#ifdef SHOWCASE_HAS_TOMLPP
			try {
				const auto tbl = toml::parse("[server]\nhost = \"127.0.0.1\"\nport = 8443\ntls = true\n");
				ss << "[toml++] host=" << tbl["server"]["host"].value_or("")
				   << ", port=" << tbl["server"]["port"].value_or(0) << "\n";
			} catch (const std::exception& ex) {
				ss << "[toml++] error: " << ex.what() << "\n";
			}
#else
			ss << "[toml++] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_YAML_CPP
			try {
				YAML::Node doc = YAML::Load("pipeline:\n  threads: 8\n  targets:\n    - x64\n    - Release\n");
				ss << "[yaml-cpp] threads=" << doc["pipeline"]["threads"].as<int>()
				   << ", targets=" << doc["pipeline"]["targets"].size() << "\n";
			} catch (const std::exception& ex) {
				ss << "[yaml-cpp] error: " << ex.what() << "\n";
			}
#else
			ss << "[yaml-cpp] not enabled/installed\n";
#endif
			return ss.str();
		}

		wxColour accent_;
		wxFont mono_;
		wxTextCtrl* sqlIn_ = nullptr;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::DataDbUI
