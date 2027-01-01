// The offset rotation is kept in degrees as Euler angles in the game's rotation order 2 (yaw, then pitch, then roll:
// R = Rz * Rx * Ry), worked out from the entities' own axes so it's exact at any angle.
struct M3 { float m[3][3]; };
M3 axesOf(const Entity& e) {  // columns: the entity's right, forward, up in the world
    const Vector3 o = game::coords(e);
    const Vector3 c[3] = {sub(game::offset(e, 1.f, 0.f, 0.f), o), sub(game::offset(e, 0.f, 1.f, 0.f), o), sub(game::offset(e, 0.f, 0.f, 1.f), o)};
    M3 r;
    for (int j = 0; j < 3; ++j) {
        r.m[0][j] = c[j].x;
        r.m[1][j] = c[j].y;
        r.m[2][j] = c[j].z;
    }
    return r;
}
M3 mulM(const M3& a, const M3& b) {
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j];
    return r;
}
M3 transposeM(const M3& a) {
    M3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = a.m[j][i];
    return r;
}
M3 fromDeg(Vector3 d) {  // x pitch, y roll, z yaw
    const float k = 0.0174532925f;
    const float cx = std::cos(d.x * k), sx = std::sin(d.x * k), cy = std::cos(d.y * k), sy = std::sin(d.y * k),
                cz = std::cos(d.z * k), sz = std::sin(d.z * k);
    M3 r;
    r.m[0][0] = cz * cy - sz * sx * sy; r.m[0][1] = -sz * cx; r.m[0][2] = cz * sy + sz * sx * cy;
    r.m[1][0] = sz * cy + cz * sx * sy; r.m[1][1] = cz * cx;  r.m[1][2] = sz * sy - cz * sx * cy;
    r.m[2][0] = -cx * sy;               r.m[2][1] = sx;       r.m[2][2] = cx * cy;
    return r;
}
Vector3 toDeg(const M3& r) {
    const float k = 57.2957795f;
    const float cx = std::sqrt(r.m[0][1] * r.m[0][1] + r.m[1][1] * r.m[1][1]);
    const float x = std::atan2(r.m[2][1], cx);
    // At a vertical pitch only the combined yaw/roll is observable. Preserve
    // the right axis instead of asking atan2 for two indeterminate angles.
    if (cx < .00001f)
        return vec(x * k, 0.f, std::atan2(r.m[1][0], r.m[0][0]) * k);
    return vec(x * k, std::atan2(-r.m[2][0], r.m[2][2]) * k, std::atan2(-r.m[0][1], r.m[1][1]) * k);
}
