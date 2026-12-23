#include "../src/mango_cast.h"
void checkCast(){
    namespace r=castmode::rules;
    assert(castmode::validForm("a_c_parrot_01") && castmode::validForm("s_m_x_vb_policeambient_00"));
    assert(!castmode::validForm("cs_dirtycop_01") && !castmode::validForm("0x01234"));
    assert(!castmode::validForm(std::string("a_c_parrot_01")+char(0)+"bad"));
    assert(!castmode::validForm("../a_c_parrot_01") && !castmode::validForm("a_c_parrot_01 "));
    assert(!castmode::validForm(std::string(4096,'a')));
    const auto beforeForm=jobs::queued();
    assert(!castmode::tryForm("cs_dirtycop_01") && beforeForm==jobs::queued());
    puts("PASS community form allowlist and invalid form rejection before queueing");
    assert(r::street(1) && r::street(5) && !r::street(0) && !r::street(7) && !r::street(8));
    assert(r::score(10,.99f)<r::score(4,.91f));
    assert(r::score(15,-1.f)==1000.f && r::score(50,1)==1000.f);
    assert(!r::street(6));
    assert(r::continuingDriver(true,true,true,true,6));
    assert(!r::continuingDriver(false,true,true,true,6) && !r::continuingDriver(true,false,true,true,6));
    assert(!r::continuingDriver(true,true,false,true,6) && !r::continuingDriver(true,true,true,false,6));
    assert(!r::continuingDriver(true,true,true,true,7) && !r::continuingDriver(true,true,true,true,8));
    for(int district=0;district<3;++district){
        assert(std::string(r::officer(true,district)).find("s_f_x_")==0);
        assert(std::string(r::officer(false,district)).find("s_m_x_")==0);
    }
    assert(r::traffic(22,.88f,35) && !r::traffic(22,.75f,35) && !r::traffic(70,1,1));
    assert(!r::traffic(34,1,180) && !r::traffic(34,1,-1));
    assert(r::targetScore(14.3f,.80f,.1f,8)>0.f);
    assert(r::targetScore(22,-.1f,.99f,24)<r::targetScore(10,.84f,.72f,17));
    assert(r::targetScore(5,-.4f,.42f,14)<0.f && r::targetScore(70,1,1,14)<0.f);
    assert(r::targetScore(12,.1f,.99f,30)>=0.f);
    using Phase=r::Stop;
    assert(r::stopPhase(Phase::Braking,3,12,false,false)==Phase::Braking);
    assert(r::stopPhase(Phase::Braking,.1f,12,false,false)==Phase::Held);
    assert(r::stopPhase(Phase::Held,.1f,9,false,true)==Phase::Held);
    assert(r::stopPhase(Phase::Held,.6f,9,false,true)==Phase::Held);
    assert(r::stopPhase(Phase::Braking,.6f,9,false,true)==Phase::Braking);
    assert(!r::stableExit(0,30,true) && !r::stableExit(1,1.1,true));
    assert(!r::stableExit(1,2,false) && r::stableExit(1,1.4,true));
    assert(r::stopPhase(Phase::Held,5,12,false,false)==Phase::Pursuit);
    assert(r::stopPhase(Phase::Braking,8,12,true,false)==Phase::Pursuit);
    assert(r::stopPhase(Phase::Braking,8,12,false,true)==Phase::Pursuit);
    assert(r::stopPhase(Phase::Braking,8,80,false,false)==Phase::Pursuit);
    assert(r::stopPhase(Phase::Pursuit,.1f,15,false,true)==Phase::Held);
    assert(r::stopPhase(Phase::Exiting,0,9,false,true)==Phase::Exiting);
    for(int hz:{20,30,60,120}){
        float speed=10;
        for(int frame=0;frame<2*hz;++frame){
            float next=r::brakeSpeed(speed+.1f,speed,1./hz);
            assert(next>=0.f && next<=speed);
            speed=next;
        }
        assert(speed==0.f);
    }
    assert(r::brakeSpeed(15,15,1.)>14 && r::brakeSpeed(1,0,.03)==0);
    assert(!castmode::trafficTarget(Vehicle{}));
    assert(r::incident(true,true,true,true)==4 && r::incident(false,true,false,false)==3);
    assert(r::incident(false,false,true,true)==2 && r::incident(false,false,false,false)==0);
    assert(!r::canExitCar(12,2) && !r::canExitCar(0,20) && r::canExitCar(0,9));
    assert(r::available(true,false,true) && !r::available(true,true,true) && !r::available(true,false,false));
    assert(castmode::activeCount()==0);
    puts("PASS LSPDFR uniforms, dispatch, targeting, progressive braking, pursuit and scoped driver exit");
}
