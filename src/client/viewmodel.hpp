#pragma once
// The arms and the weapon of the local pilot, as numbers: where each piece,
// each hand and each finger is. Nothing here draws, reads the keyboard or
// changes what a shot does. The data comes from tools/armas/agarres.py.
//
// Everything is in view space: +X left, +Y up, +Z ahead of the eye, in the
// metres of the weapons before Renderer shrinks them.
#include "client/equipment.hpp"
#include "client/skeleton.hpp"
#include <filesystem>
#include <map>
#include <memory>
#include <optional>

namespace lb::gfx
{
inline constexpr int kArmBones = 18, kFingerBones = 15, kGunParts = 16;
// As tools/armas/kit.py names them; the first ten are those of Hardware.
enum class GunPart : uint8_t
{
    Frame, Magazine, Bolt, Slide, Lever, Hammer, Rocket, Shell, Vent, Handle, Trigger, Selector, Release, Cover, Belt, Pin
};

struct Spring3
{
    Spring x, y, z;
    void follow(Vec3 target, float beats, float damping, float dt)
    {
        x.follow(target.x, beats, damping, dt);
        y.follow(target.y, beats, damping, dt);
        z.follow(target.z, beats, damping, dt);
    }
    void push(Vec3 v)
    {
        x.speed += v.x;
        y.speed += v.y;
        z.speed += v.z;
    }
    Vec3 at() const
    {
        return {x.value, y.value, z.value};
    }
};

using Fingers = std::array<Quat, kFingerBones>; // thumb, index, middle, ring, pinky

struct Grip
{
    int hand = 0; // 0 left, 1 right; a right one is kept as its mirror image
    GunPart part = GunPart::Frame;
    Vec3 at;
    Quat turn;
    Fingers fingers{};
};

// Values at moments, joined without passing over any of them.
template <int N> struct Track
{
    std::vector<std::array<float, N + 1>> keys;
    std::array<float, N> at(float t) const;
};
struct Hold
{
    float arrive = 0, leave = 0;
    std::string grip;
};
// What a piece of the weapon says as it is worked; Cue::FoleyOut and on, in order.
enum class Foley : uint8_t
{
    Out, In, Click, Back, Home, Shell, Cover, Belt, Spin, Count
};
struct GunClip
{
    Track<6> gun;                     // left, up, ahead; pitch up, yaw left, roll to the left (degrees)
    std::map<int, Track<7>> parts;    // the same for a piece, in the weapon, and whether it is there
    std::array<std::vector<Hold>, 2> hands;
    std::vector<std::pair<float, Foley>> sounds; // of a reload, in order
};
struct GunMoves
{
    float hand = 1.12f;
    std::map<std::string, Grip> grips;
    std::map<std::string, GunClip> clips;
    Vec3 cycle{0, 0, -.042f}; // how far the bolt goes with a shot
    float cycleTime = .06f;
    Vec3 muzzle{0, .1f, .6f};
    std::optional<Vec3> port; // empty cases fly out of here
    bool holdsOpen = true;    // the bolt stays back on an empty magazine
    Vec3 further;             // from where its table holds it at the hip: left, up, ahead
    float aimAhead = 0;       // held further from the eye when aiming
    std::optional<Vec3> size; // scale and optical centre (left, up) when its model is not the one others see
    WeaponFit fitted(WeaponFit fit) const;
    Vec3 vent;                // a point of the axis its emitter turns about
    struct Panel
    {
        Vec3 at;              // its middle
        float width = 0, height = 0, lean = 0; // back, in degrees
    };
    std::optional<Panel> screen; // a live one
};
std::optional<GunMoves> loadMoves(const std::filesystem::path &file);
// What is held, as an index of guns[]: the weapon, or past them all the healing
// beam. Read once from art/fp; null when it is not there.
const GunMoves *movesOf(int held);
std::string viewModelPath(int held);

struct ViewInput
{
    float dt = 0, time = 0;
    Weapon weapon = Weapon::Carbine;
    Build build = Build::Medium;
    WeaponFit fit{};
    float aim = 0;
    float progress = 0;     // of the reload, 0 to 1
    bool reloading = false, empty = false;
    float switching = 0;    // seconds left of raising it
    float leaving = 0;      // 0 to 1: put away for another one
    bool sprinting = false, grounded = true;
    Vec3 velocity;          // left, up, ahead, in units a second
    float yaw = 0, pitch = 0; // of the look, radians
    float gear = 0, work = 0, dash = 0; // 0 to 1: something else in hand
    float spin = 0, pull = 0; // of an emitter, in radians; and how far its trigger is held
    bool calm = false;      // reduced motion
    bool still = false;     // a scripted capture: every spring at rest
};

struct ArmPose
{
    bool shown = false;
    Vec3 wrist;
    Mat3 turn;
    Fingers fingers{};
    Vec3 elbow;
};
struct ViewPose
{
    Frame3 gun;
    float scale = 1; // of the weapon
    float hand = 1.12f;
    std::array<Frame3, kGunParts> part{};
    std::array<bool, kGunParts> shown{};
    std::array<ArmPose, 2> arm{};
};

// All that has to be known to draw the local weapon in one frame. It is worked
// out once (WeaponPresentation) and Renderer only reads it.
struct WeaponPose
{
    int held = 0;
    ViewPose pose;
    Vec3 eye;
    Mat3 camera;       // left, up, ahead
    float work = 0;    // 0 to 1: hands on a job, the weapon put away
    struct Device      // in the left hand
    {
        const DeviceFit *fit;
        Vec3 at;
        Mat3 turn;
    };
    std::optional<Device> device;
    Vec3 palm, palmWay; // of the hand that works
    std::optional<GunMoves::Panel> screen;
    Vec3 muzzle;        // from the eye, seen where the weapon shows it
    bool visible() const
    {
        return work < .88f;
    }
};

class ViewModel
{
  public:
    // Pushes it back: one for each round that leaves the barrel.
    void shot(Weapon weapon);
    void inspect();
    bool inspecting() const
    {
        return look >= 0;
    }
    void reset();
    ViewPose update(const ViewInput &in, const GunMoves &moves);
    std::vector<Foley> heard; // since whoever plays them last emptied it

  private:
    Spring3 place, turn;       // what follows the look and the feet
    Spring3 kick, twist;       // recoil
    Spring sprint, lean, fall;
    float stride = 0, phase = 0, breath = 0;
    float drawn = 9;           // seconds since it came up
    float look = -1;           // seconds of the inspection
    float since = 9;           // seconds since the last round
    float lastYaw = 0, lastPitch = 0;
    Vec3 lastVelocity;
    bool started = false, flying = false, wasReloading = false;
    float heardTo = -1;        // how far of the reload has sounded
    float dropped = 0, lastSwitch = 0;
    uint32_t dice = 1;
    Weapon shown = Weapon::Pistol;
};

// The 36 bones of art/fp/Arms*.glb (left, then right), each as the transform
// of a vertex at rest, in view space.
struct ArmBone
{
    Mat3 basis; // with the size of the hand in it
    Vec3 origin;
};
void armBones(const ViewPose &pose, std::array<ArmBone, 2 * kArmBones> &out);
// Where the bones of the left arm are at rest: forearm, twist, hand, fingers.
const std::array<Vec3, kArmBones> &armRest();
Fingers curled(float thumb, float index, float middle, float ring, float pinky, float spread = 0);
} // namespace lb::gfx
