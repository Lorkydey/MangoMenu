// Fake ViceHook only. The test target has its own disposable data directory.
#include "../src/hit_watch.h"
#include "../src/punch_rules.h"

static void checkUpstreamFixes() {
    for (int fps : {10, 15, 30, 60, 120}) {
        hits::Watch impact, stop;
        int repairs = 0;
        for (int f = 0; f <= 3 * fps; ++f) {
            double sec = double(f) / fps;
            const float decel = float(15. * sec);
            assert(!stop.frame(std::max(0.f, 24.f - decel), sec));
            if (impact.frame(sec < .5 ? 30.f : sec < .8 ? 12.f : 0.f, sec)) {
                assert(sec >= 1.55);
                ++repairs;
            }
        }
        assert(repairs == 1);
    }
    hits::Watch car;
    assert(!car.frame(30.f, 0.) && !car.frame(0.f, 2.) && !car.frame(0.f, 3.));
    assert(!car.frame(20.f, 4.));
    car.ignoreNextDrop();
    assert(!car.frame(0.f, 4.01) && !car.frame(0.f, 5.));
    assert(!car.frame(25.f, 6.) && !car.frame(0.f, 6.1));
    car.reset();
    assert(!car.frame(0.f, 7.));
    puts("PASS Auto Repair detects repeated impacts once, ignores braking, loading and vehicle changes");

    punch::Sample prev{}, cur{};
    prev.hp = 100;
    cur.hp = 80;
    cur.v.player = true;
    auto hit = [&](bool melee, bool target, bool nearBody, bool shot, punch::Travel mode = punch::Travel::Foot) {
        return punch::landed(&prev, cur, false, melee, target, nearBody, shot, 1., mode);
    };
    assert(hit(true, false, true, false));
    assert(!hit(true, true, true, true) && !hit(true, true, false, false));
    assert(!hit(false, true, true, false) && !hit(false, false, true, false));
    assert(hit(false, false, true, false, punch::Travel::Bike));
    cur.v.downed = true;
    assert(hit(true, true, true, false));
    prev.v.player = true;
    assert(!hit(true, true, true, false) && !hit(true, true, true, false, punch::Travel::Bike));
    cur.v.downed = false;
    prev.v.downed = true;
    assert(!hit(true, true, true, false));
    prev.v = {};
    cur.hp = prev.hp;
    cur.lightStrike = true;
    assert(hit(true, true, true, false));
    puts("PASS Super Punch rejects stale shots and grounded targets, accepts fresh hits, slaps and bike kicks");

    const auto path = util::dataDir() + L"bookmarks.txt";
    assert(!util::fileExists(path));
    assert(util::writeFile(path, "# Name|x|y|z|heading\n#Pier| 10 | -4.5|0|1\nMarina|1|2|3\n"
                                  "invalid|3.5a|1|2\nbad|nan|2|3\nempty||0|0\nbad heading|0|0|0|inf\n"));
    bookmarks::load();
    const auto spots = bookmarks::list();
    assert(spots.size() == 2 && spots[0].name == "#Pier" && spots[0].pos.y == -4.5f);
    const int page = mangoTarget(mangoTarget(mangoTarget(0, "World"), "Teleport"), "Saved Locations");
    assert(page > 0);
    ui::push(page);
    auto selectSpot = [page](const char* name) {
        auto item = named(page, name);
        item.fn();
        ui::push(item.target);
        return named(item.target, "Delete").fn;
    };
    selectSpot("#Pier")();
    ui::pop();
    auto removeSpot = selectSpot("Marina");
    removeSpot();
    assert(bookmarks::list().size() == 2);
    removeSpot();
    assert(ui::currentMenu() == page);
    ui::pop();
    bookmarks::load();
    assert(bookmarks::list().size() == 1 && bookmarks::list().front().name == "#Pier");
    assert(DeleteFileW(path.c_str()));
    bookmarks::load();
    puts("PASS bookmarks keep # names, reject corrupt coordinates and confirm deletion for the selected spot only");
}
