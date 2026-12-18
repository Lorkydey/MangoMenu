// Optional Atlas & Ember layer in the existing clothes-fit pass. Use only
// validated player slots. A missing chain leaves that model's animation alone.
struct AtlasRig {
    int joints[6]={-1,-1,-1,-1,-1,-1},hands[2]={-1,-1},spine=-1;
    struct Joint {
        atlas::Q original{},last{};
        bool authored=false;
    } history[7];
    bool bound=false;
    void bind(const Skel& s) {
        const char* names[]={"skel_l_upperarm","skel_l_forearm","skel_l_hand",
                            "skel_r_upperarm","skel_r_forearm","skel_r_hand"};
        for(int i=0;i<6;++i) {
            auto bone=boneIndex(s.obj,names[i]);
            joints[i]=slotOf(s,bone);
            if(joints[i]<0)return;
            for(int j=0;j<i;++j)if(joints[j]==joints[i])return;
            if(i%3==2)hands[i/3]=bone;
        }
        spine=slotOf(s,boneIndex(s.obj,"skel_spine3"));
        for(int slot:joints)if(slot==spine)spine=-1;
        bound=true;
    }
    static atlas::Q rot(const float* q){return {{q[0],q[1],q[2]},q[3]};}
    static void set(float* q,atlas::Q v){q[0]=v.v.x;q[1]=v.v.y;q[2]=v.v.z;q[3]=v.w;}
    bool restore(float* bones) {
        if(!bound)return false;
        bool wrote=false;
        for(int i=0;i<7;++i) {
            auto& save=history[i];
            if(!save.authored)continue;
            float* q=bones+12*(i==6?spine:joints[i]);
            const auto v=rot(q);
            // Do not undo a fresh animation supplied by the game.
            if(v.w==save.last.w && (v.v-save.last.v).length()<1.e-6f) {
                set(q,save.original);wrote=true;
            }
            save.authored=false;
        }
        return wrote;
    }
    bool apply(float* bones,int count,atlas::Pose pose) {
        if(!bound || !(pose.weight>.001f))return false;
        const float* objects=bones+12*(count+1);
        auto point=[&](int i) {
            const float* d=objects+12*joints[i];
            return atlas::V{d[4],d[5],d[6]};
        };
        auto right=point(3)-point(0);
        right.z=0;
        if(!(right.length()>.12f && right.length()<1.6f))return false;
        right=right.unit();
        const atlas::V up{0,0,1},ahead=up.cross(right);
        atlas::Q turn[7]{};
        if(spine>=0)
            turn[6]={right*std::sin(-pose.lean*.5f),std::cos(pose.lean*.5f)};
        for(int base:{0,3}) {
            atlas::Turns arm;
            if(!atlas::solve({point(base),point(base+1),point(base+2)},right,ahead,up,base?1.f:-1.f,pose,arm))return false;
            turn[base]=turn[6].inverse()*arm.shoulder;
            turn[base+1]=arm.elbow;
        }
        // Convert object-space deltas to each joint's local frame. Validate all
        // quaternions before modifying either arm, so there is no half-pose.
        const int slots=spine>=0?7:6;
        atlas::Q out[7]{};
        for(int i=0;i<slots;++i) {
            if(i==2 || i==5)continue;
            int k=i==6?spine:joints[i];
            auto local=rot(bones+12*k),global=rot(objects+12*k);
            if(!(std::abs(local.norm()-1)<.04f && std::abs(global.norm()-1)<.04f))return false;
            out[i]=(local*global.inverse()*turn[i]*global).unit();
            if(!(std::abs(out[i].norm()-1)<.01f))return false;
        }
        for(int i=0;i<slots;++i) {
            if(i==2 || i==5)continue;
            auto q=bones+12*(i==6?spine:joints[i]);
            history[i]={rot(q),out[i],true};
            set(q,out[i]);
        }
        return true;
    }
};
