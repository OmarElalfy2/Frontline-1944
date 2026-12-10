#include "enemy_patrol.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
int main(){
    CollisionWorld open(40), covered(40);
    covered.addBox({-2,0,-4},{2,3,-3},glm::mat4(1));
    glm::vec3 player(0,1.7f,0),forward(0,0,-1);
    auto enemies=combat::spawnEnemies(open,player,3);
    check(enemies.size()==3,"enemy count");
    for(const auto& e:enemies)check(!open.bodyBlocked(e.center+glm::vec3(0,.8f,0)),"spawn clearance");
    enemies[1].center={0,.9f,-9};
    check(!combat::shootNearest(enemies,covered,player,forward),"solid cover");
    CollisionWorld meshCover(40);
    meshCover.addMeshTriangle({-3,0,-3},{3,0,-3},{0,4,-3});
    check(!combat::shootNearest(enemies,meshCover,player,forward),"triangle cover");
    for(int i=0;i<3;++i)check(combat::shootNearest(enemies,open,player,forward),"nearest hit");
    check(enemies[0].target.destroyed==1 && enemies[1].target.health==100,"nearest enemy and kills");
    check(combat::soldierHitDistance({.26f,.9f,0},forward,{0,.9f,-2},0,1.8f,100)<100,"front hitbox");
    check(combat::soldierHitDistance({.26f,.9f,0},forward,{0,.9f,-2},1.5708f,1.8f,100)==100,"turned hitbox");
    check(combat::soldierHitDistance(player,forward,{0,.575f,-2},0,1.15f,100)==100,"crouched hitbox");
    combat::PlayerLife life;
    for(int i=0;i<150;++i)combat::updateEnemy(enemies[0],enemies,open,player,life,.02f,2);
    check(enemies[0].target.health==100 && enemies[0].target.destroyed==1,"enemy respawn");
    auto& e=enemies[0]; e.shotLeft=0;e.sightLeft=0;
    check(combat::updateEnemy(e,enemies,open,player,life,.02f,0),"clear attack");
    check(!combat::updateEnemy(e,enemies,open,player,life,.02f,0),"attack cooldown");
    e.shotLeft=0;
    check(!combat::updateEnemy(e,enemies,covered,player,life,.02f,0),"immediate cover");
    e.center={0,.9f,-4.42f};
    check(!combat::moveEnemy(e,covered,enemies,{0,0,.2f},player),"enemy wall collision");
    e.center={0,.9f,-15};e.sightLeft=0;
    combat::updateEnemy(e,enemies,open,player,life,.04f,0);
    check(e.center.z>-15 && e.pose.action==SoldierAction::Run,"pursuit");
    // A chasing soldier boxed in by walls must stop running on the spot.
    CollisionWorld pocket(40);
    pocket.addBox({-1,0,-6},{1,3,-5.8f},glm::mat4(1));
    pocket.addBox({-1,0,-8},{-.6f,3,-5.8f},glm::mat4(1));
    pocket.addBox({.6f,0,-8},{1,3,-5.8f},glm::mat4(1));
    combat::Enemy boxed;boxed.center=boxed.spawn={0,.9f,-6.5f};
    boxed.memory=10;boxed.lastSeen=player;boxed.sightLeft=100;
    std::vector<combat::Enemy> alone{boxed};
    for(int i=0;i<90;++i)combat::updateEnemy(alone[0],alone,pocket,player,life,.02f,2);
    check(alone[0].pose.action!=SoldierAction::Run,"no running in place");
    // Jittering back and forth (e.g. pushed by other soldiers) averages to no
    // travel, so the legs must stop; real travel keeps the run.
    combat::Enemy jitter;jitter.pose.action=SoldierAction::Run;
    for(int i=0;i<40;++i){glm::vec3 v(i%2?2.2f:-2.2f,0,0);jitter.velocity+=(v-jitter.velocity)*(1.f-std::exp(-.2f));}
    check(combat::locomotion(jitter,true)==SoldierAction::Idle,"jitter is not running");
    jitter.velocity={0,0,2.2f};
    check(combat::locomotion(jitter,true)==SoldierAction::Run,"real travel runs");
    life.hurt(100);life.hurt(100);
    check(life.deaths==1,"death count");
    for(int i=0;i<151;++i)life.update(.02f);
    check(life.health==100 && life.deaths==1,"player respawn");
    combat::Weapon gun;
    for(int i=0;i<8;++i){
        check(gun.update(.05f,true,false)==combat::Weapon::Event::Shot,"fire");
        for(int j=0;j<6;++j)gun.update(.05f,false,false);
    }
    check(gun.update(.05f,true,false)==combat::Weapon::Event::Empty,"empty");
    check(gun.update(.05f,false,true)==combat::Weapon::Event::ReloadStart,"reload");
    for(int i=0;i<37;++i)gun.update(.05f,false,false);
    check(gun.ammo==8 && gun.reserve==32,"reload reserve");
    std::cout<<"Combat checks passed\n";
}
