#pragma once
// Everything that furnishes Haneul: machines, pipes, plants, signs. Each model
// is drawn once for all its copies, in three levels of detail. A copy hangs
// from the piece of building that holds it, and goes wherever that goes.
#include "client/assets.hpp"
#include "sim/map.hpp"
#include "sim/structure.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <vector>

// The file of a level of detail. Not NAME2: that is the name of a variant.
inline std::string levelName(const std::string &name, int level)
{
    return level ? name + "_" + std::to_string(level) : name;
}

namespace lb::gfx
{
class Effects;
class Props
{
  public:
    explicit Props(ModelLibrary &models) : models(models)
    {
    }
    ~Props();
    Props(const Props &) = delete;
    Props &operator=(const Props &) = delete;

    // Reads the props of this map the first time, and follows what holds them.
    void follow(const MapData &map, const Structure *structure, Effects *effects, float alpha);
    // The nearest `reach` for each pass: 0 leaves none out for its distance.
    void draw(Shader shader, int surfaceLoc, int instancedLoc, const std::array<Vector4, 6> &frustum, Vec3 eye, bool shadows, unsigned still = 0, bool moving = false);
    // As Ruins::bake: what stands still from now on in a map of shadows.
    void bake(int map);
    // How far the eye goes before the still shadows around it are drawn again.
    static constexpr float kSlack = 18;
    // Alone on a grey floor, for the pictures by which it is judged. Returns
    // its corners, and leaves the map without the rest until it is read again.
    BoundingBox stage(const std::string &name, Vec3 at, float yaw);
    // Where a kind has its own maps, by the name of its file.
    std::function<Vector4(const std::string &, bool)> maps;
    struct Lamp
    {
        Vec3 at, toward, colour;
        float range, cone; // cosine; -2 to every side
    };
    void lamps(std::vector<Lamp> &out) const; // those that still hang
    bool wires = false; // the mesh of what is on the stage
    int drawn() const
    {
        return count;
    }

  private:
    struct Model
    {
        std::string name;
        std::array<const StaticModel *, 3> levels{};
        Vec3 middle;
        float radius = 0;
        bool shade = true; // throws one worth drawing
        std::array<Vector4, 3> own{}, scan{};
        std::vector<Lamp> lamps;
    };
    struct Copy
    {
        int model = 0, chunk = -1;
        Matrix at{}, now{};
        Vec3 middle;
        float radius = 0;
        bool gone = false, moving = false;
        unsigned baked = 0; // the maps of still shadows that have it
    };
    ModelLibrary &models;
    std::vector<Model> kinds;
    std::vector<Copy> copies;
    // The copies that hang from each building, and for how many more frames
    // they are looked at after the last thing that moved in it.
    struct Site
    {
        std::vector<int> copies;
        uint32_t stamp = 0;
        int awake = 0;
    };
    std::vector<Site> sites;
    const MapData *map = nullptr;
    const Structure *structure = nullptr;
    uint64_t changes = ~uint64_t(0);
    bool staged = false;
    unsigned buffer = 0;
    size_t room = 0;
    int count = 0;
    std::vector<std::vector<Matrix>> lists;

    void dress(Model &kind) const;
    void read(const MapData &map, const Structure *structure);
};
} // namespace lb::gfx
