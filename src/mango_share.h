#pragma once
#include "kerosene.h"
namespace mx {
using File=util::Ini;
void playOverlayKit(DWORD processId);
bool canUndoEquippedKit();
bool undoEquippedKit();
// Quick Equip references Workshop files by leaf name, not titles or paths.
bool quickEquip(const std::string& filename);
bool quickPackPinned(const std::string& filename);
int quickPackSlot(const std::string& filename);
bool pinQuickPack(const std::string& filename,bool pinned);
int quickEquipMenu();
std::string quickPackTitle(const std::string& filename);
inline bool quickPackName(const std::string& filename){
 if(filename.empty()||filename.size()>1020||filename.front()=='.'||filename.front()==' '||
    filename.find_first_of("\\/:*?\"<>|")!=filename.npos)return false;
 for(unsigned char c:filename)if(c<32 || c==127)return false;
 const auto name=util::lower(filename);
 const auto stem=util::trim(name.substr(0,name.find('.')));
 if(stem.empty() || stem=="con" || stem=="prn" || stem=="aux" || stem=="nul" ||
    stem=="conin$" || stem=="conout$" ||
    (stem.size()==4 && (stem.substr(0,3)=="com" || stem.substr(0,3)=="lpt") &&
     stem[3]>='0' && stem[3]<='9'))return false;
 return (name.size()>6&&name.compare(name.size()-6,6,".mango")==0) ||
        (name.size()>8&&name.rfind("kit_",0)==0&&name.compare(name.size()-4,4,".kit")==0);
}
void pack(File f,std::string type,std::string name);
inline bool safeName(std::string text){
 return !text.empty()&&text.size()<=80&&text.find_first_of("\r\n\t|")==text.npos&&text.front()!='#'&&text.front()!=';';
}
}
namespace vsaved {void exportRows(ui::Menu&);bool importCar(const util::Ini&);
    bool packReady(const util::Ini&); bool applyPack(const util::Ini&); int packState(); bool undoPack();
}
namespace weapons {void exportRows(ui::Menu&);bool importSet(const util::Ini&);
    bool packReady(const util::Ini&); bool applyPack(const util::Ini&); int packState(); bool beginPackUndo(); bool undoPack();
}
namespace wardrobe {void exportRows(ui::Menu&);bool importLook(const util::Ini&);
    bool packReady(const util::Ini&); bool applyPack(const util::Ini&); int packState(); bool beginPackUndo(); bool undoPack();
}
namespace spooner {void exportRows(ui::Menu&);bool importScene(const util::Ini&);}
namespace vshop {bool known(uint32_t,uint32_t);}

namespace weapons {std::string cover(uint32_t);}
