#pragma once
#include "combat_core.h"
#include "enemy_core.h"
#include <glm/glm.hpp>
#include <array>
#include <string>
struct _ENetHost;
struct _ENetPeer;
class CollisionWorld;

struct LanPlayer {
    glm::vec3 eye{};
    float yaw=-90,pitch=0,eyeHeight=1.7f;
    bool aiming=false;
    combat::PlayerLife life;
    int kills=0, generation=0, shots=0, hits=0;
    int confirmedAction=0,ammo=combat::Weapon::capacity,reserve=40;
    float reloadLeft=0;
};

class LanMatch {
public:
    enum class Role { Offline, Host, Client };
    static constexpr unsigned short port=19440;
    LanMatch()=default;
    LanMatch(const LanMatch&)=delete;
    ~LanMatch();
    bool host(const CollisionWorld& world,glm::vec3 spawn,unsigned short listenPort=port);
    bool join(const std::string& ip,unsigned short remotePort=port);
    void close();
    void tick(const CollisionWorld& world,float dt);
    void move(glm::vec3 eye,float yaw,float pitch,float height,bool aiming);
    void trigger(const CollisionWorld& world,bool reload);
    void syncWeapon(combat::Weapon& localGun);
    Role role() const {return mode;}
    bool connected() const {return paired;}
    const LanPlayer& local() const {return players[localId()];}
    const LanPlayer& remote() const {return players[1-localId()];}
    glm::vec3 remoteEye{};
    float remoteYaw=0;
    std::string status;
private:
    int localId() const {return mode==Role::Client?1:0;}
    Role mode=Role::Offline;
    _ENetHost* socket=nullptr;
    _ENetPeer* peer=nullptr;
    std::array<LanPlayer,2> players{};
    std::array<combat::Weapon,2> guns{};
    std::array<glm::vec3,2> spawns{};
    float sendLeft=0,connectingTime=0,moveAllowance=0;
    int sentActions=0,appliedAction=0;
    bool paired=false,haveRemote=false;
    void send(const std::string& data,bool reliable);
    void snapshot(bool reliable);
    void handle(const std::string& data,const CollisionWorld& world);
    void fire(int id,bool reload,const CollisionWorld& world);
};
