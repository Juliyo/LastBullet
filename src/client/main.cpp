#include "client/app.hpp"
#include "client/soundforge.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <raylib.h>

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall MessageBoxA(void *, const char *, const char *, unsigned);
#endif

int main(int argc, char **argv)
{
    lb::client::Options options;
#ifdef LB_RANGE
    options.range = true;
#endif
#ifdef LB_MAQUETTE
    options.proving = options.maquette = true;
    options.arena = lb::Arena::Haneul;
#endif
#ifdef LB_PROVING
    options.proving = true;
#endif
    for (int i = 1; i < argc; i++)
    {
        if (!std::strcmp(argv[i], "--smoke"))
        {
            options.smoke = true;
        }
        else if (!std::strcmp(argv[i], "--export-sounds") && i + 1 < argc)
        {
            // Every synthesized effect as a WAV with its spectrogram.
            lb::gfx::exportSounds(argv[++i]);
            return 0;
        }
        else if (!std::strcmp(argv[i], "--watch") && i + 1 < argc)
        {
            options.smoke = true;
            options.watch = float(std::atof(argv[++i]));
        }
        else if (!std::strcmp(argv[i], "--demo"))
        {
            options.demo = true;
        }
        else if (!std::strcmp(argv[i], "--record-demo"))
        {
            // Developer capture: raw frames on stdout, cue timings on stderr.
            options.demo = options.recordDemo = options.smoke = true;
        }
        else if (!std::strcmp(argv[i], "--mute"))
        {
            options.mute = true;
        }
        else if (!std::strcmp(argv[i], "--connect") && i + 1 < argc)
        {
            lb::net::Endpoint ep;
            if (!lb::net::parseEndpoint(argv[++i], ep))
            {
                std::fprintf(stderr, "Expected --connect HOST[:PORT]\n");
                return 2;
            }
            options.connect = argv[i];
        }
        else if (!std::strcmp(argv[i], "--name") && i + 1 < argc)
        {
            if (!lb::net::validName(argv[++i]))
            {
                std::fprintf(stderr, "Invalid player name\n");
                return 2;
            }
            options.name = argv[i];
        }
        else if (!std::strcmp(argv[i], "--map") && i + 1 < argc)
        {
            options.arena = lb::parseArena(argv[++i]);
            if (!options.arena)
            {
                std::fprintf(stderr, "Expected --map landing, vertice, distrito or haneul\n");
                return 2;
            }
        }
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc)
        {
            int w, h;
            char tail;
            if (std::sscanf(argv[++i], "%5dx%5d%c", &w, &h, &tail) != 2 || w < 960 || h < 540 || w > 7680 || h > 4320)
            {
                std::fprintf(stderr, "Expected --size WIDTHxHEIGHT, e.g. --size 1600x900\n");
                return 2;
            }
            options.width = w;
            options.height = h;
        }
        else if (!std::strcmp(argv[i], "--range"))
        {
            options.range = true;
        }
        else if (!std::strcmp(argv[i], "--range-shots") && i + 1 < argc)
        {
            // Developer check: the range's animations captured, then exit.
            options.range = true;
            options.rangeShots = argv[++i];
        }
        else if (!std::strcmp(argv[i], "--demolition"))
        {
            options.proving = true;
        }
        else if (!std::strcmp(argv[i], "--demolition-shots") && i + 1 < argc)
        {
            // Developer check: a script brings the building down, frame by frame.
            options.proving = true;
            options.provingShots = argv[++i];
        }
        else if (!std::strcmp(argv[i], "--viewer"))
        {
            options.viewer = true;
        }
        else if (!std::strcmp(argv[i], "--stage"))
        {
            options.viewer = options.stage = true;
        }
        else if (!std::strcmp(argv[i], "--character-shots") && i + 1 < argc)
        {
            // Developer check: a contact sheet of every action, then exit.
            options.viewer = true;
            options.characterShots = argv[++i];
        }
        else if (!std::strcmp(argv[i], "--maquette"))
        {
            options.proving = options.maquette = true;
            options.arena = lb::Arena::Haneul;
        }
        else if (!std::strcmp(argv[i], "--quick-shots"))
        {
            options.quickShots = true;
        }
        else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc)
        {
            options.shots = argv[++i];
        }
        else
        {
            std::fprintf(stderr, "LastBullet [--name NAME] [--connect HOST[:PORT]] [--mute] [--size WxH]\n"
                                 "           [--map landing|vertice|distrito|haneul] [--demo] [--smoke]\n"
                                 "           [--shots DIR [--quick-shots]] [--range] [--demolition] [--viewer [--stage]]\n");
            return !std::strcmp(argv[i], "--help") ? 0 : 2;
        }
    }
    try
    {
        lb::client::Application app(options);
        return app.run();
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "LastBullet: %s\n", e.what());
#ifdef _WIN32
        if (!options.smoke && options.shots.empty())
        {
            MessageBoxA(nullptr, e.what(), "LastBullet", 0x10);
        }
#endif
        return 1;
    }
}
