#include "core/profile.hpp"
#include "sim/structure.hpp"
#include "core/crew.hpp"
#include "sim/solver.hpp"
#include "sim/bullet_map.hpp"
#include <BulletCollision/NarrowPhaseCollision/btGjkPairDetector.h>
#include <BulletCollision/NarrowPhaseCollision/btPointCollector.h>
#include <BulletCollision/NarrowPhaseCollision/btVoronoiSimplexSolver.h>
#include <BulletCollision/CollisionShapes/btHeightfieldTerrainShape.h>
#include <btBulletDynamicsCommon.h>
#include <chrono>
#include <numeric>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace lb
{
namespace
{
using bullet::matrix;
using bullet::vector;

// Strengths are stresses over the weight of a unit cube of concrete, so they
// read as the height of the column that would break under its own weight.
struct Properties
{
    float density, tension, shear, compression;
    float health;  // bullets' damage a chunk of ordinary size takes
    float brittle; // impact speed that starts to break it
    float bars;    // chance that a torn bond keeps its reinforcement
    float stiff;   // over that of concrete: what is soft carries little beside it
};
constexpr Properties kStuff[kStuffCount] = {
    {1.00f, 460, 330, 3000, 300, 7.5f, .8f, 1},  // concrete
    {.80f, 110, 150, 400, 170, 5.5f, 0, .4f},     // brick
    {.30f, 70, 70, 45, 60, 4.5f, 0, .08f},         // plaster
    {.60f, 90, 90, 60, 1, 1.5f, 0, .1f},          // glass
    {1.60f, 2600, 1800, 5200, 700, 26, .9f, 3},  // steel
    {.35f, 300, 200, 260, 90, 11, 0, .3f},         // wood
};
const Properties &of(Stuff s)
{
    return kStuff[size_t(s)];
}
constexpr float kGravity = 27.f;  // of the falling parts
constexpr float kHollow = .035f; // of the weight of a solid block: what stands in for a model
constexpr float kInset = .03f, kMargin = .02f;
constexpr int kSubsteps = 2;
constexpr float kAdrift = 200, kLoose = 4; // a displacement nothing whole comes near; the load of what parts there
constexpr float kExact = .02f; // error in the balance of each chunk, over its weight
constexpr int kCrowd = 450; // contacts between parts from which one step has to do
constexpr int kMaxBodies = 420, kMaxLinks = 260;
constexpr float kLinkForce = 900.f; // per unit of crack, over the weight of a unit cube
constexpr int kDebris = btBroadphaseProxy::DebrisFilter, kLight = btBroadphaseProxy::DefaultFilter;
// Impulses fade by this much each substep; the share turns their sum into a
// force, as if each blow lasted some four hundredths of a second.
// A crash is harder on a part than the same force applied slowly.
constexpr float kJolt = .6f, kHeavy = 40;
constexpr float kBlowFade = .8f, kBlowShare = (1 - kBlowFade) * 120;
// Rubble on the ground stops pilots and shots, not the parts that fall.
constexpr int kMound = 64;
constexpr float kMoundMin = -1, kMoundMax = 7, kMoundSunk = .1f;
// Beside the ground: too deep to hold anybody, and where parts are forgotten.
constexpr float kAbyss = -64, kLost = -45;
// Parts smaller than this do not break any further on their own.
constexpr size_t kPanel = 12;
// Between two places of a part heard from the server.
constexpr float kHop = 3 / 60.f;
constexpr size_t kPacket = 1100; // what fits a datagram; a large part may go over it
constexpr size_t kEventMemory = 1024;
// Chunks times iterations of the analysis in one tick, for all the buildings.
constexpr size_t kWork = 60000;

struct Bond
{
    int a, b; // b is -1 for the ground
    Vec3 centre, normal, along, across;
    float length, depth; // of the section, along and across
    float strength = 1;  // what is left of it, 0 once broken
    float load = 0;
    // For the analysis.
    Vec3 ra, rb;
    float kn, kt, bendAlong, bendAcross, twist;
    float tension, shear, compression;
    float area() const
    {
        return length * depth;
    }
};

struct Link
{
    int a, b, bond;
    Vec3 pivot, along;
    float length, force, age = 0, life = 0;
    btPoint2PointConstraint *joint = nullptr;
};

double since(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}
uint64_t digest(const Blueprint &plan)
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const auto &v) {
        uint32_t bits[4] = {};
        static_assert(sizeof(v) <= sizeof(bits));
        std::memcpy(bits, &v, sizeof(v));
        for (uint32_t b : bits)
        {
            h = (h ^ b) * 1099511628211ull;
        }
    };
    for (const Slab &s : plan.slabs)
    {
        for (Vec3 v : {s.corner, s.u, s.v, Vec3{s.width, s.height, s.depth}, Vec3{s.grain, float(s.loose) + 2.f * float(s.hidden), float(s.site)},
                       Vec3{float(s.stuff), float(s.front), float(s.back)}})
        {
            mix(v);
        }
    }
    for (float y : plan.yaw)
    {
        mix(y);
    }
    mix(plan.ground);
    for (const auto &r : plan.raised)
    {
        mix(Vec3{r[0], r[1], r[2]});
        mix(Vec3{r[3], r[4], 0});
    }
    for (const Slab &s : plan.slabs)
    {
        for (Vec3 c : s.clips)
        {
            mix(c);
        }
    }
    return h;
}
} // namespace

struct Structure::Impl
{
    // What is worked out once for each blueprint, however many worlds use it.
    struct Cooked
    {
        uint64_t key = 0;
        std::vector<Chunk> chunks;
        std::vector<Bond> bonds;
        std::vector<std::vector<int>> held;
        std::vector<std::shared_ptr<btConvexHullShape>> hulls;
        std::vector<int> sheet, bearer;
        std::vector<float> built; // the solution of the whole buildings
        std::shared_ptr<const std::vector<float>> stiff;
        Random random{90210};
    };
    static inline std::mutex kitchen;
    static inline std::vector<std::shared_ptr<Cooked>> shelf;

    // One building, analysed on its own and only while something happens to it.
    struct Site
    {
        std::vector<int> members, seams; // its chunks and its bonds
        std::vector<int> standing;
        uint32_t told = 0; // the stamp of the one it shows, when it was last looked at
        solver::System system;
        float far = 0; // the most any of it gives
        bool restart = true, solved = false, dirty = false;
        int waited = 0; // iterations since the question changed
        float calm = 0; // seconds since the last answer
        uint32_t stamp = 1; // moves with anything that can be seen
        float load = 0;
        Vec3 low, high; // where it was built
    };
    std::vector<Site> sites;
    std::vector<int> home; // the site of each chunk
    std::shared_ptr<Cooked> recipe;

    struct Body
    {
        std::unique_ptr<btRigidBody> rigid;
        std::shared_ptr<btCompoundShape> shape; // the same in what shows it
        std::vector<int> chunks;
        Vec3 com; // where its centre of mass was built
        btTransform before;
        btTransform old, shown; // what is seen: the last two places presented
        btTransform from, to; // in a mirror, the last two places heard of
        float way = 1;        // and how far along it is
        btVector3 velocity{0, 0, 0}, spin{0, 0, 0}; // before the last step
        float mass = 0, age = 0, still = 0, cooldown = 0, nextFlex = 0, energy = 0;
        // How far it has gone since that place, and how long ago: something small
        // that trembles where it is wedged would keep the whole pile awake.
        btVector3 mark{0, 0, 0};
        float path = 0, since = 0;
        // At rest on its own, whatever the rest of the pile does: it counts as
        // ground until something moves it.
        bool frozen = false;
        float rest = 0; // for how long it has been all but motionless
        float fuse = 0; // small parts turn to rubble when it runs out
        int links = 0, site = 0, group = 0;
        uint32_t serial = 0;
        std::vector<std::pair<int, Vec3>> blows; // recent impulses on its chunks, fading
    };

    btDiscreteDynamicsWorld &world;
    Blueprint plan;
    std::vector<Chunk> chunks;
    std::vector<Bond> bonds;
    std::vector<std::vector<int>> held; // bonds of each chunk
    std::vector<std::shared_ptr<btConvexHullShape>> hulls;
    std::vector<std::unique_ptr<btCollisionObject>> statics;
    std::vector<int> state;
    std::vector<float> health, wear;
    // What stands in for a prop holds nothing up, however it touches: it hangs
    // from one chunk of the building, its weight counts there, and they fall together.
    std::vector<int> bearer; // that chunk; kNone, on the ground; kSelf, of the building itself
    static constexpr int kNone = -1, kSelf = -2;
    std::vector<Vec3> kick;
    std::vector<float> extra, pressed; // what rests on a standing chunk: used, measured
    std::vector<std::unique_ptr<Body>> bodies;
    std::vector<Link> links;
    std::vector<Event> events;
    uint64_t eventsBefore = 0;
    Random random{90210};
    uint32_t serial = 0;
    uint32_t era = 0;     // rebuilds
    bool mirrored = false;
    uint64_t changed = 0; // times any chunk has changed state
    Stats stats;
    btTransform still = btTransform::getIdentity();

    // The analysis: displacement and turn of every standing chunk under the
    // weight of all of them, by conjugate gradients, a few steps per tick.
    std::vector<float> x; // six for each chunk
    // What each bond adds to the stiffness: how the movement of one chunk
    // pushes itself and the other. Four blocks: aa, ab, ba and bb.
    std::shared_ptr<const std::vector<float>> stiff;
    std::vector<int> local; // the place of each chunk in the system it is in
    solver::System scratch;

    Impl(btDiscreteDynamicsWorld &w, const Blueprint &b) : world(w), plan(b)
    {
        world.setGravity(btVector3(0, -kGravity, 0));
        world.setForceUpdateAllAabbs(false);
        const uint64_t key = digest(plan);
        {
            std::lock_guard lock(kitchen);
            const auto found = std::find_if(shelf.begin(), shelf.end(), [&](const auto &c) { return c->key == key; });
            recipe = found == shelf.end() ? nullptr : *found;
        }
        if (recipe)
        {
            chunks = recipe->chunks;
            bonds = recipe->bonds;
            held = recipe->held;
            hulls = recipe->hulls;
            sheet = recipe->sheet;
            random = recipe->random;
            bearer = recipe->bearer;
            stiff = recipe->stiff;
        }
        else
        {
            cut();
        }
        for (size_t i = 0; i < chunks.size(); i++)
        {
            auto body = std::make_unique<btCollisionObject>();
            body->setCollisionShape(hulls[i].get());
            body->setWorldTransform(btTransform(btQuaternion::getIdentity(), vector(chunks[i].centre)));
            body->setUserIndex(-1);
            body->setUserIndex2(int(i));
            body->setFriction(.8f);
            // Never moves: its box need not be worked out again on every step.
            body->forceActivationState(ISLAND_SLEEPING);
            statics.push_back(std::move(body));
        }
        if (!recipe)
        {
            join();
            hang();
            group();
            stiffen();
        }
        divide();
        lay();
        reset();
        if (!recipe)
        {
            recipe = std::make_shared<Cooked>(Cooked{key, chunks, bonds, held, hulls, sheet, bearer, built, stiff, random});
            std::lock_guard lock(kitchen);
            shelf.push_back(recipe);
            if (shelf.size() > 3)
            {
                shelf.erase(shelf.begin());
            }
        }
    }
    void divide()
    {
        for (const Chunk &c : chunks)
        {
            home.push_back(plan.slabs[size_t(c.slab)].site);
        }
        sites.resize(size_t(home.empty() ? 0 : *std::max_element(home.begin(), home.end())) + 1);
        for (Site &s : sites)
        {
            s.low = {1e9f, 1e9f, 1e9f};
            s.high = -s.low;
        }
        for (size_t i = 0; i < chunks.size(); i++)
        {
            Site &s = sites[size_t(home[i])];
            s.members.push_back(int(i));
            const Vec3 c = chunks[i].centre;
            s.low = {std::min(s.low.x, c.x), std::min(s.low.y, c.y), std::min(s.low.z, c.z)};
            s.high = {std::max(s.high.x, c.x), std::max(s.high.y, c.y), std::max(s.high.z, c.z)};
        }
        for (size_t e = 0; e < bonds.size(); e++)
        {
            if (carries(bonds[e]))
            {
                sites[size_t(home[size_t(bonds[e].a)])].seams.push_back(int(e));
            }
        }
    }
    Site &siteOf(int chunk)
    {
        return sites[size_t(home[size_t(chunk)])];
    }
    // The way the walls of a chunk's building run, as the axes of its boxes.
    Mat3 turned(int chunk) const
    {
        const size_t s = size_t(plan.slabs[size_t(chunks[size_t(chunk)].slab)].site);
        return s < plan.yaw.size() && plan.yaw[s] != 0 ? Mat3::rotationY(plan.yaw[s]) : Mat3{};
    }
    ~Impl()
    {
        clearDynamics();
        world.removeCollisionObject(&ground);
        for (size_t i = 0; i < chunks.size(); i++)
        {
            if (state[i] == Standing)
            {
                world.removeCollisionObject(statics[i].get());
            }
        }
    }

    void tell(Happening kind, int chunk, Vec3 at, Vec3 direction, float size)
    {
        if (events.size() >= kEventMemory)
        {
            const size_t old = kEventMemory / 2;
            events.erase(events.begin(), events.begin() + std::ptrdiff_t(old));
            eventsBefore += old;
        }
        events.push_back({kind, stuff(chunk), at, direction, size, chunk});
    }
    Stuff stuff(int chunk) const
    {
        return plan.slabs[size_t(chunks[size_t(chunk)].slab)].stuff;
    }

    // ------------------------------------------------------------ geometry --
    void cut()
    {
        for (size_t s = 0; s < plan.slabs.size(); s++)
        {
            const Slab &slab = plan.slabs[s];
            const Vec3 n = slab.u.cross(slab.v);
            const int across = std::max(1, int(std::lround(slab.width / slab.grain)));
            const int up = std::max(1, int(std::lround(slab.height / slab.grain)));
            const float w = slab.width / float(across), h = slab.height / float(up);
            std::vector<Vec3> seeds;
            for (int j = 0; j < up; j++)
            {
                for (int i = 0; i < across; i++)
                {
                    seeds.push_back({(float(i) + .5f + random.range(-.36f, .36f)) * w,
                                     (float(j) + .5f + random.range(-.36f, .36f)) * h, 0});
                }
            }
            for (int j = 0; j < up; j++)
            {
                for (int i = 0; i < across; i++)
                {
                    // The points nearer to this seed than to any other.
                    const Vec3 seed = seeds[size_t(j * across + i)];
                    std::vector<Corner> shape = {{0, 0, false},
                                                 {slab.width, 0, false},
                                                 {slab.width, slab.height, false},
                                                 {0, slab.height, false}};
                    // Keeps the side of a line where a*x + b*y <= c.
                    auto trim = [&](float la, float lb, float lc, bool shared) {
                        std::vector<Corner> kept;
                        for (size_t c = 0; c < shape.size(); c++)
                        {
                            const Corner a = shape[c], b = shape[(c + 1) % shape.size()];
                            const float da = a.x * la + a.y * lb - lc;
                            const float db = b.x * la + b.y * lb - lc;
                            const float t = da / (da - db);
                            const Corner cross{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, false};
                            if (da <= 0)
                            {
                                kept.push_back(a);
                                if (db > 0)
                                {
                                    kept.push_back({cross.x, cross.y, shared});
                                }
                            }
                            else if (db <= 0)
                            {
                                kept.push_back({cross.x, cross.y, a.cut});
                            }
                        }
                        shape = std::move(kept);
                    };
                    for (int dj = -2; dj <= 2; dj++)
                    {
                        for (int di = -2; di <= 2; di++)
                        {
                            const int k = i + di, l = j + dj;
                            if ((!di && !dj) || k < 0 || l < 0 || k >= across || l >= up)
                            {
                                continue;
                            }
                            const Vec3 other = seeds[size_t(l * across + k)];
                            const Vec3 middle = (seed + other) * .5f, away = other - seed;
                            trim(away.x, away.y, middle.x * away.x + middle.y * away.y, true);
                        }
                    }
                    for (Vec3 c : slab.clips)
                    {
                        trim(c.x, c.y, c.z, false);
                    }
                    // Corners that coincide leave no edge behind.
                    std::vector<Corner> clean;
                    for (size_t c = 0; c < shape.size(); c++)
                    {
                        const Corner &a = shape[c], &b = shape[(c + 1) % shape.size()];
                        if (std::hypot(a.x - b.x, a.y - b.y) > 1e-3f)
                        {
                            clean.push_back(a);
                        }
                    }
                    if (clean.size() < 3)
                    {
                        continue;
                    }
                    float area = 0, cx = 0, cy = 0;
                    for (size_t c = 0; c < clean.size(); c++)
                    {
                        const Corner &a = clean[c], &b = clean[(c + 1) % clean.size()];
                        const float d = a.x * b.y - b.x * a.y;
                        area += d;
                        cx += (a.x + b.x) * d;
                        cy += (a.y + b.y) * d;
                    }
                    cx /= 3 * area;
                    cy /= 3 * area;
                    area *= .5f;
                    if (area < .05f)
                    {
                        continue; // a sliver left by a clip
                    }
                    Chunk chunk;
                    chunk.slab = int(s);
                    chunk.centre = slab.corner + slab.u * cx + slab.v * cy + n * (slab.depth * .5f);
                    chunk.volume = area * slab.depth;
                    // What only stands in for a model is hollow: a cabinet, a tank, a rack.
                    chunk.mass = chunk.volume * of(slab.stuff).density * (slab.hidden ? kHollow : 1.f);
                    chunk.outline = std::move(clean);
                    auto hull = std::make_shared<btConvexHullShape>();
                    for (const Corner &c : chunk.outline)
                    {
                        const float dx = c.x - cx, dy = c.y - cy, far = std::max(.1f, std::hypot(dx, dy));
                        chunk.reach = std::max(chunk.reach, std::hypot(far, slab.depth * .5f));
                        const float in = std::max(.5f, 1 - kInset * 1.3f / far);
                        for (float side : {-1.f, 1.f})
                        {
                            hull->addPoint(vector(slab.u * (dx * in) + slab.v * (dy * in) +
                                                  n * (side * std::max(.02f, slab.depth * .5f - kInset))),
                                           false);
                        }
                    }
                    hull->recalcLocalAabb();
                    hull->setMargin(kMargin);
                    hulls.push_back(std::move(hull));
                    chunks.push_back(std::move(chunk));
                }
            }
        }
    }

    void bond(int a, int b, Vec3 centre, Vec3 normal, Vec3 along, float length, float depth, float share)
    {
        if (length < .12f || depth < .04f)
        {
            return;
        }
        Bond d{};
        d.a = a;
        d.b = b;
        d.centre = centre;
        d.normal = normal;
        d.along = along;
        d.across = normal.cross(along);
        d.length = length;
        d.depth = depth;
        const Properties &pa = of(stuff(a)), &pb = b < 0 ? pa : of(stuff(b));
        d.tension = std::min(pa.tension, pb.tension) * share;
        d.shear = std::min(pa.shear, pb.shear) * share;
        d.compression = std::min(pa.compression, pb.compression);
        const Vec3 ca = chunks[size_t(a)].centre;
        const Vec3 cb = b < 0 ? centre : chunks[size_t(b)].centre;
        d.ra = centre - ca;
        d.rb = b < 0 ? Vec3{} : centre - cb;
        const float gap = std::max(.5f, distance(ca, cb));
        const float young = 1000 * std::min(pa.stiff, pb.stiff);
        d.kn = young * d.area() / gap;
        d.kt = d.kn * .4f;
        d.bendAlong = young * length * depth * depth * depth / 12 / gap;
        d.bendAcross = young * depth * length * length * length / 12 / gap;
        d.twist = (d.bendAlong + d.bendAcross) * .4f;
        held[size_t(a)].push_back(int(bonds.size()));
        if (b >= 0)
        {
            held[size_t(b)].push_back(int(bonds.size()));
        }
        bonds.push_back(d);
    }

    void join()
    {
        held.assign(chunks.size(), {});
        // Cells for the broad search of neighbours.
        constexpr float cell = 4;
        auto key = [](int i, int j, int k) { return (int64_t(i) + 512) << 40 | (int64_t(j) + 512) << 20 | (int64_t(k) + 512); };
        std::unordered_map<int64_t, std::vector<int>> grid;
        std::vector<std::pair<btVector3, btVector3>> boxes(chunks.size());
        for (size_t i = 0; i < chunks.size(); i++)
        {
            // Along the walls of its building.
            const Mat3 axes = turned(int(i)), back = axes.transposed();
            hulls[i]->getAabb(btTransform(matrix(back), vector(back * chunks[i].centre)), boxes[i].first, boxes[i].second);
            // Back to the size it was drawn at.
            const btVector3 grow(kInset - kMargin, kInset - kMargin, kInset - kMargin);
            boxes[i].first -= grow;
            boxes[i].second += grow;
            const Vec3 c = chunks[i].centre / cell;
            grid[key(int(std::floor(c.x)), int(std::floor(c.y)), int(std::floor(c.z)))].push_back(int(i));
        }
        for (int a = 0; a < int(chunks.size()); a++)
        {
            const Chunk &ca = chunks[size_t(a)];
            const Slab &sa = plan.slabs[size_t(ca.slab)];
            if (sa.loose)
            {
                continue;
            }
            const Vec3 at = ca.centre / cell;
            for (int n = 0; n < 125; n++)
            {
                const auto found = grid.find(key(int(std::floor(at.x)) + n % 5 - 2, int(std::floor(at.y)) + n / 5 % 5 - 2,
                                                 int(std::floor(at.z)) + n / 25 - 2));
                if (found == grid.end())
                {
                    continue;
                }
                for (int b : found->second)
                {
                    const Slab &sb = plan.slabs[size_t(chunks[size_t(b)].slab)];
                    if (b > a && !sb.loose && sb.site == sa.site)
                    {
                        touch(a, b, boxes[size_t(a)], boxes[size_t(b)]);
                    }
                }
            }
            const float sole = float(boxes[size_t(a)].first.y()), footing = foundation(ca.centre);
            const bool low = sole < plan.ground + .06f && bears(boxes[size_t(a)].first, boxes[size_t(a)].second);
            if (low || (footing > plan.ground && sole < footing + .06f && sole > footing - 1.f))
            {
                const btVector3 lo = boxes[size_t(a)].first, hi = boxes[size_t(a)].second;
                const float dx = hi.x() - lo.x(), dz = hi.z() - lo.z();
                const bool wide = dx > dz;
                bond(a, -1, {ca.centre.x, low ? plan.ground : footing, ca.centre.z}, {0, -1, 0},
                     turned(a) * (wide ? Vec3{1, 0, 0} : Vec3{0, 0, 1}),
                     std::max(dx, dz), std::min(dx, dz), 1.5f);
            }
        }
    }

    bool prop(int chunk) const
    {
        return plan.slabs[size_t(chunks[size_t(chunk)].slab)].hidden;
    }
    bool carries(const Bond &b) const // whether it is part of the structure
    {
        return bearer[size_t(b.a)] == kSelf && (b.b < 0 || bearer[size_t(b.b)] == kSelf);
    }
    // Leaves each prop one bond with the rest: best with what is under it.
    void hang()
    {
        bearer.assign(chunks.size(), kSelf);
        std::vector<int> root(plan.slabs.size(), kSelf); // of each prop, once it has one
        std::vector<int> only(plan.slabs.size(), -1);
        std::vector<std::vector<int>> touching(plan.slabs.size());
        std::vector<int> waiting;
        for (size_t e = 0; e < bonds.size(); e++)
        {
            const Bond &b = bonds[e];
            const int sa = chunks[size_t(b.a)].slab, sb = b.b < 0 ? -1 : chunks[size_t(b.b)].slab;
            for (int s : {sa, sb})
            {
                if (sa != sb && s >= 0 && plan.slabs[size_t(s)].hidden)
                {
                    touching[size_t(s)].push_back(int(e));
                }
            }
        }
        for (size_t s = 0; s < plan.slabs.size(); s++)
        {
            if (plan.slabs[s].hidden)
            {
                waiting.push_back(int(s));
            }
        }
        // Those that touch the building first, then what stands on them.
        for (size_t before = waiting.size() + 1; waiting.size() < before;)
        {
            before = waiting.size();
            std::vector<std::pair<int, std::pair<int, int>>> found;
            for (int s : waiting)
            {
                float best = 0;
                std::pair<int, int> pick{-1, kNone};
                for (int e : touching[size_t(s)])
                {
                    const Bond &b = bonds[size_t(e)];
                    const int own = chunks[size_t(b.a)].slab == s ? b.a : b.b, other = own == b.a ? b.b : b.a;
                    const int on = other < 0 ? s : chunks[size_t(other)].slab;
                    if (other >= 0 && prop(other) && only[size_t(on)] < 0)
                    {
                        continue;
                    }
                    const bool under = std::abs(b.normal.y) > .7f && b.centre.y < chunks[size_t(own)].centre.y;
                    if (const float worth = b.area() + (other < 0 ? 2000.f : under ? 1000.f : 0.f) + 1e-3f; worth > best)
                    {
                        best = worth;
                        pick = {e, other < 0 ? kNone : prop(other) ? root[size_t(on)] : other};
                    }
                }
                if (pick.first >= 0)
                {
                    found.push_back({s, pick});
                }
            }
            for (const auto &[s, pick] : found)
            {
                only[size_t(s)] = pick.first;
                root[size_t(s)] = pick.second;
            }
            std::erase_if(waiting, [&](int s) { return only[size_t(s)] >= 0; });
        }
        for (size_t i = 0; i < chunks.size(); i++)
        {
            if (prop(int(i)))
            {
                const int r = root[size_t(chunks[i].slab)];
                bearer[i] = r == kSelf ? kNone : r;
            }
        }
        std::vector<Bond> left;
        held.assign(chunks.size(), {});
        for (size_t e = 0; e < bonds.size(); e++)
        {
            const Bond &b = bonds[e];
            const int sa = chunks[size_t(b.a)].slab, sb = b.b < 0 ? -1 : chunks[size_t(b.b)].slab;
            const bool own = sa == sb || carries(b);
            if (!own && only[size_t(sa)] != int(e) && (sb < 0 || only[size_t(sb)] != int(e)))
            {
                continue;
            }
            held[size_t(b.a)].push_back(int(left.size()));
            if (b.b >= 0)
            {
                held[size_t(b.b)].push_back(int(left.size()));
            }
            left.push_back(b);
        }
        bonds = std::move(left);
    }

    void touch(int a, int b, const std::pair<btVector3, btVector3> &ba, const std::pair<btVector3, btVector3> &bb)
    {
        constexpr float slack = .05f;
        for (int i = 0; i < 3; i++)
        {
            if (ba.first[i] > bb.second[i] + slack || bb.first[i] > ba.second[i] + slack)
            {
                return;
            }
        }
        const Chunk &ca = chunks[size_t(a)], &cb = chunks[size_t(b)];
        const Slab &slab = plan.slabs[size_t(ca.slab)];
        if (ca.slab == cb.slab)
        {
            // Two cells of the same slab share an exact edge.
            const float depth = slab.depth;
            for (size_t i = 0; i < ca.outline.size(); i++)
            {
                const Corner &p0 = ca.outline[i], &p1 = ca.outline[(i + 1) % ca.outline.size()];
                for (size_t j = 0; p0.cut && j < cb.outline.size(); j++)
                {
                    const Corner &q0 = cb.outline[j], &q1 = cb.outline[(j + 1) % cb.outline.size()];
                    if (std::hypot(p0.x - q1.x, p0.y - q1.y) < .01f && std::hypot(p1.x - q0.x, p1.y - q0.y) < .01f)
                    {
                        const float ex = p1.x - p0.x, ey = p1.y - p0.y, length = std::hypot(ex, ey);
                        const Vec3 along = slab.u * (ex / length) + slab.v * (ey / length);
                        const Vec3 normal = slab.u * (ey / length) - slab.v * (ex / length);
                        const Vec3 centre = slab.corner + slab.u * ((p0.x + p1.x) * .5f) +
                                            slab.v * ((p0.y + p1.y) * .5f) + slab.u.cross(slab.v) * (depth * .5f);
                        bond(a, b, centre, normal, along, length, depth, 1);
                        return;
                    }
                }
            }
            return;
        }
        // Different slabs: where the boxes meet, if the shapes really do.
        btVoronoiSimplexSolver simplex;
        btGjkPairDetector gjk(hulls[size_t(a)].get(), hulls[size_t(b)].get(), &simplex, nullptr);
        btGjkPairDetector::ClosestPointInput input;
        input.m_transformA = statics[size_t(a)]->getWorldTransform();
        input.m_transformB = statics[size_t(b)]->getWorldTransform();
        btPointCollector out;
        gjk.getClosestPoints(input, out, nullptr);
        if (out.m_hasResult && out.m_distance > .13f)
        {
            return;
        }
        float lo[3], size[3];
        for (int i = 0; i < 3; i++)
        {
            lo[i] = std::max(ba.first[i], bb.first[i]);
            size[i] = std::max(0.f, float(std::min(ba.second[i], bb.second[i])) - lo[i]);
        }
        const int thin = size[0] <= size[1] && size[0] <= size[2] ? 0 : size[1] <= size[2] ? 1 : 2;
        const int i = (thin + 1) % 3, j = (thin + 2) % 3;
        auto axis = [](int k) { return Vec3{k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f}; };
        const Mat3 axes = turned(a);
        const Vec3 centre = axes * Vec3{lo[0] + size[0] * .5f, lo[1] + size[1] * .5f, lo[2] + size[2] * .5f};
        Vec3 normal = axes * axis(thin);
        if (normal.dot(cb.centre - ca.centre) < 0)
        {
            normal = -normal;
        }
        const int longer = size[i] >= size[j] ? i : j, shorter = longer == i ? j : i;
        bond(a, b, centre, normal, axes * axis(longer), size[longer], size[shorter], .85f);
    }

    // --------------------------------------------------------------- state --
    void clearDynamics()
    {
        for (auto &l : links)
        {
            drop(l);
        }
        links.clear();
        for (auto &b : bodies)
        {
            if (b)
            {
                world.removeRigidBody(b->rigid.get());
            }
        }
        bodies.clear();
    }
    void stand(int i)
    {
        world.addCollisionObject(statics[size_t(i)].get(), btBroadphaseProxy::StaticFilter,
                                 btBroadphaseProxy::AllFilter ^ btBroadphaseProxy::StaticFilter ^ kMound);
        world.updateSingleAabb(statics[size_t(i)].get());
    }
    void reset()
    {
        clearDynamics();
        const size_t n = chunks.size();
        const bool first = state.empty();
        for (size_t i = 0; i < n; i++)
        {
            if (first || state[i] != Standing)
            {
                stand(int(i));
            }
        }
        state.assign(n, Standing);
        changed++;
        health.assign(n, 1);
        wear.assign(n, 0);
        kick.assign(n, {});
        extra.assign(n, 0);
        pressed.assign(n, 0);
        for (auto &b : bonds)
        {
            b.strength = 1;
            b.load = 0;
        }
        x.assign(n * 6, 0);
        local.assign(n, -1);
        sag.assign(n, {});
        rested.assign(n, 0);
        heard.assign(mirrored ? n : 0, 0);
        serial = 0;
        era++;
        for (Site &s : sites)
        {
            s.dirty = true;
            s.stamp++;
        }
        settleTopology();
        level();
        // The buildings stand since long ago: start from the solution.
        if (recipe)
        {
            x = recipe->built;
        }
        if (mirrored)
        {
            stats.settled = true;
            return; // nothing to work out
        }
        Crew::shared().each(int(sites.size()), [&](int i) {
            solve(sites[size_t(i)], 4000);
            measure(sites[size_t(i)]);
            sites[size_t(i)].calm = 9;
            sites[size_t(i)].waited = 0;
        });
        // What has just come in is sorted during the first steps: better now
        // than when the first wall falls.
        for (int k = 0; k < 3; k++)
        {
            world.getBroadphase()->calculateOverlappingPairs(world.getDispatcher());
        }
        stats.settled = true;
        built = x;
    }

    // ------------------------------------------------------------ analysis --
    void prepare(Site &s)
    {
        s.standing.clear();
        for (int i : s.members)
        {
            if (state[size_t(i)] == Standing && bearer[size_t(i)] == kSelf)
            {
                s.standing.push_back(i);
            }
            else
            {
                std::fill_n(&x[size_t(i) * 6], 6, 0.f);
            }
        }
        assemble(s.standing, s.system);
    }
    // The bonds between those chunks, each once.
    void gather(const std::vector<int> &nodes, std::vector<int> &edges) const
    {
        edges.clear();
        for (int i : nodes)
        {
            for (int e : held[size_t(i)])
            {
                if (bonds[size_t(e)].a == i && bonds[size_t(e)].strength > 0)
                {
                    edges.push_back(e);
                }
            }
        }
    }
    // The stiffness of every bond, once.
    void stiffen()
    {
        using solver::kBlock, solver::kWide;
        auto out = std::make_shared<std::vector<float>>(bonds.size() * 4 * kBlock, 0.f);
        for (size_t e = 0; e < bonds.size(); e++)
        {
            const Bond &b = bonds[e];
            float *block = &(*out)[e * 4 * kBlock];
            auto spring = [&](Vec3 da, Vec3 ta, Vec3 db, Vec3 tb, float stiff) {
                const float v[2][6] = {{da.x, da.y, da.z, ta.x, ta.y, ta.z}, {db.x, db.y, db.z, tb.x, tb.y, tb.z}};
                for (int i = 0; i < 2; i++)
                {
                    for (int j = 0; j < 2; j++)
                    {
                        for (int c = 0; c < 6; c++)
                        {
                            for (int l = 0; l < 6; l++)
                            {
                                block[(i * 2 + j) * kBlock + c * kWide + l] += stiff * v[i][l] * v[j][c];
                            }
                        }
                    }
                }
            };
            const std::pair<Vec3, float> pulls[] = {{b.normal, b.kn}, {b.along, b.kt}, {b.across, b.kt}};
            for (auto [d, k] : pulls)
            {
                spring(-d, -b.ra.cross(d), d, b.rb.cross(d), k);
            }
            const std::pair<Vec3, float> turns[] = {{b.normal, b.twist}, {b.along, b.bendAlong}, {b.across, b.bendAcross}};
            for (auto [d, k] : turns)
            {
                spring({}, -d, {}, d, k);
            }
        }
        stiff = std::move(out);
    }
    // The system of those chunks and the bonds left between them.
    void assemble(const std::vector<int> &nodes, solver::System &m, bool props = false)
    {
        using solver::kBlock, solver::kWide;
        const int n = int(nodes.size());
        m.resize(n);
        for (int k = 0; k < n; k++)
        {
            local[size_t(nodes[size_t(k)])] = k;
        }
        for (int k = 0; k < n; k++)
        {
            const int i = nodes[size_t(k)];
            float *own = &m.diagonal[size_t(k) * kBlock];
            for (int e : held[size_t(i)])
            {
                const Bond &b = bonds[size_t(e)];
                if (b.strength <= 0 || !(props || carries(b)))
                {
                    continue;
                }
                const bool first = b.a == i;
                const float *four = stiff->data() + size_t(e) * 4 * kBlock;
                const float *self = four + (first ? 0 : 3 * kBlock);
                for (int c = 0; c < kBlock; c++)
                {
                    own[c] += self[c];
                }
                if (const int o = first ? b.b : b.a; o >= 0)
                {
                    m.col.push_back(local[size_t(o)]);
                    m.block.push_back(four + (first ? 1 : 2) * kBlock);
                }
            }
            m.row.push_back(int(m.col.size()));
            for (int d = 0; d < 6; d++)
            {
                own[d * kWide + d] += 1e-5f; // only so that it can be solved: any more would hold light roofs up
            }
            // Gauss-Jordan, for the preconditioner; the block is positive definite.
            double a[6][6], out[6][6] = {};
            for (int s = 0; s < 6; s++)
            {
                for (int t = 0; t < 6; t++)
                {
                    a[s][t] = double(own[t * kWide + s]);
                }
                out[s][s] = 1;
            }
            for (int s = 0; s < 6; s++)
            {
                const double d = 1 / a[s][s];
                for (int t = 0; t < 6; t++)
                {
                    a[s][t] *= d;
                    out[s][t] *= d;
                }
                for (int o = 0; o < 6; o++)
                {
                    const double f = o == s ? 0 : a[o][s];
                    for (int t = 0; t < 6 && f != 0; t++)
                    {
                        a[o][t] -= f * a[s][t];
                        out[o][t] -= f * out[s][t];
                    }
                }
            }
            float *inverse = &m.inverse[size_t(k) * kBlock];
            std::fill_n(inverse, kBlock, 0.f);
            for (int s = 0; s < 6; s++)
            {
                for (int t = 0; t < 6; t++)
                {
                    inverse[t * kWide + s] = float(out[s][t]);
                }
            }
        }
    }
    void scatter(const std::vector<int> &nodes, const solver::System &m)
    {
        for (size_t k = 0; k < nodes.size(); k++)
        {
            std::copy_n(&m.x[k * solver::kWide], 6, &x[size_t(nodes[k]) * 6]);
        }
    }
    struct Stress
    {
        Vec3 force, moment; // of the second chunk on the first, at the bond
    };
    Stress stress(const Bond &b, const std::vector<float> &v) const
    {
        auto get = [&](int i, int o) {
            const float *d = &v[size_t(i) * 6 + size_t(o)];
            return Vec3{d[0], d[1], d[2]};
        };
        const Vec3 ua = get(b.a, 0), ta = get(b.a, 3);
        const Vec3 ub = b.b < 0 ? Vec3{} : get(b.b, 0), tb = b.b < 0 ? Vec3{} : get(b.b, 3);
        const Vec3 d = ub + tb.cross(b.rb) - ua - ta.cross(b.ra), t = tb - ta;
        return {b.normal * (b.kn * d.dot(b.normal)) + b.along * (b.kt * d.dot(b.along)) +
                    b.across * (b.kt * d.dot(b.across)),
                b.normal * (b.twist * t.dot(b.normal)) + b.along * (b.bendAlong * t.dot(b.along)) +
                    b.across * (b.bendAcross * t.dot(b.across))};
    }
    // Returns true once the solution is good enough to judge the bonds by.
    bool solve(Site &s, int iterations)
    {
        solver::System &m = s.system;
        if (s.restart)
        {
            s.restart = false;
            s.solved = false;
            prepare(s);
            for (size_t k = 0; k < s.standing.size(); k++)
            {
                const size_t i = size_t(s.standing[k]);
                std::copy_n(&x[i * 6], 6, &m.x[k * solver::kWide]);
                m.r[k * solver::kWide + 1] = -(chunks[i].mass + extra[i]);
                // Against its own weight: beside so much concrete, a roof of
                // glass could be left hanging from nothing and never be noticed.
                m.weight[k] = 1 / std::max(.02f, chunks[i].mass);
            }
            for (int c : s.members)
            {
                if (const int on = bearer[size_t(c)]; on >= 0 && state[size_t(c)] == Standing && state[size_t(on)] == Standing)
                {
                    m.r[size_t(local[size_t(on)]) * solver::kWide + 1] -= chunks[size_t(c)].mass;
                }
            }
            solver::start(m, false);
        }
        if (!s.solved && !s.standing.empty())
        {
            s.solved = solver::advance(m, iterations, kExact);
            scatter(s.standing, m);
        }
        return s.solved || s.standing.empty();
    }
    // How close each standing bond is to its limit.
    void measure(Site &site)
    {
        site.load = 0;
        for (int e : site.seams)
        {
            Bond &b = bonds[size_t(e)];
            b.load = 0;
            if (b.strength <= 0 || state[size_t(b.a)] != Standing)
            {
                continue;
            }
            b.load = burden(b, x);
            site.load = std::max(site.load, b.load);
        }
        // What the springs would let go this far hangs from a hinge or from
        // nothing: no arithmetic holds it up. It parts where it starts to give.
        auto gone = [&](int c) {
            const float *u = &x[size_t(c) * 6];
            return c < 0 ? 0.f : std::hypot(u[0], u[1], u[2]);
        };
        float far = 0;
        for (int c : site.standing)
        {
            far = std::max(far, gone(c));
        }
        site.far = far;
        if (far < kAdrift * 2)
        {
            return;
        }
        for (int e : site.seams)
        {
            Bond &b = bonds[size_t(e)];
            if (b.strength > 0 && state[size_t(b.a)] == Standing && (gone(b.a) > kAdrift) != (gone(b.b) > kAdrift))
            {
                b.load = kLoose;
                site.load = std::max(site.load, kLoose);
            }
        }
    }
    float burden(const Bond &b, const std::vector<float> &v) const
    {
            const Stress s = stress(b, v);
            const float area = b.area();
            const float pull = s.force.dot(b.normal) / area;
            const float bend = 6 * std::abs(s.moment.dot(b.along)) / (area * b.depth) +
                               6 * std::abs(s.moment.dot(b.across)) / (area * b.length);
            const float slide = std::hypot(s.force.dot(b.along), s.force.dot(b.across)) / area;
            return std::max({(pull + bend) / b.tension, (bend - pull) / b.compression,
                             // Pressed together, two faces also hold by friction.
                             slide / (b.shear + .6f * std::max(0.f, -pull))}) /
                   b.strength;
    }
    // The same for a part in motion: the forces of its contacts against its
    // own inertia. Falling freely nothing bends; landing on an edge does.
    void flex(Body &body)
    {
        body.nextFlex = .1f;
        const btMatrix3x3 back = body.rigid->getWorldTransform().getBasis().transpose();
        Vec3 force, torque;
        float hardest = 0;
        for (const auto &[c, j] : body.blows)
        {
            const Vec3 f = vector(back * vector(j)) * (kBlowShare / kGravity);
            force += f;
            torque += (chunks[size_t(c)].centre - body.com).cross(f);
            hardest = std::max(hardest, f.length());
        }
        if (hardest < body.mass * .15f)
        {
            return;
        }
        const btVector3 inverseInertia = body.rigid->getInvInertiaDiagLocal();
        const Vec3 turn{torque.x * float(inverseInertia.x()), torque.y * float(inverseInertia.y()),
                        torque.z * float(inverseInertia.z())};
        const auto &nodes = body.chunks;
        std::vector<int> edges;
        gather(nodes, edges);
        assemble(nodes, scratch, true);
        for (size_t k = 0; k < nodes.size(); k++)
        {
            const int i = nodes[k];
            const Vec3 arm = chunks[size_t(i)].centre - body.com;
            Vec3 f = (force / body.mass + turn.cross(arm)) * -chunks[size_t(i)].mass;
            for (const auto &[c, j] : body.blows)
            {
                f += c == i ? vector(back * vector(j)) * (kBlowShare / kGravity) : Vec3{};
            }
            float *load = &scratch.r[k * solver::kWide];
            load[0] = f.x, load[1] = f.y, load[2] = f.z;
        }
        solver::start(scratch, true);
        solver::advance(scratch, 90, .03f);
        scatter(nodes, scratch);
        // The larger, the less it holds together when it lands.
        const float jolt = kJolt * std::clamp(float(nodes.size()) / 90, 1.f, 5.f);
        std::vector<std::pair<float, int>> worst;
        for (int e : edges)
        {
            if (const float load = burden(bonds[size_t(e)], x) * jolt; load > 1)
            {
                worst.push_back({load, e});
            }
        }
        std::sort(worst.rbegin(), worst.rend());
        for (int e : edges)
        {
            bonds[size_t(e)].load = burden(bonds[size_t(e)], x) * jolt;
        }
        // One clean break at a time, the worst: it leaves large parts.
        int breaks = 1 + int(nodes.size()) / 160;
        for (size_t k = 0; k < std::min<size_t>(worst.size(), 24) && breaks > 0; k++)
        {
            breaks -= bonds[size_t(worst[k].second)].strength > 0 && fold(worst[k].second, edges);
        }
        if (!worst.empty())
        {
            body.nextFlex = .05f;
        }
    }
    // Breaks a moving part at that bond: a floor or a wall in two along the
    // line that carries most, or one off the other where they join. No piece
    // is left smaller than a good panel.
    bool fold(int worst, const std::vector<int> &edges)
    {
        const Bond &b = bonds[size_t(worst)];
        if (b.b < 0)
        {
            return false;
        }
        const int one = sheet[size_t(chunks[size_t(b.a)].slab)], other = sheet[size_t(chunks[size_t(b.b)].slab)];
        std::vector<int> cut;
        if (one != other)
        {
            for (int e : edges)
            {
                const Bond &o = bonds[size_t(e)];
                const int s = sheet[size_t(chunks[size_t(o.a)].slab)], t = sheet[size_t(chunks[size_t(o.b)].slab)];
                if (((s == one && t == other) || (s == other && t == one)) && o.load > .35f)
                {
                    cut.push_back(e);
                }
            }
        }
        else
        {
            const Slab &slab = plan.slabs[size_t(chunks[size_t(b.a)].slab)];
            const int least = level(b.a) ? 16 : slab.stuff == Stuff::Plaster ? 6 : 9;
            float best = .3f;
            for (int k = 0; k < 6; k++)
            {
                const float turn = float(k) * kPi / 6;
                const Vec3 across = slab.u * std::cos(turn) + slab.v * std::sin(turn);
                std::vector<int> line;
                std::unordered_map<int, bool> sides;
                float load = 0, area = 0;
                for (int e : edges)
                {
                    const Bond &o = bonds[size_t(e)];
                    if (sheet[size_t(chunks[size_t(o.a)].slab)] != one || sheet[size_t(chunks[size_t(o.b)].slab)] != one)
                    {
                        continue;
                    }
                    const bool sa = (chunks[size_t(o.a)].centre - b.centre).dot(across) > 0;
                    const bool sb = (chunks[size_t(o.b)].centre - b.centre).dot(across) > 0;
                    sides[o.a] = sa;
                    sides[o.b] = sb;
                    if (sa != sb)
                    {
                        line.push_back(e);
                        load += std::min(3.f, o.load) * o.area();
                        area += o.area();
                    }
                }
                const auto far = std::count_if(sides.begin(), sides.end(), [](const auto &s) { return s.second; });
                if (std::min(long(far), long(sides.size()) - long(far)) >= least && area > 0 && load / area > best)
                {
                    best = load / area;
                    cut = line;
                }
            }
        }
        for (int e : cut)
        {
            tear(e, 1);
        }
        return !cut.empty();
    }
    // Overloaded bonds lose strength in proportion to the excess: the worst
    // give way now, the others within a second or two.
    bool peak(int i) const
    {
        const Bond &b = bonds[size_t(i)];
        for (int c : {b.a, b.b})
        {
            if (c < 0)
            {
                continue;
            }
            float left = 0, whole = 0;
            for (int e : held[size_t(c)])
            {
                const Bond &o = bonds[size_t(e)];
                whole += o.area();
                left += o.strength > 0 ? o.area() : 0.f;
                if (o.strength > 0 && o.load * .8f > b.load)
                {
                    return false;
                }
            }
            // Nor are chunks picked out one by one from the edge of a crack.
            if (left < whole * .42f && b.load < 3)
            {
                return false;
            }
        }
        return true;
    }
    void strain(Site &site, float limit)
    {
        measure(site);
        std::vector<std::pair<float, int>> worst;
        for (int i : site.seams)
        {
            if (bonds[size_t(i)].load > limit)
            {
                worst.push_back({bonds[size_t(i)].load, i});
            }
        }
        if (worst.empty())
        {
            return;
        }
        std::sort(worst.rbegin(), worst.rend());
        for (auto [over, i] : worst)
        {
            // A crack opens where the load peaks and runs on from its ends,
            // instead of everything around coming apart: large parts remain.
            Bond &b = bonds[size_t(i)];
            // Bars of steel give it nowhere to run: each joint is on its own, and
            // one that goes takes the next with it.
            const bool alone = over >= kLoose || (b.b >= 0 && stuff(b.a) == Stuff::Steel && stuff(b.b) == Stuff::Steel);
            b.strength -= alone || peak(i) ? .14f + (alone ? 1.f : .5f) * (over - 1) : .006f;
            if (b.strength <= .12f)
            {
                tear(i, 1);
            }
            else if (random.unit() < .12f)
            {
                tell(Happening::Groan, b.a, b.centre, b.normal, b.area());
            }
        }
        site.restart = true;
    }

    // ------------------------------------------------------------ breaking --
    bool level(int c) const // part of a floor
    {
        const Slab &s = plan.slabs[size_t(chunks[size_t(c)].slab)];
        return std::abs(s.u.cross(s.v).y) > .7f && s.width > 3 && s.height > 3;
    }
    void tear(int i, float bars)
    {
        Bond &b = bonds[size_t(i)];
        if (b.strength <= 0)
        {
            return;
        }
        b.strength = 0;
        b.load = 0;
        siteOf(b.a).dirty = true;
        const Stuff sa = stuff(b.a), sb = b.b < 0 ? sa : stuff(b.b);
        // The steel of a floor runs across the crack: the floor folds along it
        // and hangs, a ramp to whoever comes next.
        const bool hinge = b.b >= 0 && sheet[size_t(chunks[size_t(b.a)].slab)] == sheet[size_t(chunks[size_t(b.b)].slab)] && level(b.a) && bars > .9f;
        const float chance = hinge ? (of(sa).bars > 0 ? 1.f : 0.f) : std::min(of(sa).bars, of(sb).bars) * bars;
        if (chance > 0 && carries(b) && random.unit() < chance && links.size() < size_t(kMaxLinks))
        {
            const float tough = std::min(of(sa).tension, of(sb).tension) / of(Stuff::Concrete).tension;
            links.push_back({b.a, b.b, i, b.centre, b.along, b.length,
                             kLinkForce * b.length * std::sqrt(b.depth) * tough * random.range(.5f, 1.4f), 0,
                             hinge ? random.range(50.f, 160.f) : random.range(4.f, 20.f), nullptr});
        }
        tell(Happening::Tear, b.a, where(b.a, b.centre), b.normal, b.area());
    }
    void crumble(int i, Vec3 direction)
    {
        if (state[size_t(i)] == Gone)
        {
            return;
        }
        const Vec3 at = where(i, chunks[size_t(i)].centre);
        for (int e : held[size_t(i)])
        {
            if (bonds[size_t(e)].strength > 0)
            {
                bonds[size_t(e)].strength = 0;
            }
        }
        spill(at, chunks[size_t(i)].volume, i);
        remove(i);
        tell(Happening::Crumble, i, at, direction, chunks[size_t(i)].volume);
        siteOf(i).dirty = true;
    }
    // ------------------------------------------------------------- rubble --
    // What a chunk becomes: a layer on the part underneath, or a mound.
    void spill(Vec3 at, float volume, int from)
    {
        if (stuff(from) == Stuff::Glass || stuff(from) == Stuff::Steel)
        {
            return;
        }
        struct Below : btCollisionWorld::ClosestRayResultCallback
        {
            using ClosestRayResultCallback::ClosestRayResultCallback;
            const Impl *own = nullptr;
            int skip = -1, chunk = -1;
            btScalar addSingleResult(btCollisionWorld::LocalRayResult &r, bool space) override
            {
                const int c = chunkOf(r.m_collisionObject, r.m_localShapeInfo ? r.m_localShapeInfo->m_triangleIndex : -1);
                if (c == skip && c >= 0)
                {
                    return m_closestHitFraction;
                }
                chunk = c;
                return ClosestRayResultCallback::addSingleResult(r, space);
            }
        } below(vector(at), vector(Vec3{at.x, plan.ground - .5f, at.z}));
        below.skip = from;
        below.m_collisionFilterMask = btBroadphaseProxy::StaticFilter | kDebris;
        world.rayTest(below.m_rayFromWorld, below.m_rayToWorld, below);
        if (below.hasHit() && below.chunk >= 0 && below.chunk < int(chunks.size()))
        {
            const float more = std::min(.7f, volume * .22f);
            float &under = coat[size_t(below.chunk)];
            under = std::min(1.f, under + more);
            for (int e : held[size_t(below.chunk)])
            {
                const Bond &b = bonds[size_t(e)];
                if (const int o = b.a == below.chunk ? b.b : b.a; b.strength > 0 && o >= 0)
                {
                    coat[size_t(o)] = std::min(1.f, coat[size_t(o)] + more * .6f);
                    siteOf(o).stamp++;
                }
            }
            return;
        }
        if (below.hasHit() && below.m_hitPointWorld.y() > plan.ground + .6f)
        {
            return; // on something that is not part of any building
        }
        if (!founded(at, 0))
        {
            return;
        }
        constexpr float spread = 1.7f;
        const float x = (at.x - mound.x) / mound.cell, z = (at.z - mound.z) / mound.cell;
        const int reach = int(spread * 3 / mound.cell) + 1;
        for (int j = std::max(1, int(z) - reach); j <= std::min(mound.rows - 2, int(z) + reach); j++)
        {
            for (int i = std::max(1, int(x) - reach); i <= std::min(mound.columns - 2, int(x) + reach); i++)
            {
                const float dx = (float(i) - x) * mound.cell, dz = (float(j) - z) * mound.cell;
                if (bare[size_t(j * mound.columns + i)])
                {
                    continue;
                }
                float &h = piled[size_t(j * mound.columns + i)];
                const float more = volume * .5f / (2 * kPi * spread * spread) * std::exp(-(dx * dx + dz * dz) / (2 * spread * spread));
                h += more * std::max(0.f, 1 - h / 2.6f);
                stir(i, j);
            }
        }
    }
    // The squares around a height that is about to change.
    void stir(int i, int j)
    {
        for (int dj : {-1, 0})
        {
            for (int di : {-1, 0})
            {
                const int a = std::max(0, i + di) / Mound::tile, b = std::max(0, j + dj) / Mound::tile;
                rising[size_t(b * mound.across + a)] = true;
            }
        }
    }
    void raise(float dt)
    {
        for (size_t t = 0; t < rising.size(); t++)
        {
            if (!rising[t])
            {
                continue;
            }
            bool more = false;
            const int i0 = int(t) % mound.across * Mound::tile, j0 = int(t) / mound.across * Mound::tile;
            for (int j = j0; j < std::min(mound.rows, j0 + Mound::tile); j++)
            {
                for (int i = i0; i < std::min(mound.columns, i0 + Mound::tile); i++)
                {
                    float &h = mound.heights[size_t(j * mound.columns + i)];
                    if (h < kMoundMin)
                    {
                        continue;
                    }
                    const float left = piled[size_t(j * mound.columns + i)] - kMoundSunk - h;
                    more |= std::abs(left) > .004f;
                    h += left * std::min(1.f, dt * 3);
                }
            }
            rising[t] = more;
            mound.tiles[t]++;
            mound.version++;
        }
    }
    void level()
    {
        piled.assign(size_t(mound.columns * mound.rows), 0.f);
        mound.heights.assign(piled.size(), -kMoundSunk);
        bare.assign(piled.size(), false);
        for (size_t i = 0; !plan.grounds.empty() && i < piled.size(); i++)
        {
            const Vec3 at{mound.x + float(int(i) % mound.columns) * mound.cell, 0,
                          mound.z + float(int(i) / mound.columns) * mound.cell};
            // The hills end before the edge does.
            bare[i] = !founded(at, mound.cell * 1.1f);
            if (!founded(at, 0))
            {
                mound.heights[i] = kAbyss;
            }
        }
        mound.version++;
        mound.across = (mound.columns + Mound::tile - 1) / Mound::tile;
        const size_t squares = size_t(mound.across * ((mound.rows + Mound::tile - 1) / Mound::tile));
        mound.tiles.resize(squares);
        for (auto &t : mound.tiles)
        {
            t++;
        }
        rising.assign(squares, false);
        coat.assign(chunks.size(), 0.f);
    }
    // The height of the solid top there, or that of the ground.
    float foundation(Vec3 at) const
    {
        for (const auto &r : plan.raised)
        {
            if (at.x >= r[0] && at.x <= r[1] && at.z >= r[2] && at.z <= r[3])
            {
                return r[4];
            }
        }
        return plan.ground;
    }
    // What reaches the height of the ground only stands where there is some: a bridge, by its ends.
    bool bears(const btVector3 &lo, const btVector3 &hi) const
    {
        constexpr float near = .1f;
        return plan.grounds.empty() || std::any_of(plan.grounds.begin(), plan.grounds.end(), [&](const auto &g) {
                   return hi.x() > g[0] - near && lo.x() < g[1] + near && hi.z() > g[2] - near && lo.z() < g[3] + near;
               });
    }
    // Whether there is ground below, and for `margin` around.
    bool founded(Vec3 at, float margin) const
    {
        auto on = [&](float x, float z) {
            return plan.grounds.empty() || std::any_of(plan.grounds.begin(), plan.grounds.end(), [&](const auto &g) {
                       return x >= g[0] && x <= g[1] && z >= g[2] && z <= g[3];
                   });
        };
        return on(at.x, at.z) && (margin <= 0 || (on(at.x - margin, at.z) && on(at.x + margin, at.z) &&
                                                  on(at.x, at.z - margin) && on(at.x, at.z + margin)));
    }
    // The slabs that make up one floor or one wall between them, whatever
    // openings it has.
    void group()
    {
        const auto &slabs = plan.slabs;
        sheet.resize(slabs.size());
        for (size_t i = 0; i < slabs.size(); i++)
        {
            sheet[i] = int(i);
            const Vec3 n = slabs[i].u.cross(slabs[i].v);
            for (size_t j = 0; j < i && slabs[i].stuff != Stuff::Glass && !slabs[i].loose; j++)
            {
                const Vec3 m = slabs[j].u.cross(slabs[j].v);
                // Storeys are their own walls.
                const bool apart = std::abs(n.y) < .5f && std::abs(slabs[i].corner.y - slabs[j].corner.y) > 6;
                if (slabs[j].site == slabs[i].site && slabs[j].stuff == slabs[i].stuff && !slabs[j].loose && n.dot(m) > .99f && !apart &&
                    std::abs(slabs[i].depth - slabs[j].depth) < .01f && std::abs((slabs[i].corner - slabs[j].corner).dot(n)) < .05f)
                {
                    sheet[i] = sheet[j];
                    break;
                }
            }
        }
    }
    std::vector<int> sheet; // of each slab
    void lay()
    {
        Vec3 low{1e9f, 0, 1e9f}, high = -low;
        for (const Chunk &c : chunks)
        {
            low = {std::min(low.x, c.centre.x), 0, std::min(low.z, c.centre.z)};
            high = {std::max(high.x, c.centre.x), 0, std::max(high.z, c.centre.z)};
        }
        constexpr float margin = 16;
        mound.cell = .8f;
        mound.x = low.x - margin;
        mound.z = low.z - margin;
        mound.columns = int((high.x - low.x + 2 * margin) / mound.cell) + 1;
        mound.rows = int((high.z - low.z + 2 * margin) / mound.cell) + 1;
        level();
        const float deepest = plan.grounds.empty() ? kMoundMin : kAbyss;
        hill = std::make_unique<btHeightfieldTerrainShape>(mound.columns, mound.rows, mound.heights.data(), btScalar(1),
                                                           btScalar(deepest), btScalar(kMoundMax), 1, PHY_FLOAT, false);
        hill->setLocalScaling({mound.cell, 1, mound.cell});
        hill->setMargin(.01f);
        ground.setCollisionShape(hill.get());
        ground.setWorldTransform(btTransform(
            btQuaternion::getIdentity(), {mound.x + float(mound.columns - 1) * mound.cell * .5f, plan.ground + (deepest + kMoundMax) * .5f,
                                          mound.z + float(mound.rows - 1) * mound.cell * .5f}));
        ground.setUserIndex(-1);
        world.addCollisionObject(&ground, kMound, btBroadphaseProxy::CharacterFilter | btBroadphaseProxy::DefaultFilter);
    }
    Mound mound;
    float crest = 0; // the highest of the heights, at this version
    uint32_t peakVersion = uint32_t(-1);
    std::vector<float> piled, coat; // heights to reach; rubble on each chunk
    std::unique_ptr<btHeightfieldTerrainShape> hill;
    btCollisionObject ground;
    std::vector<bool> rising; // squares of the mound
    std::vector<bool> bare;   // heights where nothing piles up

    void remove(int i)
    {
        if (state[size_t(i)] == Standing)
        {
            world.removeCollisionObject(statics[size_t(i)].get());
        }
        // From a body, it goes when the topology settles.
        changed++;
        siteOf(i).stamp++;
        gone.push_back({i, state[size_t(i)]});
        state[size_t(i)] = Gone;
    }
    std::vector<std::pair<int, int>> gone; // chunk, and the body it was in

    btTransform transform(int s, float alpha = 1) const
    {
        const Body &b = *bodies[size_t(s)];
        const btTransform &now = b.rigid->getWorldTransform();
        if (alpha >= 1)
        {
            return now;
        }
        return btTransform(b.old.getRotation().slerp(b.shown.getRotation(), alpha), b.old.getOrigin().lerp(b.shown.getOrigin(), alpha));
    }
    // Where a point of a chunk, given as built, is now.
    Vec3 where(int chunk, Vec3 built) const
    {
        const int s = state[size_t(chunk)];
        return s < 0 ? built : vector(transform(s) * vector(built - bodies[size_t(s)]->com));
    }

    void freeze(Body &b)
    {
        b.frozen = true;
        b.rigid->setLinearVelocity({0, 0, 0});
        b.rigid->setAngularVelocity({0, 0, 0});
        b.rigid->setMassProps(0, {0, 0, 0});
        b.rigid->forceActivationState(ISLAND_SLEEPING);
        b.blows.clear();
    }
    void wake(Body &b)
    {
        if (b.frozen)
        {
            btVector3 inertia;
            b.shape->calculateLocalInertia(b.mass, inertia);
            b.rigid->setMassProps(b.mass, inertia);
            b.rigid->updateInertiaTensor();
            b.rigid->setGravity({0, -kGravity, 0});
            b.rigid->forceActivationState(ACTIVE_TAG);
            b.frozen = false;
            b.still = 0;
            b.rest = 0;
        }
        b.rigid->activate(true);
    }

    void drop(Link &l)
    {
        if (l.joint)
        {
            world.removeConstraint(l.joint);
            delete l.joint;
            l.joint = nullptr;
        }
    }
    void connect(Link &l)
    {
        const int sa = state[size_t(l.a)], sb = l.b < 0 ? int(Standing) : state[size_t(l.b)];
        if (sa == sb)
        {
            return; // both still hold together some other way
        }
        if (sa >= 0 && sb >= 0)
        {
            Body &a = *bodies[size_t(sa)], &b = *bodies[size_t(sb)];
            l.joint = new btPoint2PointConstraint(*a.rigid, *b.rigid, vector(l.pivot - a.com), vector(l.pivot - b.com));
        }
        else
        {
            Body &a = *bodies[size_t(std::max(sa, sb))];
            l.joint = new btPoint2PointConstraint(*a.rigid, vector(l.pivot - a.com));
            l.joint->setPivotB(vector(l.pivot));
        }
        l.joint->m_setting.m_tau = .25f;
        l.joint->m_setting.m_damping = 1;
        world.addConstraint(l.joint);
        for (int s : {sa, sb})
        {
            if (s >= 0)
            {
                wake(*bodies[size_t(s)]);
            }
        }
    }

    // Finds what still holds together, and gives each loose part a body.
    void settleTopology()
    {
        std::vector<int> touched;
        for (size_t s = 0; s < sites.size(); s++)
        {
            if (sites[s].dirty)
            {
                touched.push_back(int(s));
            }
        }
        if (touched.empty())
        {
            return;
        }
        part.resize(chunks.size());
        for (int t : touched)
        {
            sites[size_t(t)].restart = true;
            for (int i : sites[size_t(t)].members)
            {
                part[size_t(i)] = -1;
            }
        }
        std::vector<bool> grounded;
        std::vector<std::vector<int>> parts;
        std::vector<int> open;
        std::vector<int> order;
        for (int t : touched)
        {
            order.insert(order.end(), sites[size_t(t)].members.begin(), sites[size_t(t)].members.end());
        }
        for (int i : order)
        {
            if (part[size_t(i)] >= 0 || state[size_t(i)] == Gone)
            {
                continue;
            }
            const int id = int(parts.size());
            parts.emplace_back();
            grounded.push_back(false);
            open.assign(1, i);
            part[size_t(i)] = id;
            while (!open.empty())
            {
                const int c = open.back();
                open.pop_back();
                parts.back().push_back(c);
                for (int e : held[size_t(c)])
                {
                    const Bond &b = bonds[size_t(e)];
                    if (b.strength <= 0)
                    {
                        continue;
                    }
                    if (b.b < 0)
                    {
                        grounded.back() = true;
                        continue;
                    }
                    const int o = b.a == c ? b.b : b.a;
                    if (part[size_t(o)] < 0)
                    {
                        part[size_t(o)] = id;
                        open.push_back(o);
                    }
                }
            }
        }
        // Bodies whose chunks are all still there, in one part, stay.
        std::vector<int> pieces(bodies.size(), 0);
        std::vector<bool> keep(bodies.size(), false);
        for (const auto &list : parts)
        {
            if (const int s = state[size_t(list.front())]; s >= 0)
            {
                pieces[size_t(s)]++;
                keep[size_t(s)] = list.size() == bodies[size_t(s)]->chunks.size();
            }
        }
        std::vector<std::unique_ptr<Body>> old;
        std::vector<int> replaced(bodies.size(), -1);
        for (size_t s = 0; s < bodies.size(); s++)
        {
            if (bodies[s] && !keep[s] && sites[size_t(bodies[s]->site)].dirty)
            {
                replaced[s] = int(old.size());
                old.push_back(std::move(bodies[s]));
            }
        }
        // Joints of the bodies that go have to go first.
        auto touches = [&](int chunk) {
            const int s = chunk < 0 ? int(Standing) : state[size_t(chunk)];
            // What stood and falls now no longer anchors anything to the world.
            return s >= 0 ? !bodies[size_t(s)] : chunk >= 0 && s == Standing && !grounded[size_t(part[size_t(chunk)])];
        };
        for (auto &l : links)
        {
            if (!siteOf(l.a).dirty)
            {
                continue;
            }
            const bool lost = state[size_t(l.a)] == Gone || (l.b >= 0 && state[size_t(l.b)] == Gone);
            if (lost || touches(l.a) || touches(l.b))
            {
                drop(l);
            }
        }
        for (auto &b : old)
        {
            world.removeRigidBody(b->rigid.get());
        }
        // Chosen before the first is launched: it may take the slot of the
        // body that the others come from.
        std::vector<std::pair<size_t, int>> loose;
        for (size_t k = 0; k < parts.size(); k++)
        {
            const int s = state[size_t(parts[k].front())];
            if (s == Standing ? !grounded[k] : !bodies[size_t(s)])
            {
                loose.push_back({k, s});
            }
        }
        // Bullet does not wake what loses its support: whatever touches a
        // chunk that is gone or on its way. Not the whole pile, or it would
        // never come to rest while anything in it crumbles.
        std::vector<std::pair<Vec3, float>> stirred;
        auto stir = [&](int c, int s) {
            const Body *b = s < 0 ? nullptr : bodies[size_t(s)] ? bodies[size_t(s)].get() : replaced[size_t(s)] >= 0 ? old[size_t(replaced[size_t(s)])].get() : nullptr;
            const Chunk &chunk = chunks[size_t(c)];
            const Vec3 at = b ? vector(b->rigid->getWorldTransform() * vector(chunk.centre - b->com)) : chunk.centre;
            stirred.push_back({at, chunk.reach + .4f});
        };
        for (auto [c, s] : gone)
        {
            if (size_t(std::max(s, 0)) < bodies.size())
            {
                stir(c, s);
            }
        }
        for (auto [k, s] : loose)
        {
            for (int c : parts[k])
            {
                stir(c, s);
            }
        }
        for (auto &b : bodies)
        {
            if (!b || stirred.empty())
            {
                continue;
            }
            btVector3 low, high;
            b->rigid->getAabb(low, high);
            if (std::any_of(stirred.begin(), stirred.end(), [&](const auto &p) {
                    const auto &[at, r] = p;
                    return at.x > low.x() - r && at.x < high.x() + r && at.y > low.y() - r && at.y < high.y() + r && at.z > low.z() - r && at.z < high.z() + r;
                }))
            {
                wake(*b);
            }
        }
        for (auto [k, s] : loose)
        {
            launch(parts[k], s >= 0 ? old[size_t(replaced[size_t(s)])].get() : nullptr);
        }
        gone.clear();
        for (int t : touched)
        {
            sites[size_t(t)].dirty = false;
        }
        std::erase_if(links, [&](const Link &l) {
            return state[size_t(l.a)] == Gone || (l.b >= 0 && state[size_t(l.b)] == Gone);
        });
        for (auto &b : bodies)
        {
            if (b)
            {
                b->links = 0;
            }
        }
        for (auto &l : links)
        {
            if (!l.joint)
            {
                connect(l);
            }
            if (l.joint)
            {
                for (int c : {l.a, l.b})
                {
                    if (c >= 0 && state[size_t(c)] >= 0)
                    {
                        bodies[size_t(state[size_t(c)])]->links++;
                    }
                }
            }
        }
    }

    std::vector<int> part; // of each chunk, while the topology settles

    // A part on its own: from the building, or from a body that broke.
    struct Word // from the server
    {
        size_t slot;
        uint32_t serial;
        btTransform at;
    };
    void launch(const std::vector<int> &part, const Body *from, const Word *told = nullptr)
    {
        auto body = std::make_unique<Body>();
        body->chunks = part;
        body->site = home[size_t(part.front())];
        body->serial = ++serial;
        float mass = 0;
        Vec3 com;
        for (int c : part)
        {
            mass += chunks[size_t(c)].mass;
            com += chunks[size_t(c)].centre * chunks[size_t(c)].mass;
        }
        com = com / mass;
        body->com = com;
        body->mass = mass;
        body->shape = std::make_unique<btCompoundShape>(part.size() > 3, int(part.size()));
        float reach = 0;
        for (int c : part)
        {
            body->shape->addChildShape(
                btTransform(btQuaternion::getIdentity(), vector(chunks[size_t(c)].centre - com)), hulls[size_t(c)].get());
            reach = std::max(reach, chunks[size_t(c)].volume);
        }
        btVector3 inertia;
        body->shape->calculateLocalInertia(mass, inertia);
        btTransform at(btQuaternion::getIdentity(), vector(com));
        btVector3 velocity(0, 0, 0), spin(0, 0, 0);
        if (!from && !told)
        {
            Vec3 low;
            for (int c : part)
            {
                low += sag[size_t(c)] / float(part.size());
            }
            at.setOrigin(at.getOrigin() + vector(low));
        }
        if (told)
        {
            at = told->at;
        }
        else if (from)
        {
            const btTransform &t = from->rigid->getWorldTransform();
            at = btTransform(t.getBasis(), t * vector(com - from->com));
            // As it moved before it hit: the crash is what broke it.
            spin = from->rigid->getAngularVelocity();
            velocity = from->rigid->getLinearVelocity() + spin.cross(at.getOrigin() - t.getOrigin());
            body->age = from->age;
            body->cooldown = .05f;
        }
        btRigidBody::btRigidBodyConstructionInfo info(mass, nullptr, body->shape.get(), inertia);
        info.m_startWorldTransform = at;
        info.m_friction = .9f;
        info.m_restitution = .04f;
        info.m_linearDamping = .02f;
        info.m_angularDamping = .06f;
        info.m_linearSleepingThreshold = 1.1f;
        info.m_angularSleepingThreshold = .8f;
        body->rigid = std::make_unique<btRigidBody>(info);
        body->rigid->setLinearVelocity(velocity);
        body->rigid->setAngularVelocity(spin);
        body->rigid->setUserIndex(-1);
        body->rigid->setUserPointer(body.get());
        body->before = body->old = body->shown = at;
        if (from)
        {
            const btTransform own(btQuaternion::getIdentity(), vector(com - from->com));
            body->old = from->old * own;
            body->shown = from->shown * own;
        }
        // Lumps nobody would trip over do not stop a pilot.
        const Slab &slab = plan.slabs[size_t(chunks[size_t(part.front())].slab)];
        const bool small = part.size() <= (slab.stuff == Stuff::Brick || slab.stuff == Stuff::Plaster ? 3 : 2) && !slab.loose && slab.stuff != Stuff::Steel;
        body->fuse = small ? random.range(.9f, 2.6f) : 0;
        // What it was made of leaves first, or it would meet every piece of itself.
        for (int c : part)
        {
            if (state[size_t(c)] == Standing)
            {
                world.removeCollisionObject(statics[size_t(c)].get());
            }
        }
        body->group = small || (part.size() == 1 && reach < .9f) ? kLight : kDebris;
        world.addRigidBody(body->rigid.get(), body->group, btBroadphaseProxy::AllFilter ^ kMound);
        size_t slot = 0;
        while (slot < bodies.size() && bodies[slot])
        {
            slot++;
        }
        if (told)
        {
            slot = told->slot;
            body->serial = told->serial;
            body->from = body->to = at;
            body->fuse = 0;
        }
        bodies.resize(std::max(bodies.size(), slot + 1));
        Vec3 push;
        for (int c : part)
        {
            state[size_t(c)] = int(slot);
            changed++;
            siteOf(c).stamp++;
            if (kick[size_t(c)].lengthSq() > 0)
            {
                push += kick[size_t(c)];
                body->rigid->applyImpulse(vector(kick[size_t(c)]),
                                          at.getBasis() * vector(chunks[size_t(c)].centre - com));
                kick[size_t(c)] = {};
            }
        }
        limit(*body->rigid);
        if (!from && !told)
        {
            tell(Happening::Release, part.front(), vector(at.getOrigin()), push, mass);
        }
        bodies[slot] = std::move(body);
    }
    static void limit(btRigidBody &b)
    {
        const btVector3 v = b.getLinearVelocity(), w = b.getAngularVelocity();
        if (v.length() > 45)
        {
            b.setLinearVelocity(v * (45 / v.length()));
        }
        if (w.length() > 9)
        {
            b.setAngularVelocity(w * (9 / w.length()));
        }
    }

    // ------------------------------------------------------------- impacts --
    // A blow on one chunk of a body runs through its neighbours, weaker with
    // each bond it breaks.
    void shatter(int chunk, float force)
    {
        std::vector<std::pair<int, float>> open{{chunk, force}};
        std::vector<int> seen{chunk};
        for (size_t k = 0; k < open.size() && open.size() < 160; k++)
        {
            auto [c, power] = open[k];
            wear[size_t(c)] = std::min(1.f, wear[size_t(c)] + power * .4f);
            siteOf(c).stamp++;
            for (int e : held[size_t(c)])
            {
                Bond &b = bonds[size_t(e)];
                const int o = b.a == c ? b.b : b.a;
                if (b.strength <= 0 || o < 0 || std::find(seen.begin(), seen.end(), o) != seen.end())
                {
                    continue;
                }
                const float chance = power * random.range(.35f, 1.3f) / b.strength;
                b.strength = std::max(.3f, b.strength - power * .12f);
                if (chance > .95f)
                {
                    tear(e, .3f);
                }
                if (const float left = power * .55f; left > .3f)
                {
                    open.push_back({o, left});
                    seen.push_back(o);
                }
            }
        }
    }
    void scar(int chunk, float force)
    {
        wear[size_t(chunk)] = std::min(1.f, wear[size_t(chunk)] + force * .4f);
        siteOf(chunk).stamp++;
        for (int e : held[size_t(chunk)])
        {
            const Bond &b = bonds[size_t(e)];
            if (const int o = b.a == chunk ? b.b : b.a; b.strength > 0 && o >= 0)
            {
                wear[size_t(o)] = std::min(1.f, wear[size_t(o)] + force * .2f);
                siteOf(o).stamp++;
            }
        }
    }
    static float motion(const btRigidBody &b)
    {
        const btVector3 w = b.getAngularVelocity() * b.getWorldTransform().getBasis(), i = b.getInvInertiaDiagLocal();
        float sum = b.getLinearVelocity().length2() / b.getInvMass();
        for (int k = 0; k < 3; k++)
        {
            sum += i[k] > 0 ? w[k] * w[k] / i[k] : 0;
        }
        return sum * .5f;
    }
    static float height(const btRigidBody &b)
    {
        return kGravity * float(b.getWorldTransform().getOrigin().y()) / float(b.getInvMass());
    }
    // Something heavy sunk into rubble is pushed out of it by the solver, and
    // would leap up. No crash gives it energy that it did not have.
    void sober()
    {
        for (auto &b : bodies)
        {
            if (!b || b->frozen)
            {
                continue;
            }
            // Nor does it throw anything upwards, only aside.
            btVector3 v = b->rigid->getLinearVelocity();
            if (const btScalar most = std::max(btScalar(2.5), b->velocity.y()); v.y() > most)
            {
                v.setY(most);
                b->rigid->setLinearVelocity(v);
            }
            if (b->mass > kHeavy)
            {
                const float now = motion(*b->rigid), may = b->energy - height(*b->rigid);
                if (now > may && now > 0)
                {
                    const float keep = std::sqrt(std::max(0.f, may) / now);
                    b->rigid->setLinearVelocity(b->rigid->getLinearVelocity() * keep);
                    b->rigid->setAngularVelocity(b->rigid->getAngularVelocity() * keep);
                }
            }
        }
    }
    void remember()
    {
        for (auto &b : bodies)
        {
            if (b)
            {
                b->energy = b->mass > kHeavy && !b->frozen ? motion(*b->rigid) + height(*b->rigid) : 0;
                b->velocity = b->rigid->getLinearVelocity();
                b->spin = b->rigid->getAngularVelocity();
            }
        }
    }
    void collide(float dt)
    {
        struct Blow
        {
            float speed = 0, mass = 0;
            Vec3 at, normal;
        };
        std::unordered_map<int, Blow> blows;
        std::unordered_map<int, float> squeeze;
        for (auto &b : bodies)
        {
            if (b)
            {
                for (auto &j : b->blows)
                {
                    j.second *= kBlowFade;
                }
                std::erase_if(b->blows, [](const auto &j) { return j.second.lengthSq() < .01f; });
            }
        }
        std::vector<Body *> stirred;
        auto &dispatcher = *world.getDispatcher();
        for (int m = 0; m < dispatcher.getNumManifolds(); m++)
        {
            const btPersistentManifold &contact = *dispatcher.getManifoldByIndexInternal(m);
            const btCollisionObject *o[2] = {contact.getBody0(), contact.getBody1()};
            Body *body[2] = {};
            for (int i = 0; i < 2; i++)
            {
                const auto *rigid = btRigidBody::upcast(o[i]);
                body[i] = rigid ? static_cast<Body *>(rigid->getUserPointer()) : nullptr;
            }
            if (!body[0] && !body[1])
            {
                continue;
            }
            for (int i = 0; i < 2 && contact.getNumContacts() > 0; i++)
            {
                // Things come to rest from the ground up: nothing does on top of
                // what still moves, and what gives way wakes what it carried.
                const Body *other = body[1 - i];
                if (!body[i] || !other || other->frozen)
                {
                    continue;
                }
                bool under = false;
                for (int c = 0; c < contact.getNumContacts(); c++)
                {
                    under |= contact.getContactPoint(c).m_normalWorldOnB.y() * (i ? -1.f : 1.f) > .3f;
                }
                if (under && other->velocity.length2() + other->spin.length2() > .12f)
                {
                    body[i]->rest = 0;
                    if (body[i]->frozen)
                    {
                        stirred.push_back(body[i]);
                    }
                }
                else if (body[i]->frozen && other->mass > body[i]->mass * .2f && other->velocity.length2() + other->spin.length2() > .8f)
                {
                    stirred.push_back(body[i]);
                }
            }
            for (int c = 0; c < contact.getNumContacts(); c++)
            {
                const btManifoldPoint &pt = contact.getContactPoint(c);
                if (pt.getAppliedImpulse() <= 0)
                {
                    continue;
                }
                btVector3 speed(0, 0, 0);
                int chunk[2];
                for (int i = 0; i < 2; i++)
                {
                    chunk[i] = chunkOf(o[i], i ? pt.m_index1 : pt.m_index0);
                    if (body[i])
                    {
                        const btVector3 arm = pt.getPositionWorldOnB() - body[i]->rigid->getCenterOfMassPosition();
                        speed += (body[i]->velocity + body[i]->spin.cross(arm)) * (i ? -1.f : 1.f);
                    }
                }
                const float closing = -float(speed.dot(pt.m_normalWorldOnB));
                for (int i = 0; i < 2; i++)
                {
                    if (chunk[i] < 0)
                    {
                        continue;
                    }
                    if (body[i] && !body[i]->frozen && body[i]->chunks.size() > 5)
                    {
                        const Vec3 j = vector(pt.m_normalWorldOnB * (pt.getAppliedImpulse() * (i ? -1.f : 1.f)));
                        auto &list = body[i]->blows;
                        const auto old = std::find_if(list.begin(), list.end(),
                                                      [&](const auto &b) { return b.first == chunk[i]; });
                        if (old == list.end())
                        {
                            list.push_back({chunk[i], j});
                        }
                        else
                        {
                            old->second += j;
                        }
                    }
                    // A partition does not hold up the floor that lands on it, whether
                    // it still stands or not.
                    const bool frail = stuff(chunk[i]) != Stuff::Concrete && stuff(chunk[i]) != Stuff::Steel;
                    if (body[i] ? !body[i]->frozen && (frail || body[i]->chunks.size() <= 4) : frail)
                    {
                        squeeze[chunk[i]] += float(pt.getAppliedImpulse()) / dt / kGravity;
                    }
                    if (!body[i])
                    {
                        // What rests on the standing part adds to its load.
                        pressed[size_t(chunk[i])] += float(pt.getAppliedImpulse()) / dt / kGravity *
                                                     std::abs(float(pt.m_normalWorldOnB.y()));
                    }
                    Blow &blow = blows[chunk[i]];
                    if (closing > blow.speed)
                    {
                        blow = {closing, body[1 - i] ? body[1 - i]->mass : 1e6f, vector(pt.getPositionWorldOnB()),
                                vector(pt.m_normalWorldOnB) * (i ? 1.f : -1.f)};
                    }
                }
            }
        }
        for (Body *b : stirred)
        {
            wake(*b);
        }
        // Rubble under a great weight is ground down, and the pile gives.
        std::vector<int> crushed;
        for (const auto &[c, weight] : squeeze)
        {
            // What has held for a while keeps holding: piles come to rest.
            const int s = state[size_t(c)];
            const float age = s >= 0 && (stuff(c) == Stuff::Concrete || stuff(c) == Stuff::Steel) ? bodies[size_t(s)]->age : 0;
            const float most = chunks[size_t(c)].mass * (stuff(c) == Stuff::Steel ? 160.f : level(c) ? 140.f : 60.f) * (1 + age * age * .06f);
            if (s >= 0 && weight > most * .9f)
            {
                bodies[size_t(s)]->rest = 0; // it may still give
            }
            if (weight > most)
            {
                float &w = wear[size_t(c)];
                siteOf(c).stamp++;
                w = std::min(1.f, w + dt * std::min(4.f, weight / most));
                if (w >= 1)
                {
                    crushed.push_back(c);
                }
            }
        }
        std::sort(crushed.begin(), crushed.end());
        for (size_t k = 0; k < std::min<size_t>(crushed.size(), 8); k++)
        {
            crumble(crushed[k], {0, 1, 0});
        }
        // In a fixed order, whatever the addresses were.
        std::vector<std::pair<int, Blow>> order(blows.begin(), blows.end());
        std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (auto &[c, blow] : order)
        {
            const int s = state[size_t(c)];
            if (s == Gone)
            {
                continue;
            }
            const Properties &stuffs = of(stuff(c));
            if (blow.speed < stuffs.brittle)
            {
                continue;
            }
            const float excess = blow.speed / stuffs.brittle - 1;
            // Something light does not break something heavy.
            const float own = chunks[size_t(c)].mass;
            const float force = excess * std::min(1.4f, std::sqrt(blow.mass / (own * 2.5f)));
            if (stuff(c) == Stuff::Glass)
            {
                crumble(c, blow.normal * -blow.speed);
                continue;
            }
            if (s >= 0)
            {
                Body &b = *bodies[size_t(s)];
                if (b.cooldown > 0)
                {
                    continue;
                }
                b.cooldown = .07f;
                tell(Happening::Impact, c, blow.at, blow.normal, std::min(b.mass, blow.mass) * blow.speed);
                if (b.chunks.size() > kPanel)
                {
                    // It cracks all over, and loses a corner at most.
                    scar(c, std::min(1.f, force));
                    if (!level(c) && force > 1.2f && random.unit() < .3f)
                    {
                        crumble(c, blow.normal * -3.f);
                    }
                }
                else if (b.chunks.size() <= 2 && force > .8f && b.fuse > 0)
                {
                    crumble(c, blow.normal * -3.f);
                }
            }
            else if (force > .15f)
            {
                shatter(c, std::min(1.2f, force * .55f));
            }
        }
    }

    int stage = 0; // of the step: 0, not begun; then the substeps, and the analysis
    bool step(float dt)
    {
        if (mirrored)
        {
            glide(dt);
            raise(dt);
            return false;
        }
        const auto start = std::chrono::steady_clock::now();
        if (stage == 0)
        {
            stats.physicsMs = 0;
            stage = begin() ? 1 : parts + 1;
        }
        if (stage <= parts)
        {
            tumble(dt / float(parts));
            if (stage++ == parts)
            {
                finish(dt);
            }
            stats.physicsMs += float(since(start));
            return true;
        }
        stage = 0;
        raise(dt);
        analyse();
        stats.analysisMs = float(since(start));
        for (Site &s : sites)
        {
            if (s.calm < 4)
            {
                bend(s);
                s.stamp++;
            }
            s.calm = s.solved && !s.restart ? s.calm + dt : 0;
        }
        return false;
    }
    int parts = kSubsteps; // of this tick
    bool begin() // whether anything moves
    {
        bool awake = false;
        float fastest = 0;
        for (auto &b : bodies)
        {
            if (b)
            {
                b->before = b->rigid->getWorldTransform();
                awake |= b->rigid->isActive();
                siteOf(b->chunks[0]).stamp += b->rigid->isActive();
                fastest = std::max(fastest, b->mass > kHeavy ? float(b->rigid->getLinearVelocity().length2()) : 0.f);
            }
        }
        // A great heap goes in one step as long as nothing heavy in it falls fast:
        // finding who touches whom is what costs.
        parts = world.getDispatcher()->getNumManifolds() > kCrowd && fastest < 81 ? 1 : kSubsteps;
        if (awake)
        {
            std::fill(pressed.begin(), pressed.end(), 0.f);
        }
        return awake;
    }
    void tumble(float part)
    {
        {
            remember();
            for (auto &l : links)
            {
                if (l.joint)
                {
                    // Metal tires: what does not tear now does so soon.
                    const float left = std::max(.22f, 1 - l.age / l.life);
                    l.joint->setBreakingImpulseThreshold(l.force * left * kGravity * part);
                }
            }
            {
                const profile::Scope watched(profile::Bullet);
                world.stepSimulation(part, 0);
            }
            sober();
            const profile::Scope watched(profile::Collide);
            collide(part);
        }
    }
    void finish(float dt)
    {
        for (auto &l : links)
        {
            const bool moving = l.joint && (l.joint->getRigidBodyA().isActive() || l.joint->getRigidBodyB().isActive());
            l.age += moving ? dt : 0;
            if (l.joint && !l.joint->isEnabled())
            {
                tell(Happening::Tear, l.a, where(l.a, l.pivot), l.along, l.length * .2f);
                drop(l);
                siteOf(l.a).dirty = true;
                l.a = -1;
            }
        }
        std::erase_if(links, [](const Link &l) { return l.a < 0; });
        int flexed = 0;
        for (size_t s = 0; s < bodies.size(); s++)
        {
            if (Body *b = bodies[s].get())
            {
                b->age += dt;
                b->cooldown = std::max(0.f, b->cooldown - dt);
                if (b->frozen)
                {
                    continue;
                }
                // The heavier, the longer it has to be still, and the stiller.
                const bool heavy = b->mass > kHeavy;
                const bool quiet = b->rigid->getLinearVelocity().length2() < (heavy ? .02f : .06f) && b->rigid->getAngularVelocity().length2() < (heavy ? .003f : .09f);
                b->rest = quiet && b->rigid->isActive() ? b->rest + dt : 0.f;
                if (b->rest > (heavy ? 2 : 1.2f) && b->age > 2 && b->fuse <= 0)
                {
                    freeze(*b);
                    continue;
                }
                limit(*b->rigid);
                // A pile that has come to rest stops trembling.
                const bool calm = b->rigid->getLinearVelocity().length2() < 2 && b->still > 1.5f;
                b->still = b->rigid->getLinearVelocity().length2() < 2 ? b->still + dt : 0.f;
                if (b->still > 4 && b->rigid->getLinearVelocity().length2() < .1f)
                {
                    b->rigid->setLinearVelocity(b->rigid->getLinearVelocity() * .5f);
                    b->rigid->setAngularVelocity(b->rigid->getAngularVelocity() * .5f);
                }
                b->rigid->setSleepingThresholds(calm ? 3.f : 1.1f, calm ? 5.f : .8f);
                b->rigid->setDamping(calm ? .97f : .02f, calm ? .98f : b->links ? .35f : b->mass > kHeavy ? .5f : .06f);
                if (b->mass > kHeavy && b->rigid->isActive())
                {
                    // Large parts come down rather than fly off.
                    btVector3 v = b->rigid->getLinearVelocity();
                    const float keep = 1 - 1.6f * dt;
                    b->rigid->setLinearVelocity({v.x() * keep, v.y(), v.z() * keep});
                }
                if (b->chunks.size() <= 3 && b->rigid->isActive())
                {
                    const btVector3 &here = b->rigid->getWorldTransform().getOrigin();
                    b->path += b->rigid->getLinearVelocity().length() * dt;
                    if ((b->since += dt) > 2)
                    {
                        const bool wedged = b->age > 4 && b->path > 1.2f && here.distance(b->mark) < b->path * .3f;
                        b->mark = here;
                        b->path = b->since = 0;
                        if (wedged)
                        {
                            for (int c : std::vector<int>(b->chunks))
                            {
                                crumble(c, {});
                            }
                            continue;
                        }
                    }
                }
                b->nextFlex -= dt;
                if (b->chunks.size() > kPanel && !b->blows.empty() && b->nextFlex <= 0 && flexed < 3)
                {
                    flexed++;
                    flex(*b);
                }
                if (b->fuse > 0 && !b->links && (b->fuse -= dt) <= 0)
                {
                    for (int c : std::vector<int>(b->chunks))
                    {
                        crumble(c, {});
                    }
                    continue;
                }
                // Whatever is pressed into the ground is ground down.
                if (b->rigid->getWorldTransform().getOrigin().y() - vector(b->com).y() < 1)
                {
                    for (int c : std::vector<int>(b->chunks))
                    {
                        const Vec3 at = where(c, chunks[size_t(c)].centre);
                        if (at.y < plan.ground - .35f && (at.y < plan.ground + kLost || founded(at, 0)))
                        {
                            crumble(c, {0, 2, 0});
                        }
                    }
                }
            }
        }
        thin();
        settleTopology();
        // The weight of what hangs or rests on the standing part.
        for (const auto &l : links)
        {
            if (!l.joint)
            {
                continue;
            }
            const int sa = state[size_t(l.a)], sb = l.b < 0 ? int(Standing) : state[size_t(l.b)];
            const int still = sa == Standing ? l.a : sb == Standing ? l.b : -1;
            if (const int s = std::max(sa, sb); still >= 0 && s >= 0)
            {
                pressed[size_t(still)] += float(parts) * bodies[size_t(s)]->mass / float(std::max(2, bodies[size_t(s)]->links));
            }
        }
        for (size_t c = 0; c < chunks.size(); c++)
        {
            if (const int on = bearer[c]; on >= 0 && state[c] == Standing)
            {
                pressed[size_t(on)] += pressed[c];
            }
        }
        for (size_t c = 0; c < chunks.size(); c++)
        {
            if (state[c] != Standing || bearer[c] != kSelf)
            {
                continue;
            }
            const float now = pressed[c] / float(parts);
            float &average = rested[c];
            average += (now - average) * .08f;
            // Taken into account between one solution and the next: changing
            // the question all the time would never let it be answered.
            Site &s = sites[size_t(home[c])];
            if (s.solved && !s.restart && std::abs(average - extra[c]) > 1.5f + extra[c] * .15f)
            {
                extra[c] = average < .5f ? 0.f : average;
                s.restart = true;
            }
        }
    }
    // Every building with something new to say gets its share of the tick.
    void analyse()
    {
        const profile::Scope watched(profile::Stress);
        std::vector<Site *> open;
        size_t nodes = 0;
        stats.load = 0;
        for (Site &s : sites)
        {
            if (s.restart || !s.solved)
            {
                open.push_back(&s);
                nodes += s.members.size();
            }
        }
        // Each on its own, side by side; what breaks is decided in order.
        const int share = std::clamp(int(kWork / std::max<size_t>(1, nodes)), 14, 44);
        Crew::shared().each(int(open.size()), [&](int i) { solve(*open[size_t(i)], share); });
        for (Site *s : open)
        {
            s->waited += share;
            // What is grossly overloaded is clear long before the last digit.
            const bool plain = !s->solved && s->waited >= 300 && s->system.residual < .04f;
            if (s->solved || s->waited > 1320 || plain)
            {
                s->waited = 0;
                strain(*s, s->solved ? 1.f : 1.6f);
                settleTopology();
            }
        }
        stats.settled = true;
        for (const Site &s : sites)
        {
            stats.load = std::max(stats.load, s.load);
            stats.settled &= s.solved && !s.restart;
        }
    }
    // The bend of the standing part, exaggerated to be seen: how far each
    // chunk has given under the new load since the building was whole.
    std::vector<float> built;
    std::vector<Vec3> sag;
    void bend(const Site &s)
    {
        for (int c : s.standing)
        {
            const size_t e = size_t(c) * 6;
            const Vec3 off = Vec3{x[e] - built[e], x[e + 1] - built[e + 1], x[e + 2] - built[e + 2]} * .05f;
            const float far = off.length(), most = .42f;
            const Vec3 goal = far > 1e-4f ? off * (most * std::tanh(far / most) / far) : Vec3{};
            sag[size_t(c)] += (goal - sag[size_t(c)]) * .06f;
        }
        for (int c : s.members)
        {
            if (const int on = bearer[size_t(c)]; on >= 0)
            {
                sag[size_t(c)] = sag[size_t(on)];
            }
        }
    }
    std::vector<float> rested;

    // Keeps the number of bodies in check: the smallest and oldest go first.
    void thin()
    {
        int count = 0;
        for (const auto &b : bodies)
        {
            count += b != nullptr;
        }
        if (count <= kMaxBodies)
        {
            return;
        }
        std::vector<std::pair<float, int>> order;
        for (size_t s = 0; s < bodies.size(); s++)
        {
            if (bodies[s] && bodies[s]->chunks.size() <= 2)
            {
                order.push_back({bodies[s]->mass - bodies[s]->age * .3f, int(s)});
            }
        }
        std::sort(order.begin(), order.end());
        for (int k = 0; k < std::min(int(order.size()), count - kMaxBodies); k++)
        {
            for (int c : std::vector<int>(bodies[size_t(order[size_t(k)].second)]->chunks))
            {
                crumble(c, {});
            }
        }
    }

    // ------------------------------------------------------------- network --
    std::vector<uint8_t> heard; // the damage of each chunk, in a mirror

    // ---------------------------------------------------------- side by side --
    // One is simulated in a thread of its own and another, in the world of the
    // game, shows it. What is asked of the second is passed on to the first.
    bool relayed = false;
    float hop = 1 / 60.f; // from one place shown to the next
    std::vector<Order> orders;
    std::vector<float> harm, burdens; // of each chunk, to be shown
    Stats shown;
    std::vector<uint32_t> tilesSeen;
    uint64_t eventsSeen = 0;
    float harmed(int chunk) const
    {
        float worst = wear[size_t(chunk)];
        for (int e : held[size_t(chunk)])
        {
            if (const Bond &b = bonds[size_t(e)]; b.strength > 0)
            {
                worst = std::max(worst, (1 - b.strength) * .9f);
            }
        }
        return std::min(1.f, worst);
    }
    float burdened(int chunk) const
    {
        float worst = 0;
        for (int e : held[size_t(chunk)])
        {
            worst = std::max(worst, bonds[size_t(e)].load);
        }
        return worst;
    }
    // Leaves at hand what the other one takes.
    void publish()
    {
        harm.resize(chunks.size());
        burdens.resize(chunks.size());
        for (Site &s : sites)
        {
            if (s.told != s.stamp)
            {
                s.told = s.stamp;
                for (int c : s.members)
                {
                    harm[size_t(c)] = harmed(c);
                    burdens[size_t(c)] = burdened(c);
                }
            }
        }
    }
    void leave(size_t slot)
    {
        world.removeRigidBody(bodies[slot]->rigid.get());
        for (int c : bodies[slot]->chunks)
        {
            if (state[size_t(c)] == int(slot))
            {
                state[size_t(c)] = Gone;
            }
        }
        bodies[slot].reset();
    }
    void adopt(size_t slot, const Body &from)
    {
        auto body = std::make_unique<Body>();
        body->chunks = from.chunks;
        body->site = from.site;
        body->serial = from.serial;
        body->com = from.com;
        body->mass = from.mass;
        body->group = from.group;
        body->shape = from.shape;
        btRigidBody::btRigidBodyConstructionInfo info(from.mass, nullptr, body->shape.get(), btVector3(1, 1, 1));
        info.m_startWorldTransform = from.rigid->getWorldTransform();
        info.m_friction = .9f;
        body->rigid = std::make_unique<btRigidBody>(info);
        body->rigid->setUserIndex(-1);
        body->rigid->setUserPointer(body.get());
        body->before = body->old = body->shown = body->from = body->to = info.m_startWorldTransform;
        for (int c : body->chunks)
        {
            if (state[size_t(c)] == Standing)
            {
                world.removeCollisionObject(statics[size_t(c)].get());
            }
            state[size_t(c)] = int(slot);
        }
        world.addRigidBody(body->rigid.get(), body->group, btBroadphaseProxy::AllFilter ^ kMound);
        siteOf(body->chunks[0]).stamp++;
        bodies[slot] = std::move(body);
    }
    void show(const Impl &o, float over)
    {
        hop = over;
        const size_t slots = std::max(bodies.size(), o.bodies.size());
        bodies.resize(slots);
        bool other = false;
        auto there = [&](size_t s) { return s < o.bodies.size() ? o.bodies[s].get() : nullptr; };
        for (size_t s = 0; s < slots; s++)
        {
            const Body *b = there(s);
            if (bodies[s] && (!b || b->serial != bodies[s]->serial || b->chunks.size() != bodies[s]->chunks.size()))
            {
                siteOf(bodies[s]->chunks[0]).stamp++;
                leave(s);
                other = true;
            }
        }
        for (size_t s = 0; s < slots; s++)
        {
            const Body *b = there(s);
            if (!b)
            {
                continue;
            }
            if (!bodies[s])
            {
                adopt(s, *b);
                other = true;
            }
            Body &mine = *bodies[s];
            const btTransform &now = b->rigid->getWorldTransform();
            if (!(mine.to == now))
            {
                mine.from = mine.rigid->getWorldTransform();
                mine.to = now;
                mine.way = 0;
            }
            mine.rigid->forceActivationState(b->rigid->isActive() ? ACTIVE_TAG : ISLAND_SLEEPING);
        }
        harm.resize(chunks.size());
        burdens.resize(chunks.size());
        for (size_t t = 0; t < sites.size(); t++)
        {
            const Site &from = o.sites[t];
            Site &s = sites[t];
            if (s.told == from.stamp)
            {
                continue;
            }
            s.told = from.stamp;
            s.stamp++;
            for (int i : s.members)
            {
                const size_t c = size_t(i);
                if (state[c] != o.state[c]) // the parts that move are already in place
                {
                    if (o.state[c] == Standing)
                    {
                        stand(i);
                    }
                    else if (state[c] == Standing)
                    {
                        world.removeCollisionObject(statics[c].get());
                    }
                    state[c] = o.state[c];
                    other = true;
                }
                harm[c] = o.harm[c];
                burdens[c] = o.burdens[c];
                sag[c] = o.sag[c];
                coat[c] = o.coat[c];
            }
        }
        changed += other;
        tilesSeen.resize(mound.tiles.size(), 0);
        bool heaped = false;
        for (size_t t = 0; t < mound.tiles.size(); t++)
        {
            if (tilesSeen[t] == o.mound.tiles[t])
            {
                continue;
            }
            tilesSeen[t] = o.mound.tiles[t];
            mound.tiles[t]++;
            heaped = true;
            const int i0 = int(t) % mound.across * Mound::tile, j0 = int(t) / mound.across * Mound::tile;
            const int wide = std::min(mound.columns, i0 + Mound::tile) - i0;
            for (int j = j0; j < std::min(mound.rows, j0 + Mound::tile); j++)
            {
                const size_t k = size_t(j * mound.columns + i0);
                std::copy_n(&o.mound.heights[k], wide, &mound.heights[k]);
                std::copy_n(&o.piled[k], wide, &piled[k]);
            }
        }
        if (heaped)
        {
            mound.version++;
            crest = o.crest;
            peakVersion = mound.version;
        }
        size_t bars = 0;
        bool same = true;
        for (const Link &l : o.links)
        {
            same &= !l.joint || (bars < links.size() && links[bars].bond == l.bond);
            bars += l.joint != nullptr;
        }
        if (!same || bars != links.size())
        {
            links.clear();
            for (const Link &l : o.links)
            {
                if (l.joint)
                {
                    links.push_back(l);
                    links.back().joint = nullptr;
                }
            }
        }
        const uint64_t end = o.eventsBefore + o.events.size();
        for (uint64_t e = std::max(eventsSeen, o.eventsBefore); e < end; e++)
        {
            const Event &happened = o.events[size_t(e - o.eventsBefore)];
            tell(happened.kind, happened.chunk, happened.at, happened.direction, happened.size);
        }
        eventsSeen = end;
        shown = o.shown;
    }
    void glide(float dt)
    {
        for (auto &b : bodies)
        {
            if (!b)
            {
                continue;
            }
            b->before = b->rigid->getWorldTransform();
            if (b->way >= 1)
            {
                continue;
            }
            siteOf(b->chunks[0]).stamp++;
            b->way = std::min(1.f, b->way + dt / (relayed ? hop : kHop));
            b->rigid->setWorldTransform(btTransform(b->from.getRotation().slerp(b->to.getRotation(), b->way),
                                                    b->from.getOrigin().lerp(b->to.getOrigin(), b->way)));
            world.updateSingleAabb(b->rigid.get());
        }
    }
    // Takes a body away without a word: what replaces it comes next.
    void forget(size_t slot)
    {
        if (slot >= bodies.size() || !bodies[slot])
        {
            return;
        }
        for (auto &l : links)
        {
            drop(l);
        }
        world.removeRigidBody(bodies[slot]->rigid.get());
        for (int c : bodies[slot]->chunks)
        {
            if (state[size_t(c)] == int(slot))
            {
                state[size_t(c)] = Gone;
                changed++;
                siteOf(c).stamp++;
            }
        }
        bodies[slot].reset();
    }

    // ------------------------------------------------------------- weapons --
    void blast(Vec3 at, float radius, float power)
    {
        if (mirrored)
        {
            if (relayed)
            {
                orders.push_back({Order::Blast, -1, radius, power, at, {}});
            }
            return;
        }
        for (int i = 0; i < int(chunks.size()); i++)
        {
            if (state[size_t(i)] == Gone)
            {
                continue;
            }
            const Chunk &c = chunks[size_t(i)];
            const Slab &slab = plan.slabs[size_t(c.slab)];
            const Vec3 centre = where(i, c.centre), away = centre - at;
            const float gap = std::max(0.f, away.length() - c.reach * .45f);
            // Thick members and steel take more.
            const float tough = std::sqrt(std::max(.5f, std::min(slab.depth, std::min(slab.width, slab.height)) / .6f)) *
                                (slab.stuff == Stuff::Steel ? 1.55f : slab.stuff == Stuff::Glass ? .45f : 1.f);
            const float d = gap * tough / (radius * std::sqrt(power));
            if (d > 1.9f)
            {
                continue;
            }
            const float near = std::max(0.f, 1 - d / 1.9f);
            const Vec3 out = (away.normalized() + Vec3{0, .25f, 0}).normalized();
            const float speed = 26.f * near * near * std::sqrt(power);
            if (d < .5f || (slab.stuff == Stuff::Glass && d < 1.6f))
            {
                crumble(i, out * speed);
                continue;
            }
            const Vec3 shove = out * (std::min(c.mass, 5.f) * speed * random.range(.6f, 1.2f));
            for (int e : held[size_t(i)])
            {
                Bond &b = bonds[size_t(e)];
                if (b.strength <= 0)
                {
                    continue;
                }
                const float hurt = (d < 1 ? .5f + .8f * (1 - d) : .2f * (1.9f - d) / .9f) * random.range(.7f, 1.3f);
                b.strength -= hurt / tough;
                if (b.strength <= .12f)
                {
                    b.strength = std::max(b.strength, .01f);
                    tear(e, .45f);
                }
                siteOf(i).restart = true;
            }
            wear[size_t(i)] = std::min(1.f, wear[size_t(i)] + near * near * near * 1.6f);
            siteOf(i).stamp++;
            if (state[size_t(i)] >= 0)
            {
                Body &b = *bodies[size_t(state[size_t(i)])];
                wake(b);
                b.rigid->applyImpulse(vector(shove), vector(centre) - b.rigid->getCenterOfMassPosition());
                limit(*b.rigid);
            }
            else if (d < 1.1f)
            {
                kick[size_t(i)] += shove;
            }
        }
        settleTopology();
        std::fill(kick.begin(), kick.end(), Vec3{});
        for (Site &s : sites)
        {
            s.waited = s.restart ? 0 : s.waited;
        }
    }
    void strike(int i, float amount, Vec3 at, Vec3 direction)
    {
        if (mirrored || i < 0 || i >= int(chunks.size()) || state[size_t(i)] == Gone)
        {
            if (relayed)
            {
                orders.push_back({Order::Strike, i, amount, 0, at, direction});
            }
            return;
        }
        const Chunk &c = chunks[size_t(i)];
        const Slab &slab = plan.slabs[size_t(c.slab)];
        const float size = std::clamp(c.volume / 3.f, .3f, 2.5f);
        health[size_t(i)] -= amount / (of(slab.stuff).health * size);
        wear[size_t(i)] = std::max(wear[size_t(i)], std::min(1.f, 1 - health[size_t(i)]));
        siteOf(i).stamp++;
        if (state[size_t(i)] >= 0)
        {
            auto &b = *bodies[size_t(state[size_t(i)])];
            wake(b);
            b.rigid->applyImpulse(vector(direction * (amount * .06f)),
                                  vector(at) - b.rigid->getCenterOfMassPosition());
        }
        for (int e : held[size_t(i)])
        {
            Bond &b = bonds[size_t(e)];
            if (b.strength > 0)
            {
                b.strength = std::max(.13f, b.strength - .35f * amount / (of(slab.stuff).health * size));
            }
        }
        siteOf(i).restart |= state[size_t(i)] == Standing;
        if (health[size_t(i)] <= 0)
        {
            health[size_t(i)] = .4f;
            const bool alone = state[size_t(i)] >= 0 && bodies[size_t(state[size_t(i)])]->chunks.size() == 1;
            if (slab.stuff == Stuff::Glass || slab.stuff == Stuff::Plaster || alone || c.volume < 1.2f)
            {
                crumble(i, direction * 6.f);
            }
            else
            {
                for (int e : held[size_t(i)])
                {
                    tear(e, .3f);
                }
                kick[size_t(i)] += direction * (c.mass * 5.f);
            }
            settleTopology();
            kick[size_t(i)] = {};
        }
    }
};

Structure::Structure(btDiscreteDynamicsWorld &world, const Blueprint &blueprint)
    : impl(std::make_unique<Impl>(world, blueprint))
{
}
Structure::~Structure() = default;

void Structure::rebuild()
{
    if (impl->relayed)
    {
        impl->orders.assign(1, {Order::Rebuild, -1, 0, 0, {}, {}});
    }
    impl->reset();
}
void Structure::relay()
{
    // Nobody asks this world what touches what: no need to keep account of it.
    struct Never : btOverlapFilterCallback
    {
        bool needBroadphaseCollision(btBroadphaseProxy *, btBroadphaseProxy *) const override
        {
            return false;
        }
    };
    static Never never;
    impl->world.getPairCache()->setOverlapFilterCallback(&never);
    impl->mirrored = impl->relayed = true;
}
std::vector<Structure::Order> Structure::orders()
{
    return std::exchange(impl->orders, {});
}
void Structure::obey(const Order &o)
{
    switch (o.kind)
    {
    case Order::Rebuild:
        rebuild();
        break;
    case Order::Blast:
        blast(o.at, o.size, o.power);
        break;
    case Order::Strike:
        strike(o.chunk, o.size, o.at, o.direction);
        break;
    case Order::Clear:
        clear(o.at, o.direction);
        break;
    }
}
void Structure::publish()
{
    impl->publish();
    impl->shown = stats();
    peak();
}
void Structure::show(const Structure &other, float over)
{
    impl->show(*other.impl, over);
}
void Structure::step(float dt)
{
    while (stepSome(dt))
    {
    }
}
bool Structure::stepSome(float dt)
{
    const profile::Scope watched(profile::Building);
    return impl->step(dt);
}
void Structure::present()
{
    for (auto &b : impl->bodies)
    {
        if (b)
        {
            b->old = b->shown;
            b->shown = b->rigid->getWorldTransform();
            if (!(b->old == b->shown))
            {
                impl->siteOf(b->chunks[0]).stamp++;
            }
        }
    }
}
void Structure::blast(Vec3 at, float radius, float power)
{
    impl->blast(at, radius, power);
}
void Structure::strike(int chunk, float damage, Vec3 at, Vec3 direction)
{
    impl->strike(chunk, damage, at, direction);
}

int Structure::chunkOf(const btCollisionObject *object, int child)
{
    if (!object)
    {
        return -1;
    }
    if (const int chunk = object->getUserIndex2(); chunk >= 0)
    {
        return chunk;
    }
    const auto *rigid = btRigidBody::upcast(object);
    const auto *body = rigid ? static_cast<const Impl::Body *>(rigid->getUserPointer()) : nullptr;
    if (!body || child < 0 || child >= int(body->chunks.size()))
    {
        return body && body->chunks.size() == 1 ? body->chunks.front() : -1;
    }
    return body->chunks[size_t(child)];
}

Vec3 Structure::carried(Vec3 feet) const
{
    const btVector3 from = vector(feet + Vec3{0, .3f, 0}), to = vector(feet - Vec3{0, .45f, 0});
    btCollisionWorld::ClosestRayResultCallback cb(from, to);
    cb.m_collisionFilterMask = kDebris;
    impl->world.rayTest(from, to, cb);
    const auto *rigid = cb.hasHit() ? btRigidBody::upcast(cb.m_collisionObject) : nullptr;
    const auto *body = rigid ? static_cast<const Impl::Body *>(rigid->getUserPointer()) : nullptr;
    if (!body)
    {
        return {};
    }
    const btTransform &now = rigid->getWorldTransform();
    const Vec3 moved = vector(now * (body->before.inverse() * vector(feet))) - feet;
    return moved.length() < 1.2f ? moved : Vec3{};
}

void Structure::clear(Vec3 feet, Vec3 velocity)
{
    if (impl->mirrored)
    {
        if (impl->relayed && std::any_of(impl->bodies.begin(), impl->bodies.end(), [](const auto &b) { return b != nullptr; }))
        {
            impl->orders.push_back({Order::Clear, -1, 0, 0, feet, velocity});
        }
        return;
    }
    struct Near : btCollisionWorld::ContactResultCallback
    {
        std::vector<std::pair<int, float>> crushing;
        std::vector<btRigidBody *> touched;
        const btCollisionObject *self;
        btScalar addSingleResult(btManifoldPoint &cp, const btCollisionObjectWrapper *a, int, int ia,
                                 const btCollisionObjectWrapper *b, int, int ib) override
        {
            const bool first = a->getCollisionObject() == self;
            const auto *other = first ? b->getCollisionObject() : a->getCollisionObject();
            auto *rigid = const_cast<btRigidBody *>(btRigidBody::upcast(other));
            if (!rigid)
            {
                return 0;
            }
            if (cp.getDistance() < -.32f)
            {
                crushing.push_back({chunkOf(other, first ? ib : ia), -cp.getDistance()});
            }
            if (std::find(touched.begin(), touched.end(), rigid) == touched.end())
            {
                touched.push_back(rigid);
            }
            return 0;
        }
    } near;
    btCapsuleShape shape(.62f, 2.9f);
    btCollisionObject probe;
    probe.setCollisionShape(&shape);
    probe.setWorldTransform(btTransform(btQuaternion::getIdentity(), vector(feet + Vec3{0, 2.1f, 0})));
    near.self = &probe;
    near.m_collisionFilterGroup = btBroadphaseProxy::CharacterFilter;
    near.m_collisionFilterMask = kDebris | kLight;
    impl->world.contactTest(&probe, near);
    for (btRigidBody *b : near.touched)
    {
        auto *body = static_cast<Impl::Body *>(b->getUserPointer());
        const float mass = body ? body->mass : 1 / std::max(1e-6f, float(b->getInvMass()));
        if (mass > 9)
        {
            continue;
        }
        const Vec3 at = vector(b->getWorldTransform().getOrigin());
        const Vec3 out = (at - feet).flat().normalized();
        const float along = std::max(0.f, velocity.dot(out));
        const float have = vector(b->getLinearVelocity()).dot(out);
        if (along * .8f > have)
        {
            body ? impl->wake(*body) : b->activate(true);
            b->applyCentralImpulse(vector((out * (along * .8f - have) + Vec3{0, .5f, 0}) * mass * (1 - mass / 14)));
        }
    }
    bool broke = false;
    for (auto [c, depth] : near.crushing)
    {
        if (c >= 0 && impl->state[size_t(c)] >= 0)
        {
            impl->crumble(c, Vec3{0, 1, 0});
            broke = true;
        }
    }
    if (broke)
    {
        impl->settleTopology();
    }
}

int Structure::between(Vec3 from, Vec3 to) const
{
    btCollisionWorld::ClosestRayResultCallback cb(vector(from), vector(to));
    cb.m_collisionFilterMask = btBroadphaseProxy::StaticFilter;
    impl->world.rayTest(cb.m_rayFromWorld, cb.m_rayToWorld, cb);
    return cb.hasHit() ? cb.m_collisionObject->getUserIndex2() : -1;
}
const btCollisionShape *Structure::shape(int chunk) const
{
    return impl->hulls[size_t(chunk)].get();
}
uint32_t Structure::stamp(int site) const
{
    if (site >= 0)
    {
        return impl->sites[size_t(site)].stamp;
    }
    uint32_t all = 0;
    for (const auto &s : impl->sites)
    {
        all += s.stamp;
    }
    return all;
}
uint64_t Structure::changes() const
{
    return impl->changed;
}
uint32_t Structure::era() const
{
    return impl->era;
}
const Blueprint &Structure::blueprint() const
{
    return impl->plan;
}
const std::vector<Structure::Chunk> &Structure::chunks() const
{
    return impl->chunks;
}
int Structure::state(int chunk) const
{
    return impl->state[size_t(chunk)];
}
float Structure::load(int chunk) const
{
    return impl->relayed ? impl->burdens[size_t(chunk)] : impl->burdened(chunk);
}
float Structure::coat(int chunk) const
{
    return impl->coat[size_t(chunk)];
}
float Structure::peak() const
{
    if (impl->peakVersion != impl->mound.version)
    {
        impl->peakVersion = impl->mound.version;
        impl->crest = *std::max_element(impl->mound.heights.begin(), impl->mound.heights.end());
    }
    return impl->plan.ground + impl->crest;
}
const Structure::Mound &Structure::mound() const
{
    return impl->mound;
}
float Structure::damage(int chunk) const
{
    if (impl->relayed)
    {
        return impl->harm[size_t(chunk)];
    }
    return impl->mirrored ? float(impl->heard[size_t(chunk)]) / 255 : impl->harmed(chunk);
}
Structure::Pose Structure::pose(int chunk, float alpha) const
{
    const int s = impl->state[size_t(chunk)];
    const Vec3 built = impl->chunks[size_t(chunk)].centre;
    if (s >= 0)
    {
        const btTransform t = impl->transform(s, alpha);
        return {matrix(t.getBasis()), vector(t * vector(built - impl->bodies[size_t(s)]->com))};
    }
    return {Mat3{}, built + impl->sag[size_t(chunk)]};
}
std::vector<Structure::Bar> Structure::bars() const
{
    std::vector<Bar> out;
    for (const auto &l : impl->links)
    {
        if (l.joint || impl->mirrored)
        {
            out.push_back({l.a, l.b, l.pivot, l.along, l.length});
        }
    }
    return out;
}
Structure::Stats Structure::stats() const
{
    if (impl->relayed)
    {
        return impl->shown;
    }
    Stats s = impl->stats;
    for (int i : impl->state)
    {
        s.standing += i == Standing;
        s.gone += i == Gone;
        s.falling += i >= 0;
    }
    for (const auto &b : impl->bodies)
    {
        s.bodies += b != nullptr;
        s.awake += b && b->rigid->isActive();
    }
    for (const auto &l : impl->links)
    {
        s.bars += l.joint != nullptr;
    }
    return s;
}
std::vector<Structure::Event> Structure::eventsSince(uint64_t &seen) const
{
    const uint64_t end = impl->eventsBefore + impl->events.size();
    const uint64_t from = std::clamp(seen, impl->eventsBefore, end);
    seen = end;
    return {impl->events.begin() + std::ptrdiff_t(from - impl->eventsBefore), impl->events.end()};
}

// ---------------------------------------------------------------- the wire --
namespace
{
enum class Say : uint8_t
{
    Rebuild = 1,
    Lost,  // bodies that are no more
    Gone,  // chunks ground to dust
    Body,  // a part on its own
    Wear,
    Coat,
    Heap,  // heights of the rubble
    Bars,
    Events
};
struct Pen
{
    std::vector<uint8_t> bytes;
    void u8(unsigned v)
    {
        bytes.push_back(uint8_t(v));
    }
    void u16(unsigned v)
    {
        u8(v);
        u8(v >> 8);
    }
    void u32(uint32_t v)
    {
        u16(v & 0xffff);
        u16(v >> 16);
    }
    void fixed(float v, float scale)
    {
        u16(uint16_t(int16_t(std::clamp(std::lround(v * scale), -32767l, 32767l))));
    }
    void place(const btTransform &t)
    {
        for (int i = 0; i < 3; i++)
        {
            fixed(float(t.getOrigin()[i]), 128);
        }
        const btQuaternion q = t.getRotation();
        for (int i = 0; i < 4; i++)
        {
            fixed(float(q[i]), 32000);
        }
    }
};
struct Eye
{
    const uint8_t *data;
    size_t left;
    bool good = true;
    unsigned u8()
    {
        if (!left)
        {
            good = false;
            return 0;
        }
        left--;
        return *data++;
    }
    unsigned u16()
    {
        const unsigned a = u8();
        return a | u8() << 8;
    }
    uint32_t u32()
    {
        const uint32_t a = u16();
        return a | uint32_t(u16()) << 16;
    }
    float fixed(float scale)
    {
        return float(int16_t(uint16_t(u16()))) / scale;
    }
    btTransform place()
    {
        btVector3 at;
        for (int i = 0; i < 3; i++)
        {
            at[i] = fixed(128);
        }
        btQuaternion q;
        for (int i = 0; i < 4; i++)
        {
            q[i] = fixed(32000);
        }
        good &= q.length2() > .5f && q.length2() < 1.5f;
        return btTransform(good ? q.normalized() : btQuaternion::getIdentity(), at);
    }
};
constexpr float kTall = 255 / 2.8f; // heights of the rubble in a byte
} // namespace

std::vector<std::vector<uint8_t>> Structure::news(Told &told) const
{
    const Impl &m = *impl;
    std::vector<std::vector<uint8_t>> out;
    Pen pen;
    auto flush = [&] {
        if (!pen.bytes.empty())
        {
            out.push_back(std::move(pen.bytes));
            pen.bytes.clear();
        }
    };
    // A list of things of the same kind, split among as many packets as needed.
    auto list = [&](Say what, const std::vector<std::vector<uint8_t>> &entries) {
        for (size_t i = 0; i < entries.size();)
        {
            if (pen.bytes.size() + entries[i].size() + 3 > kPacket)
            {
                flush();
            }
            pen.u8(unsigned(what));
            const size_t count = pen.bytes.size();
            pen.u16(0);
            unsigned n = 0;
            do
            {
                pen.bytes.insert(pen.bytes.end(), entries[i].begin(), entries[i].end());
                n++;
                i++;
            } while (i < entries.size() && pen.bytes.size() + entries[i].size() <= kPacket);
            pen.bytes[count] = uint8_t(n);
            pen.bytes[count + 1] = uint8_t(n >> 8);
        }
    };
    const size_t n = m.chunks.size();
    const bool late = told.era == 0;
    if (told.era != m.era)
    {
        told.era = m.era;
        told.gone.assign(n, 0);
        told.wear.assign(n, 0);
        told.coat.assign(n, 0);
        told.heights.assign(m.piled.size(), 0);
        told.tiles.assign(m.mound.tiles.size(), 0);
        told.bodies.clear();
        told.bars.clear();
        told.events = m.eventsBefore + m.events.size();
        pen.u8(unsigned(Say::Rebuild));
    }
    using Entries = std::vector<std::vector<uint8_t>>;
    Entries lost, gone, fresh, wear, coat, heap;
    told.bodies.resize(std::max(told.bodies.size(), m.bodies.size()), 0);
    for (size_t s = 0; s < told.bodies.size(); s++)
    {
        const auto *b = s < m.bodies.size() ? m.bodies[s].get() : nullptr;
        const uint32_t now = b ? b->serial : 0;
        if (now == told.bodies[s])
        {
            continue;
        }
        told.bodies[s] = now;
        Pen p;
        p.u16(unsigned(s));
        if (!b)
        {
            lost.push_back(std::move(p.bytes));
            continue;
        }
        p.u32(b->serial);
        p.place(b->rigid->getWorldTransform());
        p.u16(unsigned(b->chunks.size()));
        for (int c : b->chunks)
        {
            p.u16(unsigned(c));
        }
        fresh.push_back(std::move(p.bytes));
    }
    const bool look = late || told.turn++ % 4 == 0; // cracks can wait a little
    for (size_t i = 0; i < n; i++)
    {
        if (m.state[i] == Gone)
        {
            if (!told.gone[i])
            {
                told.gone[i] = 1;
                gone.push_back({uint8_t(i), uint8_t(i >> 8)});
            }
            continue;
        }
        if (!look)
        {
            continue;
        }
        const auto harm = uint8_t(damage(int(i)) * 255), layer = uint8_t(m.coat[i] * 255);
        if (std::abs(int(harm) - int(told.wear[i])) > 12)
        {
            told.wear[i] = harm;
            wear.push_back({uint8_t(i), uint8_t(i >> 8), harm});
        }
        if (std::abs(int(layer) - int(told.coat[i])) > 8)
        {
            told.coat[i] = layer;
            coat.push_back({uint8_t(i), uint8_t(i >> 8), layer});
        }
    }
    for (size_t t = 0; look && t < m.mound.tiles.size(); t++)
    {
        if (told.tiles[t] == m.mound.tiles[t])
        {
            continue;
        }
        told.tiles[t] = m.mound.tiles[t];
        const int i0 = int(t) % m.mound.across * Mound::tile, j0 = int(t) / m.mound.across * Mound::tile;
        for (int j = j0; j < std::min(m.mound.rows, j0 + Mound::tile); j++)
        {
            for (int i = i0; i < std::min(m.mound.columns, i0 + Mound::tile); i++)
            {
                const size_t k = size_t(j * m.mound.columns + i);
                const auto h = uint8_t(std::clamp(m.piled[k] * kTall, 0.f, 255.f));
                if (std::abs(int(h) - int(told.heights[k])) > 1)
                {
                    told.heights[k] = h;
                    heap.push_back({uint8_t(k), uint8_t(k >> 8), uint8_t(k >> 16), h});
                }
            }
        }
    }
    list(Say::Lost, lost);
    list(Say::Gone, gone);
    list(Say::Body, fresh);
    list(Say::Wear, wear);
    list(Say::Coat, coat);
    list(Say::Heap, heap);
    std::vector<uint16_t> bars;
    for (const auto &l : m.links)
    {
        if (l.joint || m.relayed)
        {
            bars.push_back(uint16_t(l.bond));
        }
    }
    if (bars != told.bars)
    {
        told.bars = bars;
        if (pen.bytes.size() + bars.size() * 2 + 3 > kPacket)
        {
            flush();
        }
        pen.u8(unsigned(Say::Bars));
        pen.u16(unsigned(bars.size()));
        for (uint16_t b : bars)
        {
            pen.u16(b);
        }
    }
    auto happened = eventsSince(told.events);
    // The dust of thousands of cracks is not worth sending.
    const size_t skip = std::max<size_t>(1, (happened.size() + 39) / 40);
    Entries events;
    for (size_t i = 0; i < happened.size(); i++)
    {
        const Event &e = happened[i];
        if ((e.kind != Happening::Release && i % skip) || events.size() >= 60)
        {
            continue;
        }
        Pen p;
        p.u8(unsigned(e.kind));
        p.u16(unsigned(e.chunk));
        for (float v : {e.at.x, e.at.y, e.at.z})
        {
            p.fixed(v, 128);
        }
        for (float v : {e.direction.x, e.direction.y, e.direction.z})
        {
            p.u8(uint8_t(int8_t(std::clamp(v * 4, -127.f, 127.f))));
        }
        p.u16(unsigned(std::clamp(e.size * (e.size < 100 ? 100.f : 1.f), 0.f, 32000.f)) | (e.size < 100 ? 0u : 0x8000u));
        events.push_back(std::move(p.bytes));
    }
    list(Say::Events, events);
    flush();
    return out;
}

std::vector<uint8_t> Structure::motion(Told &told) const
{
    // Those that move, and by turns a few of those that lie still.
    const auto &bodies = impl->bodies;
    std::vector<size_t> chosen;
    size_t resting = 0;
    for (size_t s = 0; s < bodies.size(); s++)
    {
        if (bodies[s] && bodies[s]->rigid->isActive())
        {
            chosen.push_back(s);
        }
    }
    constexpr size_t most = 180;
    if (chosen.size() > most)
    {
        std::rotate(chosen.begin(), chosen.begin() + std::ptrdiff_t(told.turn * 37 % chosen.size()), chosen.end());
        chosen.resize(most);
    }
    for (size_t k = 0; k < bodies.size() && resting < 6; k++)
    {
        const size_t s = (told.turn * 6 + k) % bodies.size();
        if (bodies[s] && !bodies[s]->rigid->isActive())
        {
            chosen.push_back(s);
            resting++;
        }
    }
    Pen pen;
    for (size_t s : chosen)
    {
        pen.u16(unsigned(s));
        pen.u8(bodies[s]->serial);
        pen.place(bodies[s]->rigid->getWorldTransform());
    }
    return std::move(pen.bytes);
}

void Structure::mirror()
{
    impl->mirrored = true;
    impl->reset();
}

bool Structure::hear(const uint8_t *data, size_t size)
{
    Impl &m = *impl;
    Eye r{data, size};
    const unsigned n = unsigned(m.chunks.size());
    while (r.good && r.left)
    {
        const Say what = Say(r.u8());
        if (what == Say::Rebuild)
        {
            m.reset();
            // The server says where even the furniture is.
            for (size_t s = 0; s < m.bodies.size(); s++)
            {
                m.forget(s);
            }
            continue;
        }
        const unsigned count = r.u16();
        if (what == Say::Bars)
        {
            for (auto &l : m.links)
            {
                m.drop(l);
            }
            m.links.clear();
        }
        for (unsigned k = 0; k < count && r.good; k++)
        {
            switch (what)
            {
            case Say::Lost:
                m.forget(r.u16());
                break;
            case Say::Gone: {
                const unsigned c = r.u16();
                if (c >= n)
                {
                    return false;
                }
                if (m.state[c] == Standing)
                {
                    m.world.removeCollisionObject(m.statics[c].get());
                }
                m.changed += m.state[c] != Gone;
                m.siteOf(int(c)).stamp++;
                m.state[c] = Gone;
                break;
            }
            case Say::Body: {
                const size_t slot = r.u16();
                const uint32_t serial = r.u32();
                const btTransform at = r.place();
                std::vector<int> part(r.u16());
                for (int &c : part)
                {
                    c = int(r.u16());
                    if (unsigned(c) >= n)
                    {
                        return false;
                    }
                }
                if (!r.good || part.empty() || slot > 4096)
                {
                    return false;
                }
                m.forget(slot);
                const Impl::Word word{slot, serial, at};
                m.launch(part, nullptr, &word);
                break;
            }
            case Say::Wear:
            case Say::Coat: {
                const unsigned c = r.u16(), v = r.u8();
                if (c >= n)
                {
                    return false;
                }
                if (what == Say::Wear)
                {
                    m.heard[c] = uint8_t(v);
                }
                else
                {
                    m.coat[c] = float(v) / 255;
                }
                m.changed++;
                m.siteOf(int(c)).stamp++;
                break;
            }
            case Say::Heap: {
                size_t at = r.u16();
                at |= size_t(r.u8()) << 16;
                const unsigned h = r.u8();
                if (at >= m.piled.size())
                {
                    return false;
                }
                m.piled[at] = float(h) / kTall;
                m.stir(int(at) % m.mound.columns, int(at) / m.mound.columns);
                break;
            }
            case Say::Bars: {
                const unsigned e = r.u16();
                if (e >= m.bonds.size())
                {
                    return false;
                }
                const Bond &b = m.bonds[e];
                m.links.push_back({b.a, b.b, int(e), b.centre, b.along, b.length, 0});
                break;
            }
            case Say::Events: {
                const unsigned kind = r.u8(), c = r.u16();
                Vec3 at, direction;
                at.x = r.fixed(128);
                at.y = r.fixed(128);
                at.z = r.fixed(128);
                direction.x = float(int8_t(uint8_t(r.u8()))) / 4;
                direction.y = float(int8_t(uint8_t(r.u8()))) / 4;
                direction.z = float(int8_t(uint8_t(r.u8()))) / 4;
                const unsigned big = r.u16();
                if (c >= n || kind > unsigned(Happening::Groan))
                {
                    return false;
                }
                m.tell(Happening(kind), int(c), at, direction, big & 0x8000 ? float(big & 0x7fff) : float(big) / 100);
                break;
            }
            default:
                return false;
            }
        }
    }
    return r.good;
}

bool Structure::follow(const uint8_t *data, size_t size)
{
    Eye r{data, size};
    while (r.good && r.left)
    {
        const size_t slot = r.u16();
        const unsigned serial = r.u8();
        const btTransform at = r.place();
        if (!r.good)
        {
            return false;
        }
        // It may speak of a part that has not been heard of yet.
        if (slot < impl->bodies.size() && impl->bodies[slot] && (impl->bodies[slot]->serial & 255) == serial)
        {
            auto &b = *impl->bodies[slot];
            b.from = b.rigid->getWorldTransform();
            b.to = at;
            b.way = 0;
        }
    }
    return true;
}
} // namespace lb
