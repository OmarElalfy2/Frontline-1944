#pragma once
// TASK_33_COMBAT: game-only weapon state and ray intersection math.
#include <algorithm>
#include <cmath>

namespace combat {
struct Vec3 { float x,y,z; };
template<class V> Vec3 from(const V& v) { return {v.x,v.y,v.z}; }
inline Vec3 operator-(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 operator+(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 operator*(Vec3 a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
// Return limit on a miss; direction must be normalized in world space.
inline float rayBox(Vec3 o,Vec3 d,Vec3 lo,Vec3 hi,float limit){
    const float p[]={o.x,o.y,o.z}, v[]={d.x,d.y,d.z};
    const float a[]={lo.x,lo.y,lo.z}, b[]={hi.x,hi.y,hi.z};
    float enter=0.0f, exit=limit;
    for(int i=0;i<3;++i){
        if(std::abs(v[i])<1e-8f){if(p[i]<a[i]||p[i]>b[i])return limit;continue;}
        float t0=(a[i]-p[i])/v[i], t1=(b[i]-p[i])/v[i];
        if(t0>t1)std::swap(t0,t1);
        enter=std::max(enter,t0);exit=std::min(exit,t1);
        if(enter>exit)return limit;
    }
    return enter<limit?enter:limit;
}
inline float rayTriangle(Vec3 o,Vec3 d,Vec3 a,Vec3 b,Vec3 c,float limit){
    const Vec3 e1=b-a,e2=c-a,p=cross(d,e2);
    const float det=dot(e1,p);
    if(std::abs(det)<1e-8f)return limit;
    const float inv=1.0f/det;
    const Vec3 t=o-a;
    const float u=dot(t,p)*inv;
    if(u<0||u>1)return limit;
    const Vec3 q=cross(t,e1);
    const float v=dot(d,q)*inv;
    if(v<0||u+v>1)return limit;
    const float distance=dot(e2,q)*inv;
    return distance>0.001f&&distance<limit?distance:limit;
}
struct Weapon {
    static constexpr int capacity=8;
    static constexpr float reloadDuration=1.8f;
    static constexpr float shotInterval=0.24f;
    int ammo=capacity,reserve=40;
    float cooldown=0,reloadLeft=0,kick=0;
    bool oldFire=false,oldReload=false;
    enum class Event { None, Shot, Empty, ReloadStart, ReloadComplete };
    Event update(float dt,bool fire,bool reload,bool canFire=true){
        dt=std::clamp(dt,0.0f,0.1f);
        const bool pressed=fire&&!oldFire, reloadPressed=reload&&!oldReload;
        oldFire=fire;oldReload=reload;
        cooldown=std::max(0.0f,cooldown-dt);
        kick=std::max(0.0f,kick-dt*5.0f);
        if(reloadLeft>0){
            reloadLeft=std::max(0.0f,reloadLeft-dt);
            if(reloadLeft==0){const int n=std::min(capacity-ammo,reserve);ammo+=n;reserve-=n;return Event::ReloadComplete;}
            return Event::None;
        }
        if(reloadPressed&&ammo<capacity&&reserve>0){reloadLeft=reloadDuration;return Event::ReloadStart;}
        if(!pressed||!canFire||cooldown>0)return Event::None;
        if(ammo==0)return Event::Empty;
        --ammo;cooldown=shotInterval;kick=1.0f;return Event::Shot;
    }
    float reloadPose() const {
        if(reloadLeft<=0)return 0.0f;
        return std::sin(3.14159265f*(1.0f-reloadLeft/reloadDuration));
    }
};
struct Target {
    int health=100;
    float respawnLeft=0, hitLeft=0;
    int destroyed=0;
    void update(float dt){
        dt=std::clamp(dt,0.0f,0.1f);
        hitLeft=std::max(0.0f,hitLeft-dt);
        if(respawnLeft>0){respawnLeft=std::max(0.0f,respawnLeft-dt);if(respawnLeft==0)health=100;}
    }
    bool hit(float targetDistance,float worldDistance,float limit){
        if(health<=0||targetDistance>=limit||targetDistance+0.001f>=worldDistance)return false;
        health=std::max(0,health-34);hitLeft=0.18f;
        if(health==0){++destroyed;respawnLeft=2.0f;}
        return true;
    }
};
}
