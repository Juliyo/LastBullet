#pragma once
// Short lived visuals: particles, tracers, bullet decals and the dynamic
// lights they cast. Driven by GameEvents, independent from the simulation.
#include "core/math.hpp"
#include <raylib.h>
#include <vector>

namespace lb::gfx
{
struct DynamicLight
{
    Vec3 position, color;
    float range = 10, life = 0, duration = 0;
};

class Effects
{
  public:
    Effects();
    ~Effects();
    Effects(const Effects &) = delete;
    Effects &operator=(const Effects &) = delete;

    void muzzle(Vec3 at, Vec3 dir, bool heavy);
    void tracer(Vec3 from, Vec3 to, bool sniper);
    void impact(Vec3 at, Vec3 normal);
    void hit(Vec3 at);
    void explosion(Vec3 at);
    void rocketTrail(Vec3 at, Vec3 velocity, float dt);
    void spawnFlash(Vec3 at);
    void pickup(Vec3 at, Color color);
    void addShake(float amount)
    {
        shake = std::min(1.f, shake + amount);
    }

    void update(float dt);
    void draw(const Camera3D &camera, Shader sprite) const;
    void collectLights(std::vector<DynamicLight> &out) const;
    float shakeAmount() const
    {
        return shake;
    }

  private:
    struct Particle
    {
        Vec3 position, velocity;
        float life, duration, size, grow, drag, gravity, spin, angle;
        Color color;
        bool additive, smoke;
    };
    struct Tracer
    {
        Vec3 a, b;
        float life, duration, width;
        Color color;
    };
    struct Decal
    {
        Vec3 position, normal;
        float life, size;
    };
    std::vector<Particle> particles;
    std::vector<Tracer> tracers;
    std::vector<Decal> decals;
    std::vector<DynamicLight> lights;
    Texture glow{}, smoke{}, hole{};
    Random random{77};
    float shake = 0;
    void emit(const Particle &p);
};
} // namespace lb::gfx
