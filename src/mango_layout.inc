// Coordinates are screen fractions. Keep a draft until Select so repeating
// movement keys never touches the INI or triggers the selected menu action.
struct MenuDraft {
    bool active = false;
    float x = 0, y = 0;
    int zoom = 100, dock = -1;
    double zoomRepeat = 0;
} draft;

struct MenuBounds {
    float x, y, scale, rightmost, bottommost;
    int rows;
    float warningH;
};
MenuBounds bounds(const Frame& f) {
    const auto& page = get(f.menu);
    const int count = std::max(1, int(page.items.size()));
    const bool vitals = g_nav.size()==1 || page.image=="player";
    const bool hints = settings.showHints || draft.active;
    const float row = std::max(th::RowH,.001f);
    // Keep warnings out of the list so a late plugin never shifts a selected action.
    const float warningH = instance::menuConflict() && (f.menu==0 || page.image=="menu_settings")
        ? th::TextSmall * 3.4f : 0.f;
    const float top = th::BannerH + th::TitleH + th::CrumbH * (vitals ? 1.72f : 1.f) + warningH;
    const int lines = draft.active ? 2 : settings.fullHelp ? 5 : 2;
    const float desc = page.image=="mango_credits" ? 0.f : PY(12) + th::TextDesc * 1.38f * lines;
    const float fixed = top + desc + (hints ? th::FooterRowH * 2.f + PY(4) : PY(2));
    const float zoom = .01f * float(draft.active ? draft.zoom : settings.zoom);
    const float scale = std::min(zoom, .98f / (fixed + row * std::min(count,4)));
    const int cap = std::clamp(int((.98f / scale - fixed) / row), 1, th::MaxVisible);
    const float height = (fixed + th::RowH * std::min(count,cap)) * scale;
    const float xmax = 1.f - .006f - settings.width * scale, ymax = std::max(.006f, .994f - height);
    return {std::clamp(draft.active ? draft.x : settings.x, .006f, xmax),
            std::clamp(draft.active ? draft.y : settings.y, .006f, ymax),scale,xmax,ymax,cap,warningH};
}
int visibleLimit() { return g_nav.empty() ? th::MaxVisible : bounds(g_nav.back()).rows; }
