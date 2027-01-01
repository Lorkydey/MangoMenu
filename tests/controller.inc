// Offline controller fixture. Drive the real UI tick, including input repeat,
// bridge callbacks, Direct2D draw commands and the weapon inspection camera.
extern "C" __declspec(dllimport) void testPad(int,WORD,SHORT,SHORT,SHORT,SHORT,BYTE,BYTE);
namespace padTest {
constexpr WORD up=1,down=2,left=4,right=8,rs=0x80,lb=0x100,rb=0x200;
constexpr WORD a=0x1000,b=0x2000,x=0x4000,y=0x8000;
void frame(WORD buttons=0,SHORT lx=0,SHORT ly=0,SHORT rx=0,SHORT ry=0,BYTE lt=0,BYTE rt=0){
    testPad(1,buttons,lx,ly,rx,ry,lt,rt);
    step();
}
void hit(WORD button){frame(button);frame();}
void detach(int mode=0){testPad(mode,0,0,0,0,0,0,0);step();}
void home(int row){
    assert(ui::isOpen() && ui::currentMenu()==0 && ui::focused()==&ui::get(0).items.at(row));
}
void check(){
    assert(!ui::isOpen() && ui::padCombo(ui::Hotkey::Menu)==(rb|left));
    assert(!ui::padButtonName(a).empty() && ui::padComboName(a,true).empty());
    // Selecting an item while holding both bumpers must not open Mango,
    // including the frame when the first bumper is released.
    for (WORD first : {lb,rb,WORD(0)}) {
        frame(first);frame(lb|rb);frame(lb|rb|left);assert(!ui::isOpen());
        frame(rb|left);frame();assert(!ui::isOpen());
    }
    // Holding the movement stick while opening must not scroll through rows.
    frame(rb,0,-30000);assert(!ui::isOpen());
    frame(rb|left,0,-30000);home(0);
    frame(rb|left,0,-30000);home(0);
    frame(0,0,-30000);home(0);
    frame();frame(0,4500,-8000);home(0);
    hit(a);assert(ui::currentMenu()==ui::get(0).items[0].target);
    hit(b);home(0);
    frame(down|right);home(1);
    frame(right);home(1);
    frame();hit(up);home(0);
    frame(down);home(1);
    frame(down|left);home(1);
    frame(left);home(1);
    frame();hit(up);home(0);
    puts("PASS controller thumb rolls stay on the original d-pad axis");
    // A single press can reach Mango through both the DLL and the handler.
    // Each new press is only 120 ms after the preceding one.
    for(int i=1;i<=3;++i){
        ui::onKeyboard(VK_GAMEPAD_DPAD_DOWN,1,0,FALSE,FALSE,FALSE,FALSE);
        frame(down);home(i);
        ui::onKeyboard(VK_GAMEPAD_DPAD_DOWN,1,0,FALSE,FALSE,TRUE,TRUE);
        frame();home(i);
    }
    hit(up);hit(up);hit(up);home(0);
    frame(0,0,-31000);home(1);
    for(int i=0;i<3;++i){frame(0,0,-29000);home(1);}
    frame(0,0,-28000);home(2);
    frame();frame(0,0,30500);home(1);
    detach(2);for(int i=0;i<5;++i)step();home(1);
    // No direct sample. Retain even a quick down/up between frames.
    ui::onKeyboard(VK_GAMEPAD_DPAD_UP,1,0,FALSE,FALSE,FALSE,FALSE);
    ui::onKeyboard(VK_GAMEPAD_DPAD_UP,1,0,FALSE,FALSE,TRUE,TRUE);
    step();step();home(0);
    const auto layout=ui::settings;
    ui::editLayout();
    frame(0,0,0,0,0,0,225);frame();hit(x);hit(right);
    assert(ui::editingLayout());
    hit(b);home(0);
    assert(!ui::editingLayout() && ui::settings.x==layout.x && ui::settings.y==layout.y &&
           ui::settings.zoom==layout.zoom);
    int calls=0;
    std::string result;
    auto done=[&](const std::string& value){++calls;result=value;};
    ui::textInput("Preset name","Mango ",done);
    hit(a);hit(right);hit(a);                          // Mango as
    capture(L"PadKeyboard");assert(ui::textInputActive() && testInBounds());
    hit(x);hit(left);hit(down);hit(down);hit(a);      // erase 's', toggle caps
    hit(up);hit(up);hit(a);hit(y);
    assert(!ui::textInputActive() && calls==1 && result=="Mango aA");
    ui::textInput("Search","",done);
    hit(a);hit(b);home(0);
    assert(!ui::textInputActive() && calls==1);
    // Visit the actual help page and check the active combo, not a hard-coded hint.
    for(int i=0;i<6;++i)hit(down);
    assert(ui::focused()->key=="Settings");
    hit(a);hit(down);hit(down);assert(ui::focused()->key=="Controller");hit(a);
    assert(ui::focused()->value()==ui::padComboName(rb|left));
    capture(L"PadGuide");assert(testInBounds());
    constexpr auto menu=ui::Hotkey::Menu;
    const int originalKey=ui::settings.keys[int(menu)],originalPad=ui::settings.pads[int(menu)];
    ui::settings.keys[int(menu)]=VK_END;
    hit(a);assert(ui::capturingKey());hit(b);
    assert(!ui::capturingKey() && ui::padCombo(menu)==(rb|left));
    hit(a);hit(rb|right);assert(ui::padCombo(menu)==(rb|left)); // ViceMenu
    hit(a);frame(lb);frame(lb|x);frame();
    assert(!ui::capturingKey() && ui::focused()->value()==ui::padComboName(lb|x));
    settingsm::load();assert(ui::padCombo(menu)==(lb|x) && ui::hotkey(menu)==VK_END);
    hit(right);assert(ui::focused()->value()==i18n::tr("Off"));
    settingsm::load();assert(!ui::padCombo(menu) && ui::hotkey(menu)==VK_END);
    hit(b);hit(b);home(6);
    for(int i=0;i<6;++i)hit(up);
    home(0);
    tap(VK_END);assert(!ui::isOpen());
    hit(lb|x);hit(rb|left);assert(!ui::isOpen());
    tap(VK_END);home(0);
    tap(VK_END);assert(!ui::isOpen());
    ui::settings.pads[int(menu)]=lb|x;
    hit(rb|left);assert(!ui::isOpen());
    hit(lb|x);home(0);
    hit(lb|x);assert(!ui::isOpen());
    ui::settings.pads[int(menu)]=originalPad;
    ui::settings.keys[int(menu)]=originalKey;
    settingsm::save();settingsm::load();assert(ui::padCombo(menu)==(rb|left));
    detach();
    puts("PASS issue 37 item wheel, remapping and disabling the menu pad shortcut with keyboard access retained");
    puts("PASS controller toggle, D-pad, rapid presses, stick repeat, unplug, layout cancel and on-screen keyboard");
}
void workshop(){
    assert(testWorkshop(2)==100 && testWorkshop(7)==0);
    frame(0,0,0,28000,9000);frame();
    assert(testWorkshop(7)!=0);
    frame(0,0,0,0,0,0,240);frame();
    assert(testWorkshop(2)>100);
    frame(lb,0,0,30000,-28000);frame();
    assert(testWorkshop(5)>0 && testWorkshop(6)>0);
    hit(rs);
    assert(testWorkshop(2)==100 && !testWorkshop(7) && !testWorkshop(5) && !testWorkshop(6));
    hit(x);assert(ui::focused()->key=="Apply");
    hit(b);assert(ui::focused()->socket);
    detach();
    puts("PASS controller workshop rotate, zoom, pan, reset, tools and back");
}
} // namespace padTest
