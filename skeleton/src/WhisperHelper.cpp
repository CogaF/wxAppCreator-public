#include "WhisperHelper.h"

#include <chrono>
#include <cstdint>
#include <sstream>

#if defined(APP_WITH_WHISPER_CPP) && __has_include(<whisper.h>) && !defined(_M_IX86)
#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif
#include <whisper.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#define WHISPER_HELPER_ENABLED 1
#endif

namespace showcase {

bool whisperIsAvailable() {
#ifdef WHISPER_HELPER_ENABLED
	return true;
#else
	return false;
#endif
}

std::string whisperSystemInfo() {
#ifdef WHISPER_HELPER_ENABLED
	const char* info = whisper_print_system_info();
	return info ? std::string(info) : std::string();
#else
	return "not enabled/installed";
#endif
}

std::string whisperTranscribePcm(const std::string& modelPath, const std::vector<float>& pcm) {
#ifdef WHISPER_HELPER_ENABLED
	std::ostringstream ss;
	const auto t0 = std::chrono::steady_clock::now();
	whisper_context_params cparams = whisper_context_default_params();
	whisper_context* ctx = whisper_init_from_file_with_params(modelPath.c_str(), cparams);
	if (!ctx) {
		ss << "whisper_init_from_file_with_params failed for: " << modelPath << "\n";
		return ss.str();
	}
	whisper_full_params wparams = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
	wparams.print_progress = false;
	wparams.print_realtime = false;
	wparams.print_timestamps = false;
	wparams.language = "en";
	if (whisper_full(ctx, wparams, pcm.data(), static_cast<int>(pcm.size())) != 0) {
		whisper_free(ctx);
		ss << "whisper_full failed.\n";
		return ss.str();
	}
	const int nSeg = whisper_full_n_segments(ctx);
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	ss << "Samples (16kHz mono): " << pcm.size() << " (" << (static_cast<double>(pcm.size()) / 16000.0) << " s)\n"
	   << "Segments: " << nSeg << " | Elapsed: " << ms << " ms\n\n";
	for (int i = 0; i < nSeg; ++i) {
		const int64_t tStart = whisper_full_get_segment_t0(ctx, i) * 10;
		const int64_t tEnd = whisper_full_get_segment_t1(ctx, i) * 10;
		const char* txt = whisper_full_get_segment_text(ctx, i);
		ss << "[" << (tStart / 1000.0) << "s -> " << (tEnd / 1000.0) << "s] " << (txt ? txt : "") << "\n";
	}
	whisper_free(ctx);
	return ss.str();
#else
	(void)modelPath;
	(void)pcm;
	return "whisper.cpp not enabled/installed\n";
#endif
}

} // namespace showcase
