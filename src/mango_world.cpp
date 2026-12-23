#include "mango_world.h"

namespace playground {
int activeCount(){
    return storm::activeCount()+castmode::activeCount()+int(tide::active());
}
int build(){
    const int page=ui::create("Playground","mx_playground");
    tide::build(page);
    storm::build(page);
    castmode::build(page);
    for(int id=page;id<ui::menuCount();++id)ui::get(id).remember=false;
    ui::get(page).action("Stop All","End your patrol, restore the ocean and stop all FUN effects.",[]{
        fun::reset();mx::funReset();
    });
    return page;
}
void tick(double now){
    tide::tick(now);storm::tick(now);castmode::tick(now);
}
void reset(){
    tide::reset();storm::reset();castmode::reset();
}
}
