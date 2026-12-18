#pragma once
// Every sound effect of the game, synthesized in layers when the game starts:
// a transient, a body, the mechanics and a tail that rings in the street.
// Gunfire and explosions also come in a distant version, filtered and echoed.
#include "client/audio.hpp"
#include "sim/weapons.hpp"
#include <filesystem>
#include <functional>
#include <vector>

namespace lb::gfx
{
inline constexpr int kForgeRate = 44100;

struct Forged
{
    Cue cue;
    bool far = false; // heard from across the district
    int voices = 3;   // how many may sound at once
    std::vector<float> samples;
};

// Calls the sink once for each variant of each cue.
void forgeSounds(const std::function<void(Forged &&)> &sink);

// Writes every variant as a WAV next to a spectrogram, for checking by eye.
void exportSounds(const std::filesystem::path &folder);

// A voice as the stadium speakers give it back, at kForgeRate.
std::vector<float> publicAddress(std::vector<float> voice);
} // namespace lb::gfx
