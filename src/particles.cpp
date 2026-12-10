#include "particles.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>

ParticleSystem::ParticleSystem()
{
    shader = std::make_unique<Shader>("shaders/particle.vert", "shaders/particle.frag");

    // Vertex layout: position(3) corner(2) colourAlpha(4) params(3: kind, seed, age01)
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const int stride = 12 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(5 * sizeof(float)));
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(9 * sizeof(float)));
    for (int i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
    glBindVertexArray(0);
}

ParticleSystem::~ParticleSystem()
{
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    if (shader) shader->destroy();
}

void ParticleSystem::addEmitter(glm::vec3 position, ParticleKind kind, float rate, float spread)
{
    emitters.push_back({position, kind, rate, spread});
}

void ParticleSystem::spawn(const ParticleEmitter& emitter)
{
    if (static_cast<int>(particles.size()) >= budget) return;

    Particle p{};
    float angle = uniform(0.0f, 6.2831f);
    float radius = emitter.spread * std::sqrt(uniform(0.0f, 1.0f));
    p.position = emitter.position + glm::vec3(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
    p.kind = emitter.kind;
    p.age = 0.0f;
    p.rotation = uniform(0.0f, 6.2831f);
    p.seed = uniform(0.0f, 100.0f);

    switch (emitter.kind)
    {
    case ParticleKind::Smoke:   // slow, growing, long-lived columns
        p.velocity = {uniform(-0.15f, 0.15f), uniform(0.9f, 1.5f), uniform(-0.15f, 0.15f)};
        p.life = uniform(7.0f, 10.0f); p.size = uniform(0.9f, 1.4f); p.growth = uniform(0.45f, 0.7f);
        p.spin = uniform(-0.25f, 0.25f);
        break;
    case ParticleKind::Fire:
        p.velocity = {uniform(-0.2f, 0.2f), uniform(0.8f, 1.6f), uniform(-0.2f, 0.2f)};
        p.life = uniform(0.5f, 0.9f); p.size = uniform(0.45f, 0.8f); p.growth = -0.3f;
        p.spin = uniform(-1.5f, 1.5f);
        break;
    case ParticleKind::Ember:
        p.velocity = {uniform(-0.5f, 0.5f), uniform(1.5f, 3.2f), uniform(-0.5f, 0.5f)};
        p.life = uniform(1.5f, 3.0f); p.size = uniform(0.03f, 0.06f); p.growth = 0.0f;
        break;
    case ParticleKind::Dust:    // floating motes that catch the sunlight
        p.velocity = {uniform(-0.12f, 0.12f), uniform(-0.03f, 0.06f), uniform(-0.12f, 0.12f)};
        p.position.y = emitter.position.y + uniform(-1.6f, 2.5f);
        p.life = uniform(5.0f, 9.0f); p.size = uniform(0.012f, 0.03f); p.growth = 0.0f;
        break;
    default:
        break;
    }
    p.life = std::max(p.life, 0.1f);
    particles.push_back(p);
}

void ParticleSystem::impact(glm::vec3 position, glm::vec3 normal)
{
    // A burst of dust that drifts away from the surface plus a few sparks.
    for (int i = 0; i < 7 && static_cast<int>(particles.size()) < budget; ++i)
    {
        Particle p{};
        p.kind = ParticleKind::ImpactDust;
        p.position = position + normal * 0.05f;
        p.velocity = normal * uniform(0.6f, 1.8f) + glm::vec3(uniform(-0.5f, 0.5f), uniform(0.1f, 0.8f), uniform(-0.5f, 0.5f));
        p.life = uniform(0.9f, 1.6f); p.size = uniform(0.12f, 0.25f); p.growth = uniform(0.6f, 1.0f);
        p.rotation = uniform(0.0f, 6.28f); p.spin = uniform(-1.0f, 1.0f); p.seed = uniform(0.0f, 100.0f);
        particles.push_back(p);
    }
    for (int i = 0; i < 5 && static_cast<int>(particles.size()) < budget; ++i)
    {
        Particle p{};
        p.kind = ParticleKind::Spark;
        p.position = position + normal * 0.03f;
        p.velocity = normal * uniform(2.0f, 5.0f) + glm::vec3(uniform(-2.f, 2.f), uniform(0.f, 3.f), uniform(-2.f, 2.f));
        p.life = uniform(0.15f, 0.35f); p.size = uniform(0.02f, 0.04f);
        p.seed = uniform(0.0f, 100.0f);
        particles.push_back(p);
    }
}

void ParticleSystem::muzzleSmoke(glm::vec3 position, glm::vec3 direction)
{
    for (int i = 0; i < 3 && static_cast<int>(particles.size()) < budget; ++i)
    {
        Particle p{};
        p.kind = ParticleKind::GunSmoke;
        p.position = position + direction * uniform(0.0f, 0.25f);
        p.velocity = direction * uniform(0.6f, 1.4f) + glm::vec3(uniform(-0.1f, 0.1f), uniform(0.15f, 0.4f), uniform(-0.1f, 0.1f));
        p.life = uniform(0.9f, 1.6f); p.size = uniform(0.04f, 0.07f); p.growth = uniform(0.2f, 0.32f);
        p.rotation = uniform(0.0f, 6.28f); p.spin = uniform(-0.6f, 0.6f); p.seed = uniform(0.0f, 100.0f);
        particles.push_back(p);
    }
}

void ParticleSystem::update(float deltaTime, glm::vec3 cameraPosition, float windTime)
{
    // Ambient dust follows the player so the air always feels thick.
    for (auto& emitter : emitters)
    {
        if (emitter.kind == ParticleKind::Dust)
            emitter.position = cameraPosition;
        emitter.accumulator += emitter.rate * deltaTime;
        while (emitter.accumulator >= 1.0f)
        {
            emitter.accumulator -= 1.0f;
            spawn(emitter);
        }
    }

    // A gentle, slowly changing wind bends every smoke column the same way.
    glm::vec3 wind(0.55f + 0.25f * std::sin(windTime * 0.13f), 0.0f, 0.25f + 0.15f * std::cos(windTime * 0.09f));

    for (auto& p : particles)
    {
        p.age += deltaTime;
        p.rotation += p.spin * deltaTime;
        p.size = std::max(0.01f, p.size + p.growth * deltaTime);

        switch (p.kind)
        {
        case ParticleKind::Smoke:
            p.velocity += (wind - glm::vec3(p.velocity.x, 0.0f, p.velocity.z)) * 0.25f * deltaTime;
            p.velocity.y *= 1.0f - 0.08f * deltaTime;
            break;
        case ParticleKind::Ember:
            p.velocity += glm::vec3(std::sin(p.age * 3.0f + p.seed), 0.0f, std::cos(p.age * 2.7f + p.seed)) * 1.5f * deltaTime;
            p.velocity += wind * 0.6f * deltaTime;
            break;
        case ParticleKind::GunSmoke:
        case ParticleKind::ImpactDust:
            p.velocity *= 1.0f - 2.5f * deltaTime;
            p.velocity.y -= 0.3f * deltaTime;
            break;
        case ParticleKind::Spark:
            p.velocity.y -= 9.8f * deltaTime;
            break;
        case ParticleKind::Dust:
            p.velocity += glm::vec3(std::sin(p.age + p.seed), 0.0f, std::cos(p.age * 0.8f + p.seed)) * 0.02f * deltaTime;
            break;
        default:
            break;
        }
        p.position += p.velocity * deltaTime;
    }

    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.age >= p.life; }),
                    particles.end());
}

std::vector<PointLight> ParticleSystem::fireLights(float time, int count) const
{
    std::vector<PointLight> lights;
    for (const auto& emitter : emitters)
    {
        if (emitter.kind != ParticleKind::Fire || static_cast<int>(lights.size()) >= count) continue;
        float flicker = 0.75f + 0.15f * std::sin(time * 13.0f + emitter.position.x) +
                        0.1f * std::sin(time * 23.0f + emitter.position.z);
        lights.push_back({emitter.position + glm::vec3(0, 0.8f, 0), glm::vec3(9.0f, 4.2f, 1.4f) * flicker});
    }
    return lights;
}

void ParticleSystem::draw(const glm::mat4& view, const glm::mat4& projection,
                          unsigned int sceneDepthTexture, glm::vec2 screenSize,
                          glm::vec3 sunDirection, glm::vec3 sunColor, float time)
{
    if (particles.empty()) return;

    // Draw back-to-front so overlapping transparent smoke blends correctly.
    std::vector<std::pair<float, const Particle*>> order;
    order.reserve(particles.size());
    for (const auto& p : particles)
        order.push_back({(view * glm::vec4(p.position, 1.0f)).z, &p});
    std::sort(order.begin(), order.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    // Billboards face the camera: use the camera's right and up vectors.
    glm::vec3 right(view[0][0], view[1][0], view[2][0]);
    glm::vec3 up(view[0][1], view[1][1], view[2][1]);

    vertices.clear();
    for (const auto& [depth, p] : order)
    {
        float t = p->age / p->life;
        glm::vec4 color(1.0f);
        switch (p->kind)
        {
        case ParticleKind::Smoke:      color = {0.16f, 0.15f, 0.14f, 0.55f * std::sin(3.1416f * std::sqrt(t))}; break;
        case ParticleKind::Fire:       color = {1.0f, 0.55f, 0.18f, 1.0f - t}; break;
        case ParticleKind::Ember:      color = {1.0f, 0.45f, 0.12f, 1.0f - t}; break;
        case ParticleKind::Dust:       color = {0.85f, 0.78f, 0.65f, 0.6f * std::sin(3.1416f * t)}; break;
        case ParticleKind::ImpactDust: color = {0.55f, 0.48f, 0.40f, 0.7f * (1.0f - t)}; break;
        case ParticleKind::Spark:      color = {1.0f, 0.75f, 0.35f, 1.0f - t}; break;
        case ParticleKind::GunSmoke:   color = {0.50f, 0.50f, 0.48f, 0.16f * (1.0f - t)}; break;
        }

        float c = std::cos(p->rotation), s = std::sin(p->rotation);
        glm::vec3 axisX = (right * c + up * s) * p->size;
        glm::vec3 axisY = (-right * s + up * c) * p->size;
        // Sparks and embers are stretched along their motion for a streak look.
        if (p->kind == ParticleKind::Spark || p->kind == ParticleKind::Ember)
        {
            axisX = right * p->size;
            axisY = up * p->size + p->velocity * 0.02f;
        }

        const glm::vec2 corners[6] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
        for (const auto& corner : corners)
        {
            glm::vec3 position = p->position + axisX * corner.x + axisY * corner.y;
            vertices.insert(vertices.end(), {position.x, position.y, position.z, corner.x, corner.y,
                                             color.r, color.g, color.b, color.a,
                                             static_cast<float>(p->kind), p->seed, t});
        }
    }

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STREAM_DRAW);

    // Transparent pass: test against the scene depth but do not write depth.
    // Premultiplied alpha lets one blend mode do both smoke (alpha) and fire (additive).
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);

    shader->use();
    unsigned int id = shader->ID;
    glUniformMatrix4fv(glGetUniformLocation(id, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(id, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniform2fv(glGetUniformLocation(id, "screenSize"), 1, glm::value_ptr(screenSize));
    glUniform3fv(glGetUniformLocation(id, "sunDirection"), 1, glm::value_ptr(sunDirection));
    glUniform3fv(glGetUniformLocation(id, "sunColor"), 1, glm::value_ptr(sunColor));
    glUniform1f(glGetUniformLocation(id, "time"), time);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneDepthTexture);
    glUniform1i(glGetUniformLocation(id, "sceneDepth"), 0);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 12));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}
