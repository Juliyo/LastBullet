#pragma once
// GPU resources: textures, static OBJ models with their material catalog
// (assets/models.json) and the soldier's baked vertex animation.
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <raylib.h>
#include <string>
#include <vector>

namespace lb::gfx
{
class TextureCache
{
  public:
    explicit TextureCache(std::filesystem::path root);
    ~TextureCache();
    TextureCache(const TextureCache &) = delete;
    TextureCache &operator=(const TextureCache &) = delete;
    // Returns the fallback when the file is missing.
    Texture get(const std::string &relative, Texture fallback);
    Texture white() const
    {
        return white_;
    }
    Texture black() const
    {
        return black_;
    }
    Texture flatNormal() const
    {
        return flat_;
    }
    Texture gray() const
    {
        return gray_;
    }

  private:
    std::filesystem::path root;
    std::map<std::string, Texture> cache;
    Texture white_{}, black_{}, flat_{}, gray_{};
};

struct MaterialInfo
{
    std::string name, albedo, specular, normal, emissive;
};
class MaterialCatalog
{
  public:
    explicit MaterialCatalog(const std::filesystem::path &file);
    const std::vector<MaterialInfo> *find(const std::string &model) const;

  private:
    std::map<std::string, std::vector<MaterialInfo>> entries;
};

// Fills the maps of a raylib material from the catalog entry.
void applyMaterial(Material &m, const MaterialInfo *info, TextureCache &textures, Shader shader);

struct StaticModel
{
    Model model{};
    BoundingBox bounds{};
    std::vector<Vector4> spheres; // local bounding sphere of each mesh (centre, radius)
    bool emissive = false;
    enum class Surface
    {
        Actor,
        Station,
        Prop,
        Suit,
        Helmet,
        Equipment,
        Outfit,
        Alameda,
        Building,
        Fitted, // made for the shader of Haneul
        Hero,   // the pilots' own: occlusion, roughness, metal and what each part is
        HeroSkin // the same, on bones
    };
    Surface surface = Surface::Actor;
    // The pilots' clothes (tools/personajes/trajes.py): what each mesh is made
    // of and, for further away, the same vertices with fewer triangles.
    struct Cloth
    {
        int weave = 0;
        float tiles = 1, fibre = 0, relief = 0;
        std::array<Mesh, 2> far{};
    };
    std::vector<Cloth> cloth;
};

class ModelLibrary
{
  public:
    ModelLibrary(std::filesystem::path root, TextureCache &textures, const MaterialCatalog &catalog, Shader lit);
    ~ModelLibrary();
    ModelLibrary(const ModelLibrary &) = delete;
    ModelLibrary &operator=(const ModelLibrary &) = delete;
    const StaticModel *get(const std::string &relative);
    std::filesystem::path art() const
    {
        return root.parent_path() / "art";
    }
    void setShader(Shader s);

  private:
    std::filesystem::path root;
    TextureCache &textures;
    const MaterialCatalog &catalog;
    Shader lit;
    std::map<std::string, std::unique_ptr<StaticModel>> models;
    // LoadModel owns the mesh arrays but leaves embedded GPU images to us.
    std::map<unsigned, Texture> embedded;
};

// One baked vertex animation set (soldier_rifle, soldier_rocket, ...).
class VertexAnimation
{
  public:
    VertexAnimation(const std::filesystem::path &file, const std::vector<MaterialInfo> *materials,
                    TextureCache &textures, Shader shader);
    ~VertexAnimation();
    VertexAnimation(const VertexAnimation &) = delete;
    VertexAnimation &operator=(const VertexAnimation &) = delete;
    int frames() const
    {
        return frameCount;
    }
    // Transfer bind-pose measurements along the stable face-corner order.
    void prepareSuit(const VertexAnimation &idle);
    // A drawable copy with its own dynamic vertex buffers.
    struct Instance
    {
        std::vector<Mesh> meshes;
        std::vector<bool> stale; // posed on the CPU but not uploaded yet
        int poseA = -1, poseB = -1;
        float poseT = -1;
    };
    std::unique_ptr<Instance, void (*)(Instance *)> instantiate() const;
    void pose(Instance &instance, int frameA, int frameB, float t) const;
    // Uploads a posed mesh before it is drawn. Pilots only read the suit's markers.
    static void upload(Instance &instance, size_t mesh);
    const std::vector<Material> &materials() const
    {
        return materialList;
    }
    enum class Part
    {
        Other,
        Helmet,
        Chest,
        Legs
    };
    Part part(size_t index) const
    {
        return parts[index];
    }

  private:
    struct Submesh
    {
        std::vector<uint32_t> vertices; // global vertex index for each local vertex
        std::vector<unsigned short> indices;
        std::vector<float> uv;
        std::vector<unsigned char> paint;
    };
    int vertexCount = 0, frameCount = 0;
    float lo[3]{}, hi[3]{};
    std::vector<Submesh> submeshes;
    std::vector<int16_t> positions; // frames * vertices * 3
    std::vector<int8_t> normals;    // frames * vertices * 4
    std::vector<Material> materialList;
    std::vector<Part> parts;
};
} // namespace lb::gfx
