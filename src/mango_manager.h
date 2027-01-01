#pragma once
#include <string>
#include <vector>

namespace ui {
struct Menu;
struct Item;
void replaceModuleRows(int id, std::vector<Item> rows);
}

namespace mango_manager {
// Order is shared with the desktop companion and manager.ini.
enum Module { Nextbots, Tools, Chaos, Playground, Powers, Parody, CJ, FavoritesWheel, SuperSpeed, DontStopDriving, Count };
bool enabled(Module module);
bool require(Module module);
// Shared by the legacy Controller and Quick Access rows and the profile switch.
void setWheelEnabled(bool active);
bool wheelSetting(bool legacy);
bool hasWheelProfile();
void build(int funPage, int quickPage, int workshopPage);
void addHomeLink(ui::Menu& home);
// The overlay can return to the gameplay controls of an enabled module.
void inGameControls(int id);
bool overlayRunning();  // A launched in-game session, not a pending focus request.
bool overlayOpen();
void idleBehindOverlay();
bool addDisabledShortcut(ui::Menu& menu, const std::string& page, const std::string& key);
void tick(double now);
}

namespace fun {
void disableModule(mango_manager::Module module);
void recoverSkin();
void stopSkin();
const char* skinIssue();
}
namespace mx { void cancelWheel(); void stopChaosModule(); void refreshModuleShortcuts(); }
namespace weapons { void reloadSavedLoadouts(); }
namespace vsaved { void afterManager(bool slotsChanged, bool favoritesChanged); }
