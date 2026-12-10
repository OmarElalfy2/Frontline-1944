#pragma once
// Battlefield particle effects: smoke columns, fires, embers, floating dust,
// bullet-impact dust and sparks.
//
// Particles are simulated on the CPU (position, velocity, age) and drawn as
// camera-facing quads ("billboards"). Their soft, irregular shapes come from
// procedural noise in shaders/particle.frag, so no sprite images are needed.
#include "shader.h"
#include <glm/glm.hpp>
#include <memory>
#include <random>
#include <vector>

enum class ParticleKind { Smoke = 0, Fire = 1, Ember = 2, Dust = 3, ImpactDust = 4, Spark = 5, GunSmoke = 6 };

struct ParticleEmitter
{
    glm::vec3 position;      // scaled world position
    ParticleKind kind;
    float rate;              // particles per second
    float spread;            // horizontal radius of the source
    float accumulator = 0.0f;
};

struct PointLight { glm::vec3 position; glm::vec3 color; };

class ParticleSystem
{
public:
    ParticleSystem();
    ~ParticleSystem();

    void setBudget(int maximumParticles) { budget = maximumParticles; }
    void addEmitter(glm::vec3 position, ParticleKind kind, float rate, float spread);
    void impact(glm::vec3 position, glm::vec3 normal);   // bullet hits a wall or the ground
    void muzzleSmoke(glm::vec3 position, glm::vec3 direction); // thin puff after each shot

    void update(float deltaTime, glm::vec3 cameraPosition, float windTime);
    void draw(const glm::mat4& view, const glm::mat4& projection,
              unsigned int sceneDepthTexture, glm::vec2 screenSize,
              glm::vec3 sunDirection, glm::vec3 sunColor, float time);

    // Flickering fire lights for the world shader (at most `count`).
    std::vector<PointLight> fireLights(float time, int count) const;
    int liveCount() const { return static_cast<int>(particles.size()); }

private:
    struct Particle
    {
        glm::vec3 position, velocity;
        float age, life, size, growth, rotation, spin, seed;
        ParticleKind kind;
    };

    std::vector<Particle> particles;
    std::vector<ParticleEmitter> emitters;
    std::vector<float> vertices;
    std::mt19937 random{1944};   // fixed seed: identical behaviour every run
    int budget = 900;
    unsigned int vao = 0, vbo = 0;
    std::unique_ptr<Shader> shader;

    float uniform(float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); }
    void spawn(const ParticleEmitter& emitter);
};
