// Real-time attract sequence. Six opponents and the featured pilot all use
// Bot::think, including for the last, slowed-down view of the skirmish.
#include "client/app.hpp"
#include <cmath>
#include <cstdio>
#include <rlgl.h>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace lb::client
{
namespace
{
constexpr int demoRate = 60;
constexpr double finale = 30.25;
constexpr double duration = 33.25;

Vector3 point(Vec3 v)
{
    return {v.x, v.y, v.z};
}

Camera3D fly(Vec3 from, Vec3 towards, float fov)
{
    return {point(from), point(towards), {0, 1, 0}, fov, CAMERA_PERSPECTIVE};
}

double simulationTime(double seconds)
{
    // Begin with an establishing shot before the three-second countdown.
    constexpr double slow = 26.55;
    return std::clamp(seconds - 8., 0., slow - 8.) + std::max(0., std::min(seconds, finale) - slow) * .35;
}

void binaryOutput()
{
#ifdef _WIN32
    int file = _fileno(stdout);
    if (file < 0 || _isatty(file) || _setmode(file, _O_BINARY) < 0)
#else
    if (isatty(fileno(stdout)))
#endif
    {
        throw std::runtime_error("La captura necesita una tubería de vídeo. Usa tools/record_demo.py");
    }
}

void writeFrame(const Options &options, int index)
{
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    if (!IsImageValid(image))
    {
        throw std::runtime_error("No se pudo leer el fotograma");
    }
    bool ok;
    if (options.recordDemo)
    {
        if (image.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8)
        {
            ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        }
        size_t bytes = size_t(image.width) * size_t(image.height) * 4;
        ok = image.width == options.width && image.height == options.height &&
             std::fwrite(image.data, 1, bytes, stdout) == bytes;
    }
    else
    {
        char file[48];
        std::snprintf(file, sizeof(file), "demo%04d.png", index);
        ok = ExportImage(image, (options.shots / file).string().c_str());
    }
    UnloadImage(image);
    if (!ok)
    {
        throw std::runtime_error("Error escribiendo la captura de la demo");
    }
}
} // namespace

bool Application::playDemo()
{
    const bool offline = options.smoke || !options.shots.empty();
    int index = 0;
    if (options.recordDemo)
    {
        binaryOutput();
        audio->onCue = [&](gfx::Cue cue, float volume, float pan, float pitch) {
            std::fprintf(stderr, "S %d %d %.5f %.5f %.5f\n", index, int(cue), volume, pan, pitch);
        };
    }
    else if (!options.shots.empty())
    {
        std::filesystem::create_directories(options.shots);
    }

    auto game = std::make_unique<HostSession>(
        map, GameSettings{.bots = 6, .difficulty = ai::Difficulty::Medium, .fragLimit = 30}, "Piloto", false);
    auto &world = game->simulation();
    ai::NavGraph graph(*map);
    ai::Bot pilot(game->localSlot(), ai::Difficulty::Nightmare, graph, 2);
    session = std::move(game);
    ui->show(Screen::Match);
    bool wasDebug = debug;
    float menuTime = time;
    debug = false;
    int tick = 0, lastShot = -1;
    double elapsed = 0, previous = 0;
    bool closed = false;
    while (elapsed < duration)
    {
        if (!offline && (closed = WindowShouldClose()))
        {
            break;
        }
        if (!offline && index > 0 &&
            (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
             IsKeyPressed(KEY_F8)))
        {
            break;
        }
        const float t = float(elapsed);
        const float dt = float(elapsed - previous);
        const float simDt = float(simulationTime(elapsed) - simulationTime(previous));
        const int toTick = int(std::floor(simulationTime(elapsed) * kTickRate + 1e-6));
        time = t + 6.f;
        updatePresentation(t < 8 ? dt : simDt);
        while (tick < toTick)
        {
            step(false, &pilot);
            ++tick;
        }
        const Fighter &f = world.state().fighters[0];
        yaw = f.yaw;
        pitch = f.pitch;
        aimBlend += ((f.aiming ? 1.f : 0.f) - aimBlend) * std::min(1.f, simDt * 14);
        int shot = 0;
        bool hud = false;
        Camera3D cam{};
        if (t < 3.35f)
        {
            auto craft = gfx::Ferry::at(time);
            float k = t / 3.35f;
            Vec3 offset = lerp({-32.f, -16.f, 24.f}, {-53.f, -23.f, -11.f}, k);
            cam = fly(craft.centre + craft.basis * offset, craft.centre + craft.basis * Vec3{0, 0, 2.f}, 42);
        }
        else if (t < 6.12f)
        {
            shot = 1;
            float k = (t - 3.35f) / 2.77f;
            cam = fly(lerp({15.3f, 4.35f, -19.8f}, {12.7f, 3.54f, -17.84f}, k), {8.25f, 3.9f, -12.63f}, 56);
        }
        else if (t < 8.5f)
        {
            shot = 2;
            float k = (t - 6.12f) / 2.38f;
            cam = fly(lerp({49.1f, 5.4f, -39.f}, {55.7f, 5.63f, -42.3f}, k), {75.3f, 9.3f, -44.5f}, 63);
        }
        else if (t < 11.17f)
        {
            shot = 3;
            float k = (t - 8.5f) / 2.67f;
            cam = fly(lerp({43.f, 9.3f, -27.6f}, {48.7f, 7.23f, -22.3f}, k), {74, 16, -35}, 65);
        }
        else if (t < 16.6f || (t >= 20.12f && t < 26.55f))
        {
            shot = t < 16.6f ? 4 : 6;
            hud = true;
            cam = matchCamera(float(simulationTime(elapsed) * kTickRate - tick));
        }
        else if (t < 20.12f)
        {
            shot = 5;
            float k = (t - 16.6f) / 3.52f;
            cam = fly(lerp({44.f, 9.6f, -38.6f}, {56.4f, 6.6f, -40.2f}, k), {59.2f, 6.04f, -47.6f}, 64);
        }
        else if (t < float(finale))
        {
            shot = 7;
            float k = (t - 26.55f) / float(finale - 26.55);
            cam = fly(lerp({31.f, 9.32f, -50.5f}, {28.6f, 7.27f, -54.4f}, k),
                      lerp({23, 5.75f, -56.f}, {21.6f, 5.37f, -64.7f}, k), 67);
        }
        else
        {
            shot = 8;
            cam = menuCamera();
            if (lastShot != shot)
            {
                effects->clear();
            }
        }
        Vec3 eye{cam.position.x, cam.position.y, cam.position.z};
        Vec3 look{cam.target.x, cam.target.y, cam.target.z};
        audio->listen(eye, yawTowards(look - eye));
        if (simDt > 0)
        {
            footsteps(simDt);
        }

        BeginDrawing();
        ClearBackground(BLACK);
        auto frame = frameFor(cam, shot == 7 ? simDt : dt);
        frame.instantExposure = shot != lastShot;
        if (!hud)
        {
            frame.damage = 0;
            frame.local = -1;
            frame.viewModel = false;
            frame.scoped = false;
            frame.aimBlend = 0;
        }
        if (shot == 8)
        {
            frame.state = nullptr;
        }
        renderer->render(frame, *effects);
        if (hud)
        {
            auto info = hudFor(cam);
            info.demo = true;
            ui->draw(settings, &info);
        }
        ui->demoCard(shot == 8, !offline && t < 2.8f, map->arena);
        float fade = std::max({.0f, 1.f - t * 2.7f, 1.f - float(duration - t) * 2.12f});
        if (fade > 0)
        {
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, fade));
        }
        if (options.recordDemo || (!options.shots.empty() && (index % 30 == 0 || shot != lastShot)))
        {
            writeFrame(options, index);
        }
        EndDrawing();
        lastShot = shot;
        previous = elapsed;
        ++index;
        elapsed = offline ? double(index) / demoRate : elapsed + std::clamp(GetFrameTime(), .00001f, .075f);
    }
    audio->onCue = {};
    leave();
    debug = wasDebug;
    time = menuTime;
    return closed;
}
} // namespace lb::client
