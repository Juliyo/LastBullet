#include "game/interpolation.hpp"

namespace lb
{
namespace
{
void blendMotion(const Fighter &a, const Fighter &b, float t, Fighter &out)
{
    out.motor = t < 1 ? a.motor : b.motor;
    out.motor.position = lerp(a.motor.position, b.motor.position, t);
    out.motor.velocity = lerp(a.motor.velocity, b.motor.velocity, t);
    out.yaw = wrapAngle(a.yaw + wrapAngle(b.yaw - a.yaw) * t);
    out.pitch = std::lerp(a.pitch, b.pitch, t);
    out.portalTurn = b.portalTurn;
}
// Timers only run down; going up means that something new has started.
float countdown(float a, float b, float t)
{
    return b < a ? std::lerp(a, b, t) : b;
}
} // namespace

bool continuous(const Fighter &a, const Fighter &b, float seconds)
{
    return a.active && b.active && a.alive() == b.alive() && a.portalTurn == b.portalTurn && a.name == b.name &&
           distance(a.motor.position, b.motor.position) <= 1.5f + 62.f * seconds;
}

void blendStates(const WorldState &from, const WorldState &to, float t, float seconds, WorldState &out)
{
    out = to;
    t = std::clamp(t, 0.f, 1.f);
    if (from.match.round != to.match.round)
    {
        return;
    }
    for (size_t i = 0; i < out.fighters.size(); i++)
    {
        const auto &a = from.fighters[i], &b = to.fighters[i];
        if (!continuous(a, b, seconds))
        {
            continue;
        }
        auto &f = out.fighters[i];
        blendMotion(a, b, t, f);
        if (a.arsenal.current == b.arsenal.current)
        {
            f.arsenal.cooldown = countdown(a.arsenal.cooldown, b.arsenal.cooldown, t);
            f.arsenal.reloading = countdown(a.arsenal.reloading, b.arsenal.reloading, t);
            f.arsenal.switching = countdown(a.arsenal.switching, b.arsenal.switching, t);
        }
    }
    for (auto &p : out.projectiles)
    {
        const Projectile *old = nullptr;
        for (const auto &q : from.projectiles)
        {
            if (q.id == p.id && q.owner == p.owner)
            {
                old = &q;
                break;
            }
        }
        // A new rocket has already flown one step when it is first seen.
        p.position = old ? lerp(old->position, p.position, t) : p.position - p.velocity * (seconds * (1 - t));
    }
    const auto &a = from.match.core, &b = to.match.core;
    if (a.status == b.status && a.carrier == b.carrier && distance(a.position, b.position) < 4)
    {
        out.match.core.position = lerp(a.position, b.position, t);
    }
    for (size_t i = 0; i < from.match.heist.loot.size(); i++)
    {
        const auto &x = from.match.heist.loot[i], &y = to.match.heist.loot[i];
        if (x.status == y.status && x.carrier == y.carrier && distance(x.position, y.position) < 4)
        {
            out.match.heist.loot[i].position = lerp(x.position, y.position, t);
        }
    }
}

void SnapshotBuffer::clear()
{
    history.clear();
    playback = newest = 0;
}

void SnapshotBuffer::push(const WorldState &s)
{
    if (!history.empty() && s.tick <= history.back().tick)
    {
        return;
    }
    bool first = history.empty();
    // Follow the server clock without copying the jitter of each packet.
    double error = double(s.tick) - newest;
    newest = first || std::abs(error) > 20 ? double(s.tick) : newest + error * .12;
    history.push_back(s);
    while (history.size() > 24 || (history.size() > 3 && double(history[2].tick) < playback))
    {
        history.pop_front();
    }
    if (first || std::abs(newest - kDelay - playback) > 20)
    {
        playback = newest - kDelay;
    }
}

void SnapshotBuffer::advance()
{
    if (history.empty())
    {
        return;
    }
    newest += 1;
    // Speed up or slow down by a few percent at most: invisible, unlike a jump.
    playback += 1 + std::clamp((newest - kDelay - playback) * .08, -.08, .08);
}

void SnapshotBuffer::sample(int slot, Fighter &f) const
{
    if (history.empty())
    {
        return;
    }
    size_t next = 0;
    while (next < history.size() && double(history[next].tick) < playback)
    {
        next++;
    }
    if (next == 0 || next == history.size())
    {
        const auto &end = next == 0 ? history.front() : history.back();
        const auto &known = end.fighters[size_t(slot)];
        if (!known.active || (f.alive() && !known.alive()))
        {
            return;
        }
        blendMotion(known, known, 1, f);
        if (next && known.alive())
        {
            float ahead = std::min(float(playback - double(end.tick)), kExtrapolation) * kTickDt;
            f.motor.position += known.motor.velocity.flat() * ahead;
        }
        return;
    }
    const auto &a = history[next - 1], &b = history[next];
    const auto &from = a.fighters[size_t(slot)], &to = b.fighters[size_t(slot)];
    float span = float(b.tick - a.tick);
    float t = std::clamp(float(playback - double(a.tick)) / span, 0.f, 1.f);
    // Died or respawned in between: hold the old place until the change.
    const bool whole = continuous(from, to, span * kTickDt);
    const auto &seen = whole || t >= 1 ? to : from;
    if (!seen.active || (f.alive() && !seen.alive()))
    {
        return; // already respawned: show the new place at once
    }
    blendMotion(whole ? from : seen, seen, whole ? t : 1.f, f);
}
} // namespace lb
