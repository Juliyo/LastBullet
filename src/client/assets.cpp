#include "client/assets.hpp"
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>
#include <rlgl.h>
#include <stdexcept>

namespace lb::gfx
{
namespace
{
Texture solid(Color c)
{
    Image img = GenImageColor(1, 1, c);
    Texture t = LoadTextureFromImage(img);
    UnloadImage(img);
    return t;
}
} // namespace

TextureCache::TextureCache(std::filesystem::path root) : root(std::move(root))
{
    white_ = solid(WHITE);
    black_ = solid(BLACK);
    flat_ = solid({128, 128, 255, 255});
    gray_ = solid({70, 70, 70, 255});
}

TextureCache::~TextureCache()
{
    for (auto &[name, t] : cache)
    {
        if (t.id)
        {
            UnloadTexture(t);
        }
    }
    for (auto t : {white_, black_, flat_, gray_})
    {
        UnloadTexture(t);
    }
}

Texture TextureCache::get(const std::string &relative, Texture fallback)
{
    if (relative.empty())
    {
        return fallback;
    }
    auto it = cache.find(relative);
    if (it == cache.end())
    {
        Texture t = LoadTexture((root / relative).string().c_str());
        if (IsTextureValid(t))
        {
            GenTextureMipmaps(&t);
            SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);      // sets min/mag filters
            SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X); // only adds anisotropy
            SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
        }
        else
        {
            t = {};
        }
        it = cache.emplace(relative, t).first;
    }
    return it->second.id ? it->second : fallback;
}

MaterialCatalog::MaterialCatalog(const std::filesystem::path &file)
{
    std::ifstream in(file);
    if (!in)
    {
        throw std::runtime_error("Falta " + file.string() + ". Ejecuta scripts\\import-media.ps1");
    }
    auto root = nlohmann::json::parse(in, nullptr, true, true);
    for (auto &[model, value] : root.items())
    {
        // PowerShell writes single element arrays as plain objects.
        auto list = value.is_array() ? value : nlohmann::json::array({value});
        auto &out = entries[model];
        for (const auto &m : list)
        {
            if (!m.is_object())
            {
                continue;
            }
            out.push_back({m.value("name", ""), m.value("albedo", ""), m.value("specular", ""), m.value("normal", ""),
                           m.value("emissive", "")});
        }
    }
}

const std::vector<MaterialInfo> *MaterialCatalog::find(const std::string &model) const
{
    auto it = entries.find(model);
    return it == entries.end() ? nullptr : &it->second;
}

void applyMaterial(Material &m, const MaterialInfo *info, TextureCache &textures, Shader shader)
{
    m.shader = shader;
    m.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    m.maps[MATERIAL_MAP_DIFFUSE].texture = info ? textures.get(info->albedo, textures.white()) : textures.white();
    m.maps[MATERIAL_MAP_SPECULAR].texture = info ? textures.get(info->specular, textures.gray()) : textures.gray();
    m.maps[MATERIAL_MAP_NORMAL].texture =
        info ? textures.get(info->normal, textures.flatNormal()) : textures.flatNormal();
    m.maps[MATERIAL_MAP_EMISSION].texture = info ? textures.get(info->emissive, textures.black()) : textures.black();
}

ModelLibrary::ModelLibrary(std::filesystem::path root, TextureCache &textures, const MaterialCatalog &catalog,
                           Shader lit)
    : root(std::move(root)), textures(textures), catalog(catalog), lit(lit)
{
}

ModelLibrary::~ModelLibrary()
{
    for (auto &[name, m] : models)
    {
        if (m)
        {
            UnloadModel(m->model);
        }
    }
}

void ModelLibrary::setShader(Shader s)
{
    lit = s;
    for (auto &[name, m] : models)
    {
        if (m)
        {
            for (int i = 0; i < m->model.materialCount; i++)
            {
                m->model.materials[i].shader = s;
            }
        }
    }
}

const StaticModel *ModelLibrary::get(const std::string &relative)
{
    auto it = models.find(relative);
    if (it != models.end())
    {
        return it->second.get();
    }
    auto path = root / relative;
    std::unique_ptr<StaticModel> result;
    if (std::filesystem::exists(path))
    {
        Model model = LoadModel(path.string().c_str());
        if (IsModelValid(model))
        {
            result = std::make_unique<StaticModel>();
            const auto *infos = catalog.find(relative);
            for (int i = 0; i < model.materialCount; i++)
            {
                const MaterialInfo *info = infos && size_t(i) < infos->size() ? &(*infos)[size_t(i)] : nullptr;
                applyMaterial(model.materials[i], info, textures, lit);
                result->emissive |= info && !info->emissive.empty();
            }
            for (int i = 0; i < model.meshCount; i++)
            {
                auto &mesh = model.meshes[i];
                if (mesh.texcoords && mesh.normals && !mesh.tangents)
                {
                    GenMeshTangents(&mesh);
                }
            }
            result->model = model;
            result->bounds = GetModelBoundingBox(model);
        }
        else
        {
            TraceLog(LOG_WARNING, "MODEL: cannot load %s", path.string().c_str());
        }
    }
    return (models[relative] = std::move(result)).get();
}

VertexAnimation::VertexAnimation(const std::filesystem::path &file, const std::vector<MaterialInfo> *infos,
                                 TextureCache &textures, Shader shader)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("Falta " + file.string() + ". Ejecuta scripts\\import-media.ps1");
    }
    auto read = [&](void *p, size_t n) {
        in.read(static_cast<char *>(p), std::streamsize(n));
        if (!in)
        {
            throw std::runtime_error("Animación dañada: " + file.string());
        }
    };
    char magic[8];
    read(magic, 8);
    if (std::memcmp(magic, "LBANIM1", 8) != 0)
    {
        throw std::runtime_error("Formato de animación desconocido: " + file.string());
    }
    uint32_t vertices, frames, subs;
    read(&vertices, 4);
    read(&frames, 4);
    read(&subs, 4);
    read(lo, 12);
    read(hi, 12);
    vertexCount = int(vertices);
    frameCount = int(frames);
    struct Range
    {
        uint32_t first, count;
    };
    std::vector<Range> ranges(subs);
    for (uint32_t i = 0; i < subs; i++)
    {
        uint8_t len;
        read(&len, 1);
        std::string name(len, ' ');
        read(name.data(), len);
        names.push_back(name);
        read(&ranges[i].first, 4);
        read(&ranges[i].count, 4);
    }
    uint32_t indexCount;
    read(&indexCount, 4);
    std::vector<uint32_t> indices(indexCount);
    read(indices.data(), indexCount * 4);
    std::vector<float> uv(size_t(vertices) * 2);
    read(uv.data(), uv.size() * 4);
    std::vector<uint8_t> frameData(size_t(frames) * vertices * 10);
    read(frameData.data(), frameData.size());
    positions.resize(size_t(frames) * vertices * 3);
    normals.resize(size_t(frames) * vertices * 4);
    for (size_t i = 0; i < size_t(frames) * vertices; i++)
    {
        std::memcpy(&positions[i * 3], &frameData[i * 10], 6);
        std::memcpy(&normals[i * 4], &frameData[i * 10 + 6], 4);
    }
    // Split into submeshes with local 16 bit indices.
    for (const auto &r : ranges)
    {
        Submesh s;
        std::map<uint32_t, unsigned short> local;
        for (uint32_t k = r.first; k < r.first + r.count; k++)
        {
            uint32_t g = indices[k];
            auto [it, fresh] = local.try_emplace(g, (unsigned short)s.vertices.size());
            if (fresh)
            {
                s.vertices.push_back(g);
                s.uv.push_back(uv[g * 2]);
                s.uv.push_back(uv[g * 2 + 1]);
            }
            s.indices.push_back(it->second);
        }
        submeshes.push_back(std::move(s));
    }
    for (size_t i = 0; i < names.size(); i++)
    {
        Material m = LoadMaterialDefault();
        const MaterialInfo *info = nullptr;
        if (infos)
        {
            for (const auto &candidate : *infos)
            {
                if (candidate.name == names[i])
                {
                    info = &candidate;
                }
            }
        }
        applyMaterial(m, info, textures, shader);
        materialList.push_back(m);
    }
}

std::unique_ptr<VertexAnimation::Instance, void (*)(VertexAnimation::Instance *)> VertexAnimation::instantiate() const
{
    auto *inst = new Instance;
    for (const auto &s : submeshes)
    {
        Mesh mesh{};
        mesh.vertexCount = int(s.vertices.size());
        mesh.triangleCount = int(s.indices.size() / 3);
        mesh.vertices = static_cast<float *>(MemAlloc(unsigned(mesh.vertexCount * 3 * sizeof(float))));
        mesh.normals = static_cast<float *>(MemAlloc(unsigned(mesh.vertexCount * 3 * sizeof(float))));
        mesh.texcoords = static_cast<float *>(MemAlloc(unsigned(mesh.vertexCount * 2 * sizeof(float))));
        mesh.indices = static_cast<unsigned short *>(MemAlloc(unsigned(s.indices.size() * sizeof(unsigned short))));
        std::memcpy(mesh.texcoords, s.uv.data(), s.uv.size() * sizeof(float));
        std::memcpy(mesh.indices, s.indices.data(), s.indices.size() * sizeof(unsigned short));
        UploadMesh(&mesh, true);
        inst->meshes.push_back(mesh);
    }
    pose(*inst, 0, 0, 0);
    return {inst, [](Instance *i) {
                for (auto &m : i->meshes)
                {
                    UnloadMesh(m);
                }
                delete i;
            }};
}

void VertexAnimation::pose(Instance &inst, int a, int b, float t) const
{
    a = std::clamp(a, 0, frameCount - 1);
    b = std::clamp(b, 0, frameCount - 1);
    if (inst.poseA == a && inst.poseB == b && std::abs(inst.poseT - t) < 1e-3f)
    {
        return;
    }
    inst.poseA = a;
    inst.poseB = b;
    inst.poseT = t;
    float scale[3], offset[3];
    for (int k = 0; k < 3; k++)
    {
        scale[k] = (hi[k] - lo[k]) / 65535.f;
        offset[k] = lo[k] + 32768.f * scale[k];
    }
    const size_t fa = size_t(a) * size_t(vertexCount), fb = size_t(b) * size_t(vertexCount);
    for (size_t s = 0; s < submeshes.size(); s++)
    {
        auto &mesh = inst.meshes[s];
        const auto &sub = submeshes[s];
        for (size_t v = 0; v < sub.vertices.size(); v++)
        {
            size_t g = sub.vertices[v];
            for (int k = 0; k < 3; k++)
            {
                float pa = positions[(fa + g) * 3 + size_t(k)], pb = positions[(fb + g) * 3 + size_t(k)];
                mesh.vertices[v * 3 + size_t(k)] = (pa + (pb - pa) * t) * scale[k] + offset[k];
                float na = normals[(fa + g) * 4 + size_t(k)], nb = normals[(fb + g) * 4 + size_t(k)];
                mesh.normals[v * 3 + size_t(k)] = (na + (nb - na) * t) / 127.f;
            }
        }
        UpdateMeshBuffer(mesh, 0, mesh.vertices, mesh.vertexCount * 3 * int(sizeof(float)), 0);
        UpdateMeshBuffer(mesh, 2, mesh.normals, mesh.vertexCount * 3 * int(sizeof(float)), 0);
    }
}
} // namespace lb::gfx
