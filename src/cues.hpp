#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <android/log.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
#include <zlib.h>
#include "voice_asset.hpp"

class Cues {
    static constexpr unsigned kSamples = cjfx_embedded::kVoiceSampleCount;
    static constexpr unsigned kSampleRate = cjfx_embedded::kVoiceSampleRate;
    static constexpr unsigned kPcmBytes = kSamples * sizeof(int16_t);

    SLObjectItf engine_ = nullptr;
    SLObjectItf mix_ = nullptr;
    SLObjectItf player_ = nullptr;
    SLEngineItf api_ = nullptr;
    SLPlayItf play_ = nullptr;
    SLVolumeItf volume_ = nullptr;
    SLAndroidSimpleBufferQueueItf queue_ = nullptr;
    bool initAttempted_ = false;
    bool voiceLoaded_ = false;
    int16_t sourcePcm_[kSamples]{};
    int16_t playbackPcm_[kSamples]{};

    static void logError(const char* message, SLresult result = SL_RESULT_SUCCESS) {
        __android_log_print(ANDROID_LOG_ERROR, "CJFX",
            "%s (OpenSL result=%d)", message, static_cast<int>(result));
    }

    static int base64Value(char c) {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    }

    static bool decodeBase64(std::vector<uint8_t>& out) {
        out.clear();
        unsigned accumulator = 0;
        int bits = 0;
        for (const char* p = cjfx_embedded::kVoicePcmDeflateB64; *p; ++p) {
            if (*p == '=') break;
            const int value = base64Value(*p);
            if (value < 0) continue;
            accumulator = (accumulator << 6) | static_cast<unsigned>(value);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                out.push_back(static_cast<uint8_t>((accumulator >> bits) & 0xffu));
            }
        }
        return !out.empty();
    }

    bool loadVoice(float requestedVolume) {
        if (!voiceLoaded_) {
            std::vector<uint8_t> compressed;
            if (!decodeBase64(compressed)) {
                logError("CJFX: embedded voice base64 decode failed");
                return false;
            }

            uLongf outputBytes = kPcmBytes;
            const int status = uncompress(
                reinterpret_cast<Bytef*>(sourcePcm_), &outputBytes,
                reinterpret_cast<const Bytef*>(compressed.data()),
                static_cast<uLong>(compressed.size()));
            if (status != Z_OK || outputBytes != kPcmBytes) {
                __android_log_print(ANDROID_LOG_ERROR, "CJFX",
                    "CJFX: embedded voice inflate failed status=%d bytes=%lu expected=%u",
                    status, static_cast<unsigned long>(outputBytes), kPcmBytes);
                return false;
            }
            voiceLoaded_ = true;
            __android_log_print(ANDROID_LOG_INFO, "CJFX",
                "CJFX: embedded voice loaded (%u samples at %u Hz)",
                kSamples, kSampleRate);
        }

        const float gain = std::clamp(requestedVolume / 1.85f, 0.5f, 1.35f);
        for (unsigned i = 0; i < kSamples; ++i) {
            const float sample = static_cast<float>(sourcePcm_[i]) * gain;
            playbackPcm_[i] = static_cast<int16_t>(
                std::clamp(sample, -32767.f, 32767.f));
        }
        return true;
    }

    void releaseObjects() {
        if (player_) { (*player_)->Destroy(player_); player_ = nullptr; }
        if (mix_) { (*mix_)->Destroy(mix_); mix_ = nullptr; }
        if (engine_) { (*engine_)->Destroy(engine_); engine_ = nullptr; }
        api_ = nullptr;
        play_ = nullptr;
        volume_ = nullptr;
        queue_ = nullptr;
    }

    bool init() {
        if (queue_ && play_) return true;
        if (initAttempted_) return false;
        initAttempted_ = true;

        SLresult result = slCreateEngine(&engine_, 0, nullptr, 0, nullptr, nullptr);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: slCreateEngine failed", result); releaseObjects(); return false; }
        result = (*engine_)->Realize(engine_, SL_BOOLEAN_FALSE);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: engine Realize failed", result); releaseObjects(); return false; }
        result = (*engine_)->GetInterface(engine_, SL_IID_ENGINE, &api_);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: engine interface failed", result); releaseObjects(); return false; }

        result = (*api_)->CreateOutputMix(api_, &mix_, 0, nullptr, nullptr);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: CreateOutputMix failed", result); releaseObjects(); return false; }
        result = (*mix_)->Realize(mix_, SL_BOOLEAN_FALSE);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: output mix Realize failed", result); releaseObjects(); return false; }

        SLDataLocator_AndroidSimpleBufferQueue locator = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 1
        };
        SLDataFormat_PCM format = {
            SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
            SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
        };
        SLDataSource source = {&locator, &format};
        SLDataLocator_OutputMix output = {SL_DATALOCATOR_OUTPUTMIX, mix_};
        SLDataSink sink = {&output, nullptr};
        const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_VOLUME};
        const SLboolean required[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};

        result = (*api_)->CreateAudioPlayer(api_, &player_, &source, &sink, 2, ids, required);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: CreateAudioPlayer failed", result); releaseObjects(); return false; }
        result = (*player_)->Realize(player_, SL_BOOLEAN_FALSE);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: audio player Realize failed", result); releaseObjects(); return false; }
        result = (*player_)->GetInterface(player_, SL_IID_PLAY, &play_);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: play interface failed", result); releaseObjects(); return false; }
        result = (*player_)->GetInterface(player_, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &queue_);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: buffer queue interface failed", result); releaseObjects(); return false; }

        if ((*player_)->GetInterface(player_, SL_IID_VOLUME, &volume_) == SL_RESULT_SUCCESS && volume_) {
            (*volume_)->SetVolumeLevel(volume_, 0);
            (*volume_)->SetMute(volume_, SL_BOOLEAN_FALSE);
        }
        __android_log_print(ANDROID_LOG_INFO, "CJFX", "CJFX: OpenSL audio player initialized");
        return true;
    }

public:
    Cues() = default;
    Cues(const Cues&) = delete;
    Cues& operator=(const Cues&) = delete;
    ~Cues() { shutdown(); }

    void stop() {
        if (play_) (*play_)->SetPlayState(play_, SL_PLAYSTATE_STOPPED);
        if (queue_) (*queue_)->Clear(queue_);
    }

    void cue(float requestedVolume = 1.f) {
        if (!loadVoice(requestedVolume)) return;
        if (!init()) return;
        stop();
        SLresult result = (*queue_)->Enqueue(queue_, playbackPcm_, kPcmBytes);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: audio enqueue failed", result); return; }
        result = (*play_)->SetPlayState(play_, SL_PLAYSTATE_PLAYING);
        if (result != SL_RESULT_SUCCESS) { logError("CJFX: audio playback start failed", result); return; }
        __android_log_print(ANDROID_LOG_DEBUG, "CJFX", "CJFX: whisper playback started");
    }

    void shutdown() {
        stop();
        releaseObjects();
        initAttempted_ = false;
        voiceLoaded_ = false;
    }
};
