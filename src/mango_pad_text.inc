// Included at text entry and again after the drawing helpers in ui.cpp.
#ifndef MANGO_PAD_TEXT_RENDER
struct PadKeyboard {
    enum Result { Wait, Submit, Cancel };
    int row = 2, col = 0;
    bool caps = false;
    static constexpr int limit = 40;
    static constexpr int edges[] = {0, 2, 6, 8, 10};

    void reset() { *this = {}; }
    int action() const {
        return col < edges[1] ? 0 : col < edges[2] ? 1 : col < edges[3] ? 2 : 3;
    }
    char glyph(int r, int c) const {
        static constexpr char lower[][11] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.,"};
        static constexpr char upper[][11] = {"!2#45678()", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.,"};
        return caps ? upper[r][c] : lower[r][c];
    }
    void erase() const {
        auto& value = g_text.value;
        if (value.empty()) return;
        // Existing presets may already contain non-ASCII names.
        size_t pos = value.size() - 1;
        while (pos && (static_cast<unsigned char>(value[pos]) & 0xC0) == 0x80) --pos;
        value.resize(pos);
    }
    Result input() {
        if (g_btn[B_BACK].pressed) return Cancel;
        if (padTap(0x8000)) return Submit;
        if (padTap(0x4000)) { erase(); return Wait; }

        const int dy = int(g_btn[B_DOWN].fired) - int(g_btn[B_UP].fired);
        const int dx = int(g_btn[B_RIGHT].fired) - int(g_btn[B_LEFT].fired);
        // Keep the column when moving through a wide key such as Space.
        if (dy) row = (row + dy + 5) % 5;
        else if (dx) {
            if (row == 4) col = edges[(action() + dx + 4) % 4];
            else col = (col + dx + 10) % 10;
        }
        if (!g_btn[B_SELECT].pressed) return Wait;
        if (row == 4) {
            switch (action()) {
                case 0: caps = !caps; return Wait;
                case 2: erase(); return Wait;
                case 3: return Submit;
            }
        }
        if (g_text.value.size() < limit) g_text.value += row == 4 ? ' ' : glyph(row, col);
        return Wait;
    }
    void draw() const;
} padKeyboard;
#else
void PadKeyboard::draw() const {
    // Keep the keyboard in screen space, independent of custom menu size and docking.
    const float prior = menuScale;
    menuScale = 1.f;
    const float w = std::min(.94f, .74f / winAspect()), x = (1.f - w) * .5f;
    constexpr float h = .476f, y = (1.f - h) * .5f;
    const float margin = w * .03f, left = x + margin, width = w - 2 * margin;
    const float right = left + width, gap = w * .008f, unit = (width + gap) / 10;
    constexpr uint32_t white = 0xFAF8FFFF, muted = 0xCAC4D8FF, gold = 0xFFC368FF;
    rect(0, 0, 1, 1, 0x07040D78);
    rect(x, y, w, h, 0x14101FFA);
    hgrad(x, y, w, .003f, accent(), accent2());
    text(fit(g_text.prompt, width * .8f, .022f), left, y + .032f, .022f, white, 0);
    text(util::fmt("%d / %d", int(g_text.value.size()), limit), right, y + .032f,
         .016f, g_text.value.size() >= limit ? gold : muted, 2);

    rect(left, y + .058f, width, .052f, 0x080610FF);
    // Show the end of long edits and keep the caret in view.
    std::string tail = g_text.value;
    const float room = width - 2 * margin;
    if (estW(tail, .022f) > room) {
        size_t pos = 0;
        do {
            nextCp(g_text.value, pos);
            tail = "..." + g_text.value.substr(pos);
        } while (pos < g_text.value.size() && estW(tail, .022f) > room);
    }
    text(tail, left + .65f * margin, y + .084f, .022f, white, 0);
    if (std::fmod(util::now(), 1.) < .58)
        rect(left + .65f * margin + estW(tail, .022f), y + .072f, w * .0028f, .024f, gold);

    for (int r = 0; r < 5; ++r) {
        const bool actions = r == 4;
        const float top = y + .128f + r * .058f;
        for (int k = 0; k < (actions ? 4 : 10); ++k) {
            const int start = actions ? edges[k] : k;
            const int span = actions ? edges[k+1] - start : 1;
            const bool focus = r == row && col >= start && col < start + span;
            const float bx = left + start * unit, bw = unit * span - gap;
            rect(bx, top, bw, .051f, focus ? gold : actions ? 0x41314CFF : 0x2A2437FF);
            const char* labels[] = {caps ? "abc" : "ABC", "Space", "Erase", "Done"};
            const std::string label = actions ? fit(i18n::tr(labels[k]), bw - gap, .018f)
                                              : std::string(1, glyph(r, k));
            text(label, bx + bw * .5f, top + .0255f, actions ? .018f : .022f,
                 focus ? 0x161020FF : white, 1);
        }
    }
    const char* hints[] = {"Select", "Erase", "Done", "Cancel"};
    const int bits[] = {0x1000, 0x4000, 0x8000, 0x2000};
    for (int i = 0; i < 4; ++i) {
        const auto label = ui::padButtonName(bits[i]) + "  " + i18n::tr(hints[i]);
        text(fit(label, width * .245f, .0165f), left + width * (i + .5f) * .25f,
             y + .443f, .0165f, muted, 1);
    }
    menuScale = prior;
}
#endif
