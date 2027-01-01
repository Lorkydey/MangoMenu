// Pack Studio: a MANGO2 set is a selection of up to three data-only presets.
// Both the overlay handoff and a pack on disk use the same decoder and preflight.
struct GameKit {
 std::string title,author;
 File look,guns,car;
 bool hasLook()const{return !look.kv.empty();}
 bool hasGuns()const{return !guns.kv.empty();}
 bool hasCar()const{return !car.kv.empty();}
};
bool parseKit(const std::string& raw,GameKit& result){
 if(raw.empty()||raw.size()>131072||raw.find('\0')!=raw.npos)return false;
 GameKit out;
 File item;std::set<std::string> seen;
 int section=0,count=0;
 auto commit=[&]{
  if(!section){
   if(item.kv.size()!=4||item.get("format")!="MANGO2")return false;
   out.title=item.get("title");out.author=item.get("author");
   const auto number=item.get("count");
   if(!safeName(out.title)||!safeName(out.author)||(number!="2"&&number!="3"))return false;
   count=number[0]-'0';
  }else{
   const auto type=item.get("type");
   auto* slot=type=="look"?&out.look:type=="guns"?&out.guns:type=="car"?&out.car:nullptr;
   if(!slot||!slot->kv.empty()||!valid(item))return false;
   *slot=std::move(item);
  }
  item={};seen.clear();return true;
 };
 for(auto line:util::split(raw,'\n')){
  if(line.size()>60001)return false;
  line=util::trim(line);
  if(line.empty()||line[0]=='#'||line[0]==';')continue;
  if(line=="---"){
   if(!commit()||++section>count)return false;
   continue;
  }
  const auto eq=line.find('=');
  if(!eq||eq==line.npos||eq>48||item.kv.size()>=64||line.find('\r')!=line.npos)return false;
  auto key=line.substr(0,eq);
  if(!seen.insert(util::lower(key)).second)return false;
  item.kv.emplace_back(key,line.substr(eq+1));
 }
 if(section<2||section!=count||!commit())return false;
 result=std::move(out);return true;
}
bool readKit(const std::wstring& path,GameKit& kit,bool consume=false,bool* collection=nullptr,std::string* original=nullptr){
 const DWORD attr=GetFileAttributesW(folder().c_str());
 if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
 HANDLE file=CreateFileW(path.c_str(),GENERIC_READ|(consume?DELETE:0),FILE_SHARE_READ,nullptr,OPEN_EXISTING,
    FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 BY_HANDLE_FILE_INFORMATION info{};
 bool ok=GetFileInformationByHandle(file,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
   !info.nFileSizeHigh&&info.nFileSizeLow>0&&info.nFileSizeLow<=131072&&(!consume||info.nNumberOfLinks==1);
 std::string bytes;
 if(ok){
  bytes.resize(info.nFileSizeLow);
  DWORD n=0;
  ok=ReadFile(file,bytes.data(),info.nFileSizeLow,&n,nullptr)&&n==info.nFileSizeLow;
  if(ok&&consume){
   FILE_DISPOSITION_INFO del{TRUE};
   ok=SetFileInformationByHandle(file,FileDispositionInfo,&del,sizeof(del))!=0;
  }
 }
 CloseHandle(file);
 if(!ok)return false;
 if(collection){
  *collection=bytes.find("format=MANGO2")!=bytes.npos;
  if(!*collection)return false;
 }
 if(!parseKit(bytes,kit))return false;
 if(original)*original=std::move(bytes);
 return true;
}
enum class Part { Look,Guns,Car,Done };
struct KitTask {
 GameKit kit;
 Part part=Part::Done;
 bool started=false;
 double until=0;
 uint32_t actor=0;
 bool undo=false,checkpoint=false;
} task;
void kitFail(){
 const char* message=task.part==Part::Look?"Outfit not confirmed":task.part==Part::Guns?"Loadout not confirmed":"Vehicle not confirmed";
 task={};util::notify("%s",i18n::tr(message).c_str());
}
void startKit(const GameKit& kit){
 if(task.part!=Part::Done||jobs::busy()||jobs::queued())return util::notify("Wait for the current action to finish");
 if(game::vehicle().valid())return util::notify("Stand on foot in free roam");
 if(kit.hasLook()&&!wardrobe::packReady(kit.look))return util::notify("Check the character and outfit before equipping");
 if(kit.hasGuns()&&!weapons::packReady(kit.guns))return util::notify("Check weapons and attachments");
 if(kit.hasCar()&&!vsaved::packReady(kit.car))return util::notify("Check vehicle and parts");
 task={kit,Part::Look,false,util::now()+15.,game::originalCharacter()};
 ui::close();
 util::notify("Equipping %s",kit.title.c_str());
}
// One session-only checkpoint. Each service captures its own live state,
// never file-supplied "undo" values. Retain incomplete work for a retry.
struct UndoKit {
 uint32_t actor=0;
 bool look=false,guns=false,car=false;
 bool any()const{return look||guns||car;}
 bool& at(Part p){return p==Part::Look?look:p==Part::Guns?guns:car;}
} previousKit;
bool rollbackReady(){
 return previousKit.any() && task.part==Part::Done &&
        (!previousKit.actor || previousKit.actor==game::originalCharacter());
}
bool rollbackKit(){
 if(!rollbackReady() || jobs::busy() || jobs::queued()){
  util::notify("Wait for the current action to finish");return false;
 }
 if(game::vehicle().valid()){util::notify("Stand on foot in free roam");return false;}
 task={{},Part::Look,false,util::now()+15.,previousKit.actor,true};
 ui::close();
 util::notify("Undo equipped pack");
 return true;
}
void finishKit(){
 if(task.undo)util::notify("Previous setup restored");
 else util::notify("Equipped %s",task.kit.title.c_str());
 task={};
}
void tickKit(double now){
 if(task.part==Part::Done)return;
 const auto& kit=task.kit;
 if(task.part==Part::Look && !(task.undo?previousKit.look:kit.hasLook()))task.part=Part::Guns;
 if(task.part==Part::Guns && !(task.undo?previousKit.guns:kit.hasGuns()))task.part=Part::Car;
 if(task.part==Part::Car && !(task.undo?previousKit.car:kit.hasCar()))task.part=Part::Done;
 if(task.part==Part::Done)return finishKit();
 if(now>=task.until||(task.actor&&task.actor!=game::originalCharacter()))return kitFail();
 if(!task.started){
  if(jobs::busy()||jobs::queued())return;
  if(game::vehicle().valid())return kitFail();
  if(task.undo){
   task.started=task.part==Part::Look?wardrobe::undoPack():
    task.part==Part::Guns?weapons::undoPack():vsaved::undoPack();
  }else{
   if(!task.checkpoint){
    previousKit={task.actor};
    task.checkpoint=true;
   }
   task.started=task.part==Part::Look?(wardrobe::beginPackUndo() && wardrobe::applyPack(kit.look)):
     task.part==Part::Guns?(weapons::beginPackUndo() && weapons::applyPack(kit.guns)):vsaved::applyPack(kit.car);
   if(task.started)previousKit.at(task.part)=true;
  }
  if(!task.started)return kitFail();
  task.until=now+100.;return;
 }
 int status=task.part==Part::Look?wardrobe::packState():task.part==Part::Guns?weapons::packState():vsaved::packState();
 if(status==1)return;
 if(status!=2)return kitFail();
 if(task.undo)previousKit.at(task.part)=false;
 task.part=task.part==Part::Look?Part::Guns:task.part==Part::Guns?Part::Car:Part::Done;
 task.started=false;task.until=now+15.;
 if(task.part==Part::Done)finishKit();
}
