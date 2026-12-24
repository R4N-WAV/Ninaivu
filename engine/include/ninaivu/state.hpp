// Persistent state chunk "NNV1" (§12.2). Little-endian, transactional decode, no SDK dependency.
#pragma once
#include "params.hpp"
#include "voicing.hpp"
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
    SoundMode sound = SoundMode::Updated;  // part of the sound, never a host parameter
    static Snapshot defaults();            // a new instance: registry defaults, updated sound
};

inline constexpr uint32_t kStateMagic = 0x3156'4E4Eu; // bytes 'N','N','V','1'
inline constexpr uint32_t kStateSchema = 1;
// Reserved record in the parameter list: the sound version (0 legacy, 1 updated, 2 studio). v0.1.0 readers skip unknown
// IDs (and play Legacy); v0.2.0 readers refuse a chunk with 2 and keep what they had. A
// chunk without it was written by v0.1.0 and decodes as Legacy. Host parameter IDs are small decimals, never this.
inline constexpr uint32_t kSoundRecordId = 0x4E4E'5602u;
inline constexpr uint32_t kStateMaxCount = 256;
inline constexpr size_t kStateMaxBytes = 64 * 1024;

std::vector<uint8_t> encodeState(const Snapshot& s);
// hasSoundRecord (optional): whether the chunk carried a sound version.
// Returns false (and leaves `out` untouched) for truncated, oversized, malformed or nonfinite data.
bool decodeState(const uint8_t* data, size_t size, Snapshot& out);

} // namespace nnv
