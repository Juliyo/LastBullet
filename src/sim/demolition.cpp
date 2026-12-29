// Destruction in the city maps. Walls and floors come apart piece by
// piece, what loses its support falls, and the canisters help with it.
#include "core/crew.hpp"
#include "sim/world.hpp"
#include <algorithm>

namespace lb
{
// Moves something heavy and round through the level for one tick. Returns
// whether it touched anything.
bool World::tumble(Vec3 &position, Vec3 &velocity, float radius, float bounce, float gravity, float grip) const
{
    velocity.y = std::max(velocity.y - gravity * physics_->environment().gravity * kTickDt, -50.f);
    Vec3 step = velocity * kTickDt;
    bool touched = false;
    for (int i = 0; i < 3 && step.lengthSq() > 1e-8f; i++)
    {
        auto hit = physics_->sweepSphere(position, position + step, radius);
        if (!hit.hit)
        {
            position += step;
            break;
        }
        touched = true;
        float rest = 1 - std::clamp(hit.distance / std::max(step.length(), 1e-5f), 0.f, 1.f);
        position = hit.point + hit.normal * .01f;
        float into = velocity.dot(hit.normal);
        if (into < 0)
        {
            velocity -= hit.normal * (into * (into < -5 ? 1 + bounce : 1.f));
            const float hold = hit.normal.y > .6f ? grip : .9f;
            velocity.x *= hold;
            velocity.z *= hold;
        }
        step = velocity * (kTickDt * rest);
    }
    return touched;
}

void World::hitPanel(int index, int amount)
{
    auto &left = state_.panels[size_t(index)];
    if (!left)
    {
        return;
    }
    const auto style = map_->cells[size_t(index)].style;
    if (style == Cell::Fixture)
    {
        // Light cover gives way to a couple of rifle rounds. Keep the same
        // integrity scale as walls so snapshots and resets work identically.
        amount *= map_->cells[size_t(index)].damageScale;
    }
    else if (style == Cell::Floor)
    {
        // Floors only matter in Atraco; elsewhere there are things on them.
        if (rules_.mode != GameMode::Heist)
        {
            return;
        }
        amount = amount < panel::integrity ? (amount + 1) / 2 : amount;
    }
    amount *= state_.match.heist.show == Show::Paper ? 4 : 1;
    if (int(left) > amount)
    {
        left = uint8_t(left - amount);
        return;
    }
    breakPanels({index});
}

void World::settle()
{
    while (settleSome())
    {
    }
}

struct World::Backstage
{
    PhysicsWorld physics;
    std::vector<uint8_t> panels;
    std::vector<float> sunk;
    std::vector<Structure::Order> orders;
    int ticks = 0; // since it was last seen
    std::unique_ptr<Worker> worker; // last: it uses the rest

    explicit Backstage(const MapData &map) : physics(map)
    {
        physics.structure()->publish();
    }
    void step()
    {
        Structure &building = *physics.structure();
        for (const auto &o : orders)
        {
            building.obey(o);
        }
        orders.clear();
        physics.setPanels(panels, sunk);
        building.step(kTickDt);
        building.publish();
    }
};
World::~World() = default;

void World::part()
{
    if (auto *building = physics_->structure(); building && !backstage_)
    {
        building->relay();
        backstage_ = std::make_shared<Backstage>(*map_);
        building->show(*backstage_->physics.structure(), kTickDt);
    }
}
void World::trade(bool aside)
{
    if (!backstage_)
    {
        return;
    }
    Backstage &b = *backstage_;
    Structure &front = *physics_->structure(), &back = *b.physics.structure();
    b.ticks++;
    const bool playing = state_.match.phase == Phase::Playing;
    if (b.worker && !aside)
    {
        b.worker->wait();
    }
    if (!b.worker || b.worker->idle())
    {
        auto next = front.orders();
        // What it was before being built again is not worth showing.
        const bool anew = !next.empty() && next.front().kind == Structure::Order::Rebuild;
        auto give = [&] {
            b.orders = std::move(next);
            b.panels = state_.panels;
            b.sunk = state_.sunk;
        };
        if (aside)
        {
            if (!anew)
            {
                front.show(back, float(std::min(b.ticks, 6)) * kTickDt);
            }
            if (playing || !next.empty())
            {
                give();
                b.worker = b.worker ? std::move(b.worker) : std::make_unique<Worker>();
                b.worker->start([&b] { b.step(); });
            }
        }
        else
        {
            if (playing || !next.empty())
            {
                give();
                b.step();
            }
            front.show(back, kTickDt);
        }
        b.ticks = 0;
    }
    front.step(kTickDt);
}
bool World::settleSome()
{
    if (!unsettled_)
    {
        return false;
    }
    if (auto *building = physics_->structure(); building && !backstage_ && building->stepSome(kTickDt))
    {
        return true;
    }
    unsettled_ = false;
    updateBuilding();
    return true;
}

// The building of the map, when it is one that carries its own weight.
void World::updateBuilding()
{
    auto *building = physics_->structure();
    if (!building)
    {
        return;
    }
    if (!later_)
    {
        building->present();
    }
    // The machines of the show go down with the floor they stand on, upright.
    // The rays start inside its own box, which they do not see from there.
    constexpr float kLift = .3f;
    bool moved = false;
    sinking_.resize(map_->loose.size());
    for (size_t k = 0; k < map_->loose.size(); k++)
    {
        const auto &p = map_->props[size_t(map_->loose[k].prop)];
        float &gone = state_.sunk[k], &speed = sinking_[k];
        const Vec3 foot = p.colliderCenter - Vec3{0, p.colliderHalf.y + gone, 0};
        speed = std::min(speed + 32 * kTickDt, 40.f);
        const float step = speed * kTickDt;
        int held = 0;
        float left = step;
        for (int i = 0; i < 5; i++)
        {
            const Vec3 at = foot + p.basis * Vec3{i == 4 ? 0 : (i & 1 ? .8f : -.8f) * p.colliderHalf.x, kLift,
                                                  i == 4 ? 0 : (i & 2 ? .8f : -.8f) * p.colliderHalf.z};
            if (const auto hit = physics_->raycast(at, at - Vec3{0, kLift + step + .06f, 0}); hit.hit)
            {
                held += i == 4 ? 2 : 1;
                left = std::min(left, std::max(0.f, hit.distance - kLift));
            }
        }
        if (held >= 2 || foot.y < -1)
        {
            speed = 0;
            if (left < .03f)
            {
                continue;
            }
        }
        gone += held >= 2 ? left : step;
        moved = true;
    }
    if (moved)
    {
        physics_->setPanels(state_.panels, state_.sunk);
    }
    for (auto &f : state_.fighters)
    {
        if (!f.alive())
        {
            continue;
        }
        if (f.motor.grounded)
        {
            f.motor.position += building->carried(f.motor.position); // a floor on its way down
        }
        building->clear(f.motor.position, f.motor.velocity);
    }
}

void World::breakAround(Vec3 at, float radius, bool floors)
{
    if (auto *building = physics_->structure())
    {
        building->blast(at, radius * (floors ? 1.45f : 1.1f) * (state_.match.heist.show == Show::Paper ? 1.4f : 1.f));
    }
    if (map_->cells.empty())
    {
        return;
    }
    radius *= state_.match.heist.show == Show::Paper ? 1.5f : 1.f;
    std::vector<int> pieces;
    for (size_t i = 0; i < map_->panels.size(); i++)
    {
        const auto &piece = map_->props[size_t(map_->panels[i])];
        const bool floor = map_->cells[i].style == Cell::Floor;
        Vec3 d = at - piece.colliderCenter, near = piece.colliderCenter;
        if (!state_.panels[i] || d.lengthSq() > 144 || (floor && (!floors || rules_.mode != GameMode::Heist)))
        {
            continue;
        }
        for (int axis = 0; axis < 3; axis++)
        {
            Vec3 u = piece.basis.column(axis);
            float h = axis == 0 ? piece.colliderHalf.x : axis == 1 ? piece.colliderHalf.y : piece.colliderHalf.z;
            near += u * std::clamp(d.dot(u), -h, h);
        }
        float reach = distance(near, at);
        if (reach < radius * (floor ? .72f : 1.f))
        {
            pieces.push_back(int(i));
        }
        else if (reach < radius * 1.5f)
        {
            // Cracked, the next shots bring it down.
            state_.panels[i] = std::min<uint8_t>(state_.panels[i], panel::integrity / 2);
        }
    }
    if (!pieces.empty())
    {
        breakPanels(pieces);
    }
}

// Takes some pieces away, and with them all that they were holding: a piece
// needs a path through its neighbours to a column or to the floor.
void World::breakPanels(const std::vector<int> &pieces)
{
    const auto &cells = map_->cells;
    auto &left = state_.panels;
    int count = 0;
    std::vector<bool> dirty(map_->groups.size());
    auto remove = [&](int i) {
        if (!left[size_t(i)])
        {
            return;
        }
        left[size_t(i)] = 0;
        count++;
        dirty[size_t(cells[size_t(i)].group)] = true;
        if (cells[size_t(i)].style == Cell::Floor)
        {
            for (const auto &cell : cells)
            {
                if (cell.support == i)
                {
                    dirty[size_t(cell.group)] = true;
                }
            }
        }
    };
    for (int i : pieces)
    {
        remove(i);
    }
    std::vector<int> pending;
    std::vector<bool> held(cells.size());
    for (bool again = true; again;)
    {
        again = false;
        for (size_t g = 0; g < dirty.size(); g++)
        {
            if (!dirty[g])
            {
                continue;
            }
            dirty[g] = false;
            pending.clear();
            for (int i : map_->groups[g])
            {
                const auto &cell = cells[size_t(i)];
                held[size_t(i)] =
                    left[size_t(i)] && cell.anchored && (cell.support < 0 || left[size_t(cell.support)]);
                if (held[size_t(i)])
                {
                    pending.push_back(i);
                }
            }
            while (!pending.empty())
            {
                int i = pending.back();
                pending.pop_back();
                for (int n : cells[size_t(i)].neighbours)
                {
                    if (left[size_t(n)] && !held[size_t(n)])
                    {
                        held[size_t(n)] = true;
                        pending.push_back(n);
                    }
                }
            }
            for (int i : map_->groups[g])
            {
                if (left[size_t(i)] && !held[size_t(i)])
                {
                    remove(i);
                    again = true;
                }
            }
        }
    }
    if (count)
    {
        physics_->setPanels(left, state_.sunk);
        const auto &first = map_->props[size_t(map_->panels[size_t(pieces.front())])];
        emit({EventType::Panel, -1, -1, uint8_t(std::min(count, 255)), int16_t(pieces.front()), first.colliderCenter,
              first.basis.column(2)});
    }
}

// --------------------------------------------------------------- canisters --
void World::resetBarrels()
{
    state_.canisters.assign(map_->barrels.size(), {});
    for (size_t i = 0; i < map_->barrels.size(); i++)
    {
        state_.canisters[i].position = map_->barrels[i].position + Vec3{0, canister::height / 2, 0};
    }
}

int World::barrelOnRay(Vec3 from, Vec3 dir, float &distance) const
{
    int found = -1;
    for (size_t i = 0; i < state_.canisters.size(); i++)
    {
        const auto &b = state_.canisters[i];
        if (b.status == CanisterStatus::Gone || b.status == CanisterStatus::Held)
        {
            continue;
        }
        float t =
            rayCapsule(from, dir, b.position - Vec3{0, canister::height / 2, 0}, canister::height, canister::radius);
        if (t >= 0 && t < distance)
        {
            distance = t;
            found = int(i);
        }
    }
    return found;
}

void World::light(int index, int culprit)
{
    auto &b = state_.canisters[size_t(index)];
    if (b.status == CanisterStatus::Gone || b.status == CanisterStatus::Lit)
    {
        return;
    }
    for (auto &f : state_.fighters)
    {
        f.holding = f.holding == Fighter::kBarrel + index ? int8_t(-1) : f.holding;
    }
    b.status = CanisterStatus::Lit;
    b.timer = canister::fuse;
    b.culprit = int8_t(culprit);
}

void World::pop(int index)
{
    auto &b = state_.canisters[size_t(index)];
    const int owner = b.culprit;
    const Vec3 at = b.position;
    b.status = CanisterStatus::Gone;
    b.timer = canister::restock;
    b.velocity = {};
    b.culprit = -1;
    const auto kind = CanisterKind(map_->barrels[size_t(index)].kind);
    if (kind == CanisterKind::Blast)
    {
        explode({owner, at, {0, 1, 0}, 8.5f, 170, panel::barrelRadius, kBarrelBlast});
        return;
    }
    const bool fire = kind == CanisterKind::Fire;
    Device d{fire ? DeviceKind::Fire : DeviceKind::Gas, int8_t(owner)};
    d.left = fire ? kit::fireTime : kit::gasTime;
    d.position = at;
    place(d);
    emit({EventType::Kit, int8_t(owner), -1, uint8_t(KitEvent::Burst), int16_t(d.kind), at, {0, 1, 0}});
}

void World::updateBarrels()
{
    for (size_t i = 0; i < state_.canisters.size(); i++)
    {
        auto &b = state_.canisters[i];
        switch (b.status)
        {
        case CanisterStatus::Held:
            break;
        case CanisterStatus::Gone:
            if ((b.timer -= kTickDt) <= 0)
            {
                b = {};
                b.position = physics_->settled(map_->barrels[i].position) + Vec3{0, canister::height / 2, 0};
            }
            break;
        case CanisterStatus::Lit:
            if ((b.timer -= kTickDt) <= 0)
            {
                pop(int(i));
            }
            break;
        case CanisterStatus::Resting:
            // Only looks down now and then: the floor may be gone.
            if ((state_.tick + i) % 8 == 0 &&
                !physics_->raycast(b.position, b.position - Vec3{0, canister::height / 2 + .2f, 0}).hit)
            {
                b.status = CanisterStatus::Flying;
                b.velocity = {};
            }
            break;
        case CanisterStatus::Flying: {
            const Vec3 before = b.velocity;
            float reach = std::max(.6f, before.length() * kTickDt + .5f), far;
            const bool thrown = b.culprit >= 0 && before.length() > 8;
            const bool victim =
                thrown && hitCapsule(state_, b.position, before.normalized(), reach, b.culprit, far) >= 0;
            const bool touched = tumble(b.position, b.velocity, canister::radius, .3f, kit::barrelGravity);
            if (victim || (touched && (before - b.velocity).length() > 8))
            {
                pop(int(i));
            }
            else if (b.position.y < physics_->killHeight())
            {
                b.status = CanisterStatus::Gone;
                b.timer = canister::restock;
            }
            else if (touched && b.velocity.length() < 1.2f)
            {
                b.status = CanisterStatus::Resting;
                b.velocity = {};
                b.culprit = -1;
                b.position.y += canister::height / 2 - canister::radius;
            }
            break;
        }
        }
    }
}
} // namespace lb
