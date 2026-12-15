#pragma once
// The simulation advances in fixed ticks and the network delivers snapshots,
// but the screen refreshes at its own pace. These helpers rebuild the motion
// between two known states, so nobody is ever drawn twice at the same spot
// while the camera moves on (which reads as a double image).
#include "sim/world.hpp"
#include <deque>

namespace lb
{
// True if the pilot travelled from a to b, instead of respawning or crossing
// a portal. seconds is the time between both states.
bool continuous(const Fighter &a, const Fighter &b, float seconds);

// out = to, with everything that moves placed at t (0..1) between both.
void blendStates(const WorldState &from, const WorldState &to, float t, float seconds, WorldState &out);

// Remote pilots are played back slightly in the past from a short history.
// A late or lost packet consumes that margin and then a brief extrapolation.
class SnapshotBuffer
{
  public:
    static constexpr float kDelay = 3.5f;        // ticks behind the newest snapshot
    static constexpr float kExtrapolation = 6.f; // ticks, when the margin runs out

    void clear();
    void push(const WorldState &s);
    void advance(); // one local tick
    // Motion of a remote pilot at the playback time, written over f.
    void sample(int slot, Fighter &f) const;
    double time() const
    {
        return playback;
    }

  private:
    std::deque<WorldState> history;
    double playback = 0, newest = 0; // server ticks; newest keeps running between packets
};
} // namespace lb
