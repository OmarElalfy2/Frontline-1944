#include "lan_match.h"
#include "collision.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <stdexcept>

void check(bool ok,const char* message){if(!ok){std::cerr<<"LAN check failed: "<<message<<'\n';std::exit(1);}}
int main(){
    CollisionWorld world(40);LanMatch host,client;
    constexpr unsigned short testPort=39440;
    check(host.host(world,{0,1.7f,0},testPort),"listen");
    check(client.join("127.0.0.1",testPort),"join");
    auto tick=[&](int frames){
        for(int i=0;i<frames;++i){
            host.tick(world,.02f);client.tick(world,.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    tick(40);check(host.connected()&&client.connected(),"two peers");
    auto original=client.local().eye;
    client.move(original+glm::vec3(.15f,0,0),90,0,1.7f,true);tick(20);
    check(host.remote().aiming && host.remoteEye.x>.1f && host.remoteEye.x<.16f,"pose replication and interpolation");
    for(int i=0;i<3;++i){client.trigger(world,false);tick(16);}
    check(host.local().life.health==0 && host.local().life.deaths==1,"host damage and death");
    check(client.local().kills==1 && client.remote().life.health==0,"score replication");
    combat::Weapon predicted;client.syncWeapon(predicted);
    check(predicted.ammo==5,"guest authoritative ammo");
    client.trigger(world,true);tick(110);
    check(client.local().ammo==8 && client.local().reserve==37,"guest reload replicated");
    int oldGeneration=host.local().generation;tick(160);
    check(host.local().generation>oldGeneration && client.remote().life.health==100,"authoritative respawn");
    world.addBox({-2,0,-4},{2,4,-3},glm::mat4(1));
    host.trigger(world,false);tick(15);check(client.local().life.health==100,"network cover");
    client.close();tick(30);check(!host.connected()&&host.role()==LanMatch::Role::Host,"guest disconnect");
    check(client.join("127.0.0.1",testPort),"rejoin");tick(30);check(client.connected(),"reconnected");
    host.close();tick(30);check(!client.connected()&&client.role()==LanMatch::Role::Offline,"host disconnect");
    std::cout<<"Two-player loopback match passed\n";
}
