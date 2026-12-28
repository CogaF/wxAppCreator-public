#pragma once

// Showcase panel for Local AI, LLMs, Speech, Vision & Vector Search:
//   llama.cpp, whisper.cpp, ONNX Runtime, OpenCV, hnswlib, USearch, mlpack.

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif

#if defined(APP_WITH_LLAMA_CPP) && __has_include(<llama.h>)
#include <llama.h>
#define SHOWCASE_HAS_LLAMA 1
#endif

#if defined(APP_WITH_WHISPER_CPP)
#include "WhisperHelper.h"
#define SHOWCASE_HAS_WHISPER 1
#endif

#if defined(APP_WITH_ONNXRUNTIME) && __has_include(<onnxruntime_cxx_api.h>)
#include <onnxruntime_cxx_api.h>
#define SHOWCASE_HAS_ORT 1
#endif

#if defined(APP_WITH_OPENCV) && __has_include(<opencv2/core.hpp>) && __has_include(<opencv2/imgproc.hpp>)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#define SHOWCASE_HAS_OPENCV 1
#endif

#if defined(APP_WITH_HNSWLIB) && __has_include(<hnswlib/hnswlib.h>)
#include <hnswlib/hnswlib.h>
#define SHOWCASE_HAS_HNSWLIB 1
#endif

#if defined(APP_WITH_USEARCH) && __has_include(<usearch/index_dense.hpp>)
#include <usearch/index_dense.hpp>
#define SHOWCASE_HAS_USEARCH 1
#endif

#if defined(APP_WITH_MLPACK) && __has_include(<mlpack.hpp>) && __has_include(<armadillo>) && __has_include(<ensmallen.hpp>)
#include <mlpack.hpp>
#define SHOWCASE_HAS_MLPACK 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::AiMlUI {

	class AiMlShowcasePanel : public wxPanel {
	public:
		AiMlShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"AI, LLM, Speech, Computer Vision & Vector Search Showcase");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* row1 = new wxBoxSizer(wxHORIZONTAL);
			auto* allBtn = new wxButton(this, wxID_ANY, "Run All AI/ML Demos");
			auto* llmBtn = new wxButton(this, wxID_ANY, "llama.cpp / whisper / ORT Info");
			auto* cvBtn = new wxButton(this, wxID_ANY, "OpenCV Canny Edges");
			auto* vecBtn = new wxButton(this, wxID_ANY, "hnswlib + USearch kNN");
			auto* mlBtn = new wxButton(this, wxID_ANY, "mlpack KMeans");
			row1->Add(allBtn, 0, wxRIGHT, 6);
			row1->Add(llmBtn, 0, wxRIGHT, 6);
			row1->Add(cvBtn, 0, wxRIGHT, 6);
			row1->Add(vecBtn, 0, wxRIGHT, 6);
			row1->Add(mlBtn, 0);
			root->Add(row1, 0, wxEXPAND | wxALL, 6);

			auto* row2 = new wxBoxSizer(wxHORIZONTAL);
			ggufPathIn_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize);
			ggufPathIn_->SetHint("Optional: path to a .gguf model file to inspect tensor/vocab metadata");
			auto* browseBtn = new wxButton(this, wxID_ANY, "Browse .gguf...");
			row2->Add(ggufPathIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row2->Add(browseBtn, 0);
			root->Add(row2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

#ifdef SHOWCASE_HAS_WHISPER
			auto* rowW1 = new wxBoxSizer(wxHORIZONTAL);
			rowW1->Add(new wxStaticText(this, wxID_ANY, "Whisper Model:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			whisperModelIn_ = new wxTextCtrl(this, wxID_ANY, detectWhisperModel());
			whisperModelIn_->SetHint("Path to ggml-tiny.en.bin / ggml-base.bin");
			auto* wModelBtn = new wxButton(this, wxID_ANY, "Browse .bin...");
			rowW1->Add(whisperModelIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			rowW1->Add(wModelBtn, 0);
			root->Add(rowW1, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			auto* rowW2 = new wxBoxSizer(wxHORIZONTAL);
			rowW2->Add(new wxStaticText(this, wxID_ANY, "Audio (.wav):"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			whisperAudioIn_ = new wxTextCtrl(this, wxID_ANY, "");
			whisperAudioIn_->SetHint("Select a .wav file (auto-resampled to 16 kHz mono) to transcribe");
			auto* wAudioBtn = new wxButton(this, wxID_ANY, "Browse Audio...");
			auto* wRunBtn = new wxButton(this, wxID_ANY, "Transcribe (Whisper)");
			rowW2->Add(whisperAudioIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			rowW2->Add(wAudioBtn, 0, wxRIGHT, 6);
			rowW2->Add(wRunBtn, 0);
			root->Add(rowW2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			wModelBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				wxFileDialog dlg(this, "Select Whisper GGML Model", "", "", "Whisper models (*.bin)|*.bin|All files (*.*)|*.*",
					wxFD_OPEN | wxFD_FILE_MUST_EXIST);
				if (dlg.ShowModal() == wxID_OK) whisperModelIn_->SetValue(dlg.GetPath());
			});
			wAudioBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				wxFileDialog dlg(this, "Select WAV Audio for Whisper", "", "", "WAV audio (*.wav)|*.wav|All files (*.*)|*.*",
					wxFD_OPEN | wxFD_FILE_MUST_EXIST);
				if (dlg.ShowModal() == wxID_OK) whisperAudioIn_->SetValue(dlg.GetPath());
			});
			wRunBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				out_->SetValue(wxString::FromUTF8(runWhisperTranscribe()));
			});
#endif

			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			root->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			browseBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				wxFileDialog dlg(this, "Select GGUF Model", "", "", "GGUF models (*.gguf)|*.gguf|All files (*.*)|*.*",
					wxFD_OPEN | wxFD_FILE_MUST_EXIST);
				if (dlg.ShowModal() == wxID_OK) ggufPathIn_->SetValue(dlg.GetPath());
			});
			allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAll(); });
			llmBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runRuntimeInfo())); });
			cvBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runOpenCvDemo())); });
			vecBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runVectorDemo())); });
			mlBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runMlpackDemo())); });

			runAll();
		}

	private:
		void runAll() {
			std::ostringstream ss;
			ss << runRuntimeInfo() << "\n"
			   << runOpenCvDemo() << "\n"
			   << runVectorDemo() << "\n"
			   << runMlpackDemo();
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		std::string runRuntimeInfo() const {
			std::ostringstream ss;
			ss << "=== AI Runtimes ===\n";
#ifdef SHOWCASE_HAS_LLAMA
			llama_backend_init();
			ss << "[llama.cpp] system: " << llama_print_system_info() << "\n";
			const std::string gguf = std::string(ggufPathIn_->GetValue().utf8_string());
			if (!gguf.empty()) {
				llama_model_params mparams = llama_model_default_params();
				mparams.vocab_only = true;
				llama_model* model = llama_model_load_from_file(gguf.c_str(), mparams);
				if (model) {
					const llama_vocab* vocab = llama_model_get_vocab(model);
					ss << "[llama.cpp] loaded vocab_only OK, n_vocab="
					   << (vocab ? llama_vocab_n_tokens(vocab) : 0) << "\n";
					llama_model_free(model);
				}
				else {
					ss << "[llama.cpp] could not open GGUF: " << gguf << "\n";
				}
			}
			llama_backend_free();
#else
			ss << "[llama.cpp] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_WHISPER
			ss << "[whisper.cpp] system: " << showcase::whisperSystemInfo() << "\n";
#else
			ss << "[whisper.cpp] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_ORT
			try {
				ss << "[ONNX Runtime] version: " << OrtGetApiBase()->GetVersionString() << "\n";
				const auto providers = Ort::GetAvailableProviders();
				ss << "[ONNX Runtime] providers (" << providers.size() << "): ";
				for (size_t i = 0; i < providers.size(); ++i) {
					if (i > 0) ss << ", ";
					ss << providers[i];
				}
				ss << "\n";
			} catch (const std::exception& ex) {
				ss << "[ONNX Runtime] error: " << ex.what() << "\n";
			}
#else
			ss << "[ONNX Runtime] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runOpenCvDemo() const {
			std::ostringstream ss;
			ss << "=== OpenCV Vision Pipeline ===\n";
#ifdef SHOWCASE_HAS_OPENCV
			const auto t0 = std::chrono::steady_clock::now();
			cv::Mat img(512, 512, CV_8UC1, cv::Scalar(16));
			cv::circle(img, cv::Point(256, 256), 140, cv::Scalar(220), 6);
			cv::rectangle(img, cv::Rect(90, 90, 120, 120), cv::Scalar(180), -1);
			cv::Mat blurred, edges;
			cv::GaussianBlur(img, blurred, cv::Size(5, 5), 1.2);
			cv::Canny(blurred, edges, 50.0, 150.0);
			std::vector<std::vector<cv::Point>> contours;
			cv::findContours(edges, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
			const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
			ss << "[OpenCV " << CV_VERSION << "] 512x512 Blur+Canny+FindContours -> "
			   << contours.size() << " contours, edge_pixels=" << cv::countNonZero(edges)
			   << " in " << us << " us\n";
#else
			ss << "[OpenCV] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runVectorDemo() const {
			std::ostringstream ss;
			ss << "=== Vector Indexing (hnswlib & USearch) ===\n";
			constexpr int dim = 32;
			constexpr size_t nVecs = 500;
			std::vector<float> vecs(nVecs * dim);
			for (size_t i = 0; i < nVecs; ++i) {
				for (int d = 0; d < dim; ++d) {
					vecs[i * dim + d] = std::sin(static_cast<float>((i + 1) * (d + 3)) * 0.13f);
				}
			}
			std::vector<float> query = { vecs.begin() + 42 * dim, vecs.begin() + 43 * dim };

#ifdef SHOWCASE_HAS_HNSWLIB
			{
				const auto t0 = std::chrono::steady_clock::now();
				hnswlib::L2Space space(dim);
				hnswlib::HierarchicalNSW<float> index(&space, nVecs, 16, 100);
				for (size_t i = 0; i < nVecs; ++i) {
					index.addPoint(&vecs[i * dim], static_cast<hnswlib::labeltype>(i));
				}
				auto res = index.searchKnn(query.data(), 3);
				const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
				ss << "[hnswlib] indexed " << nVecs << "x" << dim << "D + 3-NN query in " << us << " us -> top hits: ";
				while (!res.empty()) {
					ss << "#" << res.top().second << "(d2=" << res.top().first << ") ";
					res.pop();
				}
				ss << "\n";
			}
#else
			ss << "[hnswlib] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_USEARCH
			{
				const auto t0 = std::chrono::steady_clock::now();
				auto metric = unum::usearch::metric_punned_t::builtin(dim, unum::usearch::metric_kind_t::l2sq_k, unum::usearch::scalar_kind_t::f32_k);
				auto index = unum::usearch::index_dense_gt<>::make(metric);
				index.reserve(nVecs);
				for (size_t i = 0; i < nVecs; ++i) {
					index.add(static_cast<unum::usearch::default_key_t>(i), &vecs[i * dim]);
				}
				auto matches = index.search(query.data(), 3);
				const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
				ss << "[USearch] indexed " << nVecs << "x" << dim << "D + 3-NN in " << us << " us -> found " << matches.size()
				   << " nearest key=" << (matches.size() > 0 ? matches[0].member.key : 0) << "\n";
			}
#else
			ss << "[USearch] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runMlpackDemo() const {
			std::ostringstream ss;
			ss << "=== mlpack Machine Learning ===\n";
#ifdef SHOWCASE_HAS_MLPACK
			arma::mat data(2, 6);
			data = { { 1.0, 1.2, 0.8, 10.0, 10.3, 9.8 },
			         { 1.1, 0.9, 1.3, 10.2,  9.9, 10.1 } };
			arma::Row<size_t> assignments;
			arma::mat centroids;
			mlpack::KMeans<> km;
			km.Cluster(data, 2, assignments, centroids);
			ss << "[mlpack] KMeans(k=2) assignments: ";
			for (arma::uword i = 0; i < assignments.n_elem; ++i) ss << assignments[i] << " ";
			ss << "\nCentroids:\n(" << centroids(0, 0) << ", " << centroids(1, 0) << ") and ("
			   << centroids(0, 1) << ", " << centroids(1, 1) << ")\n";
#else
			ss << "[mlpack] not enabled/installed\n";
#endif
			return ss.str();
		}

#ifdef SHOWCASE_HAS_WHISPER
		static wxString detectWhisperModel() {
			wxFileName exePath(wxStandardPaths::Get().GetExecutablePath());
			const wxString exeDir = exePath.GetPath();
			const wxString names[] = { "ggml-tiny.en.bin", "ggml-base.bin", "ggml-small.en.bin" };
			for (const auto& n : names) {
				const wxString p1 = exeDir + wxFILE_SEP_PATH + "models" + wxFILE_SEP_PATH + n;
				if (wxFileExists(p1)) return p1;
			}
			wxString envRoot;
			if (wxGetEnv("VC_WHISPER_CPP", &envRoot) && !envRoot.empty()) {
				for (const auto& n : names) {
					const wxString p2 = envRoot + wxFILE_SEP_PATH + "models" + wxFILE_SEP_PATH + n;
					if (wxFileExists(p2)) return p2;
				}
			}
			return exeDir + wxFILE_SEP_PATH + "models" + wxFILE_SEP_PATH + "ggml-tiny.en.bin";
		}

		static bool loadWavAs16kMono(const std::string& path, std::vector<float>& pcmOut, std::string& errOut) {
			std::ifstream f(path, std::ios::binary);
			if (!f) { errOut = "Cannot open WAV file."; return false; }
			auto rd16 = [&](uint16_t& v) { return static_cast<bool>(f.read(reinterpret_cast<char*>(&v), 2)); };
			auto rd32 = [&](uint32_t& v) { return static_cast<bool>(f.read(reinterpret_cast<char*>(&v), 4)); };

			char riff[4] = {};
			uint32_t riffSize = 0;
			char wave[4] = {};
			if (!f.read(riff, 4) || !rd32(riffSize) || !f.read(wave, 4) ||
				std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(wave, "WAVE", 4) != 0) {
				errOut = "Not a valid RIFF/WAVE file.";
				return false;
			}

			uint16_t audioFmt = 0, channels = 0, bitsPerSample = 0;
			uint32_t sampleRate = 0;
			std::vector<uint8_t> dataBytes;
			while (f) {
				char cid[4] = {};
				uint32_t csize = 0;
				if (!f.read(cid, 4) || !rd32(csize)) break;
				if (std::memcmp(cid, "fmt ", 4) == 0 && csize >= 16) {
					uint16_t blockAlign = 0;
					uint32_t byteRate = 0;
					rd16(audioFmt);
					rd16(channels);
					rd32(sampleRate);
					rd32(byteRate);
					rd16(blockAlign);
					rd16(bitsPerSample);
					if (csize > 16) f.seekg(static_cast<std::streamoff>(csize - 16), std::ios::cur);
				} else if (std::memcmp(cid, "data", 4) == 0) {
					dataBytes.resize(csize);
					f.read(reinterpret_cast<char*>(dataBytes.data()), static_cast<std::streamsize>(csize));
					break;
				} else {
					f.seekg(static_cast<std::streamoff>(csize + (csize & 1u)), std::ios::cur);
				}
			}

			if (dataBytes.empty() || channels == 0 || sampleRate == 0 || (audioFmt != 1 && audioFmt != 3)) {
				errOut = "Unsupported WAV format (requires PCM or IEEE float).";
				return false;
			}

			const size_t bytesPerSample = bitsPerSample / 8;
			if (bytesPerSample == 0) { errOut = "Invalid bitsPerSample."; return false; }
			const size_t frames = dataBytes.size() / (bytesPerSample * channels);
			std::vector<float> mono(frames, 0.0f);
			for (size_t i = 0; i < frames; ++i) {
				double acc = 0.0;
				for (uint16_t c = 0; c < channels; ++c) {
					const uint8_t* p = &dataBytes[(i * channels + c) * bytesPerSample];
					double s = 0.0;
					if (audioFmt == 3 && bitsPerSample == 32) {
						float fv = 0.0f;
						std::memcpy(&fv, p, 4);
						s = fv;
					} else if (bitsPerSample == 16) {
						int16_t iv = 0;
						std::memcpy(&iv, p, 2);
						s = static_cast<double>(iv) / 32768.0;
					} else if (bitsPerSample == 8) {
						s = (static_cast<double>(p[0]) - 128.0) / 128.0;
					} else if (bitsPerSample == 32) {
						int32_t iv = 0;
						std::memcpy(&iv, p, 4);
						s = static_cast<double>(iv) / 2147483648.0;
					}
					acc += s;
				}
				mono[i] = static_cast<float>(acc / static_cast<double>(channels));
			}

			if (sampleRate == 16000) {
				pcmOut = std::move(mono);
				return true;
			}
			const double ratio = static_cast<double>(sampleRate) / 16000.0;
			const size_t outFrames = static_cast<size_t>(static_cast<double>(frames) / ratio);
			pcmOut.resize(outFrames);
			for (size_t i = 0; i < outFrames; ++i) {
				const double srcPos = static_cast<double>(i) * ratio;
				const size_t idx0 = static_cast<size_t>(srcPos);
				const size_t idx1 = (idx0 + 1 < frames) ? (idx0 + 1) : idx0;
				const double frac = srcPos - static_cast<double>(idx0);
				pcmOut[i] = static_cast<float>(mono[idx0] * (1.0 - frac) + mono[idx1] * frac);
			}
			return true;
		}

		std::string runWhisperTranscribe() const {
			std::ostringstream ss;
			ss << "=== Whisper Speech-to-Text ===\n";
			const std::string modelPath = whisperModelIn_ ? whisperModelIn_->GetValue().ToStdString() : std::string();
			const std::string audioPath = whisperAudioIn_ ? whisperAudioIn_->GetValue().ToStdString() : std::string();
			if (modelPath.empty() || !wxFileExists(modelPath)) {
				ss << "Model file not found: " << modelPath << "\n";
				return ss.str();
			}
			if (audioPath.empty() || !wxFileExists(audioPath)) {
				ss << "Audio WAV file not found: " << audioPath << "\n";
				return ss.str();
			}
			std::vector<float> pcm;
			std::string wavErr;
			if (!loadWavAs16kMono(audioPath, pcm, wavErr)) {
				ss << "Audio load error: " << wavErr << "\n";
				return ss.str();
			}
			ss << showcase::whisperTranscribePcm(modelPath, pcm);
			return ss.str();
		}
#endif

		wxColour accent_;
		wxFont mono_;
		wxTextCtrl* ggufPathIn_ = nullptr;
#ifdef SHOWCASE_HAS_WHISPER
		wxTextCtrl* whisperModelIn_ = nullptr;
		wxTextCtrl* whisperAudioIn_ = nullptr;
#endif
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::AiMlUI
