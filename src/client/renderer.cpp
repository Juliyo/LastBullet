#include "client/renderer.hpp"
#include "client/pilot.hpp"
#include "client/shaders.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <numeric>
#include <raymath.h>
#include <rlgl.h>
#include <stdexcept>
#include <tuple>

namespace lb::gfx
{
namespace
{
constexpr float kSoldierScale = rig::scale;
// Preserve the original view-model framing while increasing depth precision
// at the opposite end of the courtyard (notably the LCDs and decals).
constexpr float kViewShrink = .425f;
constexpr float kNear = .1f, kFar = 620;
// Depth offset, in normalized device units, between stacked coplanar props.
// About 1 cm at 20 m with the near plane above; far below a wall's thickness.
constexpr float kLayerBias = 5e-6f;
constexpr float kAdaptKey = .094f; // average luminance kept at the base exposure
const Vec3 orbitSun = Vec3{-.22f, .81f, .62f}.normalized();
const Vec3 eveningSun = Vec3{-.55f, .46f, .66f}.normalized();
const Vec3 &sunOver(const MapData &map)
{
    return map.arena == Arena::Distrito ? eveningSun : orbitSun;
}
// Bodies left on the floor: how many, how long they lie, and the final sink.
constexpr size_t kMaxCorpses = 12;
constexpr float kCorpseLife = 12.f, kCorpseSink = 2.f;
// Original blue, then orange, yellow and green teams, then extra colours.
constexpr float kTeamHues[8] = {.64f, .075f, .14f, .33f, 0, .8f, .5f, .92f};

// Fully saturated colour of a hue in 0..1.
Vec3 hueColor(float h)
{
    auto channel = [&](float o) { return std::clamp(std::abs(std::fmod(h * 6 + o, 6.f) - 3) - 1, 0.f, 1.f); };
    return {channel(0), channel(4), channel(2)};
}
Vector3 rv(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Vec3 vv(Vector3 v)
{
    return {v.x, v.y, v.z};
}

// world = t + r * (s * v)
Matrix compose(Vec3 t, const Mat3 &r, Vec3 s)
{
    Matrix m{};
    m.m0 = r.m[0][0] * s.x;
    m.m4 = r.m[0][1] * s.y;
    m.m8 = r.m[0][2] * s.z;
    m.m1 = r.m[1][0] * s.x;
    m.m5 = r.m[1][1] * s.y;
    m.m9 = r.m[1][2] * s.z;
    m.m2 = r.m[2][0] * s.x;
    m.m6 = r.m[2][1] * s.y;
    m.m10 = r.m[2][2] * s.z;
    m.m12 = t.x;
    m.m13 = t.y;
    m.m14 = t.z;
    m.m15 = 1;
    return m;
}
Mat3 fromColumns(Vec3 a, Vec3 b, Vec3 c)
{
    return {{{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z}}};
}
Vec3 center(const BoundingBox &b)
{
    return (vv(b.min) + vv(b.max)) * .5f;
}
float extent(const BoundingBox &b)
{
    Vec3 e = vv(b.max) - vv(b.min);
    return std::max({e.x, e.y, e.z, 1e-3f});
}
// Places a model so its bounding box centre sits at `at`, uniformly scaled.
Matrix fitted(const StaticModel *m, Vec3 at, const Mat3 &r, float scale)
{
    Vec3 c = center(m->bounds) * scale;
    return compose(at - r * c, r, {scale, scale, scale});
}

RenderTexture floatTarget(int w, int h, bool withDepth)
{
    RenderTexture rt{};
    rt.id = rlLoadFramebuffer();
    rlEnableFramebuffer(rt.id);
    rt.texture = {rlLoadTexture(nullptr, w, h, RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, 1), w, h, 1,
                  PIXELFORMAT_UNCOMPRESSED_R16G16B16A16};
    rlFramebufferAttach(rt.id, rt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (withDepth)
    {
        rt.depth = {rlLoadTextureDepth(w, h, false), w, h, 1, 19}; // sampled by the SSAO pass
        rlFramebufferAttach(rt.id, rt.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        // Window depth is affine across the screen on any plane, so bilinear
        // reads give the exact depth between texels. With nearest reads the
        // occlusion test on walls seen edge-on was off by up to half a texel of
        // slope, and the error repeating with the sub-texel phase of the
        // samples drew regular vertical stripes.
        SetTextureFilter(rt.depth, TEXTURE_FILTER_BILINEAR);
    }
    if (!rlFramebufferComplete(rt.id))
    {
        throw std::runtime_error("El driver no admite render targets HDR (OpenGL 3.3)");
    }
    rlDisableFramebuffer();
    SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(rt.texture, TEXTURE_WRAP_CLAMP);
    return rt;
}
void blit(Texture t, int w, int h)
{
    DrawTexturePro(t, {0, 0, float(t.width), -float(t.height)}, {0, 0, float(w), float(h)}, {0, 0}, 0, WHITE);
}

// Each clip of the 2017 soldier is its own mesh (see scripts/import-media.ps1).
constexpr const char *kClipFiles[] = {"characters/soldier_rifle_run.lbanim",   "characters/soldier_rifle_idle.lbanim",
                                      "characters/soldier_rifle_jump.lbanim",  "characters/soldier_rocket_run.lbanim",
                                      "characters/soldier_rocket_idle.lbanim", "characters/soldier_rocket_jump.lbanim",
                                      "characters/soldier_death.lbanim"};

void looped(int frames, float phase, int &a, int &b, float &t)
{
    int n = std::max(1, frames);
    float p = std::fmod(std::max(0.f, phase), float(n));
    a = int(p);
    b = (a + 1) % n;
    t = p - std::floor(p);
}
void clamped(int frames, float progress, int &a, int &b, float &t)
{
    float p = std::clamp(progress, 0.f, 1.f) * float(std::max(0, frames - 1));
    a = int(p);
    b = std::min(frames - 1, a + 1);
    t = p - std::floor(p);
}
} // namespace

Color skinColor(int skin)
{
    Vec3 c = hueColor(kTeamHues[size_t(skin) % std::size(kTeamHues)]) * .7f + Vec3{.3f, .3f, .3f};
    return {uint8_t(c.x * 255), uint8_t(c.y * 255), uint8_t(c.z * 255), 255};
}

Renderer::Renderer(const std::filesystem::path &assets) : root(assets)
{
    lit = LoadShaderFromMemory(gl::litVertex, gl::litFragment);
    xray = LoadShaderFromMemory(gl::litVertex, gl::xrayFragment);
    depth = LoadShaderFromMemory(gl::depthVertex, gl::depthFragment);
    sprite = LoadShaderFromMemory(nullptr, gl::spriteFragment);
    skyShader = LoadShaderFromMemory(nullptr, gl::sky);
    down = LoadShaderFromMemory(nullptr, gl::downsample);
    up = LoadShaderFromMemory(nullptr, gl::upsample);
    composite = LoadShaderFromMemory(nullptr, gl::composite);
    ssao = LoadShaderFromMemory(nullptr, gl::ssao);
    ssaoBlur = LoadShaderFromMemory(nullptr, gl::ssaoBlur);
    luminance = LoadShaderFromMemory(nullptr, gl::luminance);
    ssr = LoadShaderFromMemory(nullptr, gl::reflections);
    for (Shader s : {lit, depth, sprite, skyShader, down, up, composite, ssao, ssaoBlur, luminance, ssr})
    {
        if (!IsShaderValid(s) || s.id == rlGetShaderIdDefault())
        {
            throw std::runtime_error("No se pudieron compilar los shaders (se necesita OpenGL 3.3)");
        }
    }
    lit.locs[SHADER_LOC_MAP_EMISSION] = GetShaderLocation(lit, "emissionMap");
    lit.locs[SHADER_LOC_MAP_OCCLUSION] = GetShaderLocation(lit, "detailMap");
    depthSurface = GetShaderLocation(depth, "surface");
    lit.locs[SHADER_LOC_MAP_BRDF] = GetShaderLocation(lit, "shadowMap");
    auto L = [&](const char *n) { return GetShaderLocation(lit, n); };
    loc = {L("viewPos"),    L("sunDir"),       L("sunColor"),    L("skyAmbient"), L("groundAmbient"), L("fogColor"),
           L("fogDensity"), L("emissiveGain"), L("shadowTexel"), L("lightCount"), L("lightPos"),      L("lightColor"),
           L("lightDir"),   L("tint"),         L("lightVP"),     L("teamHue"),    L("rim"),           L("surface"),
           L("time"),       L("feet"),         L("bodyCount"),   L("depthBias"),  L("ghost")};

    textures = std::make_unique<TextureCache>(root);
    catalog = std::make_unique<MaterialCatalog>(root / "models.json");
    models = std::make_unique<ModelLibrary>(root, *textures, *catalog, lit);
    city = std::make_unique<City>(*models);
    for (size_t c = 0; c < kClipCount; c++)
    {
        clips[c] =
            std::make_unique<VertexAnimation>(root / kClipFiles[c], catalog->find(kClipFiles[c]), *textures, lit);
    }
    for (size_t c = 0; c < kClipCount; ++c)
    {
        clips[c]->prepareSuit(*clips[RifleIdle]);
        // Decode the original markers once. Runtime animation only blends
        // rigid segments; all pilots share the same two carried meshes.
        if (c < Death)
        {
            keys[c] = bakePoses(*clips[c], instance(actors.front(), c));
        }
    }
    detail = textures->get("textures/Barrera_Diffuse.png", textures->gray());
    nebula = textures->get("ui/LastBulletBackground.png", textures->black());
    SetTextureWrap(nebula, TEXTURE_WRAP_MIRROR_REPEAT);
    auto orbit = [&](const char *name) {
        auto image = textures->get(std::string("../art/orbit/2k_") + name + ".jpg", {});
        if (!image.id)
        {
            throw std::runtime_error(std::string("Falta la textura orbital ") + name);
        }
        return image;
    };
    earth = orbit("earth_daymap");
    night = orbit("earth_nightmap");
    clouds = orbit("earth_clouds");
    moon = orbit("moon");
    setQuality(2);
}

Renderer::~Renderer()
{
    for (auto &a : actors)
    {
        for (auto &p : a.poses)
        {
            p.reset();
        }
    }
    for (unsigned fbo : {shadowFbo, staticShadowFbo})
    {
        if (fbo)
        {
            rlUnloadFramebuffer(fbo); // also releases the attached depth texture
        }
    }
    for (Texture t : {shadowColor, staticShadowColor})
    {
        if (t.id)
        {
            rlUnloadTexture(t.id);
        }
    }
    if (hdr.id)
    {
        UnloadRenderTexture(hdr);
    }
    for (auto &b : bloom)
    {
        UnloadRenderTexture(b);
    }
    for (RenderTexture *t : {&ao, &aoBlurred, &reflected, &lum})
    {
        if (t->id)
        {
            UnloadRenderTexture(*t);
        }
    }
    models.reset();
    for (Shader s : {lit, depth, sprite, skyShader, down, up, composite, ssao, ssaoBlur, luminance, ssr, xray})
    {
        UnloadShader(s);
    }
}

void Renderer::setQuality(int q)
{
    quality = std::clamp(q, 0, 3);
    int size = quality == 0 ? 1024 : quality == 1 ? 2048 : 4096;
    if (shadowFbo && size == shadowSize)
    {
        return;
    }
    for (unsigned fbo : {shadowFbo, staticShadowFbo})
    {
        if (fbo)
        {
            rlUnloadFramebuffer(fbo); // also releases the attached depth texture
        }
    }
    for (Texture t : {shadowColor, staticShadowColor})
    {
        if (t.id)
        {
            rlUnloadTexture(t.id);
        }
    }
    shadowSize = size;
    auto target = [&](unsigned &fbo, Texture &color, Texture &depthMap) {
        fbo = rlLoadFramebuffer();
        rlEnableFramebuffer(fbo);
        color = {rlLoadTexture(nullptr, size, size, RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, 1), size, size, 1,
                 PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
        depthMap = {rlLoadTextureDepth(size, size, false), size, size, 1, 19};
        rlFramebufferAttach(fbo, color.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
        rlFramebufferAttach(fbo, depthMap.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(fbo))
        {
            throw std::runtime_error("No se pudo crear el mapa de sombras");
        }
        rlDisableFramebuffer();
    };
    target(shadowFbo, shadowColor, shadowDepth);
    target(staticShadowFbo, staticShadowColor, staticShadowDepth);
    staticShadowMap = nullptr;
    float texel = 1.f / float(size);
    SetShaderValue(lit, loc.shadowTexel, &texel, SHADER_UNIFORM_FLOAT);
}

void Renderer::resize()
{
    int w = std::max(16, GetRenderWidth()), h = std::max(16, GetRenderHeight());
    if (resolution > 0)
    {
        // The chosen number of lines, with the shape of the window.
        w = std::max(16, int(std::round(float(w) * float(resolution) / float(h))));
        h = resolution;
    }
    // Four coverage samples per output pixel on Ultra. Cap the supersampled
    // scene at 4K. The interface and text always stay at display resolution.
    if (quality == 3 && w < 3840 && h < 2160)
    {
        float s = std::min({2.f, 3840.f / float(w), 2160.f / float(h)});
        w = int(std::round(float(w) * s));
        h = int(std::round(float(h) * s));
    }
    if (w == width && h == height && hdr.id && (quality >= 2) == bool(reflected.id))
    {
        return;
    }
    width = w;
    height = h;
    if (hdr.id)
    {
        UnloadRenderTexture(hdr);
    }
    for (auto &b : bloom)
    {
        UnloadRenderTexture(b);
    }
    bloom.clear();
    for (RenderTexture *t : {&ao, &aoBlurred, &reflected})
    {
        if (t->id)
        {
            UnloadRenderTexture(*t);
        }
    }
    hdr = floatTarget(w, h, true);
    reflected = quality >= 2 ? floatTarget(w / 2, h / 2, false) : RenderTexture{};
    ao = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    aoBlurred = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    for (RenderTexture *t : {&ao, &aoBlurred})
    {
        SetTextureFilter(t->texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(t->texture, TEXTURE_WRAP_CLAMP);
    }
    if (!lum.id)
    {
        lum = floatTarget(1, 1, false);
        BeginTextureMode(lum);
        ClearBackground({40, 40, 40, 255});
        EndTextureMode();
    }
    int bw = w / 2, bh = h / 2;
    for (int i = 0; i < 6 && bw >= 8 && bh >= 8; i++, bw /= 2, bh /= 2)
    {
        bloom.push_back(floatTarget(bw, bh, false));
    }
}

void Renderer::drawStatic(const StaticModel *m, const Matrix &transform, Shader shader)
{
    if (!m)
    {
        return;
    }
    int surface = static_cast<int>(m->surface);
    if (shader.id == lit.id || shader.id == depth.id)
    {
        SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
    }
    float stretch = 1;
    if (culling)
    {
        stretch = std::sqrt(
            std::max({transform.m0 * transform.m0 + transform.m1 * transform.m1 + transform.m2 * transform.m2,
                      transform.m4 * transform.m4 + transform.m5 * transform.m5 + transform.m6 * transform.m6,
                      transform.m8 * transform.m8 + transform.m9 * transform.m9 + transform.m10 * transform.m10}));
    }
    for (int i = 0; i < m->model.meshCount; i++)
    {
        if (culling && size_t(i) < m->spheres.size())
        {
            const Vector4 &s = m->spheres[size_t(i)];
            Vector3 c = Vector3Transform({s.x, s.y, s.z}, transform);
            float r = s.w * stretch;
            bool outside = false;
            for (const auto &p : frustum)
            {
                if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r)
                {
                    outside = true;
                    break;
                }
            }
            if (outside)
            {
                continue;
            }
        }
        Material mat = m->model.materials[m->model.meshMaterial[i]];
        mat.shader = shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture = detail;
        DrawMesh(m->model.meshes[i], mat, transform);
    }
}

void Renderer::drawPilot(const rig::Pose &pose, Shader shader, float bulk, int build)
{
    using namespace rig;
    // Art pivots match the seam which drives each segment. Only the long
    // dimension changes with the distance between the animated markers.
    auto piece = [&](Bone bone, const char *model, float length = 0, Vec3 offset = {}) {
        auto &part = pose[bone];
        Vec3 s{scale * bulk, length > 0 ? part.length / length : scale, scale * bulk};
        Vec3 origin = part.centre + part.basis * (s * offset);
        drawStatic(models->get(model), compose(origin, part.basis, s), shader);
    };
    piece(Hips, "art/landing/Belt.glb", 0, {0, 0, 9.6f});
    piece(Chest, "art/landing/Pack.glb", 0, {0, 0, 9.6f});
    piece(Head, "art/landing/Visor.glb");
    switch (build)
    {
    case int(Build::Light):
        piece(Head, "art/landing/LightHood.glb");
        break;
    case int(Build::Medium):
        piece(Chest, "art/landing/MediumPack.glb", 0, {0, 0, 9.6f});
        break;
    case int(Build::Heavy):
        piece(Chest, "art/landing/HeavyPlate.glb", 0, {0, 0, 9.6f});
        break;
    default:
        break;
    }
    for (int side = 0; side < 2; ++side)
    {
        bool left = side == 0;
        piece(left ? UpperL : UpperR, "art/landing/Shoulder.glb", 24, {0, 6, 0});
        piece(left ? LowerL : LowerR, "art/landing/Bracer.glb", 21, {0, -10.5f, 0});
        piece(left ? HandL : HandR, left ? "art/landing/HandL.glb" : "art/landing/HandR.glb");
        piece(left ? ThighL : ThighR, "art/landing/Thigh.glb", 40);
        piece(left ? ShinL : ShinR, "art/landing/Knee.glb", 38, {0, 19, 0});
        piece(left ? BootL : BootR, "art/landing/Boot.glb");
    }
}

void Renderer::drawSkinned(const VertexAnimation &clip, VertexAnimation::Instance &inst, const Matrix &transform,
                           Shader shader, const rig::Pose *pilot, bool unarmed)
{
    auto &mats = clip.materials();
    for (size_t i = 0; i < inst.meshes.size() && i < mats.size(); ++i)
    {
        // Keep the animated prop, including its original painted material.
        // Fall back to the full 2017 clip for differently ordered art imports.
        using Part = VertexAnimation::Part;
        auto part = clip.part(i);
        if (pilot && (unarmed || part != Part::Other))
        {
            continue;
        }
        int surface = static_cast<int>(part == Part::Other    ? StaticModel::Surface::Actor
                                       : part == Part::Helmet ? StaticModel::Surface::Helmet
                                                              : StaticModel::Surface::Suit);
        if (shader.id == lit.id || shader.id == depth.id)
        {
            SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
        }
        Material mat = mats[i];
        mat.shader = shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture = detail;
        VertexAnimation::upload(inst, i);
        DrawMesh(inst.meshes[i], mat, transform);
    }
}

void Renderer::drawScene(const Frame &f, Shader shader, bool shadowPass, Layer layer)
{
    rlDisableBackfaceCulling();
    const bool vertical = f.map->arena == Arena::Vertice;
    if (f.map->arena == Arena::Landing && layeredMap != f.map)
    {
        layerProps(*f.map);
    }
    if (f.map->arena == Arena::Distrito)
    {
        drawDistrito(f, shader, shadowPass, layer);
    }
    else if (vertical)
    {
        if (layer != Layer::Dynamic)
        {
            for (const char *batch : {"Crown", "East", "West", "ArmourW", "ArmourE", "Switchbacks", "Core", "Perimeter",
                                      "Boosters", "Portals", "Hull"})
            {
                drawStatic(models->get(std::string("art/vertice/") + batch + ".glb"), MatrixIdentity(), shader);
            }
            if (!shadowPass)
            {
                drawStatic(models->get("art/vertice/Sails.glb"), MatrixIdentity(), shader);
                drawStatic(models->get("art/landing/Ferry.glb"), compose(ferry.centre, ferry.basis, {1, 1, 1}), shader);
            }
        }
        if (layer != Layer::Static)
        {
            float spin = f.reducedMotion ? 0.f : f.time * .54f;
            auto *rotor = models->get("art/vertice/Rotor.glb");
            drawStatic(rotor, compose({0, 7.2f, 0}, Mat3::rotationY(spin), {4.65f, 4.65f, 4.65f}), shader);
            drawStatic(rotor, compose({0, 23.2f, 0}, Mat3::rotationY(-spin), {3.35f, 3.35f, 3.35f}), shader);
        }
    }
    else if (layer != Layer::Dynamic)
    {
        bool layered = shader.id == lit.id;
        // Nearest first, so the depth test rejects hidden fragments before shading.
        propOrder.resize(f.map->props.size());
        for (size_t i = 0; i < propOrder.size(); ++i)
        {
            propOrder[i] = {(f.map->props[i].position - viewEye).lengthSq(), int(i)};
        }
        if (!shadowPass)
        {
            std::sort(propOrder.begin(), propOrder.end());
        }
        for (auto [distance, index] : propOrder)
        {
            size_t i = size_t(index);
            const auto &p = f.map->props[i];
            if (layered)
            {
                float bias = kLayerBias * float(propLayer[i]);
                SetShaderValue(lit, loc.depthBias, &bias, SHADER_UNIFORM_FLOAT);
            }
            // The OBJ's local X and Z axes are opposite those of the Unity export.
            drawStatic(propModels[i], compose(p.position, p.basis, {-p.scale.x, p.scale.y, -p.scale.z}), shader);
        }
        if (layered)
        {
            float none = 0;
            SetShaderValue(lit, loc.depthBias, &none, SHADER_UNIFORM_FLOAT);
        }
        // Details tied to Landing's world coordinates, shared by both render passes.
        for (auto part : {"art/landing/Gallery.glb", "art/landing/Cargo.glb", "art/landing/Access.glb"})
        {
            drawStatic(models->get(part), MatrixIdentity(), shader);
        }
        if (!shadowPass)
        {
            // Distant silhouettes beyond the playable perimeter.
            drawStatic(models->get("art/landing/Relays.glb"), MatrixIdentity(), shader);
            drawStatic(models->get("art/landing/Solar.glb"), MatrixIdentity(), shader);
            drawStatic(models->get("art/landing/Ferry.glb"), compose(ferry.centre, ferry.basis, {1, 1, 1}), shader);
        }
    }
    if (layer != Layer::Static)
    {
        if (f.state)
        {
            drawActors(f, shader, shadowPass);
            drawPickups(f, shader);
            drawProjectiles(f, shader);
            drawCore(shader);
            drawLoot(f, shader);
            drawGadgets(f, shader);
        }
        else
        {
            drawMenuHero(f, shader, shadowPass);
        }
    }
    rlEnableBackfaceCulling();
}
// Everything but the breakable walls is drawn at its place in world space.
void Renderer::drawDistrito(const Frame &f, Shader shader, bool shadowPass, Layer layer)
{
    auto part = [&](const std::string &name) { return models->get("art/distrito/" + name + ".glb"); };
    // What stands on a floor that can break moves; the rest never does.
    auto machines = [&](bool loose) {
        for (auto [list, name] : {std::pair{&f.map->vaults, "Vault"}, std::pair{&f.map->stations, "Station"}})
        {
            for (const auto &m : *list)
            {
                if ((m.loose >= 0) != loose)
                {
                    continue;
                }
                Vec3 front = (m.stand - m.position).flat().normalized();
                drawStatic(part(name), compose(m.position - Vec3{0, city->drop(m.loose), 0},
                                               Mat3::rotationY(std::atan2(front.x, front.z)), {1, 1, 1}),
                           shader);
            }
        }
    };
    if (layer != Layer::Dynamic)
    {
        for (const char *batch :
             {"BlockA", "BlockB", "BlockC", "HighA", "HighB", "HighC", "PlazaA", "PlazaB", "PlazaC", "MarketA", "MarketB",
              "MarketC", "Tower", "Street", "Rim", "Boosters", "Cables"})
        {
            drawStatic(part(batch), MatrixIdentity(), shader);
        }
        for (const auto &wall : city->walls())
        {
            drawStatic(&wall, MatrixIdentity(), shader);
        }
        // Parked cars and the clutter of the streets.
        for (const auto &d : f.map->dressing)
        {
            drawStatic(models->get("art/props/" + d.model + ".glb"),
                       compose(d.position, Mat3::fromEulerYXZ({0, d.yaw, 0}), d.scale), shader);
        }
        if (!shadowPass)
        {
            float cracks[4] = {1, 1, 1, .62f}, none[4] = {1, 1, 1, 0};
            SetShaderValue(lit, loc.tint, cracks, SHADER_UNIFORM_VEC4);
            for (const auto &piece : city->damaged())
            {
                drawStatic(piece.model, piece.transform, shader);
            }
            SetShaderValue(lit, loc.tint, none, SHADER_UNIFORM_VEC4);
        }
        else
        {
            for (const auto &piece : city->damaged())
            {
                drawStatic(piece.model, piece.transform, shader);
            }
        }
        machines(false);
        if (!shadowPass)
        {
            drawStatic(part("Skyline"), MatrixIdentity(), shader);
            for (int i = 0; i < 6; i++)
            {
                // Two on every side of the arena.
                const float a = float(i) * kPi / 3;
                for (float shift : {-32.f, 32.f})
                {
                    drawStatic(part("Stand" + std::to_string(i)),
                               MatrixTranslate(std::cos(a) * shift, 0, -std::sin(a) * shift), shader);
                }
            }
            // Camera drones following the show from above.
            for (int i = 0; i < 5; i++)
            {
                float t = (f.reducedMotion ? 0.f : f.time) * (.13f + .02f * float(i)) + float(i) * 1.7f;
                float r = 42 + 16 * float(i % 3);
                Vec3 at{std::sin(t) * r, 46.f + 4 * float(i % 2) + .5f * std::sin(t * 5), std::cos(t * 1.3f) * r};
                Vec3 look = (at * -1.f).flat().normalized();
                drawStatic(part("Drone"), compose(at, Mat3::rotationY(std::atan2(look.x, look.z)), {1, 1, 1}), shader);
            }
            drawStatic(models->get("art/landing/Ferry.glb"), compose(ferry.centre, ferry.basis, {1, 1, 1}), shader);
        }
    }
    if (layer == Layer::Static)
    {
        return;
    }
    machines(true);
    int crate = 0;
    for (size_t i = 0; i < f.map->loose.size(); i++)
    {
        const auto &p = f.map->props[size_t(f.map->loose[i].prop)];
        if (p.zone == "crate")
        {
            drawStatic(part("Crate" + std::to_string(crate++)),
                       compose(p.colliderCenter - Vec3{0, city->drop(int(i)), 0}, p.basis, {1, 1, 1}), shader);
        }
    }
    for (const auto &r : city->rubble())
    {
        float fade = std::clamp((r.life - r.age) * 1.5f, 0.f, 1.f);
        Vec3 x = r.spin, y = x.cross(std::abs(x.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}).normalized(), z = x.cross(y);
        float c = std::cos(r.angle), s = std::sin(r.angle);
        drawStatic(part("Rubble" + std::to_string(r.kind)),
                   compose(r.position, fromColumns(x, y * c + z * s, z * c - y * s), r.size * fade), shader);
    }
}

// Canisters, trampolines and domes, and the figures of the fallen.
void Renderer::drawGadgets(const Frame &f, Shader shader)
{
    if (f.state->match.mode != GameMode::Heist)
    {
        return;
    }
    auto part = [&](const std::string &name) { return models->get("art/distrito/" + name + ".glb"); };
    const auto &s = *f.state;
    const bool own = f.local >= 0 && f.viewModel;
    const int held = own ? s.fighters[size_t(f.local)].holding : -1;
    for (size_t i = 0; i < s.canisters.size(); i++)
    {
        const auto &b = s.canisters[i];
        if (b.status == CanisterStatus::Gone || held == Fighter::kBarrel + int(i))
        {
            continue;
        }
        Mat3 turn = Mat3::rotationY(float(i) * 1.3f);
        if (b.status == CanisterStatus::Flying)
        {
            turn = turn * Mat3::rotationZ(f.time * 9);
        }
        float swell = b.status == CanisterStatus::Lit ? 1.08f + .08f * std::sin(f.time * 60) : 1.f;
        drawStatic(part("Barrel" + std::to_string(f.map->barrels[i].kind)),
                   compose(b.position, turn, {swell, swell, swell}), shader);
    }
    for (const auto &d : s.devices)
    {
        if (d.kind == DeviceKind::Pad)
        {
            drawStatic(part("Trampoline"), compose(d.position, Mat3::rotationY(d.position.x), {1, 1, 1}), shader);
        }
        else if (d.kind == DeviceKind::Dome)
        {
            drawStatic(part("Emitter"), compose(d.position, Mat3::rotationY(f.time), {1, 1, 1}), shader);
        }
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &p = s.fighters[size_t(i)];
        // The pilot's own figure too: the death camera looks at it.
        if (!p.active || p.alive() || held == i)
        {
            continue;
        }
        float spin = p.motor.velocity.lengthSq() > 1 ? f.time * 4 : 0;
        drawStatic(part("Figure" + std::to_string(p.squad)),
                   compose(p.motor.position, Mat3::rotationY(-p.yaw + spin), {1.15f, 1.15f, 1.15f}), shader);
    }
}

// Shields, healing beams and the searchlights of the stands.
void Renderer::placeAuras(const Frame &f)
{
    auras.clear();
    if (f.map->arena != Arena::Distrito)
    {
        return;
    }
    for (int i = 0; i < 6; i++)
    {
        float a = float(i) * kPi / 3, t = f.reducedMotion ? 0.f : f.time;
        Vec3 side{std::cos(a), 0, -std::sin(a)}, out{std::sin(a), 0, std::cos(a)};
        Vec3 from = out * 131.f + side * (i % 2 ? 51.2f : -51.2f) + Vec3{0, 25, 0};
        Vec3 to{std::sin(t * .31f + float(i) * 2.1f) * 70, 8, std::cos(t * .23f + float(i) * 1.4f) * 70};
        static const Color tones[] = {{90, 220, 255, 255}, {255, 222, 150, 255}, {255, 140, 60, 255},
                                      {255, 222, 150, 255}, {190, 110, 255, 255}, {255, 222, 150, 255}};
        auras.push_back({Aura::Cone, from, to, 5.5f, .42f, tones[i]});
    }
    if (!f.state || f.state->match.mode != GameMode::Heist)
    {
        return;
    }
    for (const auto &d : f.state->devices)
    {
        if (d.kind == DeviceKind::Dome)
        {
            float age = std::clamp((kit::domeTime - d.left) * 4, .05f, 1.f);
            auras.push_back({Aura::Dome, d.position, {}, kit::domeRadius * age,
                             float(d.health) / float(kit::domeHealth), skinColor(heist::skins[d.squad % 3])});
        }
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &p = f.state->fighters[size_t(i)];
        if (p.active && p.alive() && p.beam >= 0)
        {
            const auto &o = f.state->fighters[size_t(p.beam)];
            Vec3 ahead = forwardFrom(p.yaw, p.pitch), side = rightFrom(p.yaw);
            Vec3 from = p.eye() + ahead * .9f + side * .3f - Vec3{0, i == f.local ? .28f : 1.f, 0};
            auras.push_back({Aura::Beam, from, o.chest(), .5f, 1, {110, 255, 170, 255}});
        }
    }
}

// Where everything Atraco cares about is, as seen from one squad.
void Renderer::placeObjectives(const Frame &f)
{
    beacons.clear();
    if (!f.state || f.state->match.mode != GameMode::Heist)
    {
        return;
    }
    const auto &fighters = f.state->fighters;
    const Color gold{255, 196, 70, 255}, open{70, 255, 170, 255};
    auto machine = [&](Machine m, Color colour, float progress, bool tall) {
        m = f.map->placed(m, f.state->panels);
        Vec3 front = (m.stand - m.position).flat().normalized();
        beacons.push_back({m.position, m.position + front * 2.7f, colour, progress, tall});
    };
    for (int box = 0; box < heist::loots; box++)
    {
        const auto &h = f.state->match.heist.loot[size_t(box)];
        float opened = 0;
        for (const auto &p : fighters)
        {
            if (p.active && p.task == Task::Vault && p.box == box)
            {
                opened = std::max(opened, float(p.taskTicks) / float(taskDuration(Task::Vault)));
            }
        }
        switch (h.status)
        {
        case LootStatus::Waiting:
        case LootStatus::Locked:
            machine(f.map->vaults[h.vault], gold, h.status == LootStatus::Locked ? opened : 0,
                    h.status == LootStatus::Locked);
            break;
        case LootStatus::Loose:
        case LootStatus::Carried:
            for (int s : h.station)
            {
                machine(f.map->stations[size_t(s)], open, 0, true);
            }
            if (h.status == LootStatus::Loose)
            {
                beacons.push_back({h.position, h.position - Vec3{0, .4f, 0}, gold, 0, true});
            }
            break;
        case LootStatus::Transfer: {
            Color c = skinColor(heist::skins[size_t(std::max<int8_t>(0, h.owner))]);
            machine(f.map->stations[h.station[h.used]], c, 1 - float(h.timer) / heist::transferTicks, true);
            break;
        }
        }
    }
    // Fallen team mates, for whoever can still reach them.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &p = fighters[size_t(i)];
        if (p.active && !p.alive() && f.state->allied(f.local, i))
        {
            float help = 0;
            for (const auto &o : fighters)
            {
                help = std::max(help, o.active && o.task == Task::Revive && o.patient == i
                                          ? float(o.taskTicks) / heist::reviveTicks
                                          : 0.f);
            }
            beacons.push_back({p.motor.position, p.motor.position, skinColor(p.skin), help, false});
        }
    }
}

void Renderer::drawLoot(const Frame &f, Shader shader)
{
    const auto &m = f.state->match;
    if (m.mode != GameMode::Heist)
    {
        return;
    }
    for (const auto &l : m.heist.loot)
    {
        if ((l.status != LootStatus::Loose && l.status != LootStatus::Carried) ||
            (l.carrier >= 0 && l.carrier == f.local && f.viewModel))
        {
            continue;
        }
        Vec3 at = l.position;
        Mat3 turn = Mat3::rotationY(at.x * .35f + at.z * .21f);
        if (l.carrier >= 0)
        {
            const auto &p = f.state->fighters[size_t(l.carrier)];
            turn = Mat3::rotationY(-p.yaw);
            at = p.motor.position + Vec3{0, 2.42f, 0} + forwardFrom(p.yaw) * 1.05f;
            if (const auto &a = actors[size_t(l.carrier)]; a.fitted)
            {
                // Between both gloves, a little forward of the palms.
                at = (a.rig[rig::HandL].centre + a.rig[rig::HandR].centre) * .5f + forwardFrom(p.yaw) * .35f -
                     Vec3{0, .1f, 0};
            }
        }
        drawStatic(models->get("art/distrito/Cashbox.glb"), compose(at, turn, {1.3f, 1.3f, 1.3f}), shader);
    }
}

void Renderer::resetMatch()
{
    dynamics.reset();
    dynamicMap = staticShadowMap = layeredMap = nullptr;
    city->clear();
    corpses.clear();
    for (auto &a : actors)
    {
        a.wasAlive = a.fitted = false;
        a.pendingFall = a.runPhase = a.idlePhase = 0;
        a.deathTime = -1;
        a.lastVelocity = {};
    }
    lastForward = {};
    lagPitch = lagYaw = lower = recoil = bob = sway = 0;
    holdIn = holdYaw = holdPitch = holdSwing = 0;
    holdForward = holdVelocity = {};
}

void Renderer::fall(int slot, Vec3 velocity)
{
    auto &actor = actors.at(slot);
    actor.fallVelocity = velocity;
    // Reliable events and interpolated positions can arrive in either order.
    actor.pendingFall = .55f;
}

void Renderer::blast(Vec3 point)
{
    if (dynamics)
    {
        dynamics->impulse(point, 8.5f);
    }
}

void Renderer::tickRagdolls()
{
    if (dynamics)
    {
        dynamics->step(kTickDt);
    }
    for (int i = 0; i < kMaxPlayers; ++i)
    {
        auto &a = actors[size_t(i)];
        a.pendingFall = std::max(0.f, a.pendingFall - kTickDt);
        if (dynamics && dynamics->active(i))
        {
            a.fallen[0] = a.fallen[1];
            dynamics->read(i, a.fallen[1]);
        }
    }
}

Vec3 Renderer::followBody(int slot, Vec3 fallback) const
{
    if (!dynamics || !dynamics->active(slot))
    {
        return fallback;
    }
    return actors.at(slot).rig[rig::Chest].centre;
}

VertexAnimation::Instance &Renderer::instance(Actor &actor, size_t clip)
{
    auto &mesh = actor.poses[clip];
    if (!mesh)
    {
        mesh = clips[clip]->instantiate();
    }
    return *mesh;
}

void Renderer::poseActors(const Frame &f)
{
    if (dynamicMap != f.map)
    {
        dynamics = std::make_unique<RagdollWorld>(*f.map);
        dynamicMap = f.map;
    }
    for (int i = 0; i < kMaxPlayers; ++i)
    {
        const auto &fighter = f.state->fighters[size_t(i)];
        auto &a = actors[size_t(i)];
        if (!fighter.active)
        {
            dynamics->remove(i);
            a.wasAlive = a.fitted = false;
            a.pendingFall = 0;
            a.deathTime = -1;
            continue;
        }
        int fa, fb;
        float t;
        if (!fighter.alive())
        {
            if (a.wasAlive || a.deathTime < 0)
            {
                a.deathTime = f.time;
                if (!a.wasAlive || !a.fitted)
                {
                    // A client that joined mid-fall has no previous frame.
                    auto &clip = *clips[RifleIdle];
                    auto &inst = instance(actors.front(), RifleIdle);
                    clip.pose(inst, 0, 0, 0);
                    a.fitted = samplePilot(clip, inst, fighter.motor.position, Mat3::rotationY(-fighter.yaw), a.rig);
                }
                if (a.fitted)
                {
                    dynamics->spawn(i, a.rig, a.pendingFall > 0 ? a.fallVelocity : a.lastVelocity);
                    a.fallen[0] = a.fallen[1] = a.rig;
                }
                a.pendingFall = 0;
            }
            a.wasAlive = false;
            if (dynamics->active(i))
            {
                a.rig = blendPoses(a.fallen[0], a.fallen[1], f.alpha);
                continue;
            }
            a.clip = Death;
            int n = clips[Death]->frames();
            clamped(n, (f.time - a.deathTime) / (float(n) * .025f), fa, fb, t);
            clips[Death]->pose(instance(a, Death), fa, fb, t);
            continue;
        }
        if (!a.wasAlive && dynamics->active(i) && distance(a.rig[rig::Chest].centre, fighter.chest()) > 5)
        {
            // Respawned: the body stays where it fell, detached from the pilot.
            if (corpses.size() >= kMaxCorpses)
            {
                corpses.erase(corpses.begin());
            }
            corpses.push_back({a.rig, kTeamHues[fighter.skin % std::size(kTeamHues)], f.time});
        }
        dynamics->remove(i);
        if (!a.wasAlive)
        {
            a.motion = {};
        }
        a.wasAlive = true;
        a.deathTime = -1;
        a.lastVelocity = fighter.motor.velocity;
        bool rocket = fighter.arsenal.current == Weapon::Rocket;
        const auto &motor = fighter.motor;
        float speed = motor.velocity.flat().length();
        int set = rocket ? RocketRun : RifleRun;
        // The motor has not stepped yet during the pre-match countdown.
        bool waiting = f.state->match.phase == Phase::Lobby || f.state->match.phase == Phase::Countdown;
        PilotTracks tracks{keys[set + 1], keys[set], keys[set + 2]};
        if (!tracks.idle.empty() && !tracks.run.empty() && !tracks.jump.empty())
        {
            a.clip = set + 1;
            clips[size_t(a.clip)]->pose(instance(actors.front(), size_t(a.clip)), 0, 0, 0);
            a.mount = a.motion.animate(tracks, fighter, motor.grounded || waiting,
                                     f.state->match.hauling(i) || fighter.holding >= 0, f.physics, f.time, f.dt, i, a.rig);
            a.fitted = true;
            continue;
        }
        // Fallback for alternate art without the 2017 joint markers.
        if (!motor.grounded && !waiting)
        {
            a.clip = set + 2;
            float progress = .5f - motor.velocity.y / (2 * tuning::jumpSpeed);
            clamped(clips[size_t(a.clip)]->frames(), progress, fa, fb, t);
        }
        else if (speed > 1.5f)
        {
            a.clip = set;
            a.runPhase += f.dt * speed / tuning::runSpeed / .022f;
            looped(clips[size_t(a.clip)]->frames(), a.runPhase, fa, fb, t);
        }
        else
        {
            a.clip = set + 1;
            a.idlePhase += f.dt / .035f;
            looped(clips[size_t(a.clip)]->frames(), a.idlePhase, fa, fb, t);
        }
        auto &clip = *clips[size_t(a.clip)];
        auto &inst = instance(a, size_t(a.clip));
        clip.pose(inst, fa, fb, t);
        a.fitted = false;
    }
}

void Renderer::drawMenuHero(const Frame &f, Shader shader, bool shadowPass)
{
    auto &clip = *clips[RifleIdle];
    auto &pose = *actors[0].poses[RifleIdle];
    int a, b;
    float t;
    looped(clip.frames(), f.reducedMotion ? 0.f : f.time * 17.f, a, b, t);
    clip.pose(pose, a, b, t);
    Vec3 origin = heroStand(f.map->arena);
    Matrix world = compose(origin, Mat3::rotationY(1.165f), {kSoldierScale, kSoldierScale, kSoldierScale});
    if (!shadowPass)
    {
        float hue = .051f;
        float edge[4] = {.19f, .63f, 1.1f, .42f};
        SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
        SetShaderValue(lit, loc.rim, edge, SHADER_UNIFORM_VEC4);
    }
    rig::Pose hero;
    bool ok = samplePilot(clip, pose, origin, Mat3::rotationY(1.165f), hero);
    if (ok)
    {
        drawPilot(hero, shader);
    }
    drawSkinned(clip, pose, world, shader, ok ? &hero : nullptr);
}

void Renderer::drawActors(const Frame &f, Shader shader, bool shadowPass)
{
    int tintLoc = shadowPass ? -1 : loc.tint;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &fighter = f.state->fighters[size_t(i)];
        if (!fighter.active || (!shadowPass && i == f.local && fighter.alive()))
        {
            continue;
        }
        const bool heist = f.state->match.mode == GameMode::Heist;
        if (heist && (!fighter.alive() || (shadowPass && fighter.cloak > 0)))
        {
            continue; // the fallen turn into figures
        }
        const float bulk = !heist                                ? 1.f
                           : fighter.build == Build::Light ? .82f
                           : fighter.build == Build::Heavy ? 1.3f
                                                           : 1.02f;
        if (fighter.cloak > 0)
        {
            // Almost nothing while still, a shimmer on the move.
            float speed = std::min(1.f, fighter.motor.velocity.flat().length() / tuning::runSpeed);
            float gone = f.state->allied(f.local, i) ? .55f : .985f - .10f * speed;
            SetShaderValue(lit, loc.ghost, &gone, SHADER_UNIFORM_FLOAT);
        }
        const auto &a = actors[size_t(i)];
        if (!fighter.alive() && fighter.respawn < .15f && !dynamics->active(i))
        {
            continue; // about to respawn: the animated death pose vanishes
        }
        Matrix m = compose(a.fitted ? a.mount.origin : fighter.motor.position,
                           a.fitted ? a.mount.rotation : Mat3::rotationY(-fighter.yaw),
                           {kSoldierScale, kSoldierScale, kSoldierScale});
        if (tintLoc >= 0)
        {
            float tint[4] = {1, 1, 1, 0};
            float hue = kTeamHues[fighter.skin % std::size(kTeamHues)];
            SetShaderValue(shader, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
            Vec3 rc = hueColor(hue);
            float rimColor[4] = {rc.x + .07f, rc.y + .09f, rc.z + .16f, .29f};
            SetShaderValue(shader, loc.rim, rimColor, SHADER_UNIFORM_VEC4);
            if (fighter.protection > 0)
            {
                tint[0] = .6f, tint[1] = .9f, tint[2] = 1.4f;
                tint[3] = .5f + .3f * std::sin(f.time * 18);
            }
            SetShaderValue(shader, tintLoc, tint, SHADER_UNIFORM_VEC4);
        }
        if (!fighter.alive() && dynamics->active(i))
        {
            drawPilot(a.rig, shader);
        }
        else
        {
            const auto &source = a.fitted ? actors.front() : a;
            const Weapon w = fighter.arsenal.current;
            const bool healer = fighter.gear == Gear::Beam;
            const bool special =
                a.fitted && (healer || w == Weapon::Shotgun || w == Weapon::Machine || w == Weapon::Rocket || w == Weapon::Smg || w == Weapon::Carbine);
            const bool busy = f.state->match.hauling(i) || fighter.holding >= 0;
            if (a.fitted)
            {
                drawPilot(a.rig, shader, bulk, heist ? int(fighter.build) : -1);
            }
            drawSkinned(*clips[size_t(a.clip)], *source.poses[size_t(a.clip)], m, shader, a.fitted ? &a.rig : nullptr,
                        busy || special);
            if (special && !busy)
            {
                // In the right hand, along the line of sight.
                Vec3 ahead = forwardFrom(fighter.yaw, fighter.pitch), side = rightFrom(fighter.yaw);
                Vec3 above = side.cross(ahead);
                // The arsenal's origin is the top of its pistol grip.
                const float size = w == Weapon::Machine ? .36f : w == Weapon::Rocket ? .3f : .32f;
                const Vec3 grip{0, -.38f, -.1f};
                Mat3 basis = fromColumns(side * -1.f, above, ahead);
                drawStatic(healer ? models->get("art/arsenal/Healer.glb") : weaponModel(w),
                           compose(a.rig[rig::HandR].centre - basis * (grip * size), basis,
                                                   {size, size, size}),
                           shader);
            }
        }
        if (fighter.cloak > 0)
        {
            float solid = 0;
            SetShaderValue(lit, loc.ghost, &solid, SHADER_UNIFORM_FLOAT);
        }
    }
    std::erase_if(corpses, [&](const Corpse &c) { return f.time - c.since > kCorpseLife || f.time < c.since; });
    for (const auto &c : corpses)
    {
        if (tintLoc >= 0)
        {
            float tint[4] = {1, 1, 1, 0};
            SetShaderValue(shader, tintLoc, tint, SHADER_UNIFORM_VEC4);
            SetShaderValue(shader, loc.teamHue, &c.hue, SHADER_UNIFORM_FLOAT);
        }
        // Sink below the floor during the last seconds.
        float sink = std::clamp((f.time - c.since - (kCorpseLife - kCorpseSink)) / kCorpseSink, 0.f, 1.f);
        rig::Pose pose = c.pose;
        for (auto &bone : pose)
        {
            bone.centre.y -= sink * .6f;
            bone.pivot.y -= sink * .6f;
        }
        drawPilot(pose, shader);
    }
    if (tintLoc >= 0)
    {
        float none[4] = {1, 1, 1, 0}, noHue = -1;
        SetShaderValue(shader, tintLoc, none, SHADER_UNIFORM_VEC4);
        float noRim[4] = {0, 0, 0, 0};
        SetShaderValue(shader, loc.rim, noRim, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    }
}


void Renderer::drawMates(const Frame &f)
{
    const auto &s = *f.state;
    if (s.match.mode != GameMode::Heist || f.local < 0)
    {
        return;
    }
    const Vec3 eye = vv(f.camera.position);
    SetShaderValue(xray, GetShaderLocation(xray, "viewPos"), &eye, SHADER_UNIFORM_VEC3);
    const int colour = GetShaderLocation(xray, "xrayColor");
    // Only the ones that a wall hides from the eye, drawn over it whole.
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    rlDisableDepthMask();
    rlEnableBackfaceCulling();
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &mate = s.fighters[size_t(i)];
        if (i == f.local || !mate.active || !mate.alive() || !s.allied(f.local, i))
        {
            continue;
        }
        if (f.physics)
        {
            const Vec3 feet = mate.motor.position;
            bool seen = false;
            for (float y : {.6f, 2.f, 3.3f})
            {
                seen |= f.physics->lineOfSight(eye, feet + Vec3{0, y, 0});
            }
            if (seen)
            {
                continue; // in plain sight: the pilot itself is enough
            }
        }
        const Vec3 rgb = hueColor(kTeamHues[mate.skin % std::size(kTeamHues)]);
        const float tone[4] = {rgb.x * .5f, rgb.y * .5f, rgb.z * .5f, .9f};
        SetShaderValue(xray, colour, tone, SHADER_UNIFORM_VEC4);
        const auto &a = actors[size_t(i)];
        const float bulk = mate.build == Build::Light ? .82f : mate.build == Build::Heavy ? 1.3f : 1.02f;
        Matrix m = compose(a.fitted ? a.mount.origin : mate.motor.position,
                           a.fitted ? a.mount.rotation : Mat3::rotationY(-mate.yaw),
                           {kSoldierScale, kSoldierScale, kSoldierScale});
        if (a.fitted)
        {
            drawPilot(a.rig, xray, bulk, int(mate.build));
        }
        const auto &source = a.fitted ? actors.front() : a;
        drawSkinned(*clips[size_t(a.clip)], *source.poses[size_t(a.clip)], m, xray, a.fitted ? &a.rig : nullptr,
                    true);
        rlDrawRenderBatchActive();
    }
    EndBlendMode();
    rlEnableDepthMask();
    rlEnableDepthTest();
}

const StaticModel *Renderer::weaponModel(Weapon w)
{
    // tools/build_arsenal.py; the rocket launcher is still the 2017 model.
    static const char *files[] = {"art/arsenal/Pistol.glb", "art/arsenal/Rifle.glb",   "art/arsenal/Sniper.glb",
                                  "art/arsenal/Rocket.glb", "art/arsenal/Shotgun.glb", "art/arsenal/Machine.glb",
                                  "art/arsenal/Burst.glb"};
    return models->get(files[size_t(looks(w))]);
}

void Renderer::drawPickups(const Frame &f, Shader shader)
{
    if (f.state && f.state->match.mode == GameMode::Heist)
    {
        return;
    }
    const auto *platform = models->get("items/platform.obj");
    for (size_t i = 0; i < f.map->pickups.size(); i++)
    {
        const auto &spot = f.map->pickups[i];
        float floor = f.physics ? f.physics->floorBelow(spot.position + Vec3{0, 1, 0}, 6) : spot.position.y;
        if (!std::isfinite(floor) || floor < spot.position.y - 6)
        {
            floor = spot.position.y;
        }
        Vec3 base{spot.position.x, floor, spot.position.z};
        if (platform)
        {
            float s = 1.5f / std::max(platform->bounds.max.x - platform->bounds.min.x,
                                      platform->bounds.max.z - platform->bounds.min.z);
            Vec3 c = center(platform->bounds) * s;
            float h = (platform->bounds.max.y - platform->bounds.min.y) * s;
            drawStatic(platform, compose(base - c + Vec3{0, h * .5f, 0}, {}, {s, s, s}), shader);
        }
        if (i >= f.state->pickups.size())
        {
            continue;
        }
        const auto &pickup = f.state->pickups[i];
        bool chargePad = f.state->match.mode == GameMode::Arsenal && spot.kind != PickupKind::Health;
        bool available = pickup.available();
        if (shader.id == lit.id)
        {
            float charge = std::clamp(1.f - pickup.respawn / pickupRespawnTime(spot.kind), 0.f, 1.f);
            pads.push_back(
                {base + Vec3{0, .198f, 0}, pickupColor(chargePad ? PickupKind::Assault : spot.kind), charge});
        }
        if (!available)
        {
            continue;
        }
        const StaticModel *item = nullptr;
        float size = 1.1f;
        if (chargePad)
        {
            item = models->get("art/landing/Charge.glb");
            size = .82f;
        }
        else
        {
            switch (spot.kind)
            {
            case PickupKind::Health:
                item = models->get("items/medkit.obj");
                size = .8f;
                break;
            case PickupKind::Assault:
                item = weaponModel(Weapon::Assault);
                break;
            case PickupKind::Sniper:
                item = weaponModel(Weapon::Sniper);
                size = 1.4f;
                break;
            case PickupKind::Rocket:
                item = weaponModel(Weapon::Rocket);
                size = 1.3f;
                break;
            }
        }
        if (item)
        {
            float spin = f.time * 1.4f + float(i);
            Vec3 at = base + Vec3{0, 1.14f + .12f * std::sin(f.time * 2.2f + float(i)), 0};
            constexpr float pickupScale = 1.22f;
            drawStatic(item, fitted(item, at, Mat3::rotationY(spin), pickupScale * size / extent(item->bounds)),
                       shader);
        }
    }
}

void Renderer::placeCore(const Frame &f)
{
    coreGlow = {};
    if (!f.state || f.state->match.mode != GameMode::Core)
    {
        return;
    }
    const auto &core = f.state->match.core;
    coreGlow.heat = core.heatRatio();
    float bob = f.reducedMotion ? 0.f : .13f * std::sin(f.time * 2.4f);
    if (core.carrier >= 0)
    {
        // Above the helmet. The local pilot only gets its light and the HUD.
        const auto &pilot = f.state->fighters[size_t(core.carrier)];
        coreGlow.floor = pilot.motor.position;
        coreGlow.centre = coreGlow.floor + Vec3{0, 5.15f + bob * .5f, 0};
        coreGlow.visible = core.carrier != f.local || !f.viewModel;
        return;
    }
    coreGlow.visible = coreGlow.beam = true;
    coreGlow.floor = core.position;
    coreGlow.centre = core.position + Vec3{0, 1.75f + bob, 0};
    if (core.status == CoreStatus::Charging)
    {
        coreGlow.charge = std::min(.999f, 1 - float(core.timer) / core::ignition);
    }
}

void Renderer::drawCore(Shader shader)
{
    if (!coreGlow.visible || coreGlow.charge < 1)
    {
        return;
    }
    if (const auto *cell = models->get("art/landing/Charge.glb"))
    {
        Mat3 spin = Mat3::rotationY(coreGlow.centre.x + lastSpin * 1.9f) * Mat3::rotationZ(.5f);
        drawStatic(cell, fitted(cell, coreGlow.centre, spin, .95f / extent(cell->bounds)), shader);
    }
}

void Renderer::drawProjectiles(const Frame &f, Shader shader)
{
    const auto *shell = models->get("items/rocket_shell.obj");
    if (!shell)
    {
        return;
    }
    Vec3 e = vv(shell->bounds.max) - vv(shell->bounds.min);
    int axis = e.x >= e.y && e.x >= e.z ? 0 : e.y >= e.z ? 1 : 2;
    for (const auto &p : f.state->projectiles)
    {
        if (p.kind != Shell::Rocket)
        {
            static const char *files[] = {"",
                                          "art/distrito/Shell0.glb",
                                          "art/distrito/Shell1.glb",
                                          "art/distrito/Shell2.glb",
                                          "art/distrito/Meteor.glb",
                                          "art/arsenal/DomeShell.glb"};
            const float scale = p.kind == Shell::Dome ? 1.6f : 1.f;
            drawStatic(models->get(files[size_t(p.kind)]),
                       compose(p.position, Mat3::rotationY(f.time * 7) * Mat3::rotationZ(f.time * 11),
                               {scale, scale, scale}),
                       shader);
            continue;
        }
        Vec3 fwd = p.velocity.normalized();
        if (fwd.lengthSq() < .5f)
        {
            continue;
        }
        Vec3 side = std::abs(fwd.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}.cross(fwd).normalized();
        Vec3 upv = fwd.cross(side);
        Vec3 cols[3];
        cols[axis] = fwd;
        cols[(axis + 1) % 3] = side;
        cols[(axis + 2) % 3] = upv;
        drawStatic(shell,
                   fitted(shell, p.position, fromColumns(cols[0], cols[1], cols[2]), .9f / extent(shell->bounds)),
                   shader);
    }
}

// Where the telekinesis puts the load and the fist, in front of the eye.
constexpr float holdAhead = 1.25f, holdSide = .2f, holdBelow = .12f, holdLoot = .4f, holdFigure = .32f,
                holdBarrel = .36f;
constexpr float fistAhead = .5f, fistSide = .1f, fistBelow = .07f, fistRake = 8, fistTurn = -20,
                fistSize = .0135f;

void Renderer::drawViewModel(const Frame &f)
{
    if (f.local < 0 || !f.viewModel || f.scoped)
    {
        return;
    }
    const auto &me = f.state->fighters[size_t(f.local)];
    if (!me.alive())
    {
        return;
    }
    if (me.holding >= 0 || f.state->match.hauling(f.local))
    {
        // Telekinesis, as if it weighed nothing: the right fist raised in front
        // of the chest and the load floating just above it, close and big.
        Vec3 eye = vv(f.camera.position), ahead = (vv(f.camera.target) - eye).normalized();
        Vec3 side = ahead.cross({0, 1, 0}).normalized(), above = side.cross(ahead);
        const float t = f.reducedMotion ? 0.f : f.time;
        float speed = f.reducedMotion ? 0.f : std::min(1.f, me.motor.velocity.flat().length() / tuning::runSpeed);
        const bool loot = me.holding < 0, figure = !loot && me.holding < Fighter::kBarrel;
        std::string name = loot     ? "Cashbox"
                           : figure ? "Figure" + std::to_string(me.squad)
                                    : "Barrel" + std::to_string(
                                                     f.map->barrels[size_t(me.holding - Fighter::kBarrel)].kind);
        const float size = loot ? holdLoot : figure ? holdFigure : holdBarrel;
        // The hand comes up from below and the load flies into place; both
        // trail behind turns (the load more), sway with the stride and the
        // load leans the way the pilot moves.
        const float dt = f.instantExposure ? 1.f : f.dt;
        if (holdIn <= 0 || holdForward.lengthSq() < .5f)
        {
            holdForward = ahead;
            holdYaw = holdPitch = holdSwing = 0;
        }
        holdIn = f.reducedMotion || f.instantExposure ? 1.f : std::min(1.f, holdIn + dt * 3.2f);
        const float rise = 1 - (1 - holdIn) * (1 - holdIn) * (1 - holdIn);
        const float settle = std::exp(-dt * 7);
        holdYaw = std::clamp(holdYaw * settle + (ahead - holdForward).dot(side), -.14f, .14f);
        holdPitch = std::clamp(holdPitch * settle + (ahead - holdForward).dot(above), -.14f, .14f);
        holdForward = ahead;
        if (f.reducedMotion)
        {
            holdYaw = holdPitch = 0;
        }
        const Vec3 velocity = me.motor.velocity;
        holdVelocity = holdVelocity + (velocity - holdVelocity) * std::min(1.f, dt * 6);
        const float lean = std::clamp(holdVelocity.dot(side) / tuning::runSpeed, -1.f, 1.f) * (f.reducedMotion ? 0.f : 1.f);
        const float lift = std::clamp(-holdVelocity.y / 12.f, -1.f, 1.f) * (f.reducedMotion ? 0.f : 1.f);
        holdSwing += dt * (1.4f + 8.5f * speed);
        const float strideX = .016f * speed * std::sin(holdSwing), strideY = .012f * speed * std::abs(std::cos(holdSwing));
        const float breathe = .012f * std::sin(t * 1.9f);
        const float run = .012f * speed * std::sin(t * 13);
        // Lower and closer while it comes in.
        const Vec3 entry = above * (-.45f * (1 - rise)) + ahead * (-.25f * (1 - rise));
        const Vec3 at = eye + ahead * holdAhead + side * (holdSide - holdYaw * 2.4f + strideX * 1.6f - lean * .05f) -
                        above * (holdBelow - .025f * std::sin(t * 2.3f) + run + holdPitch * 2.4f - lift * .06f) +
                        entry * 1.6f;
        const Mat3 turn = fromColumns(side * -1.f, above, ahead) *
                          Mat3::rotationY(.25f * std::sin(t * .9f) + holdYaw * 3 + (1 - rise) * 1.2f) *
                          Mat3::rotationX(.08f * std::sin(t * 1.7f) - holdPitch * 2.5f + lift * .15f) *
                          Mat3::rotationZ(-lean * .22f + strideX * 4);
        drawStatic(models->get("art/distrito/" + name + ".glb"), compose(at, turn, {size, size, size}), lit);
        // The fist follows less than the load and clenches a touch as it settles.
        const Vec3 fist = eye + ahead * fistAhead +
                          side * (fistSide - holdYaw * .8f + strideX * .7f) -
                          above * (fistBelow + run * 1.4f + holdPitch * .8f - breathe * .4f + strideY * .6f) + entry;
        const float rake = radians(fistRake) + holdPitch * 1.5f - lift * .1f + (1 - rise) * .5f;
        const float wristRoll = -holdYaw * 2.2f + lean * .12f + .06f * std::sin(t * 1.3f) * (f.reducedMotion ? 0.f : 1.f);
        const Mat3 hold = fromColumns(side * -1.f, above, ahead) *
                          fromColumns({1, 0, 0}, {0, std::cos(rake), std::sin(rake)},
                                      {0, -std::sin(rake), std::cos(rake)}) *
                          Mat3::rotationY(radians(fistTurn) + holdYaw * 1.5f) * Mat3::rotationZ(wristRoll);
        float hue = kTeamHues[me.skin % kMaxPlayers], noHue = -1;
        SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
        drawStatic(models->get("art/landing/HandGrip.glb"), compose(fist, hold, {fistSize, fistSize, fistSize}), lit);
        SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
        // A faint shimmer under the load, where the hand holds it up.
        const Color tone = skinColor(me.skin);
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k = 0; k < 8; k++)
        {
            const float a = t * 1.8f + float(k) * kPi / 4;
            const Vec3 mote = at - above * (size * .55f) + side * (std::cos(a) * size * .7f) +
                              ahead * (std::sin(a) * size * .5f) + above * (.04f * std::sin(t * 3 + float(k)));
            DrawSphereEx(rv(mote), .008f, 4, 4, Fade(tone, .6f));
        }
        EndBlendMode();
        lower = 1;
        return;
    }
    holdIn = 0;
    const auto &arsenal = me.arsenal;
    Weapon w = arsenal.current;
    // The medium's healing beam is a tool of its own, held instead of the gun.
    const bool healer = me.gear == Gear::Beam;
    if (w != shownWeapon || healer != shownHealer)
    {
        shownWeapon = w;
        shownHealer = healer;
        lower = 1;
    }
    const size_t k = healer ? 7 : size_t(looks(w));
    const auto *model = healer ? models->get("art/arsenal/Healer.glb") : weaponModel(w);
    if (!model)
    {
        return;
    }
    // Procedural motion: walk bob, idle sway, recoil, reload and switch dips.
    float speed = me.motor.grounded ? me.motor.velocity.flat().length() / tuning::runSpeed : 0;
    bob += f.dt * (2 + 9 * speed);
    sway += f.dt;
    recoil = std::max(0.f, recoil - f.dt * 6);
    lower = f.instantExposure ? 0.f : std::max(0.f, lower - f.dt * 4);
    // Stay lowered while the new weapon is still being raised (Arsenal swaps).
    if (!f.instantExposure)
    {
        lower = std::max(lower, std::min(1.f, arsenal.switching * 4));
    }
    float reload = 0;
    if (arsenal.reloading > 0)
    {
        float k = 1 - arsenal.reloading / spec(w).reloadTime;
        reload = std::sin(std::clamp(k, 0.f, 1.f) * kPi);
    }
    // Between shots the sniper's bolt and the shotgun's pump are worked: the
    // rifle rolls over for the bolt, the shotgun's fore-end slides back.
    float cycle = 0;
    if ((w == Weapon::Sniper || w == Weapon::Shotgun) && !healer && arsenal.reloading <= 0 &&
        arsenal.switching <= 0 && arsenal.cooldown > 0 && !f.reducedMotion)
    {
        const float k = 1 - arsenal.cooldown / spec(w).fireInterval, from = w == Weapon::Sniper ? .18f : .14f;
        cycle = k > from && k < .9f ? std::sin((k - from) / (.9f - from) * kPi) : 0.f;
    }
    const float bolt = w == Weapon::Sniper ? cycle : 0.f, pump = w == Weapon::Shotgun ? cycle * .62f : 0.f;
    // The shotgun's blast throws it back and up hard, then it settles.
    const float blast = w == Weapon::Shotgun && !f.reducedMotion ? recoil * recoil : 0.f;
    float aimK = f.aimBlend;
    // Sprint carries it low and turned; hands on a machine put it away; a
    // gadget or a grenade in the left hand pushes it down and to the side.
    auto ease = [&](float &value, float target, float rate) {
        value = f.instantExposure ? target : std::lerp(value, target, 1 - std::exp(-f.dt * rate));
    };
    if (me.gear != Gear::Weapon)
    {
        shownGear = me.gear;
    }
    ease(viewSprint, me.motor.sprinting && me.motor.grounded ? 1.f : 0.f, 9);
    // The charge: the weapon tucked down and in against the chest like a
    // shoulder going in, and it swings back up after.
    ease(viewDash, me.motor.dashTime > 0 && me.build == Build::Heavy && !f.reducedMotion ? 1.f : 0.f,
         me.motor.dashTime > 0 ? 12.f : 5.f);
    ease(viewWork, me.task != Task::None ? 1.f : 0.f, 10);
    ease(viewGear, me.gear != Gear::Weapon && me.gear != Gear::Beam ? 1.f : 0.f, 14);
    const float sprintK = viewSprint * (1 - aimK), workK = viewWork, gearK = viewGear * (1 - workK);
    if (f.reducedMotion)
    {
        bob += f.dt * 3 * sprintK;
    }
    else
    {
        bob += f.dt * 5 * sprintK;
    }
    // The view models face +Z with -X to the right, in camera space (right, up, ahead).
    // The arsenal is placed by its grip, where the right hand is, and fitted
    // to a length. Aiming puts the sight line, at a height in the arsenal's
    // units, on the centre of the screen. The eighth entry is the healer.
    static const float sights[] = {.56f, 1.09f, 1.12f, 1.24f, .82f, 1.55f, 1.0f, 1.3f};
    static const Vec3 grip[] = {{.15f, -.17f, .4f}, {.17f, -.2f, .36f},  {.17f, -.2f, .36f}, {.19f, -.23f, .3f},
                                {.17f, -.21f, .36f}, {.2f, -.27f, .38f}, {.16f, -.19f, .4f},  {.18f, -.22f, .42f}};
    static const float sightDepth[] = {.4f, .3f, .26f, .3f, .32f, .34f, .32f, .34f};
    static const float lengths[] = {.23f, .7f, .9f, .92f, .78f, .84f, .52f, .46f};
    float zExtent = std::max(.01f, model->bounds.max.z - model->bounds.min.z);
    float s0 = lengths[k] / zExtent;
    Vec3 aim{0, -s0 * sights[k], sightDepth[k]};
    Vec3 off = lerp(grip[k], aim, aimK);
    float bobAmount = f.reducedMotion ? 0.f : (1 - aimK * .8f) * speed;
    off.x += std::sin(bob) * .012f * bobAmount + std::sin(sway * .9f) * .002f;
    off.y += -std::abs(std::cos(bob)) * .014f * bobAmount + std::sin(sway * 1.3f) * .002f;
    off.y -= (reload * .1f + lower * .15f);
    off.z -= recoil * .06f + pump * .13f + blast * .16f;
    off += Vec3{.05f, -.12f, -.12f} * viewDash;
    off.y += blast * .045f;
    off += Vec3{-.05f, -.05f, -.03f} * bolt + Vec3{-.04f, .03f, 0} * pump;
    off += Vec3{.02f, -.07f, -.07f} * sprintK + Vec3{.02f, -.34f, -.1f} * workK + Vec3{.06f, -.1f, -.04f} * gearK;
    off.y -= std::abs(std::sin(bob)) * .02f * sprintK * (f.reducedMotion ? 0.f : 1.f);

    Vec3 eye = vv(f.camera.position);
    Vec3 fwd = (vv(f.camera.target) - eye).normalized();
    Vec3 right = fwd.cross({0, 1, 0}).normalized();
    Vec3 upv = right.cross(fwd);
    // The weapon lags a little behind fast turns.
    if (lastForward.lengthSq() < .5f)
    {
        lastForward = fwd;
    }
    float decay = std::exp(-f.dt * 12);
    lagYaw = std::clamp(lagYaw * decay + (fwd - lastForward).dot(right), -.08f, .08f);
    lagPitch = std::clamp(lagPitch * decay + (fwd - lastForward).dot(upv), -.08f, .08f);
    if (f.reducedMotion)
    {
        lagYaw = lagPitch = 0;
    }
    lastForward = fwd;
    off.x -= lagYaw * .3f * (1 - aimK * .7f);
    off.y -= lagPitch * .3f * (1 - aimK * .7f);
    float tilt = recoil * .08f - reload * .3f - lower * .4f - .38f * sprintK - .9f * workK - .25f * gearK +
                 .55f * pump + .1f * bolt + .42f * blast - .45f * viewDash;
    Vec3 fwd2 = fwd * std::cos(tilt) + upv * std::sin(tilt);
    Vec3 up2 = upv * std::cos(tilt) - fwd * std::sin(tilt);
    // Turned inwards and rolled while sprinting.
    const float yawIn = .38f * sprintK + .2f * bolt + .25f * pump,
                roll = .42f * sprintK + .2f * gearK + .75f * bolt - .45f * pump + .08f * blast + .6f * viewDash;
    Vec3 right2 = right * std::cos(yawIn) + fwd2 * std::sin(yawIn);
    fwd2 = fwd2 * std::cos(yawIn) - right * std::sin(yawIn);
    Vec3 right3 = right2 * std::cos(roll) + up2 * std::sin(roll);
    up2 = up2 * std::cos(roll) - right2 * std::sin(roll);
    Mat3 basis = fromColumns(right3 * -1.f, up2, fwd2);
    float s = s0 * kViewShrink;
    Vec3 anchor = eye + (right * off.x + upv * off.y + fwd * off.z) * kViewShrink;
    // Keep a consistent silhouette when aiming or widening the camera.
    // The local view model is a separate, close-up pass, never replicated.
    Matrix previous = rlGetMatrixProjection();
    // A fixed lens, independent of the player's field of view and the aim zoom:
    // the weapon keeps the same size and position on every setting.
    constexpr float modelFov = 62.f;
    // Compress its depth to the nearest slice of the buffer. This avoids
    // slicing the model or letting walls peek through it in a tight corner.
    Matrix close = MatrixPerspective(modelFov * DEG2RAD, double(width) / height, .007, 2.);
    close.m10 = .18f * close.m10 + .82f;
    close.m14 *= .18f;
    rlSetMatrixProjection(close);
    rlDisableBackfaceCulling();
    // Cloaked: the weapon and the gloves are half there, like the pilot.
    const float see = me.cloak > 0 ? .58f : 0.f;
    SetShaderValue(lit, loc.ghost, &see, SHADER_UNIFORM_FLOAT);
    drawStatic(model, compose(anchor, basis, {s, s, s}), lit);

    // Both gloves close around the weapon's own grips. Sockets are in the
    // weapon's units: just below the top of the grip, and its rake in degrees.
    // The left hand rides the foregrip and drops away while reloading. The
    // pistol is held with the right hand only.
    struct Socket
    {
        Vec3 at;
        float rake, size;
    };
    static constexpr Socket grips[] = {{{0, -.12f, -.03f}, 13, 1.f},
                                       {{0, -.12f, -.04f}, 17, 1.12f},
                                       {{0, -.12f, -.05f}, 20, 1.1f},
                                       {{0, -.12f, -.04f}, 16, 1.1f},
                                       {{0, -.12f, -.05f}, 19, 1.05f},
                                       {{0, -.12f, -.03f}, 13, 1.1f},
                                       {{0, -.12f, -.04f}, 16, 1.1f},
                                       {{0, -.12f, -.04f}, 17, 1.1f}};
    static constexpr Socket holds[] = {{{0, 0, 0}, 0, 0},
                                       {{0, .26f, 2.5f}, 4, 1.12f},
                                       {{0, -.04f, 1.6f}, 0, 1.1f},
                                       {{0, -.04f, 1.75f}, 0, 1.1f},
                                       {{0, -.04f, 1.9f}, 0, 1.1f},
                                       {{0, .22f, 2.2f}, 4, 1.1f},
                                       {{0, -.42f, 1.55f}, 8, 1.1f},
                                       {{0, -.1f, 1.18f}, 0, 1.1f}};
    float hue = kTeamHues[me.skin % kMaxPlayers], noHue = -1;
    SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
    auto glove = [&](const char *file, const Socket &socket, Vec3 shift) {
        float rake = radians(socket.rake);
        Mat3 tilt = fromColumns({1, 0, 0}, {0, std::cos(rake), std::sin(rake)}, {0, -std::sin(rake), std::cos(rake)});
        Vec3 at = anchor + basis * (socket.at * s) + shift * kViewShrink;
        float size = .01f * kViewShrink * socket.size;
        drawStatic(models->get(file), compose(at, basis * tilt, {size, size, size}), lit);
    };
    // Working the bolt, the right hand leaves the grip: up to the handle, back, forward.
    const float pull = bolt > 0 ? std::sin(std::min(1.f, bolt * 1.4f) * kPi * .5f) : 0.f;
    glove("art/landing/HandGrip.glb", grips[k], (upv * .09f + right * .05f - fwd * .12f * bolt) * pull);
    if (holds[k].size > 0)
    {
        glove("art/landing/HandHold.glb", holds[k], (upv * -.07f - fwd * .03f) * reload - fwd * .34f * pump);
    }
    if (gearK > .02f && shownGear != Gear::Weapon && shownGear != Gear::Beam)
    {
        // The device in the left hand, held out and ready to throw.
        std::string file = shownGear == Gear::Scanner ? "Drone"
                           : shownGear == Gear::Grenade
                               ? "Shell" + std::to_string(int(spec(me.build).shell) - 1)
                           : me.build == Build::Medium ? "Trampoline"
                           : me.build == Build::Heavy  ? "DomeShell"
                                                       : "Emitter";
        const float size = shownGear == Gear::Grenade   ? .34f
                           : shownGear == Gear::Scanner ? .075f
                           : me.build == Build::Medium  ? .042f
                           : me.build == Build::Heavy   ? .3f
                                                        : .18f;
        float rise = 1 - gearK;
        float spin = f.reducedMotion ? 0.f : f.time * (shownGear == Gear::Scanner ? 2.f : .6f);
        Vec3 at = eye + (right * -.2f + upv * (-.17f - .25f * rise) + fwd * .42f +
                         upv * (.006f * std::sin(sway * 2.1f))) *
                            kViewShrink;
        Mat3 hold = fromColumns(right, upv, fwd) * Mat3::rotationY(spin) * Mat3::rotationX(-.35f);
        drawStatic(models->get((file == "DomeShell" ? "art/arsenal/" : "art/distrito/") + file + ".glb"),
                   compose(at, hold, {size * kViewShrink, size * kViewShrink, size * kViewShrink}), lit);
        glove("art/landing/HandHold.glb", {{0, 0, 0}, -30, 1.f},
              right * -.2f + upv * (-.2f - .25f * rise) + fwd * .4f - (anchor - eye) * (1 / kViewShrink));
    }
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    const float solid = 0;
    SetShaderValue(lit, loc.ghost, &solid, SHADER_UNIFORM_FLOAT);
    rlEnableBackfaceCulling();
    rlSetMatrixProjection(previous);
}

void Renderer::shadowPass(const Frame &f)
{
    Vec3 sun = sunOver(*f.map);
    Vec3 mid = (f.map->bounds.min + f.map->bounds.max) * .5f;
    float span = std::max(f.map->bounds.max.x - f.map->bounds.min.x, f.map->bounds.max.z - f.map->bounds.min.z);
    Camera3D light{};
    light.position = rv(mid + sun * 190);
    light.target = rv(mid);
    light.up = {0, 1, 0};
    light.fovy = span * (f.map->arena == Arena::Vertice ? 1.46f : f.map->arena == Arena::Distrito ? 1.02f : 1.15f);
    light.projection = CAMERA_ORTHOGRAPHIC;
    shadowBinding = 0;
    rlSetClipPlanes(1, 400);
    if (staticShadowMap != f.map)
    {
        // The station: once per map and shadow resolution.
        RenderTexture still{staticShadowFbo, staticShadowColor, staticShadowDepth};
        BeginTextureMode(still);
        ClearBackground(WHITE);
        BeginMode3D(light);
        drawScene(f, depth, true, Layer::Static);
        EndMode3D();
        EndTextureMode();
        staticShadowMap = f.map;
    }
    // Copy the station's depth, then add what moves on top of it.
    rlDrawRenderBatchActive();
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, staticShadowFbo);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, shadowFbo);
    rlBlitFramebuffer(0, 0, shadowSize, shadowSize, 0, 0, shadowSize, shadowSize, 0x00000100); // GL_DEPTH_BUFFER_BIT
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, 0);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, 0);
    RenderTexture target{shadowFbo, shadowColor, shadowDepth};
    BeginTextureMode(target);
    BeginMode3D(light);
    lightVP = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    drawScene(f, depth, true, Layer::Dynamic);
    EndMode3D();
    EndTextureMode();
    SetShaderValueMatrix(lit, loc.lightVP, lightVP);
    shadowBinding = shadowDepth.id;
}
void Renderer::setLights(const Frame &f, const Effects &effects)
{
    Vec3 eye = vv(f.camera.position);
    Vec3 sun = sunOver(*f.map);
    float sunColor[3] = {2.35f, 1.77f, 1.34f};
    float skyAmbient[3] = {.162f, .242f, .385f}, groundAmbient[3] = {.064f, .078f, .116f};
    float fogColor[3] = {.065f, .102f, .182f};
    float fogDensity = .0082f, emissive = 2.6f;
    if (f.map->arena == Arena::Vertice)
    {
        fogColor[0] = .184f;
        fogColor[1] = .093f;
        fogColor[2] = .132f;
        sunColor[0] = 3.46f;
        sunColor[1] = 2.18f;
        skyAmbient[2] = .445f;
    }
    else if (f.map->arena == Arena::Distrito)
    {
        // Low sun and a violet sky; the street lamps do the rest.
        std::copy_n(std::array{3.5f, 1.85f, 1.02f}.data(), 3, sunColor);
        std::copy_n(std::array{.215f, .215f, .40f}.data(), 3, skyAmbient);
        std::copy_n(std::array{.125f, .088f, .115f}.data(), 3, groundAmbient);
        std::copy_n(std::array{.205f, .112f, .165f}.data(), 3, fogColor);
        fogDensity = .0034f;
    }
    SetShaderValue(lit, loc.viewPos, &eye, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.time, &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.sunDir, &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.sunColor, sunColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.skyAmbient, skyAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.groundAmbient, groundAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogColor, fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.emissiveGain, &emissive, SHADER_UNIFORM_FLOAT);
    static const int debugMask = std::getenv("LASTBULLET_DEBUG") ? std::atoi(std::getenv("LASTBULLET_DEBUG")) : 0;
    SetShaderValue(lit, GetShaderLocation(lit, "debugMask"), &debugMask, SHADER_UNIFORM_INT);
    float noHue = -1;
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    float noRim[4] = {0, 0, 0, 0};
    SetShaderValue(lit, loc.rim, noRim, SHADER_UNIFORM_VEC4);

    std::array<Vector4, kMaxPlayers> feet{};
    int bodies = 0;
    if (f.state && quality > 0)
    {
        for (const auto &actor : f.state->fighters)
        {
            if (!actor.active)
            {
                continue;
            }
            const auto &p = actor.motor.position;
            feet[size_t(bodies++)] = {p.x, p.y, p.z, actor.alive() ? .64f : .89f};
        }
    }
    SetShaderValue(lit, loc.bodyCount, &bodies, SHADER_UNIFORM_INT);
    if (bodies)
    {
        SetShaderValueV(lit, loc.feet, feet.data(), SHADER_UNIFORM_VEC4, bodies);
    }

    std::vector<Vector4> pos, color, dir;
    pos.reserve(gl::kMaxLights);
    color.reserve(gl::kMaxLights);
    dir.reserve(gl::kMaxLights);
    for (const auto &l : f.map->lights)
    {
        // The original warm fittings and cool overhead fill lights keep
        // their colours. Restrict their reach so each sector has a distinct pool.
        bool cool = l.color.z > l.color.x;
        pos.push_back({l.position.x, l.position.y, l.position.z, cool ? 19.f : 22.f});
        Vec3 c = (l.color * l.color) * (cool ? 11.6f : 20.5f);
        color.push_back({c.x, c.y, c.z, 0});
        dir.push_back({l.direction.x, l.direction.y, l.direction.z, std::cos(radians(58))});
    }
    for (const auto &t : f.map->transits)
    {
        bool portal = t.kind == TransitKind::Portal;
        Vec3 p = t.entrance + Vec3{0, portal ? 2.45f : 1.04f, 0};
        pos.push_back({p.x, p.y, p.z, portal ? 8.3f : 4.7f});
        color.push_back(portal ? Vector4{3.9f, .46f, 8.65f, 0} : Vector4{.09f, 2.31f, 2.78f, 0});
        dir.push_back({0, -1, 0, -2});
    }
    if (!f.state && f.map->arena != Arena::Landing)
    {
        Vec3 key = heroStand(f.map->arena) + Vec3{3, 4, -.5f};
        pos.push_back({key.x, key.y, key.z, 5.8f});
        color.push_back({2.45f, 1.2f, .64f, 0});
        dir.push_back({0, -1, 0, -2});
    }
    else if (!f.state)
    {
        pos.push_back({51.7f, 7.77f, -20.46f, 5.8f});
        color.push_back({.32f, 2.38f, 6.67f, 0});
        dir.push_back({0, -1, 0, -2});
        pos.push_back({46.1f, 8.f, -21.7f, 6.3f});
        color.push_back({3.6f, 2.66f, 1.74f, 0});
        dir.push_back({0, -1, 0, -2});
    }
    // Pickups glow softly so they read from afar, as in the original.
    if (f.state)
    {
        for (size_t i = 0; i < f.map->pickups.size() && i < f.state->pickups.size(); i++)
        {
            if (!f.state->pickups[i].available())
            {
                continue;
            }
            Vec3 p = f.map->pickups[i].position + Vec3{0, 1.6f, 0};
            auto kind = f.map->pickups[i].kind;
            if (f.state->match.mode == GameMode::Arsenal && kind != PickupKind::Health)
            {
                kind = PickupKind::Assault;
            }
            Color tone = pickupColor(kind);
            Vec3 colour{float(tone.r), float(tone.g), float(tone.b)};
            Vec3 c = colour * colour * ((3.85f + .38f * std::sin(f.time * 3.f + float(i))) / (255.f * 255.f));
            pos.push_back({p.x, p.y, p.z, 5});
            color.push_back({c.x, c.y, c.z, 0});
            dir.push_back({0, -1, 0, -2});
        }
    }
    if (f.state && f.state->match.mode == GameMode::Core && coreGlow.charge >= 1)
    {
        // Drawn before the event lights so a busy fight never turns it off.
        Color tone = coreColor(coreGlow.heat);
        float power = 15 + 9 * coreGlow.heat * (1 + std::sin(f.time * (6 + 16 * coreGlow.heat)));
        Vec3 c = Vec3{tone.r / 255.f, tone.g / 255.f, tone.b / 255.f};
        c = c * c * power;
        pos.push_back({coreGlow.centre.x, coreGlow.centre.y, coreGlow.centre.z, 13});
        color.push_back({c.x, c.y, c.z, 0});
        dir.push_back({0, -1, 0, -2});
    }
    for (const auto &b : beacons)
    {
        if (b.tall && (b.floor - eye).lengthSq() < 2500)
        {
            Vec3 c{b.colour.r / 255.f, b.colour.g / 255.f, b.colour.b / 255.f};
            c = c * c * (4.2f + .8f * std::sin(f.time * 4));
            pos.push_back({b.ring.x, b.ring.y + 1.8f, b.ring.z, 9});
            color.push_back({c.x, c.y, c.z, 0});
            dir.push_back({0, -1, 0, -2});
        }
    }
    // Big arenas have more fittings than the shader takes: keep the nearest
    // and leave room for what happens in the match.
    if (constexpr size_t fixed = 38; pos.size() > fixed)
    {
        std::vector<size_t> order(pos.size());
        std::iota(order.begin(), order.end(), size_t(0));
        auto reach = [&](size_t i) { return (Vec3{pos[i].x, pos[i].y, pos[i].z} - eye).length() - pos[i].w; };
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return reach(a) < reach(b); });
        order.resize(fixed);
        for (auto *list : {&pos, &color, &dir})
        {
            std::vector<Vector4> kept;
            for (size_t i : order)
            {
                kept.push_back((*list)[i]);
            }
            *list = std::move(kept);
        }
    }
    std::vector<DynamicLight> dynamic;
    effects.collectLights(dynamic);
    std::sort(dynamic.begin(), dynamic.end(), [&](const DynamicLight &a, const DynamicLight &b) {
        return (a.position - eye).lengthSq() < (b.position - eye).lengthSq();
    });
    for (const auto &l : dynamic)
    {
        if (pos.size() >= size_t(gl::kMaxLights))
        {
            break;
        }
        pos.push_back({l.position.x, l.position.y, l.position.z, l.range});
        color.push_back({l.color.x, l.color.y, l.color.z, 0});
        dir.push_back({0, -1, 0, -2});
    }
    // LCD spill comes after event lights, so it never displaces a blast.
    if (quality >= 1)
    {
        for (const auto &panel : f.map->props)
        {
            if (panel.mesh != "Pantalla" || (panel.position - eye).lengthSq() > 2500)
            {
                continue;
            }
            if (pos.size() >= size_t(gl::kMaxLights))
            {
                break;
            }
            Vec3 p = panel.position + panel.basis.column(0) * 1.08f;
            float pulse = 1.f + .18f * std::sin(f.time * 2.6f + p.z);
            pos.push_back({p.x, p.y, p.z, 7.9f});
            color.push_back({.08f, 1.54f * pulse, 4.1f * pulse, 0});
            dir.push_back({0, -1, 0, -2});
        }
    }
    int count = int(std::min(pos.size(), size_t(gl::kMaxLights)));
    SetShaderValue(lit, loc.lightCount, &count, SHADER_UNIFORM_INT);
    if (count > 0)
    {
        SetShaderValueV(lit, loc.lightPos, pos.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(lit, loc.lightColor, color.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(lit, loc.lightDir, dir.data(), SHADER_UNIFORM_VEC4, count);
    }
}

void Renderer::drawSky(const Frame &f)
{
    // Drawn after the opaque scene, on a quad just inside the far plane: the
    // depth test skips the orbital shader wherever the station covers the sky.
    Vec3 eye = vv(f.camera.position);
    Vec3 fwd = (vv(f.camera.target) - eye).normalized();
    float scale = std::tan(f.camera.fovy * DEG2RAD * .5f);
    Vec3 right = fwd.cross(vv(f.camera.up)).normalized();
    Vec3 upv = right.cross(fwd) * scale;
    right = right * (scale * float(width) / float(height));
    if (skyLoc[0] < 0)
    {
        const char *names[] = {"forwardDir", "side",       "vertical", "time",    "sunDir",
                               "earthDay",   "earthNight", "clouds",   "moonMap", "arena"};
        for (size_t i = 0; i < skyLoc.size(); ++i)
        {
            skyLoc[i] = GetShaderLocation(skyShader, names[i]);
        }
    }
    SetShaderValue(skyShader, skyLoc[0], &fwd, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[1], &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[2], &upv, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[3], &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader, skyLoc[4], &sunOver(*f.map), SHADER_UNIFORM_VEC3);
    int arena = int(f.map->arena);
    SetShaderValue(skyShader, skyLoc[9], &arena, SHADER_UNIFORM_INT);
    BeginShaderMode(skyShader);
    SetShaderValueTexture(skyShader, skyLoc[5], earth);
    SetShaderValueTexture(skyShader, skyLoc[6], night);
    SetShaderValueTexture(skyShader, skyLoc[7], clouds);
    SetShaderValueTexture(skyShader, skyLoc[8], moon);
    float reach = kFar * .995f;
    auto corner = [&](float u, float v) {
        Vec3 p = eye + (fwd + right * (2 * u - 1) - upv * (2 * v - 1)) * reach;
        rlTexCoord2f(u, v);
        rlVertex3f(p.x, p.y, p.z);
    };
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    rlSetTexture(nebula.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    corner(0, 0);
    corner(0, 1);
    corner(1, 1);
    corner(1, 0);
    rlEnd();
    rlSetTexture(0);
    EndShaderMode();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}
void Renderer::occlusion(const Frame &f)
{
    if (quality == 0)
    {
        return; // the composite ignores the occlusion on low quality
    }
    float t = std::tan(f.camera.fovy * DEG2RAD * .5f);
    float tanHalf[2] = {t * float(width) / float(height), t};
    float clip[2] = {kNear, kFar};
    float texel[2] = {1.f / float(width), 1.f / float(height)};
    float radius = 1.5f;
    SetShaderValue(ssao, GetShaderLocation(ssao, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "clip"), clip, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, GetShaderLocation(ssao, "radius"), &radius, SHADER_UNIFORM_FLOAT);
    int shafts = 0, atmosphere = quality >= 2 ? 1 : 0;
    SetShaderValue(ssao, GetShaderLocation(ssao, "atmosphere"), &atmosphere, SHADER_UNIFORM_INT);
    if (atmosphere)
    {
        auto vec = [&](const char *name, Vec3 v) {
            SetShaderValue(ssao, GetShaderLocation(ssao, name), &v, SHADER_UNIFORM_VEC3);
        };
        Vec3 eye = vv(f.camera.position);
        Vec3 forward = (vv(f.camera.target) - eye).normalized();
        Vec3 right = forward.cross(vv(f.camera.up)).normalized();
        vec("eye", eye);
        vec("forwardDir", forward);
        vec("rightDir", right);
        Vec3 vertical = right.cross(forward);
        vec("upDir", vertical);
        Vec3 upInView{right.y, vertical.y, -forward.y};
        SetShaderValue(ssr, GetShaderLocation(ssr, "upInView"), &upInView, SHADER_UNIFORM_VEC3);
        SetShaderValue(ssr, GetShaderLocation(ssr, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
        SetShaderValue(ssr, GetShaderLocation(ssr, "clip"), clip, SHADER_UNIFORM_VEC2);
        // Use the first bloom target as scratch space until postProcess.
        // A tent resolve removes isolated subpixel hits on the deck.
        const auto &scratch = bloom.front();
        BeginTextureMode(scratch);
        BeginShaderMode(ssr);
        SetShaderValueTexture(ssr, GetShaderLocation(ssr, "depthMap"), hdr.depth);
        blit(hdr.texture, scratch.texture.width, scratch.texture.height);
        EndShaderMode();
        EndTextureMode();

        float step[2] = {1.33f / scratch.texture.width, 1.33f / scratch.texture.height};
        SetShaderValue(up, GetShaderLocation(up, "texel"), step, SHADER_UNIFORM_VEC2);
        BeginTextureMode(reflected);
        BeginShaderMode(up);
        blit(scratch.texture, reflected.texture.width, reflected.texture.height);
        EndShaderMode();
        EndTextureMode();
        vec("sunDir", sunOver(*f.map));
        SetShaderValueMatrix(ssao, GetShaderLocation(ssao, "lightVP"), lightVP);
        std::array<Vector4, 12> sources{};
        for (const auto &p : f.map->props)
        {
            if (p.mesh != "LuzTecho" && p.mesh != "Luz")
            {
                continue;
            }
            if ((p.position - eye).dot(forward) < -5 || (p.position - eye).lengthSq() > 4000)
            {
                continue;
            }
            Vec3 centre = p.position + Vec3{0, p.mesh == "Luz" ? 3.f : -.14f, 0};
            sources[size_t(shafts++)] = {centre.x, centre.y, centre.z, p.mesh == "Luz" ? 1.f : .53f};
            if (shafts == int(sources.size()))
            {
                break;
            }
        }
        if (shafts)
        {
            SetShaderValueV(ssao, GetShaderLocation(ssao, "shafts"), sources.data(), SHADER_UNIFORM_VEC4, shafts);
        }
    }
    SetShaderValue(ssao, GetShaderLocation(ssao, "shaftCount"), &shafts, SHADER_UNIFORM_INT);
    BeginTextureMode(ao);
    ClearBackground(WHITE);
    BeginShaderMode(ssao);
    SetShaderValueTexture(ssao, GetShaderLocation(ssao, "occluders"), shadowDepth);
    blit(hdr.depth, ao.texture.width, ao.texture.height);
    EndShaderMode();
    EndTextureMode();

    float aoTexel[2] = {1.f / float(ao.texture.width), 1.f / float(ao.texture.height)};
    SetShaderValue(ssaoBlur, GetShaderLocation(ssaoBlur, "texel"), aoTexel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssaoBlur, GetShaderLocation(ssaoBlur, "clip"), clip, SHADER_UNIFORM_VEC2);
    BeginTextureMode(aoBlurred);
    ClearBackground(WHITE);
    BeginShaderMode(ssaoBlur);
    SetShaderValueTexture(ssaoBlur, GetShaderLocation(ssaoBlur, "depthMap"), hdr.depth);
    blit(ao.texture, aoBlurred.texture.width, aoBlurred.texture.height);
    EndShaderMode();
    EndTextureMode();
}

void Renderer::adaptExposure(const Frame &f)
{
    // About a second to adapt, like the eye going from a corridor to the open.
    float rate = f.instantExposure ? 1.f : 1 - std::exp(-std::max(0.f, f.dt) * 1.4f);
    SetShaderValue(luminance, GetShaderLocation(luminance, "rate"), &rate, SHADER_UNIFORM_FLOAT);
    BeginTextureMode(lum);
    BeginBlendMode(BLEND_ALPHA);
    BeginShaderMode(luminance);
    blit(hdr.texture, 1, 1);
    EndShaderMode();
    EndBlendMode();
    EndTextureMode();
}

float Renderer::sceneLuminance() const
{
    if (!lum.id)
    {
        return 0;
    }
    auto *pixel = static_cast<unsigned short *>(rlReadTexturePixels(lum.texture.id, 1, 1, lum.texture.format));
    if (!pixel)
    {
        return 0;
    }
    // IEEE half to float.
    unsigned h = pixel[0];
    RL_FREE(pixel);
    int exponent = int(h >> 10 & 31), mantissa = int(h & 1023);
    float value = exponent == 0 ? std::ldexp(float(mantissa), -24) : std::ldexp(float(mantissa | 1024), exponent - 25);
    return h & 0x8000 ? -value : value;
}

void Renderer::postProcess(const Frame &f)
{
    // Bloom pyramid.
    Texture source = hdr.texture;
    for (size_t i = 0; i < bloom.size(); i++)
    {
        float texel[2] = {1.f / float(source.width), 1.f / float(source.height)};
        float threshold = i == 0 ? 1.2f : 0.f;
        SetShaderValue(down, GetShaderLocation(down, "texel"), texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(down, GetShaderLocation(down, "threshold"), &threshold, SHADER_UNIFORM_FLOAT);
        BeginTextureMode(bloom[i]);
        ClearBackground(BLACK);
        BeginShaderMode(down);
        blit(source, bloom[i].texture.width, bloom[i].texture.height);
        EndShaderMode();
        EndTextureMode();
        source = bloom[i].texture;
    }
    for (size_t i = bloom.size(); i-- > 1;)
    {
        Texture small = bloom[i].texture;
        float texel[2] = {1.f / float(small.width), 1.f / float(small.height)};
        SetShaderValue(up, GetShaderLocation(up, "texel"), texel, SHADER_UNIFORM_VEC2);
        BeginTextureMode(bloom[i - 1]);
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(up);
        blit(small, bloom[i - 1].texture.width, bloom[i - 1].texture.height);
        EndShaderMode();
        EndBlendMode();
        EndTextureMode();
    }
    float texel[2] = {1.f / float(width), 1.f / float(height)};
    float exposure = 1.15f, strength = .08f;
    SetShaderValue(composite, GetShaderLocation(composite, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(composite, GetShaderLocation(composite, "exposure"), &exposure, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "bloomStrength"), &strength, SHADER_UNIFORM_FLOAT);
    float damage = f.damage * (f.reducedMotion ? .28f : 1.f);
    SetShaderValue(composite, GetShaderLocation(composite, "damage"), &damage, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "time"), &f.time, SHADER_UNIFORM_FLOAT);
    static const bool aoDebug = std::getenv("LASTBULLET_AO") != nullptr;
    float aoStrength = aoDebug ? -1.f : quality == 0 ? 0.f : 1.f, adaptKey = kAdaptKey;
    SetShaderValue(composite, GetShaderLocation(composite, "aoStrength"), &aoStrength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, GetShaderLocation(composite, "adaptKey"), &adaptKey, SHADER_UNIFORM_FLOAT);
    int reflectDeck = reflected.id != 0;
    SetShaderValue(composite, GetShaderLocation(composite, "reflectDeck"), &reflectDeck, SHADER_UNIFORM_INT);
    BeginShaderMode(composite);
    if (reflectDeck)
    {
        SetShaderValueTexture(composite, GetShaderLocation(composite, "radiance"), reflected.texture);
    }
    SetShaderValueTexture(composite, GetShaderLocation(composite, "aoMap"), aoBlurred.texture);
    SetShaderValueTexture(composite, GetShaderLocation(composite, "lumMap"), lum.texture);
    if (!bloom.empty())
    {
        SetShaderValueTexture(composite, GetShaderLocation(composite, "bloomMap"), bloom[0].texture);
    }
    blit(hdr.texture, GetScreenWidth(), GetScreenHeight());
    EndShaderMode();
}

// The 2017 Unity scene stacks some props face to face: windows on walls,
// repeated floor slabs, fence posts. Once the OBJ axes were corrected those
// coplanar faces became visible and fought in the depth buffer, drawing
// flickering black stripes. Find them once and pull the smaller prop of
// each pair slightly towards the camera, so the detail always wins.
void Renderer::layerProps(const MapData &map)
{
    struct Tri
    {
        int prop;
        float u0, v0, u1, v1;
    };
    using Key = std::tuple<int, int, int, int>;
    std::map<Key, std::vector<Tri>> planes;
    std::vector<float> volume(map.props.size(), 0.f);
    propModels.assign(map.props.size(), nullptr);
    for (size_t i = 0; i < map.props.size(); ++i)
    {
        const auto &p = map.props[i];
        const auto *m = propModels[i] = models->get("props/" + p.mesh + ".obj");
        if (!m)
        {
            continue;
        }
        Vec3 e = (vv(m->bounds.max) - vv(m->bounds.min)) * p.scale;
        volume[i] = std::abs(e.x * e.y * e.z) + 1e-4f * float(i); // ties: later props in front
        Matrix t = compose(p.position, p.basis, {-p.scale.x, p.scale.y, -p.scale.z});
        for (int k = 0; k < m->model.meshCount; ++k)
        {
            const Mesh &mesh = m->model.meshes[k];
            if (!mesh.vertices)
            {
                continue;
            }
            int count = mesh.indices ? mesh.triangleCount * 3 : mesh.vertexCount;
            for (int j = 0; j + 2 < count; j += 3)
            {
                Vec3 w[3];
                for (int c = 0; c < 3; ++c)
                {
                    int id = mesh.indices ? mesh.indices[j + c] : j + c;
                    w[c] = vv(Vector3Transform(
                        {mesh.vertices[id * 3], mesh.vertices[id * 3 + 1], mesh.vertices[id * 3 + 2]}, t));
                }
                Vec3 n = (w[1] - w[0]).cross(w[2] - w[0]);
                float area = n.length();
                if (area < 1e-3f)
                {
                    continue;
                }
                n = n * (1 / area);
                // One orientation per plane, whichever way the face points.
                if (n.x < -1e-3f || (std::abs(n.x) <= 1e-3f && (n.y < -1e-3f || (std::abs(n.y) <= 1e-3f && n.z < 0))))
                {
                    n = n * -1.f;
                }
                Vec3 a = std::abs(n.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
                Vec3 u = n.cross(a).normalized(), v = n.cross(u);
                Tri tri{int(i), 1e9f, 1e9f, -1e9f, -1e9f};
                for (auto &q : w)
                {
                    tri.u0 = std::min(tri.u0, u.dot(q));
                    tri.u1 = std::max(tri.u1, u.dot(q));
                    tri.v0 = std::min(tri.v0, v.dot(q));
                    tri.v1 = std::max(tri.v1, v.dot(q));
                }
                planes[{int(std::lround(n.x * 50)), int(std::lround(n.y * 50)), int(std::lround(n.z * 50)),
                        int(std::lround(n.dot(w[0]) * 100))}]
                    .push_back(tri);
            }
        }
    }
    std::vector<std::pair<int, int>> pairs; // (front, back)
    for (auto &[key, tris] : planes)
    {
        // Planes a centimetre apart fight as well: compare with the next bucket too.
        auto next = planes.find({std::get<0>(key), std::get<1>(key), std::get<2>(key), std::get<3>(key) + 1});
        for (size_t a = 0; a < tris.size(); ++a)
        {
            auto test = [&](const Tri &o) {
                if (o.prop == tris[a].prop)
                {
                    return;
                }
                float du = std::min(tris[a].u1, o.u1) - std::max(tris[a].u0, o.u0);
                float dv = std::min(tris[a].v1, o.v1) - std::max(tris[a].v0, o.v0);
                if (du > .01f && dv > .01f)
                {
                    bool aFront = volume[size_t(tris[a].prop)] < volume[size_t(o.prop)];
                    pairs.emplace_back(aFront ? tris[a].prop : o.prop, aFront ? o.prop : tris[a].prop);
                }
            };
            for (size_t b = a + 1; b < tris.size(); ++b)
            {
                test(tris[b]);
            }
            if (next != planes.end())
            {
                for (const auto &o : next->second)
                {
                    test(o);
                }
            }
        }
    }
    std::sort(pairs.begin(), pairs.end());
    pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
    propLayer.assign(map.props.size(), 0);
    for (int pass = 0; pass < 8; ++pass) // the front prop of a pair sits one layer above the other
    {
        for (auto [front, back] : pairs)
        {
            propLayer[size_t(front)] = std::max(propLayer[size_t(front)], propLayer[size_t(back)] + 1);
        }
    }
    layeredMap = &map;
}

namespace
{
// LASTBULLET_PROFILE: waits for the GPU after each stage and prints the
// average cost of every stage, CPU and GPU together, once per 600 frames.
extern "C" void *glfwGetProcAddress(const char *name);
struct StageClock
{
    bool on = std::getenv("LASTBULLET_PROFILE") != nullptr;
    void (*finish)() = nullptr;
    std::array<double, 12> total{};
    std::array<const char *, 12> names{};
    double last = 0;
    int frames = 0;
    void begin()
    {
        if (!on)
        {
            return;
        }
        if (!finish)
        {
            finish = reinterpret_cast<void (*)()>(glfwGetProcAddress("glFinish"));
        }
        rlDrawRenderBatchActive();
        finish();
        last = GetTime();
    }
    void mark(size_t i, const char *name)
    {
        if (!on)
        {
            return;
        }
        rlDrawRenderBatchActive();
        finish();
        double now = GetTime();
        total[i] += now - last;
        names[i] = name;
        last = now;
    }
    void end()
    {
        if (!on || ++frames < 600)
        {
            return;
        }
        for (size_t i = 0; i < total.size(); ++i)
        {
            if (names[i])
            {
                std::printf("%-10s %.3f ms\n", names[i], 1000 * total[i] / frames);
            }
        }
        std::printf("--\n");
        total = {};
        frames = 0;
    }
};
StageClock stageClock;
} // namespace

void Renderer::render(const Frame &f, Effects &effects)
{
    stageClock.begin();
    resize();
    viewEye = vv(f.camera.position);
    pads.clear();
    ferry = Ferry::at(f.reducedMotion ? 0.f : f.time);
    if (f.map->arena != Arena::Landing)
    {
        ferry.centre += Vec3{-50, 14, 46};
    }
    lastSpin = f.reducedMotion ? 0.f : f.time;
    if (f.map->arena == Arena::Distrito)
    {
        city->sync(*f.map, f.state ? f.state->panels : std::vector<uint8_t>(f.map->panels.size(), panel::integrity),
                   f.physics, f.dt);
        int dust = 0;
        for (const auto &w : city->takeWrecks())
        {
            if (++dust <= 26)
            {
                effects.collapse(w.centre, w.basis, w.half, w.floor);
            }
        }
        if (city->takeChange())
        {
            staticShadowMap = nullptr;
        }
    }
    placeCore(f);
    placeObjectives(f);
    placeAuras(f);
    if (f.state && f.state->match.mode == GameMode::Heist)
    {
        for (const auto &d : f.state->devices)
        {
            if (d.kind == DeviceKind::Fire)
            {
                effects.burn(d.position, kit::fireRadius, f.dt);
            }
            else if (d.kind == DeviceKind::Gas)
            {
                effects.poison(d.position, kit::gasRadius, f.dt);
            }
        }
    }
    if (f.state)
    {
        poseActors(f);
        dynamics->setPanels(f.state->panels);
    }
    stageClock.mark(0, "pose");
    shadowPass(f);
    stageClock.mark(1, "shadows");
    setLights(f, effects);

    BeginTextureMode(hdr);
    ClearBackground(BLACK);
    rlSetClipPlanes(kNear, kFar);
    BeginMode3D(f.camera);
    {
        // Gribb-Hartmann planes of the camera, pointing inwards and normalized.
        Matrix m = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
        Vector4 r0{m.m0, m.m4, m.m8, m.m12}, r1{m.m1, m.m5, m.m9, m.m13}, r2{m.m2, m.m6, m.m10, m.m14},
            r3{m.m3, m.m7, m.m11, m.m15};
        auto plane = [](Vector4 a, Vector4 b, float s) {
            Vector4 p{a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w};
            float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            return Vector4{p.x / l, p.y / l, p.z / l, p.w / l};
        };
        frustum = {plane(r3, r0, 1),  plane(r3, r0, -1), plane(r3, r1, 1),
                   plane(r3, r1, -1), plane(r3, r2, 1),  plane(r3, r2, -1)};
    }
    // Opaque fragments carry the deck's reflectivity in the HDR alpha channel.
    // Cutouts already use discard. Restore blending before the particle pass.
    rlDisableColorBlend();
    culling = true;
    drawScene(f, lit, false);
    culling = false;
    stageClock.mark(3, "scene");
    drawSky(f);
    stageClock.mark(2, "sky");
    rlEnableColorBlend();
    if (f.colliders)
    {
        for (const auto &p : f.map->props)
        {
            rlPushMatrix();
            Matrix m = compose(p.colliderCenter, p.basis, {1, 1, 1});
            rlMultMatrixf(MatrixToFloat(m));
            DrawCubeWires({0, 0, 0}, p.colliderHalf.x * 2, p.colliderHalf.y * 2, p.colliderHalf.z * 2, LIME);
            rlPopMatrix();
        }
        for (const auto &n : f.map->nav)
        {
            DrawSphere(rv(n.position), .2f, ORANGE);
        }
    }
    if (f.state)
    {
        drawMates(f);
    }
    effects.draw(f.camera, sprite, pads, *f.map, f.time, quality, ferry, coreGlow, beacons, auras, f.screen);
    stageClock.mark(4, "effects");
    if (f.state)
    {
        drawViewModel(f);
    }
    EndMode3D();
    EndTextureMode();
    stageClock.mark(5, "viewmodel");
    shadowBinding = 0;
    occlusion(f);
    stageClock.mark(6, "ssao+ssr");
    adaptExposure(f);
    postProcess(f);
    stageClock.mark(7, "post");
    stageClock.end();
}
} // namespace lb::gfx
