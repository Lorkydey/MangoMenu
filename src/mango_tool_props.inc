// Included inside namespace spooner so the Toolgun shares the same registry,
// spawn catalog, transforms and vehicle follower as the scene editor.
namespace tool {
namespace {
constexpr size_t limit = 64;
constexpr size_t maxUndo = 96;
uint64_t ticket = 0;
bool loading = false;

bool sane(Vector3 v) { return dot(v, v) < 1.e10f; }
bool normalize(Vector3& v) {
    const float d = dot(v, v);
    if (!(d > 1.e-8f && d < 1.e10f)) return false;
    v = mul(v, 1.f / std::sqrt(d));
    return true;
}
Vector3 column(const M3& m, int i) { return vec(m.m[0][i], m.m[1][i], m.m[2][i]); }
M3 columns(Vector3 x, Vector3 y, Vector3 z) {
    return {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}};
}
Vector3 rotate(const M3& m, Vector3 v) {
    return add(add(mul(column(m, 0), v.x), mul(column(m, 1), v.y)), mul(column(m, 2), v.z));
}
struct Pose {
    Vector3 pos{};
    M3 basis{};
};
bool pose(const Entity& e, Pose& out) {
    const M3 axes = axesOf(e);
    Vector3 x = column(axes, 0), z = cross(x, column(axes, 1));
    if (!normalize(x) || !normalize(z)) return false;
    out = {game::coords(e), columns(x, cross(z, x), z)};
    return sane(out.pos);
}
Pose local(const Pose& parent, const Pose& world) {
    const M3 inv = transposeM(parent.basis);
    return {rotate(inv, sub(world.pos, parent.pos)), mulM(inv, world.basis)};
}
Pose world(const Pose& parent, const Pose& child) {
    return {add(parent.pos, rotate(parent.basis, child.pos)), mulM(parent.basis, child.basis)};
}

// Aim +Z out of the selected surface. The projected forward direction is
// the carrier's nose, or the player's heading for freestanding objects.
bool surface(Vector3 hit, Vector3 normal, Vector3 forward, Pose& out) {
    if (!sane(hit) || !normalize(normal)) return false;
    Vector3 x = cross(forward, normal);
    if (dot(x, x) < .01f)
        x = cross(std::abs(normal.z) < .9f ? vec(0, 0, 1) : vec(0, 1, 0), normal);
    if (!normalize(x)) return false;
    out = {hit, columns(x, cross(normal, x), normal)};
    return true;
}
Pose support(Pose face, const Box& box) {
    // Props often have an off-centre origin. Put the middle of the *base*
    // at the hit point, not the model pivot or the half-height of its AABB.
    const Vector3 base = vec((box.mn.x + box.mx.x) * .5f, (box.mn.y + box.mx.y) * .5f, box.mn.z - .012f);
    face.pos = sub(face.pos, rotate(face.basis, base));
    return face;
}
void place(const Entity& object, const Pose& p) {
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(object, p.pos, FALSE, FALSE, FALSE, -1.f);
    setRotDeg(object, toDeg(p.basis));
}

bool valid(const Rec& r) {
    return r.spawned && r.key && exists(r.e) && game::modelOf(r.e) == r.key && ENTITY::IS_ENTITY_AN_OBJECT(r.e);
}
Rec* object(const Entity& e) {
    auto* r = find(e);
    return r && valid(*r) ? r : nullptr;
}
// Native references, model key and editor ID must all still match after a
// yield. Never adopt a mission prop, traffic vehicle or world object here.
struct Anchor {
    Entity e{};
    uint64_t key = 0;
    int id = 0;
    bool alive() const {
        if (!key || !exists(e) || game::modelOf(e) != key) return false;
        if (!id) return isVeh(e);
        const auto* r = object(e);
        return r && r->id == id;
    }
};
Anchor anchor(const Entity& e) {
    if (!exists(e)) return {};
    if (isVeh(e)) return {e, game::modelOf(e), 0};
    const auto* r = object(e);
    return r ? Anchor{e, r->key, r->id} : Anchor{};
}
bool acyclic(Entity child, Entity parent) {
    for (size_t depth = 0; parent.valid(); ++depth) {
        if (depth >= limit || child == parent || !exists(parent)) return false;
        const auto* r = find(parent);
        parent = r && r->att.valid() ? r->att : carrierOf(parent);
    }
    return true;
}
struct Step {
    enum Kind { Spawn, Weld, Freeze, Collision } kind;
    int id = 0;
    Entity e{};
    bool frozen = false, collision = true, solid = false, hit = false;
    Anchor parent{};
    Pose before{};
};
std::vector<Step> history;
void remember(Step edit) {
    if (history.size() >= maxUndo) history.erase(history.begin());
    history.push_back(edit);
}
Step snapshot(Rec& r, Step::Kind kind) {
    Step edit{kind, r.id, r.e, r.frozen, r.collision, r.solid, r.attCollision};
    if (r.att.valid()) {
        edit.parent = r.toolCarrier ? Anchor{r.att, r.toolCarrier, r.toolParentId} : anchor(r.att);
        // Never reinterpret a missing parent's local offsets as world coords.
        if (!edit.parent.e.valid()) edit.parent.e = r.att;
        edit.before = {r.attOff, fromDeg(r.attRot)};
    } else if (kind == Step::Weld && !pose(r.e, edit.before)) edit.id = 0;
    return edit;
}

// First try the game's own rigid attachment, which moves smoothly with
// rendering and suspension. If that native is missing or refuses the link,
// the editor's solid follower uses the exact same local transform.
void join(Rec& r, const Anchor& parent, const Pose& relative, bool solid = false, bool hit = false) {
    r.att = parent.e;
    r.attOff = relative.pos;
    r.attRot = toDeg(relative.basis);
    r.attCollision = hit;
    r.solid = solid;
    r.releaseFrames = 0;
    r.toolCarrier = parent.key;
    r.toolParentId = parent.id;
    applyAttach(r);
    if (!r.solid && !ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(r.e, r.att)) {
        r.solid = true;
        applyAttach(r);
    }
    g_pagesDirty = true;
}
bool held(const Rec& r) { return g_grabbing && g_grabE == r.e; }
bool erase(Rec& r) {
    if (held(r) || !valid(r)) return false;
    const Entity past = r.e;
    if (r.att.valid()) detach(r, false);
    for (auto& child : g_db)
        if (child.att == past && child.toolCarrier && valid(child)) detach(child, false);
    Entity e = past;
    if (!game::deleteEntity(e)) return false;
    prune();
    return true;
}
} // namespace

std::vector<Prop> catalog() {
    if (!g_listsGen) loadLists();
    std::vector<Prop> rows;
    rows.reserve(g_objNames.size());
    for (const auto& cat : g_groups[kObject])
        for (const auto& item : cat.items) rows.push_back({item.key, item.name, cat.name});
    return rows;
}
bool owned(const Entity& e) { return object(e) != nullptr; }
bool attached(const Entity& e) {
    const auto* r = object(e);
    return r && r->att.valid() && exists(r->att);
}
size_t count() {
    size_t n = 0;
    for (const auto& r : g_db) if (r.toolMade && valid(r)) ++n;
    return n;
}
void stop() {
    ++ticket;
    loading = false;
}

bool spawn(uint64_t key, Vector3 hit, Vector3 normal, Entity parent, bool frozen) {
    if (!g_listsGen) loadLists();
    if (loading || !key || !g_objNames.count(key) || !game::modelValid(key)
        || game::modelIsVehicle(key) || game::modelIsPed(key)) return false;
    if (count() >= limit) {
        util::notify("Toolgun: prop limit reached");
        return false;
    }
    const Ped me = game::me();
    if (!exists(me)) return false;
    Anchor mount{};
    Pose face;
    if (parent.valid()) {
        Pose host;
        mount = anchor(parent);
        if (!mount.alive() || !pose(parent, host)) return false;
        const M3 inv = transposeM(host.basis);
        if (!surface(rotate(inv, sub(hit, host.pos)), rotate(inv, normal), vec(0, 1, 0), face)) return false;
    } else {
        Pose player;
        if (!pose(me, player) || !surface(hit, normal, column(player.basis, 1), face)) return false;
    }
    const uint64_t request = ++ticket;
    loading = true;
    const bool queued = jobs::post("Placing prop", [=]() {
        if (request != ticket) return;
        struct Finish {
            uint64_t request, key;
            ~Finish() {
                game::releaseModel(key);
                if (ticket == request) loading = false;
            }
        } finish{request, key};
        const auto current = [=] {
            return request == ticket && me == game::me() && exists(me) && (!parent.valid() || mount.alive());
        };
        // No Rec*, model string or borrowed menu reference survives either
        // yield. Re-read the parent both after streaming and after creation.
        const bool ready = game::loadModel(key, 3500);
        if (!current()) return;
        if (!ready) return util::notify("Toolgun: prop unavailable");
        const Pose relative = support(face, dims(key));
        Pose host{};
        if (!sane(relative.pos) || (parent.valid() && !pose(parent, host))) return;
        const Pose first = parent.valid() ? world(host, relative) : relative;
        if (!sane(first.pos)) return;
        Object ob{};
        if (!game::createObject(key, first.pos, &ob) || !exists(ob)) {
            if (request == ticket) util::notify("Toolgun: prop unavailable");
            return;
        }
        if (game::modelOf(ob) != key || !ENTITY::IS_ENTITY_AN_OBJECT(ob) || find(ob)) return;
        if (!current() || (parent.valid() && (!pose(parent, host) || !acyclic(ob, parent)))) {
            game::deleteEntity(ob);
            return;
        }
        auto& r = adopt(ob, true, true);
        r.toolMade = true;
        const Pose finishAt = parent.valid() ? world(host, relative) : relative;
        place(ob, finishAt);
        if (parent.valid()) {
            r.frozen = false;
            join(r, mount, relative);
        } else setSpoonerFrozen(r, frozen);
        select(ob);
        remember(snapshot(r, Step::Spawn));
    });
    if (!queued) loading = false;
    return queued;
}

bool weld(const Entity& prop, const Entity& parent, Vector3 hit, Vector3 normal, bool snap) {
    auto* r = object(prop);
    const auto mount = anchor(parent);
    if (!r || held(*r) || !mount.alive() || !acyclic(prop, parent)) return false;
    Pose host, source;
    if (!pose(parent, host) || !pose(prop, source)) return false;
    Pose relative = local(host, source);
    if (snap) {
        const M3 inv = transposeM(host.basis);
        Pose face;
        if (!surface(rotate(inv, sub(hit, host.pos)), rotate(inv, normal), vec(0, 1, 0), face)) return false;
        relative = support(face, dims(r->key));
    }
    if (!sane(relative.pos)) return false;
    const auto step = snapshot(*r, Step::Weld);
    if (!step.id) return false;
    if (r->att.valid()) detach(*r, false);
    if (snap) place(prop, world(host, relative));
    join(*r, mount, relative);
    remember(step);
    return true;
}
bool detachProp(const Entity& prop) {
    auto* r = object(prop);
    if (!r || held(*r) || !r->att.valid()) return false;
    remember(snapshot(*r, Step::Weld));
    detach(*r, false);
    return true;
}
bool keepFrozen(const Entity& prop) {
    auto* r = object(prop);
    if (!r || held(*r) || r->att.valid()) return false;
    if (!r->frozen) {
        remember(snapshot(*r, Step::Freeze));
        setSpoonerFrozen(*r, true);
        g_pagesDirty = true;
    }
    return true;
}
bool freeze(const Entity& prop) {
    auto* r = object(prop);
    if (!r || held(*r) || r->att.valid()) return false;
    remember(snapshot(*r, Step::Freeze));
    setSpoonerFrozen(*r, !r->frozen);
    g_pagesDirty = true;
    return true;
}
bool collision(const Entity& prop) {
    auto* r = object(prop);
    if (!r || held(*r)) return false;
    remember(snapshot(*r, Step::Collision));
    if (r->att.valid()) {
        r->attCollision = !r->attCollision;
        // The native attachment skips contact on many ports. Use the
        // physical follower to hit traffic, never to hit the carrier.
        if (r->attCollision) r->solid = true;
        applyAttach(*r);
    } else {
        r->collision = !r->collision;
        ENTITY::SET_ENTITY_COLLISION(prop, r->collision ? TRUE : FALSE, TRUE, FALSE);
    }
    g_pagesDirty = true;
    return true;
}
bool remove(const Entity& prop) {
    auto* r = object(prop);
    return r && erase(*r);
}
bool undo() {
    if (loading) { stop(); return true; }
    while (!history.empty()) {
        const auto step = history.back();
        history.pop_back();
        auto* r = object(step.e);
        if (!r || r->id != step.id || held(*r)) continue;
        if (step.kind == Step::Spawn) return erase(*r);
        if (step.kind == Step::Freeze) {
            if (r->att.valid()) continue;
            setSpoonerFrozen(*r, step.frozen);
        } else if (step.kind == Step::Collision) {
            if (r->att.valid()) {
                if (r->att != step.parent.e || !step.parent.alive()) continue;
                r->attCollision = step.hit;
                r->solid = step.solid;
                applyAttach(*r);
            } else {
                if (step.parent.e.valid()) continue;
                r->collision = step.collision;
                ENTITY::SET_ENTITY_COLLISION(r->e, r->collision ? TRUE : FALSE, TRUE, FALSE);
            }
        } else {
            if (r->att.valid()) detach(*r, false);
            if (step.parent.alive() && acyclic(step.e, step.parent.e))
                join(*r, step.parent, step.before, step.solid, step.hit);
            else if (!step.parent.e.valid()) {
                place(r->e, step.before);
                setSpoonerFrozen(*r, step.frozen);
            }
        }
        g_pagesDirty = true;
        return true;
    }
    return false;
}
void clear() {
    stop();
    history.clear();
    std::vector<Entity> gone;
    for (const auto& r : g_db) if (r.toolMade) gone.push_back(r.e);
    for (const auto& e : gone) remove(e);
}

static bool liveWeld(Rec& r) {
    if (!r.toolCarrier) return false;
    if (valid(r)) return true;
    // Do not write to a recycled handle, including during module shutdown.
    r.att = {};
    r.toolCarrier = 0;
    r.toolParentId = 0;
    r.toolMade = r.spawned = false;
    return false;
}
// Module shutdown is distinct from holstering. Release both native welds
// and solid followers. Keep the scene and let Undo restore valid links.
void releaseWelds() {
    for (auto& r : g_db) {
        if (!liveWeld(r)) continue;
        remember(snapshot(r, Step::Weld));
        detach(r, false);
    }
}
// Runs on the editor tick, even after holstering the tool or entering a car.
void maintain() {
    for (auto& r : g_db) {
        if (!liveWeld(r)) continue;
        const Anchor parent{r.att, r.toolCarrier, r.toolParentId};
        if (!parent.alive()) {
            detach(r, false);
            continue;
        }
        if (!r.solid && !ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(r.e, r.att)) {
            r.solid = true;
            applyAttach(r);
        }
    }
}
} // namespace tool
