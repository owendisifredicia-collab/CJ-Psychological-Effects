#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <cmath>
#include <cstdint>
#include <algorithm>

// Procedurally synthesized, nonverbal horror cues. No external audio assets.
class Cues {
    SLObjectItf engine = nullptr, mix = nullptr, player = nullptr;
    SLEngineItf api = nullptr;
    SLPlayItf play = nullptr;
    SLAndroidSimpleBufferQueueItf queue = nullptr;
    bool tried = false;
    int16_t pcm[22050]{};

    bool init() {
        if (tried) return queue != nullptr;
        tried = true;
        if (slCreateEngine(&engine, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS ||
            (*engine)->Realize(engine, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*engine)->GetInterface(engine, SL_IID_ENGINE, &api) != SL_RESULT_SUCCESS)
            return false;
        if ((*api)->CreateOutputMix(api, &mix, 0, nullptr, nullptr) != SL_RESULT_SUCCESS ||
            (*mix)->Realize(mix, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS)
            return false;

        SLDataLocator_AndroidSimpleBufferQueue loc = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 1
        };
        SLDataFormat_PCM fmt = {
            SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
            SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
        };
        SLDataSource src = {&loc, &fmt};
        SLDataLocator_OutputMix out = {SL_DATALOCATOR_OUTPUTMIX, mix};
        SLDataSink sink = {&out, nullptr};
        const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean req[] = {SL_BOOLEAN_TRUE};

        if ((*api)->CreateAudioPlayer(api, &player, &src, &sink, 1, ids, req) != SL_RESULT_SUCCESS ||
            (*player)->Realize(player, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player, SL_IID_PLAY, &play) != SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &queue) != SL_RESULT_SUCCESS)
            return false;
        return true;
    }

public:
    void stop() {
        if (play) (*play)->SetPlayState(play, SL_PLAYSTATE_STOPPED);
        if (queue) (*queue)->Clear(queue);
    }

    void cue(int kind) {
        if (!init()) return;
        stop();

        uint32_t noise = 1741u + static_cast<uint32_t>(kind) * 7919u;
        float filtered = 0.f;
        for (int i = 0; i < 22050; ++i) {
            const float t = static_cast<float>(i) / 22050.f;
            noise = 1664525u * noise + 1013904223u;
            const float white = (static_cast<float>((noise >> 16) & 65535u) / 32768.f) - 1.f;
            filtered = 0.84f * filtered + 0.16f * white;
            const float fadeIn = std::min(1.f, t * 16.f);
            const float fadeOut = std::min(1.f, (1.f - t) * 10.f);
            const float env = fadeIn * fadeOut;
            float sample = 0.f;

            switch (kind) {
                case 0: // breath/whisper texture, voice-like but not intelligible speech
                    sample = filtered * (0.52f +
                        0.22f * std::sin(t * 6.2831853f * 5.1f) +
                        0.16f * std::sin(t * 6.2831853f * 11.7f));
                    break;
                case 1: // narrow high ringing with slight wavering
                    sample = 0.20f * std::sin(t * 6.2831853f *
                        (2180.f + 110.f * std::sin(t * 6.2831853f * 1.3f)));
                    break;
                case 2: { // two muted impacts
                    const float phase = std::fmod(t, 0.48f);
                    const float impact = std::exp(-phase * 25.f);
                    sample = (filtered * 0.48f +
                        0.32f * std::sin(t * 6.2831853f * 68.f)) * impact;
                    break;
                }
                case 3: { // irregular paired footsteps
                    const float phase = std::fmod(t + 0.06f, 0.52f);
                    const float impact = std::exp(-phase * 21.f);
                    const float step = (static_cast<int>(t / 0.52f) & 1) ? 0.62f : 1.f;
                    sample = step * (filtered * 0.52f +
                        0.22f * std::sin(t * 6.2831853f * 82.f)) * impact;
                    break;
                }
                case 4: { // double-beat heartbeat
                    const float phase = std::fmod(t, 0.82f);
                    float beat = 0.f;
                    if (phase < 0.15f) beat = std::exp(-phase * 27.f);
                    else if (phase > 0.23f && phase < 0.39f)
                        beat = 0.72f * std::exp(-(phase - 0.23f) * 25.f);
                    sample = beat * (0.50f * std::sin(t * 6.2831853f * 74.f) +
                                     0.24f * filtered);
                    break;
                }
                case 5: // low dissonant rumble
                    sample = 0.35f * filtered +
                        (0.18f + 0.08f * std::sin(t * 6.2831853f * 0.7f)) *
                        std::sin(t * 6.2831853f * 108.f);
                    break;
                default:
                    sample = 0.f;
                    break;
            }

            const float scaled = std::clamp(sample * env * 6000.f, -15000.f, 15000.f);
            pcm[i] = static_cast<int16_t>(scaled);
        }

        if ((*queue)->Enqueue(queue, pcm, sizeof(pcm)) == SL_RESULT_SUCCESS)
            (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
    }
};
