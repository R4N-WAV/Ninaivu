// Persistent state chunk "NNV1" (§12.2). Little-endian, transactional decode, no SDK dependency.
#pragma once
#include "params.hpp"
#include "space.hpp"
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
    SoundMode sound = kCurrentSound;  // part of the sound, never a host parameter
    SpaceSettings space{};            // only meaningful (and only written) with SoundMode::Space
    static Snapshot defaults();            // a new instance: registry defaults, current sound
};

inline constexpr uint32_t kStateMagic = 0x3156'4E4Eu; // bytes 'N','N','V','1'
inline constexpr uint32_t kStateSchema = 1;
// Reserved record in the parameter list: the sound version (0 legacy, 1 updated, 2 studio, 3 space). v0.1.0 readers skip unknown
// IDs (and play Legacy); readers refuse a chunk with a version they do not know and keep what they had. A
// chunk without it was written by v0.1.0 and decodes as Legacy. Host parameter IDs are small decimals, never this.
inline constexpr uint32_t kSoundRecordId = 0x4E4E'5602u;
// Space settings, written after the version and only with version 3; missing ones are neutral. In a chunk of an older
// version they are ignored (their readers skip unknown IDs), so an old project can never pick them up.
inline constexpr uint32_t kSpaceSplitId = 0x4E4E'5603u, kSpaceTrimId = 0x4E4E'5604u, kSpaceLawId = 0x4E4E'5605u,
                          kSpaceMoveId = 0x4E4E'5606u;
inline constexpr uint32_t kStateMaxCount = 256;
inline constexpr size_t kStateMaxBytes = 64 * 1024;

std::vector<uint8_t> encodeState(const Snapshot& s);
// hasSoundRecord (optional): whether the chunk carried a sound version.
// Returns false (and leaves `out` untouched) for truncated, oversized, malformed or nonfinite data.
bool decodeState(const uint8_t* data, size_t size, Snapshot& out);

} // namespace nnv
