void editFrame(double now, float dt) {
    if (g_nav.empty() || g_btn[B_BACK].pressed || keyPressed(VK_ESCAPE)) {
        draft.active = false;
        g_keepAllUntil = now + .15;
        return;
    }
    if (g_btn[B_SELECT].pressed) {
        settings.x = draft.x;
        settings.y = draft.y;
        settings.zoom = draft.zoom;
        draft.active = false;
        settingsm::save();
        return;
    }
    if (keyPressed(VK_HOME) || padTap(0x8000)) {
        draft = {true, .027f, .055f, 100};
        return;
    }
    const bool up = keyPressed(VK_PRIOR) || padTap(kPadRT), down = keyPressed(VK_NEXT) || padTap(kPadLT);
    const bool enlarge=keyDown(VK_PRIOR) || padHeld(kPadRT);
    if (up || down || (now >= draft.zoomRepeat && (enlarge || keyDown(VK_NEXT) || padHeld(kPadLT)))) {
        draft.zoom = std::clamp(draft.zoom + ((up || enlarge) ? 5 : -5), 75, 150);
        draft.zoomRepeat = now + (up || down ? .28 : .09);
        g_snap = true;
    }
    const MenuBounds b = bounds(g_nav.back());
    if (keyPressed(VK_TAB) || padTap(0x4000)) {
        draft.dock = (draft.dock + 1) % 5;
        draft.x = draft.dock == 4 ? (b.rightmost + .006f)*.5f : draft.dock==1 || draft.dock==2 ? 1.f : .006f;
        draft.y = draft.dock == 4 ? (b.bottommost + .006f)*.5f : draft.dock==2 || draft.dock==3 ? 1.f : .006f;
        return;
    }
    // A tap moves by 8 px (Shift: 1 px). Holding is time based, even at 20 FPS.
    const bool fine = (modsNow() & kModShift) != 0 || padHeld(0x0100);
    auto delta = [&](Btn key) {
        const BtnState& b = g_btn[key];
        if (b.pressed) return fine ? 1.f : 8.f;
        if (!b.down || now - b.downAt < .16) return 0.f;
        return std::min(.075f, dt) * (fine ? 70.f : 860.f);
    };
    float dx = delta(B_RIGHT) - delta(B_LEFT), dy = delta(B_DOWN) - delta(B_UP);
    if (dx) draft.x = std::clamp(b.x + PX(dx), .006f, b.rightmost);
    if (dy) draft.y = std::clamp(b.y + PY(dy), .006f, b.bottommost);
}
