#pragma once
#include <memory>

enum class Cue { Rifle, Reload, Empty, Walk, Run, EnemyRifle, Damage, Death, Count };

class GameAudio {
public:
    explicit GameAudio(bool offline=false);
    ~GameAudio();
    void play(Cue cue,float gain=1);
    void setVolume(float value);
    bool ready() const;
    // Offline mixing uses the same engine as live device playback.
    bool mix(float* stereo,unsigned frames);
private:
    struct Sounds;
    std::unique_ptr<Sounds> sounds;
};
