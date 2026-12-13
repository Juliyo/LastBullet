// Bakes the original vertex animation of the soldier (media/personaje1, one
// OBJ per frame, 191 frames) into assets/characters/soldier.lbanim.
//
//   LastBulletBake <personaje1 folder> <output.lbanim> [frames, e.g. 0-47,94-117] [inplace]
//
// "inplace" removes the vertical root motion of the jump clips (the physics
// already lifts the soldier): every frame keeps the vertical centre of the first.
//
// Frames that share a topology go in one file; the death and the rocket
// launcher animations use other meshes and are baked separately.
//
// Format (little endian):
//   "LBANIM1\0", u32 vertices, u32 frames, u32 submeshes, f32 min[3], f32 max[3]
//   submeshes: u8 nameLength, name, u32 firstIndex, u32 indexCount
//   u32 indexCount, u32 indices[], f32 uv[vertices * 2]
//   frames: per vertex i16 position[3] (quantized in min..max), i8 normal[3], u8 pad
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;
namespace
{
struct Obj
{
    std::vector<std::array<float, 3>> v, vn;
    std::vector<std::array<float, 2>> vt;
    // face corners grouped by material, in file order
    std::vector<std::pair<std::string, std::vector<std::array<int, 3>>>> groups;
};

Obj parse(const fs::path &file, bool faces)
{
    std::ifstream in(file);
    if (!in)
    {
        throw std::runtime_error("cannot open " + file.string());
    }
    Obj obj;
    std::string line;
    std::vector<std::array<int, 3>> *current = nullptr;
    while (std::getline(in, line))
    {
        if (line.size() < 2)
        {
            continue;
        }
        std::istringstream s(line);
        std::string tag;
        s >> tag;
        if (tag == "v")
        {
            auto &p = obj.v.emplace_back();
            s >> p[0] >> p[1] >> p[2];
        }
        else if (tag == "vn")
        {
            auto &n = obj.vn.emplace_back();
            s >> n[0] >> n[1] >> n[2];
        }
        else if (tag == "vt" && faces)
        {
            auto &t = obj.vt.emplace_back();
            s >> t[0] >> t[1];
        }
        else if (tag == "usemtl" && faces)
        {
            std::string name;
            s >> name;
            auto it = std::find_if(obj.groups.begin(), obj.groups.end(), [&](auto &g) { return g.first == name; });
            current = it != obj.groups.end() ? &it->second
                                             : &obj.groups.emplace_back(name, std::vector<std::array<int, 3>>{}).second;
        }
        else if (tag == "f" && faces)
        {
            if (!current)
            {
                current = &obj.groups.emplace_back("default", std::vector<std::array<int, 3>>{}).second;
            }
            std::vector<std::array<int, 3>> polygon;
            std::string corner;
            while (s >> corner)
            {
                std::array<int, 3> idx{0, 0, 0};
                std::istringstream cs(corner);
                std::string part;
                for (int k = 0; k < 3 && std::getline(cs, part, '/'); k++)
                {
                    idx[size_t(k)] = part.empty() ? 0 : std::stoi(part);
                }
                // Negative indices are relative to the end.
                if (idx[0] < 0)
                {
                    idx[0] += int(obj.v.size()) + 1;
                }
                if (idx[1] < 0)
                {
                    idx[1] += int(obj.vt.size()) + 1;
                }
                if (idx[2] < 0)
                {
                    idx[2] += int(obj.vn.size()) + 1;
                }
                polygon.push_back({idx[0] - 1, idx[1] - 1, idx[2] - 1});
            }
            for (size_t k = 1; k + 1 < polygon.size(); k++)
            {
                current->push_back(polygon[0]);
                current->push_back(polygon[k]);
                current->push_back(polygon[k + 1]);
            }
        }
    }
    return obj;
}

template <class T> void put(std::ofstream &out, const T &v)
{
    out.write(reinterpret_cast<const char *>(&v), sizeof(T));
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: LastBulletBake <personaje1 folder> <output.lbanim> [0-47,94-117] [inplace]\n");
        return 2;
    }
    try
    {
        fs::path folder = argv[1];
        std::vector<fs::path> frames;
        std::string spec = argc > 3 ? argv[3] : "0-9999";
        bool inPlace = argc > 4 && std::string(argv[4]) == "inplace";
        float baseCentre = 0;
        std::istringstream ranges(spec);
        for (std::string range; std::getline(ranges, range, ',');)
        {
            auto dash = range.find('-');
            int a = std::stoi(range.substr(0, dash));
            int b = dash == std::string::npos ? a : std::stoi(range.substr(dash + 1));
            for (int i = a; i <= b; i++)
            {
                auto f = folder / ("0" + std::to_string(i) + ".obj");
                if (!fs::exists(f))
                {
                    if (argc > 3)
                    {
                        throw std::runtime_error("missing frame " + f.string());
                    }
                    break;
                }
                frames.push_back(f);
            }
        }
        if (frames.empty())
        {
            throw std::runtime_error("no frames (00.obj, 01.obj, ...) in " + folder.string());
        }
        Obj first = parse(frames[0], true);
        // Unique corners -> vertices.
        std::map<std::tuple<int, int, int>, uint32_t> unique;
        std::vector<std::array<int, 3>> corners;
        std::vector<uint32_t> indices;
        struct Sub
        {
            std::string name;
            uint32_t first, count;
        };
        std::vector<Sub> subs;
        for (auto &[name, list] : first.groups)
        {
            Sub sub{name, uint32_t(indices.size()), 0};
            for (auto &c : list)
            {
                auto key = std::make_tuple(c[0], c[1], c[2]);
                auto [it, fresh] = unique.try_emplace(key, uint32_t(corners.size()));
                if (fresh)
                {
                    corners.push_back(c);
                }
                indices.push_back(it->second);
            }
            sub.count = uint32_t(indices.size()) - sub.first;
            if (sub.count)
            {
                subs.push_back(sub);
            }
        }
        std::printf("%zu frames, %zu vertices, %zu triangles, %zu materials\n", frames.size(), corners.size(),
                    indices.size() / 3, subs.size());
        std::vector<Obj> data;
        data.reserve(frames.size());
        std::array<float, 3> lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
        for (size_t f = 0; f < frames.size(); f++)
        {
            data.push_back(f == 0 ? first : parse(frames[f], false));
            auto &o = data.back();
            if (inPlace)
            {
                float low = 1e30f, high = -1e30f;
                for (auto &c : corners)
                {
                    if (size_t(c[0]) < o.v.size())
                    {
                        low = std::min(low, o.v[size_t(c[0])][1]);
                        high = std::max(high, o.v[size_t(c[0])][1]);
                    }
                }
                float centre = (low + high) * .5f;
                if (f == 0)
                {
                    baseCentre = centre;
                }
                for (auto &p : o.v)
                {
                    p[1] += baseCentre - centre;
                }
            }
            for (auto &c : corners)
            {
                if (size_t(c[0]) >= o.v.size())
                {
                    throw std::runtime_error(frames[f].string() + " has a different topology");
                }
                auto &p = o.v[size_t(c[0])];
                for (int k = 0; k < 3; k++)
                {
                    lo[size_t(k)] = std::min(lo[size_t(k)], p[size_t(k)]);
                    hi[size_t(k)] = std::max(hi[size_t(k)], p[size_t(k)]);
                }
            }
            if (f % 20 == 0)
            {
                std::printf("  frame %zu\n", f);
            }
        }
        std::ofstream out(argv[2], std::ios::binary);
        out.write("LBANIM1", 8);
        put(out, uint32_t(corners.size()));
        put(out, uint32_t(frames.size()));
        put(out, uint32_t(subs.size()));
        for (float v : lo)
        {
            put(out, v);
        }
        for (float v : hi)
        {
            put(out, v);
        }
        for (auto &s : subs)
        {
            put(out, uint8_t(s.name.size()));
            out.write(s.name.data(), std::streamsize(s.name.size()));
            put(out, s.first);
            put(out, s.count);
        }
        put(out, uint32_t(indices.size()));
        out.write(reinterpret_cast<const char *>(indices.data()), std::streamsize(indices.size() * 4));
        for (auto &c : corners)
        {
            auto t = c[1] >= 0 && size_t(c[1]) < first.vt.size() ? first.vt[size_t(c[1])] : std::array<float, 2>{0, 0};
            put(out, t[0]);
            put(out, 1 - t[1]); // OpenGL textures are bottom-up
        }
        for (auto &o : data)
        {
            for (auto &c : corners)
            {
                auto &p = o.v[size_t(c[0])];
                for (int k = 0; k < 3; k++)
                {
                    float range = std::max(hi[size_t(k)] - lo[size_t(k)], 1e-6f);
                    put(out, int16_t(std::lround((p[size_t(k)] - lo[size_t(k)]) / range * 65535.f - 32768.f)));
                }
                std::array<float, 3> n{0, 1, 0};
                if (c[2] >= 0 && size_t(c[2]) < o.vn.size())
                {
                    n = o.vn[size_t(c[2])];
                }
                float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                for (int k = 0; k < 3; k++)
                {
                    put(out, int8_t(std::lround(n[size_t(k)] / std::max(len, 1e-6f) * 127.f)));
                }
                put(out, uint8_t(0));
            }
        }
        std::printf("wrote %s (%.1f MiB)\n", argv[2], double(out.tellp()) / (1 << 20));
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
