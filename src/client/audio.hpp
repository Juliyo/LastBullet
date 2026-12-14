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
    Count
};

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

    // Offline demo export. The callback receives the game's own mix before
    // master volume, without opening a device or recording desktop audio.
    std::function<void(Cue, float, float, float)> onCue;

  private:
    struct Voice
    {
        Sound base{};
        std::vector<Sound> aliases;
        std::vector<Sound> variants; // alternative samples (deaths)
        size_t next = 0;
    };
    bool enabled = false;
    std::array<Voice, size_t(Cue::Count)> voices;
    Music menuSong{}, ambience{};
    bool menuPlaying = true;
    float musicVolume = .5f;
    Vec3 listener;
    float listenerYaw = 0;
    Random random{4242};
    void load(Cue cue, const std::filesystem::path &file, int polyphony);
    Sound synthesizeExplosion();
    Sound synthesizeHit();
    Sound synthesizeTransit(bool portal);
    void start(Voice &v, float volume, float pan, float pitch);
};
} // namespace lb::gfx
