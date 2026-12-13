#pragma once
// Scene renderer: shadowed HDR forward shading of the original arena, the
// animated soldiers, first person weapons, pickups and rockets, followed by
// bloom and a tone mapping / anti-aliasing composite.
#include "client/assets.hpp"
#include "client/effects.hpp"
#include "sim/world.hpp"
#include <array>
#include <filesystem>
#include <memory>

namespace lb::gfx
{
struct Frame
{
    const WorldState *state = nullptr; // null: menu backdrop
    const MapData *map = nullptr;
    const PhysicsWorld *physics = nullptr;
    int local = -1;
    Camera3D camera{};
    float time = 0, dt = 0;
    float damage = 0;             // 0..1 red vignette
    bool viewModel = true;        // draw the local weapon
    bool scoped = false;          // sniper scope hides the weapon
    bool colliders = false;       // debug: draw the Bullet boxes
    bool instantExposure = false; // scripted captures: no eye adaptation delay
};

class Renderer
{
  public:
    explicit Renderer(const std::filesystem::path &assets);
    ~Renderer();
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    // Renders the 3D scene and composites it to the current framebuffer.
    void render(const Frame &frame, Effects &effects);
    // Local weapon feedback.
    void kick(float amount)
    {
        recoil = std::min(1.f, recoil + amount);
    }
    void setQuality(int quality); // 0 low, 1 medium, 2 high
    Shader spriteShader() const
    {
        return sprite;
    }
    // Adapted average scene luminance (debug / calibration).
    float sceneLuminance() const;

  private:
    // The soldier clips: run, idle and jump with each weapon pose, and death.
    enum Clip
    {
        RifleRun,
        RifleIdle,
        RifleJump,
        RocketRun,
        RocketIdle,
        RocketJump,
        Death,
        kClipCount
    };
    using Pose = std::unique_ptr<VertexAnimation::Instance, void (*)(VertexAnimation::Instance *)>;
    struct Actor
    {
        std::array<Pose, kClipCount> poses{Pose{nullptr, nullptr}, Pose{nullptr, nullptr}, Pose{nullptr, nullptr},
                                           Pose{nullptr, nullptr}, Pose{nullptr, nullptr}, Pose{nullptr, nullptr},
                                           Pose{nullptr, nullptr}};
        int clip = RifleIdle;
        float runPhase = 0, idlePhase = 0, deathTime = -1, yaw = 0;
        bool wasAlive = false;
    };

    std::filesystem::path root;
    Shader lit{}, depth{}, sprite{}, skyShader{}, down{}, up{}, composite{}, ssao{}, ssaoBlur{}, luminance{};
    std::unique_ptr<TextureCache> textures;
    std::unique_ptr<MaterialCatalog> catalog;
    std::unique_ptr<ModelLibrary> models;
    std::array<std::unique_ptr<VertexAnimation>, kClipCount> clips;
    std::array<Actor, kMaxPlayers> actors;
    Texture nebula{};
    unsigned shadowFbo = 0;
    Texture shadowColor{}, shadowDepth{};
    int shadowSize = 2048;
    RenderTexture hdr{};
    std::vector<RenderTexture> bloom;
    RenderTexture ao{}, aoBlurred{}; // half resolution ambient occlusion
    RenderTexture lum{};             // 1x1 adapted luminance
    int quality = 2, width = 0, height = 0;
    Matrix lightVP{};
    unsigned shadowBinding = 0;
    float recoil = 0, bob = 0, sway = 0, lower = 0;
    Vec3 lastForward; // view model inertia follows the look direction
    float lagYaw = 0, lagPitch = 0;
    Weapon shownWeapon = Weapon::Pistol;
    struct Loc
    {
        int viewPos, sunDir, sunColor, skyAmbient, groundAmbient, fogColor, fogDensity, emissiveGain, shadowTexel,
            lightCount, lightPos, lightColor, lightDir, tint, lightVP, teamHue, rim;
    } loc{};

    void resize();
    void drawStatic(const StaticModel *m, const Matrix &transform, Shader shader);
    void drawSkinned(const VertexAnimation &clip, const VertexAnimation::Instance &inst, const Matrix &transform,
                     Shader shader);
    void drawScene(const Frame &f, Shader shader, bool shadowPass);
    void drawActors(const Frame &f, Shader shader, bool shadowPass);
    void drawPickups(const Frame &f, Shader shader);
    void drawProjectiles(const Frame &f, Shader shader);
    void drawViewModel(const Frame &f);
    void poseActors(const Frame &f);
    void shadowPass(const Frame &f);
    void setLights(const Frame &f, const Effects &effects);
    void drawSky(const Frame &f);
    void occlusion(const Frame &f);
    void adaptExposure(const Frame &f);
    void postProcess(const Frame &f);
    const StaticModel *weaponModel(Weapon w);
};
} // namespace lb::gfx
