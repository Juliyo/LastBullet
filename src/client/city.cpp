#include "client/city.hpp"
#include <algorithm>
#include <cstring>
#include <raymath.h>

namespace lb::gfx
{
namespace
{
// Size of the templates made by tools/build_distrito.py.
constexpr float kTile = 2.15f, kRow = 7.f / 3, kLintel = 1.8f, kSlab = 4.4f, kDepth = .6f;
constexpr size_t kMaxRubble = 260;

Matrix matrix(Vec3 t, Vec3 x, Vec3 y, Vec3 z)
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = t.x, m.m13 = t.y, m.m14 = t.z;
    return m;
}

void release(StaticModel &m)
{
    if (m.model.meshCount)
    {
        // The material belongs to a template of the library.
        UnloadMesh(m.model.meshes[0]);
        MemFree(m.model.meshes);
        MemFree(m.model.materials);
        MemFree(m.model.meshMaterial);
    }
    m = {};
}

struct Weld
{
    std::vector<float> positions, normals, uv, tangents;
    std::vector<unsigned char> colors;
    std::vector<unsigned short> indices;

    void add(const StaticModel *part, const Matrix &at)
    {
        if (!part)
        {
            return;
        }
        for (int k = 0; k < part->model.meshCount; k++)
        {
            const Mesh &m = part->model.meshes[k];
            const size_t base = positions.size() / 3;
            if (base + size_t(m.vertexCount) > 65000 || !m.colors || !m.normals)
            {
                return;
            }
            // Axes stay orthogonal, so the inverse scale is enough for normals.
            Vector3 x{at.m0, at.m1, at.m2}, y{at.m4, at.m5, at.m6}, z{at.m8, at.m9, at.m10};
            x = Vector3Scale(x, 1 / std::max(1e-6f, Vector3LengthSqr(x)));
            y = Vector3Scale(y, 1 / std::max(1e-6f, Vector3LengthSqr(y)));
            z = Vector3Scale(z, 1 / std::max(1e-6f, Vector3LengthSqr(z)));
            for (int i = 0; i < m.vertexCount; i++)
            {
                const float *p = m.vertices + i * 3, *n = m.normals + i * 3;
                Vector3 v = Vector3Transform({p[0], p[1], p[2]}, at);
                Vector3 o = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(x, n[0]), Vector3Scale(y, n[1])),
                                                        Vector3Scale(z, n[2])));
                positions.insert(positions.end(), {v.x, v.y, v.z});
                normals.insert(normals.end(), {o.x, o.y, o.z});
                if (part->surface == StaticModel::Surface::Alameda && m.texcoords && m.tangents)
                {
                    uv.insert(uv.end(), m.texcoords + 2 * i, m.texcoords + 2 * i + 2);
                    const auto *t = m.tangents + 4 * i;
                    Matrix axes = at;
                    axes.m12 = axes.m13 = axes.m14 = 0;
                    auto u = Vector3Normalize(Vector3Transform({t[0], t[1], t[2]}, axes));
                    tangents.insert(tangents.end(), {u.x, u.y, u.z, t[3]});
                }
                else
                {
                    uv.insert(uv.end(), {0, 0});
                }
            }
            colors.insert(colors.end(), m.colors, m.colors + m.vertexCount * 4);
            const int count = m.triangleCount * 3;
            for (int i = 0; i < count; i++)
            {
                indices.push_back(static_cast<unsigned short>(base + size_t(m.indices ? m.indices[i] : i)));
            }
        }
    }
    template <typename T> static T *copy(const std::vector<T> &from)
    {
        auto *to = static_cast<T *>(MemAlloc(unsigned(from.size() * sizeof(T))));
        std::memcpy(to, from.data(), from.size() * sizeof(T));
        return to;
    }
    void build(StaticModel &out, const StaticModel &sample) const
    {
        if (indices.empty())
        {
            return;
        }
        Mesh mesh{};
        mesh.vertexCount = int(positions.size() / 3);
        mesh.triangleCount = int(indices.size() / 3);
        mesh.vertices = copy(positions);
        mesh.normals = copy(normals);
        mesh.texcoords = copy(uv);
        if (tangents.size() == size_t(mesh.vertexCount) * 4)
        {
            mesh.tangents = copy(tangents);
        }
        mesh.colors = copy(colors);
        mesh.indices = copy(indices);
        UploadMesh(&mesh, false);
        Model &m = out.model;
        m.transform = MatrixIdentity();
        m.meshCount = m.materialCount = 1;
        m.meshes = static_cast<Mesh *>(MemAlloc(sizeof(Mesh)));
        m.meshes[0] = mesh;
        m.materials = static_cast<Material *>(MemAlloc(sizeof(Material)));
        m.materials[0] = sample.model.materials[sample.model.meshMaterial[0]];
        m.meshMaterial = static_cast<int *>(MemAlloc(sizeof(int)));
        m.meshMaterial[0] = 0;
        out.surface = sample.surface;
        out.bounds = GetMeshBoundingBox(mesh);
        Vector3 c = Vector3Scale(Vector3Add(out.bounds.min, out.bounds.max), .5f);
        out.spheres = {{c.x, c.y, c.z, Vector3Distance(out.bounds.min, out.bounds.max) * .5f}};
    }
};
} // namespace

City::~City()
{
    clear();
}

void City::clear()
{
    for (auto &m : welded)
    {
        release(m);
    }
    welded.clear();
    batches.clear();
    current = nullptr;
    seen.clear();
    cracked.clear();
    pieces.clear();
    wrecks.clear();
    fallen.clear();
    speed.clear();
}

const StaticModel *City::look(size_t i) const
{
    const auto &cell = current->cells[i];
    static const char *names[] = {"Plain", "Window", "Marked"};
    const bool alameda = current->arena == Arena::Alameda;
    std::string name = alameda ? "art/alameda/" : "art/distrito/";
    if (cell.style == Cell::Lintel || cell.style == Cell::Floor)
    {
        name += cell.style == Cell::Lintel ? "Lintel" : "Slab";
    }
    else
    {
        name += names[size_t(cell.style)] + std::to_string(cell.row);
    }
    if (!alameda)
    {
        name += std::to_string(owner[size_t(cell.group)]);
    }
    return models.get(name + ".glb");
}

Matrix City::placement(size_t i) const
{
    const auto &cell = current->cells[i];
    const auto &p = current->props[size_t(current->panels[i])];
    Vec3 s = p.colliderHalf * 2;
    const bool floor = cell.style == Cell::Floor;
    s.x /= floor ? kSlab : kTile;
    s.y /= floor ? 1 : cell.style == Cell::Lintel ? kLintel : kRow;
    s.z /= floor ? kSlab : kDepth;
    return matrix(p.colliderCenter, p.basis.column(0) * s.x, p.basis.column(1) * s.y, p.basis.column(2) * s.z);
}

void City::weld(size_t group)
{
    release(welded[group]);
    Weld mesh;
    const StaticModel *sample = nullptr;
    for (int i : current->groups[group])
    {
        const auto &cell = current->cells[size_t(i)];
        const auto &p = current->props[size_t(current->panels[size_t(i)])];
        // Furniture is drawn from its own model, never a concrete filler.
        if (seen[size_t(i)] == 0 || cell.style == Cell::Fixture)
        {
            continue;
        }
        const auto *part = look(size_t(i));
        sample = sample ? sample : part;
        if (seen[size_t(i)] == 2)
        {
            mesh.add(part, placement(size_t(i)));
        }
        // Torn concrete and bars where a neighbour is missing.
        for (int n : cell.neighbours)
        {
            if (seen[size_t(n)])
            {
                continue;
            }
            const auto &o = current->cells[size_t(n)];
            const bool floor = cell.style == Cell::Floor, side = o.column != cell.column;
            const float sign = side ? float(o.column - cell.column) : float(o.row - cell.row);
            const int across = side ? 0 : floor ? 2 : 1, along = side ? (floor ? 2 : 1) : 0, thick = floor ? 1 : 2;
            const float half[3] = {p.colliderHalf.x, p.colliderHalf.y, p.colliderHalf.z};
            Vec3 out = p.basis.column(across) * sign;
            Vec3 edge = p.colliderCenter + out * half[across];
            const std::string folder = current->arena == Arena::Alameda ? "art/alameda/" : "art/distrito/";
            mesh.add(models.get(folder + ((i + n) % 2 ? "Torn0.glb" : "Torn1.glb")),
                     matrix(edge, out, p.basis.column(along) * (half[along] * 2),
                            p.basis.column(thick) * (half[thick] * 2 / kDepth)));
        }
    }
    if (sample)
    {
        mesh.build(welded[group], *sample);
    }
}

// The piece breaks into lumps that fly, land and fade away.
void City::shatter(size_t i, const PhysicsWorld *physics)
{
    const auto &cell = current->cells[i];
    const auto &p = current->props[size_t(current->panels[i])];
    const bool fixture = cell.style == Cell::Fixture;
    const bool light = fixture && cell.damageScale >= 3;
    wrecks.push_back({p.colliderCenter, p.colliderHalf, p.basis, cell.style == Cell::Floor, light});
    const Vec3 u = p.basis.column(0), v = p.basis.column(1), n = p.basis.column(2);
    const int count = light ? 5 : cell.style == Cell::Floor ? 9 : 6;
    const float ground = physics ? physics->floorBelow(p.colliderCenter - Vec3{0, p.colliderHalf.y + .1f, 0}, 40) : 0.f;
    for (int k = 0; k < count; k++)
    {
        if (pieces.size() >= kMaxRubble)
        {
            pieces.erase(pieces.begin());
        }
        Rubble r;
        r.position = p.colliderCenter + u * (random.range(-.85f, .85f) * p.colliderHalf.x) +
                     v * (random.range(-.85f, .85f) * p.colliderHalf.y) +
                     n * (random.range(-.85f, .85f) * p.colliderHalf.z);
        r.velocity = n * random.range(-5, 5) + u * random.range(-2, 2) + Vec3{0, random.range(-1, 4), 0};
        r.spin = Vec3{random.range(-1, 1), random.range(-1, 1), random.range(-1, 1)}.normalized();
        float size = fixture ? random.range(.29f, .8f) : random.range(.35f, 1.05f);
        r.size = {size * random.range(.7f, 1.3f), size * random.range(.6f, 1.f), size * random.range(.7f, 1.2f)};
        r.life = fixture ? random.range(1.7f, 3.2f) : random.range(4.f, 8.f);
        r.floor = ground + size * .18f;
        r.angle = random.range(0, 6);
        r.kind = fixture ? uint8_t(light ? 3 : 4) : cell.style == Cell::Marked ? 1 : uint8_t(k % 2 ? 0 : 2);
        pieces.push_back(r);
    }
}

void City::sync(const MapData &map, const std::vector<uint8_t> &panels, const std::vector<float> &sunk,
                const PhysicsWorld *physics, float dt)
{
    const bool fresh = current != &map;
    if (fresh)
    {
        clear();
        current = &map;
        welded.resize(map.groups.size());
        fallen.assign(map.loose.size(), 0);
        speed.assign(map.loose.size(), 0);
        // Keep the shared meshes and world bounds across frames. A fitting's panel
        // controls its visibility even when only part of its building has gone.
        if (map.arena == Arena::Alameda)
        {
            for (const auto &d : map.dressing)
            {
                auto &batch = batches[d.model];
                if (!batch.model)
                {
                    batch.model = models.get(dressingFile(d.model));
                    if (!batch.model)
                    {
                        continue;
                    }
                }
                auto basis = Mat3::fromEulerYXZ({0, d.yaw, 0});
                if (d.panel >= 0)
                {
                    // A car on a slope or a sloping roof uses the same
                    // axes as the box it is fitted to. Keep independent
                    // orientations for pictures on walls and flat ceilings.
                    const auto &mount = map.props[size_t(map.panels[size_t(d.panel)])];
                    if (mount.rotation.x != 0 || mount.rotation.z != 0)
                    {
                        basis = mount.basis;
                    }
                }
                const Matrix transform = matrix(d.position, basis.column(0) * d.scale.x, basis.column(1) * d.scale.y,
                                                basis.column(2) * d.scale.z);
                const auto &box = batch.model->bounds;
                const auto centre = Vector3Transform(Vector3Scale(Vector3Add(box.min, box.max), .5f), transform);
                const auto size = Vector3Multiply(Vector3Subtract(box.max, box.min), {d.scale.x, d.scale.y, d.scale.z});
                batch.instances.push_back({transform, {centre.x, centre.y, centre.z, Vector3Length(size) * .5f}, d.panel});
            }
        }
        owner.clear();
        for (const auto &group : map.groups)
        {
            // The colours of the closest base, or none on a plaza.
            Vec3 middle;
            for (int i : group)
            {
                middle += map.props[size_t(map.panels[size_t(i)])].colliderCenter * (1.f / float(group.size()));
            }
            float angle = std::atan2(middle.x, middle.z) * 180 / kPi;
            angle = angle < 0 ? angle + 360 : angle;
            const int sector = int(std::lround(angle / 120));
            const bool block = std::abs(angle - float(sector) * 120) < 27;
            owner.push_back(block ? sector % 3 : 3);
        }
    }
    std::vector<uint8_t> now(map.cells.size(), 2);
    for (size_t i = 0; i < now.size() && i < panels.size(); i++)
    {
        now[i] = uint8_t(panel::level(panels[i]));
    }
    if (now != seen)
    {
        // A whole new round, or joining late: no dust for what was already gone.
        size_t lost = 0;
        for (size_t i = 0; !fresh && i < now.size(); i++)
        {
            lost += !now[i] && seen[i];
        }
        std::vector<bool> dirty(map.groups.size(), fresh);
        for (size_t i = 0; !fresh && i < now.size(); i++)
        {
            if (now[i] != seen[i])
            {
                dirty[size_t(map.cells[i].group)] = true;
                if (!now[i] && lost < 130)
                {
                    shatter(i, physics);
                }
            }
        }
        seen = std::move(now);
        cracked.clear();
        for (size_t i = 0; i < seen.size(); i++)
        {
            if (seen[i] == 1 && map.cells[i].style != Cell::Fixture)
            {
                cracked.push_back({look(i), placement(i)});
            }
        }
        for (size_t g = 0; g < dirty.size(); g++)
        {
            if (dirty[g])
            {
                weld(g);
            }
        }
        changed = true;
    }
    for (size_t k = 0; k < fallen.size(); k++)
    {
        const float target = map.drop(int(k), panels, sunk);
        if (target < fallen[k] || fresh || !map.building.slabs.empty())
        {
            fallen[k] = target;
            speed[k] = 0;
        }
        else if (fallen[k] < target)
        {
            speed[k] += 32 * dt;
            fallen[k] = std::min(target, fallen[k] + speed[k] * dt);
            speed[k] = fallen[k] >= target ? 0 : speed[k];
        }
    }
    for (size_t i = 0; i < pieces.size(); i++)
    {
        auto &r = pieces[i];
        r.age += dt;
        // What was below may be gone by now. A few lumps look again each frame.
        if (physics && (i + turn) % 10 == 0 && r.age > .05f)
        {
            auto below = physics->raycast(r.position + Vec3{0, .8f, 0}, r.position - Vec3{0, 40, 0});
            r.floor = (below.hit ? below.point.y : -60.f) + r.size.y * .18f;
        }
        r.velocity.y -= 26 * dt;
        r.position += r.velocity * dt;
        if (r.position.y < r.floor)
        {
            r.position.y = r.floor;
            r.velocity = {r.velocity.x * .55f, r.velocity.y < -3 ? r.velocity.y * -.28f : 0.f, r.velocity.z * .55f};
        }
        r.angle += dt * std::min(9.f, r.velocity.length() * 1.3f);
    }
    turn++;
    std::erase_if(pieces, [](const Rubble &r) { return r.age > r.life; });
}
} // namespace lb::gfx
