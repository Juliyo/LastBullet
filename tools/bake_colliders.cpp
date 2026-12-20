// Fits the collision of every model in a folder to its triangles: an
// approximate convex decomposition (V-HACD, shipped with Bullet) of each
// .glb, written next to the art as <name>.json. The server and the client
// build their colliders from these files, so nobody sizes boxes by hand.
//
//   LastBulletColliders art/colliders art/props art/trees
//
// A model whose bytes have not changed since its file was written is skipped,
// so the build can run this every time.
#include <VHACD.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using Mat4 = std::array<double, 16>; // column-major, as glTF

namespace
{
// Bump when the parameters change: every file is fitted again.
constexpr int kVersion = 2;

std::string fingerprint(const std::string &bytes)
{
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : bytes)
    {
        h = (h ^ c) * 1099511628211ull;
    }
    char text[32];
    std::snprintf(text, sizeof text, "%016llx-%d", static_cast<unsigned long long>(h), kVersion);
    return text;
}

Mat4 multiply(const Mat4 &a, const Mat4 &b)
{
    Mat4 r{};
    for (int c = 0; c < 4; c++)
    {
        for (int row = 0; row < 4; row++)
        {
            for (int k = 0; k < 4; k++)
            {
                r[size_t(c * 4 + row)] += a[size_t(k * 4 + row)] * b[size_t(c * 4 + k)];
            }
        }
    }
    return r;
}

Mat4 local(const json &node)
{
    Mat4 m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    if (node.contains("matrix"))
    {
        for (size_t i = 0; i < 16; i++)
        {
            m[i] = node["matrix"][i].get<double>();
        }
        return m;
    }
    std::array<double, 3> t{0, 0, 0}, s{1, 1, 1};
    std::array<double, 4> q{0, 0, 0, 1};
    if (node.contains("translation"))
    {
        for (size_t i = 0; i < 3; i++) t[i] = node["translation"][i].get<double>();
    }
    if (node.contains("scale"))
    {
        for (size_t i = 0; i < 3; i++) s[i] = node["scale"][i].get<double>();
    }
    if (node.contains("rotation"))
    {
        for (size_t i = 0; i < 4; i++) q[i] = node["rotation"][i].get<double>();
    }
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w),     2 * (x * z - y * w),
                         2 * (x * y - z * w),     1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                         2 * (x * z + y * w),     2 * (y * z - x * w),     1 - 2 * (x * x + y * y)};
    for (int c = 0; c < 3; c++)
    {
        for (int row = 0; row < 3; row++)
        {
            m[size_t(c * 4 + row)] = r[c * 3 + row] * s[size_t(c)];
        }
    }
    m[12] = t[0], m[13] = t[1], m[14] = t[2];
    return m;
}

struct Soup
{
    std::vector<double> points;
    std::vector<int> triangles;
};

// Every triangle of the default scene, in the model's own space.
Soup read(const std::string &bytes)
{
    if (bytes.size() < 20 || std::memcmp(bytes.data(), "glTF", 4) != 0)
    {
        throw std::runtime_error("not a binary glTF");
    }
    auto word = [&](size_t at) {
        uint32_t v;
        std::memcpy(&v, bytes.data() + at, 4);
        return v;
    };
    const uint32_t length = word(12);
    const json gltf = json::parse(bytes.begin() + 20, bytes.begin() + 20 + length);
    const char *bin = bytes.data() + 20 + length + 8;
    auto view = [&](int accessor, int &count, int &components, int &type, size_t &stride) {
        const auto &a = gltf["accessors"][size_t(accessor)];
        const auto &v = gltf["bufferViews"][a["bufferView"].get<size_t>()];
        count = a["count"];
        type = a["componentType"];
        const std::string shape = a["type"];
        components = shape == "VEC3" ? 3 : shape == "SCALAR" ? 1 : shape == "VEC2" ? 2 : 4;
        const size_t size = type == 5126 || type == 5125 ? 4 : type == 5123 ? 2 : 1;
        stride = v.value("byteStride", size_t(0));
        if (stride == 0)
        {
            stride = size * size_t(components);
        }
        return bin + v.value("byteOffset", size_t(0)) + a.value("byteOffset", size_t(0));
    };
    Soup soup;
    std::function<void(size_t, const Mat4 &)> visit = [&](size_t index, const Mat4 &parent) {
        const auto &node = gltf["nodes"][index];
        const Mat4 world = multiply(parent, local(node));
        if (node.contains("mesh"))
        {
            for (const auto &primitive : gltf["meshes"][node["mesh"].get<size_t>()]["primitives"])
            {
                if (primitive.value("mode", 4) != 4)
                {
                    continue;
                }
                int count, components, type;
                size_t stride;
                const char *at = view(primitive["attributes"]["POSITION"], count, components, type, stride);
                const int base = int(soup.points.size() / 3);
                for (int i = 0; i < count; i++)
                {
                    float p[3];
                    std::memcpy(p, at + size_t(i) * stride, sizeof p);
                    for (int row = 0; row < 3; row++)
                    {
                        soup.points.push_back(world[size_t(row)] * p[0] + world[size_t(4 + row)] * p[1] +
                                              world[size_t(8 + row)] * p[2] + world[size_t(12 + row)]);
                    }
                }
                if (!primitive.contains("indices"))
                {
                    for (int i = 0; i < count; i++) soup.triangles.push_back(base + i);
                    continue;
                }
                const char *indices = view(primitive["indices"], count, components, type, stride);
                for (int i = 0; i < count; i++)
                {
                    const char *p = indices + size_t(i) * stride;
                    uint32_t v = 0;
                    if (type == 5125) std::memcpy(&v, p, 4);
                    else if (type == 5123) { uint16_t s; std::memcpy(&s, p, 2); v = s; }
                    else v = uint8_t(*p);
                    soup.triangles.push_back(base + int(v));
                }
            }
        }
        for (const auto &child : node.value("children", json::array()))
        {
            visit(child.get<size_t>(), world);
        }
    };
    const Mat4 identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const auto &scene = gltf["scenes"][gltf.value("scene", size_t(0))];
    for (const auto &root : scene["nodes"])
    {
        visit(root.get<size_t>(), identity);
    }
    return soup;
}

double round4(double v)
{
    return std::round(v * 1e4) / 1e4;
}

struct Fitted
{
    json hulls = json::array(), faces = json::array();
};

Fitted fit(const Soup &soup)
{
    VHACD::IVHACD::Parameters p;
    // About a hundred thousand voxels: wheels, bonnets and handles show,
    // bolts and decals do not. Few vertices keep the shapes cheap to sweep.
    p.m_resolution = 100000;
    p.m_concavity = .0025;
    p.m_maxNumVerticesPerCH = 24;
    p.m_minVolumePerCH = .002;
    p.m_oclAcceleration = false;
    VHACD::IVHACD *vhacd = VHACD::CreateVHACD();
    if (!vhacd->Compute(soup.points.data(), 3, unsigned(soup.points.size() / 3), soup.triangles.data(), 3,
                        unsigned(soup.triangles.size() / 3), p))
    {
        vhacd->Release();
        throw std::runtime_error("convex decomposition failed");
    }
    Fitted result;
    for (unsigned i = 0; i < vhacd->GetNConvexHulls(); i++)
    {
        VHACD::IVHACD::ConvexHull hull;
        vhacd->GetConvexHull(i, hull);
        if (hull.m_nPoints < 4)
        {
            continue;
        }
        json points = json::array();
        for (unsigned k = 0; k < hull.m_nPoints * 3; k++)
        {
            points.push_back(round4(hull.m_points[k]));
        }
        result.hulls.push_back(std::move(points));
        // The faces only serve the debug view (F3).
        result.faces.push_back(std::vector<int>(hull.m_triangles, hull.m_triangles + hull.m_nTriangles * 3));
    }
    vhacd->Clean();
    vhacd->Release();
    return result;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: LastBulletColliders <output folder> <models folder>...\n");
        return 2;
    }
    try
    {
        const fs::path output = argv[1];
        fs::create_directories(output);
        int made = 0, kept = 0;
        std::vector<fs::path> files;
        for (int a = 2; a < argc; a++)
        {
            for (const auto &entry : fs::directory_iterator(argv[a]))
            {
                if (entry.path().extension() == ".glb")
                {
                    files.push_back(entry.path());
                }
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto &file : files)
        {
            std::ifstream in(file, std::ios::binary);
            std::stringstream bytes;
            bytes << in.rdbuf();
            const std::string data = bytes.str(), source = fingerprint(data);
            const fs::path target = output / (file.stem().string() + ".json");
            if (fs::exists(target))
            {
                std::ifstream old(target);
                try
                {
                    if (json::parse(old).value("source", "") == source)
                    {
                        kept++;
                        continue;
                    }
                }
                catch (const json::exception &)
                {
                }
            }
            const Fitted fitted = fit(read(data));
            std::ofstream out(target, std::ios::binary);
            out << json{{"model", file.stem().string()}, {"source", source}, {"hulls", fitted.hulls},
                        {"faces", fitted.faces}}.dump()
                << '\n';
            std::printf("%s: %zu hulls\n", file.stem().string().c_str(), fitted.hulls.size());
            made++;
        }
        std::printf("colliders: %d fitted, %d up to date\n", made, kept);
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "LastBulletColliders: %s\n", e.what());
        return 1;
    }
    return 0;
}
