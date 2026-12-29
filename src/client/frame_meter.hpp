#pragma once
// F10: how evenly the game runs. Keeps the last frames as they were, and works
// out the figures a few times a second so that they can be read.
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <vector>

namespace lb::client
{
class FrameMeter
{
  public:
    static constexpr size_t kKept = 1000; // the frames behind the figures
    static constexpr size_t kFewest = 100; // under these, 1% is not even one frame
    struct Figures
    {
        size_t frames = 0;
        float fps = 0;    // over the last second
        float low = 0;    // 1% low: the FPS of the slowest hundredth of the frames
        float median = 0; // ms
        float worst = 0;  // ms
        int stutters = 0;
    };

    void clear()
    {
        count = next = 0;
        wait = 0;
        figures_ = {};
    }
    void add(float ms)
    {
        if (ms <= 0)
        {
            return;
        }
        kept[next] = ms;
        next = (next + 1) % kKept;
        count = std::min(count + 1, kKept);
        wait -= ms;
        if (wait <= 0)
        {
            wait = 250;
            work();
        }
    }
    size_t size() const
    {
        return count;
    }
    float ago(size_t frames) const // 0 is the last one
    {
        return kept[(next + kKept - 1 - frames) % kKept];
    }
    // Twice the usual, and by enough to be seen.
    bool stutter(float ms) const
    {
        return figures_.median > 0 && ms > figures_.median * 2 && ms > figures_.median + 4;
    }
    const Figures &figures() const
    {
        return figures_;
    }

  private:
    std::array<float, kKept> kept{};
    size_t count = 0, next = 0;
    float wait = 0;
    Figures figures_;

    void work()
    {
        float span = 0;
        size_t recent = 0;
        while (recent < count && span < 1000)
        {
            span += ago(recent++);
        }
        std::vector<float> sorted;
        sorted.reserve(count);
        for (size_t i = 0; i < count; i++)
        {
            sorted.push_back(ago(i));
        }
        std::sort(sorted.begin(), sorted.end(), std::greater<>());
        figures_.frames = count;
        figures_.fps = 1000 * float(recent) / span;
        figures_.worst = sorted.front();
        figures_.median = sorted[count / 2];
        figures_.low = 0;
        if (count >= kFewest)
        {
            const size_t slowest = count / 100;
            float sum = 0;
            for (size_t i = 0; i < slowest; i++)
            {
                sum += sorted[i];
            }
            figures_.low = 1000 * float(slowest) / sum;
        }
        figures_.stutters = int(std::count_if(sorted.begin(), sorted.end(), [this](float ms) { return stutter(ms); }));
    }
};
} // namespace lb::client
