/*
 * Derived from 78/xiaozhi-esp32 (MIT).
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "XiaozhiBargeIn.hpp"
#include "esp_afe_sr_models.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "model_path.h"

namespace esp_brookesia::apps {

/**
 * ES8311 microphone and DAC reference (16 kHz, signed 16-bit, interleaved).
 * WakeNet, local VAD and 60 ms mono uplink frames share the post-AEC audio.
 */
class XiaozhiAudioProcessor {
public:
    static constexpr uint32_t SAMPLE_RATE = 16000;
    static constexpr size_t INPUT_CHANNELS = 2;
    static constexpr size_t PCM_FRAME_SAMPLES = 960;

    using WakeWordCallback = std::function<void(const std::string &wake_word)>;
    using PcmFrameCallback =
        std::function<void(const int16_t *pcm, size_t sample_count)>;
    using BargeInCallback = std::function<bool(uint32_t turn)>;
    using VadCallback = std::function<void(bool speaking)>;

    XiaozhiAudioProcessor();
    ~XiaozhiAudioProcessor();

    XiaozhiAudioProcessor(const XiaozhiAudioProcessor &) = delete;
    XiaozhiAudioProcessor &operator=(const XiaozhiAudioProcessor &) = delete;

    bool initialize();
    bool shutdown();

    /** Feed frame_count microphone/reference pairs into the AFE. */
    bool feed(const int16_t *interleaved_pcm, size_t frame_count);

    bool enableWakeWord(bool enable);
    bool enableVoiceProcessing(bool enable, bool replay_speech = false);
    void setPlaybackTurn(uint32_t turn) { playback_turn_.store(turn); }
    void setBargeInCallback(BargeInCallback callback);

    /**
     * Raise the wake word threshold while the device is speaking, so speaker echo
     * of a TTS sentence that contains the wake phrase does not retrigger it; false restores
     * the model default.
     */
    bool setWakeWordStrict(bool strict);

    bool isReady() const;

    /** Number of frames per channel preferred by one AFE feed call. */
    size_t getFeedFrames() const;

    /** Move the most recent two seconds of WakeNet output into pcm. */
    bool takeWakeWordPcm(std::vector<int16_t> &pcm, size_t limit = WAKE_WORD_CACHE_SAMPLES);

    void setWakeWordCallback(WakeWordCallback callback);
    void setPcmFrameCallback(PcmFrameCallback callback);
    void setVadCallback(VadCallback callback);

private:
    static constexpr EventBits_t EVENT_WAKE_WORD_ENABLED = 1U << 0;
    static constexpr EventBits_t EVENT_VOICE_ENABLED = 1U << 1;
    static constexpr EventBits_t EVENT_SHUTDOWN = 1U << 2;
    static constexpr EventBits_t EVENT_TASK_EXITED = 1U << 3;
    static constexpr EventBits_t EVENT_ACTIVE =
        EVENT_WAKE_WORD_ENABLED | EVENT_VOICE_ENABLED;

    static constexpr uint32_t FETCH_TIMEOUT_MS = 250;
    // WakeNet accepts 0.4 to 0.9999; a spoken wake word still clears this during playback.
    static constexpr float STRICT_WAKE_WORD_THRESHOLD = 0.85f;
    static constexpr uint32_t PROCESS_TASK_STACK_SIZE = 8 * 1024;
    static constexpr UBaseType_t PROCESS_TASK_PRIORITY = 3;
    static constexpr size_t WAKE_WORD_CACHE_SAMPLES = SAMPLE_RATE * 2;

    mutable SemaphoreHandle_t lifecycle_mutex_ = nullptr;
    mutable SemaphoreHandle_t afe_mutex_ = nullptr;
    mutable SemaphoreHandle_t input_mutex_ = nullptr;
    mutable SemaphoreHandle_t output_mutex_ = nullptr;
    mutable SemaphoreHandle_t callback_mutex_ = nullptr;

    EventGroupHandle_t event_group_ = nullptr;
    TaskHandle_t processing_task_ = nullptr;

    srmodel_list_t *models_ = nullptr;
    const esp_afe_sr_iface_t *afe_iface_ = nullptr;
    esp_afe_sr_data_t *afe_data_ = nullptr;
    bool strict_wake_word_ = false; // Guarded by afe_mutex_

    std::atomic<bool> ready_{false};
    std::atomic<bool> shutting_down_{false};
    std::atomic<size_t> feed_frames_{0};

    std::vector<std::string> wake_words_;
    std::string wakenet_model_name_;
    std::vector<int16_t> input_buffer_;
    std::vector<int16_t> output_buffer_;
    std::vector<int16_t> wake_word_cache_;
    size_t wake_word_cache_size_ = 0;
    size_t wake_word_cache_write_ = 0;
    std::array<int16_t, PCM_FRAME_SAMPLES> callback_frame_{};
    std::atomic<bool> vad_speaking_{false};

    // Control selects a turn. Only the feed task can confirm its digital reference.
    std::atomic<uint32_t> playback_turn_{0};
    std::atomic<uint32_t> reference_turn_{0};
    uint32_t input_turn_ = 0;
    size_t reference_samples_ = 0;
    size_t checked_samples_ = 0;

    // Only the AFE fetch task advances speech detection and the history window.
    uint32_t detection_turn_ = 0;
    XiaozhiBargeIn gate_;
    // Feed writes reference history under output_mutex_. Only fetch uses the snapshot.
    XiaozhiEchoCheck echo_;
    size_t replay_samples_ = 0;
    std::atomic<bool> replay_speech_{false};
    BargeInCallback barge_in_callback_;
    WakeWordCallback wake_word_callback_;
    PcmFrameCallback pcm_frame_callback_;
    VadCallback vad_callback_;

    bool createAfe();
    void releaseResources();
    void resetIfInactive();
    void cacheWakeWordPcm(const afe_fetch_result_t *result);
    void checkReference(const int16_t *pcm, size_t frames);
    bool detectInterruption(const afe_fetch_result_t *result);
    void handlePcm(const int16_t *pcm, size_t sample_count);
    void handleWakeWord(const afe_fetch_result_t *result);
    void handleVoice(const afe_fetch_result_t *result);
    void processingLoop();

    WakeWordCallback copyWakeWordCallback() const;
    PcmFrameCallback copyPcmFrameCallback() const;
    VadCallback copyVadCallback() const;

    static void processingTaskEntry(void *arg);
};

} // namespace esp_brookesia::apps
