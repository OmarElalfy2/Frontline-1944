#pragma once
enum class SoldierAction { Idle, Walk, Run, Aim, Shoot, Dead };
struct SoldierPose {
    SoldierAction action = SoldierAction::Idle;
    float stride = 0; // Distance travelled drives the walk cycle.
    float time = 0;
    float aimPitch=0;
    SoldierAction previousAction=SoldierAction::Idle;
    float previousTime=0;
    bool transitioning=false;
    static constexpr float blendSeconds=.12f;
    void advance(SoldierAction next,float dt){
        if(action!=next){
            previousAction=action;previousTime=time;
            transitioning=next!=SoldierAction::Shoot && previousAction!=SoldierAction::Dead;
            action=next;time=0;
        }
        time+=dt;
        if(time>=blendSeconds)transitioning=false;
    }
};
