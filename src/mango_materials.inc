// Optional, local-only material pages. The loader never writes to the game
// directory. Absence or a bad page leaves the original material intact.
struct MaterialBook {
    struct Entry {uint64_t id,offset;uint32_t size,meta;};
    static_assert(sizeof(Entry)==24);
    std::ifstream file;
    std::vector<Entry> index;
    MaterialBook()=default;
    explicit MaterialBook(const fs::path& path):file(path,std::ios::binary){
        char magic[8]; uint64_t count=0;
        if(!file.read(magic,8) || memcmp(magic,"MMAT1021",8) ||
           !file.read(reinterpret_cast<char*>(&count),8) || !count || count>65536)return;
        file.seekg(0,std::ios::end);
        auto end=file.tellg();
        if(end<0 || uint64_t(end)>(4ull<<30))return;
        file.seekg(16);
        std::vector<Entry> candidates(count);
        if(!file.read(reinterpret_cast<char*>(candidates.data()),count*sizeof(Entry)))return;
        uint64_t prev=0;
        for(const auto& e:candidates){
            if(e.id<=prev || e.offset<16+count*sizeof(Entry) || !e.size ||
               e.size>2*1024*1024 || e.offset>uint64_t(end) || e.size>uint64_t(end)-e.offset)return;
            prev=e.id;
        }
        index.swap(candidates);
    }
    const Entry* find(uint64_t id)const{
        auto it=std::lower_bound(index.begin(),index.end(),id,[](const Entry& e,uint64_t i){return e.id<i;});
        return it!=index.end() && it->id==id?&*it:nullptr;
    }
    bool unpack(const Entry& e,mango_scene::FinishMap& map){
        const unsigned w=e.meta&4095,h=(e.meta>>12)&4095,kind=e.meta>>24;
        if(!w || !h || w>512 || h>512 || (w&(w-1)) || (h&(h-1)) || !kind || kind>3)return false;
        file.clear();file.seekg(e.offset);
        Bytes buf(e.size);
        if(!file.read(reinterpret_cast<char*>(buf.data()),buf.size()))return false;
        const size_t n=w*h*6;
        map.texels.resize(n);
        if(tinfl_decompress_mem_to_mem(map.texels.data(),n,buf.data(),buf.size(),TINFL_FLAG_PARSE_ZLIB_HEADER)!=n)return false;
        map.w=w;map.h=h;map.kind=kind;map.offset=e.offset;
        return true;
    }
};
inline uint16_t bindFinish(std::vector<mango_scene::FinishMap>& maps,uint64_t key){
    if(!key || root().empty())return 0;
    static thread_local unsigned version=~0u;
    static thread_local MaterialBook book;
    const unsigned active=previewGeneration.load(std::memory_order_acquire);
    if(active!=version){
        book=MaterialBook(previewDir(root())/L"finishes.mmt");
        version=active;
    }
    auto e=book.find(key);
    if(!e)return 0;
    size_t bytes=0;
    for(size_t i=0;i<maps.size();++i){
        if(maps[i].offset==e->offset)return uint16_t(i+1);
        bytes+=maps[i].texels.size();
    }
    if(maps.size()>=64 || bytes>=32*1024*1024)return 0;
    mango_scene::FinishMap map;
    if(!book.unpack(*e,map))return 0;
    maps.push_back(std::move(map));
    return uint16_t(maps.size());
}
