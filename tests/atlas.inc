#include <array>
// Feed the production pose writer an isolated, seven-joint skeleton. No
// game process, plugin hook or real character data is used.
namespace rigTest {
struct Skel { uintptr_t obj=0; };
static int boneIndex(uintptr_t,const char* name) {
    const char* names[]={"skel_l_upperarm","skel_l_forearm","skel_l_hand",
                         "skel_r_upperarm","skel_r_forearm","skel_r_hand","skel_spine3"};
    for(int i=0;i<7;++i)if(std::string(name)==names[i])return i;
    return -1;
}
static int slotOf(const Skel& s,int i){return i==s.obj?-1:i;}
#include "../src/mango_atlas_rig.inc"
static void check() {
    AtlasRig incomplete;incomplete.bind(Skel{5});assert(!incomplete.bound);
    AtlasRig rig;rig.bind(Skel{7});assert(rig.bound);
    std::array<float,15*12> buffer{};
    float *bones=buffer.data(),*objects=bones+8*12;
    for(int i=0;i<7;++i){
        bones[12*i+3]=objects[12*i+3]=1;
        objects[12*i+4]=(i<3?-1:1)*(.22f+.07f*(i%3));
        objects[12*i+5]=.02f*(i%3);
        objects[12*i+6]=1.60f-.32f*(i%3);
    }
    const auto original=buffer;
    auto carry=atlas::clip({atlas::Action::Carry,1});
    for(int n=0;n<200;++n) {
        assert(rig.apply(bones,7,carry));
        for(int i:{0,1,3,4,6})assert(bones[12*i+3]!=1);
        for(int i:{2,5})assert(bones[12*i+3]==1);
        assert(rig.restore(bones) && buffer==original);
    }
    assert(rig.apply(bones,7,carry));
    bones[0]=.6f;bones[3]=.8f; // another animator has since taken over
    assert(rig.restore(bones) && bones[0]==.6f && bones[3]==.8f);
    buffer=original;
    objects[4*12+3]=0; // invalid right elbow: no partial write to the left
    auto bad=buffer;
    assert(!rig.apply(bones,7,carry) && buffer==bad);
    puts("PASS rig bind, pose, restore, fresh host animation and incomplete skeleton");
}
}

// Independent bend and reach checks for the same two-bone math as gameplay.
static void checkMotion() {
    rigTest::check();
    using namespace atlas;
    for(int act=1;act<=int(Action::Lower);++act) {
        for(int i=0;i<=120;++i) {
            auto pose=clip({Action(act),i/120.f});
            if(pose.weight<.001f)continue;
            for(float side:{-1.f,1.f}) {
                Arm arm{{0,0,.4f},{.08f*side,.01f,.06f},{.09f*side,.11f,-.21f}};
                Turns turns;
                assert(solve(arm,{1,0,0},{0,1,0},{0,0,1},side,pose,turns));
                auto elbow=turns.shoulder.turn(arm.elbow-arm.shoulder);
                auto wrist=elbow+turns.shoulder.turn(turns.elbow.turn(arm.wrist-arm.elbow));
                assert(std::abs(elbow.length()-(arm.elbow-arm.shoulder).length())<.0001f);
                assert(std::abs((wrist-elbow).length()-(arm.wrist-arm.elbow).length())<.0001f);
                if(act==int(Action::Carry))assert(wrist.z>.55f && wrist.x*side>.1f);
                if(act==int(Action::Launch) && i==72)assert(wrist.y>.54f);
                if(act==int(Action::Clap) && i==65)assert(wrist.x*side<-.19f);
            }
        }
    }
    Turns unused;
    assert(!solve(Arm{},{1,0,0},{0,1,0},{0,0,1},1.f,clip({Action::Carry,1}),unused));
    puts("PASS bilateral arm poses and segment lengths across ten animated moves");
}
