#include "core/profile.hpp"
#include "client/uniforms.hpp"
#include "client/renderer.hpp"
#include "client/pilot.hpp"
#include "client/gl33.hpp"
#include "client/shaders_day.hpp"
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
// The weapons in first person, a size up so they fill the gloves' grip.
// Third person keeps the fit table's scale.
constexpr float kViewGun = 1.3f;
// At the hip the weapon sits close under the right eye (WeaponFit::hip)
// and turns out to the right (WeaponFit::toe), so it is seen from behind:
// the back of the sight about two thirds across and 60 percent down, the
// receiver running straight down out of the screen below it.
// Its own lens, narrower than the camera's: large and with little
// distortion, the same on every field of view and through the aim zoom.
constexpr float kViewLens = 50.f;
constexpr float kNear = .1f, kFar = 1300;
// Depth offset, in normalized device units, between stacked coplanar props.
// About 1 cm at 20 m with the near plane above; far below a wall's thickness.
constexpr float kLayerBias = 5e-6f;
constexpr float kAdaptKey = .094f; // average luminance kept at the base exposure
const Vec3 orbitSun = Vec3{-.22f, .81f, .62f}.normalized();
const Vec3 plazaSun = Vec3{.56f, .48f, .71f}.normalized();
const Vec3 eveningSun = Vec3{-.55f, .46f, .66f}.normalized();
const Vec3 morningSun = Vec3{.488f, .742f, .460f}.normalized(); // where the photographed sky has it
const Vec3 yardSun = Vec3{-.52f, .62f, .59f}.normalized();
const Vec3 &sunOver(const MapData &map)
{
    return map.arena == Arena::Proving    ? yardSun
           : map.arena == Arena::Alameda  ? plazaSun
           : map.arena == Arena::Distrito ? eveningSun
           : map.arena == Arena::Haneul   ? morningSun
                                          : orbitSun;
}

// Haneul has its own scenery, and shares the machines with Distrito.
std::string cityPart(const Frame &f, const std::string &name)
{
    if (f.map->arena == Arena::Haneul)
    {
        for (const char *own : {"Ground", "Skyline", "Cable"})
        {
            if (name.starts_with(own))
            {
                return "art/" + haneulFolder + "/" + name + ".glb";
            }
        }
    }
    return cityFolder(f) + name + ".glb";
}
// The statuette that a pilot leaves: their build, in the colour of the squad.
std::string statueOf(const Fighter &p)
{
    static constexpr const char *builds[kBuildCount] = {"light", "medium", "heavy"};
    return std::string("statue_") + builds[size_t(p.build)] + "_" + "abcd"[p.squad % 4];
}
// Bodies left on the floor: how many, how long they lie, and the final sink.
constexpr size_t kMaxCorpses = 12;
constexpr float kCorpseLife = 12.f, kCorpseSink = 2.f;
// Original blue, then orange, yellow and green teams, then extra colours.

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
    lit = LoadShaderFromMemory(gl::litVertex.c_str(), (std::string(gl::litHead) + gl::daylight + gl::litFragment).c_str());
    xray = LoadShaderFromMemory(gl::litVertex.c_str(), gl::xrayFragment);
    depth = LoadShaderFromMemory(gl::depthVertex.c_str(), gl::depthFragment);
    sprite = LoadShaderFromMemory(nullptr, gl::spriteFragment);
    skyShader = LoadShaderFromMemory(nullptr, gl::sky);
    down = LoadShaderFromMemory(nullptr, gl::downsample);
    up = LoadShaderFromMemory(nullptr, gl::upsample);
    composite = LoadShaderFromMemory(nullptr, gl::composite);
    ssao = LoadShaderFromMemory(nullptr, gl::ssao);
    ssaoBlur = LoadShaderFromMemory(nullptr, gl::ssaoBlur);
    luminance = LoadShaderFromMemory(nullptr, gl::luminance);
    ssr = LoadShaderFromMemory(nullptr, gl::reflections);
    day = LoadShaderFromMemory(gl::dayVertex().c_str(), gl::dayFragment().c_str());
    daySky = LoadShaderFromMemory(nullptr, gl::daySky().c_str());
    for (Shader s : {lit, depth, sprite, skyShader, down, up, composite, ssao, ssaoBlur, luminance, ssr, day, daySky})
    {
        if (!IsShaderValid(s) || s.id == rlGetShaderIdDefault())
        {
            throw std::runtime_error("No se pudieron compilar los shaders (se necesita OpenGL 3.3)");
        }
    }
    lit.locs[SHADER_LOC_MAP_EMISSION] = uniformAt(lit, "emissionMap");
    lit.locs[SHADER_LOC_MAP_OCCLUSION] = uniformAt(lit, "detailMap");
    depthSurface = uniformAt(depth, "surface");
    lit.locs[SHADER_LOC_MAP_HEIGHT] = uniformAt(lit, "chunkMap");
    depth.locs[SHADER_LOC_MAP_HEIGHT] = uniformAt(depth, "chunkMap");
    day.locs[SHADER_LOC_MAP_HEIGHT] = uniformAt(day, "chunkMap");
    daySurface = uniformAt(day, "surface");
    dayInstanced = uniformAt(day, "instanced");
    dayOwn = uniformAt(day, "ownAt");
    dayScan = uniformAt(day, "scanAt");
    haneul = std::make_unique<DayScene>(root.parent_path() / "art");
    // Samplers of different kinds may not share a unit, used or not.
    for (Shader s : {lit, day, daySky, composite, depth})
    {
        haneul->describe(s);
    }
    depthInstanced = uniformAt(depth, "instanced");
    litInstanced = uniformAt(lit, "instanced");
    lit.locs[SHADER_LOC_MAP_BRDF] = uniformAt(lit, "shadowMap");
    auto L = [&](const char *n) { return uniformAt(lit, n); };
    loc = {L("viewPos"),    L("sunDir"),       L("sunColor"),    L("skyAmbient"), L("groundAmbient"), L("fogColor"),
           L("fogDensity"), L("cloudTop"), L("emissiveGain"), L("shadowTexel"), L("lightGrid"), L("gridFrom"), L("gridScale"), L("lightPos"),      L("lightColor"),
           L("lightDir"),   L("tint"),         L("lightVP"),     L("teamHue"),    L("rim"),           L("surface"),
           L("time"),       L("feet"),         L("bodyCount"),   L("depthBias"),  L("ghost"),        L("weave")};

    textures = std::make_unique<TextureCache>(root);
    catalog = std::make_unique<MaterialCatalog>(root / "models.json");
    models = std::make_unique<ModelLibrary>(root, *textures, *catalog, lit);
    if (!bodies.load(root.parent_path()))
    {
        TraceLog(LOG_WARNING, "LastBullet: art/anim or art/outfits/*.rig.json missing, clothes are not drawn");
    }
    city = std::make_unique<City>(*models);
    furnishing = std::make_unique<Props>(*models);
    furnishing->maps = [this](const std::string &name, bool scan) { return haneul ? haneul->own(name, scan) : Vector4{0, 0, 0, -1}; };
    // Warm up the embedded maps before the first shot or respawn. LoadModel
    // decodes the PNGs synchronously and would stall a frame on first use.
    for (const auto &gun : guns)
    {
        if (!models->get(gun.path))
        {
            throw std::runtime_error(std::string("Falta el modelo ") + gun.path);
        }
    }
    for (auto file : outfits)
    {
        if (!models->get(file))
            throw std::runtime_error(std::string("Falta el personaje ") + file);
    }
    static constexpr const char *kWeaves[] = {"Knit", "Twill", "Ripstop", "Cordura", "Leather", "Shell"};
    for (size_t i = 0; i < weaves.size(); i++)
    {
        weaves[i] = textures->get(std::string("../art/outfits/") + kWeaves[i] + ".png", textures->flatNormal());
    }
    for (const char *file : {frag.path, gas.path, fire.path, dome.path, pad.path, cloak.path,
                             "art/equipment/Gloves.glb", "art/landing/Sleeve.glb",
                             "art/equipment/Tablet.glb", "art/equipment/Paddle.glb",
                             "art/equipment/Case.glb", "art/equipment/Cartridge.glb", "art/equipment/RocketShell.glb"})
    {
        if (!models->get(file))
        {
            throw std::runtime_error(std::string("Falta el modelo ") + file);
        }
    }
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
    for (unsigned fbo : {shadowFbo, staticShadowFbo, nearShadowFbo, nearStillFbo[0], nearStillFbo[1], ownShadowFbo})
    {
        if (fbo)
        {
            rlUnloadFramebuffer(fbo); // also releases the attached depth texture
        }
    }
    for (Texture t : {shadowColor, staticShadowColor, nearShadowColor, nearStillColor[0], nearStillColor[1], ownShadowColor})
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
    uniforms::forget();
}

void Renderer::setQuality(int q)
{
    quality = std::clamp(q, 0, 3);
    int size = quality == 0 ? 1024 : quality == 1 ? 2048 : 4096;
    if (shadowFbo && size == shadowSize)
    {
        return;
    }
    for (unsigned fbo : {shadowFbo, staticShadowFbo, nearShadowFbo, nearStillFbo[0], nearStillFbo[1], ownShadowFbo})
    {
        if (fbo)
        {
            rlUnloadFramebuffer(fbo); // also releases the attached depth texture
        }
    }
    for (Texture t : {shadowColor, staticShadowColor, nearShadowColor, nearStillColor[0], nearStillColor[1], ownShadowColor})
    {
        if (t.id)
        {
            rlUnloadTexture(t.id);
        }
    }
    shadowSize = size;
    auto target = [&](unsigned &fbo, Texture &color, Texture &depthMap, int size) {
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
    target(shadowFbo, shadowColor, shadowDepth, size);
    target(staticShadowFbo, staticShadowColor, staticShadowDepth, size);
    target(ownShadowFbo, ownShadowColor, ownShadowDepth, quality >= 1 ? 1536 : 768);
    if (quality >= 1)
    {
        target(nearShadowFbo, nearShadowColor, nearShadowDepth, size);
        for (size_t i = 0; i < 2; i++)
        {
            target(nearStillFbo[i], nearStillColor[i], nearStillDepth[i], size);
        }
    }
    else
    {
        nearShadowFbo = 0;
        nearShadowColor = nearShadowDepth = {};
        nearStillFbo = {};
        nearStillColor = nearStillDepth = {};
    }
    staticShadowMap = nearShadowMap = nullptr;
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
    if (w == width && h == height && hdr.id && sized == quality)
    {
        return;
    }
    width = w;
    height = h;
    sized = quality;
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
    if (const auto *gl = gl33::functions())
    {
        // The edges of the scene, four samples to the pixel; Ultra draws it larger.
        if (samples)
        {
            gl->deleteFramebuffers(1, &samples);
            gl->deleteRenderbuffers(2, sampleBuffers.data());
            samples = 0;
        }
        if (quality == 2)
        {
            gl->genFramebuffers(1, &samples);
            gl->genRenderbuffers(2, sampleBuffers.data());
            gl->bindFramebuffer(gl33::Framebuffer, samples);
            constexpr unsigned formats[] = {gl33::Rgba16F, gl33::DepthComponent24};
            constexpr unsigned places[] = {gl33::ColorAttachment, gl33::DepthAttachment};
            for (size_t i = 0; i < 2; i++)
            {
                gl->bindRenderbuffer(gl33::Renderbuffer, sampleBuffers[i]);
                gl->renderbufferStorageMultisample(gl33::Renderbuffer, 4, formats[i], w, h);
                gl->framebufferRenderbuffer(gl33::Framebuffer, places[i], gl33::Renderbuffer, sampleBuffers[i]);
            }
            if (gl->checkFramebufferStatus(gl33::Framebuffer) != 0x8CD5)
            {
                gl->deleteFramebuffers(1, &samples);
                gl->deleteRenderbuffers(2, sampleBuffers.data());
                samples = 0;
            }
            gl->bindFramebuffer(gl33::Framebuffer, 0);
        }
    }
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

// Local transforms for the parts of a weapon that are free to move.
// Bone coordinates are in the same space as the imported meshes.
static Matrix jointTransform(Hardware part, const Mechanism &action)
{
    Mat3 turn;
    Vec3 pivot, travel;
    switch (part)
    {
    case Hardware::Magazine:
        travel = action.magazine;
        break;
    case Hardware::Handle:
        if (action.weapon == Weapon::Sniper)
        {
            pivot = {0, .0468f, .072f};
            turn = Mat3::rotationZ(-.98f * action.rack);
        }
        else
        {
            travel.z = -.062f * action.rack;
            break;
        }
        [[fallthrough]];
    case Hardware::Bolt:
        travel.z = -action.cycle * (action.weapon == Weapon::Sniper ? .08f : .042f);
        break;
    case Hardware::Slide:
        travel.z = -.035f * action.cycle;
        break;
    case Hardware::Lever:
        turn = Mat3::rotationX(-1.06f * action.cycle);
        break;
    case Hardware::Hammer:
        turn = Mat3::rotationX(-.51f * action.cycle);
        break;
    case Hardware::Rocket:
        travel.z = .66f * action.reload;
        travel.x = .33f * action.reload;
        break;
    case Hardware::Shell:
        if (action.spent || (action.closed && action.cycle < .02f))
        {
            // Thrown out of the port; the next one is still on its way up.
            // With the action closed the chamber hides it.
            return compose({0, .066f, -.011f}, Mat3{}, {1e-4f, 1e-4f, 1e-4f});
        }
        travel.y = .029f * action.cycle;
        break;
    case Hardware::Vent:
        pivot = {-.004f, .03f, 0};
        turn = Mat3::rotationZ(action.vent);
        break;
    default:
        return MatrixIdentity();
    }
    return compose(pivot - turn * pivot + travel, turn, {1, 1, 1});
}

// Gribb-Hartmann planes of the current camera, pointing inwards and normalized.
void Renderer::aimCulling()
{
    const Matrix m = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    const Vector4 r0{m.m0, m.m4, m.m8, m.m12}, r1{m.m1, m.m5, m.m9, m.m13}, r2{m.m2, m.m6, m.m10, m.m14}, r3{m.m3, m.m7, m.m11, m.m15};
    auto plane = [](Vector4 a, Vector4 b, float s) {
        const Vector4 p{a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w};
        const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
        return Vector4{p.x / l, p.y / l, p.z / l, p.w / l};
    };
    frustum = {plane(r3, r0, 1), plane(r3, r0, -1), plane(r3, r1, 1), plane(r3, r1, -1), plane(r3, r2, 1), plane(r3, r2, -1)};
}

bool Renderer::visible(Vector4 sphere) const
{
    for (const auto &p : frustum)
    {
        if (p.x * sphere.x + p.y * sphere.y + p.z * sphere.z + p.w < -sphere.w)
        {
            return false;
        }
    }
    return true;
}

// Every pixel would otherwise try all the lights: a grid over the ones there are
// says, as a mask of 64 bits, which can reach each part of the arena.
void Renderer::spreadLights(const std::vector<Vector4> &lamps)
{
    constexpr int kSide = gl::kLightSide, kTall = gl::kLightTall;
    Vec3 low{1e9f, 1e9f, 1e9f}, high = -low;
    for (const auto &l : lamps)
    {
        low = {std::min(low.x, l.x - l.w), std::min(low.y, l.y - l.w), std::min(low.z, l.z - l.w)};
        high = {std::max(high.x, l.x + l.w), std::max(high.y, l.y + l.w), std::max(high.z, l.z + l.w)};
    }
    if (lamps.empty())
    {
        low = high = {};
    }
    const Vec3 cell{std::max(1.f, high.x - low.x) / kSide, std::max(1.f, high.y - low.y) / kTall,
                    std::max(1.f, high.z - low.z) / kSide};
    lightMask.assign(size_t(kSide * kSide * kTall), {});
    for (size_t i = 0; i < lamps.size(); i++)
    {
        const auto &l = lamps[i];
        const float at[3] = {l.x, l.y, l.z}, from[3] = {low.x, low.y, low.z}, size[3] = {cell.x, cell.y, cell.z};
        const int cells[3] = {kSide, kTall, kSide};
        int first[3], last[3];
        for (int a = 0; a < 3; a++)
        {
            first[a] = std::clamp(int((at[a] - l.w - from[a]) / size[a]), 0, cells[a] - 1);
            last[a] = std::clamp(int((at[a] + l.w - from[a]) / size[a]), 0, cells[a] - 1);
        }
        auto gap = [&](int a, int c) { // from the light to a cell, along an axis
            const float near = from[a] + float(c) * size[a];
            return std::max({near - at[a], at[a] - near - size[a], 0.f});
        };
        for (int y = first[1]; y <= last[1]; y++)
        {
            for (int z = first[2]; z <= last[2]; z++)
            {
                const float dy = gap(1, y), dz = gap(2, z), rest = l.w * l.w - dy * dy - dz * dz;
                for (int x = first[0]; x <= last[0]; x++)
                {
                    const float dx = gap(0, x);
                    if (dx * dx < rest + .1f)
                    {
                        lightMask[size_t((y * kSide + z) * kSide + x)][i / 64] |= uint64_t(1) << (i % 64);
                    }
                }
            }
        }
    }
    if (!lightGrid)
    {
        lightGrid = rlLoadTexture(lightMask.data(), kSide * 4, kSide * kTall, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
        rlTextureParameters(lightGrid, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_NEAREST);
        rlTextureParameters(lightGrid, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_NEAREST);
    }
    else
    {
        rlUpdateTexture(lightGrid, 0, 0, kSide * 4, kSide * kTall, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, lightMask.data());
    }
    // On a unit of its own, out of the way of the materials.
    constexpr int unit = 14;
    rlActiveTextureSlot(unit);
    rlEnableTexture(lightGrid);
    rlActiveTextureSlot(0);
    const Vec3 scale{1 / cell.x, 1 / cell.y, 1 / cell.z};
    SetShaderValue(lit, loc.lightGrid, &unit, SHADER_UNIFORM_INT);
    SetShaderValue(lit, loc.gridFrom, &low, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.gridScale, &scale, SHADER_UNIFORM_VEC3);
    if (byDay)
    {
        SetShaderValue(day, uniformAt(day, "lightGrid"), &unit, SHADER_UNIFORM_INT);
        SetShaderValue(day, uniformAt(day, "gridFrom"), &low, SHADER_UNIFORM_VEC3);
        SetShaderValue(day, uniformAt(day, "gridScale"), &scale, SHADER_UNIFORM_VEC3);
    }
}

const StaticModel *Renderer::heistModel(const Frame &f, const std::string &name, Vec3 at)
{
    if (f.map->arena != Arena::Haneul)
    {
        return models->get("art/distrito/" + name + ".glb");
    }
    const std::string stem = "art/" + haneulFolder + "/props/" + name;
    const StaticModel *whole = models->get(stem + ".glb");
    if (!whole)
    {
        return nullptr;
    }
    const Vector3 size = Vector3Subtract(whole->bounds.max, whole->bounds.min);
    const float seen = Vector3Length(size) * .5f / std::max(1.f, (at - vv(f.camera.position)).length());
    const std::string which = levelName(name, seen > .15f ? 0 : seen > .042f ? 1 : 2);
    const StaticModel *m = models->get("art/" + haneulFolder + "/props/" + which + ".glb");
    if (m && byDay && !ownMaps.contains(m))
    {
        ownMaps[m] = {haneul->own(which, false), haneul->own(which, true)};
    }
    return m;
}

void Renderer::drawStatic(const StaticModel *m, const Matrix &transform, Shader shader, const Mechanism *action,
                          int only, Texture screen)
{
    if (!m)
    {
        return;
    }
    int surface = static_cast<int>(m->surface);
    if (m->surface == StaticModel::Surface::Fitted && shader.id == lit.id)
    {
        shader = day;
    }
    if (shader.id == day.id)
    {
        SetShaderValue(day, daySurface, &surface, SHADER_UNIFORM_INT);
        static constexpr std::array<Vector4, 2> none{Vector4{0, 0, 0, -1}, {0, 0, 0, -1}};
        const auto own = ownMaps.find(m);
        const auto &where = own == ownMaps.end() ? none : own->second;
        SetShaderValue(day, dayOwn, &where[0], SHADER_UNIFORM_VEC4);
        SetShaderValue(day, dayScan, &where[1], SHADER_UNIFORM_VEC4);
    }
    else if (shader.id == lit.id || shader.id == depth.id)
    {
        SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
    }
    else if (shader.id == xray.id)
    {
        SetShaderValue(shader, uniformAt(xray,"surface"), &surface, SHADER_UNIFORM_INT);
    }
    const bool rigid = m->surface != StaticModel::Surface::Outfit;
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
        if (only >= 0 && i != only)
        {
            continue;
        }
        if (culling && rigid && size_t(i) < m->spheres.size())
        {
            const Vector4 &s = m->spheres[size_t(i)];
            Vector3 c = Vector3Transform({s.x, s.y, s.z}, transform);
            if (!visible({c.x, c.y, c.z, s.w * stretch}))
            {
                continue;
            }
        }
        Material mat = m->model.materials[m->model.meshMaterial[i]];
        mat.shader = shader;
        mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
        mat.maps[MATERIAL_MAP_OCCLUSION].texture =
            m->surface == StaticModel::Surface::Alameda ? alamedaSky : detail;
        const bool dressed = size_t(i) < m->cloth.size();
        if (dressed && shader.id == lit.id)
        {
            const auto &cloth = m->cloth[size_t(i)];
            mat.maps[MATERIAL_MAP_METALNESS].texture = weaves[size_t(cloth.weave) % weaves.size()];
            const float weave[4] = {m->spheres[size_t(i)].y < 0 ? -cloth.tiles : cloth.tiles, cloth.fibre, cloth.relief, clothOutline};
            SetShaderValue(lit, loc.weave, weave, SHADER_UNIFORM_VEC4);
        }
        const auto &mesh = dressed && clothLevel >= 0 && m->cloth[size_t(i)].far[size_t(clothLevel)].vaoId
                               ? m->cloth[size_t(i)].far[size_t(clothLevel)]
                               : m->model.meshes[i];
        if (screen.id && mesh.colors && mesh.colors[1] == 0)
        {
            // Material is a shallow copy. Never leave a temporary render
            // target bound on the model used by another pilot.
            auto &albedo = mat.maps[MATERIAL_MAP_ALBEDO].texture;
            const auto previous = albedo;
            albedo = screen;
            DrawMesh(mesh, mat, transform);
            albedo = previous;
        }
        else if (action && mesh.colors)
        {
            const auto part = Hardware(255 - mesh.colors[3]);
            DrawMesh(mesh, mat, MatrixMultiply(jointTransform(part, *action), transform));
        }
        else
        {
            DrawMesh(mesh, mat, transform);
        }
    }
}

void Renderer::drawBatch(const ModelBatch& batch, Shader shader)
{
    if (batch.instances.empty())
    {
        return;
    }

    const auto* model = models->get(batch.modelPath);

    if (!model)
    {
        return;
    }

    for (const auto& instance : batch.instances)
    {
        drawStatic(
            model,
            compose(
                instance.position,
                instance.basis,
                instance.scale
            ),
            shader
        );
    }
}

bool Renderer::drawOutfit(const rig::Pose &pose, Build build, Shader shader, const OutfitPose &suit)
{
    const auto *model = models->get(outfits[int(build)]);
    if (!model || !bodies.ready()) return false;
    // The local bounds of a sleeve or glove in the bind pose have no
    // relation to the animated position. Cull the whole fighter instead.
    if (culling)
    {
        Vec3 pivot = pose[rig::Hips].centre;
        for (const auto &p : frustum)
        {
            if (p.x * pivot.x + p.y * pivot.y + p.z * pivot.z + p.w < -3.4f)
                return true;
        }
    }
    std::array<Matrix,kSkinJoints> transforms;
    for (size_t i = 0; i < transforms.size(); ++i)
    {
        auto &bone = suit.joint[i];
        transforms[i] = compose(bone.origin,bone.basis,{1,1,1});
    }
    rlEnableShader(shader.id);
    rlSetUniformMatrices(uniformAt(shader,"joints[0]"),transforms.data(),int(transforms.size()));
    // As many triangles as can be seen. Shadows do with fewer.
    const float seen = distance(pose[rig::Hips].centre, viewEye) / viewZoom;
    clothLevel = (seen > 62 ? 1 : seen > 17 ? 0 : -1) + (shader.id == depth.id && seen > 9 ? 1 : 0);
    clothLevel = std::min(clothLevel, 1);
    clothOutline = std::clamp((seen - 10) / 26, 0.f, .9f);
    drawStatic(model,MatrixIdentity(),shader);
    clothLevel = -1;
    return true;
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
    if (f.map->arena == Arena::Proving)
    {
        drawRuins(shader, shadowPass, layer);
    }
    else if (heistArena(f.map->arena))
    {
        drawCity(f, shader, shadowPass, layer);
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
            {
                const profile::Scope watched(shadowPass ? profile::ShadowActors : profile::Parts);
                drawActors(f, shader, shadowPass);
            }

            for (const auto& batch : f.modelBatches)
            {
                drawBatch(batch, shader);
            }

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
// What stands still is only drawn once for the shadows; the glass goes apart.
void Renderer::drawRuins(Shader shader, bool shadowPass, Layer layer, bool glass)
{
    if (!buildings.ready())
    {
        return;
    }
    static Material stock = LoadMaterialDefault();
    const int surface = int(StaticModel::Surface::Building);
    if (shader.id == lit.id && byDay)
    {
        shader = day;
    }
    SetShaderValue(shader, shader.id == lit.id ? loc.surface : shader.id == day.id ? daySurface : depthSurface, &surface, SHADER_UNIFORM_INT);
    if (shader.id != depth.id)
    {
        const float strain = buildings.strainView ? 1.f : 0.f;
        SetShaderValue(shader, uniformAt(shader, "strainView"), &strain, SHADER_UNIFORM_FLOAT);
    }
    if (shader.id == day.id)
    {
        const int panes = glass;
        SetShaderValue(day, uniformAt(day, "glass"), &panes, SHADER_UNIFORM_INT);
    }
    Material mat = stock;
    MaterialMap maps[12];
    std::copy_n(stock.maps, 12, maps);
    mat.maps = maps;
    mat.shader = shader;
    // The blocks are many and all alike: what they share is only said once.
    auto begin = [&] {
        rlDrawRenderBatchActive();
        rlEnableShader(shader.id);
        const Matrix one = MatrixIdentity();
        const Matrix view = rlGetMatrixModelview(), projection = rlGetMatrixProjection();
        const float white[4] = {1, 1, 1, 1};
        auto put = [&](int slot, const Matrix &m) {
            if (shader.locs[slot] >= 0)
            {
                rlSetUniformMatrix(shader.locs[slot], m);
            }
        };
        put(SHADER_LOC_MATRIX_MODEL, one);
        put(SHADER_LOC_MATRIX_NORMAL, one);
        put(SHADER_LOC_MATRIX_VIEW, view);
        put(SHADER_LOC_MATRIX_PROJECTION, projection);
        put(SHADER_LOC_MATRIX_MVP, MatrixMultiply(view, projection));
        if (shader.locs[SHADER_LOC_COLOR_DIFFUSE] >= 0)
        {
            rlSetUniform(shader.locs[SHADER_LOC_COLOR_DIFFUSE], white, SHADER_UNIFORM_VEC4, 1);
        }
        for (int i = 0; i < 12; i++)
        {
            if (maps[i].texture.id && shader.locs[SHADER_LOC_MAP_DIFFUSE + i] >= 0)
            {
                rlActiveTextureSlot(i);
                rlEnableTexture(maps[i].texture.id);
                rlSetUniform(shader.locs[SHADER_LOC_MAP_DIFFUSE + i], &i, SHADER_UNIFORM_INT, 1);
            }
        }
    };
    auto block = [](const Mesh &mesh) {
        if (mesh.vertexCount)
        {
            rlEnableVertexArray(mesh.vaoId);
            mesh.indices ? rlDrawVertexArrayElements(0, mesh.triangleCount * 3, nullptr) : rlDrawVertexArray(0, mesh.vertexCount);
        }
    };
    auto end = [&] {
        rlDisableVertexArray();
        for (int i = 0; i < 12; i++)
        {
            if (maps[i].texture.id && shader.locs[SHADER_LOC_MAP_DIFFUSE + i] >= 0)
            {
                rlActiveTextureSlot(i);
                rlDisableTexture();
            }
        }
        rlActiveTextureSlot(0);
        rlDisableShader();
    };
    maps[MATERIAL_MAP_ALBEDO].texture = textures->white();
    maps[MATERIAL_MAP_METALNESS].texture = maps[MATERIAL_MAP_EMISSION].texture = textures->black();
    maps[MATERIAL_MAP_NORMAL].texture = textures->flatNormal();
    maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
    maps[MATERIAL_MAP_OCCLUSION].texture = detail;
    maps[MATERIAL_MAP_HEIGHT].texture = buildings.palette();
    auto draw = [&](const Mesh &mesh) {
        if (mesh.vertexCount)
        {
            DrawMesh(mesh, mat, MatrixIdentity());
        }
    };
    auto seen = [&](Vec3 at, float radius) {
        return !culling || std::none_of(frustum.begin(), frustum.end(), [&](const Vector4 &p) {
            return p.x * at.x + p.y * at.y + p.z * at.z + p.w < -radius;
        });
    };
    // The nearest first, or the last for the glass: what is hidden is not shaded.
    static std::vector<std::pair<float, const gfx::Ruins::Part *>> order;
    order.clear();
    for (const auto &part : buildings.buildings())
    {
        const bool baked = part.baked >> stillMap & 1;
        const bool some = (glass ? part.panes : part.skin).vertexCount || part.broken;
        if (!some || (layer == Layer::Static && !baked) || (layer == Layer::Dynamic && baked) || !seen(part.middle, part.radius))
        {
            continue;
        }
        const float away = shadowPass ? 0 : (part.middle - viewEye).length() - part.radius * .6f;
        order.push_back({glass ? -away : away, &part});
    }
    if (!shadowPass)
    {
        std::sort(order.begin(), order.end());
    }
    if (!shadowPass && !glass)
    {
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling(); // every chunk is closed
    }
    begin();
    for (const auto &[away, which] : order)
    {
        const auto &part = *which;
        block(glass ? part.panes : part.skin);
        if (part.broken)
        {
            block(glass ? part.shards : part.flesh);
        }
    }
    end();
    if (glass)
    {
        if (shader.id == day.id)
        {
            const int solid = 0;
            SetShaderValue(day, uniformAt(day, "glass"), &solid, SHADER_UNIFORM_INT);
        }
        return;
    }
    rlDisableBackfaceCulling();
    if (layer != Layer::Dynamic)
    {
        draw(buildings.ground());
    }
    if (layer != Layer::Static)
    {
        draw(buildings.loose());
    }
    if (!shadowPass)
    {
        for (const auto &heap : buildings.mounds())
        {
            if (heap.mesh.vertexCount && seen(heap.middle, 14))
            {
                draw(heap.mesh);
            }
        }
    }
}

// Alameda has many identical shutters, railings and furnishings. Draw each
// mesh once for the instances that survived demolition and camera culling.
void Renderer::drawFittings(Shader shader)
{
    const int instanced = shader.id == lit.id ? litInstanced : depthInstanced;
    const int on = 1, off = 0, surface = static_cast<int>(StaticModel::Surface::Alameda);
    SetShaderValue(shader, shader.id == lit.id ? loc.surface : depthSurface, &surface, SHADER_UNIFORM_INT);
    SetShaderValue(shader, instanced, &on, SHADER_UNIFORM_INT);
    std::vector<Matrix> whole, cracked;
    for (const auto &[name, batch] : city->fittings())
    {
        whole.clear();
        cracked.clear();
        for (const auto &instance : batch.instances)
        {
            const int level = city->integrity(instance.panel);
            if (level && (!culling || visible(instance.sphere)))
            {
                (level == 1 && shader.id == lit.id ? cracked : whole).push_back(instance.transform);
            }
        }
        auto draw = [&](const std::vector<Matrix> &transforms) {
            const auto &model = batch.model->model;
            for (int i = 0; i < model.meshCount; ++i)
            {
                Material mat = model.materials[model.meshMaterial[i]];
                mat.shader = shader;
                mat.maps[MATERIAL_MAP_BRDF].texture.id = shadowBinding;
                mat.maps[MATERIAL_MAP_OCCLUSION].texture = alamedaSky;
                DrawMeshInstanced(model.meshes[i], mat, transforms.data(), int(transforms.size()));
            }
        };
        if (!whole.empty())
        {
            draw(whole);
        }
        if (!cracked.empty())
        {
            const Vector4 cracks{1, 1, 1, .62f}, none{1, 1, 1, 0};
            SetShaderValue(lit, loc.tint, &cracks, SHADER_UNIFORM_VEC4);
            draw(cracked);
            SetShaderValue(lit, loc.tint, &none, SHADER_UNIFORM_VEC4);
        }
    }
    SetShaderValue(shader, instanced, &off, SHADER_UNIFORM_INT);
}

void Renderer::drawCity(const Frame &f, Shader shader, bool shadowPass, Layer layer)
{
    auto part = [&](const std::string &name) { return models->get(cityPart(f, name)); };
    if (piecesOf != f.map && !f.map->vaults.empty())
    {
        // All at once, so that the first to fall does not stop the picture.
        piecesOf = f.map;
        std::vector<std::string> names{"loot_box", "vault_shut", "vault_open", "cash_station", "station_mark", "station_mark_on"};
        for (char s : {'a', 'b', 'c', 'd'})
        {
            names.push_back(std::string("station_mark_") + s);
            for (const char *build : {"light", "medium", "heavy"})
            {
                names.push_back(std::string("statue_") + build + "_" + s);
            }
        }
        for (const auto &name : names)
        {
            for (float away : {1.f, 15.f, 100.f}) // its three levels
            {
                heistModel(f, name, vv(f.camera.position) + Vec3{away, 0, 0});
            }
        }
    }
    // What stands on a floor that can break moves; the rest never does.
    auto machines = [&](bool loose) {
        const auto *match = f.state && f.state->match.mode == GameMode::Heist ? &f.state->match.heist : nullptr;
        auto place = [&](const Machine &m, const std::string &name) {
            const Vec3 front = (m.stand - m.position).flat().normalized();
            const Vec3 at = m.position - Vec3{0, city->drop(m.loose), 0};
            drawStatic(heistModel(f, name, at), compose(at, Mat3::rotationY(std::atan2(front.x, front.z)), {1, 1, 1}), shader);
        };
        for (size_t i = 0; i < f.map->vaults.size(); i++)
        {
            if ((f.map->vaults[i].loose >= 0) != loose)
            {
                continue;
            }
            // Those that have nothing in them stand open.
            const bool shut = !match || shadowPass || std::any_of(match->loot.begin(), match->loot.end(), [&](const Loot &l) {
                return l.vault == i && (l.status == LootStatus::Waiting || l.status == LootStatus::Locked);
            });
            place(f.map->vaults[i], shut ? "vault_shut" : "vault_open");
        }
        for (size_t i = 0; i < f.map->stations.size(); i++)
        {
            if ((f.map->stations[i].loose >= 0) != loose)
            {
                continue;
            }
            place(f.map->stations[i], "cash_station");
            if (shadowPass)
            {
                continue;
            }
            // Its lights: of whoever is being paid; green where the box is awaited.
            std::string mark = "station_mark";
            for (size_t k = 0; match && k < match->loot.size(); k++)
            {
                const Loot &l = match->loot[k];
                if (l.status == LootStatus::Transfer && l.station[l.used] == i && l.owner >= 0)
                {
                    mark = std::string("station_mark_") + "abcd"[l.owner % 4];
                    break;
                }
                if ((l.status == LootStatus::Loose || l.status == LootStatus::Carried) && (l.station[0] == i || l.station[1] == i))
                {
                    mark = "station_mark_on";
                }
            }
            place(f.map->stations[i], mark);
        }
    };
    if (!f.map->building.slabs.empty())
    {
        drawRuins(shader, shadowPass, layer);
    }
    if (byDay)
    {
        // The far map leaves none out: it is the light's frustum that counts there.
        static const std::array<Vector4, 6> everything{Vector4{0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}};
        const bool main = shader.id != depth.id;
        furnishing->wires = wires && main;
        furnishing->draw(main ? day : depth, main ? daySurface : depthSurface, main ? dayInstanced : depthInstanced,
                         culling ? frustum : everything, culling ? viewEye : Vec3{0, 60, 0}, shadowPass,
                         layer == Layer::All ? 0 : 1u << stillMap, layer == Layer::Dynamic);
    }
    if (layer != Layer::Dynamic)
    {
        if (f.map->arena == Arena::Alameda)
        {
            for (const char *batch : {"Ground", "District", "Promenade", "Festival"})
            {
                drawStatic(part(batch), MatrixIdentity(), shader);
            }
        }
        else if (f.map->arena == Arena::Haneul)
        {
            drawStatic(part("Ground0"), MatrixIdentity(), shader);
        }
        else
        {
            for (const char *batch :
                 {"YardA", "YardB", "YardC", "Tower", "Street", "Rim", "Boosters"})
            {
                drawStatic(part(batch), MatrixIdentity(), shader);
            }
        }
        for (const auto &wall : city->walls())
        {
            drawStatic(&wall, MatrixIdentity(), shader);
        }
        if (f.map->arena == Arena::Alameda)
        {
            drawFittings(shader);
        }
        else
        {
            if (dressedMap != f.map)
            {
                dressedMap = f.map;
                dressed.clear();
                for (const auto &d : f.map->dressing)
                {
                    if (const auto *model = models->get(dressingFile(d.model)))
                    {
                        const Matrix at = compose(d.position, Mat3::fromEulerYXZ({0, d.yaw, 0}), d.scale);
                        const Vector3 middle =
                            Vector3Transform(Vector3Scale(Vector3Add(model->bounds.min, model->bounds.max), .5f), at);
                        const float reach = Vector3Distance(model->bounds.min, model->bounds.max) * .5f *
                                            std::max({std::abs(d.scale.x), std::abs(d.scale.y), std::abs(d.scale.z)});
                        dressed.push_back({model, at, {middle.x, middle.y, middle.z, reach}});
                    }
                }
            }
            for (const auto &d : dressed)
            {
                // Out of view, or a couple of pixels wide.
                const Vec3 away = Vec3{d.sphere.x, d.sphere.y, d.sphere.z} - viewEye;
                if (culling && (!visible(d.sphere) || d.sphere.w * d.sphere.w < 2e-6f * away.lengthSq()))
                {
                    continue;
                }
                drawStatic(d.model, d.at, shader);
            }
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
            if (f.map->arena == Arena::Alameda)
            {
                drawStatic(part("Crowd"), MatrixIdentity(), shader);
            }
            drawStatic(part("Skyline"), MatrixIdentity(), shader);
        }
        if (!shadowPass && f.map->arena == Arena::Distrito)
        {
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
    for (size_t i = 0; layer != Layer::Dynamic && f.map->arena != Arena::Alameda && i < f.map->transits.size(); i++)
    {
        // A cable comes down with either of its ends.
        if (f.map->transits[i].kind == TransitKind::Zip && !(f.physics && f.physics->severed(int(i))))
        {
            drawStatic(part("Cable" + std::to_string(i)), MatrixIdentity(), shader);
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
    auto part = [&](const std::string &name) { return models->get(cityPart(f, name)); };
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
            drawStatic(models->get(pad.path), compose(d.position, Mat3::rotationY(d.position.x),
                                               {pad.world,pad.world,pad.world}), shader);
        }
        else if (d.kind == DeviceKind::Dome)
        {
            drawStatic(models->get(dome.path), compose(d.position + Vec3{0,.17f,0},
                       Mat3::rotationY(f.time) * Mat3::rotationX(-kPi / 2),
                       {dome.world,dome.world,dome.world}), shader);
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
        Vec3 at = p.motor.position;
        const Mat3 pose = fallenPose(i, at, Mat3::rotationY(-p.yaw));
        drawStatic(heistModel(f, statueOf(p), at), compose(at, pose, {1, 1, 1}), shader);
    }
}

// Shields, healing beams and the searchlights of the stands.
void Renderer::placeAuras(const Frame &f)
{
    auras.clear();
    for (int i = 0; f.map->arena == Arena::Distrito && i < 6; i++)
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
                             float(d.health) / float(kit::domeHealth), skinColor(heist::skins[d.squad % heist::maxSquads])});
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
            if (i == f.local && f.viewModel && gunMuzzle)
            {
                from = vv(f.camera.position) + *gunMuzzle; // the tip of the tool in hand
            }
            auras.push_back({Aura::Beam, from, o.chest(), .5f, 1, {110, 255, 170, 255}});
        }
    }
}

// Where everything Atraco cares about is, as seen from one squad.
void Renderer::placeObjectives(const Frame &f)
{
    beacons.clear();
    if (!f.state || f.state->match.mode != GameMode::Heist || f.map->arena == Arena::Proving)
    {
        return;
    }
    const auto &fighters = f.state->fighters;
    const Color gold{255, 196, 70, 255}, open{70, 255, 170, 255};
    auto machine = [&](Machine m, Color colour, float progress, bool tall) {
        m = f.map->placed(m, f.state->panels, f.state->sunk);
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
        drawStatic(heistModel(f, "loot_box", at), compose(at, turn, {1, 1, 1}), shader);
    }
}

// The statuette of a fallen pilot, on a heavy base. The server only
// moves its centre, so its tilt is played here: the hit rocks it, and its
// weight brings it back on its foot; thrown, it tumbles end over end along
// its flight. Once a frame, whatever the number of passes.
void Renderer::updateFallen(const Frame &f)
{
    if (!f.state)
    {
        return;
    }
    const auto &s = *f.state;
    const float dt = std::clamp(f.dt, 0.f, .05f);
    const Vec3 up{0, 1, 0};
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &p = s.fighters[size_t(i)];
        auto &g = fallen[size_t(i)];
        const bool carried =
            std::any_of(s.fighters.begin(), s.fighters.end(), [&](const Fighter &o) { return o.holding == i; });
        if (!p.active || p.alive() || carried)
        {
            g.live = false;
            continue;
        }
        const Vec3 position = p.motor.position;
        if (!g.live)
        {
            // Knocked backwards, with a little twist of its own.
            g.live = true;
            g.orient = Mat3::rotationY(-p.yaw);
            g.lastPosition = position;
            const Vec3 back = forwardFrom(p.yaw).flat().normalized() * -1.f;
            g.spin = up.cross(back) * 2.4f + up * (float((i * 37) % 7) - 3) * .25f;
        }
        Vec3 velocity = dt > 0 ? (position - g.lastPosition) / dt : Vec3{};
        g.lastPosition = position;
        if (velocity.lengthSq() > 900 || f.instantExposure)
        {
            velocity = {}; // moved in one go: revived, or back at a spawn
        }
        // A scripted capture shows it already settled.
        const int steps = f.instantExposure ? 150 : 1;
        const float h = f.instantExposure ? 1 / 60.f : dt;
        for (int step = 0; step < steps; step++)
        {
            const Vec3 axis = g.orient.column(1);
            const float tilt = std::acos(std::clamp(axis.y, -1.f, 1.f));
            const bool flying = std::abs(velocity.y) > 1.5f || velocity.flat().length() > 2.5f;
            if (flying)
            {
                // End over end along the throw, keeping any twist about its length.
                const Vec3 roll = up.cross(velocity.flat()) * .9f + axis * g.spin.dot(axis);
                g.spin = lerp(g.spin, roll, 1 - std::exp(-3 * h));
            }
            else
            {
                Vec3 fall = up.cross(axis);
                if (fall.lengthSq() < 1e-6f)
                {
                    fall = up.cross(Vec3{std::cos(float(i)), 0, std::sin(float(i))}); // upright: any side
                }
                fall = fall.normalized();
                float rate = g.spin.dot(fall);
                // All its weight is in the disc: it swings back, less each time.
                rate -= 34.f * std::sin(std::min(tilt, 1.7f)) * h;
                rate *= std::exp(-2.6f * h);
                // The floor takes the rest of the spin.
                g.spin = fall * rate + (g.spin - fall * g.spin.dot(fall)) * std::exp(-5 * h);
            }
            const float angle = g.spin.length() * h;
            if (angle > 1e-5f)
            {
                g.orient = aboutAxis(g.spin.normalized(), angle) * g.orient;
            }
            // Keep it a rotation.
            Vec3 y = g.orient.column(1).normalized();
            Vec3 x = g.orient.column(0);
            x = (x - y * x.dot(y)).normalized();
            g.orient = fromColumns(x, y, x.cross(y));
        }
    }
}

// Where to draw a figure so its lowest point rests on the floor under it.
// Its parts: the disc (radius .49, .13 tall), the chest (a ball of .33 around
// 1.25) and the head (one of .14 around 1.54).
Mat3 Renderer::fallenPose(int slot, Vec3 &at, Mat3 upright) const
{
    const auto &g = fallen[size_t(slot)];
    if (!g.live)
    {
        return upright; // in somebody's hands
    }
    const Vec3 u = g.orient.column(1);
    const float flat = std::sqrt(std::max(0.f, 1 - u.y * u.y));
    constexpr float middle = .69f;
    float low = std::min({-middle * u.y - .49f * flat, (.13f - middle) * u.y - .49f * flat,
                          (1.25f - middle) * u.y - .33f * flat - .12f * (1 - flat), (1.54f - middle) * u.y - .14f});
    // Turn about its middle, then lift it so it sits on the floor.
    at = at + Vec3{0, -low, 0} - u * middle;
    return g.orient;
}

// F3: what Bullet and the hit test see. Only what is near and in front of
// the camera, in plain lines: the whole district is thousands of shapes.
void Renderer::drawColliders(const Frame &f)
{
    constexpr float reach = 70;
    const Vec3 eye = vv(f.camera.position), ahead = (vv(f.camera.target) - eye).normalized();
    auto visible = [&](Vec3 centre, float radius) {
        const Vec3 d = centre - eye;
        return d.lengthSq() < (reach + radius) * (reach + radius) && d.dot(ahead) > -radius;
    };
    for (const auto &p : f.map->props)
    {
        if (!visible(p.colliderCenter, p.colliderHalf.length()))
        {
            continue;
        }
        rlPushMatrix();
        Matrix m = compose(p.colliderCenter, p.basis, {1, 1, 1});
        rlMultMatrixf(MatrixToFloat(m));
        DrawCubeWires({0, 0, 0}, p.colliderHalf.x * 2, p.colliderHalf.y * 2, p.colliderHalf.z * 2, LIME);
        rlPopMatrix();
    }
    // The pieces fitted to the solid props' meshes, as Bullet places them.
    for (const auto &d : f.map->dressing)
    {
        const auto found = f.map->shapes.find(d.model);
        if (!d.solid || found == f.map->shapes.end() || !visible(d.position, 6))
        {
            continue;
        }
        const Mat3 turn = Mat3::fromEulerYXZ({0, d.yaw, 0});
        auto at = [&](Vec3 p) { return rv(d.position + turn * Vec3{p.x * d.scale.x, p.y * d.scale.y, p.z * d.scale.z}); };
        for (const auto &piece : found->second)
        {
            for (size_t t = 0; t + 2 < piece.faces.size(); t += 3)
            {
                const Vector3 a = at(piece.points[piece.faces[t]]), b = at(piece.points[piece.faces[t + 1]]),
                              c = at(piece.points[piece.faces[t + 2]]);
                DrawLine3D(a, b, SKYBLUE);
                DrawLine3D(b, c, SKYBLUE);
                DrawLine3D(c, a, SKYBLUE);
            }
        }
    }
    for (const auto &n : f.map->nav)
    {
        if (visible(n.position, 1))
        {
            const Vector3 c = rv(n.position + Vec3{0, .2f, 0});
            DrawLine3D({c.x - .25f, c.y, c.z}, {c.x + .25f, c.y, c.z}, ORANGE);
            DrawLine3D({c.x, c.y, c.z - .25f}, {c.x, c.y, c.z + .25f}, ORANGE);
            DrawLine3D({c.x, c.y - .25f, c.z}, {c.x, c.y + .25f, c.z}, ORANGE);
        }
    }
    if (!f.state)
    {
        return;
    }
    // The pilots: in red the parts bullets hit (the head in magenta), lag
    // compensated on the server to where they were on the shooter's screen;
    // in yellow the capsule that collides with the level.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &p = f.state->fighters[size_t(i)];
        if (!p.active || !p.alive() || (i == f.local && f.viewModel))
        {
            continue;
        }
        const Vec3 feet = p.motor.position;
        constexpr float body = tuning::capsuleRadius, tall = tuning::capsuleHeight;
        DrawCapsuleWires(rv(feet + Vec3{0, body, 0}), rv(feet + Vec3{0, tall - body, 0}), body, 8, 2, YELLOW);
        for (const auto &part : hitParts(p.build))
        {
            DrawCapsuleWires(rv(hitPoint(p, part.a)), rv(hitPoint(p, part.b)), part.radius, 6, 2,
                             part.head ? MAGENTA : RED);
        }
    }
}

void Renderer::resetMatch()
{
    for (auto &g : fallen)
    {
        g.live = false;
    }
    dynamics.reset();
    dynamicMap = staticShadowMap = nearShadowMap = layeredMap = nullptr;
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
    viewModel.reset();
    inHands.reset();
    putAway = 0;
    ejected = 0;
    casings.clear();
    shellOut = false;
    viewSprint = viewWork = viewGear = viewDash = 0;
    shownGear = Gear::Weapon;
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
        const profile::Scope watched(profile::Ghosts);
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

Gait Renderer::gaitOf(const Frame &f, int slot) const
{
    const auto &a = actors[size_t(slot)];
    const auto &match = f.state->match;
    const auto &fighter = f.state->fighters[size_t(slot)];
    Gait g = a.motion.gait(a.armed);
    // The squad that won celebrates, if it stands still.
    g.dance = match.phase == Phase::Intermission && match.winner >= 0 && match.mode == GameMode::Heist &&
              f.state->fighters[size_t(match.winner)].squad == fighter.squad && g.speed < .6f && g.flight < .1f;
    g.armed = g.armed && !g.dance;
    return g;
}

void Renderer::poseActors(const Frame &f)
{
    // Atraco has no bodies on the floor: the fallen are figures.
    const bool heist = f.state->match.mode == GameMode::Heist;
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
                if (heist)
                {
                    a.fitted = false;
                }
                else if (!a.wasAlive || !a.fitted)
                {
                    // A client that joined mid-fall has no previous frame.
                    auto &clip = *clips[RifleIdle];
                    auto &inst = instance(actors.front(), RifleIdle);
                    clip.pose(inst, 0, 0, 0);
                    a.fitted = samplePilot(clip, inst, fighter.motor.position, Mat3::rotationY(-fighter.yaw), a.rig);
                }
                if (a.fitted && !heist)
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
            const bool busy = f.state->match.hauling(i) || fighter.holding >= 0;
            if (fighter.health < a.health)
            {
                // Away from whoever hurt it, if that is known; else back.
                const int by = fighter.lastAttacker;
                Vec3 away = Mat3::rotationY(-fighter.yaw) * Vec3{0, 0, 1};
                if (by >= 0 && by < kMaxPlayers && by != i && f.state->fighters[size_t(by)].active)
                {
                    away = (motor.position - f.state->fighters[size_t(by)].motor.position).flat().normalized();
                }
                a.motion.struck(Mat3::rotationY(fighter.yaw) * away * std::clamp(float(a.health - fighter.health) / 45.f, .25f, 1.f));
            }
            a.health = fighter.health;
            a.mount = a.motion.animate(tracks, fighter, motor.grounded || waiting, busy, f.physics, f.time, f.dt, i,
                                       a.rig);
            a.armed = !busy && fighter.task == Task::None &&
                      (fighter.gear == Gear::Weapon || fighter.gear == Gear::Beam);
            if (bodies.ready())
            {
                // Past forty metres every other frame, past eighty one in three.
                const float away = distance(motor.position, vv(f.camera.position));
                const int every = away > 170 ? 3 : away > 85 ? 2 : 1;
                a.owed += f.dt;
                if (every == 1 || a.owed > float(every - 1) * f.dt + .5f * f.dt || a.owed > .05f)
                {
                    a.locals = a.body.update(bodies, fighter.build, gaitOf(f, i), motor.position, f.time, a.owed, i, f.physics);
                    a.owed = 0;
                }
            }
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
    if(ok && heistArena(f.map->arena))
    {
        const auto &gun = weaponFit(Weapon::Assault);
        const gfx::Clip *still = bodies.ready() ? bodies.clip("Idle_Loop") : nullptr;
        if (!still) { drawPilot(hero, shader); return; }
        const LocalPose locals = bodies.sample(*still, f.reducedMotion ? 0.f : f.time / still->length, true);
        auto suit = dress(bodies, Build::Medium, locals, {}, {}, origin, Mat3::rotationY(1.165f), hero,
                          Mat3::rotationY(1.165f), &gun);
        if (drawOutfit(hero, Build::Medium, shader, suit))
        {
            drawStatic(models->get(gun.path),compose(suit.weapon.origin,suit.weapon.basis,{1,1,1}),shader);
            return;
        }
    }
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
        if (!fighter.active || (!shadowPass && i == f.local && f.viewModel && fighter.alive()))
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
            const bool special = a.fitted && fighter.alive();
            const bool busy = f.state->match.hauling(i) || fighter.holding >= 0;
            OutfitPose suit;
            const auto &gun = weaponFit(w,healer);
            const bool parade = gaitOf(f, i).dance; // its hands are empty
            bool clothed = false;
            if (a.fitted && heist)
            {
                const bool armed = !busy && !parade && fighter.task == Task::None &&
                                   (fighter.gear == Gear::Weapon || healer);
                const float reload = std::sin(kPi * std::clamp(fighter.arsenal.reloading / spec(w).reloadTime,0.f,1.f));
                // The same in all the passes of a frame.
                auto &worn = suits[size_t(i)];
                if (worn.frame != frameCount)
                {
                    const profile::Scope watched(profile::Dress);
                    worn.frame = frameCount;
                    worn.pose = dress(bodies, fighter.build, a.locals, a.body.feet(), gaitOf(f, i), fighter.motor.position,
                                      Mat3::rotationY(-fighter.yaw), a.rig, a.mount.rotation, armed ? &gun : nullptr, reload);
                }
                suit = worn.pose;
                clothed = drawOutfit(a.rig, fighter.build, shader, suit);
            }
            if (!clothed)
            {
                if (a.fitted)
                {
                    drawPilot(a.rig, shader, bulk, heist ? int(fighter.build) : -1);
                }
                drawSkinned(*clips[size_t(a.clip)], *source.poses[size_t(a.clip)], m, shader, a.fitted ? &a.rig : nullptr,
                            busy || special);
            }
            if (special && !busy)
            {
                // Follow the same rotations as the animated hands. Looking only
                // at the fighter's yaw would make the rifle float during a sprint.
                const Mat3 basis = a.mount.rotation * Mat3::rotationY(kPi);
                if (fighter.task != Task::None || parade)
                {
                    // At work the hands are empty, held out in front.
                }
                else if (fighter.gear == Gear::Grenade || fighter.gear == Gear::Gadget)
                {
                    const auto &device = deviceFit(fighter.build, fighter.gear);
                    const float size = device.handheld * 2.7f;
                    drawStatic(models->get(device.path),
                        compose(a.rig[rig::HandL].centre + basis * (Vec3{0,.12f,.09f} - device.centre * size),
                                basis, {size,size,size}), shader);
                }
                else
                {
                    if(clothed)
                    {
                        drawStatic(models->get(gun.path),compose(suit.weapon.origin,suit.weapon.basis,{1,1,1}),shader);
                    }
                    else
                    {
                        const float size = 2.23f * gun.scale;
                        const Vec3 grip = gun.grip - Vec3{0,.039f,.013f};
                        drawStatic(models->get(gun.path),
                                   compose(a.rig[rig::HandR].centre - basis * (grip * size), basis,
                                           {size, size, size}), shader);
                    }
                }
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
    SetShaderValue(xray, uniformAt(xray, "viewPos"), &eye, SHADER_UNIFORM_VEC3);
    const int colour = uniformAt(xray, "xrayColor");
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
            const auto &gun = weaponFit(mate.arsenal.current, mate.gear == Gear::Beam);
            const bool armed = !s.match.hauling(i) && mate.holding < 0 && mate.task == Task::None &&
                               (mate.gear == Gear::Weapon || mate.gear == Gear::Beam);
            const bool parade = gaitOf(f, i).dance;
            auto suit = dress(bodies, mate.build, a.locals, a.body.feet(), gaitOf(f, i), mate.motor.position,
                              Mat3::rotationY(-mate.yaw), a.rig, a.mount.rotation, armed && !parade ? &gun : nullptr);
            if(drawOutfit(a.rig,mate.build,xray,suit)) continue;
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
    return models->get(weaponFit(w).path);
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
    const auto *shell = models->get("art/equipment/RocketShell.glb");
    for (const auto &p : f.state->projectiles)
    {
        if (p.kind != Shell::Rocket)
        {
            const DeviceFit *device = p.kind == Shell::Dome ? &dome : p.kind == Shell::Frag ? &frag :
                                      p.kind == Shell::Gas ? &gas : p.kind == Shell::Fire ? &fire : nullptr;
            const float size = device ? device->world : 1.f;
            drawStatic(models->get(device ? device->path : std::string(cityFolder(f)) + "Meteor.glb"),
                       compose(p.position, Mat3::rotationY(f.time * 7) * Mat3::rotationZ(f.time * 11),
                               {size, size, size}), shader);
            continue;
        }
        Vec3 fwd = p.velocity.normalized();
        if (fwd.lengthSq() < .5f)
        {
            continue;
        }
        Vec3 side = std::abs(fwd.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}.cross(fwd).normalized();
        Vec3 upv = fwd.cross(side);
        drawStatic(shell, fitted(shell, p.position, fromColumns(side, upv, fwd), .9f / extent(shell->bounds)), shader);
    }
}

// Where the telekinesis puts the load in front of the eye.
constexpr float holdAhead = 1.25f, holdSide = .2f, holdBelow = .12f, holdLoot = .325f, holdFigure = .36f,
                holdBarrel = .36f;

void Renderer::drawHand(HandPose pose, Vec3 at, Mat3 basis, float size, Vec3 elbow, float tuck)
{
    drawStatic(models->get("art/equipment/Gloves.glb"), compose(at,basis,{size,size,size}),lit,nullptr,int(pose));
    const Vec3 joint = at + basis*(wrist(pose)*size);
    Vec3 axis = (joint - elbow).normalized();
    Vec3 across = axis.cross(basis.column(2)).normalized();
    if (across.lengthSq() < .5f) across = axis.cross(basis.column(0)).normalized();
    const Mat3 bracer = fromColumns(across, axis, across.cross(axis));
    // A bent wrist turns the cuff away from the forearm; tucking the sleeve
    // further in, a little wider, keeps the cut edge inside the glove.
    float radius = .0087f*size*(1+.16f*tuck);
    drawStatic(models->get("art/landing/Sleeve.glb"),
               compose(joint-axis*((.026f-.011f*tuck)*size),bracer,{radius,size*.013f,radius}),lit);
}

void Renderer::drawViewModel(const Frame &f)
{
    gunMuzzle.reset();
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
        std::string name = loot     ? "loot_box"
                           : figure ? statueOf(f.state->fighters[size_t(me.holding)])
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
                        above * (holdBelow - (loot ? .17f : 0.f) - .025f * std::sin(t * 2.3f) + run + holdPitch * 2.4f - lift * .06f) +
                        entry * 1.6f;
        const Mat3 turn = fromColumns(side * -1.f, above, ahead) *
                          Mat3::rotationY(.25f * std::sin(t * .9f) + holdYaw * 3 + (1 - rise) * 1.2f) *
                          Mat3::rotationX(.08f * std::sin(t * 1.7f) - holdPitch * 2.5f + lift * .15f) *
                          Mat3::rotationZ(-lean * .22f + strideX * 4);
        drawStatic(loot || figure ? heistModel(f, name, eye) : models->get(cityFolder(f) + name + ".glb"),
                   compose(at, turn, {size, size, size}), lit);
        // The fist follows less than the load and clenches a touch as it settles.
        drawFist(f, {(holdYaw * .8f - strideX * .7f) * 1.4f, -(run * 1.4f + holdPitch * .8f - breathe * .4f + strideY * .6f) * 1.4f, 0},
                 rise, holdYaw * 2.2f - lean * .12f);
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
    WeaponFit gun = weaponFit(w, healer);
    if (const auto &v = viewFits[size_t(&weaponFit(w, healer) - guns)])
    {
        gun.hip = v->hip;
        gun.toe = v->toe;
        gun.cant = v->cant;
    }
    if (drawFirstPerson(f, gun, healer))
    {
        return;
    }
    const auto *model = models->get(gun.path);
    if (!model)
    {
        return;
    }
    // Procedural motion: footsteps, idle sway, recoil, reload and switch dips.
    // The footsteps keep a real cadence, about 1.7 a second walking and 2.8
    // running; one cycle of bob is two steps. They fade in and out with the
    // speed instead of snapping, and stop in the air.
    const float speed = me.motor.grounded ? me.motor.velocity.flat().length() / tuning::runSpeed : 0;
    const float gaitTarget = std::min(speed, 1.4f);
    viewStride = f.instantExposure ? gaitTarget : std::lerp(viewStride, gaitTarget, 1 - std::exp(-f.dt * 7));
    if (speed > .03f)
    {
        bob = std::fmod(bob + f.dt * kPi * (1.35f + 1.45f * gaitTarget), 2 * kPi);
    }
    sway += f.dt;
    recoil = std::max(0.f, recoil - f.dt * 6);
    lower = f.instantExposure ? 0.f : std::max(0.f, lower - f.dt * 4);
    // Stay lowered while the new weapon is still being raised (Arsenal swaps).
    if (!f.instantExposure)
    {
        lower = std::max(lower, std::min(1.f, arsenal.switching * 4));
    }
    const auto smooth = [](float from, float to, float t) {
        float x = std::clamp((t-from)/(to-from),0.f,1.f);
        return x*x*(3-2*x);
    };
    float progress = arsenal.reloading > 0 && !healer ? std::clamp(1-arsenal.reloading/spec(w).reloadTime,0.f,1.f) : 0.f;
    float reload = smooth(0, .27f, progress) * (1-smooth(.71f, 1, progress));
    const float elapsed = std::max(0.f, spec(w).fireInterval - arsenal.cooldown);
    const float shot = !healer && arsenal.cooldown > 0 && arsenal.switching <= 0 && !f.reducedMotion
                        ? std::sin(kPi*std::min(1.f, elapsed/.076f)) : 0.f;
    const float t = elapsed/spec(w).fireInterval;
    const float cycle = !healer && arsenal.reloading<=0 && !f.reducedMotion ?
                         smooth(.25f,.51f,t)*(1-smooth(.55f,.81f,t)) : 0.f;
    const float bolt = w == Weapon::Sniper ? cycle : 0.f;
    const float pump = w == Weapon::Shotgun ? cycle : 0.f;
    const float remove = smooth(.23f,.47f,progress)*(1-smooth(.52f,.73f,progress));
    const float rack = smooth(.73f,.82f,progress)*(1-smooth(.82f,.91f,progress));
    Mechanism action;
    action.weapon = w;
    action.cycle = std::max(shot, rack);
    action.rack = rack;
    if (w == Weapon::Sniper || w == Weapon::Shotgun)
    {
        action.cycle = std::max(rack,cycle);
        action.rack = std::max(rack, smooth(.18f,.31f,t)*(1-smooth(.74f,.86f,t)));
    }
    action.reload = remove;
    action.magazine = (w == Weapon::Machine ? Vec3{.095f,-.21f,-.06f}
                         : w == Weapon::Pistol ? Vec3{.015f,-.18f,-.045f} : Vec3{.044f,-.245f,-.034f}) * remove;
    action.vent = healer && me.beam >= 0 && !f.reducedMotion ? f.time*14 : 0;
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
    if (me.task!=Task::None) shownTask=me.task;
    ease(viewWork, me.task != Task::None ? 1.f : 0.f, 10);
    ease(viewGear, me.gear != Gear::Weapon && me.gear != Gear::Beam ? 1.f : 0.f, 14);
    const float sprintK = viewSprint * (1 - aimK), workK = viewWork, gearK = viewGear * (1 - workK);
    // The view models face +Z with -X to the right, in camera space (right, up, ahead).
    const float s0 = gun.scale * kViewGun;
    // Aimed, the sight comes in to the eye at the depth the hip already
    // holds it: the weapon never backs away; the camera's zoom brings the
    // distance closer instead.
    const Vec3 aim{gun.sight.x * s0, -s0 * gun.sight.y, std::min(gun.sight.z, gun.hip.z)};
    Vec3 off = lerp(gun.hip, aim, aimK);
    // Each footfall drops the weapon and it rises over the stride; it swings
    // to the side of the planted foot once a cycle and rolls with it.
    const float bobAmount = f.reducedMotion ? 0.f : (1 - aimK * .85f) * viewStride;
    const float footfall = .5f - .5f * std::cos(2 * bob), swing = std::sin(bob);
    off.x += swing * .011f * bobAmount + std::sin(sway * .9f) * .002f*(1-aimK);
    off.y += -footfall * .013f * bobAmount + std::sin(sway * 1.3f) * .002f*(1-aimK);
    off.z -= footfall * .005f * bobAmount;
    off += Vec3{-.01f,.035f,.07f} * reload;
    off.y -= lower * .17f;
    off.z -= recoil * .053f + pump * .03f + blast * .09f;
    off += Vec3{.05f, -.12f, -.12f} * viewDash;
    off.y += blast * .045f;
    off += Vec3{-.05f, -.05f, -.03f} * bolt + Vec3{-.02f, .02f, 0} * pump;
    off += Vec3{-.01f, -.035f, .02f} * sprintK + Vec3{.02f, -.55f, -.1f} * workK + Vec3{.06f, -.31f, -.02f} * gearK;
    off.y -= footfall * .016f * sprintK * (f.reducedMotion ? 0.f : 1.f);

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
    float tilt = recoil * .08f + reload * .09f - footfall * .03f * bobAmount - lower * .4f - .25f * sprintK - .9f * workK - .25f * gearK +
                 .12f * pump + .1f * bolt + .34f * blast - .45f * viewDash;
    Vec3 fwd2 = fwd * std::cos(tilt) + upv * std::sin(tilt);
    Vec3 up2 = upv * std::cos(tilt) - fwd * std::sin(tilt);
    // Turned inwards and rolled while sprinting.
    const float yawIn = gun.toe * (1 - aimK) + .22f * sprintK + .2f * bolt + .1f * pump + .26f*reload + swing * .025f * bobAmount,
                roll = gun.cant * (1 - aimK) + swing * .04f * bobAmount + .42f * sprintK + .2f * gearK + .52f * bolt - .3f * pump + .08f * blast + .6f * viewDash
                       + .62f*reload;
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
    const float modelFov = kViewLens;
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
    if (workK < .88f && gearK < .97f)
    {
        // The lever thrown, the spent shell flies up out of the top of the
        // receiver and over to the right, tumbling, and falls away; the
        // chamber is empty until the lever closes again.
        if (w == Weapon::Shotgun && !healer)
        {
            if (pump > .55f && !shellOut)
            {
                shellOut = true;
                Casing c;
                c.at = anchor + basis * (Vec3{0, .072f, .05f} * s);
                // Slow for its size: this close to the eye a real
                // ejection would cross the screen in a frame or two.
                c.velocity = (right * .5f + upv * .22f) * kViewShrink;
                c.spin = (fwd * .3f + upv).normalized();
                // A size down: this close to the eye the real one fills a
                // quarter of the screen.
                c.size = .6f * s;
                c.basis = basis;
                casings.push_back(c);
            }
            else if (pump < .03f)
            {
                shellOut = false;
            }
            action.spent = shellOut;
            action.closed = true;
        }
        drawStatic(model, compose(anchor, basis, {s,s,s}), lit, &action,-1,healer ? f.terminal:Texture{});
        if (!casings.empty())
        {
            const auto *cartridge = models->get("art/equipment/Cartridge.glb");
            for (auto &c : casings)
            {
                c.age += f.dt;
                c.velocity.y -= 2.4f * kViewShrink * f.dt;
                c.at += c.velocity * f.dt;
                c.angle += 9.f * f.dt;
                // Rodrigues: the tumble about the spin axis.
                const Vec3 k = c.spin;
                const float co = std::cos(c.angle), si = std::sin(c.angle);
                auto turn = [&](Vec3 v) { return v * co + k.cross(v) * si + k * (k.dot(v) * (1 - co)); };
                const Mat3 tumble = fromColumns(turn(c.basis.column(0)), turn(c.basis.column(1)), turn(c.basis.column(2)));
                drawStatic(cartridge, compose(c.at, tumble, {c.size, c.size, c.size}), lit);
            }
            std::erase_if(casings, [](const Casing &c) { return c.age > .9f; });
        }
    }

    float hue = kTeamHues[me.skin % std::size(kTeamHues)], noHue = -1;
    SetShaderValue(lit, loc.teamHue, &hue, SHADER_UNIFORM_FLOAT);
    const Mat3 camera = fromColumns(-right, upv, fwd);
    auto point = [&](Vec3 local) { return eye + camera * (local*kViewShrink); };
    auto hand = [&](HandPose pose, Vec3 at, Mat3 axes, float scale=1.f) {
        const bool rightArm = pose==HandPose::Trigger || pose==HandPose::Point || pose==HandPose::Grip;
        const Vec3 elbow=point({rightArm ? -.325f:.325f,-.41f,.04f});
        drawHand(pose,at,axes,kViewShrink*scale,elbow);
    };
    if(workK < .88f && gearK < .97f)
    {
        const float pull = w == Weapon::Sniper ? action.rack : 0;
        Vec3 gripPoint = lerp(gun.grip, Vec3{-.038f,.061f,.081f-.084f*bolt}, pull);
        gripPoint += Vec3{0,-.055f,.054f}*pump;
        hand(HandPose::Trigger,anchor+basis*(gripPoint*s),basis*Mat3::rotationX(radians(gun.rake)-.85f*pump+.35f*pull));
        const float reach = smooth(.06f,.23f,progress)*(1-smooth(.74f,.97f,progress));
        if((gun.support.lengthSq() > .0001f || reach > .01f) && gearK < .16f)
        {
            Vec3 left = gun.support.lengthSq() > .0001f ? gun.support : Vec3{.19f,-.36f,.15f};
            Vec3 feed = gun.feed + action.magazine;
            if(w == Weapon::Rocket) feed = gun.feed + Vec3{.33f,0,.66f}*remove;
            Vec3 support = lerp(left,feed,reach);
            support.x += .048f*std::sin(reach*kPi);
            hand(HandPose::Support,anchor+basis*(support*s),basis*Mat3::rotationX(.09f-.24f*reach)*
                 Mat3::rotationZ(reach*.85f),1.03f);
        }
    }

    if (gearK > .02f && (shownGear == Gear::Grenade || shownGear == Gear::Gadget))
    {
        const auto &device=deviceFit(me.build,shownGear);
        const float rise = 1-gearK;
        const float drift = f.reducedMotion ? 0.f : std::sin(sway*2.15f);
        Vec3 at = point({.17f,-.125f-.265f*rise+.004f*drift,.38f});
        Mat3 hold = camera * Mat3::rotationZ(-.22f+.4f*rise) * Mat3::rotationY(-.74f) *
                    Mat3::rotationX(&device==&pad ? -.55f:.12f);
        const float size=device.handheld*kViewShrink;
        drawStatic(models->get(device.path),compose(at-hold*(device.centre*size),hold,{size,size,size}),lit);
        const bool round = &device==&pad || &device==&dome;
        hand(round?HandPose::Support:HandPose::Carry,at+camera*(
             Vec3{.006f,round?-.01f:.012f,-.01f}*kViewShrink),
             camera*Mat3::rotationZ(-.3f)*Mat3::rotationX(-.14f),1.13f);
    }

    if (workK>.02f)
    {
        const float rise=1-workK;
        const float phase=f.reducedMotion ? 0.f : float(me.taskTicks)*kTickDt;
        // Reviving, opening a vault or robbing a station: the right hand held
        // out like the one that lifts the barrels, but open, the palm towards
        // the work and pushing a little with each pulse; the energy flows
        // out of it in the squad's colour.
        const float beat = std::pow(std::max(0.f, std::sin(phase * (shownTask == Task::Revive ? 9.f : 6.f))), 3.f);
        const float drift = f.reducedMotion ? 0.f : std::sin(phase * 1.7f);
        const Vec3 palm{-.15f, -.12f - .3f * rise + .006f * drift, .52f + .022f * beat};
        // The palm turns to the work: the fallen figure on the floor, the
        // vault, or the box in the station; the fingers rise past it.
        Vec3 target = eye + fwd * 3.f - upv * 1.5f;
        const auto &s = *f.state;
        if (shownTask == Task::Revive && me.patient >= 0)
        {
            target = s.fighters[size_t(me.patient)].motor.position + Vec3{0, .6f, 0};
        }
        else if (shownTask == Task::Vault)
        {
            target = s.vault(*f.map, me.box).position + Vec3{0, 1.2f, 0};
        }
        else if (shownTask == Task::Station)
        {
            target = s.match.heist.loot[size_t(me.box)].position + Vec3{0, .5f, 0};
        }
        Vec3 facing = transpose(camera) * (target - eye);
        facing = facing.lengthSq() > 1e-4f ? facing.normalized() : Vec3{0, -.6f, .8f};
        // Never back towards the eye or far to the side.
        facing.z = std::max(facing.z, .35f);
        facing.x = std::clamp(facing.x, -.5f, .5f);
        facing = facing.normalized();
        const Vec3 rise2 = Vec3{.15f, 1, .25f + .1f * beat};
        const Vec3 fingers = (rise2 - facing * rise2.dot(facing)).normalized();
        const Mat3 open = camera * fromColumns(facing, fingers.cross(facing), fingers);
        // The open glove is a left one: mirrored, it is the right hand.
        const Mat3 mirrored = fromColumns(open.column(0) * -1.f, open.column(1), open.column(2));
        drawHand(HandPose::Open, point(palm), mirrored, kViewShrink * .82f, point({-.32f, -.45f, .06f}), 1.8f);
        const Color tone = skinColor(me.skin);
        BeginBlendMode(BLEND_ADDITIVE);
        const float t = f.reducedMotion ? 0.f : f.time;
        for (int k = 0; k < 10; k++)
        {
            const float age = std::fmod(t * .9f + float(k) * .1f, 1.f);
            const float a = float(k) * 2.4f + t * 1.3f;
            const Vec3 mote = point(palm + fingers * .05f + facing * (.02f + .24f * age) +
                                    Vec3{.03f * std::cos(a), .03f * std::sin(a), 0} * (1 + age));
            DrawSphereEx(rv(mote), .0035f * (1.2f - age), 4, 4, Fade(tone, .7f * (1 - age) * workK));
        }
        EndBlendMode();
    }
    SetShaderValue(lit, loc.teamHue, &noHue, SHADER_UNIFORM_FLOAT);
    const float solid = 0;
    SetShaderValue(lit, loc.ghost, &solid, SHADER_UNIFORM_FLOAT);
    rlEnableBackfaceCulling();
    rlSetMatrixProjection(previous);
}

Vec3 Renderer::sunDirection(const MapData &map)
{
    return sunOver(map);
}

namespace
{
// LASTBULLET_PROFILE: waits for the GPU after each stage and prints the
// average cost of every stage, CPU and GPU together, once per 600 frames.
extern "C" void *glfwGetProcAddress(const char *name);
// With LASTBULLET_BENCH=2, how long the graphics card takes over each of them,
// without waiting for it. Asking still slows the driver down a little.
struct CardClock
{
    static constexpr int kStages = 11, kFrames = 5;
    using Many = void (*)(int, unsigned *);
    using Stamp = void (*)(unsigned, unsigned);
    using Read = void (*)(unsigned, unsigned, uint64_t *);
    Stamp stamp = nullptr;
    Read read = nullptr;
    unsigned ids[kFrames][kStages + 1] = {};
    bool asked[kFrames][kStages + 1] = {};
    int order[kFrames][kStages + 1] = {}, count[kFrames] = {};
    int at = 0;
    void put(int stage)
    {
        rlDrawRenderBatchActive();
        stamp(ids[at][stage], 0x8E28); // GL_TIMESTAMP
        order[at][count[at]++] = stage;
    }
    void begin()
    {
        if (!stamp)
        {
            reinterpret_cast<Many>(glfwGetProcAddress("glGenQueries"))(kFrames * (kStages + 1), &ids[0][0]);
            stamp = reinterpret_cast<Stamp>(glfwGetProcAddress("glQueryCounter"));
            read = reinterpret_cast<Read>(glfwGetProcAddress("glGetQueryObjectui64v"));
        }
        at = (at + 1) % kFrames;
        uint64_t last = 0;
        for (int k = 0; k < count[at]; k++) // of five frames ago
        {
            uint64_t t = 0;
            read(ids[at][order[at][k]], 0x8866, &t); // GL_QUERY_RESULT
            if (k)
            {
                profile::now[size_t(profile::Card + order[at][k])].fetch_add(float(double(t - last) * 1e-6));
            }
            last = t;
        }
        count[at] = 0;
        put(kStages);
    }
};
struct StageClock
{
    CardClock card;
    bool on = std::getenv("LASTBULLET_PROFILE") != nullptr;
    void (*finish)() = nullptr;
    std::array<double, 12> total{};
    std::array<const char *, 12> names{};
    double last = 0;
    int frames = 0;
    void begin()
    {
        if (profile::card)
        {
            card.begin();
        }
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
        if (profile::card && i < size_t(CardClock::kStages))
        {
            card.put(int(i));
        }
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


namespace
{
// The end of a pass that is not the last. EndTextureMode goes back to the
// screen, and that waits until the frame before has left it: nothing more could
// be sent to the graphics card meanwhile.
void leaveTexture()
{
    rlDrawRenderBatchActive();
}
// A part of a map of shadows to another. Texture to texture where it can be:
// a blit unpacks the depths and takes several times longer.
void copyDepth(const Texture &from, const Texture &to, int x, int y, int tox, int toy, int w, int h)
{
    using Copy = void (*)(unsigned, unsigned, int, int, int, int, unsigned, unsigned, int, int, int, int, int, int, int);
    static const auto direct = reinterpret_cast<Copy>(glfwGetProcAddress("glCopyImageSubData"));
    rlDrawRenderBatchActive();
    if (direct)
    {
        constexpr unsigned kTexture2D = 0x0DE1;
        direct(from.id, kTexture2D, 0, x, y, 0, to.id, kTexture2D, 0, tox, toy, 0, w, h, 1);
        return;
    }
    static const std::array<unsigned, 2> ends{rlLoadFramebuffer(), rlLoadFramebuffer()};
    rlFramebufferAttach(ends[0], from.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferAttach(ends[1], to.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, ends[0]);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, ends[1]);
    rlBlitFramebuffer(x, y, x + w, y + h, tox, toy, tox + w, toy + h, 0x00000100); // GL_DEPTH_BUFFER_BIT
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, 0);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, 0);
}
} // namespace

void Renderer::shadowPass(const Frame &f)
{
    Vec3 sun = sunOver(*f.map);
    Vec3 mid = (f.map->bounds.min + f.map->bounds.max) * .5f;
    float span = std::max(f.map->bounds.max.x - f.map->bounds.min.x, f.map->bounds.max.z - f.map->bounds.min.z);
    Camera3D light{};
    const bool wide = f.map->arena == Arena::Alameda;
    light.position = rv(mid + sun * (wide ? 315 : 190));
    light.target = rv(mid);
    light.up = {0, 1, 0};
    light.fovy = span * (wide ? 1.42f : f.map->arena == Arena::Vertice ? 1.46f :
                         f.map->arena == Arena::Distrito ? 1.02f : f.map->arena == Arena::Haneul ? 1.3f : 1.15f);
    light.projection = CAMERA_ORTHOGRAPHIC;
    shadowBinding = 0;
    rlSetClipPlanes(1, wide ? 630 : 400);
    // What stands still keeps its shadows from one frame to the next. When
    // something starts or stops moving they are drawn again, but not at every
    // piece of a collapse, nor those of both maps in the same frame.
    constexpr double kPatience = .3;
    const double now = GetTime();
    stillMap = 0;
    bool busy = false;
    if (staticShadowMap != f.map || (stale[0] && now - bakedAt[0] > kPatience))
    {
        busy = true;
        stale[0] = false;
        bakedAt[0] = now;
        buildings.bake(0);
        furnishing->bake(0);
        RenderTexture still{staticShadowFbo, staticShadowColor, staticShadowDepth};
        BeginTextureMode(still);
        ClearBackground(WHITE);
        BeginMode3D(light);
        drawScene(f, depth, true, Layer::Static);
        EndMode3D();
        leaveTexture();
        staticShadowMap = f.map;
    }
    stageClock.mark(8, "still");
    std::optional<profile::Scope> watched;
    watched.emplace(profile::ShadowFar);
    // Copy the station's depth, then add what moves on top of it.
    // With a map of its own around the player, what moves far from there is
    // seen as well with a third of the frames: rather not the ones in which the
    // world has taken a step, that have enough to do.
    const bool stepped = f.state && std::exchange(shadowTick, long(f.state->tick)) != long(f.state->tick);
    const unsigned since = frameCount - farDrawn;
    if (busy || !byDay || !nearShadowFbo || since >= 5 || (since >= 3 && !stepped))
    {
        farDrawn = frameCount;
        copyDepth(staticShadowDepth, shadowDepth, 0, 0, 0, 0, shadowSize, shadowSize);
        RenderTexture target{shadowFbo, shadowColor, shadowDepth};
        BeginTextureMode(target);
        BeginMode3D(light);
        lightVP = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
        drawScene(f, depth, true, Layer::Dynamic);
        EndMode3D();
        leaveTexture();
    }
    SetShaderValueMatrix(lit, loc.lightVP, lightVP);
    stageClock.mark(9, "far");
    watched.reset();
    if (byDay)
    {
        // A second map around the player, with texels of three centimetres. It
        // moves by whole texels so as not to shimmer, and many at a time: what
        // stands still is kept, and only drawn where the map had not been yet.
        Matrix nearVP = lightVP;
        if (nearShadowFbo)
        {
            constexpr float kReach = 66;
            const Vec3 ahead = (vv(f.camera.target) - vv(f.camera.position)).flat().normalized();
            Vec3 centre = vv(f.camera.position) + ahead * (kReach * .62f);
            const Vec3 side = Vec3{0, 1, 0}.cross(sun).normalized(), rise = sun.cross(side);
            const float grain = 2 * kReach / float(shadowSize);
            constexpr int kStride = 64;
            const std::array<int, 2> at{int(std::floor(centre.dot(side) / (grain * kStride))), int(std::floor(centre.dot(rise) / (grain * kStride)))};
            const float u = float(at[0]) * grain * kStride, v = float(at[1]) * grain * kStride;
            // Along the sun it stays where it is, or what is kept would be of no use.
            centre = side * u + rise * v + sun * mid.dot(sun);
            light.position = rv(centre + sun * 190);
            light.target = rv(centre);
            light.fovy = 2 * kReach;
            stillMap = 1;
            const int du = (at[0] - nearAt[0]) * kStride, dv = (at[1] - nearAt[1]) * kStride;
            // Part of `kept`, in texels, with what stands still in it.
            auto still = [&](int x, int y, int w, int h) {
                BeginTextureMode({nearStillFbo[size_t(nearKept)], nearStillColor[size_t(nearKept)], nearStillDepth[size_t(nearKept)]});
                BeginMode3D(light);
                rlDrawRenderBatchActive();
                rlEnableScissorTest();
                rlScissor(x, y, w, h);
                ClearBackground(WHITE);
                aimCulling();
                const float left = u - kReach + float(x) * grain, low = v - kReach + float(y) * grain;
                frustum[0] = {side.x, side.y, side.z, -left};
                frustum[1] = {-side.x, -side.y, -side.z, left + float(w) * grain};
                frustum[2] = {rise.x, rise.y, rise.z, -low};
                frustum[3] = {-rise.x, -rise.y, -rise.z, low + float(h) * grain};
                culling = true;
                drawScene(f, depth, true, Layer::Static);
                culling = false;
                rlDrawRenderBatchActive();
                rlDisableScissorTest();
                EndMode3D();
                leaveTexture();
            };
            rlSetClipPlanes(1, 400);
            if (nearShadowMap != f.map || (stale[1] && !busy && now - bakedAt[1] > kPatience) || distance(nearEye, viewEye) > Props::kSlack ||
                std::max(std::abs(du), std::abs(dv)) > shadowSize * 3 / 4)
            {
                nearShadowMap = f.map;
                stale[1] = false;
                bakedAt[1] = now;
                nearEye = viewEye;
                buildings.bake(1);
                furnishing->bake(1);
                still(0, 0, shadowSize, shadowSize);
            }
            else if (du || dv)
            {
                const int w = shadowSize - std::abs(du), h = shadowSize - std::abs(dv);
                const int from = nearKept;
                nearKept = 1 - nearKept;
                copyDepth(nearStillDepth[size_t(from)], nearStillDepth[size_t(nearKept)], std::max(du, 0), std::max(dv, 0), std::max(-du, 0),
                     std::max(-dv, 0), w, h);
                if (du)
                {
                    still(du > 0 ? w : 0, 0, std::abs(du), shadowSize);
                }
                if (dv)
                {
                    still(std::max(-du, 0), dv > 0 ? h : 0, w, std::abs(dv));
                }
            }
            nearAt = at;
            stageClock.mark(10, "near still");
            copyDepth(nearStillDepth[size_t(nearKept)], nearShadowDepth, 0, 0, 0, 0, shadowSize, shadowSize);
            RenderTexture close{nearShadowFbo, nearShadowColor, nearShadowDepth};
            BeginTextureMode(close);
            BeginMode3D(light);
            nearVP = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
            aimCulling();
            culling = true;
            drawScene(f, depth, true, Layer::Dynamic);
            culling = false;
            EndMode3D();
            leaveTexture();
        }
        const float texels[2] = {1.f / float(shadowSize), 1.f / float(shadowSize)};
        for (Shader s : {lit, day})
        {
            SetShaderValueMatrix(s, uniformAt(s, "nearVP"), nearVP);
            SetShaderValueMatrix(s, uniformAt(s, "farVP"), lightVP);
            SetShaderValue(s, uniformAt(s, "shadowTexels"), texels, SHADER_UNIFORM_VEC2);
        }
        haneul->bind();
        for (auto [unit, map] : {std::pair{int(DayScene::NearShadowUnit), nearShadowFbo ? nearShadowDepth.id : shadowDepth.id},
                                 std::pair{int(DayScene::FarShadowUnit), shadowDepth.id}})
        {
            rlActiveTextureSlot(unit);
            rlEnableTexture(map);
        }
        rlActiveTextureSlot(0);
    }
    shadowBinding = shadowDepth.id;
}
void Renderer::setLights(const Frame &f, const Effects &effects)
{
    Vec3 eye = vv(f.camera.position);
    Vec3 sun = sunOver(*f.map);
    float sunColor[3] = {2.35f, 1.77f, 1.34f};
    float skyAmbient[3] = {.162f, .242f, .385f}, groundAmbient[3] = {.064f, .078f, .116f};
    float fogColor[3] = {.065f, .102f, .182f};
    float fogDensity = .0082f, emissive = 2.6f, cloudTop = 0; // 0: no clouds below
    if (f.map->arena == Arena::Vertice)
    {
        fogColor[0] = .184f;
        fogColor[1] = .093f;
        fogColor[2] = .132f;
        sunColor[0] = 3.46f;
        sunColor[1] = 2.18f;
        skyAmbient[2] = .445f;
    }
    else if (f.map->arena == Arena::Alameda)
    {
        std::copy_n(std::array{3.08f, 1.48f, .87f}.data(), 3, sunColor);
        std::copy_n(std::array{.191f, .237f, .436f}.data(), 3, skyAmbient);
        std::copy_n(std::array{.123f, .10f, .136f}.data(), 3, groundAmbient);
        std::copy_n(std::array{.253f, .148f, .245f}.data(), 3, fogColor);
        fogDensity = .00345f;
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
    else if (f.map->arena == Arena::Haneul)
    {
        // Late morning over the clouds, which throw a good part of it back up.
        std::copy_n(byDay ? DayScene::kSun : std::array{6.6f, 5.5f, 4.1f}.data(), 3, sunColor);
        std::copy_n(std::array{.36f, .47f, .66f}.data(), 3, skyAmbient);
        std::copy_n(std::array{.36f, .34f, .32f}.data(), 3, groundAmbient);
        std::copy_n(std::array{.62f, .76f, .93f}.data(), 3, fogColor);
        fogDensity = .0005f;
        cloudTop = -44;
    }
    if (f.map->arena == Arena::Proving)
    {
        // Broad daylight: nothing should hide in the dark here.
        std::copy_n(std::array{4.1f, 3.35f, 2.5f}.data(), 3, sunColor);
        std::copy_n(std::array{.36f, .45f, .62f}.data(), 3, skyAmbient);
        std::copy_n(std::array{.24f, .22f, .20f}.data(), 3, groundAmbient);
        std::copy_n(std::array{.62f, .72f, .84f}.data(), 3, fogColor);
        fogDensity = .0022f;
    }
    const int on = byDay;
    SetShaderValue(lit, uniformAt(lit, "byDay"), &on, SHADER_UNIFORM_INT);
    auto alsoByDay = [&](const char *name, const void *value, int kind, int count = 1) {
        if (byDay)
        {
            SetShaderValueV(day, uniformAt(day, name), value, kind, count);
        }
    };
    alsoByDay("viewPos", &eye, SHADER_UNIFORM_VEC3);
    alsoByDay("time", &f.time, SHADER_UNIFORM_FLOAT);
    alsoByDay("sunDir", &sun, SHADER_UNIFORM_VEC3);
    alsoByDay("sunColor", sunColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.viewPos, &eye, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.time, &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.sunDir, &sun, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.sunColor, sunColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.skyAmbient, skyAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.groundAmbient, groundAmbient, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogColor, fogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, loc.fogDensity, &fogDensity, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.cloudTop, &cloudTop, SHADER_UNIFORM_FLOAT);
    SetShaderValue(lit, loc.emissiveGain, &emissive, SHADER_UNIFORM_FLOAT);
    static const int debugMask = std::getenv("LASTBULLET_DEBUG") ? std::atoi(std::getenv("LASTBULLET_DEBUG")) : 0;
    SetShaderValue(lit, uniformAt(lit, "debugMask"), &debugMask, SHADER_UNIFORM_INT);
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
    alsoByDay("bodyCount", &bodies, SHADER_UNIFORM_INT);
    if (bodies)
    {
        alsoByDay("feet", feet.data(), SHADER_UNIFORM_VEC4, bodies);
        SetShaderValueV(lit, loc.feet, feet.data(), SHADER_UNIFORM_VEC4, bodies);
    }

    std::vector<Vector4> pos, color, dir;
    pos.reserve(gl::kMaxLights);
    color.reserve(gl::kMaxLights);
    dir.reserve(gl::kMaxLights);
    for (size_t i = 0; i < f.map->lights.size(); i++)
    {
        const auto &l = f.map->lights[i];
        if ((l.panel >= 0 && !city->integrity(l.panel)) || (f.physics && f.physics->dark(int(i))))
        {
            continue;
        }
        // The original warm fittings and cool overhead fill lights keep
        // their colours. Restrict their reach so each sector has a distinct pool.
        bool cool = l.color.z > l.color.x;
        pos.push_back({l.position.x, l.position.y, l.position.z, cool ? 19.f : 22.f});
        Vec3 c = (l.color * l.color) * (cool ? 11.6f : 20.5f);
        color.push_back({c.x, c.y, c.z, 0});
        dir.push_back({l.direction.x, l.direction.y, l.direction.z, std::cos(radians(58))});
    }
    for (size_t i = 0; i < f.map->transits.size(); i++)
    {
        const auto &t = f.map->transits[i];
        if (f.physics && f.physics->severed(int(i)))
        {
            continue;
        }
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
    if (byDay)
    {
        if (f.physics && f.physics->structure())
        {
            if (fixedMap != f.map)
            {
                fixedMap = f.map;
                fixtures = haneul->fixtures(*f.map, *f.physics->structure());
            }
            for (const auto &l : fixtures)
            {
                if (f.physics->structure()->state(l.chunk) == Structure::Standing)
                {
                    pos.push_back({l.at.x, l.at.y, l.at.z, l.range});
                    color.push_back({l.colour.x, l.colour.y, l.colour.z, 0});
                    dir.push_back({0, -1, 0, .02f});
                }
            }
        }
        std::vector<Props::Lamp> hung;
        furnishing->lamps(hung);
        for (const auto &l : hung)
        {
            pos.push_back({l.at.x, l.at.y, l.at.z, l.range});
            color.push_back({l.colour.x, l.colour.y, l.colour.z, 0});
            dir.push_back({l.toward.x, l.toward.y, l.toward.z, l.cone});
        }
    }
    // Big arenas have more fittings than the shader takes: keep the nearest
    // and leave room for what happens in the match.
    if (const size_t fixed = byDay ? 116 : 38; pos.size() > fixed)
    {
        std::vector<size_t> order(pos.size());
        std::iota(order.begin(), order.end(), size_t(0));
        auto reach = [&](size_t i) { return (Vec3{pos[i].x, pos[i].y, pos[i].z} - eye).length() - pos[i].w; };
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return reach(a) < reach(b); });
        // The last ones fade in, so that none is seen to go on.
        const float last = std::max(reach(order[fixed]), 1.f);
        for (size_t i : order)
        {
            const float dim = std::clamp((last - reach(i)) / (last * .22f), 0.f, 1.f);
            color[i] = {color[i].x * dim, color[i].y * dim, color[i].z * dim, 0};
        }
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
    const size_t room = size_t(byDay ? gl::kMostLights : gl::kMaxLights);
    for (const auto &l : dynamic)
    {
        if (pos.size() >= room)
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
            if (pos.size() >= room)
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
    if (pos.size() > size_t(gl::kMaxLights))
    {
        // The pilots and their weapons see only the first ones: let those be the nearest,
        // and what happens in the match.
        std::vector<size_t> order(pos.size());
        std::iota(order.begin(), order.end(), size_t(0));
        auto reach = [&](size_t i) { return (Vec3{pos[i].x, pos[i].y, pos[i].z} - eye).length() - pos[i].w; };
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return reach(a) < reach(b); });
        for (auto *list : {&pos, &color, &dir})
        {
            std::vector<Vector4> sorted;
            for (size_t i : order)
            {
                sorted.push_back((*list)[i]);
            }
            *list = std::move(sorted);
        }
    }
    pos.resize(std::min(pos.size(), room));
    spreadLights(pos);
    if (byDay)
    {
        std::vector<Vector4> table(size_t(gl::kMostLights) * 3);
        for (size_t i = 0; i < pos.size(); i++)
        {
            table[i * 3] = pos[i];
            table[i * 3 + 1] = color[i];
            table[i * 3 + 2] = dir[i];
        }
        if (!lampTable)
        {
            lampTable = rlLoadTexture(table.data(), 3, gl::kMostLights, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1);
            rlTextureParameters(lampTable, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_NEAREST);
            rlTextureParameters(lampTable, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_NEAREST);
        }
        else
        {
            rlUpdateTexture(lampTable, 0, 0, 3, gl::kMostLights, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, table.data());
        }
        constexpr int unit = 15;
        rlActiveTextureSlot(unit);
        rlEnableTexture(lampTable);
        rlActiveTextureSlot(0);
        SetShaderValue(day, uniformAt(day, "lampTable"), &unit, SHADER_UNIFORM_INT);
    }
    int count = int(std::min(pos.size(), size_t(gl::kMaxLights)));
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
            skyLoc[i] = uniformAt(skyShader, names[i]);
        }
    }
    SetShaderValue(skyShader, skyLoc[0], &fwd, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[1], &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[2], &upv, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader, skyLoc[3], &f.time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader, skyLoc[4], &sunOver(*f.map), SHADER_UNIFORM_VEC3);
    int arena = int(f.map->arena);
    SetShaderValue(skyShader, skyLoc[9], &arena, SHADER_UNIFORM_INT);
    if (byDay)
    {
        for (auto [name, value] : {std::pair{"forwardDir", &fwd}, std::pair{"side", &right}, std::pair{"vertical", &upv}, std::pair{"viewPos", &eye}})
        {
            SetShaderValue(daySky, uniformAt(daySky, name), value, SHADER_UNIFORM_VEC3);
        }
        SetShaderValue(daySky, uniformAt(daySky, "sunDir"), &sunOver(*f.map), SHADER_UNIFORM_VEC3);
        SetShaderValue(daySky, uniformAt(daySky, "sunColor"), DayScene::kSun, SHADER_UNIFORM_VEC3);
        BeginShaderMode(daySky);
    }
    else
    {
        BeginShaderMode(skyShader);
        SetShaderValueTexture(skyShader, skyLoc[5], earth);
        SetShaderValueTexture(skyShader, skyLoc[6], night);
        SetShaderValueTexture(skyShader, skyLoc[7], clouds);
        SetShaderValueTexture(skyShader, skyLoc[8], moon);
    }
    float reach = kFar * .995f;
    auto corner = [&](float u, float v) {
        Vec3 p = eye + (fwd + right * (2 * u - 1) - upv * (2 * v - 1)) * reach;
        rlTexCoord2f(u, v);
        rlVertex3f(p.x, p.y, p.z);
    };
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    rlSetTexture(byDay ? haneul->sky().id : f.map->arena == Arena::Alameda ? alamedaSky.id : nebula.id);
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
    SetShaderValue(ssao, uniformAt(ssao, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, uniformAt(ssao, "clip"), clip, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, uniformAt(ssao, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssao, uniformAt(ssao, "radius"), &radius, SHADER_UNIFORM_FLOAT);
    int shafts = 0, atmosphere = quality >= 2 ? 1 : 0, daylight = byDay;
    SetShaderValue(ssao, uniformAt(ssao, "byDay"), &daylight, SHADER_UNIFORM_INT);
    SetShaderValue(ssao, uniformAt(ssao, "atmosphere"), &atmosphere, SHADER_UNIFORM_INT);
    if (atmosphere)
    {
        auto vec = [&](const char *name, Vec3 v) {
            SetShaderValue(ssao, uniformAt(ssao, name), &v, SHADER_UNIFORM_VEC3);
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
        SetShaderValue(ssr, uniformAt(ssr, "upInView"), &upInView, SHADER_UNIFORM_VEC3);
        SetShaderValue(ssr, uniformAt(ssr, "tanHalf"), tanHalf, SHADER_UNIFORM_VEC2);
        SetShaderValue(ssr, uniformAt(ssr, "clip"), clip, SHADER_UNIFORM_VEC2);
        // Use the first bloom target as scratch space until postProcess.
        // A tent resolve removes isolated subpixel hits on the deck.
        const auto &scratch = bloom.front();
        BeginTextureMode(scratch);
        BeginShaderMode(ssr);
        SetShaderValueTexture(ssr, uniformAt(ssr, "depthMap"), hdr.depth);
        blit(hdr.texture, scratch.texture.width, scratch.texture.height);
        EndShaderMode();
        leaveTexture();

        float step[2] = {1.33f / scratch.texture.width, 1.33f / scratch.texture.height};
        SetShaderValue(up, uniformAt(up, "texel"), step, SHADER_UNIFORM_VEC2);
        BeginTextureMode(reflected);
        BeginShaderMode(up);
        blit(scratch.texture, reflected.texture.width, reflected.texture.height);
        EndShaderMode();
        leaveTexture();
        vec("sunDir", sunOver(*f.map));
        SetShaderValueMatrix(ssao, uniformAt(ssao, "lightVP"), lightVP);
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
            SetShaderValueV(ssao, uniformAt(ssao, "shafts"), sources.data(), SHADER_UNIFORM_VEC4, shafts);
        }
    }
    SetShaderValue(ssao, uniformAt(ssao, "shaftCount"), &shafts, SHADER_UNIFORM_INT);
    BeginTextureMode(ao);
    ClearBackground(WHITE);
    BeginShaderMode(ssao);
    SetShaderValueTexture(ssao, uniformAt(ssao, "occluders"), shadowDepth);
    blit(hdr.depth, ao.texture.width, ao.texture.height);
    EndShaderMode();
    leaveTexture();

    float aoTexel[2] = {1.f / float(ao.texture.width), 1.f / float(ao.texture.height)};
    SetShaderValue(ssaoBlur, uniformAt(ssaoBlur, "texel"), aoTexel, SHADER_UNIFORM_VEC2);
    SetShaderValue(ssaoBlur, uniformAt(ssaoBlur, "clip"), clip, SHADER_UNIFORM_VEC2);
    BeginTextureMode(aoBlurred);
    ClearBackground(WHITE);
    BeginShaderMode(ssaoBlur);
    SetShaderValueTexture(ssaoBlur, uniformAt(ssaoBlur, "depthMap"), hdr.depth);
    blit(ao.texture, aoBlurred.texture.width, aoBlurred.texture.height);
    EndShaderMode();
    leaveTexture();
}

void Renderer::adaptExposure(const Frame &f)
{
    // About a second to adapt, like the eye going from a corridor to the open.
    float rate = f.instantExposure ? 1.f : 1 - std::exp(-std::max(0.f, f.dt) * 1.4f);
    SetShaderValue(luminance, uniformAt(luminance, "rate"), &rate, SHADER_UNIFORM_FLOAT);
    BeginTextureMode(lum);
    BeginBlendMode(BLEND_ALPHA);
    BeginShaderMode(luminance);
    blit(hdr.texture, 1, 1);
    EndShaderMode();
    EndBlendMode();
    leaveTexture();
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
        SetShaderValue(down, uniformAt(down, "texel"), texel, SHADER_UNIFORM_VEC2);
        SetShaderValue(down, uniformAt(down, "threshold"), &threshold, SHADER_UNIFORM_FLOAT);
        BeginTextureMode(bloom[i]);
        ClearBackground(BLACK);
        BeginShaderMode(down);
        blit(source, bloom[i].texture.width, bloom[i].texture.height);
        EndShaderMode();
        leaveTexture();
        source = bloom[i].texture;
    }
    for (size_t i = bloom.size(); i-- > 1;)
    {
        Texture small = bloom[i].texture;
        float texel[2] = {1.f / float(small.width), 1.f / float(small.height)};
        SetShaderValue(up, uniformAt(up, "texel"), texel, SHADER_UNIFORM_VEC2);
        BeginTextureMode(bloom[i - 1]);
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(up);
        blit(small, bloom[i - 1].texture.width, bloom[i - 1].texture.height);
        EndShaderMode();
        EndBlendMode();
        leaveTexture();
    }
    float texel[2] = {1.f / float(width), 1.f / float(height)};
    float exposure = byDay ? 1.02f : 1.15f, strength = byDay ? .055f : .08f;
    SetShaderValue(composite, uniformAt(composite, "texel"), texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(composite, uniformAt(composite, "exposure"), &exposure, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, uniformAt(composite, "bloomStrength"), &strength, SHADER_UNIFORM_FLOAT);
    float damage = f.damage * (f.reducedMotion ? .28f : 1.f);
    SetShaderValue(composite, uniformAt(composite, "damage"), &damage, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, uniformAt(composite, "time"), &f.time, SHADER_UNIFORM_FLOAT);
    static const bool aoDebug = std::getenv("LASTBULLET_AO") != nullptr;
    float aoStrength = aoDebug ? -1.f : quality == 0 ? 0.f : 1.f, adaptKey = kAdaptKey;
    SetShaderValue(composite, uniformAt(composite, "aoStrength"), &aoStrength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(composite, uniformAt(composite, "adaptKey"), &adaptKey, SHADER_UNIFORM_FLOAT);
    const int onHaneul = byDay;
    SetShaderValue(composite, uniformAt(composite, "byDay"), &onHaneul, SHADER_UNIFORM_INT);
    int reflectDeck = reflected.id != 0;
    SetShaderValue(composite, uniformAt(composite, "reflectDeck"), &reflectDeck, SHADER_UNIFORM_INT);
    EndTextureMode(); // from here on, the screen
    BeginShaderMode(composite);
    if (reflectDeck)
    {
        SetShaderValueTexture(composite, uniformAt(composite, "radiance"), reflected.texture);
    }
    SetShaderValueTexture(composite, uniformAt(composite, "aoMap"), aoBlurred.texture);
    SetShaderValueTexture(composite, uniformAt(composite, "lumMap"), lum.texture);
    if (!bloom.empty())
    {
        SetShaderValueTexture(composite, uniformAt(composite, "bloomMap"), bloom[0].texture);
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

void Renderer::render(const Frame &f, Effects &effects)
{
    stageClock.begin();
    frameCount++;
    resize();
    viewEye = vv(f.camera.position);
    viewZoom = 1 / std::tan(radians(f.camera.fovy) * .5f);
    pads.clear();
    ferry = Ferry::at(f.reducedMotion ? 0.f : f.time);
    if (f.map->arena != Arena::Landing)
    {
        // There is no ferry over the demolition yard.
        ferry.centre += Vec3{-50, f.map->arena == Arena::Proving ? -4000.f : 14.f, 46};
    }
    lastSpin = f.reducedMotion ? 0.f : f.time;
    if (f.map->arena == Arena::Alameda && !alamedaSky.id)
    {
        alamedaSky = textures->get("../art/alameda/Sky.png", {});
        if (!alamedaSky.id)
        {
            throw std::runtime_error("Falta art/alameda/Sky.png");
        }
    }
    {
        const profile::Scope watched(profile::RuinsUpdate);
        buildings.update(*f.map, f.physics, effects, f.dt, f.alpha);
    }
    byDay = false;
    if (f.map->arena == Arena::Haneul && f.physics && f.physics->structure())
    {
        haneul->open();
        if (haneul->follow(*f.map, f.physics, sunOver(*f.map)))
        {
            for (Shader s : {lit, day, daySky})
            {
                haneul->describe(s);
            }
        }
        byDay = haneul->ready();
        const profile::Scope watched(profile::Follow);
        furnishing->follow(*f.map, f.physics->structure(), &effects, f.alpha);
    }
    int cut = 0;
    for (size_t i = 0; f.physics && i < f.map->transits.size(); i++)
    {
        cut += f.physics->severed(int(i));
    }
    if (buildings.takeChange() || std::exchange(cutCables, cut) != cut)
    {
        stale = {true, true};
    }
    if (heistArena(f.map->arena))
    {
        city->sync(*f.map, f.state ? f.state->panels : std::vector<uint8_t>(f.map->panels.size(), panel::integrity),
                   f.state ? f.state->sunk : std::vector<float>(f.map->loose.size()), f.physics, f.dt);
        int dust = 0;
        for (const auto &w : city->takeWrecks())
        {
            if (++dust <= 26)
            {
                effects.collapse(w.centre, w.basis, w.half, w.floor, w.furnishing);
            }
        }
        if (city->takeChange())
        {
            stale = {true, true};
        }
    }
    placeCore(f);
    placeObjectives(f);
    updateFallen(f);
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
    auto prepare = [&] {
        effects.prepare(f.camera, pads, *f.map, f.time, quality, ferry, coreGlow, beacons, auras, f.screen, f.physics);
    };
    // The pads of the pickups are only known once these are drawn; Heist has none.
    const bool ahead = f.state && f.state->match.mode == GameMode::Heist;
    if (ahead)
    {
        prepare();
    }
    if (f.state)
    {
        const profile::Scope watched(profile::Pose);
        poseActors(f);
        dynamics->setPanels(f.state->panels, f.state->sunk);
        if (f.physics && f.physics->structure() && f.state->match.mode != GameMode::Heist)
        {
            dynamics->follow(*f.physics->structure());
        }
    }
    stageClock.mark(0, "pose");
    {
        const profile::Scope watched(profile::Shadows);
        shadowPass(f);
    }
    stageClock.mark(1, "shadows");
    {
        const profile::Scope watched(profile::Lights);
        setLights(f, effects);
    }

    const RenderTexture scene{samples ? samples : hdr.id, hdr.texture, hdr.depth};
    BeginTextureMode(scene);
    ClearBackground(BLACK);
    rlSetClipPlanes(kNear, kFar);
    BeginMode3D(f.camera);
    aimCulling();
    // Opaque fragments carry the deck's reflectivity in the HDR alpha channel.
    // Cutouts already use discard. Restore blending before the particle pass.
    rlDisableColorBlend();
    culling = true;
    {
        const profile::Scope watched(profile::Scene);
        drawScene(f, lit, false);
    }
    culling = false;
    stageClock.mark(3, "scene");
    drawSky(f);
    stageClock.mark(2, "sky");
    rlEnableColorBlend();
    if (buildings.ready() && !f.map->building.slabs.empty())
    {
        // Glass, over everything solid. The alpha underneath stays: it says
        // how reflective the floor is.
        rlDrawRenderBatchActive();
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO, RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD);
        rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
        rlDisableBackfaceCulling();
        culling = true;
        drawRuins(lit, false, Layer::All, true);
        culling = false;
        rlEnableBackfaceCulling();
        rlSetBlendMode(RL_BLEND_ALPHA);
    }
    if (f.colliders)
    {
        drawColliders(f);
    }
    if (f.state)
    {
        drawMates(f);
    }
    const profile::Scope watched(profile::EffectsPass);
    if (!ahead)
    {
        prepare();
    }
    effects.draw(sprite, f.time);
    stageClock.mark(4, "effects");
    if (f.state)
    {
        drawViewModel(f);
    }
    EndMode3D();
    leaveTexture();
    if (samples)
    {
        const auto &gl = *gl33::functions();
        gl.bindFramebuffer(gl33::ReadFramebuffer, samples);
        gl.bindFramebuffer(gl33::DrawFramebuffer, hdr.id);
        gl.blitFramebuffer(0, 0, width, height, 0, 0, width, height, gl33::ColorBit | gl33::DepthBit, gl33::Nearest);
    }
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
