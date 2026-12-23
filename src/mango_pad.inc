// Pad input is sampled once per menu tick. Only physical buttons can be bound
// as hotkeys. The left stick feeds the same repeat timer as the D-pad.
static const struct { int vk; WORD bit; } kKeys[] = {
    {VK_GAMEPAD_A, 0x1000}, {VK_GAMEPAD_B, 0x2000}, {VK_GAMEPAD_X, 0x4000}, {VK_GAMEPAD_Y, 0x8000},
    {VK_GAMEPAD_LEFT_SHOULDER, 0x0100}, {VK_GAMEPAD_RIGHT_SHOULDER, 0x0200}, {VK_GAMEPAD_LEFT_TRIGGER, kPadLT},
    {VK_GAMEPAD_RIGHT_TRIGGER, kPadRT}, {VK_GAMEPAD_DPAD_UP, 0x0001}, {VK_GAMEPAD_DPAD_DOWN, 0x0002},
    {VK_GAMEPAD_DPAD_LEFT, 0x0004}, {VK_GAMEPAD_DPAD_RIGHT, 0x0008}, {VK_GAMEPAD_MENU, 0x0010},
    {VK_GAMEPAD_VIEW, 0x0020}, {VK_GAMEPAD_LEFT_THUMBSTICK_BUTTON, 0x0040}, {VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON, 0x0080}};

util::Pad g_menuPad{};
bool g_padFront=false;
WORD g_stick=0, g_prevStick=0;

bool padHeld(WORD bit){
    return g_padFront && !g_capturing && (g_padNow & ~g_padSwallow & bit)!=0;
}
bool padTap(WORD bit){return padHeld(bit) && !(g_padPrev & bit);}

float padAxis(SHORT raw){
    const float v=std::clamp(raw/32767.f,-1.f,1.f);
    return std::copysign(std::max(0.f,std::abs(v)-.22f)/.78f,v);
}

static WORD stickDirection(int x,int y,WORD last){
    const int ax=std::abs(x),ay=std::abs(y);
    // Keep the dominant axis through diagonal jitter, allow a direct reversal.
    if((last & 3) && ay>=10000 && ax<ay+5000 && ((y>0)==(last==1)))return last;
    if((last & 12) && ax>=10000 && ay<ax+5000 && ((x<0)==(last==4)))return last;
    if(std::max(ax,ay)<17000)return 0;
    return ax>ay ? (x<0?4:8) : (y>0?1:2);
}

static void pollPad(){
    util::Pad sample{};
    g_padFront=padReachesMenu();
    const bool direct=g_padFront && util::padState(&sample);
    g_menuPad=direct?sample:util::Pad{};
    g_padPrev=g_padNow;
    g_padNow=WORD(g_menuPad.buttons & ~(kPadLT|kPadRT));
    if(g_menuPad.leftTrigger>((g_padPrev&kPadLT)?64:128))g_padNow|=kPadLT;
    if(g_menuPad.rightTrigger>((g_padPrev&kPadRT)?64:128))g_padNow|=kPadRT;
    for(const auto& k:kKeys){
        // Keep short taps that both began and ended between two samples.
        if(g_padFront && ((!direct && g_padHandler[k.vk]) ||
            (g_padPulse[k.vk] && !(g_padPrev & k.bit))))g_padNow|=k.bit;
        if(!g_padFront || direct)g_padHandler[k.vk]=false;
        g_padPulse[k.vk]=false;
    }
    g_padSwallow &= g_padNow;
    const WORD live=g_capturing ? 0 : WORD(g_padNow & ~g_padSwallow);
    for(const auto& k:kKeys){
        g_down[k.vk]=(live & k.bit)!=0;
        if(live & ~g_padPrev & k.bit)++g_presses[k.vk];
    }
    static bool centered=true;
    g_prevStick=g_stick;
    g_stick=0;
    const bool neutral=std::max(std::abs(int(g_menuPad.lx)),std::abs(int(g_menuPad.ly)))<10000;
    if((!g_open && !textInputActive()) || g_capturing || !g_padFront || (live&15))
        centered=neutral;
    else if(!centered)centered=neutral;
    else g_stick=stickDirection(g_menuPad.lx,g_menuPad.ly,g_prevStick);

    if((g_padNow & ~g_padPrev) || g_stick ||
       (g_open && (padAxis(g_menuPad.rx) || padAxis(g_menuPad.ry) ||
                   g_menuPad.leftTrigger>48 || g_menuPad.rightTrigger>48)))g_usingPad=true;
}
