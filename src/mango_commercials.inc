// Hand-drawn pixel sprites and in-world joke copy. No URLs, images, browser,
// purchase handlers or mouse targets. All geometry uses 1080p design units.
namespace commercial {
using Ink=uint32_t;
constexpr Ink paper=0xFFFCF1FF, black=0x100F21FF;
struct Card {
    float x,y,scale,aspect;
    float X(float left)const{return x+left*scale/aspect;}
    float Y(float top)const{return y+top*scale;}
    void box(float l,float t,float w,float h,Ink c)const{
        ui::rect(X(l),Y(t),w*scale/aspect,h*scale,c);
    }
    void say(const std::string& str,float l,float cy,float sz,Ink c,int align=0)const{
        ui::text(str,X(l),Y(cy),sz*scale,c,align);
    }
};
float glide(double t){
    float x=1-std::clamp(float(t),0.f,1.f);
    return x*x*x;
}
// Each row is a binary mask. Dark outline, flat colour, a little white glint.
struct Pixels { unsigned short mask[12],paint[12],shine[12]; };
enum Icon { Leaf, Jewel, Skull, Burger, Ghost, Money, Heart, Fish, Crown };
constexpr Pixels art[]={
    {{0x00F,0xF1F,0xFBF,0x7FE,0x3FC,0x060,0x7FE,0x7FE,0x3FC,0x3FC,0x1F8,0x1F8},
     {0,0x006,0x60E,0x31C,0x0C0,0,0,0x3FC,0x108,0x1F8,0x0F0,0},
     {0,0,0x004,0x100,0,0,0,0x100,0,0x080,0,0}},
    {{0,0x1F8,0x3FC,0x7FE,0xFFF,0xFFF,0x7FE,0x3FC,0x1F8,0x0F0,0x060,0},
     {0,0,0x0F0,0x2F4,0x56A,0,0x2F4,0x168,0x060,0x060,0,0},
     {0,0,0x0E0,0x0C0,0x400,0,0x080,0,0,0,0,0}},
    {{0x1F8,0x3FC,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x3FC,0x1F8,0x1F8,0x1F8},
     {0,0x1F8,0x3FC,0x3FC,0x264,0x264,0x3FC,0x39C,0x0F0,0x0B0,0x0B0,0},
     {0,0x0F0,0x300,0x200,0,0,0,0,0,0,0,0}},
    {{0x0F0,0x3FC,0x7FE,0xFFF,0xFFF,0xFFF,0xFFF,0x7FE,0xFFF,0xFFF,0x7FE,0x3FC},
     {0,0x0F0,0x3FC,0x7FE,0,0x7FE,0,0,0,0x7FE,0x3FC,0},
     {0,0,0x120,0x408,0,0x7FE,0x060,0,0,0,0,0}},
    {{0x0F0,0x3FC,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x66E},
     {0,0x0F0,0x3FC,0x3FC,0x2F4,0x2F4,0x3FC,0x39C,0x3FC,0x294,0x204,0},
     {0,0x0E0,0x300,0x200,0,0,0,0,0,0,0,0}},
    {{0x1F8,0x3FC,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x7FE,0x3FC,0x1F8},
     {0,0x1F8,0x39C,0x304,0x37C,0x30C,0x3EC,0x30C,0x39C,0x3FC,0x1F8,0},
     {0,0x0E0,0x100,0x200,0x200,0,0,0,0,0,0,0}},
    {{0,0x39C,0x7FE,0xFFF,0xFFF,0xFFF,0x7FE,0x3FC,0x1F8,0x0F0,0x060,0},
     {0,0,0x18C,0x7FE,0x7FE,0x7FE,0x3FC,0x1F8,0x0F0,0x060,0,0},
     {0,0,0,0x180,0x200,0x200,0,0,0,0,0,0}},
    {{0,0x030,0x0F0,0x3FC,0xFFF,0xFFF,0xFFF,0xFFF,0x3FC,0x0F0,0x020,0},
     {0,0,0x020,0x0F0,0x59C,0x392,0x39E,0x59C,0x0F0,0,0,0},
     {0,0,0,0x0C0,0x100,0,0,0,0,0,0,0}},
    {{0,0x060,0xE67,0xFFF,0xFFF,0x7FE,0x7FE,0x7FE,0x7FE,0x3FC,0x3FC,0},
     {0,0,0,0x462,0x6F6,0x3FC,0x39C,0x3FC,0,0x1F8,0,0},
     {0,0,0,0,0,0x060,0x204,0,0,0,0,0}},
};
void pixel(const Card& card,Icon icon,float x,float y,float unit,Ink paint){
    const auto& p=art[icon];
    for(int row=0;row<12;++row){
        auto color=[&](int i)->Ink{
            int bit=0x800>>i;
            return p.shine[row]&bit?paper:p.paint[row]&bit?paint:p.mask[row]&bit?black:0;
        };
        for(int i=0,last;i<12;i=last){
            auto c=color(i);
            for(last=i+1;last<12 && color(last)==c;++last){}
            if(c)card.box(x+i*unit,y+row*unit,(last-i)*unit,unit,c);
        }
    }
}
struct Spot {
    Icon icon; Ink bg,tint;
    const char *brand,*first,*second,*line1,*line2,*cta;
};
constexpr Spot spots[]={
    {Leaf,0xCBFF49FF,0x38DB73FF,"PP LABS","GROW UR","PP","Parking Points.","What did you think?","GET HUGE"},
    {Jewel,0x7CE6FFFF,0xB68CFFFF,"BLOX CLUB","FREE","ROBLUX","Subscribe for free.","Cancel for $89.","CLAIM 0"},
    {Skull,0xFF6961FF,0xFFDE54FF,"TOASTGUARD","VIRUS","FOUND!","Your toaster has","37 bad cookies.","BURN THEM"},
    {Burger,0xFFBF43FF,0xFF782EFF,"BUN.IO","HOT BUNS","NEAR YOU","Six burgers want","to know your fries.","MEAT NOW"},
    {Ghost,0xCBACFFFF,0x89FDF0FF,"HAUNTED+","LOCAL","GHOSTS","They saw you type.","Still no reply.","GET BOO'D"},
    {Money,0x55EDBBFF,0xFFE259FF,"BROKE BANK","DOUBLE","YOUR DEBT","One weird trick.","Borrow it twice.","OWE MORE"},
    {Heart,0xFF9BD0FF,0xFF3D62FF,"TOWMATE","SINGLE","CARS","Hot hatchbacks","in your impound.","MATCH ME"},
    {Fish,0x60CEFFFF,0xFFAE38FF,"BAIT & CO.","FISH HATE","THIS GUY","He keeps showing","up with a hook.","SEE WHY"},
    {Crown,0xFFE264FF,0xFF9341FF,"PRO GAMER","GET GOOD","IN 2 SEC","Lower the difficulty.","Tell nobody.","GO PRO"},
    {Jewel,0xBBACFFFF,0x3ACDFDFF,"ULTRA RAM","DOWNLOAD","MORE RAM","All 64 gigs come","as one large JPEG.","SAVE AS"},
    {Ghost,0x7DE9D8FF,0xF6A1FFFF,"NIGHT SHIFT","WE BUY","SOULS","Even with dents.","No credit check.","GET QUOTE"},
    {Fish,0xFFAB68FF,0x72EAFFFF,"CARP DIEM","WIN A","FREE CAR*","*There is a P.","You won a carp.","REEL IT IN"},
    {Money,0xDEFF70FF,0xFFBF40FF,"SLEEP INC.","GET PAID","TO NAP","We pay in dreams.","Overtime is a myth.","DOZE OFF"},
    {Skull,0xFF85A6FF,0x97FF92FF,"DENTAL PRO","ONE LAST","TOOTH?","Nine dentists left","the group chat.","SMILE"},
    {Burger,0xFFC541FF,0xFF704EFF,"MEAL DEAL","FREE AIR","WITH FOOD","Now with 20%","more bag.","ORDER AIR"},
    {Leaf,0x9DEBFFFF,0x72E256FF,"GRASS PRO","TOUCH","GRASS HD","Outdoors now","in early access.","TRY BETA"}
};
constexpr int spotCount=int(std::size(spots));
constexpr double duration=6.75;
void drawSpot(int index,int edge,double age){
    auto& a=spots[index];
    const bool tall=edge>=2;
    const float aspect=ui::winAspect(),w=tall?198.f:816.f,h=tall?398.f:120.f;
    float s=std::min(1.f/1080.f,(tall?.162f:.726f)*aspect/w);
    const float width=w*s/aspect,height=h*s;
    const float slide=glide(age/.32)+glide((duration-age)/.32);
    Card c{(1-width)/2,(1-height)/2,s,aspect};
    if(tall){
        c.x=.018f-(.019f+width)*slide;
        if(edge==3)c.x=1-width-c.x;
        c.y=.435f-height/2;
    }else{
        c.y=.018f-(.019f+height)*slide;
        if(edge==1)c.y=1-height-c.y;
    }
    c.box(4,6,w,h,0x09081199);
    c.box(0,0,w,h,black);
    c.box(3,3,w-6,h-6,a.bg);
    c.box(3,3,tall?w-6:116,tall?151:h-6,paper);
    for(int i=0;i<6;++i)for(int j=0;j<2;++j){
        c.box((tall?145:73)+i*7.f,3+j*7.f,7,7,(i+j)%2?a.bg:black);
        c.box(3+i*7.f,(tall?140:103)+j*7.f,7,7,(i+j)%2?black:a.bg);
    }
    c.box(3,3,33,20,black);c.say("AD",19,12,12,paper,1);
    float bob=float(std::sin(age*4.2)*3.);
    if(tall){
        pixel(c,a.icon,45,24+bob,9,a.tint);
        c.box(0,154,w,3,black);
        c.say(a.brand,w/2,177,13,black,1);
        c.say(a.first,w/2,210,27,black,1);
        c.say(a.second,w/2,239,27,black,1);
        c.say(a.line1,w/2,277,16,black,1);
        c.say(a.line2,w/2,296,16,black,1);
        c.box(14,323,w-28,44,black);
        c.say(a.cta,w/2,345,19,paper,1);
    }else{
        pixel(c,a.icon,21,19+bob,7,a.tint);
        c.box(119,0,3,h,black);
        c.say(a.brand,144,23,13,black);
        c.say(std::string(a.first)+" "+a.second,144,54,30,black);
        c.say(std::string(a.line1)+" "+a.line2,144,89,18,black);
        c.box(607,25,184,55,black);
        c.say(a.cta,699,52,21,paper,1);
    }
    const float fraction=std::clamp(float(1.-age/duration),0.f,1.f);
    c.say(util::fmt("SPOOF   /   %ds",int(std::ceil(duration-age))),tall?w/2:699,tall?380.f:95.f,12,black,1);
    c.box(0,h-6,w*fraction,6,black);
}
} // namespace commercial
