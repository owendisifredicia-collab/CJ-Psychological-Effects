#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <cmath>
#include <cstdint>
#include <algorithm>

// Short synthesized cues; no external audio files or game audio IDs.
class Cues {
    SLObjectItf engine=nullptr, mix=nullptr, player=nullptr;
    SLEngineItf api=nullptr;
    SLPlayItf play=nullptr;
    SLAndroidSimpleBufferQueueItf queue=nullptr;
    bool tried=false;
    int16_t pcm[22050]{};
    bool init() {
        if (tried) return queue != nullptr;
        tried=true;
        if (slCreateEngine(&engine,0,nullptr,0,nullptr,nullptr)!=SL_RESULT_SUCCESS ||
            (*engine)->Realize(engine,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS ||
            (*engine)->GetInterface(engine,SL_IID_ENGINE,&api)!=SL_RESULT_SUCCESS) return false;
        if ((*api)->CreateOutputMix(api,&mix,0,nullptr,nullptr)!=SL_RESULT_SUCCESS ||
            (*mix)->Realize(mix,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS) return false;
        SLDataLocator_AndroidSimpleBufferQueue loc={SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,1};
        SLDataFormat_PCM fmt={SL_DATAFORMAT_PCM,1,SL_SAMPLINGRATE_22_05,SL_PCMSAMPLEFORMAT_FIXED_16,SL_PCMSAMPLEFORMAT_FIXED_16,SL_SPEAKER_FRONT_CENTER,SL_BYTEORDER_LITTLEENDIAN};
        SLDataSource src={&loc,&fmt};
        SLDataLocator_OutputMix out={SL_DATALOCATOR_OUTPUTMIX,mix};
        SLDataSink sink={&out,nullptr};
        const SLInterfaceID ids[]={SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean req[]={SL_BOOLEAN_TRUE};
        if ((*api)->CreateAudioPlayer(api,&player,&src,&sink,1,ids,req)!=SL_RESULT_SUCCESS ||
            (*player)->Realize(player,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player,SL_IID_PLAY,&play)!=SL_RESULT_SUCCESS ||
            (*player)->GetInterface(player,SL_IID_ANDROIDSIMPLEBUFFERQUEUE,&queue)!=SL_RESULT_SUCCESS) return false;
        return true;
    }
public:
    void stop() {
        if (play) (*play)->SetPlayState(play,SL_PLAYSTATE_STOPPED);
        if (queue) (*queue)->Clear(queue);
    }
    void cue(int kind) {
        if (!init()) return;
        stop();
        uint32_t noise=1741;
        float prev=0;
        for (int i=0;i<22050;++i) {
            float t=i/22050.f;
            noise=1664525u*noise+1013904223u;
            float n=(float((noise>>16)&65535)/32768.f)-1.f;
            prev=0.8f*prev+0.2f*n;
            float env=std::min(1.f,std::min(t*12.f,(1.f-t)*8.f));
            float v=0;
            if (kind==0) v=prev*(0.6f+0.4f*std::sin(t*27.f)); // breath-like whisper
            if (kind==1) v=0.20f*std::sin(6.283185f*2400.f*t); // tinnitus
            if (kind==2) {
                float phase=std::fmod(t,0.36f);
                v=prev*std::exp(-phase*22.f);
            }
            pcm[i]=static_cast<int16_t>(std::clamp(v*env*5500.f,-12000.f,12000.f));
        }
        if ((*queue)->Enqueue(queue,pcm,sizeof(pcm))==SL_RESULT_SUCCESS)
            (*play)->SetPlayState(play,SL_PLAYSTATE_PLAYING);
    }
};
