#pragma once
// Short lived visuals: particles, tracers, bullet decals and the dynamic
// lights they cast. Driven by GameEvents, independent from the simulation.
#include "core/math.hpp"
#include "sim/map.hpp"
#include <memory>
#include <raylib.h>
#include <span>
#include <vector>

namespace lb
{
class PhysicsWorld;
}
namespace lb::gfx
{
struct DynamicLight
{
    Vec3 position, color;
    float range = 10, life = 0, duration = 0;
};

struct Pad
{
    Vec3 centre;
    Color light;
    float charge;
};
Color pickupColor(PickupKind kind);

// The reactor core of Núcleo as the renderer presents it this frame.
struct CoreGlow
{
    bool visible = false, beam = false;
    Vec3 centre, floor;
    float heat = 0;   // 0..1
    float charge = 1; // below one while its site powers up
};
Color coreColor(float heat);

// A place that matters in Atraco: the vault, the stations, the loot on the
// floor or a fallen team mate.
struct Beacon
{
    Vec3 floor, ring;
    Color colour;
    float progress = 0; // of whatever is being done here, 0..1
    bool tall = false;  // with a column of light to find it from afar
};

// The cargo craft only exists in presentation space. The opaque hull and
// the additive exhaust share a transform; neither enters the physics world.
struct Ferry
{
    Vec3 centre;
    Mat3 basis;
    static Ferry at(float time);
};

// Light with a shape: searchlights, shields and healing beams.
struct Aura
{
    enum Kind
    {
        Cone,
        Dome,
        Beam
    } kind;
    Vec3 from, to;
    float radius, strength; // strength: 0..1
    Color colour;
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
    void hit(Vec3 at, Vec3 from, bool head);
    void eliminate(Vec3 at, Color colour); // a pilot falls apart into shards and light
    void explosion(Vec3 at, Vec3 normal);
    void boost(Vec3 at, Vec3 heading = {});
    void landing(Vec3 at, float speed);
    void rocketTrail(Vec3 at, Vec3 velocity, float dt);
    void spawnFlash(Vec3 at, Color team);
    void pickup(Vec3 at, Color color);
    void coreBlast(Vec3 at);
    void collapse(Vec3 at, const Mat3 &basis, Vec3 half, bool floor, bool furnishing);
    void rubbleDust(Vec3 at, Vec3 velocity, float size, bool red); // masonry giving way
    void shards(Vec3 at, Vec3 velocity);                    // a pane bursting
    void burn(Vec3 at, float radius, float dt);                       // one frame of a fire
    void poison(Vec3 at, float radius, float dt);                     // and of a cloud of gas
    void shellTrail(Vec3 at, Color colour, float dt);
    void meteorTrail(Vec3 at, Vec3 velocity, float dt);
    void confetti(Vec3 at, int count);
    void wave(Vec3 at, Vec3 normal, float radius, Color colour, float time = .5f);
    void cash(Vec3 at, Color colour);
    // A vault paid out: a pillar of light, money and confetti, and fireworks over the station.
    void cashout(Vec3 at, Color colour);
    void addShake(float amount)
    {
        shake = std::min(1.f, shake + amount);
    }

    void clear();
    void update(float dt);
    // Works out aside what is to be seen; draw() waits for it. In between,
    // nothing may be added here nor change in what is passed.
    void prepare(const Camera3D &camera, std::span<const Pad> pads, const MapData &map, float time, int quality,
                 const Ferry &ferry, const CoreGlow &core, std::span<const Beacon> beacons, std::span<const Aura> auras,
                 Texture screen, const PhysicsWorld *physics);
    void draw(Shader sprite, float time);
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
    struct Pulse
    {
        Vec3 centre, normal;
        float age, duration, radius;
        Color colour;
        bool blast = false;
    };
    struct Firework
    {
        Vec3 position, velocity;
        float fuse;
        Color colour;
    };
    std::vector<Firework> fireworks;
    void pulse(Pulse effect);
    std::vector<Pulse> pulses;
    std::vector<Particle> particles;
    std::vector<Tracer> tracers;
    std::vector<Decal> decals;
    std::vector<DynamicLight> lights;
    Texture glow{}, smoke{}, hole{}, flame{};
    Random random{77};
    float shake = 0;
    void emit(const Particle &p);
    struct Studio;
    std::unique_ptr<Studio> studio;
    void write(Studio &room, const Camera3D &camera, std::span<const Pad> pads, const MapData &map, float time, int quality,
               const Ferry &ferry, const CoreGlow &core, std::span<const Beacon> beacons, std::span<const Aura> auras,
               Texture screen, const PhysicsWorld *physics) const;
};
} // namespace lb::gfx
