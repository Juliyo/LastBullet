#include "client/assets.hpp"
#include "core/math.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <raymath.h>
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

// Part of the station was exported with Y-up positions and Z-up normals.
// Some modules even mix conventions. Raylib expands OBJ face corners, so
// compare each corner against its own triangle before building the TBN frame.
void repairStationNormals(Mesh &mesh)
{
    if (!mesh.normals || mesh.indices)
    {
        return;
    }
    bool changed = false;
    for (int i = 0; i + 2 < mesh.vertexCount; i += 3)
    {
        auto vertex = [&](int v) {
            const float *p = mesh.vertices + (i + v) * 3;
            return Vec3{p[0], p[1], p[2]};
        };
        Vec3 face = (vertex(1) - vertex(0)).cross(vertex(2) - vertex(0)).normalized();
        if (face.lengthSq() < .5f)
        {
            continue;
        }
        for (int k = 0; k < 3; k++)
        {
            float *p = mesh.normals + (i + k) * 3;
            Vec3 n{p[0], p[1], p[2]};
            if (n.dot(face) >= .75f)
            {
                continue;
            }
            Vec3 rotated{n.x, -n.z, n.y};
            n = rotated.dot(face) > .94f ? rotated : face;
            p[0] = n.x;
            p[1] = n.y;
            p[2] = n.z;
            changed = true;
        }
    }
    if (changed)
    {
        UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, mesh.normals,
                         mesh.vertexCount * 3 * int(sizeof(float)), 0);
    }
}
// Several 2017 modules stack faces in the same plane, facing the same way:
// floor markings over the base slab, trims over panels. Both fought in the
// depth buffer and drew shimmering black stripes. The later face is the
// decal, so lift each one a few millimetres above the faces it overlaps.
void layerCoplanarFaces(Mesh &mesh)
{
    if (!mesh.vertices || mesh.indices)
    {
        return;
    }
    struct Face
    {
        std::array<float, 6> corners; // 2D, in the plane
        int layer = 0;
    };
    auto separated = [](const Face &a, const Face &b) {
        for (const Face *f : {&a, &b})
        {
            for (int e = 0; e < 3; ++e)
            {
                const float *p = &f->corners[size_t(e) * 2], *q = &f->corners[size_t((e + 1) % 3) * 2];
                float ax = q[1] - p[1], ay = p[0] - q[0];
                float length = std::sqrt(ax * ax + ay * ay);
                if (length < 1e-6f)
                {
                    continue;
                }
                ax /= length, ay /= length;
                float minA = 1e9f, maxA = -1e9f, minB = 1e9f, maxB = -1e9f;
                for (int k = 0; k < 3; ++k)
                {
                    float da = ax * a.corners[size_t(k) * 2] + ay * a.corners[size_t(k) * 2 + 1];
                    float db = ax * b.corners[size_t(k) * 2] + ay * b.corners[size_t(k) * 2 + 1];
                    minA = std::min(minA, da), maxA = std::max(maxA, da);
                    minB = std::min(minB, db), maxB = std::max(maxB, db);
                }
                if (minA >= maxB - 1e-3f || minB >= maxA - 1e-3f)
                {
                    return true;
                }
            }
        }
        return false;
    };
    std::map<std::array<int, 4>, std::vector<Face>> planes;
    bool changed = false;
    for (int i = 0; i + 2 < mesh.vertexCount; i += 3)
    {
        float *v = mesh.vertices + i * 3;
        Vec3 a{v[0], v[1], v[2]}, b{v[3], v[4], v[5]}, c{v[6], v[7], v[8]};
        Vec3 n = (b - a).cross(c - a);
        if (n.lengthSq() < 1e-12f)
        {
            continue;
        }
        n = n.normalized();
        Vec3 u = n.cross(std::abs(n.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}).normalized(), w = n.cross(u);
        Face face{{u.dot(a), w.dot(a), u.dot(b), w.dot(b), u.dot(c), w.dot(c)}};
        auto &list = planes[{int(std::lround(n.x * 100)), int(std::lround(n.y * 100)), int(std::lround(n.z * 100)),
                             int(std::lround(n.dot(a) * 200))}];
        for (const auto &other : list)
        {
            if (face.layer <= other.layer && !separated(face, other))
            {
                face.layer = other.layer + 1;
            }
        }
        list.push_back(face);
        if (face.layer == 0)
        {
            continue;
        }
        Vec3 lift = n * (.004f * float(face.layer));
        for (int k = 0; k < 9; k += 3)
        {
            v[k] += lift.x, v[k + 1] += lift.y, v[k + 2] += lift.z;
        }
        changed = true;
    }
    if (changed)
    {
        UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, mesh.vertices,
                         mesh.vertexCount * 3 * int(sizeof(float)), 0);
    }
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
            for (auto &cloth : m->cloth)
            {
                for (auto &far : cloth.far)
                {
                    if (far.vaoId)
                    {
                        rlUnloadVertexArray(far.vaoId);
                        rlUnloadVertexBuffer(far.vboId[6]);
                        MemFree(far.vboId);
                    }
                }
            }
            UnloadModel(m->model);
        }
    }
    for (const auto &[id, texture] : embedded)
    {
        UnloadTexture(texture);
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

namespace
{
// art/outfits/<Build>.wear beside the model.
void dressUp(StaticModel &out, const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    auto read = [&](auto &value) { in.read(reinterpret_cast<char *>(&value), sizeof(value)); };
    char magic[4]{};
    uint32_t meshes = 0;
    read(magic);
    read(meshes);
    if (!in || std::memcmp(magic, "WEAR", 4) != 0 || int(meshes) != out.model.meshCount)
    {
        TraceLog(LOG_WARNING, "MODEL: %s missing or of another model", file.string().c_str());
        return;
    }
    for (uint32_t i = 0; i < meshes && in; i++)
    {
        Mesh &mesh = out.model.meshes[i];
        StaticModel::Cloth cloth;
        uint8_t weave;
        uint32_t count = 0, levels = 0;
        read(weave);
        read(cloth.tiles);
        read(cloth.fibre);
        read(cloth.relief);
        read(count);
        cloth.weave = weave;
        if (int(count) != mesh.vertexCount || !mesh.texcoords2)
        {
            TraceLog(LOG_WARNING, "MODEL: %s is of another model", file.string().c_str());
            return;
        }
        // Six bits each, above the pair of joints of each coordinate.
        std::vector<std::array<uint8_t, 2>> marks(count);
        in.read(reinterpret_cast<char *>(marks.data()), std::streamsize(count * 2));
        for (uint32_t v = 0; v < count; v++)
        {
            mesh.texcoords2[v * 2] += 16384.f * float(marks[v][0] >> 2);
            mesh.texcoords2[v * 2 + 1] += 16384.f * float(marks[v][1] >> 2);
        }
        UpdateMeshBuffer(mesh, 5, mesh.texcoords2, int(count * 2 * sizeof(float)), 0);
        read(levels);
        for (uint32_t k = 0; k < levels && in; k++)
        {
            uint32_t indices = 0;
            read(indices);
            std::vector<uint16_t> list(indices);
            in.read(reinterpret_cast<char *>(list.data()), std::streamsize(indices * 2));
            if (!in || k >= cloth.far.size())
            {
                continue;
            }
            // Another reading order of the same buffers.
            Mesh &far = cloth.far[k];
            far = mesh;
            far.triangleCount = int(indices / 3);
            far.vaoId = rlLoadVertexArray();
            far.vboId = static_cast<unsigned int *>(MemAlloc(sizeof(unsigned int) * 9));
            std::copy_n(mesh.vboId, 7, far.vboId);
            rlEnableVertexArray(far.vaoId);
            const struct
            {
                int size, type;
                bool unit;
            } layout[] = {{3, RL_FLOAT, false}, {2, RL_FLOAT, false}, {3, RL_FLOAT, false},
                          {4, RL_UNSIGNED_BYTE, true}, {4, RL_FLOAT, false}, {2, RL_FLOAT, false}};
            for (unsigned a = 0; a < std::size(layout); a++)
            {
                rlEnableVertexBuffer(mesh.vboId[a]);
                rlSetVertexAttribute(a, layout[a].size, layout[a].type, layout[a].unit, 0, 0);
                rlEnableVertexAttribute(a);
            }
            far.vboId[6] = rlLoadVertexBufferElement(list.data(), int(indices * 2), false);
            rlDisableVertexArray();
        }
        out.cloth.push_back(cloth);
    }
}
} // namespace

const StaticModel *ModelLibrary::get(const std::string &relative)
{
    auto it = models.find(relative);
    if (it != models.end())
    {
        return it->second.get();
    }
    auto path = root / relative;
    bool station = relative.starts_with("props/");
    // Imported meshes carry embedded textures and tangent frames.
    const bool outfit = relative.starts_with("art/outfits/");
    const bool hero = relative.starts_with("art/fp/");
    const bool equipment = outfit || hero || relative.starts_with("art/equipment/");
    const bool district = relative.starts_with("art/alameda/");
    const bool imported = equipment || district || relative.starts_with("art/props/");
    bool kit = relative.starts_with("art/") && !imported;
    if (imported)
    {
        path = root.parent_path() / relative;
    }
    if (kit)
    {
        path = root.parent_path() / relative;
    }
    else if (station || relative == "items/platform.obj")
    {
        // The GLBs have the same pivot as their 2017 counterparts. Keep
        // the OBJ catalog key so digital displays and labels use the artists' UVs.
        auto replacement = root.parent_path() / "art" / "landing" / (path.stem().string() + ".glb");
        if (std::filesystem::is_regular_file(replacement))
        {
            path = replacement;
            kit = true;
        }
    }
    std::unique_ptr<StaticModel> result;
    if (std::filesystem::exists(path))
    {
        // raylib enters the OBJ's directory to load its MTL. Restore the
        // native path even after a parse error or on older Windows versions
        // where the narrow CRT may be unable to represent the original path.
        const auto cwd = path.extension() == ".obj" ? std::filesystem::current_path() : std::filesystem::path{};
        Model model = LoadModel(path.string().c_str());
        if (!cwd.empty() && std::filesystem::current_path() != cwd)
        {
            std::filesystem::current_path(cwd);
        }
        if (IsModelValid(model))
        {
            result = std::make_unique<StaticModel>();
            result->surface = hero ? (relative.starts_with("art/fp/Arms") ? StaticModel::Surface::HeroSkin : StaticModel::Surface::Hero)
                              : outfit ? StaticModel::Surface::Outfit
                              : equipment ? StaticModel::Surface::Equipment
                              : district  ? StaticModel::Surface::Alameda
                              : kit       ? StaticModel::Surface::Prop
                              : station ? StaticModel::Surface::Station
                                        : StaticModel::Surface::Actor;
            for (int i = 0; i < model.meshCount; i++)
            {
                if (model.meshes[i].texcoords2 && (relative.starts_with("art/haneul/") || relative.starts_with("art/maqueta/")))
                {
                    result->surface = StaticModel::Surface::Fitted;
                }
            }
            const auto *infos = catalog.find(relative);
            for (int i = 0; imported && i < model.materialCount; i++)
            {
                auto &m = model.materials[i];
                m.shader = lit;
                for (int map = MATERIAL_MAP_ALBEDO; map <= MATERIAL_MAP_BRDF; ++map)
                {
                    auto &t = m.maps[map].texture;
                    if (t.id <= rlGetTextureIdDefault())
                    {
                        continue;
                    }
                    if ((hero || map == MATERIAL_MAP_ALBEDO || map == MATERIAL_MAP_NORMAL) && t.mipmaps <= 1)
                    {
                        GenTextureMipmaps(&t);
                        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
                        if (equipment || district)
                        {
                            SetTextureFilter(t, hero ? TEXTURE_FILTER_ANISOTROPIC_8X : TEXTURE_FILTER_ANISOTROPIC_4X);
                            SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
                        }
                    }
                    embedded.emplace(t.id, t);
                }
                if (m.maps[MATERIAL_MAP_ALBEDO].texture.id <= rlGetTextureIdDefault())
                {
                    m.maps[MATERIAL_MAP_ALBEDO].texture = textures.white();
                }
                if (m.maps[MATERIAL_MAP_NORMAL].texture.id <= rlGetTextureIdDefault())
                {
                    m.maps[MATERIAL_MAP_NORMAL].texture = textures.flatNormal();
                }
                if (hero)
                {
                    m.maps[MATERIAL_MAP_SPECULAR].texture = m.maps[MATERIAL_MAP_ROUGHNESS].texture;
                    continue;
                }
                // Packed occlusion, roughness and metal are not what the specular slot expects.
                m.maps[MATERIAL_MAP_SPECULAR].texture = textures.gray();
                m.maps[MATERIAL_MAP_EMISSION].texture = textures.black();
            }
            for (int i = 0; !imported && i < model.materialCount; i++)
            {
                size_t index = kit ? 0 : size_t(i);
                const MaterialInfo *info = infos && index < infos->size() ? &(*infos)[index] : nullptr;
                applyMaterial(model.materials[i], info, textures, lit);
                result->emissive |= info && !info->emissive.empty();
            }
            for (int i = 0; i < model.meshCount; i++)
            {
                auto &mesh = model.meshes[i];
                if (station && !kit)
                {
                    repairStationNormals(mesh);
                    layerCoplanarFaces(mesh);
                }
                if (!kit && mesh.texcoords && mesh.normals && !mesh.tangents)
                {
                    GenMeshTangents(&mesh);
                }
            }
            result->model = model;
            if (outfit)
            {
                dressUp(*result, std::filesystem::path(path).replace_extension(".wear"));
            }
            result->bounds = GetModelBoundingBox(model);
            for (int i = 0; i < model.meshCount; i++)
            {
                BoundingBox b = GetMeshBoundingBox(model.meshes[i]);
                Vector3 c = Vector3Scale(Vector3Add(b.min, b.max), .5f);
                result->spheres.push_back({c.x, c.y, c.z, Vector3Distance(b.min, b.max) * .5f});
            }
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
    std::vector<std::string> names;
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
        // Material names (blinn1SG etc.) change from one clip to the next.
        const std::string path = info ? info->albedo : "";
        parts.push_back(path.ends_with("azul_casco.jpg")     ? Part::Helmet
                        : path.ends_with("azul_piernas.jpg") ? Part::Legs
                        : path.ends_with("cuerpo_azul.jpg")  ? Part::Chest
                                                             : Part::Other);
    }
}

VertexAnimation::~VertexAnimation()
{
    // Shaders and texture handles are shared with the renderer and TextureCache.
    for (auto material : materialList)
    {
        MemFree(material.maps);
    }
}

void VertexAnimation::prepareSuit(const VertexAnimation &idle)
{
    // Use anatomical height from the standing pose, even for the jump and
    // death animations. Clipping against world Y would make the boots slide.
    for (size_t s = 0; s < parts.size(); ++s)
    {
        if (parts[s] != Part::Legs && parts[s] != Part::Chest)
        {
            continue;
        }
        auto it = std::find(idle.parts.begin(), idle.parts.end(), parts[s]);
        if (it == idle.parts.end())
        {
            continue;
        }
        const auto &reference = idle.submeshes[size_t(it - idle.parts.begin())];
        auto &sub = submeshes[s];
        if (reference.indices.size() != sub.indices.size())
        {
            continue;
        }
        sub.paint.resize(sub.vertices.size() * 4, 255);
        for (size_t i = 0; i < sub.indices.size(); ++i)
        {
            size_t g = reference.vertices[reference.indices[i]];
            auto coord = [&](int k) {
                float t = (float(idle.positions[3 * g + k]) + 32768.f) / 65535.f;
                return idle.lo[k] + t * (idle.hi[k] - idle.lo[k]);
            };
            float y = coord(1);
            auto *paint = &sub.paint[4 * sub.indices[i]];
            paint[0] = static_cast<unsigned char>(std::clamp(std::round(y), 0.f, 255.f));
            // Hide the old printed skin on the sleeves underneath the new armour.
            // Derive the mask in the reference pose so it sticks to each arm.
            if (parts[s] == Part::Chest)
            {
                float arm = std::max(std::abs(coord(0)) - 12.f, -coord(2) - 16.f);
                paint[1] = static_cast<unsigned char>(255 * std::clamp(1.f - arm / 4.f, 0.f, 1.f));
            }
        }

        // Many of the cloth panels were exported as flat triangles. Blend
        // coincident corners of similar orientation once per clip, keeping
        // the creases and UV seams. The game loop only interpolates as usual.
        std::map<std::array<int16_t, 3>, std::vector<size_t>> corners;
        for (size_t g : sub.vertices)
        {
            corners[{positions[3 * g], positions[3 * g + 1], positions[3 * g + 2]}].push_back(g);
        }
        for (auto &[key, group] : corners)
        {
            if (group.size() <= 1)
            {
                continue;
            }
            std::vector<Vec3> raw(group.size());
            for (int frame = 0; frame < frameCount; ++frame)
            {
                auto normal = [&](size_t i) { return &normals[4 * (size_t(frame) * vertexCount + group[i])]; };
                for (size_t i = 0; i < group.size(); ++i)
                {
                    const auto *n = normal(i);
                    raw[i] = Vec3{float(n[0]), float(n[1]), float(n[2])} / 127.f;
                }
                for (size_t i = 0; i < group.size(); ++i)
                {
                    Vec3 sum = raw[i];
                    for (Vec3 n : raw)
                    {
                        if (n.dot(raw[i]) > .54f)
                        {
                            sum += n;
                        }
                    }
                    Vec3 value = sum.normalized() * 127.f;
                    auto *dst = normal(i);
                    dst[0] = int8_t(std::round(value.x));
                    dst[1] = int8_t(std::round(value.y));
                    dst[2] = int8_t(std::round(value.z));
                }
            }
        }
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
        if (!s.paint.empty())
        {
            mesh.colors = static_cast<unsigned char *>(MemAlloc(unsigned(s.paint.size())));
            std::memcpy(mesh.colors, s.paint.data(), s.paint.size());
        }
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
    }
    inst.stale.assign(inst.meshes.size(), true);
}

void VertexAnimation::upload(Instance &inst, size_t s)
{
    if (s >= inst.stale.size() || !inst.stale[s])
    {
        return;
    }
    auto &mesh = inst.meshes[s];
    UpdateMeshBuffer(mesh, 0, mesh.vertices, mesh.vertexCount * 3 * int(sizeof(float)), 0);
    UpdateMeshBuffer(mesh, 2, mesh.normals, mesh.vertexCount * 3 * int(sizeof(float)), 0);
    inst.stale[s] = false;
}
} // namespace lb::gfx
