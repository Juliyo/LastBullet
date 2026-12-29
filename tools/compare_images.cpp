#include <raylib.h>
#include <cstdio>

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "Usage: LastBulletCompareImages BASE.png CANDIDATE.png\n");
        return 2;
    }

    SetTraceLogLevel(LOG_WARNING);
    Image a = LoadImage(argv[1]);
    Image b = LoadImage(argv[2]);
    int result = 2;
    if (!IsImageValid(a) || !IsImageValid(b))
    {
        std::fprintf(stderr, "Could not decode capture pair: %s, %s\n", argv[1], argv[2]);
    }
    else if (a.width != b.width || a.height != b.height)
    {
        std::printf("%dx%d vs %dx%d | size mismatch\n", a.width, a.height, b.width, b.height);
        result = 1;
    }
    else
    {
        Color *before = LoadImageColors(a);
        Color *after = LoadImageColors(b);
        if (before && after)
        {
            int changed = 0;
            for (int i = 0; i < a.width * a.height; ++i)
            {
                if (!ColorIsEqual(before[i], after[i]))
                {
                    ++changed;
                }
            }
            std::printf("%dx%d | %d\n", a.width, a.height, changed);
            result = changed ? 1 : 0;
        }
        else
        {
            std::fprintf(stderr, "Could not read pixels for %s, %s\n", argv[1], argv[2]);
        }
        UnloadImageColors(before);
        UnloadImageColors(after);
    }
    UnloadImage(a);
    UnloadImage(b);
    return result;
}
