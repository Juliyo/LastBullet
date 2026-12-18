#pragma once
// Preferences in lastbullet.cfg. The Windows ZIP keeps it next to the game,
// while development builds use %LOCALAPPDATA%\LastBullet.
#include "game/session.hpp"
#include <string>

namespace lb::client
{
// Lines of the picture. In a window, also its size, sixteen by nine.
inline constexpr int kResolutions[] = {0, 720, 900, 1080, 1440, 2160};
inline constexpr int kResolutionCount = int(sizeof(kResolutions) / sizeof(kResolutions[0]));

struct Settings
{
    std::string name = "Piloto";
    std::string address = "127.0.0.1";
    GameSettings game;
    Arena arena = Arena::Landing;
    int sensitivity = 5; // 1..15
    int volume = 70;     // 0..100
    int music = 45;      // 0..100
    int quality = 2;     // 0..3, Ultra supersamples up to 4K
    int fov = 95;        // horizontal degrees, 70..110
    int resolution = 0; // index of kResolutions: 0 is the display's own
    bool fullscreen = false;
    bool invertY = false;
    bool reducedMotion = false;

    void load();
    void save() const;
};
} // namespace lb::client
