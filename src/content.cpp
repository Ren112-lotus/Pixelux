#include <pixelux/content.hpp>
#include <lodepng.h>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace px {
namespace {
constexpr size_t maxFile=256*1024*1024, maxPack=512*1024*1024;
void validateImage(const Sprite& s) {
    if(!validResolution({s.w,s.h})||s.pixels.size()!=size_t(s.w)*s.h)
        throw std::invalid_argument("Invalid atlas image");
}
void codec(unsigned error) {
    if(error) throw std::runtime_error(lodepng_error_text(error));
}
void nameCheck(std::string_view key) {
    if(key.empty() || key.size()>4096 || key.find('\0')!=key.npos)
        throw std::invalid_argument("Empty or oversized content key");
}
std::vector<uint8_t> readBytes(const std::filesystem::path& path,size_t limit) {
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    auto length=input.tellg();
    if(length<0 || size_t(length)>limit) throw std::runtime_error("Cannot read content or size exceeds limit");
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    input.seekg(0);
    if(length>0 && !input.read(reinterpret_cast<char*>(bytes.data()),length))
        throw std::runtime_error("Truncated content");
    return bytes;
}
}
void AtlasBuilder::add(std::string key,Sprite s) {
    nameCheck(key);validateImage(s);
    if(!images_.emplace(std::move(key),std::move(s)).second) throw std::invalid_argument("Duplicate atlas key");
}
SpriteAtlas AtlasBuilder::pack(Size limit,int padding,bool trim) const {
    if(!validResolution(limit)||padding<0||padding>256||images_.empty())
        throw std::invalid_argument("Invalid atlas size or padding");
    struct Part {std::string key;Rect crop;};
    std::vector<Part> parts;
    for(auto& [key,s]:images_) {
        Rect r{0,0,s.w,s.h};
        if(trim) {
            int l=s.w,t=s.h,b=-1,right=-1;
            for(int y=0;y<s.h;++y) for(int x=0;x<s.w;++x) if(s.pixels[y*s.w+x]>>24) {
                l=std::min(l,x);right=std::max(right,x);t=std::min(t,y);b=std::max(b,y);
            }
            r=right<0?Rect{0,0,1,1}:Rect{l,t,right-l+1,b-t+1};
        }
        parts.push_back({key,r});
    }
    std::stable_sort(parts.begin(),parts.end(),[](auto& a,auto& b){
        return a.crop.h!=b.crop.h?a.crop.h>b.crop.h:a.crop.w>b.crop.w;
    });
    // Skyline packing. At most 4096 columns, sliding window maximum per piece.
    std::vector<int> skyline(limit.w),queue(limit.w);
    SpriteAtlas result;
    auto& atlas=result.image;
    for(auto& part:parts) {
        auto r=part.crop;
        int w=r.w+2*padding,h=r.h+2*padding;
        int left=-1,top=limit.h+1,first=0,end=0;
        for(int x=0;x<limit.w;++x) {
            while(first<end && queue[first]<=x-w) ++first;
            while(first<end && skyline[queue[end-1]]<=skyline[x]) --end;
            queue[end++]=x;
            if(x>=w-1 && skyline[queue[first]]<top) {left=x-w+1;top=skyline[queue[first]];}
        }
        if(left<0 || top+h>limit.h) throw std::length_error("Atlas does not fit");
        std::fill_n(skyline.begin()+left,w,top+h);
        atlas.w=std::max(atlas.w,left+w);atlas.h=std::max(atlas.h,top+h);
        auto& s=images_.at(part.key);
        result.regions[part.key]={{left+padding,top+padding,r.w,r.h},{r.x,r.y},{s.w,s.h}};
    }
    atlas.pixels.resize(size_t(atlas.w)*atlas.h);
    for(auto& [key,region]:result.regions) {
        auto& s=images_.at(key);
        auto r=region.source;
        for(int y=-padding;y<r.h+padding;++y) for(int x=-padding;x<r.w+padding;++x) {
            int u=region.offset.x+std::clamp(x,0,r.w-1),v=region.offset.y+std::clamp(y,0,r.h-1);
            atlas.pixels[(r.y+y)*atlas.w+r.x+x]=s.pixels[v*s.w+u];
        }
    }
    return result;
}
void SpriteAtlas::save(const std::filesystem::path& png,const std::filesystem::path& metadata) const {
    validateImage(image);
    Json rows=Json::object();
    for(auto& [name,v]:regions) {
        auto r=v.source;
        rows[name]={r.x,r.y,r.w,r.h,v.offset.x,v.offset.y,v.original.w,v.original.h};
    }
    image.save(png);writeJson(metadata,rows);
}
SpriteAtlas SpriteAtlas::load(const std::filesystem::path& png,const std::filesystem::path& metadata) {
    SpriteAtlas result;
    result.image=Sprite::load(png);validateImage(result.image);
    auto rows=readJson(metadata);
    if(!rows.is_object()) throw std::invalid_argument("Invalid atlas metadata");
    for(auto& [name,row]:rows.items()) {
        nameCheck(name);
        if(!row.is_array() || row.size()!=8) throw std::invalid_argument("Invalid atlas region");
        for(auto& n:row) if(!n.is_number_integer() || n<0 || n>4096) throw std::invalid_argument("Invalid atlas coordinate");
        auto [x,y,w,h,dx,dy,ow,oh]=row.get<std::array<int,8>>();
        if(!w||!h||x+w>result.image.w||y+h>result.image.h||dx+w>ow||dy+h>oh)
            throw std::invalid_argument("Atlas region outside image");
        result.regions[name]={{x,y,w,h},{dx,dy},{ow,oh}};
    }
    return result;
}
void AssetPack::add(std::string name,std::span<const uint8_t> bytes) {
    nameCheck(name);
    if(bytes.size()>maxFile || files_.size()>=65536) throw std::length_error("Content too large");
    if(files_.contains(name)) throw std::invalid_argument("Duplicate pack key");
    unsigned char* ptr=nullptr;
    size_t size=0;
    unsigned char zero=0;
    auto* src=bytes.empty()?&zero:bytes.data();
    auto status=lodepng_zlib_compress(&ptr,&size,src,bytes.size(),&lodepng_default_compress_settings);
    std::unique_ptr<unsigned char,decltype(&std::free)> guard(ptr,std::free);
    codec(status);
    files_.emplace(std::move(name),Entry{{ptr,ptr+size},uint32_t(bytes.size()),lodepng_crc32(src,bytes.size())});
}
void AssetPack::addFile(std::string name,const std::filesystem::path& path) {
    add(std::move(name),readBytes(path,maxFile));
}
size_t AssetPack::memoryBytes() const {
    size_t result=8;
    for(auto& [name,entry]:files_) result+=name.size()+entry.compressed.size()+16;
    return result;
}
void AssetPack::save(const std::filesystem::path& path) const {
    if(memoryBytes()>maxPack) throw std::length_error("Pack exceeds 512 MiB");
    std::ofstream stream;
    stream.exceptions(std::ios::failbit|std::ios::badbit);
    stream.open(path,std::ios::binary);
    auto number=[&](uint32_t n){for(int i=0;i<4;++i) stream.put(char(n>>(8*i)));};
    stream.write("PXA1",4);number(uint32_t(files_.size()));
    for(auto& [name,entry]:files_) {
        number(uint32_t(name.size()));number(uint32_t(entry.compressed.size()));
        number(entry.size);number(entry.crc);
        stream.write(name.data(),name.size());
        stream.write(reinterpret_cast<const char*>(entry.compressed.data()),entry.compressed.size());
    }
    stream.close();
}
AssetPack AssetPack::load(const std::filesystem::path& path) {
    auto bytes=readBytes(path,maxPack);
    if(bytes.size()<8 || std::memcmp(bytes.data(),"PXA1",4)) throw std::runtime_error("Invalid pack header");
    size_t offset=4;
    auto number=[&]{
        if(bytes.size()-offset<4) throw std::runtime_error("Truncated pack header");
        uint32_t n=0;
        for(int i=0;i<4;++i) n|=uint32_t(bytes[offset++])<<(8*i);
        return n;
    };
    auto count=number();
    if(count>65536) throw std::length_error("Too many pack entries");
    AssetPack pack;
    for(uint32_t i=0;i<count;++i) {
        auto n=number(),c=number(),raw=number(),crc=number();
        if(n>4096||raw>maxFile||!c||uint64_t(n)+c>bytes.size()-offset)
            throw std::runtime_error("Invalid pack length");
        std::string name(reinterpret_cast<const char*>(bytes.data()+offset),n);
        nameCheck(name);
        offset+=n;
        auto start=bytes.data()+offset;
        if(!pack.files_.emplace(name,Entry{{start,start+c},raw,crc}).second)
            throw std::runtime_error("Duplicate pack key");
        offset+=c;
    }
    if(offset!=bytes.size()) throw std::runtime_error("Trailing pack data");
    return pack;
}
std::vector<std::string> AssetPack::keys() const {
    std::vector<std::string> result;
    result.reserve(files_.size());
    for(auto& item:files_) result.push_back(item.first);
    return result;
}
std::vector<uint8_t> AssetPack::read(std::string_view name) const {
    auto it=files_.find(name);
    if(it==files_.end()) throw std::out_of_range("Unknown pack key");
    auto& entry=it->second;
    auto settings=lodepng_default_decompress_settings;
    settings.max_output_size=std::max(1u,entry.size);
    unsigned char* ptr=nullptr;
    size_t n=0;
    unsigned status=lodepng_zlib_decompress(&ptr,&n,entry.compressed.data(),entry.compressed.size(),&settings);
    std::unique_ptr<unsigned char,decltype(&std::free)> guard(ptr,std::free);
    codec(status);
    if(n!=entry.size || lodepng_crc32(ptr,n)!=entry.crc) throw std::runtime_error("Pack checksum mismatch");
    if(!n) return {};
    return {ptr,ptr+n};
}
std::string AssetPack::text(std::string_view name) const {
    auto bytes=read(name);
    return {bytes.begin(),bytes.end()};
}
Sprite AssetPack::sprite(std::string_view name) const {
    auto bytes=read(name);
    lodepng::State state;
    unsigned w=0,h=0;
    codec(lodepng_inspect(&w,&h,&state,bytes.data(),bytes.size()));
    if(w>4096||h>4096||!validResolution({int(w),int(h)})) throw std::length_error("Invalid packed PNG dimensions");
    std::vector<uint8_t> rgba;
    codec(lodepng::decode(rgba,w,h,bytes));
    Sprite s{int(w),int(h),std::vector<Color>(size_t(w)*h)};
    std::memcpy(s.pixels.data(),rgba.data(),rgba.size());
    return s;
}
void Localization::define(std::string language,Json dictionary) {
    nameCheck(language);
    if(!dictionary.is_object()) throw std::invalid_argument("Expected a string dictionary");
    for(auto& v:dictionary) if(!v.is_string()) throw std::invalid_argument("Translation must be text");
    bundles_[std::move(language)]=std::move(dictionary);
}
void Localization::load(std::string language,const std::filesystem::path& path) {
    define(std::move(language),readJson(path));
}
void Localization::select(std::string language,std::string fallback) {
    language_=std::move(language);fallback_=std::move(fallback);
}
std::string Localization::get(std::string_view key,const Json& values) const {
    std::string value(key);
    for(std::string_view locale:{std::string_view(language_),std::string_view(language_).substr(0,language_.find('-')),
                                 std::string_view(fallback_)}) {
        auto it=bundles_.find(locale);
        if(it==bundles_.end() || !it->second.contains(key)) continue;
        value=it->second.at(key).get<std::string>();break;
    }
    std::string output;
    for(size_t i=0;i<value.size();) {
        if(value[i]=='{' && i+1<value.size() && value[i+1]=='{') {output+='{';i+=2;continue;}
        if(value[i]=='{' ) {
            auto end=value.find('}',i+1);
            if(end==std::string::npos) {output.append(value,i);break;}
            auto it=values.find(value.substr(i+1,end-i-1));
            if(it!=values.end()) output+=it->is_string()?it->get<std::string>():it->dump();
            else output.append(value,i,end-i+1);
            i=end+1;
        } else output+=value[i++];
    }
    return output;
}
} // namespace px
