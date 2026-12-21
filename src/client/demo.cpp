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
    std::vector<gfx::TimedCue> cues;
    if (options.recordDemo)
    {
        binaryOutput();
        if (!options.shots.empty())
        {
            std::filesystem::create_directories(options.shots);
        }
        audio->onCue = [&](gfx::Cue cue, float volume, float pan, float pitch) {
            if (options.shots.empty())
            {
                std::fprintf(stderr, "S %d %d %.5f %.5f %.5f\n", index, int(cue), volume, pan, pitch);
            }
            else
            {
                cues.push_back({index, cue, volume, pan, pitch});
            }
        };
    }
    else if (!options.shots.empty())
    {
        std::filesystem::create_directories(options.shots);
    }

    const bool city = heistArena(map->arena);
    auto game = std::make_unique<HostSession>(map,
                                              GameSettings{.bots = city ? capacity(GameMode::Heist, map->arena) - 1 : 6,
                                                           .difficulty = ai::Difficulty::Medium,
                                                           .fragLimit = 30,
                                                           .mode = city ? GameMode::Heist : GameMode::Classic},
                                              "Piloto", false);
    ai::NavGraph graph(*map);
    const bool vertical = map->arena == Arena::Vertice;
    // Deterministic playthroughs. Vértice follows a portal crossing and
    // a launch, Landing follows a route from CT to the central stairs and A.
    ai::Bot pilot(game->localSlot(), ai::Difficulty::Nightmare, graph, vertical ? 6 : 108);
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
        blendView(float(simulationTime(elapsed) * kTickRate - tick));
        const Fighter &f = drawn().fighters[0];
        yaw = f.yaw;
        pitch = f.pitch;
        aimBlend += ((f.aiming ? 1.f : 0.f) - aimBlend) * std::min(1.f, simDt * 14);
        int shot = 0;
        bool hud = false;
        Camera3D cam{};
        if (city && t < 4.2f)
        {
            float k = t / 4.2f;
            cam = fly(lerp({-104, 46, 84}, {-70, 27, 74}, k), lerp({0, 14, 0}, {0, 6, 8}, k), 58);
        }
        else if (city && t < 7.4f)
        {
            shot = 1;
            float k = (t - 4.2f) / 3.2f;
            cam = fly(lerp({40, 6, 42}, {30, 9, 24}, k), {2, 9, 4}, 64);
        }
        else if (city && t < 10.2f)
        {
            shot = 2;
            float k = (t - 7.4f) / 2.8f;
            Vec3 look = drawn().match.heist.loot[0].position + Vec3{0, 2, 0};
            cam = fly(lerp({3, 21, 6}, {-3, 20, 7}, k), look, 60);
        }
        else if (city && t < float(finale))
        {
            shot = 3;
            hud = true;
            cam = matchCamera(float(simulationTime(elapsed) * kTickRate - tick));
            const auto &pilot = drawn().fighters[size_t(session->localSlot())];
            if (!pilot.alive() && pilot.respawn < heist::respawn - 1.2f)
            {
                // Meanwhile, the fight from the roof of the tower.
                shot = 2;
                hud = false;
                const auto &loot = drawn().match.heist.loot[0];
                Vec3 look = (loot.carrier >= 0 ? drawn().fighters[size_t(loot.carrier)].motor.position : loot.position);
                Vec3 side = look.flat().normalized();
                cam = fly(side * 7.5f + Vec3{0, 22, 0}, look + Vec3{0, 2, 0}, 50);
            }
        }
        else if (vertical && t < 3.35f)
        {
            float k = t / 3.35f;
            cam = fly(lerp({-65, 12, 53}, {-42, 31, 42}, k), lerp({0, 29, 0}, {1, 24, 1}, k), 62);
        }
        else if (vertical && t < 6.12f)
        {
            shot = 1;
            float k = (t - 3.35f) / 2.77f;
            cam = fly(lerp({-18, 2, 20}, {-12, 3, 18.3f}, k), {0, 5, 0}, 63);
        }
        else if (vertical && t < 8.5f)
        {
            shot = 2;
            float k = (t - 6.12f) / 2.38f;
            cam = fly(lerp({20.2f, 3.8f, 24.5f}, {14.5f, 2.4f, 25}, k), {17, 2.7f, 32}, 56);
        }
        else if (vertical && t < 11.17f)
        {
            shot = 3;
            float k = (t - 8.5f) / 2.67f;
            cam = fly(lerp({30, 29, 16}, {33.2f, 26.8f, 11.3f}, k), {36, 26.1f, 7}, 59);
        }
        else if (vertical && t < float(finale))
        {
            if (t < 15.65f || (t > 17.15f && t < 22.69f) || (t > 24.79f && t < 26.55f))
            {
                shot = t < 15.65f ? 4 : t < 22.69f ? 6 : 10;
                hud = true;
                cam = matchCamera(float(simulationTime(elapsed) * kTickRate - tick));
            }
            else if (t <= 17.15f)
            {
                shot = 5;
                float k = (t - 15.65f) / 1.5f;
                cam = fly(lerp({33, 30, -14}, {22, 27, -15}, k), f.chest(), 54);
            }
            else if (t <= 24.79f)
            {
                shot = 9;
                Vec3 chest = f.chest();
                float k = (t - 22.69f) / 2.1f;
                Vec3 offset = lerp({6.6f, 1, -1}, {3, 1, -7}, k);
                cam = fly(chest + offset, chest, 61);
            }
            else
            {
                shot = 7;
                float k = (t - 26.55f) / float(finale - 26.55);
                // The runner on the diagonal ramp becomes a Bullet body.
                // Keep following its chest as it slides away from the contact.
                auto &runner = drawn().fighters[1];
                Vec3 lead = renderer->followBody(1, runner.chest());
                Vec3 offset = lerp({7.3f, 1.5f, -5.3f}, {6.2f, 3.9f, .8f}, k);
                cam = fly(lead + offset, lead, 50);
            }
        }
        else if (t < 3.35f)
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
            cam = fly(lerp({55.8f, 4.7f, -37.4f}, {62.7f, 4.03f, -40.5f}, k), {74.3f, 8.f, -49.5f}, 61);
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
            cam = fly(lerp({55, 6, -74}, {47, 5, -77}, k), lerp({43, 1, -70}, {29, 6, -72}, k), 56);
        }
        else if (t < float(finale))
        {
            shot = 7;
            float k = (t - 26.55f) / float(finale - 26.55);
            float tracking = std::clamp((k - .38f) * 1.62f, 0.f, 1.f);
            cam = fly(lerp({50, 7, -24}, {49, 6.5f, -28}, k), lerp({44, 6, -18}, {51.5f, 5.5f, -19}, tracking), 62);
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
    if (options.recordDemo && !options.shots.empty())
    {
        gfx::mixDemo(assets, options.shots / "demo.wav", cues, index, demoRate, vertical);
    }
    leave();
    debug = wasDebug;
    time = menuTime;
    return closed;
}
} // namespace lb::client
