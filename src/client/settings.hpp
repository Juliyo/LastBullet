#pragma once
// Player preferences, stored in %LOCALAPPDATA%\LastBullet\lastbullet.cfg as
// key=value lines so that new options never invalidate an old file.
#include "game/session.hpp"
#include <string>

namespace lb::client
{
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
    bool fullscreen = false;
    bool invertY = false;
    bool reducedMotion = false;

    void load();
    void save() const;
};
} // namespace lb::client
