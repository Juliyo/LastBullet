#include "client/ui.hpp"
#include "client/effects.hpp"
#include "client/shaders.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <rlgl.h>
#include <stdexcept>

namespace lb::client
{
namespace
{
using std::string;
constexpr Color dark{7, 13, 31, 255}, panel{13, 23, 48, 239}, line{116, 143, 190, 88}, muted{179, 199, 227, 255},
    red{255, 117, 99, 255}, cyan{94, 243, 255, 255}, amber{255, 185, 67, 255}, violet{192, 150, 255, 255},
    lime{210, 244, 56, 255};
// Team colours of the original soldiers (azul, naranja, amarillo, verde) and extras.
constexpr Color kColors[8] = {{64, 120, 255, 255}, {255, 128, 40, 255},  {255, 214, 64, 255}, {90, 220, 110, 255},
                              {240, 70, 60, 255},  {200, 100, 255, 255}, {80, 230, 240, 255}, {255, 110, 200, 255}};
Color pilotColor(const WorldState &s, int slot)
{
    return kColors[s.fighters[size_t(slot)].skin % std::size(kColors)];
}
Color squadColor(int squad)
{
    return kColors[heist::skins[size_t(squad)]];
}
// Floors of 8 m with a plan each; zero for a single one.
int floorsOf(const MapData &map)
{
    return map.arena == Arena::Vertice ? 5 : map.arena == Arena::Distrito ? 3 : 0;
}
constexpr const char *kDifficulties[] = {"Fácil", "Media", "Difícil", "Pesadilla"};
// Weapon icons inside LastBulletHUD2.png (pistol, assault, sniper, rocket launcher).
constexpr Rectangle kIcons[] = {{1787, 591, 90, 64}, {1729, 727, 158, 68}, {1719, 801, 168, 57}, {1733, 661, 152, 58}};

Font loadFont(const std::filesystem::path &file)
{
    std::vector<int> glyphs;
    for (int i = 32; i < 127; i++)
    {
        glyphs.push_back(i);
    }
    for (int i : {161, 176, 191, 193, 201, 205, 211, 218, 209, 220, 225, 233, 237, 243, 250, 241, 252})
    {
        glyphs.push_back(i);
    }
    Font f = LoadFontEx(file.string().c_str(), 64, glyphs.data(), int(glyphs.size()));
    if (!IsFontValid(f))
    {
        throw std::runtime_error("Falta la fuente " + file.string());
    }
    GenTextureMipmaps(&f.texture);
    SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    return f;
}
Texture loadTexture(const std::filesystem::path &file)
{
    Texture t = LoadTexture(file.string().c_str());
    if (!IsTextureValid(t))
    {
        throw std::runtime_error("Falta " + file.string());
    }
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

struct Canvas
{
    Font heading, body;
    float scale = std::max(.01f, std::min(float(GetScreenWidth()) / 1280.f, float(GetScreenHeight()) / 720.f));
    float dx = (float(GetScreenWidth()) / scale - 1280) * .5f, dy = (float(GetScreenHeight()) / scale - 720) * .5f;
    Vector2 mouse{float(GetMouseX()) / scale - dx, float(GetMouseY()) / scale - dy};
    bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool hand = false;
    Canvas(Font a, Font b) : heading(a), body(b)
    {
        BeginMode2D({{dx * scale, dy * scale}, {0, 0}, 0, scale});
    }
    ~Canvas()
    {
        EndMode2D();
        if (!IsCursorHidden())
        {
            SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        }
    }
    Vector2 project(Vector2 screen) const
    {
        return {screen.x / scale - dx, screen.y / scale - dy};
    }
    void rect(float x, float y, float w, float h, Color c)
    {
        DrawRectangleRec({x, y, w, h}, c);
    }
    void dim(Color color)
    {
        rect(-dx, -dy, 1280 + 2 * dx, 720 + 2 * dy, color);
    }
    float width(const string &s, float size, bool big = false, float spacing = .4f)
    {
        return MeasureTextEx(big ? heading : body, s.c_str(), size, spacing).x;
    }
    void text(const string &s, float x, float y, float size, Color color = WHITE, float align = 0, bool big = false,
              float spacing = .4f)
    {
        Font f = big ? heading : body;
        float w = MeasureTextEx(f, s.c_str(), size, spacing).x;
        DrawTextEx(f, s.c_str(), {x - w * align, y - size * .5f}, size, spacing, color);
    }
    bool hover(Rectangle r)
    {
        bool over = CheckCollisionPointRec(mouse, r);
        hand |= over;
        return over;
    }
    bool button(const string &s, float x, float y, float w, float h, bool primary = false, bool compact = false)
    {
        Rectangle r{x, y, w, h};
        bool over = hover(r);
        Color bg = primary ? (over ? WHITE : cyan) : (over ? Color{39, 63, 97, 253} : panel);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, 1, over || primary ? cyan : line);
        if (!compact)
        {
            rect(x, y, 4, h, primary ? WHITE : over ? cyan : Color{92, 107, 163, 255});
            text(s, x + 24, y + h / 2 - 1, 26, primary ? dark : WHITE, 0, true, .9f);
            Color arrow = primary ? dark : cyan;
            float a = x + w - 32, b = y + h * .5f;
            DrawLineEx({a - 4, b - 6}, {a + 3, b}, 2, arrow);
            DrawLineEx({a + 3, b}, {a - 4, b + 6}, 2, arrow);
        }
        else
        {
            text(s, x + w / 2, y + h / 2 - 1, 21, primary ? dark : WHITE, .5f, true);
        }
        return over && click;
    }
    void stepper(const string &label, const string &value, int &number, int low, int high, float y, int step = 1)
    {
        text(label, 80, y, 22, muted);
        if (button("-", 298, y - 19, 40, 38, false, true))
        {
            number = std::max(low, number - step);
        }
        text(value, 413, y, 22, WHITE, .5f);
        if (button("+", 488, y - 19, 40, 38, false, true))
        {
            number = std::min(high, number + step);
        }
    }
};

// Upper case titles in the heading font.
string modeBanner(GameMode mode)
{
    return mode == GameMode::Heist     ? "ATRACO"
           : mode == GameMode::Core    ? "NÚCLEO"
           : mode == GameMode::Arsenal ? "ARSENAL"
                                       : "DEATH MATCH";
}
string goalText(const MatchState &m)
{
    if (m.mode == GameMode::Heist)
    {
        return money(m.goal());
    }
    return std::to_string(m.goal()) + (m.mode == GameMode::Core ? " PUNTOS" : " BAJAS");
}

// Where the core is for the HUD: the carrier is interpolated, the state of
// the match is not.
Vec3 corePosition(const WorldState &s)
{
    const auto &c = s.match.core;
    return c.carrier >= 0 ? s.fighters[size_t(c.carrier)].motor.position : c.position;
}

struct Marker
{
    Vec3 target;
    Color tone;
    string label; // empty: the distance
    bool solid = false;
    float strength = 1; // opacity
    float size = 11;
    float near = 8; // hidden closer than this: the thing itself is enough
};

// Screen marker of a place, visible through walls. Out of view it slides
// along the border, with an arrow towards the shortest turn.
void worldMarker(Canvas &c, const HudInfo &h, const Marker &m)
{
    const Vec3 target = m.target;
    Vec3 eye{h.camera.position.x, h.camera.position.y, h.camera.position.z};
    Vec3 fwd = (Vec3{h.camera.target.x, h.camera.target.y, h.camera.target.z} - eye).normalized();
    Vec3 right = fwd.cross({h.camera.up.x, h.camera.up.y, h.camera.up.z}).normalized(), up = right.cross(fwd);
    Vec3 d = target - eye;
    float depth = d.dot(fwd), focal = 360.f / std::tan(radians(h.camera.fovy) * .5f);
    if (c.dy > 0)
    {
        focal *= (720 + 2 * c.dy) / 720; // fovy spans the whole window
    }
    float px = d.dot(right), py = -d.dot(up);
    Vector2 at;
    const float halfX = 640 + c.dx - 64, top = -(360 + c.dy) + 148, bottom = 360 + c.dy - 170;
    bool outside = depth < .5f;
    if (!outside)
    {
        at = {px / depth * focal, py / depth * focal};
        outside = std::abs(at.x) > halfX || at.y < top || at.y > bottom;
    }
    if (outside)
    {
        // Behind the camera only the side matters, not a mirrored height.
        Vector2 dir{px, depth < .5f ? 0.f : py};
        if (depth < .5f && std::abs(px) < .01f)
        {
            dir.x = 1;
        }
        float k = 1e9f;
        if (std::abs(dir.x) > 1e-4f)
        {
            k = std::min(k, halfX / std::abs(dir.x));
        }
        if (std::abs(dir.y) > 1e-4f)
        {
            k = std::min(k, (dir.y > 0 ? bottom : -top) / std::abs(dir.y));
        }
        at = {dir.x * k, std::clamp(dir.y * k, top, bottom)};
    }
    at = {at.x + 640, at.y + 360};
    // Up close keep the crosshair clear.
    float alpha = outside ? 1.f : std::clamp((d.length() - m.near) / 8, 0.f, 1.f);
    if (alpha <= 0)
    {
        return;
    }
    Color mark = Fade(m.tone, m.strength * alpha);
    float size = m.size;
    DrawPoly(at, 4, size + 4, 0, Fade(dark, .82f * alpha));
    DrawPolyLinesEx(at, 4, size + 2, 0, 2.5f, mark);
    if (m.solid)
    {
        DrawPoly(at, 4, size - 4, 0, mark);
    }
    if (outside)
    {
        Vector2 dir{at.x - 640, at.y - 360};
        float l = std::max(1.f, std::sqrt(dir.x * dir.x + dir.y * dir.y));
        dir = {dir.x / l, dir.y / l};
        Vector2 tip{at.x + dir.x * 28, at.y + dir.y * 28}, base{at.x + dir.x * 18, at.y + dir.y * 18};
        Vector2 side{-dir.y * 8, dir.x * 8};
        DrawTriangle(tip, {base.x - side.x, base.y - side.y}, {base.x + side.x, base.y + side.y}, mark);
    }
    string label = m.label.empty() ? std::to_string(int(d.length())) + " m" : m.label;
    float w = c.width(label, 16, true) + 12;
    c.rect(at.x - w / 2, at.y + 19, w, 20, Fade(dark, .78f * alpha));
    c.text(label, at.x, at.y + 29, 16, Fade(WHITE, alpha), .5f, true);
}

string seconds(int ticks)
{
    return std::to_string(int(std::ceil(float(ticks) / kTickRate))) + " s";
}

void coreMarker(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &core = s.match.core;
    if (s.match.phase != Phase::Playing || s.match.carrying(h.local))
    {
        return;
    }
    const bool charging = core.status == CoreStatus::Charging, held = core.carrier >= 0;
    worldMarker(c, h,
                {corePosition(s) + Vec3{0, held ? 6.4f : 3.4f, 0}, gfx::coreColor(core.heatRatio()),
                 charging ? seconds(core.timer) : string(), held, charging ? .55f : 1.f,
                 11 + (held ? 2.5f * std::sin(h.time * (5 + 14 * core.heatRatio())) : 0.f)});
}

constexpr Color gold{255, 196, 70, 255}, mint{70, 255, 170, 255};

Vec3 lootPosition(const WorldState &s)
{
    const auto &l = s.match.heist;
    return l.carrier >= 0 ? s.fighters[size_t(l.carrier)].motor.position : l.position;
}

// The vault, the loot or the stations, and the fallen of the own squad.
void heistMarkers(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &l = s.match.heist;
    const int squad = s.fighters[size_t(h.local)].squad;
    if (s.match.phase != Phase::Playing)
    {
        return;
    }
    const Vec3 above{0, 4.4f, 0};
    auto stations = [&](bool main) {
        for (int i : l.station)
        {
            worldMarker(
                c, h,
                {h.map->stations[size_t(i)].position + above, mint, "", main, main ? 1.f : .5f, main ? 11.f : 7.f});
        }
    };
    switch (l.status)
    {
    case LootStatus::Waiting:
    case LootStatus::Locked:
        worldMarker(c, h,
                    {h.map->vaults[l.vault].position + above, gold,
                     l.status == LootStatus::Waiting ? seconds(l.timer) : string(), l.status == LootStatus::Locked,
                     l.status == LootStatus::Waiting ? .55f : 1.f});
        break;
    case LootStatus::Loose:
        worldMarker(c, h, {l.position + Vec3{0, 2, 0}, gold, "", true, 1, 12, 5});
        stations(false);
        break;
    case LootStatus::Carried: {
        bool ours = s.fighters[size_t(l.carrier)].squad == squad;
        stations(ours);
        if (l.carrier != h.local)
        {
            worldMarker(c, h,
                        {lootPosition(s) + Vec3{0, 6.4f, 0}, ours ? gold : pilotColor(s, l.carrier), "", true, 1,
                         12 + 2.f * std::sin(h.time * 6)});
        }
        break;
    }
    case LootStatus::Transfer:
        worldMarker(c, h,
                    {l.position + above, squadColor(l.owner), seconds(l.timer), true, 1,
                     l.owner == squad ? 11.f : 12 + 2.f * std::sin(h.time * 7), 4});
        break;
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = s.fighters[size_t(i)];
        if (f.active && !f.alive() && s.allied(h.local, i))
        {
            worldMarker(c, h, {f.motor.position + Vec3{0, 1.6f, 0}, red, "", true, .95f, 8, 3});
        }
    }
}

// The money of the three squads against the goal, and what is going on.
void heistPanel(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &l = s.match.heist;
    const int squad = s.fighters[size_t(h.local)].squad;
    constexpr float cell = 154;
    for (int i = 0; i < heist::squads; i++)
    {
        float x = 640 + (float(i) - 1.5f) * cell;
        Color tone = squadColor(i);
        bool own = i == squad;
        c.rect(x + 1, 19, cell - 2, 53, own ? Color{26, 47, 74, 226} : Fade(dark, .84f));
        c.text(own ? "TU ESCUADRA" : heist::names[i], x + 13, 32, 13, own ? WHITE : muted, 0, true, 1.2f);
        for (int n = 0, alive = s.members(i, true), all = s.members(i); n < all; n++)
        {
            c.rect(x + cell - 17 - float(n) * 8, 28, 5, 8, n < alive ? tone : Color{74, 86, 112, 220});
        }
        c.text(money(l.cash[size_t(i)]), x + 13, 53, 22, tone, 0, true);
        c.rect(x + 1, 69, cell - 2, 3, {60, 76, 108, 208});
        c.rect(x + 1, 69,
               (cell - 2) * std::clamp(float(l.cash[size_t(i)]) / float(std::max(1, s.match.goal())), 0.f, 1.f), 3,
               tone);
        if (l.status == LootStatus::Transfer && l.owner == i)
        {
            // What the running transfer would add.
            float from = std::clamp(float(l.cash[size_t(i)]) / float(s.match.goal()), 0.f, 1.f);
            float to = std::clamp(float(l.cash[size_t(i)] + heist::lootValue) / float(s.match.goal()), 0.f, 1.f);
            c.rect(x + 1 + (cell - 2) * from, 69, (cell - 2) * (to - from), 3,
                   Fade(WHITE, .45f + .35f * std::sin(h.time * 6)));
        }
    }
    string label, right;
    Color tone = gold;
    float progress = 0;
    bool urgent = false;
    switch (l.status)
    {
    case LootStatus::Waiting:
        label = "PRÓXIMA CAJA FUERTE";
        right = seconds(l.timer);
        break;
    case LootStatus::Locked:
        label = "ABRE LA CAJA FUERTE";
        right = money(heist::lootValue);
        break;
    case LootStatus::Loose:
        label = "BOTÍN SUELTO";
        right = seconds(l.timer);
        break;
    case LootStatus::Carried: {
        const auto &f = s.fighters[size_t(l.carrier)];
        bool ours = f.squad == squad;
        tone = pilotColor(s, l.carrier);
        label = l.carrier == h.local ? "LLÉVALO A UNA ESTACIÓN"
                : ours               ? "ESCOLTA A " + f.name
                                     : "QUITA EL BOTÍN A " + f.name;
        break;
    }
    case LootStatus::Transfer:
        tone = squadColor(l.owner);
        label = l.owner == squad ? "DEFIENDE LA TRANSFERENCIA" : "ROBA LA TRANSFERENCIA";
        right = seconds(l.timer);
        progress = 1 - float(l.timer) / heist::transferTicks;
        urgent = l.timer < 8 * kTickRate;
        break;
    }
    c.rect(464, 77, 352, 29, Fade(dark, .84f));
    c.rect(464, 77, 3, 29, tone);
    c.text(label, 480, 91, 16, urgent && std::sin(h.time * 12) > 0 ? amber : WHITE, 0, true, .8f);
    c.text(right, 804, 91, 17, tone, 1, true);
    if (progress > 0)
    {
        c.rect(464, 104, 352, 4, {60, 76, 108, 208});
        c.rect(464, 104, 352 * progress, 4, tone);
    }
}

// The other pilots of the squad, under the map.
void squadList(Canvas &c, const HudInfo &h, float y)
{
    const auto &s = *h.state;
    const float x = 27 - c.dx;
    y -= c.dy;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = s.fighters[size_t(i)];
        if (!f.active || !s.allied(h.local, i))
        {
            continue;
        }
        c.rect(x, y, 158, 34, Fade(dark, .84f));
        c.rect(x, y, 3, 34, pilotColor(s, i));
        c.text(f.name, x + 13, y + 13, 17, f.alive() ? WHITE : red);
        if (f.alive())
        {
            float life = std::clamp(float(f.health) / 100.f, 0.f, 1.f);
            c.rect(x + 13, y + 26, 133, 3, {64, 80, 113, 196});
            c.rect(x + 13, y + 26, 133 * life, 3, life < .35f ? red : lime);
            if (s.match.hauling(i))
            {
                DrawPoly({x + 143, y + 13}, 4, 6, 0, gold);
            }
        }
        else
        {
            c.text(std::to_string(int(std::ceil(f.respawn))) + " s", x + 147, y + 13, 16, red, 1, true);
        }
        y += 38;
    }
}

// What the use key does here, or how far along it is.
void heistPrompt(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &l = s.match.heist;
    const auto &me = s.fighters[size_t(h.local)];
    if (!me.alive() || s.match.phase != Phase::Playing)
    {
        return;
    }
    auto near = [&](Vec3 at, float reach) {
        Vec3 d = at - me.motor.position;
        return std::abs(d.y) < 3.2f && d.flat().length() < reach;
    };
    Task task = me.task;
    string who;
    if (task == Task::None && s.match.hauling(h.local))
    {
        return; // both hands full
    }
    for (int i = 0; i < kMaxPlayers && (task == Task::None || task == Task::Revive); i++)
    {
        const auto &f = s.fighters[size_t(i)];
        if (f.active && !f.alive() && s.allied(h.local, i) && near(f.motor.position, heist::reviveReach))
        {
            task = Task::Revive;
            who = f.name;
        }
    }
    if (task == Task::None && l.status == LootStatus::Locked && near(h.map->vaults[l.vault].position, heist::reach))
    {
        task = Task::Vault;
    }
    if (task == Task::None && l.status == LootStatus::Transfer && l.owner != me.squad && near(l.position, heist::reach))
    {
        task = Task::Station;
    }
    if (task == Task::None)
    {
        return;
    }
    string label = task == Task::Revive    ? "REANIMAR A " + who
                   : task == Task::Station ? "ROBAR LA TRANSFERENCIA"
                                           : "ABRIR LA CAJA FUERTE";
    Color tone = task == Task::Revive ? mint : gold;
    float done = me.task == Task::None ? 0.f : float(me.taskTicks) / float(taskDuration(me.task));
    float w = std::max(246.f, c.width(label, 18, true, .8f) + 84);
    float x = 640 - w / 2;
    c.rect(x, 432, w, 40, Fade(dark, .88f));
    c.rect(x + 9, 439, 26, 26, done > 0 ? tone : WHITE);
    c.text("E", x + 22, 451, 19, dark, .5f, true);
    c.text(label, x + 49, 451, 18, WHITE, 0, true, .8f);
    c.rect(x, 472, w, 4, {60, 76, 108, 208});
    c.rect(x, 472, w * std::clamp(done, 0.f, 1.f), 4, tone);
}

// Who has it, and how long until it goes off.
void corePanel(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &core = s.match.core;
    const bool mine = s.match.carrying(h.local);
    const float heat = core.heatRatio();
    Color tone = gfx::coreColor(heat);
    string label = "NÚCLEO LIBRE", right;
    if (core.status == CoreStatus::Charging)
    {
        label = "PRÓXIMO NÚCLEO";
        right = std::to_string(int(std::ceil(float(core.timer) / kTickRate))) + " s";
    }
    else if (core.status == CoreStatus::Loose)
    {
        label = "NÚCLEO SUELTO";
        right = std::to_string(int(std::ceil(float(core.timer) / kTickRate))) + " s";
    }
    else if (core.carrier >= 0)
    {
        label = mine ? "LLEVAS EL NÚCLEO" : "NÚCLEO    " + s.fighters[size_t(core.carrier)].name;
        right = std::to_string(int(std::ceil(float(core::overheat - core.heat) / kTickRate))) + " s";
    }
    c.rect(489, 77, 302, 29, Fade(dark, .84f));
    if (core.carrier >= 0)
    {
        c.rect(489, 77, 3, 29, pilotColor(s, core.carrier));
    }
    c.text(label, 503, 91, 16, mine ? tone : WHITE, 0, true, .8f);
    c.text(right, 779, 91, 17, core.carrier >= 0 ? tone : muted, 1, true);
    c.rect(489, 104, 302, 4, {60, 76, 108, 208});
    if (core.carrier >= 0)
    {
        c.rect(489, 104, 302 * heat, 4, tone);
        if (mine && heat > .55f)
        {
            string warn = "ELIMINA A ALGUIEN PARA ENFRIARLO";
            float w = c.width(warn, 17, true, .8f) + 28;
            c.rect(640 - w / 2, 115, w, 28, Fade(tone, .8f + .18f * std::sin(h.time * 8)));
            c.text(warn, 640, 129, 17, dark, .5f, true, .8f);
        }
    }
}

std::vector<int> ranking(const WorldState &s)
{
    std::vector<int> order;
    for (int n = 0; n < kMaxPlayers; n++)
    {
        if (s.fighters[size_t(n)].active)
        {
            order.push_back(n);
        }
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const auto &p = s.fighters[size_t(a)], &q = s.fighters[size_t(b)];
        if (s.match.mode == GameMode::Heist && p.squad != q.squad)
        {
            // By squads, the richest one first.
            int one = s.match.heist.cash[p.squad], other = s.match.heist.cash[q.squad];
            return one != other ? one > other : p.squad < q.squad;
        }
        return s.match.ahead(p, q);
    });
    return order;
}

void scoreboard(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    c.dim(Fade(dark, .6f));
    c.rect(230, 85, 820, 550, panel);
    c.rect(230, 85, 820, 3, cyan);
    const bool coreMode = s.match.mode == GameMode::Core, squads = s.match.mode == GameMode::Heist;
    string title = modeBanner(s.match.mode);
    if (s.match.phase == Phase::Intermission && s.match.winner >= 0)
    {
        const auto &best = s.fighters[size_t(s.match.winner)];
        title = "VICTORIA  /  " + (squads ? "ESCUADRA " + string(heist::names[best.squad]) : best.name);
    }
    c.text(title, 267, 137, 33, cyan, 0, true);
    c.text(string(arenaTitle(h.map->arena)) + "    /    " + goalText(s.match), 1012, 137, 18, muted, 1);
    c.text("NOMBRE", 295, 202, 18, muted);
    c.text("BAJAS", 702, 202, 18, muted, 1);
    c.text("MUERTES", 855, 202, 18, muted, 1);
    c.text(squads ? "ESCUADRA" : coreMode ? "PUNTOS" : "SCORE", 1009, 202, 18, muted, 1);
    float y = squads ? 236.f : 242.f;
    int shown = -1;
    for (int n : ranking(s))
    {
        const auto &p = s.fighters[size_t(n)];
        Color color = n == h.local ? cyan : WHITE;
        if (squads && shown >= 0 && shown != p.squad)
        {
            y += 8;
        }
        const bool leads = shown != p.squad;
        shown = p.squad;
        c.rect(262, y - 18, 754, 36, n == h.local ? Color{36, 71, 93, 255} : Fade(dark, .55f));
        c.rect(262, y - 18, 5, 36, pilotColor(s, n));
        c.text(p.name, 295, y, 22, color);
        if (p.bot)
        {
            string label = "IA";
            if (h.debug && h.session)
            {
                label += "  " + h.session->debugState(n);
            }
            c.text(label, 563, y, 17, muted);
        }
        c.text(std::to_string(p.kills), 702, y, 23, color, 1);
        c.text(std::to_string(p.deaths), 855, y, 23, color, 1);
        if (squads)
        {
            if (leads)
            {
                c.text(money(s.match.heist.cash[p.squad]), 1009, y, 22, squadColor(p.squad), 1, true);
            }
        }
        else
        {
            c.text(std::to_string(coreMode ? p.points : std::max(0, p.kills * 100 - p.deaths * 25)), 1009, y, 23, color,
                   1);
        }
        y += squads ? 37.f : 42.f;
    }
    c.text(s.match.phase == Phase::Intermission
               ? "Otra ronda en " + std::to_string(int(std::ceil(s.match.timer))) + " s"
               : "TAB    /    Volver a la partida",
           640, 599, 20, muted, .5f);
}

// Rasterize the walkable layer once. Top-down projections of complete boxes
// include the storage tanks and roofs, obscuring the routes under them.
Texture floorPlan(const MapData &map, int deck)
{
    constexpr int n = 384;
    const bool vertical = floorsOf(map) > 0;
    float lower = vertical ? (deck - 1) * 8.f - 4.1f : -6.f;
    float upper = vertical ? (deck - 1) * 8.f + 4.1f : 5.34f;
    float cut = vertical ? upper : 6.35f;
    const auto &bounds = map.bounds;
    float span = std::max(bounds.max.x - bounds.min.x, bounds.max.z - bounds.min.z);
    const float unit = span / n;
    std::vector<float> level(n * n, -100);
    for (const auto &p : map.props)
    {
        const auto &h = p.colliderHalf;
        if (std::min({h.x, h.y, h.z}) < .005f)
        {
            continue;
        }
        Vec3 axes[3] = {p.basis.column(0), p.basis.column(1), p.basis.column(2)};
        float half[3] = {h.x, h.y, h.z};
        Vec3 ext{};
        for (int i = 0; i < 3; i++)
        {
            auto a = axes[i];
            ext += Vec3{std::abs(a.x), std::abs(a.y), std::abs(a.z)} * half[i];
        }
        // The highest Landing walkway is at 4.94, the lowest is underground.
        if (p.colliderCenter.y - ext.y > cut)
        {
            continue;
        }
        auto pixel = [unit](float d) { return std::clamp(int(d / unit), 0, n - 1); };
        Vec3 min = p.colliderCenter - ext - bounds.min, max = p.colliderCenter + ext - bounds.min;
        for (int z = pixel(min.z); z <= pixel(max.z); z++)
        {
            for (int x = pixel(min.x); x <= pixel(max.x); x++)
            {
                Vec3 offset =
                    Vec3{bounds.min.x + (x + .5f) * unit, 0, bounds.min.z + (z + .5f) * unit} - p.colliderCenter;
                float lo = -100, hi = 100;
                for (int i = 0; i < 3; i++)
                {
                    float b = axes[i].dot(offset), a = axes[i].y;
                    if (std::abs(a) < .00001f)
                    {
                        if (std::abs(b) > half[i])
                        {
                            hi = -101;
                            break;
                        }
                        continue;
                    }
                    float t0 = (-half[i] - b) / a, t1 = (half[i] - b) / a;
                    lo = std::max(lo, std::min(t0, t1));
                    hi = std::min(hi, std::max(t0, t1));
                }
                if (hi >= lo && lo < cut)
                {
                    if (vertical && p.zone != "deck" && p.zone != "ramp")
                    {
                        hi = upper + 1;
                    }
                    level[z * n + x] = std::max(level[z * n + x], hi);
                }
            }
        }
    }
    Image image = GenImageColor(n, n, BLANK);
    auto floor = [&](int i) { return level[i] > lower && level[i] < upper; };
    for (int z = 2; z < n - 2; z++)
    {
        for (int x = 2; x < n - 2; x++)
        {
            int i = z * n + x;
            if (!floor(i))
            {
                continue;
            }
            bool edge = false, stair = false;
            for (int d : {-2, 2, -2 * n, 2 * n})
            {
                edge |= !floor(i + d);
                stair |= std::abs(level[i] - level[i + d]) > .79f;
            }
            float height = vertical ? (level[i] - lower) / (upper - lower) : std::clamp((level[i] + 1) / 6.f, 0.f, 1.f);
            Color color = ColorLerp({31, 54, 76, 255}, {75, 113, 144, 255}, height);
            if (stair)
            {
                color = {116, 156, 182, 255};
            }
            if (edge)
            {
                color = {184, 218, 237, 255};
            }
            ImageDrawPixel(&image, x, z, color);
        }
    }
    Texture plan = LoadTextureFromImage(image);
    UnloadImage(image);
    GenTextureMipmaps(&plan);
    SetTextureFilter(plan, TEXTURE_FILTER_TRILINEAR);
    return plan;
}

void minimap(Canvas &c, const HudInfo &h, Texture plan, int deck)
{
    const auto &map = *h.map;
    const float x0 = 35 - c.dx, y0 = 31 - c.dy, size = 142;
    float spanX = map.bounds.max.x - map.bounds.min.x, spanZ = map.bounds.max.z - map.bounds.min.z;
    float k = size / std::max(spanX, spanZ);
    auto to = [&](Vec3 p) { return Vector2{x0 + (p.x - map.bounds.min.x) * k, y0 + (p.z - map.bounds.min.z) * k}; };
    c.rect(x0 - 8, y0 - 8, size + 16, size + 16, Fade(dark, .88f));
    for (int i = 1; i <= 5; i++)
    {
        c.rect(x0 + i * size / 6, y0, 1, size, Fade(muted, .10f));
        c.rect(x0, y0 + i * size / 6, size, 1, Fade(muted, .10f));
    }
    DrawTexturePro(plan, {0, 0, float(plan.width), float(plan.height)}, {x0, y0, size, size}, {}, 0, WHITE);
    const auto &me = h.state->fighters[size_t(h.local)];
    Vector2 at = to(me.motor.position);
    Vector2 f{std::sin(me.yaw), -std::cos(me.yaw)}, r{-f.y, f.x};
    auto point = [&](float a, float b) { return Vector2{at.x + f.x * a + r.x * b, at.y + f.y * a + r.y * b}; };
    if (me.alive())
    {
        float base = me.yaw - kPi * .5f;
        float reach = std::min({28.f, at.x - (x0 - 6), x0 + size + 6 - at.x, at.y - (y0 - 6), y0 + size + 6 - at.y});
        if (reach > 3)
        {
            DrawCircleSector(at, reach, base * RAD2DEG - 39, base * RAD2DEG + 39, 15, Fade(cyan, .24f));
        }
    }
    if (deck)
    {
        c.rect(x0 - 8, y0 + size + 11, size + 16, 24, Fade(dark, .87f));
        c.text("NIVEL  0" + std::to_string(deck), x0 + 2, y0 + size + 23, 15, WHITE, 0, true, .7f);
        for (int i = 0, floors = floorsOf(map); i < floors; i++)
        {
            c.rect(x0 + size - 1 - float(floors - i) * 10, y0 + size + 20, 7, 6,
                   i == deck - 1 ? cyan : Fade(muted, .43f));
        }
        for (const auto &t : map.transits)
        {
            if (std::abs(t.entrance.y - (deck - 1) * 8.f) > 4.f)
            {
                continue;
            }
            auto p = to(t.entrance);
            DrawCircleV(p, 5.1f, dark);
            if (t.kind == TransitKind::Portal)
            {
                DrawRing(p, 2.4f, 4.2f, 0, 360, 18, {215, 118, 255, 255});
            }
            else
            {
                for (int j : {0, 3})
                {
                    for (int s : {-1, 1})
                    {
                        DrawLineEx({p.x + 3.45f * s, p.y + .5f + j}, {p.x, p.y - 3.f + j}, 1.7f, {63, 255, 217, 255});
                    }
                }
            }
        }
    }
    for (size_t n = 0; n < map.pickups.size() && n < h.state->pickups.size(); n++)
    {
        const auto &spot = map.pickups[n];
        if (deck && std::abs(spot.position.y - (deck - 1) * 8.f) > 4.f)
        {
            continue;
        }
        Vector2 centre = to(spot.position);
        bool charge = h.state->match.mode == GameMode::Arsenal && spot.kind != PickupKind::Health;
        Color colour = gfx::pickupColor(charge ? PickupKind::Assault : spot.kind);
        bool ready = h.state->pickups[n].available();
        DrawCircleV(centre, 4.2f, dark);
        if (!ready)
        {
            float t = 1 - h.state->pickups[n].respawn / pickupRespawnTime(spot.kind);
            DrawRing(centre, 2.1f, 3.55f, -90, -90 + std::max(.1f, 360 * t), 18, Fade(colour, .83f));
        }
        else if (spot.kind == PickupKind::Health)
        {
            c.rect(centre.x - 3.1f, centre.y - 1, 6.2f, 2, colour);
            c.rect(centre.x - 1, centre.y - 3.1f, 2, 6.2f, colour);
        }
        else
        {
            DrawPoly(centre, 4, 3.55f, 0, colour);
        }
    }
    if (h.state->match.mode == GameMode::Core && !h.state->match.carrying(h.local))
    {
        const auto &core = h.state->match.core;
        Vec3 where = corePosition(*h.state);
        Vector2 centre = to(where);
        centre.x = std::clamp(centre.x, x0, x0 + size);
        centre.y = std::clamp(centre.y, y0, y0 + size);
        bool here = !deck || std::abs(where.y - (deck - 1) * 8.f) <= 4.f;
        Color tone = Fade(gfx::coreColor(core.heatRatio()), core.status == CoreStatus::Charging ? .5f : 1.f);
        float k = h.time * 1.1f - std::floor(h.time * 1.1f);
        DrawRing(centre, 4 + 8 * k, 5.4f + 8 * k, 0, 360, 24, Fade(tone, (1 - k) * .8f));
        DrawPoly(centre, 4, 6.8f, 0, dark);
        if (here)
        {
            DrawPoly(centre, 4, 5.4f, 0, tone);
        }
        else
        {
            // On another level: hollow, with a tick above or below.
            DrawPolyLinesEx(centre, 4, 5.4f, 0, 1.8f, tone);
            c.rect(centre.x - 4, centre.y + (where.y > me.motor.position.y ? -11.f : 9.f), 8, 2, tone);
        }
    }
    if (h.state->match.mode == GameMode::Heist)
    {
        const auto &s = *h.state;
        const auto &l = s.match.heist;
        auto spot = [&](Vec3 where, Color tone, float r, bool solid) {
            Vector2 q = to(where);
            DrawPoly(q, 4, r + 1.6f, 0, dark);
            solid ? DrawPoly(q, 4, r, 0, tone) : DrawPolyLinesEx(q, 4, r, 0, 1.8f, tone);
            if (float rise = where.y - me.motor.position.y; std::abs(rise) > 4)
            {
                c.rect(q.x - 4, q.y + (rise > 0 ? -r - 4 : r + 2), 8, 2, tone);
            }
        };
        for (int i = 0; i < kMaxPlayers; i++)
        {
            if (const auto &f = s.fighters[size_t(i)]; f.active && s.allied(h.local, i))
            {
                Vector2 q = to(f.motor.position);
                DrawCircleV(q, 4.6f, dark);
                DrawCircleV(q, 3.3f, f.alive() ? pilotColor(s, i) : red);
            }
        }
        if (l.status == LootStatus::Loose || l.status == LootStatus::Carried)
        {
            for (int i : l.station)
            {
                spot(map.stations[size_t(i)].position, mint, 5, false);
            }
        }
        Vec3 where = l.status <= LootStatus::Locked ? map.vaults[l.vault].position : lootPosition(s);
        Color tone = l.status == LootStatus::Transfer ? squadColor(l.owner) : gold;
        if (l.status != LootStatus::Waiting)
        {
            float wave = h.time * 1.1f - std::floor(h.time * 1.1f);
            DrawRing(to(where), 4 + 8 * wave, 5.4f + 8 * wave, 0, 360, 24, Fade(tone, (1 - wave) * .8f));
        }
        spot(where, tone, 5.4f, l.status != LootStatus::Waiting);
    }
    DrawTriangle(point(9, 0), point(-6, -6), point(-6, 6), dark);
    DrawTriangle(point(7, 0), point(-4, -4.4f), point(-4, 4.4f), me.alive() ? cyan : red);
    DrawRectangleLinesEx({x0 - 8, y0 - 8, size + 16, size + 16}, 1, line);
    c.rect(x0 - 8, y0 - 8, 27, 2, cyan);
    c.rect(x0 - 8, y0 - 8, 2, 15, cyan);
    c.rect(x0 + size - 19, y0 + size + 6, 27, 2, violet);
    c.rect(x0 + size + 6, y0 + size - 7, 2, 15, violet);
}

void inGame(Canvas &c, const HudInfo &h, Texture hud, Texture scope)
{
    const auto &s = *h.state;
    const auto &p = s.fighters[size_t(h.local)];
    const auto &arsenal = p.arsenal;
    if (h.scoped && p.alive())
    {
        float w = std::max(1280 + 2 * c.dx, (720 + 2 * c.dy) * 16 / 9);
        DrawTexturePro(scope, {0, 0, float(scope.width), float(scope.height)},
                       {640 - w / 2, 360 - w * 9 / 32, w, w * 9 / 16}, {}, 0, WHITE);
    }
    if (h.hurt > 0)
    {
        Color hurt = Fade(RED, std::min(1.f, h.hurt * 1.2f));
        DrawRectangleGradientV(int(-c.dx), int(-c.dy), int(1280 + 2 * c.dx), 150, hurt, BLANK);
        DrawRectangleGradientV(int(-c.dx), int(570 + c.dy), int(1280 + 2 * c.dx), 150, BLANK, hurt);
    }
    // Name tags of visible fighters.
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &q = s.fighters[size_t(i)];
        if (!q.alive() || i == h.local || h.scoped)
        {
            continue;
        }
        Vec3 d = q.eye() - p.eye();
        float dist = d.length();
        const bool mate = s.allied(h.local, i);
        if (d.dot(forwardFrom(p.yaw, p.pitch)) <= 0 || (dist > 35 && !mate) ||
            (!mate && h.physics && !h.physics->lineOfSight(p.eye(), q.eye())))
        {
            continue;
        }
        Vector2 at =
            c.project(GetWorldToScreen({q.motor.position.x, q.motor.position.y + 4.4f, q.motor.position.z}, h.camera));
        if (at.x < 0 || at.x > 1280 || at.y < 75 || at.y > 600)
        {
            continue;
        }
        string label = q.name;
        if (h.debug && h.session && q.bot)
        {
            label += "  [" + h.session->debugState(i) + "]";
        }
        float w = c.width(label, 17) + 18;
        c.rect(at.x - w / 2, at.y - 11, w, 23, Fade(dark, .75f));
        // Health bar in the fighter's colour, over a dim track.
        float life = std::clamp(float(q.health) / 100.f, 0.f, 1.f);
        c.rect(at.x - w / 2, at.y + 11, w, 3, Fade(BLACK, .55f));
        c.rect(at.x - w / 2, at.y + 11, w * life, 3, life < .35f ? red : pilotColor(s, i));
        c.text(label, at.x, at.y, 17, q.protection > 0 ? cyan : mate ? pilotColor(s, i) : WHITE, .5f);
    }
    const bool squads = s.match.mode == GameMode::Heist;
    if (squads)
    {
        heistMarkers(c, h);
    }
    if (s.match.mode == GameMode::Core)
    {
        coreMarker(c, h);
    }
    // Crosshair: the gap follows the current spread.
    if (p.alive() && s.match.phase == Phase::Playing && !h.scoped)
    {
        float gap = 5 + h.spread;
        for (int i = 0; i < 4; i++)
        {
            float a = float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            Vector2 start{640 + gap * d.x, 360 + gap * d.y}, end{start.x + 8 * d.x, start.y + 8 * d.y};
            DrawLineEx(start, end, 4, Fade(dark, .64f));
            DrawLineEx(start, end, 2, WHITE);
        }
        DrawCircle(640, 360, 1.8f, cyan);
    }
    const auto &feedback = h.feedback;
    float killAge = h.time - feedback.killTime;
    float damageAge = h.time - feedback.damageTime;
    if (p.alive() && h.hitMarker > 0)
    {
        bool confirmed = killAge < .32f;
        float gap = 6 + 14 * std::pow(std::clamp(h.hitMarker * 4, 0.f, 1.f), 3.f);
        Color mark = Fade(confirmed ? amber : WHITE, std::min(1.f, h.hitMarker * 6));
        for (int i = 0; i < 4; i++)
        {
            float a = kPi / 4 + float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            Vector2 start{640 + gap * d.x, 360 + gap * d.y}, end{start.x + 9 * d.x, start.y + 9 * d.y};
            DrawLineEx(start, end, 5, Fade(dark, .6f));
            DrawLineEx(start, end, confirmed ? 3.5f : 2.f, mark);
        }
    }
    if (p.alive() && damageAge < .87f)
    {
        // Keep the marker pointing at the source when the player turns.
        float angle = wrapAngle(feedback.damageYaw - p.yaw) - kPi * .5f;
        float degrees = angle * RAD2DEG;
        float alpha = std::min(1.f, (.87f - damageAge) * 2);
        float radius = 83 + std::exp(-damageAge * 19) * 19;
        DrawRing({640, 360}, radius - 1, radius + 6, degrees - 24, degrees + 24, 22, Fade(dark, alpha * .67f));
        DrawRing({640, 360}, radius, radius + 4, degrees - 23, degrees + 23, 22, Fade(red, alpha));
        DrawRing({640, 360}, radius + 5, radius + 9, degrees - 7, degrees + 7, 9, Fade(amber, alpha));
    }

    int rank = 1;
    for (const auto &q : s.fighters)
    {
        if (q.active && s.match.ahead(q, p))
        {
            ++rank;
        }
    }
    // Keep the rank, frag and skull pictograms from the 2017 atlas.
    const bool coreMode = s.match.mode == GameMode::Core;
    float limit = float(std::max(1, s.match.goal()));
    float progress = std::clamp(float(s.match.score(p)) / limit, 0.f, 1.f);
    rlPushMatrix();
    rlTranslatef(0, -c.dy, 0);
    if (squads)
    {
        heistPanel(c, h);
    }
    else
    {
        c.rect(489, 19, 302, 53, Fade(dark, .84f));
        c.rect(575, 29, 1, 29, line);
        c.rect(704, 29, 1, 29, line);
        c.rect(489, 69, 302, 3, {60, 76, 108, 208});
        if (progress > 0)
        {
            c.rect(489, 69, 302 * progress, 3, cyan);
        }
        DrawTexturePro(hud, {822, 50, 59, 46}, {505, 34, 27, 21}, {}, 0, WHITE);
        DrawTexturePro(hud, {971, 46, 61, 55}, {590, 31, 29, 26}, {}, 0, WHITE);
        DrawTexturePro(hud, {1120, 45, 56, 54}, {721, 31, 26, 25}, {}, 0, WHITE);
        c.text(std::to_string(rank), 551, 44, 26, WHITE, .5f, true);
        if (coreMode)
        {
            // Three digits on each side need the room of the pictogram.
            c.text(std::to_string(s.match.score(p)), 657, 44, s.match.score(p) > 99 ? 22 : 27,
                   killAge < .35f ? amber : WHITE, 1, true);
            c.text("/" + std::to_string(s.match.goal()), 661, 46, 17, muted, 0, true);
            corePanel(c, h);
        }
        else
        {
            c.text(std::to_string(p.kills), 650, 44, 31, killAge < .35f ? amber : WHITE, 1, true);
            c.text("/ " + std::to_string(s.match.fragLimit), 658, 46, 18, muted, 0, true);
        }
        c.text(std::to_string(p.deaths), 765, 44, 26, WHITE, .5f, true);
    }
    rlTranslatef(c.dx, 0, 0);
    c.rect(1154, 22, 98, 27, Fade(dark, .78f));
    c.text(h.demo        ? "DEMO"
           : h.ping >= 0 ? std::to_string(h.ping) + " ms"
                         : (h.hosting ? "HOST" : "LOCAL"),
           1240, 35, 16, muted, 1, true);
    // Kill feed.
    if (h.kills)
    {
        float y = 71;
        for (auto it = h.kills->rbegin(); it != h.kills->rend() && y < 260; ++it)
        {
            if (h.time - it->time > 6)
            {
                continue;
            }
            const auto &killer = it->killerName;
            const auto &victim = it->victimName;
            string verb = it->killer == it->victim ? "  /  " : "    " + string(weaponTitle(it->weapon)) + "    ";
            string textLine = it->killer != it->victim   ? killer + verb + victim
                              : it->weapon == kCoreBlast ? victim + "  sobrecargó el núcleo"
                                                         : victim + "  cayó";
            float w = c.width(textLine, 18) + 24;
            c.rect(1248 - w, y - 16, w, 32, Fade(dark, .8f));
            c.rect(1248 - w, y - 16, 3, 32, pilotColor(s, it->killer));
            c.text(textLine, 1237, y, 18, it->killer == h.local || it->victim == h.local ? amber : WHITE, 1);
            y += 38;
        }
    }
    rlPopMatrix();
    // The purple backing, chamfered inner corners, lime gauge and white
    // silhouettes echo the old sprite panels. Integer geometry stays crisp at 4K.
    auto panelAt = [&](float x, float y, float w, bool mirror, Color accent) {
        float cut = 16;
        Color fill{11, 19, 43, 222};
        c.rect(x, y + cut, w, 71 - cut, fill);
        c.rect(mirror ? x + cut : x, y, w - cut, cut, fill);
        if (mirror)
        {
            DrawTriangle({x, y + cut}, {x + cut, y + cut}, {x + cut, y}, fill);
        }
        else
        {
            DrawTriangle({x + w - cut, y}, {x + w - cut, y + cut}, {x + w, y + cut}, fill);
        }
        c.rect(mirror ? x + cut : x, y, w - cut, 1, line);
        c.rect(mirror ? x + w - 3 : x, y, 3, 71, accent);
        c.rect(x, y + 70, w, 1, line);
    };
    auto gauge = [&](float x, float y, int max, int count, float width, Color tone) {
        float stride = width / float(max);
        for (int n = 0; n < max; n++)
        {
            c.rect(x + n * stride, y, stride - (max > 16 ? 1.f : 2.f), 7, n < count ? tone : Color{64, 80, 113, 196});
        }
    };
    int health = std::max<int>(0, p.health);
    Color healthColour = health < 35 ? red : lime;
    rlPushMatrix();
    rlTranslatef(-c.dx, c.dy, 0);
    panelAt(28, 614, 239, false, healthColour);
    c.text(std::to_string(health), 111, 644, 40, WHITE, 1, true);
    DrawTexturePro(hud, {1819, 511, 50, 50}, {117, 628, 29, 29}, {}, 0, WHITE);
    c.text("VIDA", 159, 643, 17, muted, 0, true, 1.9f);
    gauge(44, 666, 20, (health + 4) / 5, 209, healthColour);
    if (s.match.phase == Phase::Playing && p.alive() && !p.motor.grounded)
    {
        bool spare = !p.motor.airJumpUsed;
        if (p.motor.canRedirect)
        {
            c.rect(28, 555, 239, 52, Fade(dark, .86f));
            c.rect(28, 555, 3, 52, cyan);
            c.text("REDIRIGIR", 42, 570, 17, cyan, 0, true, 1.6f);
            c.text("Espacio + dirección", 42, 593, 16, WHITE, 0, true);
            for (float y : {572.f, 581.f})
            {
                DrawTriangle({239, y}, {232, y + 7}, {246, y + 7}, cyan);
            }
        }
        else
        {
            c.rect(28, 581, 179, 26, Fade(dark, .8f));
            c.text(spare ? "DOBLE SALTO" : "SALTO AGOTADO", 42, 594, 15, spare ? cyan : muted, 0, true, 1.f);
            DrawTriangle({186, 587}, {180, 599}, {192, 599}, spare ? cyan : line);
        }
    }
    Weapon w = arsenal.current;
    int clip = arsenal.clip[size_t(w)], reserve = arsenal.reserve[size_t(w)];
    Color ammoColour = clip <= spec(w).magazine / 4 ? red : cyan;
    rlTranslatef(2 * c.dx, 0, 0);
    const bool loaded = s.match.hauling(h.local);
    panelAt(1003, 614, 249, true, loaded ? gold : ammoColour);
    if (loaded)
    {
        c.text(money(heist::lootValue), 1022, 637, 27, gold, 0, true);
        c.text("CLIC    /    LANZAR EL BOTÍN", 1022, 664, 14, WHITE, 0, true, .7f);
    }
    else
    {
        c.text(std::to_string(clip), 1076, 643, 40, clip <= spec(w).magazine / 4 ? red : WHITE, 1, true);
        c.text("/ " + std::to_string(reserve), 1086, 648, 19, muted, 0, true);
        auto icon = kIcons[size_t(w)];
        float iw = std::min(81.f, icon.width * 29 / icon.height);
        DrawTexturePro(hud, icon,
                       {1193 - iw / 2, 642 - iw * icon.height / icon.width * .5f, iw, iw * icon.height / icon.width},
                       {}, 0, WHITE);
        gauge(1022, 666, spec(w).magazine, clip, 216, ammoColour);
    }

    bool arsenalMode = s.match.mode == GameMode::Arsenal;
    if (arsenalMode)
    {
        bool finalFrag = p.kills + 1 >= s.match.fragLimit;
        string next =
            finalFrag ? "PUNTO DE PARTIDA" : "SIGUIENTE    /    " + string(spec(progressionWeapon(p.kills + 1)).name);
        c.rect(1003, 577, 249, 29, Fade(dark, .88f));
        c.rect(1003, 604, 249, 2, finalFrag ? amber : violet);
        c.text(next, 1127, 591, 15, finalFrag ? amber : WHITE, .5f, true, .7f);
    }
    float x = 1252;
    for (int i = kWeaponCount - 1; !arsenalMode && !loaded && i >= 0; i--)
    {
        if (!arsenal.has(Weapon(i)))
        {
            continue;
        }
        x -= 58;
        bool current = Weapon(i) == w;
        c.rect(x, 577, 58, 29, current ? Color{26, 76, 99, 228} : Fade(dark, .8f));
        c.rect(x, 604, 58, 2, current ? cyan : line);
        c.text(std::to_string(i + 1), x + 11, 591, 15, current ? cyan : WHITE, .5f, true);
        auto pic = kIcons[size_t(i)];
        float width = std::min(31.f, pic.width * 18 / pic.height);
        float ht = width * pic.height / pic.width;
        DrawTexturePro(hud, pic, {x + 35 - width / 2, 591 - ht / 2, width, ht}, {}, 0,
                       arsenal.ammo(Weapon(i)) > 0 ? (current ? cyan : WHITE) : Fade(WHITE, .3f));
        x -= 5;
    }
    rlPopMatrix();
    if (squads)
    {
        heistPrompt(c, h);
    }
    if (arsenal.reloading > 0 && !s.match.hauling(h.local))
    {
        float k = 1 - arsenal.reloading / spec(w).reloadTime;
        c.rect(583, 447, 114, 4, panel);
        c.rect(583, 447, 114 * k, 4, amber);
        c.text("RECARGANDO", 640, 425, 20, amber, .5f, true);
    }
    else if (arsenal.ammo(w) == 0 && !loaded)
    {
        c.text("SIN MUNICIÓN", 640, 425, 20, amber, .5f, true);
    }
    if (p.protection > 0 && p.alive())
    {
        c.text("PROTECCIÓN", 640, h.notice > 0 ? 544 : 529, 20, cyan, .5f, true);
    }
    if (p.alive() && killAge < 1.67f && !feedback.defeated.empty())
    {
        float alpha = std::min(1.f, (1.67f - killAge) * 3);
        float y = 471 - std::exp(-killAge * 22) * 11.f;
        string badge = feedback.multi >= 3   ? std::to_string(feedback.multi) + " BAJAS"
                       : feedback.multi == 2 ? "DOBLE BAJA"
                                             : "BAJA";
        string text = feedback.defeated;
        if (feedback.streak >= 3)
        {
            text += "   /   RACHA " + std::to_string(feedback.streak);
        }
        float left = c.width(badge, 17, true, 1) + 26, right = c.width(text, 20) + 26;
        float x0 = 640 - (left + right) * .5f;
        Color highlight = feedback.multi > 1 ? amber : cyan;
        c.rect(x0, y - 16, left, 32, Fade(highlight, alpha));
        c.rect(x0 + left, y - 16, right, 32, Fade(dark, alpha * .9f));
        c.text(badge, x0 + left * .5f, y, 17, Fade(dark, alpha), .5f, true, 1);
        c.text(text, x0 + left + right * .5f, y, 20, Fade(WHITE, alpha), .5f);
    }
    if (h.notice > 0 && s.match.phase == Phase::Playing && p.alive())
    {
        float alpha = std::min(1.f, h.notice * 2);
        float width = c.width(h.noticeText, 19, true) + 34;
        c.rect(640 - width / 2, 500, width, 28, Fade(dark, alpha * .82f));
        c.text(h.noticeText, 640, 514, 19, Fade(cyan, alpha), .5f, true);
    }
    if (s.match.phase == Phase::Countdown || (!p.alive() && s.match.phase == Phase::Playing))
    {
        bool countdown = s.match.phase == Phase::Countdown;
        c.rect(435, 275, 410, 136, panel);
        c.rect(435, 275, 410, 3, countdown ? cyan : red);
        c.text(countdown ? modeBanner(s.match.mode) : "REAPARICIÓN", 640, 310, 24, cyan, .5f, true, 2);
        if (squads ? countdown || s.members(p.squad, true) > 0 : countdown && coreMode)
        {
            string hint = !squads      ? "Coge el núcleo y elimina rivales antes de que explote"
                          : !countdown ? "Tu escuadra puede reanimarte con la tecla E"
                                       : "Abre la caja fuerte, lleva el botín a una estación y defiéndelo";
            float w = c.width(hint, 19) + 34;
            c.rect(640 - w / 2, 424, w, 32, Fade(dark, .84f));
            c.text(hint, 640, 440, 19, WHITE, .5f);
        }
        float t = countdown ? s.match.timer : p.respawn;
        c.text(std::to_string(std::max(1, int(std::ceil(t)))), 640, 366, 61, WHITE, .5f, true);
        if (!countdown && p.lastAttacker >= 0 && p.lastAttacker != h.local)
        {
            c.text("Abatido por " + s.fighters[size_t(p.lastAttacker)].name, 640, squads ? 477.f : 440.f, 20, muted,
                   .5f);
        }
    }
    if (IsKeyDown(KEY_TAB) || s.match.phase == Phase::Intermission)
    {
        scoreboard(c, h);
    }
}
} // namespace

std::string money(int amount)
{
    std::string digits = std::to_string(amount);
    for (int i = int(digits.size()) - 3; i > 0; i -= 3)
    {
        digits.insert(size_t(i), ".");
    }
    return digits + " $";
}

Interface::Interface(const std::filesystem::path &assets)
    : title(loadFont(assets / "ui/Jura-DemiBold.ttf")), body(loadFont(assets / "ui/OpenSans.ttf")),
      logo(loadTexture(assets / "ui/LastBulletHeader.png")), hud(loadTexture(assets / "ui/LastBulletHUD2.png")),
      scope(loadTexture(assets / "ui/sniper.png")), splash(loadTexture(assets / "ui/LastBulletCarga.png")),
      header(LoadShaderFromMemory(nullptr, gl::header)), ips(net::localAddresses())
{
}

Interface::~Interface()
{
    UnloadShader(header);
    UnloadFont(title);
    UnloadFont(body);
    for (auto plan : plans)
    {
        if (plan.id)
        {
            UnloadTexture(plan);
        }
    }
    for (Texture t : {logo, hud, scope, splash})
    {
        UnloadTexture(t);
    }
}

void Interface::show(Screen s)
{
    page = s;
    if (s != Screen::Home)
    {
        message.clear();
    }
    focus = 0;
    replace = false;
    if (s == Screen::Join)
    {
        discovery.search();
    }
}

void Interface::loading(const std::string &text)
{
    BeginDrawing();
    ClearBackground(BLACK);
    float sw = float(GetScreenWidth()), sh = float(GetScreenHeight());
    float k = std::max(sw / float(splash.width), sh / float(splash.height));
    DrawTexturePro(splash, {0, 0, float(splash.width), float(splash.height)},
                   {(sw - splash.width * k) / 2, (sh - splash.height * k) / 2, splash.width * k, splash.height * k}, {},
                   0, WHITE);
    {
        Canvas c(title, body);
        c.rect(-c.dx, 640, 1280 + 2 * c.dx, 80 + c.dy, Fade(dark, .8f));
        c.text(text, 640, 676, 22, cyan, .5f, true, 2);
    }
    EndDrawing();
}

void Interface::demoCard(bool credits, bool hint, Arena arena)
{
    Canvas c(title, body);
    if (credits)
    {
        DrawRectangleGradientH(int(-c.dx), int(-c.dy), int(778 + c.dx), int(721 + 2 * c.dy), Fade(dark, .93f), BLANK);
        BeginShaderMode(header);
        DrawTexturePro(logo, {364, 11, 549, 85}, {79, 284, 502, 78}, {}, 0, WHITE);
        EndShaderMode();
        c.rect(88, 391, 42, 3, cyan);
        c.text(arenaTitle(arena), 146, 392, 19, cyan, 0, true, 3.f);
        c.text("PARADOX STUDIOS", 568, 392, 19, WHITE, 1, true, 2.f);
    }
    else if (hint)
    {
        c.rect(50, 632, 220, 43, Fade(dark, .78f));
        c.text("ESC    /    VOLVER", 160, 654, 16, WHITE, .5f, true, 1.3f);
    }
}

Action Interface::draw(Settings &settings, const HudInfo *h)
{
    Canvas c(title, body);
    bool back = IsKeyPressed(KEY_ESCAPE), enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (h && page == Screen::Lobby)
    {
        const auto &s = *h->state;
        c.dim(Fade(dark, .73f));
        c.rect(170, 88, 940, 544, panel);
        c.rect(170, 88, 940, 3, cyan);
        c.text("SALA DE ESPERA", 211, 147, 35, WHITE, 0, true);
        c.text(string(arenaTitle(h->map->arena)) +
                   (s.match.mode == GameMode::Classic ? "" : "    /    " + modeBanner(s.match.mode)) + "    /    " +
                   goalText(s.match),
               1065, 147, 21, cyan, 1, true, 1);
        c.rect(211, 191, 858, 1, line);
        int total = 0;
        for (const auto &p : s.fighters)
        {
            total += p.active;
        }
        const bool squads = s.match.mode == GameMode::Heist;
        c.text("PILOTOS    " + std::to_string(total) + " / " + std::to_string(capacity(s.match.mode)), 211, 227, 19,
               muted, 0, true);
        float y = squads ? 263.f : 271.f;
        int shown = -1;
        for (int n : ranking(s))
        {
            const auto &p = s.fighters[size_t(n)];
            if (squads && shown != p.squad)
            {
                shown = p.squad;
                c.rect(211, y - 12, 369, 22, Fade(squadColor(shown), .17f));
                c.text("ESCUADRA " + string(heist::names[shown]), 223, y - 1, 15, squadColor(shown), 0, true, 1.2f);
                y += 26;
            }
            c.rect(211, y - 11, 4, 22, pilotColor(s, n));
            c.text(p.name, 231, y, 21, n == h->local ? cyan : WHITE);
            c.text(p.bot ? "IA" : n == h->local ? "TÚ" : "EN RED", 580, y, 17, muted, 1);
            y += squads ? 25.f : 36.f;
        }
        if (squads && c.button("CAMBIAR DE ESCUADRA", 211, 574, 369, 38, false, true))
        {
            squadRequest = (s.fighters[size_t(h->local)].squad + 1) % heist::squads;
        }
        c.rect(620, 220, 1, 328, line);
        c.text(h->hosting ? "INVITAR A LA PARTIDA" : "SERVIDOR", 664, 229, 21, cyan, 0, true);
        if (h->hosting)
        {
            c.text("Comparte tu IP de LAN o VPN.", 664, 275, 20, WHITE);
            if (!ips.empty())
            {
                ipIndex %= int(ips.size());
                c.text(ips[size_t(ipIndex)], 664, 323, 25, WHITE);
                if (ips.size() > 1 && c.button(">", 1015, 302, 51, 43, false, true))
                {
                    ipIndex = (ipIndex + 1) % int(ips.size());
                }
                if (c.button("COPIAR IP", 664, 361, 186, 45, false, true))
                {
                    auto address = ips[size_t(ipIndex)] + ":" + std::to_string(settings.game.port);
                    SetClipboardText(address.c_str());
                    message = "IP y puerto copiados";
                }
                c.text(message, 875, 384, 18, muted);
            }
            c.text("Puerto UDP  " + std::to_string(settings.game.port), 664, 445, 18, muted);
            if (c.button("EMPEZAR", 664, 492, 402, 57, true) || enter)
            {
                return Action::Start;
            }
        }
        else
        {
            c.text(settings.address, 664, 280, 24, WHITE);
            c.text("Esperando el inicio de la ronda", 664, 373, 23, muted);
        }
        if (c.button(h->hosting ? "CERRAR SALA" : "SALIR", 664, 562, 402, 44, false, true) || back)
        {
            return Action::Leave;
        }
        return Action::None;
    }
    if (h)
    {
        inGame(c, *h, hud, scope);
        if (IsKeyPressed(KEY_M))
        {
            minimapVisible = !minimapVisible;
        }
        if (minimapVisible && !h->scoped && h->state->match.phase != Phase::Intermission && !IsKeyDown(KEY_TAB))
        {
            int deck = 0;
            if (int floors = floorsOf(*h->map))
            {
                auto &player = h->state->fighters[size_t(h->local)];
                deck = 1 + std::clamp(int(std::round(player.motor.position.y / 8)), 0, floors - 1);
            }
            auto &plan = plans[size_t(deck + (h->map->arena == Arena::Distrito ? 5 : 0))];
            if (!plan.id)
            {
                plan = floorPlan(*h->map, deck);
            }
            minimap(c, *h, plan, deck);
            if (h->state->match.mode == GameMode::Heist)
            {
                squadList(c, *h, 219);
            }
        }
        if (page == Screen::Match)
        {
            if (back)
            {
                show(Screen::Pause);
            }
            return Action::None;
        }
        c.dim(Fade(dark, .78f));
        c.rect(392, 130, 496, 460, panel);
        c.rect(392, 130, 496, 3, cyan);
        c.text(h->online ? "PARTIDA EN CURSO" : "PAUSA", 640, 187, 32, WHITE, .5f, true);
        c.text(h->hosting  ? "Servidor  /  UDP " + std::to_string(settings.game.port)
               : h->online ? "Conectado a " + settings.address
                           : "Entrenamiento con IA",
               640, 238, 20, muted, .5f);
        if (h->hosting)
        {
            for (size_t n = 0; n < ips.size() && n < 3; n++)
            {
                c.text(ips[n], 640, 274 + float(n) * 24, 20, cyan, .5f);
            }
        }
        c.text(h->state->match.mode == GameMode::Heist
                   ? "WASD   Mover    /    E   Abrir, robar y reanimar    /    TAB   Marcador"
                   : "WASD   Mover    /    R   Recargar    /    TAB   Marcador",
               640, 368, 17, muted, .5f);
        if (back || enter || c.button("CONTINUAR", 430, 403, 420, 59, true))
        {
            return Action::Resume;
        }
        if (c.button(h->hosting ? "CERRAR PARTIDA" : "VOLVER AL MENÚ", 430, 477, 420, 59))
        {
            return Action::Leave;
        }
        return Action::None;
    }

    c.rect(-c.dx, -c.dy, 544 + c.dx, 720 + 2 * c.dy, Fade(dark, .94f));
    DrawRectangleGradientH(544, int(-c.dy), 247, int(720 + 2 * c.dy), Fade(dark, .94f), BLANK);
    DrawRectangleGradientV(int(-c.dx), 519, int(1280 + 2 * c.dx), int(202 + c.dy), BLANK, dark);
    BeginShaderMode(header);
    DrawTexturePro(logo, {364, 11, 549, 85}, {74, 64, 465, 72}, {}, 0, WHITE);
    EndShaderMode();
    c.rect(80, 165, 36, 3, cyan);
    c.text(arenaTitle(settings.arena), 131, 166, 19, cyan, 0, true, 2.7f);
    c.text(modeBanner(settings.game.mode), 528, 166, 18, muted, 1, true, 1.8f);
    c.rect(80, 194, 448, 1, line);
    c.text("PARADOX STUDIOS     /     LASTBULLET   " LB_VERSION, 80, 679, 16, muted, 0, true, 1.2f);
    c.text("F11    PANTALLA COMPLETA", 1201, 679, 16, muted, 1, true, 1.1f);
    if (!message.empty())
    {
        c.text(message, 80, 623, 19, red);
    }
    if (page == Screen::Home)
    {
        if (c.button("JUGAR CON IA", 80, 235, 448, 63, true) || enter)
        {
            show(Screen::Solo);
        }
        if (c.button("CREAR PARTIDA", 80, 311, 448, 63))
        {
            show(Screen::Host);
        }
        if (c.button("UNIRSE A PARTIDA", 80, 387, 448, 63))
        {
            show(Screen::Join);
        }
        if (c.button("AJUSTES", 80, 477, 215, 48, false, true))
        {
            show(Screen::Options);
        }
        if (c.button("CONTROLES", 312, 477, 216, 48, false, true))
        {
            show(Screen::Help);
        }
        if (c.button("VER DEMO", 80, 545, 215, 46, false, true) || IsKeyPressed(KEY_F8))
        {
            return Action::Demo;
        }
        if (c.button("SALIR", 312, 545, 216, 46, false, true))
        {
            return Action::Quit;
        }
        return Action::None;
    }
    if (page == Screen::Connecting)
    {
        c.text("CONECTANDO", 80, 270, 32, WHITE, 0, true);
        c.text(settings.address, 80, 329, 25, cyan);
        if (back || c.button("CANCELAR", 80, 515, 448, 58))
        {
            return Action::Leave;
        }
        return Action::None;
    }
    auto field = [&](const string &label, string &value, int id, float y, size_t limit) {
        c.text(label, 80, y, 22, muted);
        Rectangle r{213, y - 22, 315, 44};
        bool over = c.hover(r);
        if (c.click && over)
        {
            focus = id;
            replace = true;
        }
        else if (c.click && focus == id)
        {
            focus = 0;
        }
        c.rect(r.x, r.y, r.width, r.height, panel);
        DrawRectangleLinesEx(r, 1, focus == id || over ? cyan : line);
        if (focus == id)
        {
            if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_A))
            {
                replace = true;
            }
            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
            {
                if (replace)
                {
                    value.clear();
                }
                else if (!value.empty())
                {
                    value.pop_back();
                }
                replace = false;
            }
            if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_V))
            {
                if (const char *clip = GetClipboardText(); clip && std::strlen(clip) <= limit)
                {
                    net::Endpoint ep;
                    if ((id == 1 && net::validName(clip)) || (id == 2 && net::parseEndpoint(clip, ep)))
                    {
                        value = clip;
                        replace = false;
                    }
                }
            }
            for (int ch = GetCharPressed(); ch; ch = GetCharPressed())
            {
                if (ch >= 128)
                {
                    continue;
                }
                char a = char(ch);
                bool ok = id == 1 ? net::validName(string(1, a))
                                  : (std::isalnum((unsigned char)a) || a == '.' || a == ':' || a == '-');
                if (!ok)
                {
                    continue;
                }
                if (replace)
                {
                    value.clear();
                }
                replace = false;
                if (value.size() < limit)
                {
                    value += a;
                }
            }
        }
        if (focus == id && replace)
        {
            c.rect(220, y - 15, 299, 30, {39, 83, 115, 255});
        }
        c.text(value + (focus == id && int(GetTime() * 2) % 2 ? "|" : ""), 226, y, 21, WHITE);
    };
    auto nameReady = [&] {
        if (net::validName(settings.name))
        {
            return true;
        }
        message = "Escribe un nombre de 1 a 16 caracteres.";
        focus = 1;
        replace = true;
        return false;
    };
    auto &game = settings.game;
    if (page == Screen::Solo || page == Screen::Host)
    {
        bool solo = page == Screen::Solo;
        // Atraco only makes sense with the three squads complete. The bots
        // give their places up to whoever joins.
        auto room = [&] {
            return game.mode == GameMode::Heist ? kMaxPlayers - 1 : capacity(game.mode) - (solo ? 1 : 2);
        };
        game.bots = std::clamp(game.bots, solo ? 1 : 0, room());
        int difficulty = int(game.difficulty);
        int mode = int(game.mode);
        c.text(solo ? "JUGAR CON IA" : "CREAR PARTIDA", 80, 224, 29, WHITE, 0, true);
        field("Nombre", settings.name, 1, 269, 16);
        c.text("Mapa", 80, 317, 22, muted);
        for (int i = 0; i < kArenaCount; i++)
        {
            if (c.button(arenaName(Arena(i)), 213 + 107 * float(i), 298, 101, 38, settings.arena == Arena(i), true))
            {
                settings.arena = Arena(i);
                // The vaults are only in Distrito.
                mode = mode == int(GameMode::Heist) && Arena(i) != Arena::Distrito ? 0 : mode;
            }
        }
        c.stepper("Modo", modeTitle(GameMode(mode)), mode, 0, 3, 360);
        if (GameMode(mode) == GameMode::Heist && game.mode != GameMode::Heist)
        {
            settings.arena = Arena::Distrito;
            game.bots = kMaxPlayers - 1;
        }
        game.mode = GameMode(mode);
        game.bots = std::min(game.bots, room());
        const bool coreMode = game.mode == GameMode::Core, squads = game.mode == GameMode::Heist;
        c.stepper("Bots", std::to_string(game.bots), game.bots, solo ? 1 : 0, room(), 403);
        c.stepper("Dificultad", kDifficulties[difficulty], difficulty, 0, 3, 446);
        game.difficulty = ai::Difficulty(difficulty);
        c.stepper("Objetivo",
                  squads     ? money(game.fragLimit * heist::goalScale)
                  : coreMode ? std::to_string(game.fragLimit * core::goalScale) + " puntos"
                             : std::to_string(game.fragLimit) + " bajas",
                  game.fragLimit, 5, 50, 489, 5);
        c.text(squads                             ? "Tres escuadras de tres. Roba el botín y defiéndelo."
               : coreMode                         ? "Llévalo para puntuar. Cada baja evita que explote."
               : mode                             ? "Cada baja cambia tu arma. Conservas el progreso."
               : settings.arena == Arena::Vertice ? "Saltos en turquesa    /    Portales en violeta"
               : solo ? "Partida local    /    ESC para pausar"
                      : "UDP " + std::to_string(game.port) + "    /    Los bots ceden su plaza a jugadores",
               80, 527, 18, mode ? cyan : muted);
        if ((c.button(solo ? "INICIAR" : "ABRIR SALA", 80, 550, 300, 53, true) || enter) && nameReady())
        {
            settings.save();
            return solo ? Action::Solo : Action::Host;
        }
    }
    else if (page == Screen::Join)
    {
        discovery.poll();
        c.text("UNIRSE A PARTIDA", 80, 232, 29, WHITE, 0, true);
        field("Nombre", settings.name, 1, 292, 16);
        field("Servidor", settings.address, 2, 352, 64);
        c.text("RED LOCAL", 80, 421, 19, cyan, 0, true);
        if (c.button("BUSCAR", 395, 403, 133, 36, false, true))
        {
            discovery.search();
        }
        const auto &found = discovery.results();
        if (found.empty())
        {
            c.text("Escribe IP[:puerto] o busca salas en la LAN.", 80, 477, 20, muted);
        }
        for (size_t n = 0; n < found.size() && n < 2; n++)
        {
            string label = found[n].address + (found[n].description.empty() ? "" : "  " + found[n].description);
            if (c.button(label, 80, 451 + 42 * float(n), 448, 36, false, true))
            {
                settings.address = found[n].address;
            }
        }
        if ((c.button("CONECTAR", 80, 550, 300, 53, true) || enter) && nameReady())
        {
            settings.save();
            return Action::Join;
        }
    }
    else if (page == Screen::Options)
    {
        c.text("AJUSTES", 80, 232, 29, WHITE, 0, true);
        constexpr const char *profiles[] = {"Baja", "Media", "Alta", "Ultra"};
        c.stepper("Sensibilidad", std::to_string(settings.sensitivity), settings.sensitivity, 1, 15, 282);
        c.stepper("Volumen", std::to_string(settings.volume) + " %", settings.volume, 0, 100, 328, 5);
        c.stepper("Música", std::to_string(settings.music) + " %", settings.music, 0, 100, 374, 5);
        c.stepper("Calidad", profiles[settings.quality], settings.quality, 0, 3, 420);
        c.stepper("Campo visión", std::to_string(settings.fov) + "°", settings.fov, 70, 110, 466, 5);
        if (c.button(settings.fullscreen ? "VENTANA" : "PANT. COMPLETA", 80, 492, 161, 40, false, true))
        {
            settings.fullscreen = !settings.fullscreen;
        }
        if (c.button(settings.invertY ? "Y INVERTIDO" : "Y NORMAL", 247, 492, 124, 40, false, true))
        {
            settings.invertY = !settings.invertY;
        }
        if (c.button(settings.reducedMotion ? "CÁMARA FIJA" : "CÁMARA ÁGIL", 377, 492, 151, 40, false, true))
        {
            settings.reducedMotion = !settings.reducedMotion;
        }
        if (c.button("GUARDAR", 80, 550, 300, 53, true) || enter)
        {
            settings.save();
            show(Screen::Home);
            return Action::ApplySettings;
        }
    }
    else if (page == Screen::Help)
    {
        c.text("CONTROLES", 80, 232, 29, WHITE, 0, true);
        constexpr const char *keys[] = {
            "W A S D", "Espacio", "Clic izquierdo", "Clic derecho", "E", "R", "1 - 4  /  Rueda", "Tabulador", "M",
            "F3",      "Esc"};
        constexpr const char *descriptions[] = {"Moverse",
                                                "Saltar / doble salto",
                                                "Disparar / lanzar el botín",
                                                "Apuntar",
                                                "Abrir, robar o reanimar",
                                                "Recargar",
                                                "Cambiar arma",
                                                "Marcador",
                                                "Mostrar u ocultar mapa",
                                                "Depuración IA",
                                                "Menú de partida"};
        for (int i = 0; i < 11; i++)
        {
            c.text(keys[i], 80, 262 + float(i) * 26, 20, cyan);
            c.text(descriptions[i], 528, 262 + float(i) * 26, 20, WHITE, 1);
        }
    }
    if (c.button("VOLVER", 395, 550, 133, 53, false, true) || back)
    {
        settings.save();
        show(Screen::Home);
        return Action::ApplySettings;
    }
    return Action::None;
}
} // namespace lb::client
