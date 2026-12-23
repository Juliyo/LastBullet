#pragma once
// Sound: the 2017 game's samples, positioned with distance attenuation and
// stereo panning relative to the listener, plus menu and ambient music.
#include "core/math.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <raylib.h>
#include <vector>

namespace lb::gfx
{
// One wail of the siren of a station being robbed, in seconds: it is played back to back.
inline constexpr float kAlarmCycle = 2.f;

enum class Cue
{
    ShootPistol,
    ShootAssault,
    ShootSniper,
    ShootRocket,
    ReloadPistol,
    ReloadAssault,
    ReloadSniper,
    ReloadRocket,
    Jump,
    Death,
    Health,
    Pickup,
    Footstep,
    Aim,
    Explosion,
    HitMarker,
    Launch,
    Portal,
    ShootShotgun,
    ShootMachine,
    Crumble,
    Ignition,
    ShieldUp,
    ShieldDown,
    Crowd,
    Fanfare,
    Bounce,
    Scan,
    Ping,
    Alert,
    Aid,
    Cancel,
    Ready,
    HitHead,
    Elimination,
    VaultOpen,
    Deposit,
    Steal,
    Payout,
    Revive,
    Throw,
    Coins,
    ReloadShotgun,
    ReloadMachine,
    Beep,
    Gasp,
    Arrive, // the arena drops a pilot in; also the final buzzer
    Tick,   // a second of the final countdown
    ShootBurst,
    ReloadBurst,
    Fury, // the heavy pilot's roar as it charges
    Mend, // the healing beam, a soft pulse
    Alarm,    // a station being robbed: a two-tone siren, looped while it lasts
    Ricochet, // a bullet glancing off a dome
    FoleyOut, // the pieces of the weapon in hand, in the order of Foley
    FoleyIn,
    FoleyClick,
    FoleyBack,
    FoleyHome,
    FoleyShell,
    FoleyCover,
    FoleyBelt,
    FoleySpin,
    Count
};

// What the hosts of the contest say, recorded in art/sounds/announcer.
enum class Line
{
    Start,
    Vault,
    Opened,
    Taken,
    Dropped,
    Deposit,
    Stolen,
    Paid,
    Wiped0,
    Wiped1,
    Wiped2,
    Show1,
    Show2,
    Show3,
    Show4,
    Show5,
    Overtime,
    Minute,
    Win0,
    Win1,
    Win2,
    Double,
    Triple,
    Rampage,
    Revived,
    Count
};

struct TimedCue
{
    int frame;
    Cue cue;
    float volume, pan, pitch;
};
void mixDemo(const std::filesystem::path &assets, const std::filesystem::path &target,
             const std::vector<TimedCue> &events, int frames, int fps, bool vertical);

class Audio
{
  public:
    Audio(const std::filesystem::path &assets, bool mute);
    ~Audio();
    Audio(const Audio &) = delete;
    Audio &operator=(const Audio &) = delete;

    void listen(Vec3 position, float yaw);
    void play(Cue cue, Vec3 at, float volume = 1, float pitch = 1);
    void play2D(Cue cue, float volume = 1, float pitch = 1);
    // Streams: menu song in menus, ambience during a match.
    void setMusic(bool menu);
    void update();
    void setVolumes(float master, float music);
    // The hosts: one line at a time, the rest wait a moment or give up.
    void announce(Line line);
    // The stands: on during a match, barely heard from the middle of the arena and
    // louder near them (nearness 0..1) and as the action rises (excitement 0..1).
    void crowd(bool on, float excitement, float nearness);
    // The stands on their feet: a recorded ovation.
    void roar(float volume, float pitch = 1);

    // Offline demo export. The callback receives the game's own mix before
    // master volume, without opening a device or recording desktop audio.
    std::function<void(Cue, float, float, float)> onCue;

  private:
    struct Voice
    {
        std::vector<Sound> owned;    // one per synthesized variant
        std::vector<Sound> near, far; // aliases of those, heard close or from afar
    };
    float duck = 0; // how much the music steps aside for loud moments
    bool enabled = false;
    std::array<Voice, size_t(Cue::Count)> voices;
    Music menuSong{}, ambience{};
    // Every line has a few takes with other words, so the host does not repeat himself.
    std::array<std::vector<Sound>, size_t(Line::Count)> lines{};
    std::array<int, size_t(Line::Count)> lastTake{};
    std::vector<Line> pending;
    float pendingAge = 0, speaking = 0;
    Sound murmur{};
    std::array<Sound, 2> bed{}; // two copies of the murmur take turns
    std::vector<Sound> roars;
    bool bedOn = false;
    int bedVoice = 0;
    float bedLevel = 0, bedTarget = 0, bedClock = 1e9f;
    bool menuPlaying = true;
    float musicVolume = .5f;
    Vec3 listener;
    float listenerYaw = 0;
    Random random{4242};
    void start(Cue cue, bool far, float volume, float pan, float pitch);
    void updateMusicVolume();
};
} // namespace lb::gfx
