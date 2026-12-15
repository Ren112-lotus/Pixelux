# Pixelux 1.0 UI ガイド

1画面で最大16か所に異なる効果を付ける手順は [領域ごとのUI効果](Pixelux15.md#領域ごとにuiの効果を変える)、従来の全体設定は [OverlayFX の設定](Pixelux12.md#カメラと-ui) を参照してください。

[開発ガイド](Runtime.md) ・ [サンプル](../examples/ui_sample.hpp) ・ [アイコンと装飾枠](../examples/ui_art.hpp) ・ [操作テスト](../tests/ui_controls.cpp)

![かばんの中身を選んで月灯りの結晶を表示したところ](UI.png)

## 旅のかばんを動かす

実行版の `PixeluxUI.exe` で試せます。ソースからは [ビルド手順](../README.md) に従い、プロジェクトのルートで次のコマンドを実行します。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/game --parallel 8 --target PixeluxUI
./build/game/PixeluxUI.exe
```

| 目的 | 操作 |
|---|---|
| 詳細を見る | クリック。または矢印キー、十字キー、左スティックで移動し Enter / A で決定 |
| 場所を入れ替える | アイコンを別のマスへドラッグ。キー操作では X で持ち上げ、空きマスや別の品を選んで Enter / A |
| 取り消す | Esc / B。ドラッグ、文字入力、ポップアップの順で、操作中のものを閉じます |
| ヒントを見る | アイコンにカーソルを置くか、キーで選んだまま少し待つ |
| 並べ替える | 「並べ替え」で種類順か個数順を選択。メニュー外を押すと閉じます |
| お気に入りを変更する | 右の登録ボタンを押し、確認画面で決定。選択した品に小さな金の印が付きます |
| 設定を変える | 歯車か F2。名前、背景の暗さ、発光と動き、ヒント、画面遷移を変更。下へスクロールすると初期設定に戻せます |
| UI の解像度を変える | 1 / 2 / 3 で 800×450 / 960×540 / 1120×630。0 でウィンドウに合わせて自動調整。背景は 480×270 のままです |
| かばんの開閉と終了 | M / Start で開閉。閉じた状態で Esc / B で終了 |

サンプルの変更は実行中だけ保持します。ゲームで永続化する場合は、並び順、品の識別子、個数、設定値などを [セーブデータ](Runtime.md#素材と保存) に含めます。

## 6.0 から移行する

- CMake の SDK は `find_package(Pixelux 1.0 CONFIG REQUIRED)` と `Pixelux::Pixelux` を使います。以前の SDK とは型のサイズが異なるため、ライブラリと利用側を一緒に再ビルドしてください。UI に追加ライブラリの手動設定は不要です。
- `#include <pixelux/ui.hpp>` または `<pixelux/runtime.hpp>` が入口です。`ui_design.hpp` にレイアウト、スキン、遷移、`ui_text.hpp` にフォントとリッチテキストがあります。
- 6.0 の `begin(canvas, input)`、`button`、`slider`、`checkbox`、`field`、`scroll`、`end()` は引き続き使えます。アニメーションは経過秒数を第4引数へ渡すと描画頻度に合わせられます。`draw` では `ui.begin(canvas, ctx.frameInput, {}, float(ctx.frameDelta))` と渡せます。省略時は 1/60 秒です。
- 同じフレーム内で部品とポップアップに一意のゼロ以外の ID を割り当てます。表示順や翻訳によって ID が変わらないようにします。マスと中身が入れ替わる場合は、マスの ID と品の識別子を分けます。

## 最小の画面

`UI` はフォーカスや編集中の選択範囲を持ちます。シーンやゲームのメンバーとして保持し、`draw` のたびに必要な部品を呼び出します。以下は単独で起動できる `main.cpp` です。

```cpp
#include <pixelux/ui.hpp>

struct Menu : px::Game {
    px::UI ui{px::Font::system()};
    bool glow=true, done=false;
    float dt=0;
    void update(px::Context& c,float step) override {
        dt+=step;
        if(done || c.input.pressed(px::Key::Escape)) c.quit=true;
    }
    void draw(px::Frame& f,const px::Context& c) override {
        f.canvas.clear(px::rgb(0x0b1426));
        auto& hud=f.overlay({960,540});
        ui.begin(hud,c.frameInput,{},dt);
        dt=0;
        auto area=px::anchor({0,0,960,540},{288,104},{.5f,.5f},{.5f,.5f});
        px::Layout column(area,px::Layout::Axis::Column,8);
        ui.checkbox(1,column.next(48),"Glow",glow);
        ui.theme.glow=glow?6:0;
        done=ui.button(2,column.next(48),"Close");
        ui.end();
    }
};
int main() {
    Menu menu;
    return px::run(menu);
}
```

`Frame::overlay` は光や減色の後で合成されます。UI 自体にもゲームと同じ効果をかけるには、`f.canvas` を UI の描画先にします。1フレーム中の選択や入力には `Context::frameInput` を使います。ゲームの固定更新で同じ決定処理を重ねないようにします。

## 位置と大きさを決める

| API | 使い方 |
|---|---|
| `inset` | 左、上、右、下の内側余白を引きます |
| `anchor` | 親の基準点に子の基準点を合わせ、最後にドット単位のオフセットを加えます。右下は両方とも `{1,1}` |
| `stretch` | 親を 0 ～ 1 とした始点・終点を指定します。横幅の半分や左右に余白を取った帯に使えます |
| `Layout::next` | 上から下、または左から右へ指定長を切り出し、残りを `remaining()` に残します |
| `Layout::split` | 残りを消費せず、最小幅・伸び率・最大幅で配分します。上限に達した分は他へ配分し、最小幅も入らない場合は比例縮小します |
| `Grid` | 列数と行数を指定します。`cell(index, spanX, spanY)` は左上を 0 として横に並べ、複数マスを連結できます |
| `Grid::responsive` | 領域、項目数、最小セル幅、余白、最大列数から行列を決めます。狭い場合も1列は確保します |

```cpp
void arrange(px::UI& ui,px::Rect area) {
    auto inside=px::inset(area,{12,12,12,12});
    auto panes=px::Layout(inside,px::Layout::Axis::Row,8)
        .split({px::Track::fixed(120),{80,2},{60,1,220}});
    ui.panel(panes[0],px::rgb(0x273047));
    auto grid=px::Grid::responsive(panes[1],12,48,{4,4},5);
    for(int i=0;i<12;++i) ui.button(100+i,grid.cell(i),std::to_string(i+1));
    ui.label(panes[2],"Details");
}
```

`Context::framebuffer` は実際の画面の画素数です。黒帯のある表示では `viewport(c.framebuffer,c.resolution,c.integerScale)` がゲーム部分です。`UI::begin` の第3引数は正規化されたカーソルを描画先のどこへ対応付けるかを指定します。通常は既定の全体でよく、部品の切り抜きだけなら `pushClip` と `popClip` を使います。

## 画像、9スライス、動き

`NineSlice` は四隅を保って画像を伸ばします。`border` と `source` は元画像の画素単位です。中央に縦横1画素以上を残してください。`tile=true` で中央と辺を繰り返し、`scale` で枠の整数倍率、`tint` で色と透明度を設定できます。小さな表示先では左右・上下の枠を比例縮小します。

```cpp
void configure(px::UI& ui,std::shared_ptr<const px::Sprite> atlas) {
    // Three 16 x 16 frames side by side.
    auto& skin=ui.theme.button;
    skin.normal={atlas,{4,4,4,4},{0,0,16,16}};
    skin.hover={atlas,{4,4,4,4},{16,0,16,16}};
    skin.pressed={atlas,{4,4,4,4},{32,0,16,16}};
    ui.theme.response=.10f;
    ui.theme.lift=2;
    ui.theme.press=3;
    ui.theme.glow=5;
    ui.theme.pulse=.2f;
}
```

- `imageButton` はアイコンの縦横比を保ちます。専用の `UISkin` と選択状態を渡せます。通常・ホバー・押下・フォーカス・選択・無効の画像に対応し、画像なしなら色で描きます。`ui.enabled=false` の間は操作を受け付けません。
- 自作部品には `interact(id,rect)` と `state(id)` を使い、`highlight` や `hold` の 0 ～ 1 の変化に応じてアイコンや枠を動かせます。
- `UIMotion` を保持し、毎回 `advance(open,dt)` を呼びます。`visible()` が真の間は `bounds(表示時の矩形)` に部品を配置し、`pushOpacity(motion.opacity())` と `popOpacity()` で描画を囲みます。途中で開閉を反転しても現在の位置から続きます。
- `ScreenTransition::start(旧画面,Transition::Fade,秒数)` で切り替え前のキャンバスを記録します。更新ごとに `advance(dt)`、新画面を描いた後に `draw(新画面)` を呼びます。`Slide` と `Wipe` も選べます。遷移中に操作させたくない場合は `begin` の直後に `blockInput()` を呼びます。

## 操作と入力の遮断

| 操作 | 標準の挙動 |
|---|---|
| Tab / Shift+Tab | 呼び出し順にフォーカスを移動。無効な部品は飛ばします |
| 矢印・十字キー・左スティック | 前フレームの部品の位置から移動先を探します。押し続けると繰り返します。スライダー上の左右は値の調整です |
| `neighbors(id,{.right=next})` | 部品を描いた後に呼ぶと、その方向の移動先を優先指定できます |
| Enter / Space / A | 決定。ゲームパッドは `ui.player` で 0 ～ 3 を選択します |
| `focus(id)` / `focus(0)` | 明示的にフォーカスを設定・解除します |
| `tooltip(id,文,秒数,最大幅)` | 部品の後に呼びます。表示を `end` まで保留し、手前の部品で説明が隠れないようにします |
| `scroll(id,範囲,offset,内容の高さ)` | ホイール、つまみのドラッグ、Page Up / Down、フォーカス追従が使えます。返された矩形を基準に配置し、最後に `popClip()` を呼びます |

`ui.gameInput(c.input)` は UI が使う入力を除いたコピーです。ポップアップ表示中はすべて、編集中やフォーカス中はキーと選択中のパッド、マウス操作中はポインター入力を遮断します。個別の判定には `capturesMouse()`、`capturesKeyboard()`、`editing()` が使えます。ボタンの間の余白も含めてマウス入力を止めるには、描画時に `ui.captureMouse(パネルの矩形)` を呼びます。

固定更新が描画より先に来る場合、利用できるのは直近で描いた部品の位置です。メニューを開くフレームから移動を完全に止めたいときは、ゲーム側でもメニュー表示中の操作を止めてください。ポーズ中に何を更新するかはシーン側が決めます。

### 持ち上げとドロップ

`DragData` に型、値、プレビュー画像とサイズを渡します。次の例では型 1 がアイテム、値が品の識別子です。`dropTarget` は型が一致した場所で1回だけ結果を返します。配列の交換は全マスの描画が終わってから行います。

```cpp
std::optional<int> slots(px::UI& ui,const px::Input& in,px::Rect area,
                         std::shared_ptr<const px::Sprite> icon) {
    px::Grid grid(area,2,1,{4,0});
    ui.imageButton(1,grid.cell(0),*icon);
    px::DragData item{1,42,icon,{32,32}};
    ui.dragSource(1,item);
    if(in.pressed(px::Key::X)) ui.carry(1,item);
    ui.interact(2,grid.cell(1));
    ui.panel(grid.cell(1),px::rgb(0x253650));
    if(auto drop=ui.dropTarget(grid.cell(1),1,2)) return int(drop->data.value);
    return {};
}
```

`dragSource` は既定で4ドット動いたらドラッグに移行します。`carry` はフォーカスのある部品からキーやパッドで持ち上げます。キーボードで空きマスへ移動できるように、空きマスも `interact` で登録します。Esc / B とウィンドウのフォーカス喪失で操作を取り消せます。

### ポップアップとモーダル

![かばんに重ねた確認ダイアログ](UI-modal.png)

```cpp
bool confirm(px::UI& ui) {
    if(ui.button(1,{32,32,120,36},"Register")) ui.openPopup(90,px::Popup::Modal);
    bool accepted=false;
    if(ui.beginPopup(90,{300,200,360,140})) {
        ui.panel({300,200,360,140},px::rgb(0x172031));
        ui.label({320,216,320,32},"Register this item?");
        if(ui.button(2,{320,268,145,42},"Back")) ui.closePopup();
        if(ui.button(3,{485,268,145,42},"OK")) {
            accepted=true;
            ui.closePopup();
        }
        ui.endPopup();
    }
    return accepted;
}
```

画面本体を描き終えてからポップアップを奥から順に描きます。`Popup::Menu` は外側を押すと閉じ、`Popup::Modal` は背景を暗くして外側のクリックを無視します。最前面だけが入力を受け取り、閉じると元のフォーカスに戻ります。開閉時の入力は背面へ渡りません。複数のポップアップは `endPopup()` で前の描画を終えてから次の `beginPopup` を呼びます。

## 文字と会話

![設定画面の日本語入力とアイコン入りの手紙](UI-settings.png)

`UI::field` は UTF-8 の1行編集です。マウスでのカーソル移動と範囲選択、Shift+左右、Home / End、Backspace / Delete、Ctrl+A / C / X / V / Z / Y、Ctrl+Shift+Z に対応します。選択範囲は `selection()` で取得できます。最大長と範囲は Unicode コードポイント単位です。Enter か Esc で編集を終了します。毎回文字列に反映するため、取り消しボタンで元に戻したい場合は編集前の文字列を別に保持します。

Windows では IME の未確定文字を下線付きで表示し、確定文字を `Input::typed` から受け取ります。候補ウィンドウは OS が管理します。外部の入力系と組み合わせる場合は `Input::preedit` と `TextServices` を使えます。複数行の編集、複雑な組版、すべての書記素境界には対応していません。

```cpp
px::RichText message(std::shared_ptr<const px::Sprite> gem) {
    auto text=px::RichText::parse(
        "[icon=gem] [color=#8affdc]月の石[/color][br][wave]光っている！[/wave]",
        [&](std::string_view name){ return name=="gem"?gem:nullptr; });
    text.animate=[](size_t i,float t,px::GlyphPose& pose) {
        if(i==0) pose.offset.y=int(2*std::sin(t*4));
    };
    return text;
}
```

- 解析はシーンの準備時に行い、毎フレーム `ui.rich(area,text,style)` で描きます。時間を直接指定するには `Font::drawRich`、事前の計測には `Font::measureRich` を使います。
- `[color=#RRGGBB]`、`[wave]`、`[shake]`、`[pulse]` は同じ名前の終了タグで閉じます。`[br]` は改行、`[[` は左角括弧です。タグの不整合や未解決のアイコンは例外になります。プレイヤー名などは `RichText::text` でそのまま追加するとタグとして扱われません。
- `TextStyle::reveal` を増やすと折り返し位置を保ったまま文字が現れます。アイコンは1個で1文字、改行は文字数に入りません。ルビは従来の `Font::ruby` でも描けます。

## 検証

配置と画素は [ui_design.cpp](../tests/ui_design.cpp)、入力の順序は [ui_controls.cpp](../tests/ui_controls.cpp)、かばんの操作は [ui_sample.cpp](../tests/ui_sample.cpp) で確認できます。Vulkan のテストを有効にすると、通常画面・設定・確認ダイアログも非表示ウィンドウで描きます。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_TEST_VULKAN=ON
cmake --build build/game --parallel 8
ctest --test-dir build/game -R "^ui" --output-on-failure
./build/game/PixeluxUI.exe --capture build/bag.png
./build/game/PixeluxUI.exe --settings --compact --capture build/settings.png
./build/game/PixeluxUI.exe --confirm --capture build/confirm.png
```
