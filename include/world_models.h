#pragma once
#include <memory>
#include <string>
#include <glm/glm.hpp>

bool importedWorldHas(const std::string& key);

class CollisionWorld;

class WorldModels {
public:
    WorldModels();
    ~WorldModels();
    bool has(const std::string& key) const;
    void draw(unsigned int shaderID) const;

    void drawWater(
        unsigned int shaderID,
        float time
    ) const;
    void drawDepth(unsigned int shaderID) const;

    // Third-person rifle at a soldier's rifle socket (scaled world space).
    bool hasRifle() const;
    void drawRifle(unsigned int shaderID, const glm::mat4& socket, bool depth) const;

    void addColliders(
        CollisionWorld& collision
    ) const;
    void destroy();
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
