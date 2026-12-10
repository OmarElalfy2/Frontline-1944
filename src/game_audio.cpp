#include "game_audio.h"
#define NOMINMAX
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
constexpr int rate=44100;
std::vector<float> makeCue(Cue cue){
    constexpr float durations[]={.33f,.72f,.075f,.17f,.14f,.31f,.22f,.8f};
    std::vector<float> pcm(int(rate*durations[int(cue)]));
    uint32_t seed=1944; float lowNoise=0;
    for(size_t i=0;i<pcm.size();++i){
        float t=float(i)/rate;
        seed=1664525u*seed+1013904223u;
        float noise=float(seed>>8)/8388608.f-1.f;
        lowNoise+=.13f*(noise-lowNoise);
        auto tone=[t](float hz){return std::sin(6.2831853f*hz*t);};
        auto decay=[t](float at,float speed){return t<at?0.f:std::exp(-(t-at)*speed);};
        float s=0;
        switch(cue){
        case Cue::Rifle: case Cue::EnemyRifle:
            s=.78f*noise*decay(0,85)+(.41f*tone(cue==Cue::Rifle?104.f:79.f)+.64f*lowNoise)*decay(0,19)
                +.40f*lowNoise*decay(.082f,25);break;
        case Cue::Reload:
            s=(noise*.39f+tone(710)*.13f)*(decay(.01f,91)+decay(.24f,94)+decay(.57f,73))
                +.42f*lowNoise*decay(.35f,15);break;
        case Cue::Empty:s=(noise*.36f+tone(1200)*.21f)*decay(0,116);break;
        case Cue::Walk: case Cue::Run:
            s=(.6f*lowNoise+.24f*tone(cue==Cue::Walk?68.f:86.f))*decay(0,32)
                +.30f*lowNoise*decay(.046f,28);break;
        case Cue::Damage:s=(.3f*tone(142)+.65f*lowNoise)*decay(0,18);break;
        case Cue::Death:s=(.34f*tone(108-39*t)+.12f*tone(66)+.23f*lowNoise)*decay(0,4.6f);break;
        default:break;
        }
        pcm[i]=std::clamp(s,-.92f,.92f)*std::min(1.f,t*1700)*std::min(1.f,float(pcm.size()-i)/180);
    }
    return pcm;
}
}
struct GameAudio::Sounds {
    struct Clip { std::vector<float> samples; ma_audio_buffer buffer{}; ma_sound sound{}; bool initialized=false; };
    ma_engine engine{};
    std::array<Clip,int(Cue::Count)> clips;
    bool active=false,offline=false;
};
GameAudio::GameAudio(bool offline):sounds(std::make_unique<Sounds>()){
    auto& s=*sounds;
    auto config=ma_engine_config_init();
    config.channels=2;config.sampleRate=rate;config.noDevice=offline;
    if(ma_engine_init(&config,&s.engine)!=MA_SUCCESS){std::cerr<<"Audio device unavailable.\n";return;}
    s.active=true;s.offline=offline;
    for(int i=0;i<int(Cue::Count);++i){
        auto& clip=s.clips[i];clip.samples=makeCue(Cue(i));
        auto buffer=ma_audio_buffer_config_init(ma_format_f32,1,clip.samples.size(),clip.samples.data(),nullptr);
        if(ma_audio_buffer_init(&buffer,&clip.buffer)!=MA_SUCCESS)continue;
        if(ma_sound_init_from_data_source(&s.engine,&clip.buffer,MA_SOUND_FLAG_NO_SPATIALIZATION,nullptr,&clip.sound)!=MA_SUCCESS){
            ma_audio_buffer_uninit(&clip.buffer);continue;
        }
        clip.initialized=true;
    }
    setVolume(.65f);
}
GameAudio::~GameAudio(){
    if(!sounds->active)return;
    for(auto& c:sounds->clips)if(c.initialized){ma_sound_uninit(&c.sound);ma_audio_buffer_uninit(&c.buffer);}
    ma_engine_uninit(&sounds->engine);
}
bool GameAudio::ready() const{return sounds->active;}
void GameAudio::play(Cue cue,float gain){
    auto& c=sounds->clips[int(cue)];if(!c.initialized)return;
    ma_sound_seek_to_pcm_frame(&c.sound,0);ma_sound_set_volume(&c.sound,std::clamp(gain,0.f,1.f));ma_sound_start(&c.sound);
}
void GameAudio::setVolume(float value){if(ready())ma_engine_set_volume(&sounds->engine,std::clamp(value,0.f,1.f));}
bool GameAudio::mix(float* stereo,unsigned frames){
    return ready() && sounds->offline && ma_engine_read_pcm_frames(&sounds->engine,stereo,frames,nullptr)==MA_SUCCESS;
}
