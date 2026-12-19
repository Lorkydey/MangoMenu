#pragma once
#include "kerosene.h"
namespace mx {
using File=util::Ini;
void pack(File f,std::string type,std::string name);
inline bool safeName(std::string text){
 return !text.empty()&&text.size()<=80&&text.find_first_of("\r\n\t|")==text.npos&&text.front()!='#'&&text.front()!=';';
}
}
namespace vsaved {void exportRows(ui::Menu&);bool importCar(const util::Ini&);}
namespace weapons {void exportRows(ui::Menu&);bool importSet(const util::Ini&);}
namespace wardrobe {void exportRows(ui::Menu&);bool importLook(const util::Ini&);}
namespace spooner {void exportRows(ui::Menu&);bool importScene(const util::Ini&);}
namespace vshop {bool known(uint32_t,uint32_t);}

namespace weapons {std::string cover(uint32_t);}
