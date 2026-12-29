#pragma once
// The game client: window, main loop, input to Commands, and presentation of
// the session's state and events through renderer, effects, audio and UI.
#include "client/audio.hpp"
#include "client/controls.hpp"
#include "client/effects.hpp"
#include "client/frame_meter.hpp"
#include "client/match_presentation.hpp"
#include "client/renderer.hpp"
#include "client/ui.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <memory>

namespace lb::client
{
struct Options
{
    bool smoke = false;          // short automatic match, then exit (ctest)
    float watch = 0;             // with smoke: a bot plays this many seconds of it
    std::filesystem::path shots; // render a set of verification screenshots here
    bool mute = false;
    int width = 1600, height = 900;
    bool quickShots = false;
    bool demo = false, recordDemo = false;
    std::string connect, name;
    std::optional<Arena> arena;
    bool range = false;            // the training range instead of the menu
    bool proving = false;             // the demolition test instead of the menu
    bool maquette = false;            // with it: walk through the plan of Haneul
    std::filesystem::path provingShots; // with it: capture its script here and exit
    std::filesystem::path rangeShots; // with range: capture its animations here and exit
    bool viewer = false;                  // the pilots, their weapons and every action
    bool stage = false;                   // with it: on an empty floor instead of a map
    std::filesystem::path characterShots; // the same, as contact sheets saved here
};

// A pilot of that build with one of its two weapons, ready to go.
void equipPilot(Fighter &f, Build build, bool secondary);

class Application
{
  public:
    explicit Application(Options options);
    ~Application();
    int run();

  private:
    Options options;
    Settings settings;
    std::filesystem::path assets;
    net::NetworkSystem network;
    std::shared_ptr<const MapData> map;
    std::array<std::shared_ptr<const MapData>, kArenaCount + 1> maps; // and the proving ground
    std::unique_ptr<PhysicsWorld> menuPhysics;
    std::unique_ptr<gfx::Renderer> renderer;
    std::unique_ptr<gfx::Effects> effects;
    std::unique_ptr<gfx::Audio> audio;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<Session> session;

    // Local player view.
    float yaw = 0, pitch = 0, viewKick = 0, aimBlend = 0;
    float landDip = 0, roll = 0; // camera dip on landing, lean into strafes
    Vec3 eyePrevious, eyeCurrent;
    bool eyeValid = false;
    bool viewPortalTurn = false;
    Command pilotSays; // --watch: what the bot that stands for the player has decided
    bool pilotAsks = false;
    float accumulator = 0, time = 0;
    // The last two ticks and the blend of both which is drawn this frame.
    WorldState before, after, shown;
    bool blended = false;
    float blendAlpha = 1;
    double beforeSeen = 0, afterSeen = 0; // world ticks of before and after
    double shownSeen = 0; // the tick of the others in the last frame drawn
    uint32_t sequence = 0;
    bool jumpLatch = false, reloadLatch = false, fireLatch = false, zipLatch = false;
    float zipReach = 0; // E held after a press keeps reaching for a cable a moment longer
    // E as in The Finals: a tap picks up or drops, a hold revives or opens.
    float useHeld = 0;
    bool useTap = false;
    EquipmentControls kitInput;
    float sprintBlend=0, speedKick=0;
    float dashFx=0; // 1 at the heavy charge, fading: camera punch and speed lines
    Vec3 dashDir;
    float aidBeep=0;
    float alarmClock=0; // the next siren of a station being robbed
    // The stands: how worked up they are (0..1), and when they last reacted.
    float excitement = 0, cheerTime = -10, gaspTime = -10;
    Vec3 heard{}; // where the local listener stands
    float cashoutTime = -10;
    int cashoutAmount = 0, cashoutSquad = -1;
    int robbing=-1;
    void warn(const std::string &text);
    // The stands on their feet, or holding their breath, at most once in a while.
    void cheer(float level);
    void gasp(float level);
    int selectLatch = -1;
    bool debug = false;
    FrameMeter meter;
    bool meterShown = false, meterMatch = false;
    int meterSkip = 30;
    bool spectator = false; // scripted cameras: no first person weapon
    // Presentation state.
    float hitMarker = 0, hurt = 0, notice = 0;
    std::string noticeText;
    std::deque<KillEntry> kills;
    Feedback feedback;
    std::array<float, kMaxPlayers> stepTimers{};
    float coreBeep = 0; // time to the next heat alarm
    float workBeep = 0; // and to the next click of a vault or a station
    MatchPresentation matchPresentation{};
    gfx::ViewFits viewFits{};

    void renderFrame(gfx::Frame frame);
    void resetPresentation();

    void applySettings();
    void selectArena(Arena choice);
    void startSolo();
    void startHost();
    void startJoin();
    void leave();
    Command sampleInput(bool active);
    void latchInput(bool active);
    void step(bool active, ai::Bot *pilot = nullptr);
    Command stroll();
    void blendView(float alpha);
    const WorldState &drawn() const
    {
        return blended ? shown : session->state();
    }
    void updatePresentation(float dt);
    void present(const GameEvent &e);
    void footsteps(float dt);
    void coreAlarm(float dt);
    void presentCore(const GameEvent &e);
    void presentHeist(const GameEvent &e);
    void presentKit(const GameEvent &e);
    void heistAlarm(float dt);
    Camera3D matchCamera(float alpha) const;
    Camera3D menuCamera() const;
    float verticalFov(float horizontalDegrees) const;
    gfx::Frame frameFor(const Camera3D &camera, float dt) const;
    HudInfo hudFor(const Camera3D &camera) const;
    void renderShots();
    using Capture = std::function<void(const char *name, const Camera3D &camera, bool hud)>;
    void shootHeist(HostSession &host, const Capture &capture);
    bool playDemo();
    void runViewer(); // viewer.cpp

    // The training range (range.cpp): every weapon on targets that stand up
    // again, and the three builds showing each of their animations.
    struct Range
    {
        bool on = false, help = true, tuning = false, alternate = false;
        int show = 0;   // animation of the showcase
        int clock = 0;  // ticks since it began
        uint32_t sequence = 0;
        std::array<int, 5> dummies{};
        std::array<int, kBuildCount> actors{};
        std::array<Vec3, 5> posts{};
        std::array<Vec3, kBuildCount> stands{};
        std::array<float, kMaxPlayers> down{}; // seconds a target has been down
        Vec3 origin, ahead, side;
        std::string saved;
        float savedTime = -10, shotTime = 0;
        int shot = 0;
    } range;
    void startRange();
    void rangeInput();
    void rangeDrive();
    void rangeKeep();
    void drawRange();
    void placeActors();

    // The demolition test (proving.cpp).
    struct Proving
    {
        struct Charge
        {
            int chunk;   // it sticks to, or -1
            Vec3 offset; // on the chunk, or in the world
        };
        bool on = false, help = true, slow = false, firing = false;
        int clock = 0;
        float quiet = 0, creak = 0, size = 0;
        uint64_t seen = 0;
        const Structure *heard = nullptr; // and the building it counts from
        std::vector<Charge> charges;
        const Command *script = nullptr; // plays instead of the keyboard
        // The walk through the plan.
        bool flying = false;
        Vec3 at;
        int place = 0;
    } proving;
    void startProving();
    void visit(int place);
    void tourPlan();
    void views(const char *list);
    void studio(const char *names);
    Vec3 provingStart() const;
    void provingInput();
    void provingKeep();
    void hearRuins();
    void drawProving();
    void renderProving();
    void detonate(Vec3 at);
    Vec3 chargeAt(const Proving::Charge &c) const;
};
} // namespace lb::client
