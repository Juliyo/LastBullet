#pragma once
// GPU resources: textures, static OBJ models with their material catalog
// (assets/models.json) and the soldier's baked vertex animation.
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
    bool emissive = false;
};

class ModelLibrary
{
  public:
    ModelLibrary(std::filesystem::path root, TextureCache &textures, const MaterialCatalog &catalog, Shader lit);
    ~ModelLibrary();
    ModelLibrary(const ModelLibrary &) = delete;
    ModelLibrary &operator=(const ModelLibrary &) = delete;
    const StaticModel *get(const std::string &relative);
    void setShader(Shader s);

  private:
    std::filesystem::path root;
    TextureCache &textures;
    const MaterialCatalog &catalog;
    Shader lit;
    std::map<std::string, std::unique_ptr<StaticModel>> models;
};

// One baked vertex animation set (soldier_rifle, soldier_rocket, ...).
class VertexAnimation
{
  public:
    VertexAnimation(const std::filesystem::path &file, const std::vector<MaterialInfo> *materials,
                    TextureCache &textures, Shader shader);
    int frames() const
    {
        return frameCount;
    }
    // A drawable copy with its own dynamic vertex buffers.
    struct Instance
    {
        std::vector<Mesh> meshes;
        int poseA = -1, poseB = -1;
        float poseT = -1;
    };
    std::unique_ptr<Instance, void (*)(Instance *)> instantiate() const;
    void pose(Instance &instance, int frameA, int frameB, float t) const;
    const std::vector<Material> &materials() const
    {
        return materialList;
    }
    const std::vector<std::string> &materialNames() const
    {
        return names;
    }

  private:
    struct Submesh
    {
        std::vector<uint32_t> vertices; // global vertex index for each local vertex
        std::vector<unsigned short> indices;
        std::vector<float> uv;
    };
    int vertexCount = 0, frameCount = 0;
    float lo[3]{}, hi[3]{};
    std::vector<Submesh> submeshes;
    std::vector<int16_t> positions; // frames * vertices * 3
    std::vector<int8_t> normals;    // frames * vertices * 4
    std::vector<Material> materialList;
    std::vector<std::string> names;
};
} // namespace lb::gfx
