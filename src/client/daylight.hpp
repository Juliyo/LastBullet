#pragma once
// What makes Haneul look real: the arrays of textures that all its surfaces
// share, the sky with the light it gives, and the volume of indirect light
// that follows the buildings as they come down.
#include "client/radiance.hpp"
#include <chrono>
#include <future>
#include <memory>
#include <raylib.h>
#include <string>

namespace lb
{
class PhysicsWorld;
}

namespace lb::gfx
{
class DayScene
{
  public:
    // Texture units out of the way of raylib's materials.
    enum Unit
    {
        SkyUnit = 16,
        CubeUnit,
        LinksUnit,
        NearShadowUnit,
        FarShadowUnit,
        ColourUnit,
        ReliefUnit,
        DepthUnit,
        PictureUnit,
        PictureReliefUnit,
        GradeUnit
    };
    static constexpr int kMaterials = 64, kLooks = 16, kFinishes = 11;
    static constexpr float kSun[3] = {10.8f, 9.35f, 7.5f}; // what a surface facing it gets

    explicit DayScene(std::filesystem::path art) : art(std::move(art))
    {
    }
    ~DayScene();
    DayScene(const DayScene &) = delete;
    DayScene &operator=(const DayScene &) = delete;

    void open(); // the first time, about a second
    bool ready() const
    {
        return opened;
    }
    // Reads or traces the light of this map, and what breaks since. True
    // when the uniforms have to be described again.
    bool follow(const MapData &map, const PhysicsWorld *physics, Vec3 sun);
    // The uniforms that never change, for each program that uses all this.
    void describe(Shader shader) const;
    void bind() const;
    Texture sky() const
    {
        return seen;
    }
    int material(const std::string &name) const;

  private:
    struct Material
    {
        std::string name;
        float layer, scale, metal, rough, bias, relief, loose, strength;
    };
    struct Look
    {
        float pattern;
        Vec3 accent;
        std::array<Vector4, kFinishes> finishes; // colour, linear, and material
    };
    std::filesystem::path art;
    bool opened = false;
    unsigned colour = 0, relief = 0, depth = 0;            // arrays: surfaces
    unsigned pictures = 0, pictureRelief = 0; // and what has its own
    std::vector<Vector2> worn;                // of each picture: roughness, metal
    unsigned environment = 0, cube = 0, links = 0, grade = 0;
    Texture seen{};
    std::vector<Material> materials;
    std::vector<Look> looks;
    std::array<Vector4, kStuffCount> stuff{};
    std::vector<float> gloom; // the sky, for the tracer
    Vec3 sunDir;

    const MapData *map = nullptr;
    Radiance light;
    std::array<std::vector<uint32_t>, 6> whole; // as built
    std::vector<uint32_t> wholeLinks;
    std::vector<uint8_t> gone, goal;
    const Structure *followed = nullptr;
    uint32_t era = 0;
    uint64_t changes = 0;
    std::chrono::steady_clock::time_point quiet;
    std::atomic<bool> stop{false};
    std::future<Radiance::Cells> work;

    void loadSurfaces();
    void loadPictures();
    void loadSky();
    void loadGrade();
    void upload(Radiance::Cells cells);
    Bounce bounce(int tone, int finish, int stuffKind) const;
    Vec3 skyLight(Vec3 way) const;
    void rest(); // waits for the tracer
};
} // namespace lb::gfx
