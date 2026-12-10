#include "lan_match.h"
#include "enemy_patrol.h"
#define NOMINMAX
#include <enet/enet.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <sstream>

namespace {
constexpr unsigned protocol=194402;
bool enetReady(){
    struct Runtime {
        bool ok=enet_initialize()==0;
        ~Runtime(){if(ok)enet_deinitialize();}
    };
    static Runtime runtime;
    return runtime.ok;
}
void writePose(std::ostream& out,const LanPlayer& p){
    out<<p.eye.x<<' '<<p.eye.y<<' '<<p.eye.z<<' '<<p.yaw<<' '<<p.pitch<<' '<<p.eyeHeight<<' '<<p.aiming<<' ';
}
bool readPose(std::istream& in,LanPlayer& p){
    if(!(in>>p.eye.x>>p.eye.y>>p.eye.z>>p.yaw>>p.pitch>>p.eyeHeight>>p.aiming))return false;
    return std::isfinite(p.eye.x)&&std::isfinite(p.eye.y)&&std::isfinite(p.eye.z)&&
        std::abs(p.eye.x)<150 && std::abs(p.eye.z)<150 && std::abs(p.eye.y)<100 &&
        std::isfinite(p.yaw)&&std::abs(p.yaw)<=360 && std::abs(p.pitch)<=89.1f &&
        p.eyeHeight>=1.f && p.eyeHeight<=1.8f;
}
void writePlayer(std::ostream& out,const LanPlayer& p){
    writePose(out,p);
    out<<p.life.health<<' '<<p.life.deaths<<' '<<p.life.respawnLeft<<' '<<p.kills<<' '
       <<p.generation<<' '<<p.shots<<' '<<p.hits<<' '<<p.confirmedAction<<' '<<p.ammo<<' '<<p.reserve<<' '<<p.reloadLeft<<' ';
}
bool readPlayer(std::istream& in,LanPlayer& p){
    return readPose(in,p) && bool(in>>p.life.health>>p.life.deaths>>p.life.respawnLeft
        >>p.kills>>p.generation>>p.shots>>p.hits>>p.confirmedAction>>p.ammo>>p.reserve>>p.reloadLeft) && p.life.health>=0 && p.life.health<=100;
}
}
LanMatch::~LanMatch(){close();}
void LanMatch::close(){
    if(peer)enet_peer_disconnect_now(peer,0);
    if(socket)enet_host_destroy(socket);
    socket=nullptr;peer=nullptr;mode=Role::Offline;paired=false;haveRemote=false;
    sentActions=appliedAction=0;
    players={};guns={};sendLeft=connectingTime=0;moveAllowance=.7f;
}
bool LanMatch::host(const CollisionWorld& world,glm::vec3 spawn,unsigned short listenPort){
    close();
    if(!enetReady()){status="NETWORK UNAVAILABLE";return false;}
    ENetAddress address{ENET_HOST_ANY,listenPort};
    socket=enet_host_create(&address,1,2,0,0);
    if(!socket){status="HOST PORT UNAVAILABLE";return false;}
    mode=Role::Host;
    spawns[0]=world.safeSpawn(spawn);
    spawns[1]=world.safeSpawn(spawn+glm::vec3(0,0,-7));
    if(glm::distance(spawns[0],spawns[1])<2)spawns[1]=world.safeSpawn(spawn+glm::vec3(5,0,0));
    players[0].eye=spawns[0];players[1].eye=spawns[1];players[1].yaw=90;
    status="WAITING FOR PLAYER";return true;
}
bool LanMatch::join(const std::string& ip,unsigned short remotePort){
    close();
    ENetAddress address{};address.port=remotePort;
    if(!enetReady()||enet_address_set_host_ip(&address,ip.c_str())!=0){status="INVALID IP ADDRESS";return false;}
    socket=enet_host_create(nullptr,1,2,0,0);
    if(socket)peer=enet_host_connect(socket,&address,2,protocol);
    if(!peer){close();status="CONNECTION FAILED";return false;}
    mode=Role::Client;status="CONNECTING";return true;
}
void LanMatch::send(const std::string& data,bool reliable){
    if(!peer)return;
    auto* packet=enet_packet_create(data.data(),data.size(),reliable?ENET_PACKET_FLAG_RELIABLE:0);
    if(packet && enet_peer_send(peer,reliable?0:1,packet)!=0)enet_packet_destroy(packet);
}
void LanMatch::snapshot(bool reliable){
    std::ostringstream out;out<<(reliable?"START ":"STATE ");
    for(int i=0;i<2;++i){
        players[i].ammo=guns[i].ammo;players[i].reserve=guns[i].reserve;players[i].reloadLeft=guns[i].reloadLeft;
        writePlayer(out,players[i]);
    }
    send(out.str(),reliable);
}
void LanMatch::move(glm::vec3 eye,float yaw,float pitch,float height,bool aiming){
    if(mode==Role::Offline || (mode==Role::Client&&!paired) || !local().life.alive())return;
    auto& p=players[localId()];
    p.eye=eye;p.yaw=std::remainder(yaw,360.f);p.pitch=pitch;p.eyeHeight=height;p.aiming=aiming;
}
void LanMatch::fire(int id,bool reload,const CollisionWorld& world){
    auto& p=players[id];auto& other=players[1-id];auto& gun=guns[id];
    if(!paired||!p.life.alive())return;
    auto event=gun.update(0,!reload,reload);
    gun.update(0,false,false);
    if(event!=combat::Weapon::Event::Shot)return;
    ++p.shots;
    if(!other.life.alive())return;
    float yaw=glm::radians(p.yaw),pitch=glm::radians(p.pitch);
    glm::vec3 d(std::cos(yaw)*std::cos(pitch),std::sin(pitch),std::sin(yaw)*std::cos(pitch));
    float halfY=(other.eyeHeight+.1f)*.5f;
    glm::vec3 center=other.eye+glm::vec3(0,halfY-other.eyeHeight,0);
    float wall=world.combatRayDistance(p.eye,d,100.f);
    float hit=combat::soldierHitDistance(p.eye,d,center,glm::radians(90.f-other.yaw),halfY*2,100);
    if(hit+.001f>=wall)return;
    other.life.hurt(34);++p.hits;
    if(!other.life.alive())++p.kills;
    std::cout<<"LAN hit by "<<(id?"guest":"host")<<" | HP "<<other.life.health
             <<" | Kills "<<p.kills<<" | Deaths "<<other.life.deaths<<std::endl;
}
void LanMatch::syncWeapon(combat::Weapon& localGun){
    // Only reconcile after all locally predicted clicks have reached the host.
    if(!paired || local().confirmedAction!=sentActions || appliedAction==sentActions)return;
    appliedAction=sentActions;
    localGun.ammo=local().ammo;localGun.reserve=local().reserve;
    localGun.reloadLeft=local().reloadLeft;
}
void LanMatch::trigger(const CollisionWorld& world,bool reload){
    if(!paired || !local().life.alive())return;
    ++sentActions;
    if(mode==Role::Host){
        fire(0,reload,world);
        players[0].confirmedAction=sentActions;
        players[0].ammo=guns[0].ammo;players[0].reserve=guns[0].reserve;players[0].reloadLeft=guns[0].reloadLeft;
    }
    else{
        std::ostringstream out;out<<(reload?"RELOAD ":"FIRE ")<<local().generation<<' '<<sentActions<<' ';
        writePose(out,local());send(out.str(),true);
    }
}
void LanMatch::handle(const std::string& data,const CollisionWorld& world){
    std::istringstream in(data);std::string op;in>>op;
    if(mode==Role::Host && paired){
        if(op!="MOVE" && op!="FIRE" && op!="RELOAD")return;
        auto& p=players[1];LanPlayer next=p;int generation;
        if(!(in>>generation)||generation!=p.generation||!p.life.alive())return;
        if(op!="MOVE"){
            int action;
            if(!(in>>action)||action<=p.confirmedAction)return;
            p.confirmedAction=next.confirmedAction=action;
        }
        if(!readPose(in,next))return;
        // Allow normal movement between snapshots. Test intermediate body
        // positions as well, so a delayed packet cannot skip through a wall.
        float distance=glm::distance(next.eye,p.eye);
        if(distance>moveAllowance+.02f)return;
        int steps=std::max(1,int(std::ceil(distance/.12f)));
        for(int i=1;i<=steps;++i){
            float f=float(i)/steps;
            if(world.bodyBlocked(glm::mix(p.eye,next.eye,f),glm::mix(p.eyeHeight,next.eyeHeight,f)))return;
        }
        p=next;moveAllowance=std::max(0.f,moveAllowance-distance);
        if(op!="MOVE")fire(1,op=="RELOAD",world);
    }else if(mode==Role::Client && (op=="START"||(paired&&op=="STATE"))){
        std::array<LanPlayer,2> next;
        if(!readPlayer(in,next[0])||!readPlayer(in,next[1]))return;
        bool snap=!paired || next[0].generation!=players[0].generation;
        // Preserve our predicted eye between snapshots, except on spawn.
        if(paired && next[1].generation==players[1].generation && next[1].life.alive() &&
           glm::distance(next[1].eye,players[1].eye)<=1.8f){
            auto& predicted=players[1];
            next[1].eye=predicted.eye;next[1].yaw=predicted.yaw;next[1].pitch=predicted.pitch;
            next[1].eyeHeight=predicted.eyeHeight;next[1].aiming=predicted.aiming;
        }
        players=next;paired=true;status="LAN CONNECTED";
        if(snap){haveRemote=false;}
    }
}
void LanMatch::tick(const CollisionWorld& world,float dt){
    if(!socket)return;
    moveAllowance=std::min(2.f,moveAllowance+dt*13.f);
    ENetEvent event{};
    while(enet_host_service(socket,&event,0)>0){
        if(event.type==ENET_EVENT_TYPE_CONNECT){
            if(mode==Role::Host){
                if(event.data!=protocol){enet_peer_disconnect_now(event.peer,0);continue;}
                peer=event.peer;paired=true;haveRemote=false;sentActions=appliedAction=0;players={};guns={};moveAllowance=1;
                for(int i=0;i<2;++i){players[i].eye=spawns[i];players[i].generation=1;players[i].yaw=i?90.f:-90.f;}
                status="LAN CONNECTED";snapshot(true);
            }
        }else if(event.type==ENET_EVENT_TYPE_RECEIVE){
            if(event.peer==peer && event.packet->dataLength<=512)
                handle(std::string((char*)event.packet->data,event.packet->dataLength),world);
            enet_packet_destroy(event.packet);
        }else if(event.type==ENET_EVENT_TYPE_DISCONNECT){
            peer=nullptr;paired=false;haveRemote=false;
            if(mode==Role::Client){close();status="HOST DISCONNECTED";return;}
            status="PLAYER LEFT - WAITING";
        }
    }
    if(mode==Role::Client&&!paired){
        connectingTime+=dt;
        if(connectingTime>8){close();status="CONNECTION TIMED OUT";}return;
    }
    if(!paired)return;
    if(mode==Role::Host){
        for(int i=0;i<2;++i){
            auto& p=players[i];guns[i].update(dt,false,false);
            if(p.life.update(dt)){
                glm::vec3 spawn=spawns[i];
                if(glm::distance(spawn,players[1-i].eye)<3)spawn=spawns[1-i];
                p.eye=world.safeSpawn(spawn);p.eyeHeight=MeshCollisionGrid::EYE_HEIGHT;
                std::cout<<"LAN respawn: "<<(i?"guest":"host")<<std::endl;
                ++p.generation;guns[i]={};moveAllowance=.7f;haveRemote=false;
            }
        }
    }
    sendLeft-=dt;
    if(sendLeft<=0){
        sendLeft=.05f;
        if(mode==Role::Host)snapshot(false);
        else{
            std::ostringstream out;out<<"MOVE "<<local().generation<<' ';writePose(out,local());send(out.str(),false);
        }
    }
    float blend=haveRemote ? 1-std::exp(-16.f*dt) : 1.f;
    remoteEye=glm::mix(remoteEye,remote().eye,blend);
    remoteYaw+=blend*std::remainder(remote().yaw-remoteYaw,360.f);
    haveRemote=true;enet_host_flush(socket);
}
