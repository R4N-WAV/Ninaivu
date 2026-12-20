#pragma once
#include <string>
#include <vector>
namespace nnvtool {
struct Audio { double rate = 48000; std::vector<float> L, R; size_t frames() const { return L.size(); } };
bool writeWav(const std::string& path, const Audio& a);        // 32-bit float stereo
bool readWav(const std::string& path, Audio& a, std::string& err); // PCM16/24/32, float32; mono duplicated
}
