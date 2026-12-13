// Visual cleanup is intentionally independent of health, money and story flags.
namespace {
void applyCare(const Ped& p, bool dirt, bool sweat, bool face, bool dry) {
    if (dirt) {
        if (game::nativeOk(0x597BAD5A9A7A26AAull)) PED::CLEAR_PED_ENV_DIRT(p);
        if (game::nativeOk(0x5A5BA7E8701DD98Aull)) PED::CLEAR_PED_BLOOD_DAMAGE(p);
    }
    if (sweat && game::nativeOk(0xA69C82E0D84FBFA0ull)) PED::SET_PED_SWEAT(p, 0.f);
    if (dry && game::nativeOk(0x255BC181638DF889ull)) PED::CLEAR_PED_WETNESS(p);
    if (face && game::nativeOk(0xE114E7D08D9DA933ull) &&
        game::nativeOk(0xB7CB1BED799F158Eull) && CAM::IS_GAMEPLAY_CAM_RENDERING())
        PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(p);
}

void freshenUp() {
    const Ped p = game::me();
    if (!game::exists(p)) return util::notify("Player unavailable.");
    applyCare(p, true, true, true, true);
    PED::_RESTORE_PED_STAMINA(p, 100.f);
    util::toast("Freshened up.");
}
}  // namespace

int buildCare() {
    const int page = ui::create("Player Care", "mango_care");
    ui::get(page)
        .action("Freshen Up", "Clean up, dry off and restore stamina.", freshenUp)
        .toggle("No Dirt", &S.noDirt, "Clear dirt and blood.")
        .toggle("No Sweat", &S.noSweat, "Keep sweat off your skin.")
        .toggle("Stay Dry", &S.stayDry, "Remove wetness after rain or swimming.")
        .toggle("No Tired Face", &S.noTiredFace, "Clear facial idle overrides in gameplay.")
        .toggle("No Fatigue", &S.stamina, "Same switch as Infinite Stamina.").noSave();
    return page;
}
