#pragma once
// TASK_34_ENEMY: local game simulation, independent of OpenGL.
#include <algorithm>
namespace combat {
struct PlayerLife {
    int health=100,deaths=0;
    float respawnLeft=0,damageFlash=0;
    bool alive() const {return health>0;}
    void hurt(int amount){
        if(!alive()||amount<=0)return;
        health=std::max(0,health-amount);damageFlash=.25f;
        if(!alive()){++deaths;respawnLeft=3.0f;}
    }
    bool update(float dt){
        dt=std::clamp(dt,0.0f,.1f);
        damageFlash=std::max(0.0f,damageFlash-dt);
        if(alive())return false;
        respawnLeft=std::max(0.0f,respawnLeft-dt);
        if(respawnLeft>0)return false;
        health=100;damageFlash=0;return true;
    }
};
struct EnemyTiming {
    float attackLeft=2.0f, direction=1.0f;
    bool attackDue(float dt,bool active){
        if(!active){attackLeft=2.0f;return false;}
        attackLeft=std::max(0.0f,attackLeft-std::clamp(dt,0.0f,.1f));
        if(attackLeft>0)return false;
        attackLeft=1.1f;return true;
    }
};
}
