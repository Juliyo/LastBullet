#include "client/daylight.hpp"
#include "client/gl33.hpp"
#include "core/crew.hpp"
#include "sim/physics.hpp"
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>
#include <rlgl.h>

namespace lb::gfx
{
namespace
{
using Clock = std::chrono::steady_clock;

float linear(float v)
{
    return v <= .04045f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f);
}
Vec3 fromHex(const std::string &hex)
{
    const unsigned c = unsigned(std::stoul(hex, nullptr, 16));
    return {linear(float(c >> 16 & 255) / 255), linear(float(c >> 8 & 255) / 255), linear(float(c & 255) / 255)};
}

// -- Compression -------------------------------------------------------------
// Blocks of 4 x 4 texels, as the card keeps them: a quarter of the memory.
struct Plane // one level of an image, `parts` bytes to the texel
{
    int size = 0, parts = 0;
    std::vector<uint8_t> data;
    uint8_t *at(int x, int y)
    {
        return &data[size_t((y * size + x) * parts)];
    }
    const uint8_t *at(int x, int y) const
    {
        return &data[size_t((y * size + x) * parts)];
    }
};
void packOne(const uint8_t *v, uint8_t *out) // eight bytes: two ends and where in between
{
    int low = 255, high = 0;
    for (int i = 0; i < 16; i++)
    {
        low = std::min<int>(low, v[i]);
        high = std::max<int>(high, v[i]);
    }
    out[0] = uint8_t(high);
    out[1] = uint8_t(low);
    uint64_t bits = 0;
    if (high > low)
    {
        const int range = high - low;
        for (int i = 0; i < 16; i++)
        {
            const int step = ((high - v[i]) * 14 + range) / (2 * range); // 0: high, 7: low
            const uint64_t code = step == 0 ? 0 : step == 7 ? 1 : uint64_t(step + 1);
            bits |= code << (3 * i);
        }
    }
    for (int i = 0; i < 6; i++)
    {
        out[2 + i] = uint8_t(bits >> (8 * i));
    }
}
void packColour(const uint8_t (*v)[3], uint8_t *out)
{
    int low[3] = {255, 255, 255}, high[3] = {0, 0, 0}, mean[3] = {0, 0, 0};
    for (int i = 0; i < 16; i++)
    {
        for (int k = 0; k < 3; k++)
        {
            low[k] = std::min<int>(low[k], v[i][k]);
            high[k] = std::max<int>(high[k], v[i][k]);
            mean[k] += v[i][k];
        }
    }
    // The diagonal of the box that the colours follow, against the widest side.
    const int main = high[1] - low[1] >= high[0] - low[0] && high[1] - low[1] >= high[2] - low[2] ? 1 : high[0] - low[0] >= high[2] - low[2] ? 0 : 2;
    for (int k = 0; k < 3; k++)
    {
        if (k == main)
        {
            continue;
        }
        int together = 0;
        for (int i = 0; i < 16; i++)
        {
            together += (v[i][k] * 16 - mean[k]) * (v[i][main] * 16 - mean[main]) / 64;
        }
        const int inset = (high[k] - low[k]) / 16;
        high[k] -= inset;
        low[k] += inset;
        if (together < 0)
        {
            std::swap(low[k], high[k]);
        }
    }
    const int inset = (high[main] - low[main]) / 16;
    high[main] -= inset;
    low[main] += inset;
    auto small = [](const int *c) { return uint16_t((c[0] * 31 + 127) / 255 << 11 | (c[1] * 63 + 127) / 255 << 5 | (c[2] * 31 + 127) / 255); };
    uint16_t a = small(high), b = small(low);
    if (a < b)
    {
        std::swap(a, b);
        for (int k = 0; k < 3; k++)
        {
            std::swap(high[k], low[k]);
        }
    }
    uint32_t bits = 0;
    if (a != b)
    {
        int d[3], all = 0;
        for (int k = 0; k < 3; k++)
        {
            d[k] = low[k] - high[k];
            all += d[k] * d[k];
        }
        for (int i = 0; i < 16; i++)
        {
            int along = 0;
            for (int k = 0; k < 3; k++)
            {
                along += (v[i][k] - high[k]) * d[k];
            }
            const int step = std::clamp((along * 6 + all) / (2 * std::max(all, 1)), 0, 3);
            constexpr uint32_t codes[] = {0, 2, 3, 1};
            bits |= codes[step] << (2 * i);
        }
    }
    std::memcpy(out, &a, 2);
    std::memcpy(out + 2, &b, 2);
    std::memcpy(out + 4, &bits, 4);
}
// Colour and alpha (BC3), or the first two parts (BC5): 16 bytes a block both.
std::vector<uint8_t> packed(const Plane &p, bool pair)
{
    const int blocks = std::max(1, p.size / 4);
    std::vector<uint8_t> out(size_t(blocks * blocks) * 16);
    for (int by = 0; by < blocks; by++)
    {
        for (int bx = 0; bx < blocks; bx++)
        {
            uint8_t *to = &out[size_t(by * blocks + bx) * 16];
            uint8_t rgb[16][3], one[16], two[16];
            for (int i = 0; i < 16; i++)
            {
                const uint8_t *t = p.at(std::min(bx * 4 + i % 4, p.size - 1), std::min(by * 4 + i / 4, p.size - 1));
                if (pair)
                {
                    one[i] = t[0];
                    two[i] = t[1];
                }
                else
                {
                    std::memcpy(rgb[i], t, 3);
                    one[i] = t[3];
                }
            }
            packOne(one, to);
            pair ? packOne(two, to + 8) : packColour(rgb, to + 8);
        }
    }
    return out;
}
// Half the size. Colours are averaged as light, not as they are stored.
Plane halved(const Plane &p, bool colours)
{
    Plane out{p.size / 2, p.parts, {}};
    out.data.resize(size_t(out.size * out.size * p.parts));
    for (int y = 0; y < out.size; y++)
    {
        for (int x = 0; x < out.size; x++)
        {
            const uint8_t *t[4] = {p.at(2 * x, 2 * y), p.at(2 * x + 1, 2 * y), p.at(2 * x, 2 * y + 1), p.at(2 * x + 1, 2 * y + 1)};
            for (int k = 0; k < p.parts; k++)
            {
                if (colours && k < 3)
                {
                    const int s = t[0][k] * t[0][k] + t[1][k] * t[1][k] + t[2][k] * t[2][k] + t[3][k] * t[3][k];
                    out.at(x, y)[k] = uint8_t(std::sqrt(float(s) * .25f) + .5f);
                }
                else
                {
                    out.at(x, y)[k] = uint8_t((t[0][k] + t[1][k] + t[2][k] + t[3][k] + 2) / 4);
                }
            }
        }
    }
    return out;
}
Plane read(const std::filesystem::path &file, int parts, int size = 0)
{
    Image image = LoadImage(file.string().c_str());
    if (!image.data)
    {
        throw std::runtime_error("Falta " + file.string());
    }
    if (size && image.width != size)
    {
        ImageResize(&image, size, size);
    }
    ImageFormat(&image, parts == 4 ? PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 : PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    Plane out{image.width, parts, {}};
    out.data.assign(static_cast<uint8_t *>(image.data), static_cast<uint8_t *>(image.data) + size_t(image.width * image.height * parts));
    UnloadImage(image);
    return out;
}

using Levels = std::vector<std::vector<uint8_t>>;
// How much of it is left after cutting it out.
float covered(const Plane &p, float times)
{
    size_t in = 0;
    for (size_t i = 3; i < p.data.size(); i += 4)
    {
        in += float(p.data[i]) * times > 107;
    }
    return float(in) / float(p.data.size() / 4);
}
// The levels of a picture with holes. Leaves would thin out with distance:
// each level is made to cover as much as the first.
Levels pictureLevels(Plane p)
{
    Levels out;
    const float goal = covered(p, 1);
    while (true)
    {
        out.push_back(packed(p, false));
        if (p.size <= 4)
        {
            return out;
        }
        p = halved(p, true);
        if (goal < .995f)
        {
            float low = 1, high = 5;
            for (int i = 0; i < 7; i++)
            {
                const float mid = (low + high) * .5f;
                (covered(p, mid) < goal ? low : high) = mid;
            }
            for (size_t i = 3; i < p.data.size(); i += 4)
            {
                p.data[i] = uint8_t(std::min(255.f, float(p.data[i]) * low));
            }
        }
    }
}
struct Surface
{
    Levels colour, relief, depth;
};
// Three files of a layer into the levels of the three arrays.
Surface cook(const std::filesystem::path &stem)
{
    Surface out;
    const Plane c = read(stem.string() + "_c.jpg", 3), n = read(stem.string() + "_n.jpg", 3), h = read(stem.string() + "_h.jpg", 3);
    Plane colour{c.size, 4, std::vector<uint8_t>(size_t(c.size * c.size * 4))}, normal{n.size, 2, std::vector<uint8_t>(size_t(n.size * n.size * 2))},
        depth{h.size, 2, std::vector<uint8_t>(size_t(h.size * h.size * 2))};
    for (size_t i = 0; i < size_t(c.size * c.size); i++)
    {
        std::memcpy(&colour.data[i * 4], &c.data[i * 3], 3);
        colour.data[i * 4 + 3] = n.data[i * 3 + 2];
        normal.data[i * 2] = n.data[i * 3];
        normal.data[i * 2 + 1] = n.data[i * 3 + 1];
    }
    for (size_t i = 0; i < size_t(h.size * h.size); i++)
    {
        depth.data[i * 2] = h.data[i * 3];
        depth.data[i * 2 + 1] = h.data[i * 3 + 1];
    }
    while (true)
    {
        out.colour.push_back(packed(colour, false));
        out.relief.push_back(packed(normal, true));
        if (colour.size <= 4)
        {
            break;
        }
        Plane small = halved(colour, true);
        // Relief too fine for the next level becomes roughness, or it would sparkle.
        for (int y = 0; y < small.size; y++)
        {
            for (int x = 0; x < small.size; x++)
            {
                Vec3 mean;
                for (int i = 0; i < 4; i++)
                {
                    const uint8_t *t = normal.at(2 * x + i % 2, 2 * y + i / 2);
                    const float u = float(t[0]) / 127.5f - 1, v = float(t[1]) / 127.5f - 1;
                    mean += Vec3{u, v, std::sqrt(std::max(0.f, 1 - u * u - v * v))} * .25f;
                }
                const float length = std::min(1.f, mean.length()), rough = float(small.at(x, y)[3]) / 255;
                const float wide = rough * rough * rough * rough + std::min(.25f, 1.4f * (1 - length) / length);
                small.at(x, y)[3] = uint8_t(std::min(255.f, 255 * std::sqrt(std::sqrt(wide)) + .5f));
            }
        }
        colour = std::move(small);
        normal = halved(normal, false);
    }
    while (true)
    {
        out.depth.push_back(packed(depth, true));
        if (depth.size <= 4)
        {
            break;
        }
        depth = halved(depth, false);
    }
    return out;
}

unsigned arrayOf(const gl33::Functions &gl, unsigned format, int size, int layers, int levels, unsigned wrap)
{
    unsigned id = 0;
    gl.genTextures(1, &id);
    gl.bindTexture(gl33::Texture2DArray, id);
    for (int l = 0; l < levels; l++)
    {
        const int side = std::max(1, size >> l), blocks = std::max(1, side / 4);
        gl.compressedTexImage3D(gl33::Texture2DArray, l, format, side, side, layers, 0, blocks * blocks * 16 * layers, nullptr);
    }
    gl.texParameteri(gl33::Texture2DArray, gl33::MinFilter, gl33::LinearMipmapLinear);
    gl.texParameteri(gl33::Texture2DArray, gl33::MagFilter, gl33::Linear);
    gl.texParameteri(gl33::Texture2DArray, gl33::WrapS, int(wrap));
    gl.texParameteri(gl33::Texture2DArray, gl33::WrapT, int(wrap));
    gl.texParameteri(gl33::Texture2DArray, gl33::MaxLevel, levels - 1);
    gl.texParameterf(gl33::Texture2DArray, gl33::MaxAnisotropy, 12.f);
    return id;
}
void fill(const gl33::Functions &gl, unsigned id, unsigned format, int size, int layer, const Levels &levels)
{
    gl.bindTexture(gl33::Texture2DArray, id);
    for (size_t l = 0; l < levels.size(); l++)
    {
        const int side = std::max(1, size >> l);
        gl.compressedTexSubImage3D(gl33::Texture2DArray, int(l), 0, 0, layer, side, side, 1, format, int(levels[l].size()), levels[l].data());
    }
}
nlohmann::json parsed(const std::filesystem::path &file)
{
    std::ifstream in(file);
    if (!in)
    {
        throw std::runtime_error("Falta " + file.string());
    }
    return nlohmann::json::parse(in);
}
} // namespace

DayScene::~DayScene()
{
    rest();
    if (const auto *gl = opened ? gl33::functions() : nullptr)
    {
        for (unsigned *t : {&colour, &relief, &depth, &pictures, &pictureRelief, &ownRelief, &ownMasks, &scans, &environment, &cube, &links, &grade})
        {
            if (*t)
            {
                gl->deleteTextures(1, t);
            }
        }
        if (seen.id)
        {
            UnloadTexture(seen);
        }
    }
}

void DayScene::rest()
{
    if (work.valid())
    {
        stop = true;
        work.wait();
        work = {};
        stop = false;
    }
}

int DayScene::material(const std::string &name) const
{
    for (size_t i = 0; i < materials.size(); i++)
    {
        if (materials[i].name == name)
        {
            return int(i);
        }
    }
    return 0;
}

void DayScene::open()
{
    if (opened)
    {
        return;
    }
    if (!gl33::functions())
    {
        throw std::runtime_error("El driver no ofrece OpenGL 3.3 completo");
    }
    const double start = GetTime();
    opened = true;
    loadSurfaces();
    loadPictures();
    loadOwn();
    loadSky();
    loadGrade();
    TraceLog(LOG_INFO, "HANEUL: surfaces and sky ready in %.2f s", GetTime() - start);
}

void DayScene::loadSurfaces()
{
    const auto folder = art / "haneul" / "mat";
    const auto data = parsed(folder / "materials.json"), names = parsed(folder / "layers.json");
    const auto &layers = names.at("layers");
    for (const auto &m : data.at("materials"))
    {
        const int layer = m.at("layer");
        materials.push_back({m.at("name"), float(layer), 1.f / (float(layers.at(size_t(layer)).at("units")) * float(m.at("scale"))),
                             m.at("metal"), m.at("rough")[0], m.at("rough")[1], m.at("relief"), m.at("loose"), m.at("strength"),
                             fromHex(m.at("bare")[0]), m.at("bare")[1],
                             Vector4{m.at("age")[0], m.at("age")[1], m.at("age")[2], m.at("age")[3]}});
    }
    auto wear = [](const nlohmann::json &j) {
        const Vec3 c = fromHex(j.at(1));
        return Vector4{c.x, c.y, c.z, j.at(0).get<float>()};
    };
    for (const auto &l : data.at("looks"))
    {
        Look look{l.at("pattern"), fromHex(l.at("accent")), {}};
        for (size_t i = 0; i < kFinishes; i++)
        {
            look.finishes[i] = wear(l.at("finishes").at(i));
        }
        looks.push_back(look);
    }
    for (size_t i = 0; i < stuff.size(); i++)
    {
        stuff[i] = wear(data.at("stuff").at(i));
    }
    if (materials.size() > size_t(kMaterials) || looks.size() > size_t(kLooks))
    {
        throw std::runtime_error("Demasiados materiales en art/haneul/mat");
    }
    const auto &gl = *gl33::functions();
    const int count = int(layers.size());
    std::vector<Surface> done(static_cast<size_t>(count));
    std::atomic<int> next{0};
    std::atomic<bool> failed{false};
    {
        std::vector<std::thread> hands;
        for (unsigned i = 0; i < std::max(2u, std::thread::hardware_concurrency() * 3 / 4); i++)
        {
            hands.emplace_back([&] {
                try
                {
                    for (int l; (l = next++) < count;)
                    {
                        done[size_t(l)] = cook(folder / std::string(layers[size_t(l)].at("name")));
                    }
                }
                catch (const std::exception &e)
                {
                    TraceLog(LOG_WARNING, "HANEUL: %s", e.what());
                    failed = true;
                }
            });
        }
        for (auto &h : hands)
        {
            h.join();
        }
    }
    if (failed)
    {
        throw std::runtime_error("Faltan texturas en art/haneul/mat");
    }
    gl.pixelStorei(0x0CF5, 1); // GL_UNPACK_ALIGNMENT
    colour = arrayOf(gl, gl33::Bc3Srgb, 2048, count, int(done[0].colour.size()), gl33::Repeat);
    relief = arrayOf(gl, gl33::Bc5, 2048, count, int(done[0].relief.size()), gl33::Repeat);
    depth = arrayOf(gl, gl33::Bc5, 1024, count, int(done[0].depth.size()), gl33::Repeat);
    for (int l = 0; l < count; l++)
    {
        fill(gl, colour, gl33::Bc3Srgb, 2048, l, done[size_t(l)].colour);
        fill(gl, relief, gl33::Bc5, 2048, l, done[size_t(l)].relief);
        fill(gl, depth, gl33::Bc5, 1024, l, done[size_t(l)].depth);
    }
    gl.bindTexture(gl33::Texture2DArray, 0);
}

void DayScene::loadPictures()
{
    const auto folder = art / "haneul" / "mat";
    const auto data = parsed(folder / "pictures.json");
    const auto &sheets = data.at("sheets");
    const int count = int(sheets.size());
    std::vector<std::future<std::pair<Levels, Levels>>> hands;
    for (const auto &s : sheets)
    {
        worn.push_back({s.at("rough"), s.at("metal")});
        hands.push_back(std::async(std::launch::async, [stem = folder / ("pic_" + std::string(s.at("name")))] {
            const Plane c = read(stem.string() + ".png", 4, 2048);
            Plane n{c.size, 2, std::vector<uint8_t>(size_t(c.size * c.size * 2), uint8_t(128))};
            if (std::filesystem::exists(stem.string() + "_n.jpg"))
            {
                const Plane from = read(stem.string() + "_n.jpg", 3, c.size);
                for (size_t i = 0; i < size_t(c.size * c.size); i++)
                {
                    n.data[i * 2] = from.data[i * 3];
                    n.data[i * 2 + 1] = from.data[i * 3 + 1];
                }
            }
            Levels relief;
            while (true)
            {
                relief.push_back(packed(n, true));
                if (n.size <= 4)
                {
                    break;
                }
                n = halved(n, false);
            }
            return std::pair{pictureLevels(c), relief};
        }));
    }
    const auto &gl = *gl33::functions();
    for (int l = 0; l < count; l++)
    {
        const auto [c, n] = hands[size_t(l)].get();
        if (!l)
        {
            pictures = arrayOf(gl, gl33::Bc3Srgb, 2048, count, int(c.size()), gl33::ClampToEdge);
            pictureRelief = arrayOf(gl, gl33::Bc5, 2048, count, int(n.size()), gl33::ClampToEdge);
        }
        fill(gl, pictures, gl33::Bc3Srgb, 2048, l, c);
        fill(gl, pictureRelief, gl33::Bc5, 2048, l, n);
    }
    gl.bindTexture(gl33::Texture2DArray, 0);
}

Vector4 DayScene::own(const std::string &name, bool scan) const
{
    const auto &all = scan ? scanned : places;
    const auto it = all.find(name);
    return it == all.end() ? Vector4{0, 0, 0, -1} : it->second;
}

// The maps of the props share the layers of two arrays, each in a square with
// a side that is a power of two. Sorted by size, they fill them without gaps.
void DayScene::loadOwn()
{
    const auto folder = art / "haneul" / "props" / "map";
    if (!std::filesystem::is_directory(folder))
    {
        return;
    }
    constexpr int kLayer = 2048, kLeast = 256, kLevels = 6;
    struct Piece
    {
        std::string name;
        int size = 0, layer = 0, x = 0, y = 0;
        Levels relief, masks;
    };
    const auto &gl = *gl33::functions();
    gl.pixelStorei(0x0CF5, 1); // GL_UNPACK_ALIGNMENT
    for (const bool photographs : {false, true})
    {
        const std::string tail = photographs ? "_c.jpg" : "_n.jpg";
        std::vector<Piece> pieces;
        for (const auto &file : std::filesystem::directory_iterator(folder))
        {
            const std::string name = file.path().filename().string();
            if (name.ends_with(tail))
            {
                pieces.push_back({name.substr(0, name.size() - tail.size()), 0, 0, 0, 0, {}, {}});
            }
        }
        std::atomic<size_t> next{0};
        std::atomic<bool> failed{false};
        std::vector<std::thread> hands;
        for (unsigned i = 0; i < std::max(2u, std::thread::hardware_concurrency() * 3 / 4); i++)
        {
            hands.emplace_back([&] {
                try
                {
                    for (size_t k; (k = next++) < pieces.size();)
                    {
                        Piece &p = pieces[k];
                        const std::string stem = (folder / p.name).string();
                        const Plane a = read(stem + tail, 3);
                        p.size = a.size;
                        const Plane b = photographs ? read(stem + "_r.jpg", 3, a.size) : read(stem + "_m.jpg", 3, a.size / 2);
                        const size_t texels = size_t(a.size * a.size);
                        Plane masks{b.size, 4, std::vector<uint8_t>(size_t(b.size * b.size * 4))};
                        Plane relief{a.size, 2, {}};
                        if (photographs) // colour and roughness
                        {
                            for (size_t t = 0; t < texels; t++)
                            {
                                std::memcpy(&masks.data[t * 4], &a.data[t * 3], 3);
                                masks.data[t * 4 + 3] = b.data[t * 3];
                            }
                        }
                        else
                        {
                            relief.data.resize(texels * 2);
                            for (size_t t = 0; t < texels; t++)
                            {
                                relief.data[t * 2] = a.data[t * 3];
                                relief.data[t * 2 + 1] = a.data[t * 3 + 1];
                            }
                            const Plane open = halved(a, false);
                            for (size_t t = 0; t < texels / 4; t++)
                            {
                                std::memcpy(&masks.data[t * 4], &b.data[t * 3], 3);
                                masks.data[t * 4 + 3] = open.data[t * 3 + 2];
                            }
                        }
                        for (int l = 0; l < kLevels; l++)
                        {
                            p.masks.push_back(packed(masks, false));
                            masks = halved(masks, photographs);
                            if (!photographs)
                            {
                                p.relief.push_back(packed(relief, true));
                                relief = halved(relief, false);
                            }
                        }
                    }
                }
                catch (const std::exception &e)
                {
                    TraceLog(LOG_WARNING, "HANEUL: %s", e.what());
                    failed = true;
                }
            });
        }
        for (auto &h : hands)
        {
            h.join();
        }
        if (failed)
        {
            throw std::runtime_error("Faltan mapas en art/haneul/props/map");
        }
        if (pieces.empty())
        {
            continue;
        }
        std::sort(pieces.begin(), pieces.end(), [](const Piece &a, const Piece &b) { return a.size != b.size ? a.size > b.size : a.name < b.name; });
        size_t cell = 0; // of the smallest ones, along a curve that never leaves a square half done
        constexpr size_t across = kLayer / kLeast, each = across * across;
        for (Piece &p : pieces)
        {
            const size_t side = size_t(std::max(1, p.size / kLeast));
            p.layer = int(cell / each);
            for (size_t bit = 0, rest = cell % each; bit < 8; bit++)
            {
                p.x |= int(rest >> (2 * bit) & 1) << bit;
                p.y |= int(rest >> (2 * bit + 1) & 1) << bit;
            }
            cell += side * side;
            auto &to = photographs ? scanned : places;
            to[p.name] = {float(p.x * kLeast) / kLayer, float(p.y * kLeast) / kLayer, float(p.size) / kLayer, float(p.layer)};
        }
        const int layers = int((cell + each - 1) / each), half = photographs ? kLayer : kLayer / 2;
        const unsigned format = photographs ? gl33::Bc3Srgb : gl33::Bc3;
        unsigned &second = photographs ? scans : ownMasks;
        if (!photographs)
        {
            ownRelief = arrayOf(gl, gl33::Bc5, kLayer, layers, kLevels, gl33::ClampToEdge);
        }
        second = arrayOf(gl, format, half, layers, kLevels, gl33::ClampToEdge);
        auto put = [&](unsigned id, unsigned kind, int size, const Piece &p, const Levels &levels) {
            gl.bindTexture(gl33::Texture2DArray, id);
            const int part = kLayer / size; // the masks have half the side
            for (int l = 0; l < kLevels; l++)
            {
                const int side = std::max(4, p.size / part >> l);
                gl.compressedTexSubImage3D(gl33::Texture2DArray, l, p.x * kLeast / part >> l, p.y * kLeast / part >> l, p.layer, side, side, 1, kind,
                                           int(levels[size_t(l)].size()), levels[size_t(l)].data());
            }
        };
        for (const Piece &p : pieces)
        {
            if (!photographs)
            {
                put(ownRelief, gl33::Bc5, kLayer, p, p.relief);
            }
            put(second, format, half, p, p.masks);
        }
        gl.bindTexture(gl33::Texture2DArray, 0);
        TraceLog(LOG_INFO, "HANEUL: %d maps of props in %d layers", int(pieces.size()), layers);
    }
}

void DayScene::loadSky()
{
    const auto &gl = *gl33::functions();
    Image image = LoadImage((art / "haneul" / "Sky.jpg").string().c_str());
    std::ifstream in(art / "haneul" / "Sky.env", std::ios::binary);
    if (!image.data || !in)
    {
        throw std::runtime_error("Falta el cielo de art/haneul");
    }
    seen = LoadTextureFromImage(image);
    UnloadImage(image);
    GenTextureMipmaps(&seen);
    SetTextureFilter(seen, TEXTURE_FILTER_TRILINEAR);
    rlTextureParameters(seen.id, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_REPEAT);
    rlTextureParameters(seen.id, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);

    gl.genTextures(1, &environment);
    gl.bindTexture(gl33::Texture2DArray, environment);
    for (int l = 0; l < 6; l++)
    {
        const int wide = 512 >> l, high = wide / 2;
        std::vector<uint16_t> level(size_t(wide * high * 4));
        in.read(reinterpret_cast<char *>(level.data()), std::streamsize(level.size() * 2));
        gl.texImage3D(gl33::Texture2DArray, l, int(gl33::Rgba16F), wide, high, 1, 0, gl33::Rgba, gl33::HalfFloat, level.data());
        if (l == 2) // 128 x 64, as the light of the probes sees it
        {
            gloom.resize(size_t(wide * high * 3));
            for (size_t i = 0; i < size_t(wide * high); i++)
            {
                for (size_t k = 0; k < 3; k++)
                {
                    const unsigned h = level[i * 4 + k];
                    const int e = int(h >> 10 & 31);
                    gloom[i * 3 + k] = e ? std::ldexp(float(h & 1023) + 1024, e - 25) : std::ldexp(float(h & 1023), -24);
                }
            }
        }
    }
    gl.texParameteri(gl33::Texture2DArray, gl33::MinFilter, gl33::LinearMipmapLinear);
    gl.texParameteri(gl33::Texture2DArray, gl33::MagFilter, gl33::Linear);
    gl.texParameteri(gl33::Texture2DArray, gl33::WrapS, gl33::Repeat);
    gl.texParameteri(gl33::Texture2DArray, gl33::WrapT, gl33::Clamp);
    gl.texParameteri(gl33::Texture2DArray, gl33::MaxLevel, 5);
    gl.bindTexture(gl33::Texture2DArray, 0);
}

void DayScene::loadGrade()
{
    const auto &gl = *gl33::functions();
    Image strip = LoadImage((art / "haneul" / "Grade.png").string().c_str());
    if (!strip.data || strip.width != 1024 || strip.height != 32)
    {
        throw std::runtime_error("Falta art/haneul/Grade.png");
    }
    ImageFormat(&strip, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    std::vector<uint8_t> cubeOf(32 * 32 * 32 * 3);
    for (int b = 0; b < 32; b++)
    {
        for (int g = 0; g < 32; g++)
        {
            std::memcpy(&cubeOf[size_t((b * 32 + g) * 96)], static_cast<uint8_t *>(strip.data) + (g * 1024 + b * 32) * 3, 96);
        }
    }
    UnloadImage(strip);
    gl.genTextures(1, &grade);
    gl.bindTexture(gl33::Texture3D, grade);
    gl.pixelStorei(0x0CF5, 1);
    gl.texImage3D(gl33::Texture3D, 0, int(gl33::Rgb8), 32, 32, 32, 0, gl33::Rgb, gl33::Byte, cubeOf.data());
    gl.texParameteri(gl33::Texture3D, gl33::MinFilter, gl33::Linear);
    gl.texParameteri(gl33::Texture3D, gl33::MagFilter, gl33::Linear);
    gl.texParameteri(gl33::Texture3D, gl33::MaxLevel, 0);
    for (unsigned way : {gl33::WrapS, gl33::WrapT, gl33::WrapR})
    {
        gl.texParameteri(gl33::Texture3D, way, gl33::Clamp);
    }
    gl.bindTexture(gl33::Texture3D, 0);
}

Vec3 DayScene::skyLight(Vec3 way) const
{
    float u = (std::atan2(way.x, way.z) - std::atan2(sunDir.x, sunDir.z)) / (2 * kPi);
    u -= std::floor(u);
    const int x = std::min(127, int(u * 128)), y = std::clamp(int(std::acos(std::clamp(way.y, -1.f, 1.f)) / kPi * 64), 0, 63);
    const float *c = &gloom[size_t((y * 128 + x) * 3)];
    return {c[0], c[1], c[2]};
}

std::vector<DayScene::Fixture> DayScene::fixtures(const MapData &now, const Structure &structure) const
{
    // The same grid as building() in shaders_day.hpp.
    constexpr float kTile = 2.52f, kStorey = 9.5f, kSlab = .8f;
    std::vector<Fixture> out;
    const auto &chunks = structure.chunks();
    for (size_t i = 0; i < chunks.size(); i++)
    {
        const Slab &slab = now.building.slabs[size_t(chunks[i].slab)];
        const Vec3 n = slab.u.cross(slab.v);
        if (slab.hidden || slab.loose || slab.tone < 17 || std::abs(n.y) < .999f || (n.y < 0 ? slab.front : slab.back) != Finish::Ceiling)
        {
            continue;
        }
        const float y = slab.corner.y + (n.y < 0 ? n.y * slab.depth : 0);
        const float up = std::fmod(y + kStorey * 20 + .001f, kStorey);
        if (std::abs(up - kStorey + kSlab) > .06f)
        {
            continue;
        }
        const int pattern = int(looks[size_t(slab.tone - 17) % looks.size()].pattern + .5f);
        const bool bare = pattern == 6 || pattern == 3;
        const float yaw = size_t(slab.site) < now.building.yaw.size() ? now.building.yaw[size_t(slab.site)] : 0.f;
        const float c = std::cos(yaw), s = std::sin(yaw);
        auto turned = [&](Vec3 p) { return Vector2{c * p.x - s * p.z, s * p.x + c * p.z}; };
        const Vector2 mid = turned(chunks[i].centre);
        const float reach = chunks[i].reach;
        const int every = bare ? 5 : 4;
        for (int gx = int(std::floor((mid.x - reach) / kTile)); gx <= int(std::floor((mid.x + reach) / kTile)); gx++)
        {
            for (int gz = int(std::floor((mid.y - reach) / kTile)); gz <= int(std::floor((mid.y + reach) / kTile)); gz++)
            {
                if ((gx % every + every) % every || (gz % 3 + 3) % 3 != (bare ? 1 : 0))
                {
                    continue;
                }
                const float px = (float(gx) + .5f) * kTile, pz = (float(gz) + (bare ? 1.f : .5f)) * kTile;
                const Vec3 at{c * px + s * pz, y - .1f, -s * px + c * pz};
                // Inside the outline of this chunk, and of no other.
                const float a = (at - slab.corner).dot(slab.u), b = (at - slab.corner).dot(slab.v);
                bool in = false;
                const auto &ring = chunks[i].outline;
                for (size_t k = 0, l = ring.size() - 1; k < ring.size(); l = k++)
                {
                    if ((ring[k].y > b) != (ring[l].y > b) && a < (ring[l].x - ring[k].x) * (b - ring[k].y) / (ring[l].y - ring[k].y) + ring[k].x)
                    {
                        in = !in;
                    }
                }
                if (in)
                {
                    out.push_back({at, bare ? Vec3{4.3f, 3.75f, 2.95f} : Vec3{4.1f, 3.8f, 3.3f}, 13.5f, int(i)});
                }
            }
        }
    }
    TraceLog(LOG_INFO, "HANEUL: %d lamps in the ceilings", int(out.size()));
    return out;
}

Bounce DayScene::bounce(int tone, int finish, int stuffKind) const
{
    if (tone < 17 || looks.empty())
    {
        return {};
    }
    const Look &look = looks[size_t(tone - 17) % looks.size()];
    const Vector4 c = finish == 0 && stuffKind != 0 ? stuff[size_t(stuffKind)] : look.finishes[size_t(finish)];
    Bounce b{{c.x, c.y, c.z}, {}};
    if (finish == int(Finish::Ceiling))
    {
        b.glow = Vec3{.62f, .60f, .55f}; // its lamps, spread over all of it
    }
    return b;
}

void DayScene::upload(Radiance::Cells c)
{
    const auto &gl = *gl33::functions();
    if (c.empty())
    {
        return;
    }
    const int w = c.x1 - c.x0, h = c.y1 - c.y0, d = c.z1 - c.z0;
    std::vector<uint32_t> some(size_t(w * h * d));
    auto gather = [&](const std::vector<uint32_t> &from) {
        size_t at = 0;
        for (int z = c.z0; z < c.z1; z++)
        {
            for (int y = c.y0; y < c.y1; y++, at += size_t(w))
            {
                std::memcpy(&some[at], &from[size_t((z * light.ny + y) * light.nx + c.x0)], size_t(w) * 4);
            }
        }
    };
    gl.pixelStorei(0x0CF5, 4);
    gl.bindTexture(gl33::Texture3D, cube);
    for (int k = 0; k < 6; k++)
    {
        gather(light.cube[size_t(k)]);
        gl.texSubImage3D(gl33::Texture3D, 0, c.x0, c.y0, c.z0 + k * light.nz, w, h, d, gl33::Rgb, gl33::Packed10F11F11F, some.data());
    }
    gl.bindTexture(gl33::Texture3D, links);
    gather(light.links);
    gl.texSubImage3D(gl33::Texture3D, 0, c.x0, c.y0, c.z0, w, h, d, gl33::Rgba, gl33::Byte, some.data());
    gl.bindTexture(gl33::Texture3D, 0);
}

bool DayScene::follow(const MapData &now, const PhysicsWorld *physics, Vec3 sun)
{
    const Structure *structure = physics ? physics->structure() : nullptr;
    const auto &gl = *gl33::functions();
    bool fresh = false;
    if (map != &now && structure)
    {
        rest();
        map = &now;
        fresh = true;
        sunDir = sun;
        const Daylight how{sun, {kSun[0], kSun[1], kSun[2]}, [this](Vec3 d) { return skyLight(d); },
                           [this](int t, int f, int s) { return bounce(t, f, s); }};
        light.prepare(now, *structure, how);
        const auto file = art / haneulFolder / "Light.bin";
        const uint64_t seal = Radiance::seal(now);
        const double start = GetTime();
        if (!light.load(file, seal))
        {
            // Each turn adds a bounce to the ones already there.
            TraceLog(LOG_WARNING, "HANEUL: tracing the light of %d x %d x %d probes", light.nx, light.ny, light.nz);
            for (int turn = 0; turn < 3; turn++)
            {
                light.trace(light.all(), {}, turn == 2 ? 512 : 128, std::max(2, int(std::thread::hardware_concurrency()) - 2));
                TraceLog(LOG_WARNING, "HANEUL: turn %d at %.1f s", turn, GetTime() - start);
                std::fflush(stdout);
            }
            light.save(file, seal);
            TraceLog(LOG_WARNING, "HANEUL: traced in %.1f s", GetTime() - start);
        }
        whole = light.cube;
        wholeLinks = light.links;
        gone.assign(structure->chunks().size(), 0);
        for (unsigned *t : {&cube, &links})
        {
            if (*t)
            {
                gl.deleteTextures(1, t);
            }
            gl.genTextures(1, t);
            gl.bindTexture(gl33::Texture3D, *t);
            const bool colours = t == &cube;
            gl.texImage3D(gl33::Texture3D, 0, int(colours ? gl33::R11FG11FB10F : gl33::Rgba8), light.nx, light.ny, light.nz * (colours ? 6 : 1), 0,
                          colours ? gl33::Rgb : gl33::Rgba, colours ? gl33::Packed10F11F11F : gl33::Byte, nullptr);
            gl.texParameteri(gl33::Texture3D, gl33::MinFilter, colours ? gl33::Linear : gl33::Nearest);
            gl.texParameteri(gl33::Texture3D, gl33::MagFilter, colours ? gl33::Linear : gl33::Nearest);
            gl.texParameteri(gl33::Texture3D, gl33::MaxLevel, 0);
            for (unsigned way : {gl33::WrapS, gl33::WrapT, gl33::WrapR})
            {
                gl.texParameteri(gl33::Texture3D, way, gl33::Clamp);
            }
        }
        upload(light.all());
        followed = structure;
        era = structure->era();
        changes = structure->changes();
    }
    if (!structure || !light.ready())
    {
        return fresh;
    }
    if (structure != followed || structure->era() != era)
    {
        // As new: back to what was read.
        rest();
        followed = structure;
        era = structure->era();
        changes = ~uint64_t(0);
        const bool hurt = std::find(gone.begin(), gone.end(), 1) != gone.end();
        std::fill(gone.begin(), gone.end(), uint8_t(0));
        if (hurt)
        {
            light.cube = whole;
            light.links = wholeLinks;
            upload(light.all());
        }
    }
    const auto time = Clock::now();
    if (work.valid())
    {
        if (work.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return fresh;
        }
        upload(work.get());
        gone = goal;
    }
    if (structure->changes() != changes)
    {
        changes = structure->changes();
        quiet = time;
    }
    if (time - quiet < std::chrono::milliseconds(350))
    {
        return fresh;
    }
    // Around the first thing that has gone since the last time.
    goal = gone;
    Vec3 low{1e9f, 1e9f, 1e9f}, high = -low;
    const auto &chunks = structure->chunks();
    bool any = false;
    for (size_t i = 0; i < chunks.size() && i < goal.size(); i++)
    {
        const uint8_t is = structure->state(int(i)) != Structure::Standing;
        const Vec3 at = chunks[i].centre;
        if (is == goal[i] || (any && ((at - low).lengthSq() > 3600 && (at - high).lengthSq() > 3600)))
        {
            continue;
        }
        any = true;
        goal[i] = is;
        low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
    }
    if (!any)
    {
        quiet = time + std::chrono::hours(1); // until something else happens
        return fresh;
    }
    const auto cells = light.around(low - Vec3{16, 12, 16}, high + Vec3{16, 16, 16});
    work = std::async(std::launch::async, [this, cells] {
        light.trace(cells, goal, 128, 2, &stop);
        return cells;
    });
    return fresh;
}

void DayScene::describe(Shader shader) const
{
    auto unit = [&](const char *name, int u) {
        if (const int at = GetShaderLocation(shader, name); at >= 0)
        {
            SetShaderValue(shader, at, &u, SHADER_UNIFORM_INT);
        }
    };
    unit("skyMap", SkyUnit);
    unit("probeCube", CubeUnit);
    unit("probeLinks", LinksUnit);
    unit("nearShadow", NearShadowUnit);
    unit("farShadow", FarShadowUnit);
    unit("layerColour", ColourUnit);
    unit("layerRelief", ReliefUnit);
    unit("layerDepth", DepthUnit);
    unit("pictureColour", PictureUnit);
    unit("pictureRelief", PictureReliefUnit);
    unit("grade", GradeUnit);
    unit("ownRelief", OwnReliefUnit);
    unit("ownMasks", OwnMasksUnit);
    unit("scans", ScanUnit);
    if (!opened)
    {
        return;
    }
    const float azimuth = std::atan2(sunDir.x, sunDir.z);
    SetShaderValue(shader, GetShaderLocation(shader, "sunAzimuth"), &azimuth, SHADER_UNIFORM_FLOAT);
    if (light.ready())
    {
        const Vec3 step{1 / light.cell.x, 1 / light.cell.y, 1 / light.cell.z};
        const int size[3] = {light.nx, light.ny, light.nz};
        SetShaderValue(shader, GetShaderLocation(shader, "probeFrom"), &light.origin, SHADER_UNIFORM_VEC3);
        SetShaderValue(shader, GetShaderLocation(shader, "probeStep"), &step, SHADER_UNIFORM_VEC3);
        SetShaderValue(shader, GetShaderLocation(shader, "probeSize"), size, SHADER_UNIFORM_IVEC3);
    }
    if (const int at = GetShaderLocation(shader, "pictureWorn"); at >= 0)
    {
        SetShaderValueV(shader, at, worn.data(), SHADER_UNIFORM_VEC2, int(std::min<size_t>(worn.size(), 16)));
    }
    if (const int at = GetShaderLocation(shader, "materials"); at >= 0)
    {
        std::vector<Vector4> a(kMaterials), b(kMaterials), under(kMaterials), age(kMaterials);
        for (size_t i = 0; i < materials.size(); i++)
        {
            const Material &m = materials[i];
            a[i] = {m.layer, m.scale, m.metal, m.relief};
            b[i] = {m.rough, m.bias, m.loose, m.strength};
            under[i] = {m.bare.x, m.bare.y, m.bare.z, m.bareMetal};
            age[i] = m.age;
        }
        SetShaderValueV(shader, GetShaderLocation(shader, "bare"), under.data(), SHADER_UNIFORM_VEC4, kMaterials);
        SetShaderValueV(shader, GetShaderLocation(shader, "age"), age.data(), SHADER_UNIFORM_VEC4, kMaterials);
        SetShaderValueV(shader, at, a.data(), SHADER_UNIFORM_VEC4, kMaterials);
        SetShaderValueV(shader, GetShaderLocation(shader, "polish"), b.data(), SHADER_UNIFORM_VEC4, kMaterials);
        std::vector<Vector4> faces(size_t(kLooks * kFinishes)), accents(static_cast<size_t>(kLooks));
        for (size_t i = 0; i < looks.size(); i++)
        {
            std::copy(looks[i].finishes.begin(), looks[i].finishes.end(), faces.begin() + long(i * kFinishes));
            accents[i] = {looks[i].accent.x, looks[i].accent.y, looks[i].accent.z, looks[i].pattern};
        }
        SetShaderValueV(shader, GetShaderLocation(shader, "looks"), faces.data(), SHADER_UNIFORM_VEC4, int(faces.size()));
        SetShaderValueV(shader, GetShaderLocation(shader, "accents"), accents.data(), SHADER_UNIFORM_VEC4, kLooks);
        SetShaderValueV(shader, GetShaderLocation(shader, "stuffs"), stuff.data(), SHADER_UNIFORM_VEC4, kStuffCount);
    }
}

void DayScene::bind() const
{
    const auto &gl = *gl33::functions();
    auto put = [&](int unit, unsigned kind, unsigned id) {
        gl.activeTexture(gl33::Unit0 + unsigned(unit));
        gl.bindTexture(kind, id);
    };
    put(SkyUnit, gl33::Texture2DArray, environment);
    put(CubeUnit, gl33::Texture3D, cube);
    put(LinksUnit, gl33::Texture3D, links);
    put(ColourUnit, gl33::Texture2DArray, colour);
    put(ReliefUnit, gl33::Texture2DArray, relief);
    put(DepthUnit, gl33::Texture2DArray, depth);
    put(PictureUnit, gl33::Texture2DArray, pictures);
    put(PictureReliefUnit, gl33::Texture2DArray, pictureRelief);
    put(GradeUnit, gl33::Texture3D, grade);
    put(OwnReliefUnit, gl33::Texture2DArray, ownRelief);
    put(OwnMasksUnit, gl33::Texture2DArray, ownMasks);
    put(ScanUnit, gl33::Texture2DArray, scans);
    gl.activeTexture(gl33::Unit0);
}
} // namespace lb::gfx
