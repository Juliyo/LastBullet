#pragma once
// Scene renderer: shadowed HDR forward shading of the original arena, the
// animated soldiers, first person weapons, pickups and rockets, followed by
// bloom and a tone mapping / anti-aliasing composite.
#include "client/assets.hpp"
#include "client/city.hpp"
#include "client/daylight.hpp"
#include "client/props.hpp"
#include "client/effects.hpp"
#include "client/equipment.hpp"
#include "client/motion.hpp"
#include "client/outfit.hpp"
#include "client/ruins.hpp"
#include "client/viewmodel.hpp"
#include "runtime/graphics/model_batch.hpp"
#include "sim/ragdoll.hpp"
#include "sim/world.hpp"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>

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
    float alpha = 1;       // position between the last two ticks, for the ragdolls
    float aimBlend = 0;    // eased local zoom
    float damage = 0;      // 0..1 red vignette
    bool viewModel = true; // draw the local weapon
    bool scoped = false;   // sniper scope hides the weapon
    bool reducedMotion = false;
    bool colliders = false;       // debug: draw the Bullet boxes
    bool instantExposure = false; // scripted captures: no eye adaptation delay
    Texture screen{};             // what the giant screens of the stands show
    Texture terminal{};           // the local action or medical instrument

    std::span<const ModelBatch> modelBatches{};
};

inline const char* cityFolder(const Frame& frame)
{
    return frame.map->arena == Arena::Alameda
        ? "art/alameda/"
        : "art/distrito/";
}

// The colour of each squad, as a hue.
inline constexpr float kTeamHues[8] = {.64f, .075f, .14f, .33f, 0, .8f, .5f, .92f};
// The first person is drawn this small, close to the eye.
inline constexpr float kViewShrink = .425f;

// Where the pilot of the main menu stands in each arena.
inline Vec3 heroStand(Arena arena)
{
    return arena == Arena::Alameda   ? Vec3{17.f, 16.01f, 103.f}
           : arena == Arena::Distrito ? Vec3{5.6f, 16.01f, 44.2f}
           : arena == Arena::Haneul  ? Vec3{-129.5f, .01f, -22.2f}
           : arena == Arena::Vertice ? Vec3{-1.2f, 32.01f, 2.4f}
                                     : Vec3{48.7f, 3.67f, -20.1f};
}

// A pilot's suit colour, lightened for glows and particles.
Color skinColor(int skin);

class Renderer
{
  public:
    explicit Renderer(const std::filesystem::path &assets);
    ~Renderer();
    Ruins &ruins()
    {
        return buildings;
    }
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    // Renders the 3D scene and composites it to the current framebuffer.
    void render(const Frame &frame, Effects &effects);
    void tickRagdolls();
    void fall(int slot, Vec3 velocity);
    void blast(Vec3 point);
    Vec3 followBody(int slot, Vec3 fallback) const;
    void resetMatch();
    // Local weapon feedback.
    void kick(float amount, Weapon weapon = Weapon::Pistol)
    {
        viewModel.shot(weapon);
        ejected += amount > 0;
        recoil = std::clamp(recoil + amount, 0.f, 1.f);
    }
    // Where the end of the local barrel is on screen, from the eye; none in
    // third person or with weapons that do not say.
    std::optional<Vec3> muzzle() const
    {
        return gunMuzzle;
    }
    // What the weapon in hand has sounded like since the last time it was asked.
    std::vector<Foley> foley()
    {
        return std::exchange(viewModel.heard, {});
    }
    // Whether its reload is heard piece by piece, and not as a single sound.
    bool hasFoley(Weapon weapon)
    {
        return movesOf(int(weapon)) != nullptr;
    }
    // Turns the weapon over to look at it; anything else puts an end to it.
    void inspect()
    {
        viewModel.inspect();
    }
    void setQuality(int quality); // 0 low, 1 medium, 2 high, 3 ultra
    // Lines of the 3D scene, 0 for the display's own; the width follows its shape.
    void setResolution(int lines)
    {
        resolution = lines;
    }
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
        float runPhase = 0, idlePhase = 0, deathTime = -1;
        bool wasAlive = false, fitted = false;
        rig::Pose rig{};
        rig::Pose fallen[2]{}; // body at the last two ticks
        PilotMotion motion;
        BodyMotion body;        // the clothes' skeleton
        LocalPose locals{};
        int health = 0;
        bool armed = false;
        float owed = 0; // time its clothes have not moved yet: far away, not every frame
        Mount mount;
        Vec3 fallVelocity, lastVelocity;
        float pendingFall = 0;
    };

    std::filesystem::path root;
    Shader lit{}, depth{}, sprite{}, skyShader{}, down{}, up{}, composite{}, ssao{}, ssaoBlur{}, luminance{}, ssr{}, xray{}, day{}, daySky{};
    int daySurface = -1;
    std::unique_ptr<Props> furnishing;
    int dayInstanced = -1;
    int dayOwn = -1, dayScan = -1;
    // Where the pieces of the match have their own maps, by model.
    std::map<const StaticModel *, std::array<Vector4, 2>> ownMaps;
    std::unique_ptr<DayScene> haneul; // its textures and its light
    bool byDay = false;               // this frame is lit by them
    std::unique_ptr<TextureCache> textures;
    std::unique_ptr<MaterialCatalog> catalog;
    std::unique_ptr<ModelLibrary> models;
    AnimationLibrary bodies; // skeleton and clips of the clothes
    std::array<std::unique_ptr<VertexAnimation>, kClipCount> clips;
    std::array<Actor, kMaxPlayers> actors;
    std::array<std::vector<rig::Pose>, Death> keys;
    // Bodies left behind when their pilot respawns. Cosmetic only: nothing
    // collides with them. They lie still, then sink through the floor.
    struct Corpse
    {
        rig::Pose pose{};
        float hue = -1, since = 0;
    };
    std::vector<Corpse> corpses;
    std::unique_ptr<RagdollWorld> dynamics;
    const MapData *dynamicMap = nullptr;
    const MapData *layeredMap = nullptr;
    std::vector<const StaticModel *> propModels;
    std::vector<std::pair<float, int>> propOrder;
    std::vector<int> propLayer; // depth layer of each prop, against coplanar neighbours
    Texture nebula{}, detail{}, earth{}, night{}, clouds{}, moon{}, alamedaSky{};
    int depthSurface = -1, depthInstanced = -1, litInstanced = -1;
    std::array<int, 10> skyLoc{-1};
    unsigned shadowFbo = 0;
    // The station never moves: its sun depth is drawn once and copied each frame.
    unsigned staticShadowFbo = 0;
    Texture staticShadowColor{}, staticShadowDepth{};
    unsigned nearShadowFbo = 0; // around the player, in Haneul
    Texture nearShadowColor{}, nearShadowDepth{};
    std::array<unsigned, 2> nearStillFbo{}; // what stands still in it, moved from one to the other
    std::array<Texture, 2> nearStillColor{}, nearStillDepth{};
    int nearKept = 0;              // which of the two is good
    std::array<int, 2> nearAt{};   // where it was drawn for
    Vec3 nearEye;
    const MapData *nearShadowMap = nullptr;
    int stillMap = 0;              // being drawn: the far map (0) or the near one
    std::array<bool, 2> stale{};   // something has started or stopped moving since
    std::array<double, 2> bakedAt{};
    unsigned ownShadowFbo = 0; // the arms and the weapon in the player's hands
    Texture ownShadowColor{}, ownShadowDepth{};
    float ownSun = 1; // how much of the sun gets to the player's face
    const MapData *staticShadowMap = nullptr;
    int cutCables = 0; // when the static shadows were drawn
    unsigned frameCount = 0;
    unsigned farDrawn = 0; // the frame of the last far shadows
    long shadowTick = -1;
    struct Worn
    {
        unsigned frame = 0;
        OutfitPose pose;
    };
    std::array<Worn, kMaxPlayers> suits{};
    struct Dressed
    {
        const StaticModel *model;
        Matrix at;
        Vector4 sphere;
    };
    std::vector<Dressed> dressed; // the small things all over a map
    const MapData *dressedMap = nullptr;
    std::unique_ptr<City> city;
    Ruins buildings;
    std::vector<Aura> auras;
    // Main pass only: skip meshes outside the view frustum.
    bool culling = false;
    std::array<Vector4, 6> frustum{};
    Vec3 viewEye;
    float viewZoom = 1;               // how big a metre is seen, against a lens of ninety degrees
    int clothLevel = -1;              // detail of the clothes being drawn, -1 for all of it
    float clothOutline = 0;           // how much of their squad's outline shows
    std::array<Texture, 6> weaves{};  // tools/personajes/tejidos.py
    Texture shadowColor{}, shadowDepth{};
    int shadowSize = 2048;
    RenderTexture hdr{};
    std::vector<RenderTexture> bloom;
    RenderTexture ao{}, aoBlurred{}; // half resolution ambient occlusion
    RenderTexture reflected{};       // half resolution deck reflections
    RenderTexture lum{};             // 1x1 adapted luminance
    int quality = 2, width = 0, height = 0, resolution = 0, sized = -1;
    unsigned samples = 0; // the same scene with several samples to the pixel
    std::array<unsigned, 2> sampleBuffers{};
    Matrix lightVP{};
    std::vector<Pad> pads;
    Ferry ferry;
    CoreGlow coreGlow;
    std::vector<Beacon> beacons;
    unsigned shadowBinding = 0;
    float recoil = 0, bob = 0, sway = 0, lower = 0, lastSpin = 0;
    // Spent shotgun shells in flight from the first-person weapon.
    struct Casing
    {
        Vec3 at, velocity, spin;
        Mat3 basis;
        float size = 1, angle = 0, age = 0;
    };
    std::vector<Casing> casings;

  public:
    // The training range sets these by hand: where each weapon sits at the
    // hip in first person and how it is turned (indexed as guns[]).
    struct ViewFit
    {
        Vec3 hip;
        float toe = 0, cant = 0;
    };
    std::array<std::optional<ViewFit>, std::size(guns)> viewFits{};
    bool wires = false; // developer check: the meshes of the props
    static Vec3 sunDirection(const MapData &map);
    Props &furniture()
    {
        return *furnishing;
    }

  private:
    ViewModel viewModel;
    std::optional<int> inHands; // drawn now; the one before for an instant after a change
    float beamTurn = 0, beamRate = 0; // of the emitter of the healing beam
    float putAway = 0;             // seconds of that instant
    std::optional<Vec3> gunMuzzle; // from the eye, seen where the weapon shows it
    int ejected = 0;               // cases that have yet to come out
    void drawCases(const Frame &f, const StaticModel *gun, const Mat3 &camera, const ViewPose &pose, const GunMoves &moves);
    std::array<std::unique_ptr<std::optional<GunMoves>>, std::size(guns)> gunMoves{};
    const GunMoves *movesOf(int held); // a weapon, or past them all the healing beam
    void drawOwn(const Frame &f, const ViewPose &pose, const StaticModel *gun, const GunMoves *moves, const std::function<void()> &more);
    // Telekinesis: `off` from its place, `rise` from 0 to 1.
    void drawFist(const Frame &f, Vec3 off, float rise, float roll);
    bool drawFirstPerson(const Frame &f, const WeaponFit &fit, bool healer);
    // A model of art/fp: rigid pieces that move as the pose says, or on bones.
    void drawHero(const StaticModel *m, const Matrix &transform, const ViewPose *pose, const Matrix *place, bool glass, Shader shader);
    bool shellOut = false;
    Vec3 lastForward; // view model inertia follows the look direction
    float lagYaw = 0, lagPitch = 0;
    // The figures of the fallen: the server moves them, this tips them over.
    struct Fallen
    {
        bool live = false;
        Mat3 orient;
        Vec3 spin, lastPosition;
    };
    std::array<Fallen, kMaxPlayers> fallen{};
    void updateFallen(const Frame &f);
    void drawColliders(const Frame &f);
    Mat3 fallenPose(int slot, Vec3 &at, Mat3 upright) const;
    // Telekinesis: how far the hand is raised (0 to 1), and the load's sway.
    float holdIn = 0, holdYaw = 0, holdPitch = 0, holdSwing = 0;
    Vec3 holdForward, holdVelocity;
    Weapon shownWeapon = Weapon::Pistol;
    bool shownHealer = false;
    float viewStride = 0; // first person: how much of a walk the weapon shows
    float viewSprint = 0, viewWork = 0, viewGear = 0; // first person: sprint, busy hands, gadget out
    float viewDash = 0;                               // the heavy charge: weapon tucked in
    Gear shownGear = Gear::Weapon;
    Task shownTask = Task::None;
    struct Loc
    {
        int viewPos, sunDir, sunColor, skyAmbient, groundAmbient, fogColor, fogDensity, cloudTop, emissiveGain, shadowTexel,
            lightGrid, gridFrom, gridScale, lightPos, lightColor, lightDir, tint, lightVP, teamHue, rim, surface, time, feet, bodyCount,
            depthBias, ghost, weave;
    } loc{};

    void resize();
    void spreadLights(const std::vector<Vector4> &lamps); // place and range
    std::vector<std::array<uint64_t, 2>> lightMask;
    unsigned lightGrid = 0, lampTable = 0;
    std::vector<DayScene::Fixture> fixtures; // the panels of light of the ceilings
    const MapData *fixedMap = nullptr;
    // The box, the vaults, the stations and the statuettes (tools/haneul/heist.py),
    // as finely as they are seen from here.
    const StaticModel *heistModel(const Frame &f, const std::string &name, Vec3 at);
    const MapData *piecesOf = nullptr; // the map whose pieces are already read
    void drawStatic(const StaticModel *m, const Matrix &transform, Shader shader, const Mechanism *action = nullptr,
                    int only = -1, Texture screen = {});
    void drawBatch(const ModelBatch& batch, Shader shader);
    void drawHand(HandPose pose, Vec3 at, Mat3 basis, float size, Vec3 elbow, float tuck = 0);
    // build: -1 outside Atraco, else the gear that tells light, medium and heavy apart.
    bool drawOutfit(const rig::Pose &pose, Build build, Shader shader, const OutfitPose &suit);
    void drawPilot(const rig::Pose &pose, Shader shader, float bulk = 1, int build = -1);
    void drawSkinned(const VertexAnimation &clip, VertexAnimation::Instance &inst, const Matrix &transform,
                     Shader shader, const rig::Pose *pilot, bool unarmed = false);
    enum class Layer
    {
        All,
        Static,  // the station and its fixed details
        Dynamic, // soldiers, pickups and rockets
    };
    void drawScene(const Frame &f, Shader shader, bool shadowPass, Layer layer = Layer::All);
    void drawRuins(Shader shader, bool shadowPass, Layer layer, bool glass = false);
    void layerProps(const MapData &map);
    void drawActors(const Frame &f, Shader shader, bool shadowPass);
    void drawMates(const Frame &f); // the own squad through walls
    void drawMenuHero(const Frame &f, Shader shader, bool shadowPass);
    void drawPickups(const Frame &f, Shader shader);
    void drawProjectiles(const Frame &f, Shader shader);
    void placeCore(const Frame &f);
    void drawCore(Shader shader);
    void drawFittings(Shader shader);
    bool visible(Vector4 sphere) const;
    void aimCulling();
    void drawCity(const Frame &f, Shader shader, bool shadowPass, Layer layer);
    void placeObjectives(const Frame &f);
    void drawLoot(const Frame &f, Shader shader);
    void drawGadgets(const Frame &f, Shader shader);
    void placeAuras(const Frame &f);
    void drawViewModel(const Frame &f);
    VertexAnimation::Instance &instance(Actor &actor, size_t clip);
    Gait gaitOf(const Frame &f, int slot) const; // how it moves, for its clothes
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
