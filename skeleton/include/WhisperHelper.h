#pragma once

#include <string>
#include <vector>

namespace showcase {

bool whisperIsAvailable();
std::string whisperSystemInfo();
std::string whisperTranscribePcm(const std::string& modelPath, const std::vector<float>& pcm);

} // namespace showcase
