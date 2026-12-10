#pragma once
#include "collision.h"
#include "combat_core.h"
#include "enemy_core.h"
#include "soldier_pose.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <vector>

namespace combat {
inline constexpr float soldierHalfHeight=.9f;
// Rotate the incoming ray into the soldier's local frame. The same body
// bounds can now follow facing and crouch height without rotating the box.
inline float soldierHitDistance(glm::vec3 origin,glm::vec3 direction,glm::vec3 center,
                               float yaw,float height,float limit){
    float c=std::cos(yaw),s=std::sin(yaw);
    auto local=[&](glm::vec3 v)->Vec3{return {c*v.x-s*v.z,v.y,s*v.x+c*v.z};};
    Vec3 half{.31f,height*.5f,.22f};
    return rayBox(local(origin-center),local(direction),{-half.x,-half.y,-half.z},half,limit);
}
struct Enemy {
    glm::vec3 center{},spawn{},lastSeen{};
    SoldierPose pose;
    Target target;
    float yaw=0, patrolSign=1, sightLeft=0, memory=0, shotLeft=2, flash=0, rest=0;
    bool seesPlayer=false;
    // Smoothed real ground velocity. The walk/run animation is chosen from
    // this, so a soldier pressed against a wall does not run on the spot.
    glm::vec3 velocity{0};
};
// Legs only animate while the soldier is really travelling. Run (chasing) or
// Walk (patrol) is chosen by intent; the smoothed real speed decides whether
// he moves at all, with a little hysteresis so the clips do not flicker.
inline SoldierAction locomotion(const Enemy& e,bool pursuing){
    float speed=glm::length(glm::vec2(e.velocity.x,e.velocity.z));
    bool wasMoving=e.pose.action==SoldierAction::Walk||e.pose.action==SoldierAction::Run;
    if(speed<(wasMoving?0.35f:0.5f)) return SoldierAction::Idle;   // walk is 1.1 m/s, run 2.2 m/s
    return pursuing?SoldierAction::Run:SoldierAction::Walk;
}
inline bool clearSight(const CollisionWorld& world,glm::vec3 from,glm::vec3 to){
    glm::vec3 ray=to-from;
    float distance=glm::length(ray);
    return distance>.001f && world.combatRayDistance(from,ray/distance,distance)>=distance-.001f;
}
inline bool crowded(glm::vec3 p,const std::vector<Enemy>& enemies,const Enemy* self,float radius){
    for(const auto& other:enemies)
        if(&other!=self && other.target.health>0 && glm::distance(p,other.center)<radius) return true;
    return false;
}
inline std::vector<Enemy> spawnEnemies(const CollisionWorld& world,glm::vec3 player,int count){
    std::vector<Enemy> enemies;
    // Stagger the patrols along the street, giving the player an opening duel.
    const glm::vec2 locations[]={{0,7},{-4,15},{5,22},{7,12},{-6,25},{0,19},{8,30},{-8,9},
                                  {3,5},{-2,11},{-8,18},{4,26},{0,28},{-5,6},{8,16},{-3,21}};
    for(auto offset:locations){
        glm::vec3 p=player+glm::vec3(offset.x,0,-offset.y);
        float ground=world.footprintGround(p,.35f);
        p.y=ground+MeshCollisionGrid::EYE_HEIGHT;
        if(world.bodyBlocked(p)) continue;
        p.y=ground+soldierHalfHeight;
        if(crowded(p,enemies,nullptr,3.f)) continue;
        Enemy e; e.center=e.spawn=p; e.shotLeft+=.45f*enemies.size(); e.sightLeft=.07f*enemies.size();
        enemies.push_back(e);
        if(int(enemies.size())==count) return enemies;
    }
    return enemies;
}
inline glm::vec3 playerRespawn(const CollisionWorld& world,glm::vec3 home,const std::vector<Enemy>& enemies){
    glm::vec3 best=world.safeSpawn(home);
    float bestClearance=-1;
    for(glm::vec3 offset:{glm::vec3(0),glm::vec3(4,0,0),glm::vec3(-4,0,0),glm::vec3(0,0,-5)}){
        glm::vec3 p=world.safeSpawn(home+offset);
        float clearance=1000;
        for(const auto& e:enemies) if(e.target.health>0) clearance=std::min(clearance,glm::distance(p,e.center));
        if(clearance>5) return p;
        if(clearance>bestClearance){best=p;bestClearance=clearance;}
    }
    return best;
}
inline bool moveEnemy(Enemy& e,const CollisionWorld& world,const std::vector<Enemy>& group,glm::vec3 step,glm::vec3 player){
    glm::vec3 p=e.center+step;
    float floor=e.center.y-soldierHalfHeight;
    float support=world.footprintGround(p,floor+.18f);
    if(std::abs(support-floor)>.19f) return false;
    p.y=support+soldierHalfHeight;
    if(world.bodyBlocked(p+glm::vec3(0,MeshCollisionGrid::EYE_HEIGHT-soldierHalfHeight,0)) ||
       crowded(p,group,&e,.67f) || glm::length(glm::vec2(p.x-player.x,p.z-player.z))<.70f) return false;
    e.pose.stride+=glm::length(step)*6.f;
    e.center=p; e.yaw=std::atan2(step.x,step.z);
    return true;
}
// Returns true only when the enemy actually fires. The last sight check is
// repeated at the instant of the shot so newly reached cover protects the player.
inline bool updateEnemy(Enemy& e,const std::vector<Enemy>& group,const CollisionWorld& world,
                        glm::vec3 player,PlayerLife& life,float dt,float protection){
    bool wasDead=e.target.health<=0;
    e.target.update(dt);
    if(wasDead && e.target.health>0){
        if(glm::distance(e.spawn,player)<2 || crowded(e.spawn,group,&e,.8f)){
            e.target.health=0; e.target.respawnLeft=.25f;
        }else{
            int kills=e.target.destroyed; glm::vec3 spawn=e.spawn;
            e=Enemy{};e.spawn=e.center=spawn;e.target.destroyed=kills;
        }
    }
    if(e.target.health<=0){e.pose.advance(SoldierAction::Dead,dt);return false;}
    e.flash=std::max(0.f,e.flash-dt);
    e.sightLeft-=dt; e.shotLeft=std::max(0.f,e.shotLeft-dt);
    e.memory=std::max(0.f,e.memory-dt); e.rest=std::max(0.f,e.rest-dt);
    glm::vec3 eye=e.center+glm::vec3(0,.52f,0);
    float distance=glm::distance(eye,player);
    if(e.sightLeft<=0){
        e.sightLeft=.22f;
        e.seesPlayer=life.alive() && distance<23 && clearSight(world,eye,player);
        if(e.seesPlayer){e.memory=2.6f;e.lastSeen=player;}
    }
    if(!life.alive()){e.memory=0;e.seesPlayer=false;}
    const float smoothing=1.f-std::exp(-10.f*std::max(dt,0.f));
    if(e.seesPlayer && distance<11){
        e.velocity*=1.f-smoothing;
        e.yaw=std::atan2(player.x-e.center.x,player.z-e.center.z);
        glm::vec3 look=player-eye;
        e.pose.aimPitch=glm::degrees(std::atan2(look.y,glm::length(glm::vec2(look.x,look.z))));
        bool shot=e.shotLeft<=0 && protection<=0 && clearSight(world,eye,player);
        if(shot){life.hurt(8); e.shotLeft=2.1f;e.flash=.17f;}
        e.pose.advance(e.flash>0?SoldierAction::Shoot:SoldierAction::Aim,dt);
        return shot;
    }
    bool pursuing=e.memory>0;
    glm::vec3 goal=pursuing?e.lastSeen:e.spawn+glm::vec3(2.6f*e.patrolSign,0,0);
    glm::vec3 dir(goal.x-e.center.x,0,goal.z-e.center.z);
    bool moved=false;
    const glm::vec3 before=e.center;
    if(glm::length(dir)>.15f && (pursuing||e.rest==0)){
        auto step=glm::normalize(dir)*(pursuing?2.2f:1.1f)*dt;
        moved=moveEnemy(e,world,group,step,player);
        if(!moved && pursuing) moved=moveEnemy(e,world,group,glm::vec3(-step.z,0,step.x)*e.patrolSign,player);
    }
    if(!moved && !pursuing && e.rest==0){e.patrolSign=-e.patrolSign;e.rest=.65f;}
    if(dt>0) e.velocity+=((e.center-before)/dt-e.velocity)*smoothing;
    // Face the averaged direction of travel, not the last single step, so a
    // soldier sliding along a wall does not snap left and right.
    if(glm::length(glm::vec2(e.velocity.x,e.velocity.z))>.3f) e.yaw=std::atan2(e.velocity.x,e.velocity.z);
    e.pose.advance(locomotion(e,pursuing),dt);
    return false;
}
inline bool shootNearest(std::vector<Enemy>& enemies,const CollisionWorld& world,glm::vec3 origin,glm::vec3 direction){
    constexpr float range=100;
    float wall=world.combatRayDistance(origin,direction,range),closest=wall;
    Enemy* victim=nullptr;
    for(auto& e:enemies) if(e.target.health>0){
        float distance=soldierHitDistance(origin,direction,e.center,e.yaw,2*soldierHalfHeight,closest);
        if(distance<closest){closest=distance;victim=&e;}
    }
    if(!victim || !victim->target.hit(closest,wall,range)) return false;
    if(victim->target.health==0) victim->pose.advance(SoldierAction::Dead,0);
    return true;
}
}
