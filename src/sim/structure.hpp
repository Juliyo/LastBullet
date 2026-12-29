#pragma once
// A building that carries its own weight. Every wall, slab and column is cut
// into chunks held together by bonds. A static analysis of that graph says how
// much each bond carries; the overloaded ones give way a little at a time, and
// whatever is no longer held by the ground becomes a rigid body in Bullet. A
// part torn off by its own weight stays hanging from its reinforcement for a
// while, so floors droop and swing before they fall.
#include "core/math.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

class btDiscreteDynamicsWorld;
class btCollisionObject;
class btCollisionShape;

namespace lb
{
enum class Stuff : uint8_t
{
    Concrete, // reinforced: strong, and leaves bars behind
    Brick,    // carries weight, but does not bend
    Plaster,  // thin partitions
    Glass,
    Steel,
    Wood
};
inline constexpr int kStuffCount = 6;

// How a face looks; the fractured faces show the stuff itself.
enum class Finish : uint8_t
{
    Raw,
    Facade,
    Accent,
    Interior,
    Tiles,
    Boards,
    Ceiling,
    Roof,
    Pane,
    Metal,
    Crate
};

// A box of one material: corner + u [0, width] + v [0, height] + n [0, depth],
// n = u x v. Cut across u and v into chunks about `grain` wide.
struct Slab
{
    Vec3 corner, u, v;
    float width = 1, height = 1, depth = .6f;
    Stuff stuff = Stuff::Concrete;
    Finish front = Finish::Raw, back = Finish::Raw; // towards +n and -n
    Finish rim = Finish::Raw;                       // the slab's own four edges
    float grain = 2.4f;
    bool loose = false; // furniture: held by nothing
    bool hidden = false; // a prop is drawn in its place
    int site = 0;       // the building it belongs to: nothing holds on to another one
    int tone = 0;       // whose colours it wears
    std::vector<Vec3> clips = {}; // {a, b, c} keeps what has a*x + b*y <= c, along u and v
};
struct Blueprint
{
    std::vector<Slab> slabs;
    std::vector<float> yaw; // of each site, radians: the way its walls run
    float ground = 0; // what touches this height stands on the foundations
    // Where there is ground at all, {x0, x1, z0, z1}; with none, everywhere.
    // What falls beside it is lost.
    std::vector<std::array<float, 4>> grounds = {};
    // Solid tops, {x0, x1, z0, z1, height}, that also hold what is built on them.
    std::vector<std::array<float, 5>> raised = {};
};

class Structure
{
  public:
    struct Corner
    {
        float x, y; // along u and v, from the slab's corner
        bool cut;   // the edge that starts here is shared with another chunk
    };
    struct Chunk
    {
        int slab = 0;
        std::vector<Corner> outline; // counter-clockwise seen from +n
        Vec3 centre;                 // where it was built
        float volume = 0, mass = 0, reach = 0;
    };
    enum State : int
    {
        Standing = -1, // part of what the ground holds
        Gone = -2      // ground to dust
        // 0 and up: the rigid body it belongs to
    };
    struct Pose
    {
        Mat3 basis;
        Vec3 position; // of the chunk's centre
    };
    // A bar still holding two chunks together.
    struct Bar
    {
        int a, b;     // chunks; b is -1 for the foundations
        Vec3 pivot;   // where it was built
        Vec3 along;   // the direction of the crack it bridges
        float length; // of the crack
    };
    enum class Happening : uint8_t
    {
        Crumble, // a chunk turned to dust
        Tear,    // a bond gave way
        Impact,  // something heavy landed; size: how hard
        Release, // a part came off; size: its mass
        Groan    // a bond is close to giving way
    };
    struct Event
    {
        Happening kind;
        Stuff stuff;
        Vec3 at, direction;
        float size;
        int chunk;
    };
    struct Stats
    {
        int standing = 0, falling = 0, gone = 0, bodies = 0, awake = 0, bars = 0;
        float load = 0;                     // the worst bond, 1: about to break
        float physicsMs = 0, analysisMs = 0; // of the last step
        bool settled = false;               // the analysis is up to date
    };

    Structure(btDiscreteDynamicsWorld &world, const Blueprint &blueprint);
    ~Structure();
    Structure(const Structure &) = delete;
    Structure &operator=(const Structure &) = delete;

    void rebuild(); // as new
    void step(float dt);
    // The same in pieces: each call does one, and says whether there are more.
    bool stepSome(float dt);
    // From now on pose() shows the last step, on its way from the one before.
    void present();
    // An explosion: the chunks nearest to it are ground to dust, those around
    // are thrown, and the bonds further out are weakened.
    void blast(Vec3 at, float radius, float power = 1);
    // A bullet or a blow.
    void strike(int chunk, float damage, Vec3 at, Vec3 direction);
    // What a pilot standing here is carried along by, over the last step.
    Vec3 carried(Vec3 feet) const;
    // Light rubble is pushed aside, and what would crush a pilot crumbles.
    void clear(Vec3 feet, Vec3 velocity);

    const Blueprint &blueprint() const;
    const std::vector<Chunk> &chunks() const;
    int state(int chunk) const;
    // The standing chunk that the way from one point to the other meets, or -1.
    int between(Vec3 from, Vec3 to) const;
    const btCollisionShape *shape(int chunk) const;
    // How many times anything has changed state: compare it to know.
    uint64_t changes() const;
    uint32_t era() const; // how many times it has been built
    // The same for all that can be seen of one site: it moves on every step in
    // which something of it may have changed. With -1, of all of them.
    uint32_t stamp(int site) const;
    float damage(int chunk) const; // 0 whole, 1 about to come apart
    float coat(int chunk) const;   // how much rubble has fallen on it
    float load(int chunk) const;   // of its worst bond, 1: about to break
    Pose pose(int chunk, float alpha = 1) const; // below 1: between the two last steps presented
    std::vector<Bar> bars() const;
    Stats stats() const;
    // The rubble on the ground: small parts do not stay, they add to it. A grid
    // of heights over the ground, row by row along z, that pilots walk on.
    struct Mound
    {
        int columns = 0, rows = 0;
        float cell = 1, x = 0, z = 0; // of the first height
        std::vector<float> heights;
        uint32_t version = 0; // changes with the heights
        // The same for each square of `tile` cells, row by row.
        static constexpr int tile = 16;
        int across = 0;
        std::vector<uint32_t> tiles;
    };
    const Mound &mound() const;
    float peak() const; // the top of the highest rubble on the ground
    // Over the network. The server's structure is the only one simulated; the
    // clients' mirror it. `Told` is what the listeners know so far.
    struct Told
    {
        uint32_t era = 0; // of the last rebuild; 0: nothing yet
        std::vector<uint8_t> gone, wear, coat, heights;
        std::vector<uint32_t> bodies; // serial of the one in each slot
        std::vector<uint32_t> tiles;
        std::vector<uint16_t> bars;
        uint64_t events = 0;
        uint32_t turn = 0;
    };
    // What has changed since, in packets that must arrive and in order.
    std::vector<std::vector<uint8_t>> news(Told &told) const;
    // Where the moving parts are. The next one makes a lost one good.
    std::vector<uint8_t> motion(Told &told) const;
    // The other end. They return false when the packet makes no sense.
    void mirror(); // from now on it only follows
    bool hear(const uint8_t *data, size_t size);
    bool follow(const uint8_t *data, size_t size);

    // In two worlds at once: one simulates, from a thread of its own, and the
    // one of the game shows what the first has published, and says what to do.
    struct Order
    {
        enum Kind : uint8_t
        {
            Rebuild,
            Blast,
            Strike,
            Clear
        } kind;
        int chunk;
        float size, power;
        Vec3 at, direction;
    };
    void relay(); // from now on it shows another one
    std::vector<Order> orders(); // what has been asked of it since
    void obey(const Order &order);
    void publish(); // once a step is done
    void show(const Structure &other, float over); // gets there in that time

    // Everything that has happened since `seen`, which is moved forward.
    std::vector<Event> eventsSince(uint64_t &seen) const;
    // The chunk behind a Bullet hit, or -1.
    static int chunkOf(const btCollisionObject *object, int child);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace lb
