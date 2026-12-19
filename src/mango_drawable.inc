// Read the first populated drawable LOD and match each primitive with
// its own shader through the model's geometry array. Fragment children,
// collision hulls and distant copies do not belong in this view.
struct Primitive { size_t record; uint32_t shader; uint16_t slot; };
inline std::vector<Primitive> drawable(Page sys){
    std::vector<uint32_t> effects;
    for(size_t i=0;sys.has(i,8);){
        size_t start=i;
        for(;sys.has(i,8);i+=8){
            auto a=sys.link(i);
            if(!sys.has(a,8) || sys.u32(a+4)!=0x6d657461)break;
        }
        if((i-start)/8>effects.size() && i-start<=8192){
            effects.clear();
            for(size_t k=start;k<i;k+=8)effects.push_back(sys.u32(sys.link(k)));
        }
        i+=8;
    }
    for(size_t root:{sys.link(24),size_t(0)})for(int level=0;level<4;++level){
        auto slot=sys.link(root+80+8*level);
        if(!sys.has(slot,12))continue;
        auto models=sys.link(slot);
        auto count=sys.u16(slot+8);
        if(!count || count>512 || !sys.has(models,count*8))continue;
        std::vector<Primitive> result;
        for(unsigned j=0;j<count && result.size()<512;++j){
            auto model=sys.link(models+j*8)+8;
            auto n=sys.u16(model+8);
            auto mapping=sys.link(model+24),records=sys.link(model);
            if(!n || n>256 || !sys.has(mapping,n*2) || !sys.has(records,n*8))continue;
            for(size_t z=0;z<n;++z){
                auto record=sys.link(records+z*8)+8;
                if(!sys.has(record,64))continue;
                auto desc=sys.link(record);
                if(!sys.has(desc,32)||sys.u16(desc+12)!=4)continue;
                auto shader=sys.u16(mapping+2*z);
                result.push_back({record,shader<effects.size()?effects[shader]:0,shader});
            }
        }
        if(!result.empty())return result;
    }
    return {};
}
struct Finish {unsigned color;uint8_t gloss;};
inline Finish material(unsigned paint,uint8_t gloss,uint32_t effect,unsigned id,std::string_view palette){
    switch(effect){
        case 0xbd71bdbf:case 0xfa9cc069:case 0x4917c9a9:case 0x886e660c:case 0x4dc0ac6a:return {0x112230,249};
        case 0x03b27476:return {0xACB9C1,225};
        case 0x389206d1:return {0x253241,248}; // transparent lens
        case 0x29648098:case 0x5a693bbe:return {0xCED5D9,213};
        case 0x4d2b05e7:return {0x31343A,52};
        case 0x469ebe36:case 0x412da645:return {0x39404C,110};
        case 0x4aa38282:case 0x476ac73a:break;
        // The extra stream on modular weapons varies even inside
        // a single triangle. Use the actual physical part's finish.
        case 0xe68a4a98:return {paint,gloss};
        default:return {paint,gloss};
    }
    switch(id<palette.size()?palette[id]:'P'){
        case 'D':return {0x22252B,70};
        case 'S':return {0x171C22,22};
        case 'C':return {0x596068,194};
        case 'M':return {0x6B737C,124};
        case 'A':return {0xA8A9A2,60};
        default:return {paint,202};
    }
}
