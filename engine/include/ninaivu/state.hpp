// Persistent state chunk "NNV1" (§12.2). Little-endian, transactional decode, no SDK dependency.
#pragma once
#include "params.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nnv {

struct UiState {
    double scale = 1.0;      // editor scale factor
    uint32_t bankFocus = 0;  // last viewed cartridge bank
};

struct Snapshot {
    std::array<double, kNumParams> norm{}; // dense index order
    UiState ui{};
    bool hasUi = false;
    static Snapshot defaults();
};

inline constexpr uint32_t kStateMagic = 0x3156'4E4Eu; // bytes 'N','N','V','1'
inline constexpr uint32_t kStateSchema = 1;
inline constexpr uint32_t kStateMaxCount = 256;
inline constexpr size_t kStateMaxBytes = 64 * 1024;

std::vector<uint8_t> encodeState(const Snapshot& s);
// Returns false (and leaves `out` untouched) for truncated, oversized, malformed or nonfinite data.
bool decodeState(const uint8_t* data, size_t size, Snapshot& out);

} // namespace nnv
