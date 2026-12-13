#include "client/effects.hpp"
#include <algorithm>
#include <rlgl.h>

namespace lb::gfx
{
namespace
{
Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Texture procedural(int size, auto shade)
{
    Image img = GenImageColor(size, size, BLANK);
    auto *px = static_cast<Color *>(img.data);
    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            float u = (x + .5f) / size * 2 - 1, v = (y + .5f) / size * 2 - 1;
            px[y * size + x] = shade(u, v);
        }
    }
    Texture t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}
float hash(float x, float y)
{
    float h = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - std::floor(h);
}
float valueNoise(float x, float y)
{
    float ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hash(ix, iy), b = hash(ix + 1, iy), c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
} // namespace

Effects::Effects()
{
    glow = procedural(64, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float a = std::clamp(std::exp(-d * d * 5.f) - .007f, 0.f, 1.f);
        return Color{255, 255, 255, (unsigned char)(a * 255)};
    });
    smoke = procedural(128, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float n = valueNoise(u * 4 + 9, v * 4 + 3) * .6f + valueNoise(u * 9, v * 9) * .4f;
        float a = std::clamp((1 - d) * 1.4f, 0.f, 1.f) * (.45f + .55f * n);
        return Color{255, 255, 255, (unsigned char)(a * a * 255)};
    });
    hole = procedural(64, [](float u, float v) {
        float d = std::sqrt(u * u + v * v);
        float a = d < .35f ? 1.f : std::clamp(1 - (d - .35f) / .6f, 0.f, 1.f) * .7f;
        unsigned char c = (unsigned char)(d < .3f ? 10 : 40);
        return Color{c, c, c, (unsigned char)(a * 255)};
    });
}

Effects::~Effects()
{
    UnloadTexture(glow);
    UnloadTexture(smoke);
    UnloadTexture(hole);
}

void Effects::emit(const Particle &p)
{
    if (particles.size() < 2500)
    {
        particles.push_back(p);
    }
}

void Effects::muzzle(Vec3 at, Vec3 dir, bool heavy)
{
    lights.push_back({at + dir * .5f, Vec3{1.f, .72f, .38f} * (heavy ? 60.f : 34.f), heavy ? 14.f : 9.f, .06f, .06f});
    for (int i = 0; i < (heavy ? 10 : 5); i++)
    {
        emit({at + dir * random.range(0, .4f),
              dir * random.range(2, 9) + Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)},
              0,
              random.range(.04f, .08f),
              random.range(.25f, .5f) * (heavy ? 1.6f : 1.f),
              2,
              6,
              0,
              0,
              random.range(0, 6.28f),
              {255, 190, 110, 255},
              true,
              false});
    }
}

void Effects::tracer(Vec3 from, Vec3 to, bool sniper)
{
    tracers.push_back({from, to, 0, sniper ? .35f : .07f, sniper ? .06f : .025f,
                       sniper ? Color{140, 220, 255, 255} : Color{255, 214, 150, 255}});
}

void Effects::impact(Vec3 at, Vec3 normal)
{
    for (int i = 0; i < 9; i++)
    {
        Vec3 d = (normal + Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)} * .8f).normalized();
        emit({at,
              d * random.range(4, 14),
              0,
              random.range(.15f, .4f),
              .07f,
              -.1f,
              1.5f,
              22,
              0,
              0,
              {255, 200, 120, 255},
              true,
              false});
    }
    for (int i = 0; i < 3; i++)
    {
        emit({at + normal * .1f,
              normal * random.range(.4f, 1.2f),
              0,
              random.range(.6f, 1.2f),
              .3f,
              1.4f,
              1.5f,
              -.3f,
              random.range(-1, 1),
              random.range(0, 6.28f),
              {150, 145, 140, 110},
              false,
              true});
    }
    lights.push_back({at + normal * .3f, {9, 6, 3}, 4, .05f, .05f});
    if (decals.size() > 96)
    {
        decals.erase(decals.begin());
    }
    decals.push_back({at + normal * .015f, normal, 0, random.range(.16f, .24f)});
}

void Effects::hit(Vec3 at)
{
    for (int i = 0; i < 12; i++)
    {
        Vec3 d{random.range(-1, 1), random.range(-.3f, 1), random.range(-1, 1)};
        emit({at,
              d * random.range(2, 7),
              0,
              random.range(.2f, .45f),
              .12f,
              -.1f,
              2,
              14,
              0,
              0,
              {255, 70, 40, 255},
              true,
              false});
    }
}

void Effects::explosion(Vec3 at)
{
    lights.push_back({at + Vec3{0, 1, 0}, {500, 260, 90}, 28, .55f, .55f});
    for (int i = 0; i < 45; i++)
    {
        Vec3 d = Vec3{random.range(-1, 1), random.range(-.4f, 1), random.range(-1, 1)}.normalized();
        emit({at,
              d * random.range(3, 15),
              0,
              random.range(.25f, .6f),
              random.range(1.5f, 3.f),
              3,
              3.5f,
              -2,
              0,
              random.range(0, 6.28f),
              {255, (unsigned char)random.range(120, 200), 70, 255},
              true,
              false});
    }
    for (int i = 0; i < 40; i++)
    {
        Vec3 d{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)};
        emit({at,
              d * random.range(8, 28),
              0,
              random.range(.4f, 1.f),
              .1f,
              0,
              .5f,
              18,
              0,
              0,
              {255, 220, 150, 255},
              true,
              false});
    }
    for (int i = 0; i < 26; i++)
    {
        Vec3 d = Vec3{random.range(-1, 1), random.range(0, 1), random.range(-1, 1)}.normalized();
        emit({at + d,
              d * random.range(1, 5),
              0,
              random.range(1.6f, 3.2f),
              random.range(2.f, 3.5f),
              2.2f,
              1.1f,
              -.6f,
              random.range(-.8f, .8f),
              random.range(0, 6.28f),
              {70, 66, 64, 150},
              false,
              true});
    }
    decals.push_back({at, {0, 1, 0}, -3, 2.6f});
}

void Effects::rocketTrail(Vec3 at, Vec3 velocity, float dt)
{
    Vec3 back = velocity.normalized() * -1;
    int n = std::max(1, int(dt * 90));
    for (int i = 0; i < n; i++)
    {
        emit({at + back * random.range(.4f, 1.f),
              back * 3 + Vec3{random.range(-.5f, .5f), random.range(-.2f, .8f), random.range(-.5f, .5f)},
              0,
              random.range(.9f, 1.6f),
              .35f,
              1.6f,
              1.2f,
              -.4f,
              random.range(-1, 1),
              random.range(0, 6.28f),
              {190, 185, 180, 120},
              false,
              true});
    }
    emit({at + back * .6f, back * 6, 0, .08f, .55f, -2, 2, 0, 0, 0, {255, 170, 80, 255}, true, false});
    lights.push_back({at + back * .5f, {40, 18, 5}, 9, dt * 1.5f, dt * 1.5f});
}

void Effects::spawnFlash(Vec3 at)
{
    lights.push_back({at + Vec3{0, 2, 0}, {10, 30, 40}, 10, .6f, .6f});
    for (int i = 0; i < 30; i++)
    {
        float a = random.range(0, 6.28f);
        emit({at + Vec3{std::cos(a) * .7f, random.range(0, 3.5f), std::sin(a) * .7f},
              {0, random.range(1, 4), 0},
              0,
              random.range(.4f, .8f),
              .12f,
              -.1f,
              1,
              0,
              0,
              0,
              {110, 230, 255, 255},
              true,
              false});
    }
}

void Effects::pickup(Vec3 at, Color color)
{
    lights.push_back({at, Vec3{color.r / 255.f, color.g / 255.f, color.b / 255.f} * 18, 7, .3f, .3f});
    for (int i = 0; i < 24; i++)
    {
        float a = random.range(0, 6.28f);
        emit({at, Vec3{std::cos(a), random.range(.5f, 2), std::sin(a)} * 3, 0, random.range(.3f, .6f), .1f, -.1f, 2, 4,
              0, 0, color, true, false});
    }
}

void Effects::update(float dt)
{
    shake = std::max(0.f, shake - dt * 1.8f);
    for (auto &p : particles)
    {
        p.life += dt;
        p.velocity *= std::exp(-p.drag * dt);
        p.velocity.y -= p.gravity * dt;
        p.position += p.velocity * dt;
        p.size = std::max(.01f, p.size + p.grow * dt);
        p.angle += p.spin * dt;
    }
    std::erase_if(particles, [](const Particle &p) { return p.life >= p.duration; });
    for (auto &t : tracers)
    {
        t.life += dt;
    }
    std::erase_if(tracers, [](const Tracer &t) { return t.life >= t.duration; });
    for (auto &d : decals)
    {
        d.life += dt;
    }
    std::erase_if(decals, [](const Decal &d) { return d.life > 20; });
    for (auto &l : lights)
    {
        l.life -= dt;
    }
    std::erase_if(lights, [](const DynamicLight &l) { return l.life <= 0; });
}

void Effects::collectLights(std::vector<DynamicLight> &out) const
{
    for (const auto &l : lights)
    {
        DynamicLight copy = l;
        float k = l.duration > 0 ? l.life / l.duration : 1;
        copy.color = l.color * std::sqrt(std::clamp(k, 0.f, 1.f));
        out.push_back(copy);
    }
}

void Effects::draw(const Camera3D &camera, Shader sprite) const
{
    Vec3 eye{camera.position.x, camera.position.y, camera.position.z};
    rlDisableDepthMask();
    BeginShaderMode(sprite);
    int loc = GetShaderLocation(sprite, "intensity");
    auto intensity = [&](float v) { SetShaderValue(sprite, loc, &v, SHADER_UNIFORM_FLOAT); };

    // Decals: alpha blended quads lying on surfaces.
    intensity(1);
    BeginBlendMode(BLEND_ALPHA);
    rlSetTexture(hole.id);
    rlBegin(RL_QUADS);
    for (const auto &d : decals)
    {
        float fade = d.life < 0 ? 1 : std::clamp((20 - d.life) / 4, 0.f, 1.f);
        Vec3 n = d.normal;
        Vec3 t = std::abs(n.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}.cross(n).normalized();
        Vec3 b = n.cross(t);
        float s = d.size;
        rlColor4ub(255, 255, 255, (unsigned char)(fade * (d.size > 1 ? 150 : 230)));
        Vec3 c[4] = {d.position - t * s - b * s, d.position + t * s - b * s, d.position + t * s + b * s,
                     d.position - t * s + b * s};
        float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for (int i = 0; i < 4; i++)
        {
            rlTexCoord2f(uv[i][0], uv[i][1]);
            rlVertex3f(c[i].x, c[i].y, c[i].z);
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();

    // Smoke, sorted back to front.
    std::vector<const Particle *> order;
    for (const auto &p : particles)
    {
        if (p.smoke)
        {
            order.push_back(&p);
        }
    }
    std::sort(order.begin(), order.end(),
              [&](auto *a, auto *b) { return (a->position - eye).lengthSq() > (b->position - eye).lengthSq(); });
    intensity(.55f);
    for (const auto *p : order)
    {
        float k = p->life / p->duration;
        Color c = p->color;
        c.a = (unsigned char)(c.a * std::min(1.f, k * 6) * (1 - k));
        DrawBillboardPro(camera, smoke, {0, 0, float(smoke.width), float(smoke.height)}, rv(p->position), {0, 1, 0},
                         {p->size, p->size}, {p->size / 2, p->size / 2}, p->angle * RAD2DEG, c);
    }
    rlDrawRenderBatchActive();
    EndBlendMode();

    // Additive glows and sparks.
    BeginBlendMode(BLEND_ADDITIVE);
    intensity(6);
    for (const auto &p : particles)
    {
        if (p.smoke)
        {
            continue;
        }
        float k = p.life / p.duration;
        Color c = p.color;
        c.a = (unsigned char)(255 * (1 - k));
        DrawBillboardPro(camera, glow, {0, 0, float(glow.width), float(glow.height)}, rv(p.position), {0, 1, 0},
                         {p.size, p.size}, {p.size / 2, p.size / 2}, 0, c);
    }
    rlDrawRenderBatchActive();
    intensity(9);
    rlSetTexture(glow.id);
    rlBegin(RL_QUADS);
    for (const auto &t : tracers)
    {
        float k = 1 - t.life / t.duration;
        Vec3 axis = (t.b - t.a);
        float length = axis.length();
        if (length < .01f)
        {
            continue;
        }
        // The bullet streak travels along the line.
        float head = std::min(1.f, t.life / t.duration * 1.6f);
        Vec3 a = t.a + axis * std::max(0.f, head - .35f), b = t.a + axis * head;
        Vec3 side = axis.cross(eye - (a + b) * .5f).normalized() * t.width;
        rlColor4ub(t.color.r, t.color.g, t.color.b, (unsigned char)(255 * k));
        Vec3 q[4] = {a - side, b - side, b + side, a + side};
        float uv[4][2] = {{.5f, 0}, {.5f, 0}, {.5f, 1}, {.5f, 1}};
        for (int i = 0; i < 4; i++)
        {
            rlTexCoord2f(uv[i][0], uv[i][1]);
            rlVertex3f(q[i].x, q[i].y, q[i].z);
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlSetTexture(0);
    EndBlendMode();
    EndShaderMode();
    rlEnableDepthMask();
}
} // namespace lb::gfx
