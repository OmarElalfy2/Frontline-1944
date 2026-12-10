#include "game_audio.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
int main(){
    GameAudio audio(true);
    std::vector<float> output(44100*2);
    for(int i=0;i<int(Cue::Count);++i){
        audio.play(Cue(i));
        if(!audio.mix(output.data(),44100))return 1;
        float peak=0;
        for(float sample:output){if(!std::isfinite(sample))return 2;peak=std::max(peak,std::abs(sample));}
        if(peak<.01f || peak>1)return 3;
    }
    audio.setVolume(0);audio.play(Cue::Rifle);
    if(!audio.mix(output.data(),44100))return 4;
    for(float sample:output)if(std::abs(sample)>.0001f)return 5;
    std::cout<<"Eight audio cues mixed, mute verified\n";
}
