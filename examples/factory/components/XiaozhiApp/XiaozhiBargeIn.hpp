// SPDX-License-Identifier: MIT
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace esp_brookesia::apps {

// VAD can stay high through a pair of taps or a cough. Check the shape of
// 32 ms of post-AEC PCM independently of the AFE fetch block size.
struct XiaozhiSpeechEvidence {
    static constexpr size_t BLOCK = 512;
    static constexpr size_t DECIMATED = BLOCK / 4;
    static constexpr size_t REQUIRED_BLOCKS = 3; // 96 ms of periodic speech
    int16_t samples[BLOCK] = {};
    size_t fill = 0;
    size_t periodic = 0;
    uint32_t previous = 0;
    uint32_t onset = 0;
    bool sharp_onset = false;
    bool sharp_previous = false;

    constexpr void breakWindow()
    {
        fill = 0;
        previous = onset = 0;
        sharp_onset = sharp_previous = false;
    }

    constexpr void reset()
    {
        breakWindow();
        periodic = 0;
    }

    constexpr bool isImpact()
    {
        uint32_t total = 0, strongest = 0, clipped = 0, peak = 0;
        for (size_t i = 0; i < BLOCK; i += 64) {
            uint32_t part = 0;
            for (size_t j = 0; j < 64; ++j) {
                const int x = samples[i + j];
                const uint32_t magnitude = x < 0 ? -x : x;
                part += magnitude;
                if (magnitude > peak) {
                    peak = magnitude;
                }
                clipped += magnitude >= 32000;
            }
            total += part;
            if (part > strongest) {
                strongest = part;
            }
        }
        // A knock can leave a periodic mechanical ring. Look for a sharp
        // onset followed by two steep drops across three adjacent windows.
        const uint32_t mean = total / BLOCK;
        const bool decaying = sharp_onset && onset * 2 > previous * 3 &&
                              previous * 2 > mean * 3 && onset > 3 * mean;
        onset = previous;
        previous = mean;
        sharp_onset = sharp_previous;
        sharp_previous = mean >= 700 && peak * 2 >= mean * 7;
        return decaying || clipped >= BLOCK / 8 || (strongest > 64 * 1200 && strongest * 2 > total);
    }

    constexpr bool isPeriodic() const
    {
        // Average to 4 kHz, remove DC, then look for a repeating waveform
        // (roughly 75-400 Hz). Scaling bounds the int32 dot products.
        int16_t x[DECIMATED] = {};
        int32_t sum = 0;
        for (size_t i = 0; i < DECIMATED; ++i) {
            const int16_t *p = samples + i * 4;
            x[i] = (p[0] + p[1] + p[2] + p[3]) / 128;
            sum += x[i];
        }
        const int32_t dc = sum / static_cast<int32_t>(DECIMATED);
        int32_t energy = 0;
        for (auto &value : x) {
            value -= dc;
            energy += value * value;
        }
        if (energy < static_cast<int32_t>(DECIMATED * 9)) {
            return false;
        }
        for (size_t lag = 10; lag <= 53; ++lag) {
            int32_t dot = 0, power = 0;
            for (size_t i = lag; i < DECIMATED; ++i) {
                const int a = x[i], b = x[i - lag];
                dot += a * b;
                power += a * a + b * b;
            }
            // Both sides must carry energy. Avoid normalizing a tiny tail.
            if (power >= energy / 2 && 2.0f * dot > 0.58f * power) {
                return true;
            }
        }
        return false;
    }

    constexpr bool add(const int16_t *pcm, size_t count)
    {
        for (size_t i = 0; i < count; ++i) {
            samples[fill++] = pcm[i];
            if (fill == BLOCK) {
                fill = 0;
                if (isImpact()) {
                    return false;
                }
                if (isPeriodic()) {
                    ++periodic;
                }
            }
        }
        return true;
    }
};

// Runs on the AFE fetch task. Durations are measured in 16 kHz samples, starting
// only after the input task observes non-silent ES8311 playback reference.
struct XiaozhiBargeIn {
    static constexpr size_t RATE = 16000;
    static constexpr size_t GUARD = RATE * 600 / 1000;
    static constexpr size_t CONFIRM = RATE * 300 / 1000;
    static constexpr size_t MAX_PAUSE = RATE * 80 / 1000;
    static constexpr uint32_t MIN_MEAN = 200;

    size_t elapsed = 0;
    uint32_t level = MIN_MEAN;
    uint32_t startup_sum = 0;
    size_t voiced = 0;
    size_t paused = 0;
    size_t holdoff = 0;
    XiaozhiSpeechEvidence evidence;
    enum class Rejection { None, Impact, NoVoicing };
    Rejection rejection = Rejection::None;

    constexpr void resetCandidate()
    {
        voiced = paused = 0;
        evidence.reset();
    }

    constexpr bool update(bool speech, uint32_t mean, const int16_t *pcm, size_t count)
    {
        rejection = Rejection::None;
        if (elapsed < GUARD) {
            startup_sum += mean * count;
            elapsed += count;
            if (elapsed >= GUARD) {
                // Measure post-AEC audio in the same gain domain as the decision.
                const uint32_t floor = 2 * (startup_sum / elapsed);
                level = floor < MIN_MEAN ? MIN_MEAN : floor;
            }
            return false;
        }

        if (holdoff) {
            holdoff = count >= holdoff ? 0 : holdoff - count;
            return false;
        }
        if (!speech || mean < level) {
            // Never splice a pitch window across a gap.
            evidence.breakWindow();
            if (voiced && (paused += count) > MAX_PAUSE) {
                resetCandidate();
            }
            return false;
        }
        if (!evidence.add(pcm, count)) {
            resetCandidate();
            holdoff = RATE * 120 / 1000;
            rejection = Rejection::Impact;
            return false;
        }
        voiced += count;
        if (voiced < CONFIRM) {
            return false;
        }
        const bool confirmed = evidence.periodic >= XiaozhiSpeechEvidence::REQUIRED_BLOCKS;
        resetCandidate();
        if (!confirmed) {
            rejection = Rejection::NoVoicing;
        }
        return confirmed;
    }
};

// Compare the last 256 ms of cleaned speech to recent DAC audio at 2 kHz.
// Searching multiple delays accounts for AFE buffering and acoustic delay.
// Store samples scaled to +/-1024 to keep all 512-sample dot products in int32.
struct XiaozhiEchoCheck {
    static constexpr int DECIMATION = 8;
    static constexpr size_t HISTORY = 1600;
    static constexpr size_t WINDOW = 512;
    static constexpr float ECHO_SCORE = 0.32f * 0.32f;

    int16_t reference[HISTORY] = {};
    int16_t snapshot[HISTORY] = {};
    int16_t speech[WINDOW] = {};
    size_t write = 0;
    size_t used = 0;
    int32_t partial = 0;
    size_t phase = 0;

    constexpr void resetReference()
    {
        write = used = phase = 0;
        partial = 0;
    }

    constexpr void append(const int16_t *mr, size_t frames)
    {
        for (size_t i = 0; i < frames; ++i) {
            partial += mr[2 * i + 1];
            if (++phase == DECIMATION) {
                reference[write] = static_cast<int16_t>(partial / (32 * DECIMATION));
                write = (write + 1) % HISTORY;
                if (used < HISTORY) {
                    ++used;
                }
                partial = 0;
                phase = 0;
            }
        }
    }

    // Copy under the output lock, then release it before computing the score.
    constexpr size_t capture(const int16_t *cache, size_t capacity, size_t end)
    {
        size_t pos = (end + capacity - WINDOW * DECIMATION) % capacity;
        for (size_t i = 0; i < WINDOW; ++i) {
            int32_t sum = 0;
            for (size_t j = 0; j < DECIMATION; ++j) {
                sum += cache[pos];
                pos = (pos + 1) % capacity;
            }
            speech[i] = static_cast<int16_t>(sum / (32 * DECIMATION));
        }
        for (size_t i = 0; i < used; ++i) {
            snapshot[i] = reference[(write + HISTORY - used + i) % HISTORY];
        }
        return used;
    }

    // Squared normalized correlation also catches inverted copies of playback.
    constexpr float score(size_t length) const
    {
        int32_t energy = 0;
        for (size_t i = 0; i < WINDOW; ++i) {
            energy += speech[i] * speech[i];
        }
        if (energy == 0 || length < WINDOW) {
            return 1.0f;
        }
        float best = 0;
        for (size_t offset = 0; offset + WINDOW <= length; ++offset) {
            int32_t dot = 0;
            int32_t power = 0;
            for (size_t i = 0; i < WINDOW; ++i) {
                const int32_t ref = snapshot[offset + i];
                dot += ref * speech[i];
                power += ref * ref;
            }
            if (power > 0) {
                const float ratio = (static_cast<float>(dot) * dot) /
                                    (static_cast<float>(energy) * power);
                if (ratio > best) {
                    best = ratio;
                }
            }
        }
        return best;
    }
};

} // namespace esp_brookesia::apps
