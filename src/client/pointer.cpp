#include "client/pointer.hpp"
#ifdef __linux__
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
#endif

namespace lb::client::pointer
{
#ifdef __linux__
namespace
{
bool wsl()
{
    static const bool found = access("/dev/dxg", F_OK) == 0;
    return found;
}

class Helper
{
    int to = -1, from = -1;
    pid_t child = -1;
    bool holding = false, tried = false; // holding: what the helper says it does
    std::string pending;

    void stop()
    {
        if (to >= 0)
        {
            close(to); // the helper ends when its input does
            close(from);
        }
        to = from = -1;
        holding = false;
        if (child > 0 && waitpid(child, nullptr, WNOHANG) != 0)
        {
            child = -1;
        }
    }

  public:
    ~Helper()
    {
        stop();
    }
    void start()
    {
        const char *script = std::getenv("LASTBULLET_MOUSE_HELPER"); // set by run-wsl.sh
        if (tried || !script || !*script)
        {
            return;
        }
        tried = true;
        int in[2], out[2];
        if (pipe2(in, O_CLOEXEC) != 0)
        {
            return;
        }
        if (pipe2(out, O_CLOEXEC) != 0)
        {
            close(in[0]);
            close(in[1]);
            return;
        }
        std::signal(SIGPIPE, SIG_IGN); // a helper that dies must not take the game with it
        posix_spawn_file_actions_t files;
        posix_spawn_file_actions_init(&files);
        posix_spawn_file_actions_adddup2(&files, in[0], 0);
        posix_spawn_file_actions_adddup2(&files, out[1], 1);
        std::string file = script;
        char shell[] = "powershell.exe", a[] = "-NoProfile", b[] = "-NonInteractive", c[] = "-ExecutionPolicy",
             d[] = "Bypass", e[] = "-File";
        char *arguments[] = {shell, a, b, c, d, e, file.data(), nullptr};
        const bool ran = posix_spawnp(&child, shell, &files, nullptr, arguments, environ) == 0;
        posix_spawn_file_actions_destroy(&files);
        close(in[0]);
        close(out[1]);
        to = in[1];
        from = out[0];
        fcntl(from, F_SETFL, O_NONBLOCK);
        if (!ran)
        {
            child = -1;
            stop();
        }
    }
    void hold(bool on)
    {
        if (to >= 0 && write(to, on ? "1\n" : "0\n", 2) != 2)
        {
            stop();
        }
    }
    // False while the helper does not hold the cursor: the caller has to do without it.
    bool read(Vector2 &sum)
    {
        if (from < 0)
        {
            return false;
        }
        const bool was = holding;
        char bytes[4096];
        ssize_t n;
        while ((n = ::read(from, bytes, sizeof bytes)) > 0)
        {
            pending.append(bytes, size_t(n));
        }
        size_t begin = 0;
        for (size_t end; (end = pending.find('\n', begin)) != std::string::npos; begin = end + 1)
        {
            const std::string line = pending.substr(begin, end - begin);
            int x = 0, y = 0;
            if (line.starts_with("on") || line.starts_with("off"))
            {
                holding = line.starts_with("on");
            }
            else if (std::sscanf(line.c_str(), "%d %d", &x, &y) == 2)
            {
                sum.x += float(x);
                sum.y += float(y);
            }
        }
        pending.erase(0, begin);
        if (n == 0)
        {
            stop();
        }
        return was || holding;
    }
};
Helper &helper()
{
    static Helper one;
    return one;
}
} // namespace

void start()
{
    if (wsl())
    {
        helper().start();
    }
}
void capture()
{
    if (!wsl())
    {
        DisableCursor();
        return;
    }
    start();
    HideCursor();
    helper().hold(true);
}
void release()
{
    if (wsl())
    {
        helper().hold(false);
    }
    EnableCursor();
}
Vector2 delta()
{
    // Without the helper the view still turns, until the cursor meets the edge
    // of the screen.
    Vector2 sum{};
    return wsl() && helper().read(sum) ? sum : GetMouseDelta();
}
#else
void start()
{
}
void capture()
{
    DisableCursor();
}
void release()
{
    EnableCursor();
}
Vector2 delta()
{
    return GetMouseDelta();
}
#endif
} // namespace lb::client::pointer
