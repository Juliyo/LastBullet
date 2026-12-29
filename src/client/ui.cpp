#include "client/ui.hpp"
#include "client/effects.hpp"
#include "client/controls.hpp"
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
// Floors with a plan each; zero for a single one.
int floorsOf(const MapData &map)
{
    return map.arena == Arena::Alameda ? 6 : map.arena == Arena::Vertice ? 5 : map.arena == Arena::Distrito ? 6 : map.arena == Arena::Haneul ? 8 : 0;
}
// How high each one is: every 8 units, but on the roofs of Haneul.
float floorHeight(const MapData &map, int floor)
{
    constexpr float haneul[8] = {0, 9.5f, 19, 28.5f, 38, 71, 80.5f, 90};
    return map.arena == Arena::Haneul ? haneul[std::clamp(floor, 0, 7)] : float(floor) * 8;
}
int floorAt(const MapData &map, float y)
{
    int best = 0;
    for (int i = 1; i < floorsOf(map); i++)
    {
        best = std::abs(floorHeight(map, i) - y) < std::abs(floorHeight(map, best) - y) ? i : best;
    }
    return best;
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
    std::vector<Rectangle> markerAreas;
    Canvas(Font a, Font b) : heading(a), body(b)
    {
        BeginMode2D({{dx * scale, dy * scale}, {0, 0}, 0, scale});
    }
    ~Canvas()
    {
        EndMode2D();
        // Only when it changes: each time asks the system what lies under it,
        // that may take long to answer, and leaves one more cursor made.
        static int shown = MOUSE_CURSOR_DEFAULT;
        const int now = hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT;
        if (!IsCursorHidden() && now != shown)
        {
            SetMouseCursor(shown = now);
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
    void fit(const string &s,float x,float y,float maxWidth,float size,Color color,float align=0,bool big=true)
    {
        float measured=width(s,size,big);
        if(measured>maxWidth) size*=maxWidth/measured;
        text(s,x,y,size,color,align,big);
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
    float progress = -1; // a ring around the mark, 0 to 1
    string detail{};       // a second line under the label, in the tone
    string letter{};       // not empty: a round objective with this letter in it
    bool diamond = false; // the loot on the move: a rhombus instead of a circle
    bool clear = false;   // see-through while the crosshair is on it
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
    if (m.clear && !outside)
    {
        // Looked at straight on, it steps back so what is behind it shows.
        const float off = std::hypot(at.x - 640, at.y - 360);
        alpha *= .4f + .6f * std::clamp((off - 40) / 60, 0.f, 1.f);
    }
    if (alpha <= 0)
    {
        return;
    }
    string label = m.label.empty() ? std::to_string(int(d.length())) + " m" : m.label;
    float w = c.width(label, 15, true) + 14;
    if (!m.letter.empty())
    {
        w = std::max({c.width(m.label, 13, true) + float(m.label.size()) * 1.5f, c.width(m.detail, 12, true), 50.f}) + 10;
    }
    if(h.state->match.mode==GameMode::Heist)
    {
        at.x=std::clamp(at.x,w*.5f+6-c.dx,1274.f+c.dx-w*.5f);
        // Every marker stays exactly over its place; when several line up
        // they overlap, the nearest on top (the caller sorts them).
    }
    Color mark = Fade(m.tone, m.strength * alpha);
    float size = m.size;
    if (!m.letter.empty())
    {
        // An objective: a round badge with its letter, the distance above it and
        // what it is below, in the colour of whoever has it (yellow: nobody).
        const float r = size + 3, opacity = std::min(1.f, m.strength * 1.35f) * alpha;
        if (m.diamond)
        {
            DrawPoly(at, 4, r + 7, 0, Fade(dark, .7f * opacity));
            DrawPoly(at, 4, r + 4.5f, 0, mark);
            DrawPoly(at, 4, r + 1, 0, m.solid ? mark : Fade(dark, .7f * opacity));
            c.text(m.letter, at.x, at.y + 1, 17, Fade(m.solid ? dark : m.tone, opacity), .5f, true);
        }
        else
        {
            DrawCircleV(at, r + 3, Fade(dark, .7f * opacity));
            DrawRing(at, r, r + 2.5f, 0, 360, 32, mark);
        }
        if (!m.diamond && m.progress >= 0)
        {
            // Filling clockwise from the top, like a clock hand sweeping round.
            const float p = std::clamp(m.progress, 0.f, 1.f);
            DrawCircleV(at, r - 1.5f, Fade(m.tone, .22f * opacity));
            DrawCircleSector(at, r - 1.5f, -90, -90 + 360 * p, 48, mark);
            const float hand = (-90 + 360 * p) * DEG2RAD;
            DrawLineEx(at, {at.x + std::cos(hand) * (r - 1.5f), at.y + std::sin(hand) * (r - 1.5f)}, 1.5f,
                       Fade(WHITE, .8f * opacity));
            c.text(m.letter, at.x + 1, at.y + 2, 17, Fade(dark, .9f * opacity), .5f, true);
            c.text(m.letter, at.x, at.y + 1, 17, Fade(WHITE, opacity), .5f, true);
        }
        else if (!m.diamond)
        {
            if (m.solid)
            {
                DrawCircleV(at, r - 2, mark);
            }
            c.text(m.letter, at.x, at.y + 1, 17, Fade(m.solid ? dark : m.tone, opacity), .5f, true);
        }
        const float reach = m.diamond ? 4.f : 0.f; // the rhombus reaches further up and down
        auto shadowed = [&](const string &t, float y, float sz) {
            c.text(t, at.x + 1, y + 1, sz, Fade(dark, .8f * opacity), .5f, true, 1.5f);
            c.text(t, at.x, y, sz, Fade(m.tone, opacity), .5f, true, 1.5f);
        };
        shadowed(std::to_string(int(d.length())) + " m", at.y - r - 14 - reach, 11);
        shadowed(m.label, at.y + r + 13 + reach, 13);
        if (!m.detail.empty())
        {
            shadowed(m.detail, at.y + r + 28 + reach, 12);
        }
        if (outside)
        {
            Vector2 dir{at.x - 640, at.y - 360};
            float l = std::max(1.f, std::sqrt(dir.x * dir.x + dir.y * dir.y));
            dir = {dir.x / l, dir.y / l};
            Vector2 tip{at.x + dir.x * (r + 16), at.y + dir.y * (r + 16)}, base{at.x + dir.x * (r + 8), at.y + dir.y * (r + 8)};
            Vector2 side{-dir.y * 7, dir.x * 7};
            DrawTriangle(tip, {base.x - side.x, base.y - side.y}, {base.x + side.x, base.y + side.y}, mark);
        }
        return;
    }
    DrawPoly(at, 4, size + 4, 0, Fade(dark, .82f * alpha));
    DrawPolyLinesEx(at, 4, size + 2, 0, 2.5f, mark);
    if (m.solid)
    {
        DrawPoly(at, 4, size - 4, 0, mark);
    }
    if (m.progress >= 0)
    {
        DrawRing(at, size + 4, size + 7.5f, 0, 360, 36, Fade(dark, .8f * alpha));
        DrawRing(at, size + 4.5f, size + 7, -90, -90 + 360 * std::clamp(m.progress, 0.f, 1.f), 36, mark);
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
    float opacity=std::min(1.f,m.strength*1.35f)*alpha;
    c.rect(at.x - w / 2, at.y + 19, w, 20, Fade(dark, .86f * opacity));
    c.text(label, at.x, at.y + 29, 15, Fade(WHITE, opacity), .5f, true);
    if (!m.detail.empty())
    {
        const float wd = c.width(m.detail, 11, true) + float(m.detail.size()) * 1.2f + 14;
        c.rect(at.x - wd / 2, at.y + 40, wd, 17, Fade(m.tone, .9f * opacity));
        c.text(m.detail, at.x, at.y + 48.5f, 11, Fade(dark, opacity), .5f, true, 1);
    }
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

Vec3 lootPosition(const WorldState &s, const Loot &l)
{
    return l.carrier >= 0 ? s.fighters[size_t(l.carrier)].motor.position : l.position;
}

// The vault, the loot or the stations, and the fallen of the own squad.
void heistMarkers(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const int squad = s.fighters[size_t(h.local)].squad;
    if (s.match.phase != Phase::Playing)
    {
        return;
    }
    const Vec3 above{0, 4.4f, 0};
    const int own = s.match.heist.carriedBy(h.local);
    // Drawn together at the end, farthest first, so the nearest is on top.
    std::vector<Marker> queued;

    for (int box = 0; box < heist::loots; box++)
    {
        const auto &l = s.match.heist.loot[size_t(box)];
        const string mark(1, char('A' + box));
        const float fade = own >= 0 && own != box ? .4f : 1.f; // first things first
        // Yellow while nobody has it, the colour of the squad that does after.
        auto objective = [&](Vec3 at, Color tone, const string &what, const string &detail, bool solid,
                             float strength, float progress = -1, float size = 12) {
            Marker m{at, tone, what, solid, strength, size, 4, progress, detail};
            m.letter = mark;
            queued.push_back(m);
        };
        auto stations = [&](bool main) {
            for (int i = 0; i < int(l.station.size()); i++)
            {
                objective(s.station(*h.map, box, i).position + above + Vec3{0, 1.1f, 0}, gold, "COBRO", main ? money(s.match.heist.prize()) : "",
                          false, main ? 1.f : .45f, -1, main ? 10.f : 7.5f);
                queued.back().clear = true;
            }
        };
        switch (l.status)
        {
        case LootStatus::Waiting:
            objective(s.vault(*h.map, box).position + above, gold, "CAJA FUERTE", "EN " + seconds(l.timer), false,
                      .55f * fade);
            break;
        case LootStatus::Locked: {
            int opener = -1;
            for (int i = 0; i < kMaxPlayers; i++)
            {
                const auto &f = s.fighters[size_t(i)];
                if (f.active && f.alive() && f.task == Task::Vault && f.box == box &&
                    (opener < 0 || f.taskTicks > s.fighters[size_t(opener)].taskTicks))
                {
                    opener = i;
                }
            }
            if (opener >= 0)
            {
                const auto &f = s.fighters[size_t(opener)];
                objective(s.vault(*h.map, box).position + above, squadColor(f.squad), "ABRIENDO",
                          money(s.match.heist.prize()), true, fade, float(f.taskTicks) / float(heist::vaultTicks));
            }
            else
            {
                objective(s.vault(*h.map, box).position + above, gold, "CAJA FUERTE", money(s.match.heist.prize()),
                          false, fade);
            }
            break;
        }
        case LootStatus::Loose:
            objective(l.position + Vec3{0, 2, 0}, gold, "BOTÍN", money(s.match.heist.prize()), true, fade);
            queued.back().diamond = true;
            stations(false);
            break;
        case LootStatus::Carried: {
            const bool ours = s.fighters[size_t(l.carrier)].squad == squad;
            stations(ours);
            if (l.carrier != h.local)
            {
                objective(lootPosition(s, l) + Vec3{0, 6.4f, 0}, pilotColor(s, l.carrier), "BOTÍN", "", true, fade,
                          -1, 12 + 1.5f * std::sin(h.time * 6));
                queued.back().diamond = true;
            }
            break;
        }
        case LootStatus::Transfer:
            objective(l.position + above, squadColor(l.owner), "COBRO",
                      "+" + money(s.match.heist.prize()), true, fade,
                      1 - float(l.timer) / heist::transferTicks,
                      l.owner == squad ? 10.f : 11 + 1.2f * std::sin(h.time * 7));
            queued.back().clear = true;
            break;
        }
    }
    const Vector3 eye = h.camera.position;
    auto far = [&](const Marker &m) {
        return (m.target - Vec3{eye.x, eye.y, eye.z}).lengthSq();
    };
    std::stable_sort(queued.begin(), queued.end(), [&](const Marker &a, const Marker &b) { return far(a) > far(b); });
    for (const auto &m : queued)
    {
        worldMarker(c, h, m);
    }
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &f = s.fighters[size_t(i)];
        if (f.active && !f.alive() && s.allied(h.local, i))
        {
            worldMarker(c, h, {f.motor.position + Vec3{0, 1.6f, 0}, red, "", true, .95f, 8, 3});
        }
        // A squad mark (middle button): the event and its sound arrive, so
        // show where it points too.
        const auto &signal = h.feedback.pings[size_t(i)];
        const float age = h.time - signal.since;
        if (age >= 0 && age < kit::pingTime && f.active && (i == h.local || s.allied(h.local, i)))
        {
            worldMarker(c, h, {signal.at, cyan, "", false, std::min(1.f, (kit::pingTime - age) * 2),
                               9 + 4 * std::exp(-8 * age), 0, 1 - age / kit::pingTime,
                               i == h.local ? "TU MARCA" : f.name});
        }
    }
}

void showPanel(Canvas &c, const HudInfo &h);

// The money of the squads against the goal, and what is going on.
void heistPanel(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &l = s.match.heist;
    const int squad = s.fighters[size_t(h.local)].squad;
    // The squads, richest first, in the top left corner; the player's own stands out.
    std::array<int, heist::maxSquads> order{};
    for (int i = 0; i < l.squads; i++)
    {
        order[size_t(i)] = i;
    }
    std::stable_sort(order.begin(), order.begin() + l.squads,
                     [&](int a, int b) { return l.cash[size_t(a)] > l.cash[size_t(b)]; });
    rlPushMatrix();
    rlTranslatef(-c.dx, 0, 0);
    float y = 20;
    for (int place = 0; place < l.squads; place++)
    {
        const int i = order[size_t(place)];
        const Color tone = squadColor(i);
        const bool own = i == squad;
        const float w = own ? 296 : 268, tall = own ? 38 : 28;
        c.rect(24, y, w, tall, own ? Fade(tone, .34f) : Fade(dark, .62f));
        c.rect(24, y, own ? 4 : 2, tall, tone);
        c.text(std::to_string(place + 1), 40, y + tall / 2, own ? 20 : 15, own ? WHITE : muted, .5f, true);
        c.rect(54, y + tall / 2 - (own ? 10 : 7), own ? 20 : 14, own ? 20 : 14, tone);
        for (int n = 0, alive = s.members(i, true), all = s.members(i); n < all; n++)
        {
            c.rect(57 + float(n) * (own ? 5.f : 3.5f), y + tall / 2 - (own ? 6 : 4), own ? 3 : 2, own ? 12 : 8,
                   n < alive ? WHITE : Fade(dark, .8f));
        }
        c.text(money(l.cash[size_t(i)]), own ? 86.f : 80.f, y + tall / 2, own ? 21.f : 16.f, own ? WHITE : tone, 0,
               true);
        if (const int coming = int(std::count_if(l.loot.begin(), l.loot.end(),
                                                 [&](const Loot &x) {
                                                     return x.status == LootStatus::Transfer && x.owner == i;
                                                 })))
        {
            // What a running transfer would add, just outside the row.
            c.text("+" + money(coming * l.prize()), 24 + w + 8, y + tall / 2, own ? 18.f : 15.f,
                   Fade(gold, .7f + .3f * std::sin(h.time * 6)), 0, true);
        }
        c.text(heist::names[i], 24 + w - 10, y + tall / 2, own ? 11.f : 10.f, own ? WHITE : muted, 1, true, 1);
        y += tall + 4;
    }
    rlPopMatrix();
    // The clock, alone in the middle; the last ten seconds count down big.
    const int left = (l.clock + kTickRate - 1) / kTickRate;
    char clock[16];
    std::snprintf(clock, sizeof clock, "%d:%02d", left / 60, left % 60);
    const bool late = left <= 60;
    c.text(clock, 640, 34, 26, late && std::sin(h.time * 8) > 0 ? red : WHITE, .5f, true);
    // The last ten seconds count down big: those of the clock, or those of a
    // transfer that is going to win the match before it.
    const int decisive = s.match.deciding();
    const int last = (s.match.finalTicks() + kTickRate - 1) / kTickRate;
    if (s.match.phase == Phase::Playing && last <= 10 && last > 0)
    {
        const int ticks = s.match.finalTicks();
        const float into = 1 - float(ticks % kTickRate) / float(kTickRate);
        const float pop = 1 + .45f * std::exp(-into * 9), alpha = std::min(1.f, (1 - into) * 3 + .25f);
        const bool winning = decisive >= 0 && ticks < l.clock;
        const int owner = winning ? l.loot[size_t(decisive)].owner : -1;
        const Color tone = winning ? squadColor(owner) : last <= 3 ? red : WHITE;
        // Beside the cards, in the band that the markers keep clear.
        const Vector2 at{896, 96};
        DrawCircleV(at, 46 * pop, Fade(dark, .7f * alpha));
        DrawRing(at, 43 * pop, 46 * pop, -90, -90 + 360 * (1 - into), 40, Fade(tone, alpha));
        c.text(std::to_string(last), at.x + 3, at.y + 3, 84 * pop, Fade(dark, alpha * .7f), .5f, true);
        c.text(std::to_string(last), at.x, at.y, 84 * pop, Fade(tone, alpha), .5f, true);
        if (winning)
        {
            const string what = owner == squad ? "¡ESTE COBRO OS DA LA VICTORIA!"
                                               : "¡" + string(heist::names[owner]) + " VA A GANAR!";
            const float w = c.width(what, 17, true) + 30;
            const float y = 58;
            c.rect(640 - w / 2, y, w, 26, Fade(dark, .86f));
            c.rect(640 - w / 2, y, 4, 26, tone);
            c.text(what, 640, y + 13, 16, owner == squad ? gold : tone, .5f, true, 1.5f);
        }
    }
    // What each loot is doing is on its marker: no cards up here.
    showPanel(c, h);
}

// Pictures of the kit, drawn in a square of side 2 * r.
void kitIcon(Build build, int slot, Vector2 o, float r, Color c, Color back)
{
    auto at = [&](float x, float y) { return Vector2{o.x + x * r, o.y + y * r}; };
    auto triangle = [&](Vector2 a, Vector2 b, Vector2 d) {
        // raylib wants them counter-clockwise on screen.
        if ((b.x - a.x) * (d.y - a.y) - (b.y - a.y) * (d.x - a.x) > 0)
        {
            std::swap(b, d);
        }
        DrawTriangle(a, b, d, c);
    };
    auto bar = [&](float x, float y, float w, float h) {
        DrawRectangleRec({o.x + (x - w) * r, o.y + (y - h) * r, 2 * w * r, 2 * h * r}, c);
    };
    if (slot == 0)
    {
        if (build == Build::Medium)
        {
            bar(0, 0, .72f, .22f);
            bar(0, 0, .22f, .72f);
            return;
        }
        for (float x : {-.55f, .15f})
        {
            triangle(at(x - .1f, -.62f), at(x + .55f, 0), at(x - .1f, .62f));
        }
        if (build == Build::Heavy)
        {
            bar(.86f, 0, .12f, .78f);
        }
        return;
    }
    if (slot == 1)
    {
        if (build == Build::Light)
        {
            for (int i = 0; i < 8; i++)
            {
                DrawRing(o, r * .58f, r * .8f, float(i) * 45, float(i) * 45 + 25, 5, c);
            }
            DrawCircleV(o, r * .2f, c);
        }
        else if (build == Build::Medium)
        {
            triangle(at(-.6f, .12f), at(0, -.72f), at(.6f, .12f));
            bar(0, .3f, .18f, .2f);
            bar(0, .68f, .78f, .13f);
        }
        else
        {
            DrawRing(at(0, .45f), r * .72f, r * .92f, 180, 360, 20, c);
            DrawRing(at(0, .45f), r * .3f, r * .46f, 180, 360, 14, c);
            bar(0, .58f, .92f, .1f);
        }
        return;
    }
    if (build == Build::Heavy)
    {
        DrawCircleV(at(0, .3f), r * .48f, c);
        triangle(at(-.46f, .18f), at(.08f, -.9f), at(.46f, .18f));
        DrawCircleV(at(.04f, .42f), r * .2f, back);
    }
    else if (build == Build::Medium)
    {
        DrawCircleV(at(-.4f, .2f), r * .38f, c);
        DrawCircleV(at(.38f, .24f), r * .42f, c);
        DrawCircleV(at(0, -.2f), r * .46f, c);
    }
    else
    {
        DrawCircleV(at(0, .18f), r * .58f, c);
        bar(0, -.5f, .2f, .16f);
        DrawLineEx(at(.15f, -.62f), at(.62f, -.3f), r * .16f, c);
    }
}

// The two weapons that are not in the 2017 atlas are drawn by hand.
void weaponIcon(Texture hud, Weapon w, Vector2 o, float maxWidth, float maxHeight, Color c)
{
    w = looks(w);
    if (size_t(w) < std::size(kIcons))
    {
        auto pic = kIcons[size_t(w)];
        float width = std::min(maxWidth, pic.width * maxHeight / pic.height);
        float height = width * pic.height / pic.width;
        DrawTexturePro(hud, pic, {o.x - width / 2, o.y - height / 2, width, height}, {}, 0, c);
        return;
    }
    const float k = std::min(maxWidth / 100, maxHeight / 36);
    auto part = [&](float x, float y, float width, float height) {
        DrawRectangleRec({o.x + (x - 50) * k, o.y + (y - 18) * k, width * k, height * k}, c);
    };
    if (w == Weapon::Smg)
    {
        // Compact: a short body, a vertical grip ahead and a long magazine.
        part(6, 8, 18, 10);
        part(22, 4, 46, 14);
        part(30, 0, 22, 4);
        part(28, 18, 8, 14);
        part(44, 18, 10, 18);
        part(58, 18, 7, 12);
        part(68, 8, 26, 6);
    }
    else if (w == Weapon::Shotgun)
    {
        part(0, 12, 24, 13);
        part(22, 8, 26, 12);
        part(30, 20, 8, 12);
        part(48, 8, 52, 5);
        part(52, 15, 26, 7);
    }
    else
    {
        part(0, 10, 18, 14);
        part(18, 6, 40, 17);
        part(24, 0, 26, 4);
        part(24, 23, 8, 13);
        part(40, 23, 16, 12);
        part(58, 7, 42, 4);
        part(58, 13, 42, 4);
        part(72, 5, 5, 14);
        part(90, 5, 5, 14);
    }
}

// Specialization, gadget, grenade and scanner with their keys, and how long
// each one takes. The one in hand is lit.
void kitBar(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
    const auto &p = s.fighters[size_t(h.local)];
    const auto &b = spec(p.build);
    // Three compact squares: the picture, its key and, while it recharges, the seconds left.
    const char *keys[] = {"Q", "2", "3"};
    constexpr Gear held[] = {Gear::Beam, Gear::Gadget, Gear::Grenade};
    for (int i = 0; i < 3; i++)
    {
        constexpr float w = 56;
        const float x = 640 + (float(i) - 1.5f) * (w + 6) + 3, y = 650;
        float ready = i == 0   ? std::clamp(p.energy, 0.f, 1.f)
                      : i == 1 ? 1 - std::clamp(p.gadget / b.gadgetDelay, 0.f, 1.f)
                               : 1 - std::clamp(p.grenade / b.grenadeDelay, 0.f, 1.f);
        // The dash keeps several uses in its gauge.
        const bool usable = i == 0 ? p.energy >= (p.build == Build::Medium ? kit::beamStart : b.cost - .001f)
                                   : ready >= 1;
        const bool busy = (i == 0 && (p.beam >= 0 || p.motor.dashTime > 0)) || (i == 1 && p.cloak > 0);
        const bool inHand = p.gear == held[i];
        const Color tone = busy ? lime : usable ? cyan : muted;
        c.rect(x, y, w, 46, inHand ? Color{24, 62, 86, 236} : Fade(dark, .72f));
        c.rect(x, y + 43, w, 3, {60, 76, 108, 160});
        c.rect(x, y + 43, w * (i == 1 && p.cloak > 0 ? p.cloak / kit::cloakTime : ready), 3, tone);
        if (inHand)
        {
            DrawRectangleLinesEx({x, y, w, 46}, 1.5f, cyan);
        }
        if (i == 0 && p.build == Build::Light)
        {
            for (int k = 1; k < 3; k++)
            {
                c.rect(x + w / 3 * float(k) - 1, y + 41, 2, 5, dark);
            }
        }
        const Color ink = usable || busy ? WHITE : Fade(WHITE, .32f);
        // The specialization recharges too: count it down like the others.
        const float wait = EquipmentControls::cooldown(p, held[i]);
        const bool counting = !usable && wait > 0;
        const Vector2 o{x + w / 2 + 4, y + 22};
        if (counting)
        {
            c.text(std::to_string(int(std::ceil(wait))), o.x, o.y, 20, WHITE, .5f, true);
        }
        else
        {
            kitIcon(p.build, i, o, 12, ink, {7, 13, 31, 255});
        }
        c.rect(x + 3, y + 3, 15, 15, usable || busy ? tone : Color{70, 86, 118, 255});
        c.text(keys[i], x + 10.5f, y + 10.5f, 12, dark, .5f, true);
    }
}

// The three builds side by side: shown while waiting to come out.
void buildCards(Canvas &c, const HudInfo &h, Texture hud)
{
    const auto &p = h.state->fighters[size_t(h.local)];
    c.text("ELIGE TU CLASE Y TU ARMA", 640, 480, 16, cyan, .5f, true, 2);
    c.text("Pulsa otra vez el número de tu clase para cambiar de arma", 640, 499, 13, muted, .5f);
    for (int i = 0; i < kBuildCount; i++)
    {
        const auto &b = kBuilds[size_t(i)];
        const bool chosen = int(p.wanted) == i;
        const float x = 640 + float(i - 1) * 262 - 126, y = 510;
        c.rect(x, y, 252, 116, chosen ? Color{24, 62, 86, 242} : Fade(dark, .88f));
        c.rect(x, y, 252, 3, chosen ? cyan : line);
        c.rect(x + 12, y + 14, 22, 22, chosen ? cyan : WHITE);
        c.text(std::to_string(i + 1), x + 23, y + 24, 17, dark, .5f, true);
        c.text(b.name, x + 44, y + 25, 20, WHITE, 0, true, 1);
        c.text(std::to_string(b.health) + " VIDA", x + 240, y + 25, 15, chosen ? cyan : muted, 1, true);
        // The weapon it comes out with is lit and underlined, the other dim.
        for (int k = 0; k < 2; k++)
        {
            const bool armed = chosen && int(p.arm) == k;
            const float cx = x + (k ? 182.f : 64.f);
            weaponIcon(hud, k ? b.secondary : b.primary, {cx, y + 58}, 76, 24,
                       armed ? cyan : chosen ? Fade(WHITE, .3f) : Fade(WHITE, .75f));
            if (armed)
            {
                c.rect(cx - 40, y + 73, 80, 2, cyan);
            }
        }
        const char *names[] = {b.ability, b.gadget, b.grenade};
        for (int k = 0; k < 3; k++)
        {
            kitIcon(Build(i), k, {x + 44 + float(k) * 82, y + 86}, 8, chosen ? cyan : muted, {7, 13, 31, 255});
            c.text(names[k], x + 44 + float(k) * 82, y + 105, 10, muted, .5f, true, 0);
        }
    }
}

// How long is left, the event in progress and, for a moment, its title card.
void showPanel(Canvas &c, const HudInfo &h)
{
    const auto &l = h.state->match.heist;
    if (l.show == Show::None || h.state->match.phase != Phase::Playing)
    {
        return;
    }
    const int passed = heist::showTicks - int(l.showTimer);
    const string name = showTitle(l.show);
    const float w = c.width(name, 15, true, 1) + 74;
    c.rect(640 - w / 2, 141, w, 25, {68, 30, 124, 232});
    c.rect(640 - w / 2, 164, w * float(l.showTimer) / float(heist::showTicks), 2, violet);
    c.text(name, 640 - w / 2 + 13, 153, 15, WHITE, 0, true, 1);
    c.text(seconds(l.showTimer), 640 + w / 2 - 11, 153, 15, violet, 1, true);
    const float t = float(passed) / float(kTickRate);
    if (t < 3.4f)
    {
        const float in = 1 - std::pow(1 - std::min(1.f, t * 3), 3.f), alpha = std::min(1.f, (3.4f - t) * 2.5f);
        const float y = 196, full = 1280 + 2 * c.dx;
        c.rect(640 - full / 2 * in, y - 41, full * in, 82, Fade({48, 16, 96, 255}, .86f * alpha));
        c.rect(640 - full / 2 * in, y - 41, full * in, 3, Fade(violet, alpha));
        c.rect(640 - full / 2 * in, y + 38, full * in, 3, Fade(violet, alpha));
        c.text("EVENTO", 640, y - 22, 15, Fade(violet, alpha), .5f, true, 6);
        c.text(name, 640, y + 9, 43, Fade(WHITE, alpha), .5f, true, 3 + 5 * (1 - in));
    }
}

// The other pilots of the squad.
void squadList(Canvas &c, const HudInfo &h)
{
    // The other pilots of the squad, one slim line each, above the health panel.
    const auto &s = *h.state;
    std::vector<int> mates;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        if (s.fighters[size_t(i)].active && i != h.local && s.allied(h.local, i))
        {
            mates.push_back(i);
        }
    }
    const float x = 28 - c.dx;
    float y = 604 + c.dy - float(mates.size()) * 26;
    for (int i : mates)
    {
        const auto &f = s.fighters[size_t(i)];
        const Color tone = pilotColor(s, i);
        c.rect(x, y, 200, 22, Fade(dark, .55f));
        c.text(string(1, spec(f.build).name[0]), x + 11, y + 11, 13, tone, .5f, true);
        c.text(f.name, x + 26, y + 11, 15, f.alive() ? WHITE : red, 0, true);
        if (f.alive())
        {
            const float life = std::clamp(float(f.health) / float(std::max<int>(1, f.vitality)), 0.f, 1.f);
            c.rect(x + 122, y + 9, 66, 4, Fade(dark, .8f));
            c.rect(x + 122, y + 9, 66 * life, 4, life < .35f ? red : WHITE);
            if (s.match.hauling(i))
            {
                DrawPoly({x + 112, y + 11}, 4, 5, 0, gold);
            }
        }
        else
        {
            c.text(f.respawn > 0 ? std::to_string(int(std::ceil(f.respawn))) + " s" : "CAÍDO", x + 188, y + 11, 13,
                   red, 1, true);
        }
        y += 26;
    }
}

// What the use key does here, or how far along it is.
void heistPrompt(Canvas &c, const HudInfo &h)
{
    const auto &s = *h.state;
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
    // A cable within reach: E takes hold of it.
    if (me.motor.zip < 0 && task == Task::None)
    {
        for (size_t i = 0; i < h.map->transits.size(); i++)
        {
            const auto &cable = h.map->transits[i];
            if (cable.kind != TransitKind::Zip || (h.physics && h.physics->severed(int(i))))
            {
                continue;
            }
            const Vec3 along =
                cable.rope ? Vec3{0, cable.exit.y - cable.entrance.y, 0} : cable.exit - cable.entrance;
            const float t = std::clamp((me.motor.position - cable.entrance).dot(along) / along.lengthSq(), 0.f, 1.f);
            const Vec3 d = me.motor.position - (cable.entrance + along * t);
            if (d.flat().length() < tuning::zipReach && d.y > -tuning::zipBelow && d.y < tuning::zipAbove)
            {
                c.rect(640 - 70, 432, 140, 30, Fade(dark, .84f));
                c.rect(640 - 64, 437, 20, 20, WHITE);
                c.text("E", 640 - 54, 447, 15, dark, .5f, true);
                c.text(cable.rope ? "TREPAR" : "TIROLINA", 640 - 36, 447, 15, WHITE, 0, true, .8f);
                return;
            }
        }
    }
    if (task == Task::None && (s.match.hauling(h.local) || me.holding >= 0))
    {
        return; // both hands full
    }
    // Things to pick up: a figure of the squad, or else a canister.
    // The same choice the simulation makes when E is pressed.
    const int grabbable = h.physics ? s.grabbable(h.local, *h.physics) : -1;
    const bool figure = grabbable >= 0 && grabbable < Fighter::kLoot,
               barrel = grabbable >= Fighter::kBarrel, loot = grabbable >= Fighter::kLoot && !barrel;
    if ((figure || barrel || loot) && me.task == Task::None)
    {
        string grab = figure ? "LLEVAR" : loot ? "COGER EL BOTÍN" : "COGER EL BIDÓN";
        float w = c.width(grab, 15, true, .8f) + 46;
        c.rect(640 - w / 2, 396, w, 28, Fade(dark, .84f));
        c.rect(640 - w / 2 + 6, 401, 18, 18, WHITE);
        c.text("E", 640 - w / 2 + 15, 409, 14, dark, .5f, true);
        c.text(grab, 640 - w / 2 + 34, 409, 15, WHITE, 0, true, .8f);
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
    for (int i = 0; i < heist::loots && task == Task::None; i++)
    {
        const auto &l = s.match.heist.loot[size_t(i)];
        if (l.status == LootStatus::Locked && near(s.vault(*h.map, i).position, heist::reach))
        {
            task = Task::Vault;
        }
        if (l.status == LootStatus::Transfer && l.owner != me.squad && near(l.position, heist::reach))
        {
            task = Task::Station;
        }
    }
    if (task == Task::None)
    {
        return;
    }
    string label = "MANTÉN   " + (task == Task::Revive ? "REANIMAR A " + who
                   : task == Task::Station ? string("ROBAR LA TRANSFERENCIA")
                                           : string("ABRIR LA CAJA FUERTE"));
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
        title = "VICTORIA  /  " + (squads ? string(heist::names[best.squad]) : best.name);
    }
    c.text(title, 267, 137, 33, cyan, 0, true);
    c.text(string(arenaTitle(h.map->arena)) + "    /    " + goalText(s.match), 1012, 137, 18, muted, 1);
    c.text("NOMBRE", 295, 202, 18, muted);
    c.text("BAJAS", 702, 202, 18, muted, 1);
    c.text("MUERTES", 855, 202, 18, muted, 1);
    c.text(squads ? "ESCUADRA" : coreMode ? "PUNTOS" : "SCORE", 1009, 202, 18, muted, 1);
    const bool four = squads && s.match.heist.squads == 4;
    const float row = four ? 27.f : 36.f;
    float y = squads ? 236.f : 242.f;
    int shown = -1;
    for (int n : ranking(s))
    {
        const auto &p = s.fighters[size_t(n)];
        Color color = n == h.local ? cyan : WHITE;
        if (squads && shown >= 0 && shown != p.squad)
        {
            y += four ? 4 : 8;
        }
        const bool leads = shown != p.squad;
        shown = p.squad;
        c.rect(262, y - row / 2, 754, row, n == h.local ? Color{36, 71, 93, 255} : Fade(dark, .55f));
        c.rect(262, y - row / 2, 5, row, pilotColor(s, n));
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
        y += squads ? row + 1 : 42.f;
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
    float lower = vertical ? floorHeight(map, deck - 1) - 4.1f : -6.f;
    float upper = vertical ? floorHeight(map, deck - 1) + 4.1f : 5.34f;
    float cut = vertical ? upper : 6.35f;
    const auto &bounds = map.bounds;
    float span = std::max(bounds.max.x - bounds.min.x, bounds.max.z - bounds.min.z);
    const float unit = span / n;
    std::vector<float> level(n * n, -100);
    if (map.terrain)
    {
        const auto &h = map.terrain;
        for (int z = 0; z < n; ++z)
        {
            for (int x = 0; x < n; ++x)
            {
                const float u = bounds.min.x + (x + .5f) * unit, v = bounds.min.z + (z + .5f) * unit;
                if (std::abs(u) <= (h.columns - 1)*h.step*.5f && std::abs(v) <= (h.rows - 1)*h.step*.5f)
                {
                    level[z*n+x] = h.height(u, v);
                }
            }
        }
    }
    // The buildings that can fall are not among the props.
    auto blocks = map.props;
    for (const auto &s : map.building.slabs)
    {
        if (s.loose)
        {
            continue;
        }
        const Vec3 n = s.u.cross(s.v);
        Prop p;
        p.zone = n.y > .5f ? "deck" : "wall";
        p.basis = Mat3{};
        for (int k = 0; k < 3; k++)
        {
            const Vec3 axis = k == 0 ? s.u : k == 1 ? s.v : n;
            p.basis.m[0][k] = axis.x;
            p.basis.m[1][k] = axis.y;
            p.basis.m[2][k] = axis.z;
        }
        p.colliderHalf = Vec3{s.width, s.height, s.depth} * .5f;
        p.colliderCenter = s.corner + s.u * p.colliderHalf.x + s.v * p.colliderHalf.y + n * p.colliderHalf.z;
        blocks.push_back(std::move(p));
    }
    for (const auto &p : blocks)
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
                    if (vertical && p.zone != "deck" && p.zone != "shaft" && p.zone != "ramp" && !(map.terrain && p.zone == "slab"))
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
    const float span = std::max(map.bounds.max.x - map.bounds.min.x, map.bounds.max.z - map.bounds.min.z);
    // A big district shows the 150 m around the pilot instead of all of it.
    const float view = span > 180 ? 150.f : span;
    const Vec3 mine = h.state->fighters[size_t(h.local)].motor.position;
    const float vx = view < span ? std::clamp(mine.x - view / 2, map.bounds.min.x, map.bounds.min.x + span - view)
                                 : map.bounds.min.x;
    const float vz = view < span ? std::clamp(mine.z - view / 2, map.bounds.min.z, map.bounds.min.z + span - view)
                                 : map.bounds.min.z;
    const float k = size / view;
    auto to = [&](Vec3 p) { return Vector2{x0 + (p.x - vx) * k, y0 + (p.z - vz) * k}; };
    // What lies outside the window waits on its edge.
    auto edge = [&](Vector2 q) {
        return Vector2{std::clamp(q.x, x0 + 6, x0 + size - 6), std::clamp(q.y, y0 + 6, y0 + size - 6)};
    };
    c.rect(x0 - 8, y0 - 8, size + 16, size + 16, Fade(dark, .88f));
    BeginScissorMode(int((x0 - 7 + c.dx) * c.scale), int((y0 - 7 + c.dy) * c.scale), int((size + 14) * c.scale),
                     int((size + 14) * c.scale));
    for (int i = 1; i <= 5; i++)
    {
        c.rect(x0 + i * size / 6, y0, 1, size, Fade(muted, .10f));
        c.rect(x0, y0 + i * size / 6, size, 1, Fade(muted, .10f));
    }
    {
        const float u = float(plan.width) / span, v = float(plan.height) / span;
        DrawTexturePro(plan, {(vx - map.bounds.min.x) * u, (vz - map.bounds.min.z) * v, view * u, view * v},
                       {x0, y0, size, size}, {}, 0, WHITE);
    }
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
        for (size_t k = 0; k < map.transits.size(); k++)
        {
            const auto &t = map.transits[k];
            if (std::abs(t.entrance.y - floorHeight(map, deck - 1)) > 4.f || (h.physics && h.physics->severed(int(k))))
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
        if (deck && std::abs(spot.position.y - floorHeight(map, deck - 1)) > 4.f)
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
        Vector2 centre = edge(to(where));
        bool here = !deck || std::abs(where.y - floorHeight(map, deck - 1)) <= 4.f;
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
        auto spot = [&](Vec3 where, Color tone, float r, bool solid) {
            Vector2 q = edge(to(where));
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
            const auto &ping = h.feedback.pings[size_t(i)];
            if (h.time >= ping.since && h.time - ping.since < kit::pingTime && (h.local == i || s.allied(h.local, i)))
            {
                spot(ping.at, cyan, 5, true);
            }
        }
        for (int box = 0; box < heist::loots; box++)
        {
            const auto &l = s.match.heist.loot[size_t(box)];
            if (l.status == LootStatus::Loose || l.status == LootStatus::Carried)
            {
                for (int i : l.station)
                {
                    spot(map.stations[size_t(i)].position, mint, 5, false);
                }
            }
            Vec3 where = l.status <= LootStatus::Locked ? map.vaults[l.vault].position : lootPosition(s, l);
            Color tone = l.status == LootStatus::Transfer ? squadColor(l.owner) : gold;
            if (l.status != LootStatus::Waiting)
            {
                float wave = h.time * 1.1f - std::floor(h.time * 1.1f);
                DrawRing(edge(to(where)), 4 + 8 * wave, 5.4f + 8 * wave, 0, 360, 24, Fade(tone, (1 - wave) * .8f));
            }
            spot(where, tone, 5.4f, l.status != LootStatus::Waiting);
            Vector2 q = edge(to(where));
            c.text(string(1, char('A' + box)), q.x + (q.x > x0 + size - 20 ? -12.f : 12.f), q.y, 13, tone, .5f, true);
        }
    }
    DrawTriangle(point(9, 0), point(-6, -6), point(-6, 6), dark);
    DrawTriangle(point(7, 0), point(-4, -4.4f), point(-4, 4.4f), me.alive() ? cyan : red);
    EndScissorMode();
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
    if (p.cloak > 0 && p.alive())
    {
        // Cloaked: cold edges that breathe, and the time left under the crosshair.
        const float breathe = .5f + .12f * std::sin(h.time * 5), fade = std::min(1.f, p.cloak * 2);
        const Color edge = Fade(Color{70, 200, 255, 255}, breathe * fade);
        const int W = int(1280 + 2 * c.dx), H = int(720 + 2 * c.dy), X0 = int(-c.dx), Y0 = int(-c.dy);
        DrawRectangleGradientV(X0, Y0, W, 120, edge, BLANK);
        DrawRectangleGradientV(X0, Y0 + H - 120, W, 120, BLANK, edge);
        DrawRectangleGradientH(X0, Y0, 160, H, edge, BLANK);
        DrawRectangleGradientH(X0 + W - 160, Y0, 160, H, BLANK, edge);
        const float share = std::clamp(p.cloak / kit::cloakTime, 0.f, 1.f);
        c.text("CAMUFLADO", 640, 410, 15, Fade(cyan, fade), .5f, true, 2);
        c.rect(590, 422, 100, 3, Fade(dark, .7f * fade));
        c.rect(590, 422, 100 * share, 3, Fade(cyan, fade));
    }
    if (h.dash > 0)
    {
        // The charge: streaks rushing out from the centre and a rim in the squad colour.
        const float k = h.dash;
        const Color tone = pilotColor(s, h.local);
        Color edge = Fade(tone, .28f * k);
        DrawRectangleGradientH(int(-c.dx), int(-c.dy), 220, int(720 + 2 * c.dy), edge, BLANK);
        DrawRectangleGradientH(int(1280 + c.dx - 220), int(-c.dy), 220, int(720 + 2 * c.dy), BLANK, edge);
        uint32_t hash = 2166136261u;
        for (int i = 0; i < 46; i++)
        {
            hash = (hash ^ uint32_t(i * 7919)) * 16777619u;
            const float a = float(hash % 6283) / 1000.f;
            const float speed = .6f + float((hash >> 13) % 100) / 100.f;
            const float travel = std::fmod(h.time * 2.4f * speed + float((hash >> 7) % 100) / 100.f, 1.f);
            const float inner = 260 + 420 * travel, outer = inner + 90 + 120 * k;
            const Vector2 d{std::cos(a), std::sin(a) * .62f};
            DrawLineEx({640 + d.x * inner, 360 + d.y * inner}, {640 + d.x * outer, 360 + d.y * outer},
                       1.5f + 1.5f * k, Fade(WHITE, .5f * k * (1 - travel)));
        }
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
        if (!q.alive() || i == h.local || h.scoped || (q.cloak > 0 && !s.allied(h.local, i)))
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
        float life = std::clamp(float(q.health) / float(std::max<int>(1, q.vitality)), 0.f, 1.f);
        c.rect(at.x - w / 2, at.y + 11, w, 3, Fade(BLACK, .55f));
        c.rect(at.x - w / 2, at.y + 11, w * life, 3, life < .35f ? red : pilotColor(s, i));
        c.text(label, at.x, at.y, 17, q.protection > 0 ? cyan : mate ? pilotColor(s, i) : WHITE, .5f);
    }
    const bool squads = s.match.mode == GameMode::Heist;
    const bool alone = h.map->arena == Arena::Proving; // nothing to rob, nobody to beat
    if (squads && !alone)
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
    const bool headshot = h.time - feedback.headTime < .3f;
    // An elimination: a red cross that pops out of the crosshair and a ring
    // of light running away from it.
    if (p.alive() && killAge < .55f && !feedback.defeated.empty())
    {
        const float pop = 1 + .6f * std::exp(-killAge * 16), alpha = std::min(1.f, (.55f - killAge) * 5);
        const Color kill{255, 58, 52, 255};
        for (int i = 0; i < 4; i++)
        {
            float a = kPi / 4 + float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            Vector2 start{640 + 5 * pop * d.x, 360 + 5 * pop * d.y}, end{640 + 22 * pop * d.x, 360 + 22 * pop * d.y};
            DrawLineEx(start, end, 8, Fade(dark, alpha * .7f));
            DrawLineEx(start, end, 4.5f, Fade(kill, alpha));
        }
        const float ring = 26 + killAge * 260;
        DrawRing({640, 360}, ring, ring + 3, 0, 360, 48, Fade(WHITE, alpha * .45f));
    }
    if (p.alive() && h.hitMarker > 0 && killAge >= .55f)
    {
        bool confirmed = false;
        float gap = 6 + 14 * std::pow(std::clamp(h.hitMarker * 4, 0.f, 1.f), 3.f);
        const Color headTone{255, 92, 58, 255};
        Color mark = Fade(confirmed ? amber : headshot ? headTone : WHITE, std::min(1.f, h.hitMarker * 6));
        const float size = headshot ? 12 : 9;
        for (int i = 0; i < 4; i++)
        {
            float a = kPi / 4 + float(i) * kPi / 2;
            Vector2 d{std::cos(a), std::sin(a)};
            Vector2 start{640 + gap * d.x, 360 + gap * d.y}, end{start.x + size * d.x, start.y + size * d.y};
            DrawLineEx(start, end, 5, Fade(dark, .6f));
            DrawLineEx(start, end, confirmed || headshot ? 3.5f : 2.f, mark);
        }
    }
    // The damage dealt to the same target, added up while the hits keep coming.
    if (const float age = h.time - feedback.damageNumberTime; p.alive() && age < .75f && feedback.damageNumber > 0)
    {
        const float alpha = std::min(1.f, (.75f - age) * 4);
        const float rise = 6 * age + 10 * std::exp(-age * 18);
        const bool head = h.time - feedback.headTime < .75f && feedback.headTime >= feedback.damageNumberTime - .65f;
        const std::string number = std::to_string(feedback.damageNumber);
        c.text(number, 683, 330 - rise, head ? 25 : 21, Fade(dark, alpha * .7f), 0, true);
        c.text(number, 681, 328 - rise, head ? 25 : 21, Fade(head ? Color{255, 196, 70, 255} : WHITE, alpha), 0, true);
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
        if (!alone)
        {
            heistPanel(c, h);
        }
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
    // The network badge only when there is a network to speak of.
    if (h.demo || h.ping >= 0)
    {
        c.rect(1154, 22, 98, 27, Fade(dark, .78f));
        c.text(h.demo ? "DEMO" : std::to_string(h.ping) + " ms", 1240, 35, 16, muted, 1, true);
    }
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
    const int vitality = squads ? std::max<int>(1, p.vitality) : 100;
    Color healthColour = health * 100 < 35 * vitality ? red : lime;
    rlPushMatrix();
    rlTranslatef(-c.dx, c.dy, 0);
    panelAt(28, 614, 239, false, healthColour);
    c.text(std::to_string(health), 111, 644, 40, WHITE, 1, true);
    DrawTexturePro(hud, {1819, 511, 50, 50}, {117, 628, 29, 29}, {}, 0, WHITE);
    c.text(squads ? spec(p.build).name : "VIDA", 159, 643, 17, muted, 0, true, 1.9f);
    gauge(44, 666, 20, (health * 20 + vitality - 1) / vitality, 209, healthColour);
    if (s.match.phase == Phase::Playing && p.alive() && !p.motor.grounded)
    {
        // Beside the health panel: the corner above it belongs to the squad.
        rlPushMatrix();
        rlTranslatef(252, 59, 0);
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
        rlPopMatrix();
    }
    Weapon w = arsenal.current;
    int clip = arsenal.clip[size_t(w)], reserve = arsenal.reserve[size_t(w)];
    Color ammoColour = clip <= spec(w).magazine / 4 ? red : cyan;
    rlTranslatef(2 * c.dx, 0, 0);
    const bool loaded = s.match.hauling(h.local);
    panelAt(1003, 614, 249, true, loaded ? gold : ammoColour);
    if (loaded)
    {
        c.text(money(s.match.heist.prize()), 1022, 637, 27, gold, 0, true);
        c.text("CLIC    /    LANZAR EL BOTÍN", 1022, 664, 14, WHITE, 0, true, .7f);
    }
    else if (p.holding >= 0)
    {
        constexpr const char *barrels[] = {"EXPLOSIVO", "INCENDIARIO", "DE GAS"};
        const bool figure = p.holding < Fighter::kBarrel;
        c.text(figure ? s.fighters[size_t(p.holding)].name
                      : "BIDÓN " + string(barrels[size_t(h.map->barrels[size_t(p.holding - Fighter::kBarrel)].kind)]),
               1022, 637, figure ? 25.f : 20.f, figure ? mint : amber, 0, true);
        c.text("CLIC    /    LANZAR", 1022, 664, 14, WHITE, 0, true, .7f);
    }
    else
    {
        c.text(std::to_string(clip), 1076, 643, 40, clip <= spec(w).magazine / 4 ? red : WHITE, 1, true);
        if (!squads)
        {
            c.text("/ " + std::to_string(reserve), 1086, 648, 19, muted, 0, true);
        }
        weaponIcon(hud, w, {1193, 642}, 81, 29, WHITE);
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
    const Weapon pair[] = {spec(p.build).primary, spec(p.build).secondary};
    for (int n = (squads ? 2 : kWeaponCount) - 1; !arsenalMode && !loaded && p.holding < 0 && n >= 0; n--)
    {
        const int i = squads ? int(pair[n]) : n;
        if (!arsenal.has(Weapon(i)))
        {
            continue;
        }
        x -= 58;
        bool current = Weapon(i) == w;
        c.rect(x, 577, 58, 29, current ? Color{26, 76, 99, 228} : Fade(dark, .8f));
        c.rect(x, 604, 58, 2, current ? cyan : line);
        // In Atraco 1 draws the weapon and X swaps the pair.
        c.text(squads ? (current ? "1" : "X") : std::to_string(n + 1), x + 11, 591, 15, current ? cyan : WHITE, .5f,
               true);
        weaponIcon(hud, Weapon(i), {x + 35, 591}, 31, 18,
                   squads || arsenal.ammo(Weapon(i)) > 0 ? (current ? cyan : WHITE) : Fade(WHITE, .3f));
        x -= 5;
    }
    rlTranslatef(-c.dx, 0, 0);
    if (squads && p.alive() && s.match.phase == Phase::Playing)
    {
        kitBar(c, h);
    }
    rlPopMatrix();
    if (squads && !alone)
    {
        heistPrompt(c, h);
    }
    if (arsenal.reloading > 0 && p.alive() && !s.match.hauling(h.local) && p.holding < 0)
    {
        float k = 1 - arsenal.reloading / spec(w).reloadTime;
        c.rect(583, 447, 114, 4, panel);
        c.rect(583, 447, 114 * k, 4, amber);
        c.text("RECARGANDO", 640, 425, 20, amber, .5f, true);
    }
    else if (arsenal.ammo(w) == 0 && !loaded && !squads && p.alive())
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
                                             : "ELIMINADO";
        string text = feedback.defeated;
        if (feedback.streak >= 3)
        {
            text += "   /   RACHA " + std::to_string(feedback.streak);
        }
        float left = c.width(badge, 17, true, 1) + 26, right = c.width(text, 20) + 26;
        float x0 = 640 - (left + right) * .5f;
        Color highlight = feedback.multi > 1 ? amber : Color{255, 58, 52, 255};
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
    if (!p.alive() && s.match.phase == Phase::Playing)
    {
        // Down: who did it, big and in their colour, and a small clock to the
        // way back, out of the way of the view.
        const bool known = p.lastAttacker >= 0 && p.lastAttacker != h.local;
        const float x0 = 640 - 190, y0 = 300, wide = 380, tall = 78;
        c.rect(x0, y0, wide, tall, Fade(dark, .82f));
        c.rect(x0, y0, wide, 3, red);
        c.text(known ? "TE HA ABATIDO" : "HAS CAÍDO", x0 + 18, known ? y0 + 22 : y0 + tall / 2, known ? 13.f : 24.f,
               known ? muted : WHITE, 0, true, 2);
        if (known)
        {
            const auto &k = s.fighters[size_t(p.lastAttacker)];
            c.text(k.name, x0 + 18, y0 + 52, 28, pilotColor(s, p.lastAttacker), 0, true, 1);
        }
        const Vector2 dial{x0 + wide - 42, y0 + tall / 2};
        const float total = std::max(p.respawn, squads ? heist::respawn : 3.f);
        DrawCircleV(dial, 27, Fade(panel, .9f));
        DrawRing(dial, 24, 28, -90, -90 + 360 * std::clamp(p.respawn / total, 0.f, 1.f), 40, red);
        c.text(std::to_string(std::max(1, int(std::ceil(p.respawn)))), dial.x, dial.y + 1, 24, WHITE, .5f, true);
        if (squads && s.members(p.squad, true) > 0)
        {
            c.text("Tu escuadra puede reanimarte con la tecla E", 640, y0 + tall + 18, 16, WHITE, .5f);
        }
        if (squads)
        {
            buildCards(c, h, hud);
        }
    }
    if (s.match.phase == Phase::Countdown)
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
            c.text("Abatido por " + s.fighters[size_t(p.lastAttacker)].name, 640, squads ? 470.f : 440.f, 18, muted,
                   .5f);
        }
        if (squads)
        {
            buildCards(c, h, hud);
        }
    }
    if (const float age = h.time - h.cashoutTime; squads && age >= 0 && age < 3.4f && h.cashoutSquad >= 0)
    {
        // A vault paid out: a banner across the screen and the sum counting up.
        const bool ours = h.cashoutSquad == p.squad;
        const Color tone = squadColor(h.cashoutSquad);
        const float in = 1 - std::pow(1 - std::min(1.f, age * 4), 3.f), alpha = std::min(1.f, (3.4f - age) * 3);
        const float full = 1280 + 2 * c.dx, y = 214;
        c.rect(640 - full / 2 * in, y - 58, full * in, 116, Fade(dark, .72f * alpha));
        c.rect(640 - full / 2 * in, y - 58, full * in, 4, Fade(tone, alpha));
        c.rect(640 - full / 2 * in, y + 54, full * in, 4, Fade(tone, alpha));
        c.text(ours ? "¡COBRO COMPLETADO!" : "COBRO DE " + string(heist::names[h.cashoutSquad]), 640, y - 32, 17,
               Fade(gold, alpha), .5f, true, 4);
        const int shown = int(float(h.cashoutAmount) * std::min(1.f, age / .9f));
        const float pop = 1 + .25f * std::exp(-std::max(0.f, age - .9f) * 10) * (age > .9f ? 1.f : 0.f);
        c.text("+" + money(shown), 642, y + 16, 64 * pop, Fade(dark, alpha * .6f), .5f, true, 2);
        c.text("+" + money(shown), 640, y + 14, 64 * pop, Fade(ours ? gold : tone, alpha), .5f, true, 2);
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
    if (board.id)
    {
        UnloadRenderTexture(board);
    }
    if (terminal.id)
    {
        UnloadRenderTexture(terminal);
    }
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

// Render into the face of the tablet or the medical tool. Use the same
// authoritative progress as the HUD so interrupted actions never run on.
Texture Interface::deviceScreen(const HudInfo &hudInfo)
{
    if (!hudInfo.state || hudInfo.local < 0 || hudInfo.state->match.mode != GameMode::Heist)
    {
        return {};
    }
    const auto &me = hudInfo.state->fighters[size_t(hudInfo.local)];
    const bool stealing = me.task == Task::Station;
    const bool reader = stealing || me.task == Task::Vault;
    if (!me.alive() || (!reader && me.gear != Gear::Beam))
    {
        return {};
    }
    if (!terminal.id)
    {
        terminal = LoadRenderTexture(336,448);
        SetTextureFilter(terminal.texture,TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(terminal.texture,TEXTURE_WRAP_CLAMP);
    }
    auto centre = [&](const string &str, float y, float size, Color ink, float space=1) {
        float w=MeasureTextEx(title,str.c_str(),size,space).x;
        DrawTextEx(title,str.c_str(),{168-w*.5f,y-size*.5f},size,space,ink);
    };
    BeginTextureMode(terminal);
    ClearBackground({7,14,25,255});
    if (reader)
    {
        const float k=std::clamp(float(me.taskTicks)/taskDuration(me.task),0.f,1.f);
        const Color tone=stealing ? Color{255,113,65,255}:cyan;
        DrawRectangle(0,0,336,62,tone);
        centre((stealing?string("ROBO  "):string("CAJA  "))+(me.box ? "B" : "A"),31,35,dark,3);
        for(int x=0;x<336;x+=24) DrawLine(x,62,x,448,{19,33,50,255});
        for(int y=62;y<448;y+=24) DrawLine(0,y,336,y,{19,33,50,255});
        const Vector2 at{168,206};
        for(int i=0;i<32;++i)
        {
            float a=270+float(i)*11.25f;
            DrawRing(at,95,111,a,a+9,4, float(i)/32<k ? tone:Color{61,79,99,255});
        }
        DrawRing(at,85,87,0,360,64,Fade(tone,.54f));
        centre(std::to_string(int(k*100))+"%",206,53,WHITE);
        centre(money(hudInfo.state->match.heist.prize()),355,39,gold);
        DrawRectangle(24,396,288,18,{26,49,71,255});
        DrawRectangle(24,396,int(288*k),18,tone);
    }
    else
    {
        const Color tone=me.energy<kit::beamStart ? red:mint;
        DrawRectangle(144,54,48,153,tone);
        DrawRectangle(94,103,148,55,tone);
        centre(std::to_string(int(std::round(me.energy*100)))+"%",302,119,WHITE);
        DrawRectangle(22,392,292,30,{52,75,92,255});
        DrawRectangle(22,392,int(292*me.energy),30,tone);
    }
    EndTextureMode();
    return terminal.texture;
}

// The giant screens of Distrito: the money of each squad and the last news.
Texture Interface::billboard(const HudInfo *h, float time)
{
    constexpr int w = 1264, height = 400;
    if (!board.id)
    {
        board = LoadRenderTexture(w, height);
        SetTextureFilter(board.texture, TEXTURE_FILTER_BILINEAR);
    }
    auto text = [&](const string &s, float x, float y, float size, Color color, float align = .5f, float spacing = 2) {
        float length = MeasureTextEx(title, s.c_str(), size, spacing).x;
        DrawTextEx(title, s.c_str(), {x - length * align, y - size * .5f}, size, spacing, color);
    };
    BeginTextureMode(board);
    ClearBackground({8, 12, 30, 255});
    for (int i = 0; i < 12; i++)
    {
        float x = std::fmod(float(i) * 140 + time * 34, 1680.f) - 210;
        DrawTriangle({x + 90, 0}, {x, height}, {x + 60, height}, {22, 30, 66, 255});
        DrawTriangle({x + 90, 0}, {x + 60, height}, {x + 150, 0}, {22, 30, 66, 255});
    }
    if (h && h->state->match.mode == GameMode::Heist)
    {
        const auto &s = *h->state;
        const auto &l = s.match.heist;
        const int leader = l.leader();
        for (int i = 0; i < l.squads; i++)
        {
            // Three wide ones, or four with less room.
            const float each = l.squads > 3 ? 310.f : 414.f, wide = each - 10;
            const float x = 16 + float(i) * each;
            const Color tone = squadColor(i);
            DrawRectangleRec({x, 18, wide, 206}, {14, 22, 50, 255});
            DrawRectangleRec({x, 18, wide, 12}, tone);
            DrawRectangleRec({x, 214, wide * std::clamp(float(l.cash[size_t(i)]) / float(std::max(1, s.match.goal())),
                                                       0.f, 1.f), 10}, tone);
            text(heist::names[i], x + wide / 2, 76, l.squads > 3 ? 25.f : 30.f, WHITE, .5f, l.squads > 3 ? 1.5f : 3.f);
            text(money(l.cash[size_t(i)]), x + wide / 2, 146, l.squads > 3 ? 54.f : 64.f, tone, .5f, 1);
            if (leader == i)
            {
                DrawTriangle({x + 20, 52}, {x + 32, 76}, {x + 44, 52}, {255, 206, 90, 255});
            }
        }
        const int left = (l.clock + kTickRate - 1) / kTickRate;
        char clock[16];
        std::snprintf(clock, sizeof clock, "%d:%02d", left / 60, left % 60);
        DrawRectangleRec({16, 246, 250, 136}, {14, 22, 50, 255});
        text(clock, 141, 314, 92, WHITE, .5f, 0);
        // The loot that is furthest along, or each one in turns.
        const int box = l.loot[0].status == l.loot[1].status ? int(time / 4) % 2
                        : l.loot[1].status > l.loot[0].status ? 1
                                                              : 0;
        const auto &x = l.loot[size_t(box)];
        const string mark = string("  ") + char('A' + box);
        string news = l.show != Show::None               ? string(showTitle(l.show))
                      : x.status == LootStatus::Waiting  ? "PRÓXIMA CAJA" + mark
                      : x.status == LootStatus::Locked   ? "CAJA DISPONIBLE" + mark
                      : x.status == LootStatus::Transfer ? "TRANSFERENCIA " + string(heist::names[x.owner])
                      : x.status == LootStatus::Carried  ? "BOTÍN EN MARCHA" + mark
                                                         : "BOTÍN SUELTO" + mark;
        const bool hot = l.show != Show::None;
        DrawRectangleRec({282, 246, 966, 136}, hot ? Color{74, 26, 140, 255} : Color{20, 34, 72, 255});
        text(news, 765, 314, std::min(74.f, 1500.f / std::max(1.f, float(news.size())) * 1.15f),
             hot ? WHITE : Color{255, 214, 120, 255});
    }
    else
    {
        text("LASTBULLET", w * .5f, 158, 168, WHITE, .5f, 12);
        text(h && h->map->arena == Arena::Distrito ? "ATRACO EN DISTRITO" : "ATRACO", w * .5f, 296, 62, cyan, .5f, 9);
    }
    EndTextureMode();
    return board.texture;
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
        c.text("PILOTOS    " + std::to_string(total) + " / " + std::to_string(capacity(s.match.mode, h->map->arena)), 211, 227, 19,
               muted, 0, true);
        const bool four = squads && s.match.heist.squads == 4;
        float y = four ? 259.f : squads ? 263.f : 271.f;
        int shown = -1;
        for (int n : ranking(s))
        {
            const auto &p = s.fighters[size_t(n)];
            if (squads && shown != p.squad)
            {
                shown = p.squad;
                c.rect(211, y - (four ? 10 : 12), 369, four ? 18 : 22, Fade(squadColor(shown), .17f));
                c.text(string(heist::names[shown]), 223, y - 1, 15, squadColor(shown), 0, true, 1.2f);
                y += four ? 21 : 26;
            }
            c.rect(211, y - (four ? 8 : 11), 4, four ? 16 : 22, pilotColor(s, n));
            c.text(p.name, 231, y, four ? 17 : 21, n == h->local ? cyan : WHITE);
            c.text(p.bot ? "IA" : n == h->local ? "TÚ" : "EN RED", 580, y, 17, muted, 1);
            y += four ? 18.f : squads ? 25.f : 36.f;
        }
        if (squads)
        {
            // Friends online: all in one squad or one in each, the rest is filled with bots.
            c.text("EQUIPOS", 664, 474, 16, cyan, 0, true, 1.2f);
            c.text("Cada jugador elige su escuadra con ESCUADRA:", 664, 496, 15, WHITE);
            c.text("juntos en la misma o cada uno en una distinta.", 664, 514, 15, WHITE);
            c.text("Los huecos se rellenan con IA.", 664, 532, 15, muted);
        }
        if (squads && c.button("ESCUADRA", 211, 574, 126, 38, false, true))
        {
            squadRequest = (s.fighters[size_t(h->local)].squad + 1) % s.match.heist.squads;
        }
        for (int i = 0; squads && i < kBuildCount; i++)
        {
            const bool chosen = int(s.fighters[size_t(h->local)].wanted) == i;
            if (c.button(kBuilds[size_t(i)].name, 343 + float(i) * 80, 574, 77, 38, chosen, true) ||
                IsKeyPressed(KEY_ONE + i))
            {
                // Again on the chosen one: its other weapon.
                if (chosen)
                {
                    armRequest = 1 - s.fighters[size_t(h->local)].arm;
                }
                else
                {
                    buildRequest = i;
                }
            }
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
            if (floorsOf(*h->map))
            {
                auto &player = h->state->fighters[size_t(h->local)];
                deck = 1 + floorAt(*h->map, player.motor.position.y);
            }
            const size_t first = h->map->arena == Arena::Haneul ? 18 : h->map->arena == Arena::Alameda ? 11 : h->map->arena == Arena::Distrito ? 5 : 0;
            auto &plan = plans[first + size_t(deck)];
            if (!plan.id)
            {
                // Every level at once: climbing a floor must not stall a frame.
                for (int d = deck > 0 ? 1 : 0, floors = floorsOf(*h->map); d <= floors; d++)
                {
                    if (!plans[first + size_t(d)].id)
                    {
                        plans[first + size_t(d)] = floorPlan(*h->map, d);
                    }
                }
            }
            minimap(c, *h, plan, deck);
        }
        if (h->state->match.mode == GameMode::Heist && !IsKeyDown(KEY_TAB) &&
            h->state->match.phase != Phase::Intermission)
        {
            squadList(c, *h);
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
                   ? "E   Coger    /    Mantener E   Usar    /    Q   Especialidad    /    1 - 3   Equipo    /    X   Secundaria"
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
        // Default to full squads in Atraco. The bots
        // give their places up to whoever joins.
        auto room = [&] {
            return capacity(game.mode, settings.arena) - (solo || game.mode == GameMode::Heist ? 1 : 2);
        };
        game.bots = std::clamp(game.bots, solo ? 1 : 0, room());
        int difficulty = int(game.difficulty);
        int mode = int(game.mode);
        c.text(solo ? "JUGAR CON IA" : "CREAR PARTIDA", 80, 224, 29, WHITE, 0, true);
        field("Nombre", settings.name, 1, 269, 16);
        c.text("Mapa", 80, 317, 22, muted);
        for (int i = 0; i < kArenaCount; i++)
        {
            if (c.button(arenaName(Arena(i)), 195 + 84 * float(i), 298, 81, 38, settings.arena == Arena(i), true))
            {
                settings.arena = Arena(i);
                if (settings.arena == Arena::Alameda)
                {
                    mode = int(GameMode::Heist);
                    game.bots = capacity(GameMode::Heist, settings.arena) - 1;
                }
                else if (mode == int(GameMode::Heist) && !heistArena(settings.arena))
                {
                    mode = int(GameMode::Classic);
                }
            }
        }
        if (settings.arena == Arena::Alameda)
        {
            mode = int(GameMode::Heist);
            c.text("Modo", 80, 360, 22, muted);
            c.text(modeTitle(GameMode::Heist), 413, 360, 22, WHITE, .5f);
        }
        else
        {
            c.stepper("Modo", modeTitle(GameMode(mode)), mode, 0, 3, 360);
            if (GameMode(mode) == GameMode::Heist && game.mode != GameMode::Heist)
            {
                settings.arena = heistArena(settings.arena) ? settings.arena : Arena::Distrito;
                game.bots = capacity(GameMode::Heist, settings.arena) - 1;
            }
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
        c.text(squads && squadCount(settings.arena) == 4 ? "Cuatro escuadras de tres. Roba el botín y defiéndelo."
               : squads                           ? "Tres escuadras de tres. Roba el botín y defiéndelo."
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
        c.stepper("Sensibilidad", std::to_string(settings.sensitivity), settings.sensitivity, 1, 15, 276);
        c.stepper("Volumen", std::to_string(settings.volume) + " %", settings.volume, 0, 100, 316, 5);
        c.stepper("Música", std::to_string(settings.music) + " %", settings.music, 0, 100, 356, 5);
        c.stepper("Calidad", profiles[settings.quality], settings.quality, 0, 3, 396);
        c.stepper("Campo visión", std::to_string(settings.fov) + "°", settings.fov, 70, 110, 436, 5);
        const int lines = kResolutions[std::clamp(settings.resolution, 0, kResolutionCount - 1)];
        c.stepper("Resolución", lines ? std::to_string(lines * 16 / 9) + " × " + std::to_string(lines) : "Nativa",
                  settings.resolution, 0, kResolutionCount - 1, 476);
        if (c.button(settings.fullscreen ? "VENTANA" : "PANT. COMPLETA", 80, 500, 161, 38, false, true))
        {
            settings.fullscreen = !settings.fullscreen;
        }
        if (c.button(settings.invertY ? "Y INVERTIDO" : "Y NORMAL", 247, 500, 124, 38, false, true))
        {
            settings.invertY = !settings.invertY;
        }
        if (c.button(settings.reducedMotion ? "CÁMARA FIJA" : "CÁMARA ÁGIL", 377, 500, 151, 38, false, true))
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
            "W A S D",         "Espacio", "Clic izquierdo", "Clic derecho", "R",
            "1 - 3  /  Rueda", "Mantener E", "Q",           "X",            "E",
            "Clic central",    "1 - 3 al reaparecer",       "Tabulador / M / F3 / F10 / Esc"};
        constexpr const char *descriptions[] = {"Moverse",
                                                "Saltar / doble salto",
                                                "Disparar / lanzar lo que lleves",
                                                "Apuntar",
                                                "Recargar",
                                                "Arma, artilugio y granada",
                                                "Atraco: abrir, robar o reanimar",
                                                "Atraco: especialidad de la clase",
                                                "Atraco: arma secundaria",
                                                "Tirolina / coger bidón, botín o compañero",
                                                "Atraco: marcar",
                                                "Atraco: elegir clase",
                                                "Marcador / mapa / depuración / FPS / menú"};
        for (int i = 0; i < 13; i++)
        {
            c.text(keys[i], 80, 257 + float(i) * 22, 17, cyan);
            c.text(descriptions[i], 528, 257 + float(i) * 22, 17, WHITE, 1);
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
void Interface::performance(const FrameMeter &meter)
{
    Canvas c(title, body);
    const auto &f = meter.figures();
    constexpr float w = 268, h = 128, plot = 62, top = 50; // ms at the top of the graph; below the kills
    const float x = 1264 + c.dx - w, y = 290, base = y + h - 8;
    const Color good{110, 225, 160, 255}, slow{255, 205, 90, 255}, bad{255, 85, 85, 255};
    auto number = [](float value, const char *format) {
        char text[32];
        std::snprintf(text, sizeof text, format, double(value));
        return string(text);
    };
    c.rect(x, y, w, h, Fade(BLACK, .68f));
    c.text(number(f.fps, "%.0f") + " FPS", x + 10, y + 17, 24, WHITE);
    c.text(f.low > 0 ? "1% low  " + number(f.low, "%.0f") : "1% low  --", x + w - 10, y + 17, 19, cyan, 1);
    c.text(number(f.median, "%.1f") + " ms   peor " + number(f.worst, "%.0f"), x + 10, y + 41, 16, muted);
    c.text("tirones " + std::to_string(f.stutters), x + w - 10, y + 41, 16, f.stutters ? bad : muted, 1);

    // One bar for each frame, the last at the right; stutters in red.
    constexpr size_t bars = 248;
    for (size_t i = 0; i < std::min(bars, meter.size()); i++)
    {
        const float ms = meter.ago(i), tall = std::max(1.f, std::min(ms, top) / top * plot);
        c.rect(x + w - 11 - float(i), base - tall, 1, tall, meter.stutter(ms) ? bad : ms > 34 ? slow : good);
    }
    for (float ms : {1000 / 60.f, 1000 / 30.f})
    {
        const float at = base - ms / top * plot;
        c.rect(x + 10, at, w - 20, 1, Fade(WHITE, .35f));
        c.text(number(ms, "%.0f"), x + 12, at - 6, 12, Fade(WHITE, .75f));
    }
}
void Interface::notes(const std::vector<std::string> &lines, float x, float y)
{
    const float size = 21, gap = 27;
    float wide = 0;
    for (const auto &l : lines)
    {
        wide = std::max(wide, MeasureTextEx(body, l.c_str(), size, 1).x);
    }
    DrawRectangleRec({x - 16, y - 12, wide + 32, gap * float(lines.size()) + 18}, Fade(BLACK, .62f));
    for (size_t i = 0; i < lines.size(); i++)
    {
        DrawTextEx(i ? body : title, lines[i].c_str(), {x, y + gap * float(i)}, size, 1,
                   i ? Color{235, 240, 245, 255} : Color{110, 225, 255, 255});
    }
}
} // namespace lb::client
