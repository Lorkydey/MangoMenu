bool solidTo(const Rec& r) { return r.att.valid() && r.solid; }
// A hit hard enough breaks many props (a piece comes off, or it's torn loose), and what you see no longer follows the
// handle the Spooner moves: Solid attachments are unbreakable while attached.
void toughen(const Entity& e, bool on) {
    const BOOL t = on ? TRUE : FALSE;
    if (ENTITY::IS_ENTITY_AN_OBJECT(e)) {
        PHYSICS::SET_DISABLE_BREAKING(e, t);
        PHYSICS::SET_DISABLE_FRAG_DAMAGE(e, t);
    }
    ENTITY::SET_ENTITY_INVINCIBLE(e, t);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(e, on ? FALSE : TRUE);
}
void placeSolid(Rec& r) {
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(r.e, game::offset(r.att, r.attOff.x, r.attOff.y, r.attOff.z), FALSE, FALSE, FALSE, -1.0f);
    setRotDeg(r.e, toDeg(mulM(axesOf(r.att), fromDeg(r.attRot))));
}
void applyAttach(Rec& r) {
    if (r.solid) {
        if (ENTITY::IS_ENTITY_ATTACHED(r.e)) ENTITY::DETACH_ENTITY(r.e, FALSE, FALSE);
        if (r.toolCarrier && r.attCollision) {
            // Suppress contact immediately, even when called by the worker
            // after the normal follow pass ran for this frame.
            ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.e, r.att, TRUE);
            ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.att, r.e, TRUE);
        }
        ENTITY::FREEZE_ENTITY_POSITION(r.e, g_solidStyle == 0 ? TRUE : FALSE);
        ENTITY::SET_ENTITY_HAS_GRAVITY(r.e, g_solidStyle == 0 ? TRUE : FALSE);
        ENTITY::SET_ENTITY_COLLISION(r.e, r.attCollision ? TRUE : FALSE, TRUE, FALSE);
        toughen(r.e, true);
        r.haveCarrierWas = false;
        placeSolid(r);
        return;
    }
    toughen(r.e, r.toolCarrier != 0);
    ENTITY::SET_ENTITY_HAS_GRAVITY(r.e, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(r.e, FALSE);
    if (r.toolCarrier) ENTITY::SET_ENTITY_COLLISION(r.e, r.collision ? TRUE : FALSE, TRUE, FALSE);
    const Vector3 rot = vec(degToEnt(r.attRot.x), degToEnt(r.attRot.y), degToEnt(r.attRot.z));
    ENTITY::ATTACH_ENTITY_TO_ENTITY(r.e, r.att, 0, r.attOff, rot, FALSE, FALSE, r.attCollision ? TRUE : FALSE, FALSE, 2);
}
// Every frame: Solid attachments follow their vehicle (and keep out of its way).
void followSolid(float dt) {
    static int told = 0;  // what went wrong, a few times, for the log
    // A prop may be bolted to a second prop spawned later. Bring the
    // carrier up to date first or its children lag an entire frame per link.
    static std::vector<unsigned char> visited;
    visited.assign(g_db.size(), 0);
    const auto visit = [&](auto&& self, Rec& r, int depth) -> void {
        if (!solidTo(r) || (g_grabbing && g_grabE == r.e) || depth > 64) return;
        auto& seen = visited[size_t(&r - g_db.data())];
        if (seen) return;
        seen = 1;
        if (r.toolParentId) {
            Rec* carrier = find(r.att);
            if (!carrier || carrier->id != r.toolParentId) return;
            self(self, *carrier, depth + 1);
        }
        if (!exists(r.att) || !exists(r.e)) {
            if (told < 4) { ++told; util::log("spooner: %s: %s", r.name.c_str(), exists(r.e) ? "the vehicle it was on is gone" : "gone while attached"); }
            if (!exists(r.att)) { r.att = Entity{}; g_pagesDirty = true; }
            return;
        }
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.e, r.att, TRUE);
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.att, r.e, TRUE);
        // A welded child should never push the vehicle at the root of a
        // stack, even if its own collision with outside traffic is enabled.
        if (r.toolParentId && r.attCollision) {
            Rec* parent = find(r.att);
            for (int i = 0; i < 64 && parent && parent->att.valid(); ++i) {
                ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.e, parent->att, TRUE);
                ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(parent->att, r.e, TRUE);
                parent = parent->toolParentId ? find(parent->att) : nullptr;
            }
        }
        const Vector3 cp = r.toolCarrier ? game::offset(r.att, r.attOff.x, r.attOff.y, r.attOff.z) : game::coords(r.att);
        Vector3 vel = vec(0.f, 0.f, 0.f);
        if (r.haveCarrierWas && dt > 0.0005f) vel = mul(sub(cp, r.carrierWas), 1.f / dt);  // no GET_ENTITY_VELOCITY in the SDK
        if (len(vel) > 150.f) vel = vec(0.f, 0.f, 0.f);  // a teleport, not a speed
        r.carrierWas = cp;
        r.haveCarrierWas = true;
        if (g_solidStyle == 0) {
            ENTITY::FREEZE_ENTITY_POSITION(r.e, TRUE);  // a hit can unfreeze it
            placeSolid(r);
        } else {
            ENTITY::FREEZE_ENTITY_POSITION(r.e, FALSE);
            placeSolid(r);
            ENTITY::SET_ENTITY_VELOCITY(r.e, vel);
            ENTITY::SET_ENTITY_ANGULAR_VELOCITY(r.e, vec(0.f, 0.f, 0.f));
        }
    };
    for (auto& r : g_db) visit(visit, r, 0);
}
// What e is on: the game's attachment, or a Solid one.
Entity carrierOf(const Entity& e) {
    if (const Rec* r = find(e))
        if (solidTo(*r)) return r->att;
    return ENTITY::IS_ENTITY_ATTACHED(e) ? ENTITY::GET_ENTITY_ATTACHED_TO(e) : Entity{};
}
void attach(Rec& r, const Entity& veh) {
    if (!exists(veh) || veh == r.e) return util::notify("Point at another vehicle first");
    int depth = 0;  // no loops: a vehicle can't go on something that's (through others) already on it
    for (Entity up = veh; up.valid() && exists(up) && depth < 32; up = carrierOf(up), ++depth)
        if (up == r.e) return util::notify("%s is attached to %s: detach it first", nameOf(game::modelOf(veh)).c_str(), r.name.c_str());
    if (r.toolCarrier) detach(r, false);
    r.attOff = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(veh, game::coords(r.e));
    r.attRot = toDeg(mulM(transposeM(axesOf(veh)), axesOf(r.e)));
    r.att = veh;
    r.solid = g_solidDefault;
    applyAttach(r);
    const bool on = r.solid || ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(r.e, veh) != FALSE;
    if (on) util::notify("Attached %s to %s%s", r.name.c_str(), nameOf(game::modelOf(veh)).c_str(), r.solid ? i18n::tr(" (solid)").c_str() : "");
    else util::notify("The game didn't attach %s", r.name.c_str());
    g_pagesDirty = true;
}
void detach(Rec& r, bool announce) {
    if (!r.att.valid()) return;
    if (ENTITY::IS_ENTITY_ATTACHED(r.e)) ENTITY::DETACH_ENTITY(r.e, TRUE, r.collision ? TRUE : FALSE);
    if (r.solid || r.toolCarrier) {
        toughen(r.e, false);
        ENTITY::SET_ENTITY_HAS_GRAVITY(r.e, TRUE);
        ENTITY::SET_ENTITY_COLLISION(r.e, r.collision ? TRUE : FALSE, TRUE, FALSE);
        if (!r.toolCarrier && exists(r.att)) ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(r.e, r.att, FALSE);
    }
    r.toolCarrier = 0;
    r.toolParentId = 0;
    r.att = Entity{};
    ENTITY::FREEZE_ENTITY_POSITION(r.e, r.frozen ? TRUE : FALSE);
    g_pagesDirty = true;
    if (announce) util::notify("Detached %s", r.name.c_str());
}
