#pragma once
// Helpers for work that can be done aside: a crew that shares out a loop, and
// a worker that takes one job at a time.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace lb
{
class Crew
{
  public:
    static Crew &shared()
    {
        static Crew crew(std::clamp(int(std::thread::hardware_concurrency()) / 2 - 2, 0, 5));
        return crew;
    }
    // Runs job(0) to job(count - 1), in any order, and returns when all are done.
    void each(int count, const std::function<void(int)> &job)
    {
        std::unique_lock mine(busy, std::try_to_lock);
        if (count < 2 || hands.empty() || !mine)
        {
            for (int i = 0; i < count; i++)
            {
                job(i);
            }
            return;
        }
        {
            std::lock_guard lock(door);
            task = &job;
            total = count;
            next = 0;
            inside = int(hands.size());
            turn++;
        }
        bell.notify_all();
        work(job, count);
        std::unique_lock lock(door);
        rest.wait(lock, [&] { return inside == 0; });
        task = nullptr;
    }

  private:
    std::vector<std::thread> hands;
    std::mutex busy, door;
    std::condition_variable bell, rest;
    const std::function<void(int)> *task = nullptr;
    std::atomic<int> next{0};
    int total = 0, inside = 0;
    unsigned turn = 0;
    bool closing = false;

    explicit Crew(int size)
    {
        for (int i = 0; i < size; i++)
        {
            hands.emplace_back([this] {
                unsigned seen = 0;
                std::unique_lock lock(door);
                while (true)
                {
                    bell.wait(lock, [&] { return closing || turn != seen; });
                    if (closing)
                    {
                        return;
                    }
                    seen = turn;
                    const auto &job = *task;
                    const int count = total;
                    lock.unlock();
                    work(job, count);
                    lock.lock();
                    if (--inside == 0)
                    {
                        rest.notify_one();
                    }
                }
            });
        }
    }
    ~Crew()
    {
        {
            std::lock_guard lock(door);
            closing = true;
        }
        bell.notify_all();
        for (auto &h : hands)
        {
            h.join();
        }
    }
    void work(const std::function<void(int)> &job, int count)
    {
        for (int i; (i = next.fetch_add(1)) < count;)
        {
            job(i);
        }
    }
};

class Worker
{
  public:
    Worker()
        : hand([this] {
              std::unique_lock lock(door);
              while (true)
              {
                  bell.wait(lock, [&] { return closing || job; });
                  if (!job)
                  {
                      return;
                  }
                  lock.unlock();
                  job();
                  lock.lock();
                  job = nullptr;
                  bell.notify_all();
              }
          })
    {
    }
    ~Worker()
    {
        {
            std::lock_guard lock(door);
            closing = true;
        }
        bell.notify_all();
        hand.join();
    }
    Worker(const Worker &) = delete;
    Worker &operator=(const Worker &) = delete;
    void start(std::function<void()> work)
    {
        {
            std::unique_lock lock(door);
            bell.wait(lock, [&] { return !job; });
            job = std::move(work);
        }
        bell.notify_all();
    }
    void wait()
    {
        std::unique_lock lock(door);
        bell.wait(lock, [&] { return !job; });
    }
    bool idle()
    {
        std::unique_lock lock(door);
        return !job;
    }

  private:
    std::mutex door;
    std::condition_variable bell;
    std::function<void()> job;
    bool closing = false;
    std::thread hand; // last: it uses the rest
};
} // namespace lb
