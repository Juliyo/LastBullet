#pragma once
// Menus and the in-game HUD, drawn on a virtual 1280x720 canvas with the 2017
// fonts and HUD sprite sheet.
#include "client/frame_meter.hpp"
#include "client/settings.hpp"
#include "net/transport.hpp"
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <raylib.h>
#include <string>

namespace lb::client
{
enum class Screen
{
    Home,
    Solo,
    Host,
    Join,
    Options,
    Help,
    Connecting,
    Lobby,
    Match,
    Pause
};
enum class Action
{
    None,
    Solo,
    Host,
    Join,
    Demo,
    Leave,
    Quit,
    Resume,
    Start,
    ApplySettings
};

struct KillEntry
{
    int killer, victim;
    Weapon weapon;
    float time;
    std::string killerName, victimName;
};

struct Signal
{
    Vec3 at{};
    float since=-20;
};

struct ObjectiveNotice
{
    std::string text;
    float since=-20;
    Color tone{};
};
struct Feedback
{
    float damageYaw = 0, damageTime = -10, killTime = -10;
    int streak = 0, multi = 0;
    std::string defeated;
    std::array<Signal,kMaxPlayers> contacts{}, pings{};
    std::array<ObjectiveNotice,3> updates{};
    float warningTime=-10, damageNumberTime=-10, headTime=-10;
    std::string warning;
    int damageNumber=0, damageTarget=-1;
    bool healing=false, usingKey=false;
    float gearTime=-10;
    Gear lastGear=Gear::Weapon;
};

// 12500 -> "12.500 $"
std::string money(int amount);

// Everything the HUD shows about the running match.
struct HudInfo
{
    const WorldState *state = nullptr;
    const MapData *map = nullptr;
    const PhysicsWorld *physics = nullptr;
    int local = -1;
    Camera3D camera{};
    float time = 0;
    int ping = -1;
    bool hosting = false, online = false;
    float hitMarker = 0, hurt = 0, notice = 0, spread = 0;
    float cashoutTime = -10; // a vault paid out: the banner of the moment
    float dash = 0;          // the heavy charge, 1 to 0: speed lines
    int cashoutAmount = 0, cashoutSquad = -1;
    std::string noticeText;
    Feedback feedback;
    const std::deque<KillEntry> *kills = nullptr;
    bool scoped = false;
    bool demo = false;
    bool debug = false;
    const Session *session = nullptr;
};

class Interface
{
  public:
    explicit Interface(const std::filesystem::path &assets);
    ~Interface();
    Interface(const Interface &) = delete;
    Interface &operator=(const Interface &) = delete;

    Screen page = Screen::Home;
    std::string message;
    int squadRequest = -1; // chosen in the lobby, taken by the next command
    int buildRequest = -1; // chosen in the lobby or before a spawn
    int armRequest = -1;   // and the weapon of the build: 0 the first, 1 the second
    void show(Screen s);
    // Draws the current page (and the HUD when a match is shown).
    Action draw(Settings &settings, const HudInfo *hud);
    // Loading screen with the original artwork.
    void loading(const std::string &text);
    void demoCard(bool credits, bool hint, Arena arena);
    Texture billboard(const HudInfo *hud, float time);
    Texture deviceScreen(const HudInfo &hud);
    // F10: FPS, 1% low and how long each of the last frames took.
    void performance(const FrameMeter &meter);
    // A block of lines on a dark panel at (x, y); the first one is its title.
    void notes(const std::vector<std::string> &lines, float x, float y);

  private:
    Font title{}, body{};
    Texture logo{}, hud{}, scope{}, splash{};
    std::array<Texture, 27> plans{}; // Landing, Vértice (5), Distrito (6), Alameda (6), Haneul (8)
    Shader header{};
    RenderTexture board{}, terminal{};
    bool minimapVisible = std::getenv("LASTBULLET_MINIMAP") != nullptr; // M shows it; the arena is clean without
    int focus = 0, ipIndex = 0;
    bool replace = false;
    net::Discovery discovery;
    std::vector<std::string> ips;
};
} // namespace lb::client
