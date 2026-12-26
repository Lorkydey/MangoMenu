#include "traffic_scene.h"
static TrafficScene trafficScene;
VH_API TrafficScene* testTrafficScene(){return &trafficScene;}
static void trafficNative(uint64_t* r) {
    auto& t=trafficScene;
    const auto id=args[0];
    const bool car=id>=1000&&id<1128,person=id>=2000&&id<2128;
    const int i=car?int(id-1000):person?int(id-2000):-1;
    auto vec=[&](Vector3 v){memcpy(r,&v,sizeof(v));};
    switch(current){
    case 0x6471F11FF69D8A77ull:r[0]=42;break;
    case 0xB7CB1BED799F158Eull:r[0]=!t.paused;break;
    case 0x582C0998B0981713ull:r[0]=t.time;break;
    case 0xE5D157829F6B52FEull:r[0]=id==42?1000+t.owned:id==2111?1111:0;break;
    case 0xF4F4E615D069188Dull:r[0]=1002;break;
    case 0xCCDFF9A55E50E9F7ull:assert(t.made==t.destroyed);++t.made;r[0]=81;break;
    case 0xAC10A3892CF89A2Eull:r[0]=id==81;break;
    case 0xF9ACE1E1A64A83B4ull:{
        assert(argcells==5&&args[3]==81&&args[4]==2);
        float radius;memcpy(&radius,&args[2],4);
        Vector3 center{};memcpy(&center,args,sizeof(center));
        assert(radius>0);
        ++t.queries;
        r[0]=t.empty?0:t.count;
        for(int j=0;j<t.count;++j){
            float dx=18.f+j*24.f-center.x;
            assert(dx*dx+center.y*center.y<radius*radius);
        }
        break;
    }
    case 0x539FE756AA0D1C8Aull:assert(id==81);r[0]=t.empty?0:t.badCount?99999:t.count;break;
    case 0xF05489EDD8A5D1D3ull:assert(args[1]==81&&id<unsigned(t.count));r[0]=3000+id;break;
    case 0xE8C8E64C1A873751ull:assert(id>=3000&&id<3000+unsigned(t.count));r[0]=id-2000;break;
    case 0xEFAB646D8ED43960ull:assert(id==81);++t.destroyed;break;
    case 0x05DEF27D30079634ull:{
        static uint64_t one[8]={0,0,1,0,0,1000,0,0};
        *reinterpret_cast<uint64_t*>(args[2])=reinterpret_cast<uint64_t>(one);break;
    }
    case 0x8173B594DC070A03ull:{
        static uint64_t one[8]={0,0,1,0,0,2111,0,0};
        *reinterpret_cast<uint64_t*>(args[2])=reinterpret_cast<uint64_t>(one);break;
    }
    case 0xD1F0E9882BD42914ull:r[0]=id==42||person||(car&&i!=11);break;
    case 0xA03313B33C26950Bull:r[0]=car;break;
    case 0xD225B15A307E896Eull:r[0]=person||id==42;break;
    case 0x566D8862467FF9E2ull:r[0]=person;break;
    case 0x73934974EDACB3CBull:r[0]=id==42;break;
    case 0x6C660BB25792A0F9ull:vec({i<0?0.f:18.f+i*24.f,0,0});break;
    case 0x6DEF2C9A2589560Cull:r[0]=i==10?t.air:t.road;break;
    case 0x8F49AC9944BF22DDull:
        assert(car&&i!=11);
        if(int(args[2])==-1)r[0]=(i==4&&!t.lateDriver)?0:2000+i;
        else if(i==5&&args[2]==0)r[0]=42;
        break;
    case 0x8832864DA60C0E9Aull:r[0]=i==5;break;
    case 0xEA19D1F9563AA0E3ull:r[0]=3;break;
    case 0x492847A4521D779Dull:r[0]=i==3?7:i==6?2:i==12?6:5;break;
    case 0xB68DFF497791C813ull:r[0]=i==7;break;
    case 0x53BB98DC221A3EDAull:r[0]=i==8;break;
    case 0x40A63F48119529C5ull:r[0]=i==9;break;
    case 0xA44F6468DBED263Full:vec({0,1,0});break;
    case 0x60ED09180606D50Bull:assert(car);++t.wheels[i];break;
    case 0x91692E90E3664484ull:{
        assert(car);Vector3 v{};memcpy(&v,args+2,sizeof(v));
        ++t.writes[i];t.speed[i]=3.6f*v.y;break;
    }
    }
}
