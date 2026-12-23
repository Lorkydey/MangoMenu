#pragma once
struct SpoofGame {
    bool active=false,stolen=false,jacking=false,fire=false;
    unsigned weapon=0,group=0,pressed=0,muted=0;
    float speed=0;
    bool ready=false, background=false, seated=false, inactive=false;
    unsigned gameMs=1, primed=0;
};
