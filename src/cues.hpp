#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

class Cues {
    static constexpr int kSampleRate = 22050;
    static constexpr int kSamples = kSampleRate;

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

    void makeKillWhisper(float requestedVolume) {
        // A fully synthesized, breathy spoken "kill" cue. The first transient
        // approximates /k/, the voiced formants shape /ɪ/, and the final formant
        // shift produces a short dark /l/. No radio-static layer is used.
        FormantBand f1, f2, f3;
        float lowNoise = 0.f;
        uint32_t random = 0x4B494C4Cu; // "KILL"
        float phase = 0.f;
        const float loudness = std::clamp(requestedVolume, 0.5f, 2.5f);

        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / kSampleRate;
            random = 1664525u * random + 1013904223u;
            const float white =
                (static_cast<float>((random >> 16) & 65535u) / 32768.f) - 1.f;
            lowNoise = 0.92f * lowNoise + 0.08f * white;
            const float hiss = white - lowNoise;

            float sample = 0.f;

            // Short unvoiced velar burst for the initial "k".
            if (t >= 0.045f && t < 0.105f) {
                const float burstTime = t - 0.045f;
                const float burstEnv = std::exp(-burstTime * 34.f);
                sample += hiss * 0.42f * burstEnv;
            }

            // Voiced, breathy vowel /ɪ/ followed by the darker lateral /l/.
            if (t >= 0.095f && t < 0.79f) {
                const float endEnv = std::clamp((0.79f - t) / 0.24f, 0.f, 1.f);
                const float attackEnv = std::clamp((t - 0.095f) / 0.055f, 0.f, 1.f);
                const float env = attackEnv * endEnv;

                const float lateral = std::clamp((t - 0.405f) / 0.105f, 0.f, 1.f);
                const float f1Hz = 405.f - 35.f * lateral;
                const float f2Hz = 1880.f - 770.f * lateral;
                const float f3Hz = 2580.f + 210.f * lateral;

                const float pitch = 126.f + 2.5f * std::sin(t * 31.4f);
                phase += 6.28318530718f * pitch / kSampleRate;
                if (phase > 6.28318530718f) phase -= 6.28318530718f;

                // A soft glottal pulse with a few harmonics gives the word a
                // recognizable voiced core instead of filtered white noise.
                const float glottal =
                    std::sin(phase) +
                    0.48f * std::sin(phase * 2.f) +
                    0.20f * std::sin(phase * 3.f) +
                    0.08f * std::sin(phase * 4.f);

                const float formant1 = f1.process(glottal, f1Hz);
                const float formant2 = f2.process(glottal, f2Hz);
                const float formant3 = f3.process(glottal, f3Hz);
                const float voiced =
                    formant1 * 2.0f + formant2 * 2.35f + formant3 * 0.72f;

                const float breath = hiss * (0.035f + 0.045f * lateral);
                sample += (voiced * 0.88f + breath) * env;
            }

            // Gentle saturation controls peaks without the harsh radio crackle.
            const float normalized = std::tanh(sample * 4.8f * loudness) * 0.72f;
            pcm[i] = static_cast<int16_t>(normalized * 32767.f);
        }
    }
public:
    void stop() {
        if (play) (*play)->SetPlayState(play, SL_PLAYSTATE_STOPPED);
        if (queue) (*queue)->Clear(queue);
    }

    void cue(float requestedVolume = 1.f) {
        if (!init()) return;
        stop();
        makeKillWhisper(requestedVolume);

        if ((*queue)->Enqueue(queue, pcm, sizeof(pcm)) == SL_RESULT_SUCCESS)
            (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
    }
};
