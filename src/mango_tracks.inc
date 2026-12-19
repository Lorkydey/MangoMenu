namespace {
struct Key { Vector3 pos;float yaw,pitch,lens; };
std::vector<Key> keys;
float duration=4;
double playStart=-1;
bool loop=false;
void saveTrack(){
 util::Ini cfg;int j=0;
 for(auto k:keys)cfg.set(std::to_string(j++),util::fmt("%.5f %.5f %.5f %.6f %.6f %.5f",k.pos.x,k.pos.y,k.pos.z,k.yaw,k.pitch,k.lens));
 cfg.saveSoon(util::dataDir()+L"camera_track.ini","# Mango | position, angles and lens\n");
}
void addKey(){
 if(keys.size()>=64)return util::notify("Track full");
 if(g_mode==SCRIPTCAM)keys.push_back({g_pos,g_yaw,g_pitch,g_fov});
 else{auto a=CAM::GET_GAMEPLAY_CAM_ROT(2);keys.push_back({CAM::GET_GAMEPLAY_CAM_COORD(),toDeg(a.z),toDeg(a.x),60});}
 saveTrack();util::notify("Camera %d",int(keys.size()));
}
}
void trackStop(){playStart=-1;}
void trackTick(double now){
 if(playStart<0)return;
 if(g_mode!=SCRIPTCAM||keys.size()<2||!game::me().valid()){trackStop();return;}
 float u=float(now-playStart)/duration;size_t count=keys.size()-1;
 if(u>=count){if(loop){playStart=now;u=0;}else{u=float(count);trackStop();}}
 size_t j=std::min(count-1,size_t(std::max(0.f,u)));
 auto a=keys[j],b=keys[j+1];float k=u-float(j);k=k*k*(3-2*k);
 auto mix=[=](float x,float y){return x+(y-x)*k;};
 g_pos=game::vec(mix(a.pos.x,b.pos.x),mix(a.pos.y,b.pos.y),mix(a.pos.z,b.pos.z));
 g_yaw=wrap180(a.yaw+wrap180(b.yaw-a.yaw)*k);g_pitch=mix(a.pitch,b.pitch);g_fov=mix(a.lens,b.lens);
 applyCam();
}
int tracks(){
 util::Ini cfg;cfg.load(util::dataDir()+L"camera_track.ini");
 keys.clear();
 for(int i=0;i<64;i++){
  Key k{};if(sscanf(cfg.get(std::to_string(i)).c_str(),"%f%f%f%f%f%f",&k.pos.x,&k.pos.y,&k.pos.z,&k.yaw,&k.pitch,&k.lens)!=6||
   !std::isfinite(k.pos.x+k.pos.y+k.pos.z+k.yaw+k.pitch+k.lens)||fabs(k.yaw)>360||fabs(k.pitch)>90||k.lens<1||k.lens>160||game::dist(k.pos,game::vec(0,0,0))>30000)break;
  keys.push_back(k);
 }
 int id=ui::create("Camera Tracks");
 ui::get(id).action("Add Keyframe","Store camera, angle and lens.",addKey).val([]{return std::to_string(keys.size());})
 .action("Play","Start detached freecam first. Smooth easing between shots.",[]{
  if(g_mode!=SCRIPTCAM||keys.size()<2)return util::notify("Use detached freecam and two keyframes");
  playStart=util::now();ui::close();
 })
 .real("Seconds per Shot",&duration,1,20,.5f,"%.1f s","Time between frames.")
 .toggle("Loop",&loop,"Repeat playback.").noSave()
 .action("Stop","Return camera control.",trackStop)
 .action("Undo Keyframe","Remove the last camera.",[]{trackStop();if(!keys.empty())keys.pop_back();saveTrack();});
 return id;
}
