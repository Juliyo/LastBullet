#include "client/app.hpp"
#include <cstdio>
#include <cstring>
#include <exception>
#include <raylib.h>

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall MessageBoxA(void *, const char *, const char *, unsigned);
#endif

int main(int argc, char **argv)
{
    lb::client::Options options;
    for (int i = 1; i < argc; i++)
    {
        if (!std::strcmp(argv[i], "--smoke"))
        {
            options.smoke = true;
        }
        else if (!std::strcmp(argv[i], "--mute"))
        {
            options.mute = true;
        }
        else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc)
        {
            options.shots = argv[++i];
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
        if (!options.smoke)
        {
            MessageBoxA(nullptr, e.what(), "LastBullet", 0x10);
        }
#endif
        return 1;
    }
}
