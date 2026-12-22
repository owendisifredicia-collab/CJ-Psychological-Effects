#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <dlfcn.h>

class Cues {
    static constexpr int kSampleRate = 22050;
    static constexpr int kSamples = 22914;

    SLObjectItf engine = nullptr, mix = nullptr, player = nullptr;
    SLEngineItf api = nullptr;
    SLPlayItf play = nullptr;
    SLVolumeItf volume = nullptr;
    SLAndroidSimpleBufferQueueItf queue = nullptr;
    bool tried = false;
    int16_t pcm[kSamples]{};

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

    static void voiceAnchor() {}
    bool loadVoice(float requestedVolume) {
        Dl_info module{};
        if (!dladdr(reinterpret_cast<void*>(&voiceAnchor), &module) || !module.dli_fname) return false;
        std::string path(module.dli_fname);
        auto slash = path.find_last_of('/');
        if (slash == std::string::npos) return false;
        path.resize(slash + 1);
        path += "cjfx_kill.pcm";
        FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) return false;
        size_t count = std::fread(pcm, sizeof(int16_t), kSamples, file);
        std::fclose(file);
        if (count != kSamples) return false;
        float gain = std::clamp(requestedVolume / 1.85f, 0.5f, 1.35f);
        for (int i = 0; i < kSamples; ++i)
            pcm[i] = static_cast<int16_t>(std::clamp(pcm[i] * gain, -32767.f, 32767.f));
        return true;
    }

public:
    void stop() {
        if (play) (*play)->SetPlayState(play, SL_PLAYSTATE_STOPPED);
        if (queue) (*queue)->Clear(queue);
    }

    void cue(float requestedVolume = 1.f) {
        if (!init()) return;
        stop();
        if (!loadVoice(requestedVolume)) return;

        if ((*queue)->Enqueue(queue, pcm, sizeof(pcm)) == SL_RESULT_SUCCESS)
            (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
    }
};
