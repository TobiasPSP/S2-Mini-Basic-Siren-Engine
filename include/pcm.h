#pragma once
#include <stdint.h>

namespace pcm {
constexpr uint64_t nextBoundary(uint64_t transmitted_frames, uint32_t clip_frames) {
    return transmitted_frames - transmitted_frames % clip_frames + clip_frames;
}

// The output frame number includes silence. The cursor identifies the next frame in flash.
template <uint32_t Block_frames>
void fillStereo(int16_t (&out)[Block_frames * 2], const uint8_t *clip, uint32_t clip_frames,
                uint32_t &cursor_frames, uint64_t &submitted_frames, uint64_t limit_frames, int divisor) {
    for (uint32_t frame = 0; frame < Block_frames; ++frame) {
        int16_t sample = 0;
        if (submitted_frames < limit_frames) {
            const auto *bytes = clip + cursor_frames * 2;
            sample = int16_t(uint16_t(bytes[0]) | (uint16_t(bytes[1]) << 8)) / divisor;
            if (++cursor_frames == clip_frames) cursor_frames = 0;
        }
        out[frame * 2] = out[frame * 2 + 1] = sample;
        ++submitted_frames;
    }
}
}
