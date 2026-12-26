#include "client/uniforms.hpp"
#include "client/props.hpp"
#include "client/effects.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <raymath.h>
#include <rlgl.h>

namespace lb::gfx
{
namespace
{
Matrix matrixOf(const Mat3 &r, Vec3 t)
{
    Matrix m = MatrixIdentity();
    m.m0 = r.m[0][0], m.m4 = r.m[0][1], m.m8 = r.m[0][2], m.m12 = t.x;
    m.m1 = r.m[1][0], m.m5 = r.m[1][1], m.m9 = r.m[1][2], m.m13 = t.y;
    m.m2 = r.m[2][0], m.m6 = r.m[2][1], m.m10 = r.m[2][2], m.m14 = t.z;
    return m;
}
Vec3 through(const Matrix &m, Vec3 p)
{
    const Vector3 q = Vector3Transform({p.x, p.y, p.z}, m);
    return {q.x, q.y, q.z};
}
} // namespace

Props::~Props()
{
    if (buffer)
    {
        rlUnloadVertexBuffer(buffer);
    }
}

void Props::read(const MapData &now, const Structure *built)
{
    map = &now;
    structure = built;
    changes = ~uint64_t(0);
    kinds.clear();
    copies.clear();
    sites.clear();
    const auto folder = models.art();
    std::ifstream in(folder / haneulFolder / "props.json");
    if (now.arena != Arena::Haneul || !in)
    {
        return;
    }
    const auto root = nlohmann::json::parse(in);
    for (const auto &m : root.at("models"))
    {
        Model model;
        model.name = m.at("name");
        const int levels = m.value("levels", 1);
        for (int l = 0; l < 3; l++)
        {
            model.levels[size_t(l)] = l < levels ? models.get("art/haneul/props/" + levelName(model.name, l) + ".glb") : nullptr;
        }
        if (!model.levels[0])
        {
            TraceLog(LOG_WARNING, "HANEUL: no model for %s", model.name.c_str());
        }
        else
        {
            const BoundingBox b = model.levels[0]->bounds;
            const Vec3 low{b.min.x, b.min.y, b.min.z}, high{b.max.x, b.max.y, b.max.z};
            model.middle = (low + high) * .5f;
            model.radius = (high - low).length() * .5f;
        }
        model.shade = m.value("shade", true);
        dress(model);
        kinds.push_back(model);
    }
    // [model, position, yaw, pitch, roll (radians), scale, holder]. The holder is the
    // point of the building that it is fixed to, a slab by its number, or none.
    for (const auto &c : root.at("copies"))
    {
        Copy copy;
        copy.model = c.at(0);
        const Vec3 at{c.at(1)[0], c.at(1)[1], c.at(1)[2]};
        const Mat3 turn = Mat3::fromEulerYXZ(Vec3{c.at(3).get<float>(), c.at(2).get<float>(), c.at(4).get<float>()} * RAD2DEG); // the file has radians
        const float size = c.at(5);
        Mat3 scaled = turn;
        for (auto &row : scaled.m)
        {
            for (float &v : row)
            {
                v *= size;
            }
        }
        copy.at = copy.now = matrixOf(scaled, at);
        if (built && c.size() > 6)
        {
            const auto &h = c.at(6);
            const auto &chunks = built->chunks();
            float best = h.is_number() ? 1e9f : 36.f;
            const Vec3 point = h.is_number() ? at : Vec3{h[0], h[1], h[2]};
            for (size_t i = 0; i < chunks.size(); i++)
            {
                const Slab &slab = now.building.slabs[size_t(chunks[i].slab)];
                if (h.is_number() ? chunks[i].slab != h.get<int>() : slab.loose || slab.stuff == Stuff::Glass)
                {
                    continue;
                }
                // To its face, not to its middle: slabs are thin.
                const Vec3 d = point - chunks[i].centre, n = slab.u.cross(slab.v);
                const float out = std::max(0.f, std::abs(d.dot(n)) - slab.depth * .5f);
                const float along = std::max(0.f, d.lengthSq() - d.dot(n) * d.dot(n)), away = out * out * 9 + along;
                if (away < best)
                {
                    best = away;
                    copy.chunk = int(i);
                }
            }
        }
        const Model &kind = kinds[size_t(copy.model)];
        copy.middle = through(copy.at, kind.middle);
        copy.radius = kind.radius * size;
        if (copy.chunk >= 0)
        {
            const size_t site = size_t(now.building.slabs[size_t(built->chunks()[size_t(copy.chunk)].slab)].site);
            sites.resize(std::max(sites.size(), site + 1));
            sites[site].copies.push_back(int(copies.size()));
        }
        copies.push_back(copy);
    }
    TraceLog(LOG_INFO, "HANEUL: %d props of %d kinds", int(copies.size()), int(kinds.size()));
}

void Props::dress(Model &kind) const
{
    for (size_t l = 0; l < 3; l++)
    {
        const std::string name = levelName(kind.name, int(l));
        kind.own[l] = maps ? maps(name, false) : Vector4{0, 0, 0, -1};
        kind.scan[l] = maps ? maps(name, true) : Vector4{0, 0, 0, -1};
    }
    static const nlohmann::json known = [&] {
        std::ifstream in(models.art() / haneulFolder / "props" / "lights.json");
        return in ? nlohmann::json::parse(in) : nlohmann::json::object();
    }();
    if (const auto it = known.find(kind.name); it != known.end())
    {
        for (const auto &l : *it)
        {
            auto three = [&](const char *key) { return Vec3{l.at(key)[0], l.at(key)[1], l.at(key)[2]}; };
            kind.lamps.push_back({three("at"), three("toward"), three("colour"), l.at("range"), l.at("cone")});
        }
    }
}

void Props::lamps(std::vector<Lamp> &out) const
{
    for (const Copy &c : copies)
    {
        if (c.gone)
        {
            continue;
        }
        for (Lamp l : kinds[size_t(c.model)].lamps)
        {
            const Vec3 to = through(c.now, l.at + l.toward);
            l.at = through(c.now, l.at);
            l.toward = (to - l.at).normalized();
            out.push_back(l);
        }
    }
}

BoundingBox Props::stage(const std::string &name, Vec3 at, float yaw)
{
    staged = true;
    kinds.clear();
    copies.clear();
    for (const std::string &which : {std::string("studio"), name})
    {
        Model model;
        model.name = which;
        for (int l = 0; l < 3; l++)
        {
            const std::string file = "art/haneul/props/" + levelName(which, l) + ".glb";
            model.levels[size_t(l)] = std::filesystem::exists(models.art().parent_path() / file) ? models.get(file) : nullptr;
        }
        if (!model.levels[0])
        {
            return {};
        }
        const BoundingBox b = model.levels[0]->bounds;
        const Vec3 low{b.min.x, b.min.y, b.min.z}, high{b.max.x, b.max.y, b.max.z};
        model.middle = (low + high) * .5f;
        model.radius = (high - low).length() * .5f;
        dress(model);
        Copy copy;
        copy.model = int(kinds.size());
        copy.at = copy.now = copy.model ? matrixOf(Mat3::rotationY(yaw), at) : matrixOf(Mat3{}, at);
        copy.middle = through(copy.at, model.middle);
        copy.radius = model.radius;
        kinds.push_back(model);
        copies.push_back(copy);
    }
    const BoundingBox b = kinds[1].levels[0]->bounds;
    copies[0].now.m13 += std::min(0.f, b.min.y);
    return b;
}

void Props::follow(const MapData &now, const Structure *built, Effects *effects, float alpha)
{
    if (staged)
    {
        return;
    }
    if (map != &now || structure != built)
    {
        read(now, built);
    }
    if (!built)
    {
        return;
    }
    const bool first = changes == ~uint64_t(0);
    changes = built->changes();
    int dust = 0;
    for (size_t s = 0; s < sites.size(); s++)
    {
        // The last step is still on its way to be shown for a few frames.
        constexpr int settle = 24;
        const uint32_t stamp = built->stamp(int(s));
        sites[s].awake = first || stamp != sites[s].stamp ? settle : std::max(0, sites[s].awake - 1);
        sites[s].stamp = stamp;
        for (size_t k = 0; sites[s].awake && k < sites[s].copies.size(); k++)
        {
            Copy &c = copies[size_t(sites[s].copies[k])];
            const int state = built->state(c.chunk);
            const bool gone = state == Structure::Gone;
            const Model &kind = kinds[size_t(c.model)];
            if (gone && !c.gone && !first && effects && ++dust <= 6)
            {
                const float r = std::min(c.radius * .5f, 2.2f);
                effects->collapse(c.middle, Mat3{}, {r, r * .7f, r}, false, true);
            }
            c.gone = gone;
            c.moving = state >= 0;
            if (c.moving)
            {
                const auto pose = built->pose(c.chunk, alpha);
                const Vec3 rest = built->chunks()[size_t(c.chunk)].centre;
                c.now = MatrixMultiply(c.at, matrixOf(pose.basis, pose.position - pose.basis * rest));
            }
            else if (!gone)
            {
                c.now = c.at;
            }
            c.middle = through(c.now, kind.middle);
        }
    }
}

void Props::bake(int map)
{
    for (Copy &c : copies)
    {
        c.baked = c.moving || c.gone ? c.baked & ~(1u << map) : c.baked | 1u << map;
    }
}

void Props::draw(Shader shader, int surfaceLoc, int instancedLoc, const std::array<Vector4, 6> &frustum, Vec3 eye, bool shadows, unsigned still, bool moving)
{
    if (copies.empty())
    {
        return;
    }
    lists.resize(kinds.size() * 3);
    for (auto &l : lists)
    {
        l.clear();
    }
    size_t total = 0;
    for (const Copy &c : copies)
    {
        const Model &kind = kinds[size_t(c.model)];
        if (c.gone || !kind.levels[0] || (still && bool(c.baked & still) == moving) || (shadows && !kind.shade))
        {
            continue;
        }
        bool out = false;
        for (const auto &p : frustum)
        {
            out |= p.x * c.middle.x + p.y * c.middle.y + p.z * c.middle.z + p.w < -c.radius;
        }
        if (out)
        {
            continue;
        }
        // How large it looks says how much of it is worth drawing.
        const float seen = c.radius / std::max(1.f, (c.middle - eye).length() - (still == 2 ? kSlack : 0));
        if (seen < (shadows ? .012f : .0035f))
        {
            continue;
        }
        size_t level = seen > .15f ? 0 : seen > .042f ? 1 : 2;
        if (shadows)
        {
            level = std::max<size_t>(level, 1);
        }
        while (level && !kind.levels[level])
        {
            level--;
        }
        lists[size_t(c.model) * 3 + level].push_back(c.now);
        total++;
    }
    if (!shadows)
    {
        count = int(total);
    }
    if (!total)
    {
        return;
    }
    static std::vector<float16> flat;
    flat.clear();
    for (const auto &l : lists)
    {
        for (const Matrix &m : l)
        {
            flat.push_back(MatrixToFloatV(m));
        }
    }
    if (flat.size() > room)
    {
        if (buffer)
        {
            rlUnloadVertexBuffer(buffer);
        }
        room = flat.size() * 3 / 2 + 256;
        buffer = rlLoadVertexBuffer(nullptr, int(room * sizeof(float16)), true);
    }
    rlUpdateVertexBuffer(buffer, flat.data(), int(flat.size() * sizeof(float16)), 0);
    rlDrawRenderBatchActive();
    rlEnableShader(shader.id);
    const int surface = int(StaticModel::Surface::Fitted), on = 1, off = 0;
    rlSetUniform(surfaceLoc, &surface, RL_SHADER_UNIFORM_INT, 1);
    rlSetUniform(instancedLoc, &on, RL_SHADER_UNIFORM_INT, 1);
    rlDisableBackfaceCulling(); // leaves and thin sheets
    rlSetUniformMatrix(shader.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
    const int slot = attributeAt(shader, "instanceTransform");
    const int ownAt = uniformAt(shader, "ownAt"), scanAt = uniformAt(shader, "scanAt");
    size_t from = 0;
    for (size_t i = 0; i < lists.size() && slot >= 0; i++)
    {
        if (lists[i].empty())
        {
            continue;
        }
        const Model &kind = kinds[i / 3];
        if (wires && i >= 3)
        {
            rlEnableWireMode();
        }
        const ::Model &model = kind.levels[i % 3]->model;
        if (ownAt >= 0)
        {
            rlSetUniform(ownAt, &kind.own[i % 3], RL_SHADER_UNIFORM_VEC4, 1);
            rlSetUniform(scanAt, &kind.scan[i % 3], RL_SHADER_UNIFORM_VEC4, 1);
        }
        for (int k = 0; k < model.meshCount; k++)
        {
            const Mesh &mesh = model.meshes[k];
            rlEnableVertexArray(mesh.vaoId);
            rlEnableVertexBuffer(buffer);
            for (unsigned r = 0; r < 4; r++)
            {
                rlEnableVertexAttribute(unsigned(slot) + r);
                rlSetVertexAttribute(unsigned(slot) + r, 4, RL_FLOAT, false, sizeof(float16), int(from * sizeof(float16) + r * 16));
                rlSetVertexAttributeDivisor(unsigned(slot) + r, 1);
            }
            if (mesh.indices)
            {
                rlDrawVertexArrayElementsInstanced(0, mesh.triangleCount * 3, nullptr, int(lists[i].size()));
            }
            else
            {
                rlDrawVertexArrayInstanced(0, mesh.vertexCount, int(lists[i].size()));
            }
        }
        from += lists[i].size();
    }
    rlDisableWireMode();
    rlDisableVertexBuffer();
    rlDisableVertexArray();
    rlEnableBackfaceCulling();
    rlSetUniform(instancedLoc, &off, RL_SHADER_UNIFORM_INT, 1);
    rlDisableShader();
}
} // namespace lb::gfx
