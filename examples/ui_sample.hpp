#pragma once
#include "lake.hpp"
#include "ui_art.hpp"

namespace satchel {
struct Item {
    std::string_view name,kind,description;
    int count;
};
constexpr Item items[]={
    {"月灯りの結晶","鉱石","湖の底で月の光を集めた結晶。\n夜になると、淡い音を奏でる。",3},
    {"朝焼けの小瓶","薬","木の実の甘い香りがする薬。\n冷えた指先まで温かくなる。",5},
    {"風読みの草","素材","風の向きに合わせて揺れる。\nすり潰すと爽やかに香る。",12},
    {"星すぐり","食べ物","湖畔の茂みで実る赤い果実。\n旅人の小さなおやつ。",8},
    {"旅の手帳","道具","行く先々の思い出を書き留めた。\n頁の間には小さな押し花。",1},
    {"星のかけら","鉱石","遠い空から降ってきたかけら。\n握るとほんのり温かい。",2},
    {"空色の羽根","素材","渡り鳥が落とした軽い羽根。\n日の光を透かすと空の色。",6},
    {"古い羅針盤","道具","北の山を指す真鍮の羅針盤。\n裏側に小さな傷がある。",1},
    {"夕暮れ茸","食べ物","雨上がりの森に生える。\n焼くと香ばしい。",4},
    {"薄紅の花","素材","風に乗って旅をする小さな花。\n春の終わりにだけ咲く。",9},
    {"塔の鍵","道具","古い塔の扉を開ける鍵。\n鈴のような音がする。",1},
    {"虹色の貝殻","素材","さざ波が運んできた貝殻。\n耳を寄せると潮騒が聞こえる。",7}
};
constexpr int slots=15;
constexpr UI::Id sortMenu=500,confirmBox=600;
struct Satchel final : Game {
    std::unique_ptr<Game> lake=lake::makeLake(4,211);
    Font font=Font::system();
    UI ui{font};
    std::array<Image,Count> icons;
    std::array<int,slots> bag;
    std::string name="星の旅人";
    int selected=0,quick=-1,pending=-1,forcedWidth=0;
    bool settings=false,switchPage=false,open=true,hints=true,moving=true,pickUp=false;
    float time=0,elapsed=0,dim=.30f,offset=0;
    ScreenTransition page;
    UIMotion entrance{.duration=.20f,.offset={0,24},.scale=1,.curve=Ease::OutQuad};
    NineSlice outer=frame(rgb(0x121c30),rgb(0xb28960),rgb(0x4f4b50),2);
    NineSlice detail=frame(rgb(0x17283c),rgb(0x345069),rgb(0x20384b));
    UISkin slot;
    Satchel() {
        for(int i=0;i<Count;++i) icons[i]=makeIcon(i);
        for(int i=0;i<slots;++i) bag[i]=i<12?i:-1;
        auto& t=ui.theme;
        t.accent=ice;t.text=paper;t.track=rgb(0x355066);
        t.fontSize=20;t.padding=9;t.scrim=rgb(0x040817,180);
        t.button.normal=frame(rgb(0x243b50),rgb(0x507085),rgb(0x314d63));
        t.button.hover=frame(rgb(0x305768),rgb(0x7acaca),rgb(0x497184));
        t.button.pressed=frame(rgb(0x193849),rgb(0x6c988f),rgb(0x1f364a));
        t.button.focused=t.button.hover;
        slot.normal=frame(rgb(0x1c2c44),rgb(0x354761),rgb(0x263852));
        slot.hover=frame(rgb(0x224252),ice,rgb(0x426577));
        slot.focused=slot.hover;
        slot.pressed=t.button.pressed;
        slot.selected=frame(rgb(0x1d4852),gold,rgb(0x4e6660),2);
    }
    void update(Context& c,float dt) override {
        time+=dt;elapsed+=dt;
        auto& in=c.input;
        if(!ui.editing() && !ui.topPopup() && !ui.dragging() && !page.active()) {
            if(in.pressed(Key::Num1)) forcedWidth=800;
            if(in.pressed(Key::Num2)) forcedWidth=960;
            if(in.pressed(Key::Num3)) forcedWidth=1120;
            if(in.pressed(Key::Num0)) forcedWidth=0;
            if(in.pressed(Key::F2) && open) switchPage=true;
            if(in.pressed(Key::M)||in.pads[0].pressed(PadButton::Start)) open=!open;
            if(in.pressed(Key::Escape)||in.pads[0].pressed(PadButton::B)) {
                if(open && settings) switchPage=true;
                else if(open) open=false;
                else c.quit=true;
            }
        }
        entrance.duration=moving?.2f:0;
        entrance.advance(open,dt);page.advance(dt);
        Context world=c;
        world.input={};
        if(!entrance.visible()) {
            world.input=ui.gameInput(in);
            // The sample owns the display shortcuts and the menu.
            world.input.edge.fill(false);
        }
        lake->update(world,dt);
    }
    void text(Rect r,std::string_view str,int size,Color color,Align align=Align::Start) {
        int pad=ui.theme.padding,fs=ui.theme.fontSize;
        auto old=ui.theme.text;
        ui.theme.fontSize=size;ui.theme.text=color;ui.theme.padding=0;
        ui.label(r,str,align);
        ui.theme.text=old;ui.theme.fontSize=fs;ui.theme.padding=pad;
    }
    void line(int x,int y,int w,Color color) {ui.panel({x,y,w,1},color);}
    void diamond(int x,int y,int radius,Color c) {
        for(int i=-radius;i<=radius;++i) {
            int half=radius-std::abs(i);
            line(x-half,y+i,half*2+1,c);
        }
    }
    void ornament(int x,int y,int w) {
        line(x,y,w,rgb(0x5c5260));
        int mid=x+w/2;
        for(int i:{-1,1}) {
            diamond(mid+12*i,y,2,gold);diamond(mid+22*i,y,1,gold);
        }
        diamond(mid,y,5,gold);diamond(mid,y,3,night);diamond(mid,y,1,ice);
    }
    void header(Rect r) {
        int x=r.x+23,y=r.y+13,end=r.x+r.w-24;
        ui.image({x,y,44,44},*icons[settings?Gear:Bag]);
        text({x+55,y,r.w/2,44},settings?"表示と操作":"旅のかばん",34,paper);
        if(settings) {
            if(ui.button(10,{end-118,y+4,118,36},"かばんに戻る")) switchPage=true;
        } else {
            text({end-406,y,202,44},name,19,muted,Align::End);
            ui.image({end-184,y+9,25,25},*icons[Coin]);
            text({end-152,y,66,44},"1,280",22,gold);
            if(ui.imageButton(10,{end-46,y,46,44},*icons[Gear])) switchPage=true;
            if(hints) ui.tooltip(10,"表示と操作  [F2]");
        }
        ornament(x,r.y+68,r.w-46);
    }
    void inventory(Rect r) {
        auto panes=Layout(r,Layout::Axis::Row,20).split({{0,1},{276,.14f,336}});
        auto left=panes[0];
        Rect sort{left.x+left.w-112,left.y,112,34};
        int count=int(std::count_if(bag.begin(),bag.end(),[](int item){return item>=0;}));
        text({left.x+2,left.y,115,34},"持ちもの",23,paper);
        text({left.x+104,left.y,98,34},std::to_string(count)+"  /  15",19,muted);
        if(ui.button(20,sort,"並べ替え")) ui.openPopup(sortMenu);
        auto cells=Grid::responsive(inset(left,{0,46,0,0}),slots,58,{7,7},5);
        std::optional<std::pair<int,int>> swap;
        for(int i=0;i<slots;++i) {
            auto box=cells.cell(i);
            int item=bag[i];
            auto id=UI::Id(100+i);
            if(item>=0) {
                if(ui.imageButton(id,box,*icons[item],selected==item,&slot)) selected=item;
                ui.dragSource(id,{1,uint64_t(item),icons[item],{52,52}});
                if(pickUp) ui.carry(id,{1,uint64_t(item),icons[item],{52,52}});
                if(hints) ui.tooltip(id,items[item].name);
                int qty=items[item].count;
                if(qty>1) {
                    auto n=std::to_string(qty);
                    Rect q{box.x+box.w-33,box.y+box.h-25,25,22};
                    text({q.x+1,q.y+2,q.w,q.h},n,19,night,Align::End);
                    text(q,n,19,paper,Align::End);
                }
                if(item==quick) diamond(box.x+9,box.y+9,4,gold);
            } else {
                ui.interact(id,box);
                ui.panel(box,ui.state(id).focused?slot.focused:slot.normal);
                int x=box.x+box.w/2,y=box.y+box.h/2;
                diamond(x,y,3,rgb(0x43516b));diamond(x,y,1,rgb(0x1c2c44));
            }
            if(auto drop=ui.dropTarget(box,1,id)) swap={{int(drop->source)-100,i}};
        }
        if(swap) {
            auto [from,to]=*swap;
            std::swap(bag[from],bag[to]);selected=bag[to];ui.focus(100+to);
        }
        describe(panes[1]);
        Rect menu{sort.x+sort.w-160,sort.y+sort.h+3,160,92};
        if(ui.beginPopup(sortMenu,menu)) {
            ui.panel(menu,detail);
            Layout list(inset(menu,{6,6,6,6}));
            if(ui.button(501,list.next(38),"種類順")) {
                std::stable_sort(bag.begin(),bag.end(),[](int a,int b){return (a<0?99:a)<(b<0?99:b);});
                ui.closePopup();
            }
            if(ui.button(502,list.next(38),"個数の多い順")) {
                std::stable_sort(bag.begin(),bag.end(),[](int a,int b){
                    return (a<0?0:items[a].count)>(b<0?0:items[b].count);
                });
                ui.closePopup();
            }
            ui.endPopup();
        }
    }
    void describe(Rect r) {
        ui.panel(r,detail);
        const auto& item=items[selected];
        int cx=r.x+r.w/2,base=r.y+r.h-14;
        int size=std::clamp(r.h-166,72,126);
        int cy=r.y+(r.h-142)/2;
        text({r.x+16,r.y+10,88,24},item.kind,18,ice);
        text({r.x+r.w-89,r.y+10,72,24},"× "+std::to_string(item.count),18,gold,Align::End);
        // A small halo and diamond filigree, kept inside this card.
        for(int i=0;i<10;++i) diamond(cx,cy,size/2+13-i*4,rgb(0x34bfd4,8));
        for(int i=0;i<18;++i) {
            int dx=26+(i*23)%75,dy=((i*43)%77)-38;
            float wave=moving?std::sin(i*13.f+time*3):.3f;
            diamond(cx+(i%2?dx:-dx),cy+dy,i%4==0?2:1,alpha(i%3?ice:gold,unsigned(136+106*wave)));
        }
        int bob=moving?int(3*std::sin(2.5f*time)):0;
        ui.image({cx-size/2,cy-size/2+bob,size,size},*icons[selected]);
        text({r.x,base-133,r.w,36},item.name,28,paper,Align::Center);
        RichText description;
        description.text(item.description);
        ui.rich({r.x+6,base-92,r.w-12,48},description,
                {.size=19,.color=muted,.leading=2,.align=Align::Center});
        auto previous=ui.theme.button;
        ui.theme.button=action;
        if(ui.button(31,{r.x+16,base-39,r.w-32,39},quick==selected?"登録を外す":"お気に入りに登録")) {
            pending=selected;
            ui.openPopup(confirmBox,Popup::Modal);
        }
        ui.theme.button=previous;
    }
    UISkin action{
        frame(rgb(0x235452),rgb(0x77cfb0),rgb(0x458878)),
        frame(rgb(0x317063),gold,rgb(0x71ad80)),
        frame(rgb(0x193d43),ice,rgb(0x193d43))};
    void options(Rect r) {
        auto parts=Layout(r,Layout::Axis::Row,22).split({{280,2},{245,1}});
        Rect p=parts[0];
        int gap=p.h<340?6:8;
        auto area=ui.scroll(70,p,offset,299+8*gap);
        Layout form(inset(area,{0,0,10,0}),Layout::Axis::Column,gap);
        text(form.next(25),"旅人の名前",20,gold);
        ui.field(71,form.next(36),name,12);
        text(form.next(25),"背景の暗さ   "+std::to_string(int(dim*100+.5f))+" %",20,gold);
        ui.slider(72,form.next(31),dim,0,.9f,.05f);
        ui.checkbox(73,form.next(39),"選択時の発光と動き",moving);
        ui.checkbox(74,form.next(39),"アイテムのヒント",hints);
        text(form.next(26),"画面の切り替え",20,gold);
        auto buttons=Layout(form.next(39),Layout::Axis::Row,5).split({{},{},{}});
        for(int n=0;n<3;++n) {
            auto style=ui.theme.button;
            if(n==int(mode)) ui.theme.button=action;
            if(ui.button(80+n,buttons[n],n==0?"フェード":n==1?"スライド":"ワイプ")) mode=Transition(n);
            ui.theme.button=style;
        }
        if(ui.button(89,form.next(39),"初期設定に戻す")) {
            dim=.30f;moving=hints=true;name="星の旅人";mode=Transition::Fade;
        }
        ui.popClip();
        auto card=parts[1];
        ui.panel(card,detail);
        auto box=inset(card,{16,14,16,14});
        text({box.x,box.y,box.w,32},"手紙のプレビュー",23,gold);
        auto note=RichText::parse("[color=#9df6db][wave]月明かりの湖へ[/wave][/color][br][br]"
            "[icon=moon]  [color=#ffd780]月灯りの結晶[/color]を[br]見つけたよ。[br]"
            "湖の底で [pulse]きらきら[/pulse] と[br]輝いていたんだ。",[&](auto){return icons[Crystal];});
        TextStyle style{.size=20,.color=paper,.leading=5};
        if(moving) style.reveal=size_t(std::fmod(time,8.f)*15);
        ui.rich(inset(box,{0,48,0,0}),note,style);
    }
    Transition mode=Transition::Fade;
    void confirm(Rect main) {
        Rect box=anchor(main,{404,216},{.5f,.5f},{.5f,.5f});
        if(!ui.beginPopup(confirmBox,box)) return;
        ui.panel(box,outer);
        auto title=items[pending].name;
        ui.image({box.x+box.w/2-30,box.y+14,60,60},*icons[pending]);
        text({box.x,box.y+74,box.w,34},title,27,gold,Align::Center);
        bool remove=pending==quick;
        text({box.x,box.y+110,box.w,28},remove?"お気に入りから外しますか？":"お気に入りに登録しますか？",
             20,paper,Align::Center);
        auto row=Grid({box.x+24,box.y+150,box.w-48,42},2,1,{14,0});
        if(ui.button(601,row.cell(0),"戻る")) ui.closePopup();
        auto skin=ui.theme.button;
        ui.theme.button=action;
        if(ui.button(602,row.cell(1),remove?"外す":"登録する")) {
            quick=remove?-1:pending;ui.closePopup();
        }
        ui.theme.button=skin;
        ui.endPopup();
    }
    void draw(Frame& f,const Context& c) override {
        lake->draw(f,c);
        float dt=elapsed;elapsed=0;
        int units=forcedWidth?forcedWidth/16:std::clamp(std::min(c.framebuffer.w/16,c.framebuffer.h/9),50,70);
        Size size{units*16,units*9};
        auto& layer=f.overlay(size);
        Rect screen{0,0,size.w,size.h};
        ui.begin(layer,c.frameInput,{},dt);
        pickUp=c.frameInput.pressed(Key::X)||c.frameInput.pads[0].pressed(PadButton::X);
        if(!entrance.visible()) {
            ui.panel({14,size.h-46,212,32},rgb(0x10192e,219));
            text({21,size.h-46,201,32},"M   かばん    Esc   終了",18,paper);
            ui.end();return;
        }
        if(!open || page.active()) ui.blockInput();
        ui.theme.response=moving?.1f:0;
        ui.theme.glow=moving?5:0;
        ui.theme.pulse=moving?.22f:0;
        ui.theme.press=moving?2:0;
        ui.theme.lift=moving?2:0;
        ui.pushOpacity(entrance.opacity());
        ui.panel(screen,alpha(night,unsigned(dim*255)));
        int margin=units-42;
        Rect main=entrance.bounds(inset(screen,{margin*3+13,margin*2+7,margin*3+13,margin*2+7}));
        ui.captureMouse(main);
        ui.panel({main.x+3,main.y+7,main.w,main.h},rgb(0x060719,110));
        ui.panel(main,outer);
        header(main);
        Rect body=inset(main,{25,84,25,61});
        if(settings) options(body);
        else inventory(body);
        int bottom=main.y+main.h-46;
        line(main.x+25,bottom,main.w-50,rgb(0x344459));
        if(settings) {
            text({main.x+25,bottom,main.w-50,41},"Tab   次へ      ← →   調整      Esc   かばんに戻る",17,muted);
        } else {
            text({main.x+25,bottom,main.w-50,41},ui.dragging()?
                "離す / Enter   ここに置く      Esc   取消":
                "ドラッグ / X   入れ替え      F2   設定      M   閉じる",17,muted);
            if(quick>=0) {
                ui.image({main.x+main.w-205,bottom+6,28,28},*icons[quick]);
                text({main.x+main.w-169,bottom,140,41},items[quick].name,17,gold,Align::End);
            } else text({main.x+main.w-246,bottom,220,41},"矢印キー   選択      Enter   決定",17,muted,Align::End);
        }
        confirm(screen);
        ui.popOpacity();
        ui.end();
        if(switchPage && !ui.topPopup()) {
            page.start(layer,mode,moving?.21f:0);
            settings=!settings;switchPage=false;ui.focus(0);
        } else page.draw(layer);
    }
};
} // namespace satchel
