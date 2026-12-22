#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

class Cues {
    static constexpr int kSampleRate = 22050;
    static constexpr int kSamples = kSampleRate * 2;

    SLObjectItf engine = nullptr, mix = nullptr, player = nullptr;
    SLEngineItf api = nullptr;
    SLPlayItf play = nullptr;
    SLVolumeItf volume = nullptr;
    SLAndroidSimpleBufferQueueItf queue = nullptr;
    bool tried = false;
    int16_t pcm[kSamples]{};

    struct FormantBand {
        float x1 = 0.f, x2 = 0.f, y1 = 0.f, y2 = 0.f;

        float process(float x, float frequency) {
            const float w = 6.28318530718f * frequency / kSampleRate;
            const float q = 4.2f;
            const float alpha = std::sin(w) / (2.f * q);
            const float a0 = 1.f + alpha;
            const float b0 = alpha / a0;
            const float b2 = -alpha / a0;
            const float a1 = (-2.f * std::cos(w)) / a0;
            const float a2 = (1.f - alpha) / a0;
            const float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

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
        const SLInterfaceID ids[] = {
            SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_VOLUME
        };
        const SLboolean req[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};

        if ((*api)->CreateAudioPlayer(api, &player, &src, &sink, 2, ids, req) != SL_RESULT_SUCCESS ||
            (*player)->Realize(player, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player, SL_IID_PLAY, &play) != SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &queue) != SL_RESULT_SUCCESS)
            return false;

        if ((*player)->GetInterface(player, SL_IID_VOLUME, &volume) == SL_RESULT_SUCCESS && volume) {
            (*volume)->SetVolumeLevel(volume, 0); // no attenuation; PCM gain is controlled below
            (*volume)->SetMute(volume, SL_BOOLEAN_FALSE);
        }
        return true;
    }

    void makeWhisper(float requestedVolume) {
        FormantBand f1, f2, f3;
        float lowNoise = 0.f;
        uint32_t random = 0x5A17C3E9u;

        const float formant1[4] = {520.f, 720.f, 460.f, 640.f};
        const float formant2[4] = {1480.f, 1120.f, 1760.f, 1320.f};
        const float formant3[4] = {2520.f, 2240.f, 2780.f, 2380.f};
        const float loudness = std::clamp(requestedVolume, 0.5f, 2.5f);

        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / kSampleRate;
            const float syllablePos = std::fmod(t, 0.50f) / 0.50f;
            const int syllable = std::min(3, static_cast<int>(t / 0.50f));

            random = 1664525u * random + 1013904223u;
            const float white = (static_cast<float>((random >> 16) & 65535u) / 32768.f) - 1.f;
            lowNoise = 0.91f * lowNoise + 0.09f * white;
            const float sibilant = white - lowNoise;

            const float vowelEnv = 0.18f + 0.82f *
                std::pow(std::max(0.f, std::sin(3.14159265f * syllablePos)), 0.62f);
            const float breathEnv = std::min(1.f, t * 18.f) *
                                    std::min(1.f, (2.f - t) * 8.f);

            const float a = f1.process(white, formant1[syllable]);
            const float b = f2.process(white, formant2[syllable]);
            const float c = f3.process(white, formant3[syllable]);

            // Noise shaped by changing mouth resonances creates an airy, syllabic whisper.
            const float airyVoice = (a * 2.8f + b * 2.1f + c * 1.0f) * vowelEnv;
            const float consonant = sibilant * ((syllablePos < 0.24f ||
                                                  syllablePos > 0.78f) ? 0.26f : 0.07f);
            const float whisper = (airyVoice + consonant) * breathEnv;

            // Soft-knee compression raises perceived loudness without hard clipping.
            const float normalized = std::tanh(whisper * 6.5f * loudness) * 0.76f;
            pcm[i] = static_cast<int16_t>(normalized * 32767.f);
        }
    }

    void makeOtherCue(int kind, float requestedVolume) {
        uint32_t random = 1741u + static_cast<uint32_t>(kind) * 7919u;
        float filtered = 0.f;
        const float loudness = std::clamp(requestedVolume, 0.5f, 2.0f);

        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / kSampleRate;
            random = 1664525u * random + 1013904223u;
            const float white = (static_cast<float>((random >> 16) & 65535u) / 32768.f) - 1.f;
            filtered = 0.84f * filtered + 0.16f * white;
            const float env = std::min(1.f, t * 16.f) * std::min(1.f, (2.f - t) * 10.f);
            float sample = 0.f;

            switch (kind) {
                case 1:
                    sample = 0.28f * std::sin(t * 6.2831853f *
                        (2180.f + 110.f * std::sin(t * 6.2831853f * 1.3f)));
                    break;
                case 2: {
                    const float phase = std::fmod(t, 0.48f);
                    sample = (filtered * 0.48f +
                        0.32f * std::sin(t * 6.2831853f * 68.f)) * std::exp(-phase * 25.f);
                    break;
                }
                case 3: {
                    const float phase = std::fmod(t + 0.06f, 0.52f);
                    const float step = (static_cast<int>(t / 0.52f) & 1) ? 0.62f : 1.f;
                    sample = step * (filtered * 0.62f +
                        0.26f * std::sin(t * 6.2831853f * 82.f)) * std::exp(-phase * 21.f);
                    break;
                }
                case 4: {
                    const float phase = std::fmod(t, 0.82f);
                    float beat = 0.f;
                    if (phase < 0.15f) beat = std::exp(-phase * 27.f);
                    else if (phase > 0.23f && phase < 0.39f)
                        beat = 0.72f * std::exp(-(phase - 0.23f) * 25.f);
                    sample = beat * (0.58f * std::sin(t * 6.2831853f * 74.f) +
                                     0.25f * filtered);
                    break;
                }
                case 5:
                    sample = 0.42f * filtered +
                        (0.22f + 0.10f * std::sin(t * 6.2831853f * 0.7f)) *
                        std::sin(t * 6.2831853f * 108.f);
                    break;
                default:
                    sample = 0.f;
                    break;
            }

            const float normalized = std::tanh(sample * 3.8f * loudness) * 0.58f * env;
            pcm[i] = static_cast<int16_t>(normalized * 32767.f);
        }
    }

public:
    void stop() {
        if (play) (*play)->SetPlayState(play, SL_PLAYSTATE_STOPPED);
        if (queue) (*queue)->Clear(queue);
    }

    void cue(int kind, float requestedVolume = 1.f) {
        if (!init()) return;
        stop();

        if (kind == 0) makeWhisper(requestedVolume);
        else makeOtherCue(kind, requestedVolume);

        if ((*queue)->Enqueue(queue, pcm, sizeof(pcm)) == SL_RESULT_SUCCESS)
            (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
    }
};
