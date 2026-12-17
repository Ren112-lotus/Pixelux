#include <pixelux/diagnostics.hpp>
#include <pixelux/content.hpp>
#include "check.hpp"
#include <fstream>
#include <set>

namespace fs=std::filesystem;
namespace {
void put(const fs::path& file,std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file,std::ios::binary)<<text;
}
std::vector<uint8_t> bytes(const fs::path& file) {
    std::ifstream in(file,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
px::Sprite image(int w,int h,px::Color c=0xff3366ccu) {
    return {w,h,std::vector<px::Color>(size_t(w)*h,c)};
}
// Empty code matches any finding.
const px::Diagnostic* find(const px::Diagnostics& d,std::string_view code,std::string_view fileEnd={}) {
    for(auto& item:d) {
        auto name=item.file.generic_string();
        if((code.empty() || item.code==code) && (fileEnd.empty() || name.ends_with(fileEnd))) return &item;
    }
    return nullptr;
}
// A 1x1 PNG with 16 bits per channel, using a stored deflate block.
std::vector<uint8_t> png16() {
    auto be=[](std::vector<uint8_t>& v,uint32_t n){for(int s=24;s>=0;s-=8) v.push_back(uint8_t(n>>s));};
    auto chunk=[&](std::vector<uint8_t>& out,const char* type,std::vector<uint8_t> data) {
        be(out,uint32_t(data.size()));
        size_t start=out.size();
        out.insert(out.end(),type,type+4);
        out.insert(out.end(),data.begin(),data.end());
        uint32_t crc=0xffffffffu;
        for(size_t i=start;i<out.size();++i) {
            crc^=out[i];
            for(int k=0;k<8;++k) crc=(crc>>1)^(0xedb88320u&(0u-(crc&1)));
        }
        be(out,~crc);
    };
    std::vector<uint8_t> out{0x89,'P','N','G',0x0d,0x0a,0x1a,0x0a},header;
    be(header,1);be(header,1);
    header.insert(header.end(),{16,6,0,0,0});
    chunk(out,"IHDR",header);
    std::vector<uint8_t> raw{0,0x12,0x34,0x56,0x78,0x9a,0xbc,0xff,0xff};
    uint32_t a=1,b=0;
    for(auto c:raw) {a=(a+c)%65521;b=(b+a)%65521;}
    std::vector<uint8_t> z{0x78,0x01,0x01,uint8_t(raw.size()),0,uint8_t(~raw.size()),0xff};
    z.insert(z.end(),raw.begin(),raw.end());
    be(z,(b<<16)|a);
    chunk(out,"IDAT",z);
    chunk(out,"IEND",{});
    return out;
}
}

int main() {
    return test::run([] {
        // Catalog: unique, ordered, stable prefix.
        std::set<std::string_view> ids;
        std::string_view previous;
        for(auto& c:px::diagnosticCatalog()) {
            CHECK(c.id.size()==6 && c.id.starts_with("PX"));
            CHECK(ids.insert(c.id).second);
            CHECK(previous<c.id);
            previous=c.id;
        }
        CHECK(px::findDiagnosticCode("PX2001")==&px::diagnosticCatalog()[6]);
        CHECK(px::findDiagnosticCode("PX9999")==nullptr);
        CHECK(px::parseSeverity("warning")==px::Severity::Warning && !px::parseSeverity("fatal"));
        CHECK(px::parseAssetKind("locale")==px::AssetKind::Localization && !px::parseAssetKind("video"));

        // JSON syntax errors carry line, column and the parser's reason.
        {
            px::Diagnostics d;
            CHECK(!px::parseJson("{\n  \"hp\": 3,\n  \"name\": }","enemy.json",d));
            CHECK(d.size()==1 && d.items()[0].code=="PX2001");
            CHECK(d.items()[0].line==3 && d.items()[0].column==11);
            CHECK(d.items()[0].message.find("unexpected")!=std::string::npos);
            CHECK(px::formatDiagnostic(d.items()[0]).starts_with("enemy.json:3:11: error PX2001: "));
        }
        // Columns count characters, not bytes.
        {
            px::Diagnostics d;
            CHECK(!px::parseJson("{\"名前\": ,}","a.json",d));
            CHECK(d.items()[0].line==1 && d.items()[0].column==8);
        }
        // Duplicate keys are found with their JSON pointer, including inside arrays.
        {
            px::Diagnostics d;
            auto v=px::parseJson(R"({"a":{"b":1,"b":2},"c":[0,{"x/y":1,"x/y":2}],"d":[[],{"k":1,"k":1}]})","dup.json",d);
            CHECK(v && (*v)["a"]["b"]==2);
            CHECK(d.count("PX2003")==3 && d.count(px::Severity::Warning)==3 && !d.failed());
            CHECK(d.items()[0].pointer=="/a/b");
            CHECK(d.items()[1].pointer=="/c/1/x~1y");
            CHECK(d.items()[2].pointer=="/d/1/k");
        }
        {
            px::Diagnostics d;
            std::string deep(40,'[');deep+=std::string(40,']');
            CHECK(!px::parseJson(deep,"deep.json",d,16));
            CHECK(d.count("PX2002")==1);
            px::Diagnostics ok;
            CHECK(px::parseJson(deep,"deep.json",ok,64) && ok.empty());
        }
        {
            px::Diagnostics d;
            CHECK(px::parseJson("\xEF\xBB\xBF{}","bom.json",d));
            CHECK(d.count("PX2005")==1 && !d.failed());
        }

        CHECK(px::validUtf8("ASCII, 日本語, 🙂"));
        size_t at=99;
        CHECK(!px::validUtf8("ok\xC0\xAF",&at) && at==2);       // overlong
        CHECK(!px::validUtf8("\xED\xA0\x80"));                   // surrogate
        CHECK(!px::validUtf8("abc\xE3\x81",&at) && at==3);       // truncated
        CHECK(!px::validUtf8("\xF4\x90\x80\x80"));               // above U+10FFFF

        CHECK(px::globMatch("*.json","data/enemies/slime.json"));
        CHECK(px::globMatch("data/*.json","data/a.json"));
        CHECK(!px::globMatch("data/*.json","data/x/a.json"));
        CHECK(px::globMatch("data/**/*.json","data/a.json"));
        CHECK(px::globMatch("data/**/*.json","data/x/y/a.json"));
        CHECK(px::globMatch("**/locale/??.json","game/locale/ja.json"));
        CHECK(!px::globMatch("**/locale/??.json","game/locale/en-US.json"));
        CHECK(px::globMatch("build","out/build"));

        test::Sandbox box("diagnostics");
        auto root=box.path/"game";

        // PNG checks from bytes: signature, CRC, dimension limits, 16-bit depth.
        {
            auto file=box.path/"one.png";
            image(5,3).save(file);
            auto png=bytes(file);
            px::Diagnostics d;
            auto decoded=px::decodePng(png,"one.png",d);
            CHECK(decoded && decoded->w==5 && decoded->h==3 && decoded->pixels[7]==0xff3366ccu && d.empty());
            px::ValidationOptions small;
            small.maxImageSide=4;
            CHECK(!px::decodePng(png,"one.png",d,small) && d.count("PX3003")==1);
            auto corrupt=png;
            corrupt[corrupt.size()-20]^=0x55;
            CHECK(!px::decodePng(corrupt,"one.png",d) && d.count("PX3002")==1);
            std::vector<uint8_t> text{'h','i'};
            CHECK(!px::decodePng(text,"one.png",d) && d.count("PX3001")==1);
            px::Diagnostics deep;
            auto wide=px::decodePng(png16(),"deep.png",deep);
            CHECK(wide && wide->w==1 && wide->pixels[0]==0xff9a5612u);  // high bytes, 0xAABBGGRR
            CHECK(wide && deep.count("PX3004")==1 && !deep.failed());
        }

        // A project tree with one example of each finding.
        put(root/"data/enemies/slime.json",R"({"name":"Slime","sprite":"sprites/slime.png","hp":3})");
        put(root/"data/enemies/bat.json",R"({"name":"Bat","sprite":"sprites/Bat.png","hp":-1,"hp":2})");
        put(root/"data/enemies/ghost.json",R"({"name":"Ghost","hp":0})");
        put(root/"data/broken.json","{\"a\": [1, 2,]}");
        put(root/"data/escape.json",R"({"music":"../outside.ogg"})");
        put(box.path/"outside.ogg","OggS");
        image(4,4).save(root/"sprites/slime.png");
        image(4,4).save(root/"sprites/bat.png");
        put(root/"sprites/fake.png","not an image");
        put(root/"locale/en.json",R"({"greet":"Hello {name}","quit":"Quit","coins":"{n} coins"})");
        put(root/"locale/ja.json",R"({"greet":"こんにちは {player}","coins":"{n 枚"})");
        put(root/"notes.txt","bad \xff byte");
        put(root/".cache/junk.json","{");
        put(root/"tmp/ignored.json","{");
        put(root/"readme.bin","binary");
        // Real content written by the engine's own writers is accepted.
        px::AtlasBuilder builder;
        builder.add("hero",image(6,4));
        builder.add("tree",image(3,9,0xff00ff00u));
        auto atlas=builder.pack();
        atlas.save(root/"atlas/ui.png",root/"atlas/ui.json");
        image(4,4).save(root/"atlas/small.png");
        put(root/"atlas/small.json",R"({"a":[0,0,2,2,0,0,2,2],"b":[3,3,2,2,0,0,2,2],"c":[0,0,1]})");
        px::SaveFile saver(1);
        saver.save(root/"saves/ok.json",px::Json{{"coins",7}});
        saver.save(root/"saves/bad.json",px::Json{{"coins",7}});
        {
            auto save=px::readJson(root/"saves/bad.json");
            save["data"]["coins"]=9999;
            put(root/"saves/bad.json",save.dump());
        }
        px::AssetPack pack;
        pack.add("a.txt",std::span<const uint8_t>(reinterpret_cast<const uint8_t*>("hello"),5));
        fs::create_directories(root/"packs");
        pack.save(root/"packs/ok.pxa");

        px::Validator validator;
        validator.ignore("tmp/**");
        constexpr px::DiagnosticCode positive{"GAME001",px::Severity::Error,"Hit points must be positive"};
        int ruleRuns=0;
        validator.rule("data/enemies/*.json",[&](const px::Json& v,px::ValidationContext& c) {
            ++ruleRuns;
            if(v.value("hp",0)<=0) c.report(positive,"hp must be positive","/hp",{{"hp",v.value("hp",0)}});
        });
        auto result=validator.run(root);
        auto& d=result.diagnostics;
        CHECK(ruleRuns==3);
        CHECK(find(d,"GAME001","ghost.json") && find(d,"GAME001","ghost.json")->pointer=="/hp");
        CHECK(result.skipped==2);   // tmp/ignored.json and readme.bin; hidden folders are not listed
        CHECK(!find(d,"PX2001","junk.json") && !find(d,"PX2001","ignored.json"));
        CHECK(find(d,"PX2001","data/broken.json") && find(d,"PX2001","data/broken.json")->line==1);
        CHECK(find(d,"PX2003","bat.json") && find(d,"PX2003","bat.json")->pointer=="/hp");
        CHECK(!find(d,"GAME001","slime.json") && !find(d,"GAME001","bat.json"));  // last duplicate value is 2
        CHECK(find(d,"PX4402","escape.json"));
        CHECK(find(d,"PX3001","sprites/fake.png"));
        CHECK(find(d,"PX1004","notes.txt") && find(d,"PX1004","notes.txt")->column==5);
        // Letter case: a mismatch on Windows/macOS, a missing file on case-sensitive systems.
        CHECK(d.count("PX4403")+d.count("PX4401")==1 && (find(d,"PX4403","bat.json") || find(d,"PX4401","bat.json")));
        CHECK(!find(d,"PX4401","slime.json") && !find(d,"PX4403","slime.json"));
        CHECK(find(d,"PX4102","ja.json") && find(d,"PX4102","ja.json")->pointer=="/quit");
        CHECK(find(d,"PX4104","ja.json") && find(d,"PX4104","ja.json")->pointer=="/greet");
        CHECK(find(d,"PX4103","ja.json") && find(d,"PX4103","ja.json")->pointer=="/coins");
        CHECK(!find(d,"PX4001","atlas/ui.json") && !find(d,"PX4002","atlas/ui.json"));
        CHECK(find(d,"PX4002","atlas/small.json") && find(d,"PX4002","atlas/small.json")->pointer=="/b");
        CHECK(find(d,"PX4001","atlas/small.json") && find(d,"PX4001","atlas/small.json")->pointer=="/c");
        CHECK(!find(d,"PX4201","saves/ok.json") && find(d,"PX4201","saves/bad.json"));
        CHECK(!find(d,"","packs/ok.pxa"));
        CHECK(d.failed() && d.failed(px::Severity::Warning));
        // Every reported file is shown relative to the input folder as given.
        for(auto& item:d) CHECK(item.file.generic_string().starts_with(root.generic_string()));

        // Deterministic: the same tree gives byte-identical machine output.
        auto again=validator.run(root);
        CHECK(again.diagnostics.json().dump()==d.json().dump());
        CHECK(again.files==result.files);
        for(size_t i=1;i<d.size();++i) {
            auto& a=d.items()[i-1];
            auto& b=d.items()[i];
            CHECK(a.file.generic_string()<=b.file.generic_string());
        }
        // The machine format round-trips.
        for(auto& item:d) {
            px::Json j=item;
            auto back=j.get<px::Diagnostic>();
            CHECK(back.code==item.code && back.severity==item.severity && back.pointer==item.pointer &&
                  back.file==item.file && back.line==item.line && back.context==item.context);
        }

        // Kind overrides and options.
        px::Validator forced;
        forced.kind("data/broken.json",px::AssetKind::Skip).ignore("locale");
        auto partial=forced.run(root);
        CHECK(!find(partial.diagnostics,"PX2001","broken.json"));
        CHECK(!find(partial.diagnostics,"PX4102"));
        px::ValidationOptions quiet;
        quiet.checkReferences=false;
        auto noRefs=px::Validator(quiet).run(root);
        CHECK(noRefs.diagnostics.count("PX4402")==0 && noRefs.diagnostics.count("PX4401")==0);
        px::ValidationOptions hidden;
        hidden.includeHidden=true;
        CHECK(find(px::Validator(hidden).run(root).diagnostics,"PX2001","junk.json"));

        // Single files and missing inputs.
        fs::path inputs[]{root/"sprites/slime.png",box.path/"missing"};
        auto single=px::Validator().run(inputs);
        CHECK(single.files==1 && single.diagnostics.size()==1 && single.diagnostics.items()[0].code=="PX1005");

        // A valid project passes cleanly.
        auto clean=box.path/"clean";
        put(clean/"data/item.json",R"({"icon":"icons/coin.png"})");
        image(2,2).save(clean/"icons/coin.png");
        put(clean/"locale/en.json",R"({"coin":"{n} coin"})");
        put(clean/"locale/ja.json",R"({"coin":"{n} 枚"})");
        auto ok=px::Validator().run(clean);
        CHECK(ok.files==4 && ok.diagnostics.empty() && !ok.failed());

        // Exported content checks.
        px::Diagnostics shapes;
        px::validateLocalization(px::Json::array(),"x.json",shapes);
        px::validateAtlas(px::Json{{"a",{0,0,9,9,0,0,9,9}}},{4,4},"x.json",shapes);
        CHECK(shapes.count("PX4101")==1 && shapes.count("PX4002")==1);
    });
}
