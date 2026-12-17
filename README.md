# Pixelux 1.2.1

ゲームを起動したまま入力を送り、指定したティック数だけ進め、座標や衝突を読み取れます。入力テープを再生すると、最初に状態が変わったティックと部位を調べられます。シミュレーションには GPU を使いません。

1.2.0 では、条件が成り立った更新で止まる `until`、成り立った更新だけを返す `events`、当たり判定などの線を重ねた撮影、2 枚の画像の比較を追加しました。使い方は [Agent ガイド](docs/Agent.md#条件で止める出来事だけを取り出す) にあります。1.2.1 では、大きさの違う 2 枚の画像比較が、どちらの絵も届かない角まで違う画素に数えていた誤りを修正しました。

[Agent API とリプレイ](docs/Agent.md) ・ [静的検査とホットリロード](docs/Diagnostics.md) ・ [開発手順](AGENTS.md) ・ [資料索引](llms.txt)

1.0.1 では音声処理を独立させ、ゲーム側の操作と音声出力が重なったときの音切れを修正しました。[音声スレッドと命令キュー](docs/Runtime.md#音声スレッドと命令キュー)

開発版15.0.0までの機能をまとめ、ここから正式版の番号を1.0.0として扱います。以降、資料に残る8～15のバージョン番号は正式版以前の開発履歴を示します。

C++20 と Vulkan で作る、ドット絵向けの 2D ゲームエンジンです。ドットの細かさをプレイ中に変え、低解像度の風景に高解像度の UI を重ねられます。間接光、ガラスや氷の屈折、霧や雲、水面、色調をゲームから制御できます。エディタは不要です。

![月明かりの湖と灯りのともる家。下部でエフェクトを選択](docs/Showcase.png)

**まずは `PixeluxShowcase.exe` を起動してください。** 左右キーで15項目を選び、Space で切り替え、C で左右を比較できます。境界線はドラッグできます。1～4 で内部解像度を変更し、H で操作表示を隠せます。ソースからは PowerShell で `./tools/build.ps1 -Showcase` を実行します。

**15番「四つの光」** は最初の画面から左キー1回で開けます。5～8 で蛍・火の粉・雪・魔法を個別に切り替え、Shift と同じ数字で4つのパネルの効果を切り替えます。[画面例](docs/FourLights.png) ・ [1.0のAPIと移行手順](docs/Pixelux15.md)

## 使い始める

| 目的 | 入口 |
|---|---|
| 旧開発版12.0から1.0へ移行する | [更新とリプレイ、ライブラリ選択、Vulkan描画順、互換性](docs/Pixelux15.md) ・ [CMakeターゲット一覧](cmake/Components.cmake) |
| 旧開発版8.0～12.0 の機能を使う | [描画・音響・素材・操作・最適化のガイド](docs/Pixelux12.md) ・ [比較デモ](examples/showcase.cpp) |
| Astra で使える機能を探す | [Astra 向け機能ガイド](docs/Astra.md) ・ 場面別の組み合わせ、対応 API、ゲーム側で決めること |
| ゲームの UI を組み立てる | [UI ガイド](docs/UI.md) ・ [旅のかばんの実装](examples/ui_sample.hpp) ・ [アイコンと装飾枠](examples/ui_art.hpp) |
| 新しいゲームを作る | [開発ガイド](docs/Runtime.md) ・ [インストール用の CMake サンプル](cmake/sample/CMakeLists.txt) ・ [新しい API の使用例](examples/runtime.cpp) |
| 地形を削る、水や風を動かす、群れを作る | [独立した5つの環境モジュール](docs/Modules.md) |
| 光や材質を調整する | [描画の流れ](docs/Rendering.md) ・ [スプライト、距離場、間接光、独自シェーダー](docs/GPU.md) |
| 性能を調べる | [計測方法と実測値](docs/Performance.md) |
| 154項目の見た目を比較する | [ギャラリーを開く](dist/Pixelux/PixeluxGallery.exe) ・ [番号と API の対応表](docs/Effects.md) |

### 画面を開かずに足場ゲームを操作する

Windows 実行版を展開したディレクトリで PowerShell を開きます。下の例は右に 30 ティック進み、更新後の位置・速度と PNG を返します。

```powershell
'{"cmd":"step","ticks":30,"input":{"axis":1},"fields":["position","velocity"],"capture":"walk.png"}','{"cmd":"quit"}' | ./PixeluxAgent.exe --agent --output-dir run
```

`PixeluxReplay.exe` はテープの内容と 2 本のハッシュ記録を調べ、`PixeluxDoctor.exe` は画像や設定ファイルを検査します。使える引数は各コマンドの `--help` と `--help-json` にあります。CPU 専用ビルド、別プロセスでの試験、SDK への組み込みは [開発手順](AGENTS.md) と [Agent ガイド](docs/Agent.md) を参照してください。

### 配布物

- [完全版](dist/Pixelux-Complete.zip) にはソース、依存ライブラリ9件の原本、コンパイル済み SPIR-V、実行ファイル、開発用 SDK と検証用データが入っています。C++20 コンパイラと CMake があればオフラインでもビルドできます。
- [Windows x64 実行版](dist/Pixelux-Windows-x64.zip) には新しい比較デモ、154項目のギャラリー、湖のゲーム、UI サンプル、2つの小さな使用例、素材ツール、計測用コマンド、Agent・Replay・Doctorが入っています。
- [MinGW x64 開発用 SDK](dist/Pixelux-SDK-MinGW-x64.zip) は GCC 15.2 の w64devkit でビルドした静的ライブラリです。完全版の `dist` にも同じ ZIP を収録しています。別のコンパイラを使う場合は完全版から `cmake --install` で生成してください。

### UI を試す

![月明かりの湖に重ねた旅のかばん。左にアイテム一覧、右に結晶の説明と登録ボタン](docs/UI.png)

[PixeluxUI](examples/ui.cpp) で、アイテムを別のマスへドラッグできます。キーボードやゲームパッドでは、矢印・十字キーで選び、X で持ち上げ、Enter・A で置きます。F2 または歯車で設定を開き、名前の編集や画面遷移を試せます。M でかばんを閉じ、Esc で終了します。

- 配布版では `PixeluxUI.exe`、ソースからは `./tools/build.ps1 -UI` で起動できます。
- [UI ガイド](docs/UI.md) に配置、スキン、文字、入力の遮断、6.0 からの移行方法をまとめています。

### ランタンの動作例

[PixeluxRuntime.exe](dist/Pixelux/PixeluxRuntime.exe) は、[ひとつのシーン](examples/runtime.cpp) でスプライトの発光と影を確認できる小さな例です。WASD またはゲームパッドの左スティックでランタンを動かしてください。壁を挟んで光がどう変わるかを確認できます。

| 操作 | 結果 |
|---|---|
| F1 | 距離場の表示。発光体と遮蔽物の内側は赤、外側は水色 |
| F2 | Radiance Cascades による間接光を切り替え |
| F3 | 間接光のみの表示と通常表示を切り替え |
| 1 / 2 | 320×180 / 640×360 に切り替え |
| Esc | 終了 |

ゲーム固有のルールは各プロジェクトで定義します。エディタの起動は不要です。2.0 時点のギャラリーも引き続き収録しており、**全154項目**と **★19項目**を同じ時刻の絵で比較できます。

![三重の塔と灯籠が水面に映る Pixelux のギャラリー](docs/PixeluxGallery.png)

[ギャラリーを起動](dist/Pixelux/PixeluxGallery.exe) ・ [★19項目の動画・57秒](docs/PixeluxGallery.mp4) ・ [Windows x64 版 ZIP](dist/Pixelux-Windows-x64.zip) ・ [ソース・依存ライブラリ・デモ一式](dist/Pixelux-Complete.zip)

## エフェクトを比較する

Windows x64 と Vulkan 対応のグラフィックスドライバーが必要です。配布 ZIP を展開し、`PixeluxGallery.exe` を開いてください。実行時の Vulkan SDK や追加素材は不要です。日本語のフォントが見つからない環境では、項目名を英語で表示します。

1. `F` で★19項目に絞ります。最初の水面反射では、三重の塔の屋根と灯籠の映り込みを見比べてください。
2. `C` で左を OFF、右を ON にします。プレビューをドラッグすると境界が動きます。`P` で止めると細部を見比べられます。
3. `T` で4秒ごとに次の項目へ進みます。★だけなら約76秒で一巡します。

| 操作 | キーとマウス |
|---|---|
| 項目を選ぶ | 矢印キー、リストのクリック、プレビュー上のホイール |
| リストをスクロールする | 左側のリスト上でホイール |
| カテゴリ先頭へ移動 | Page Up、Page Down、カテゴリ移動ボタン |
| 番号へ移動 | 1 ～ 154 を入力して Enter。先頭の0は省略可。Backspace で訂正 |
| 最初・最後へ移動 | Home、End |
| すべて・★優先の切り替え | F |
| 選択した効果を切り替える | Space、ON / OFF ボタン、通常表示中のプレビューをクリック |
| 押している間だけ OFF | B |
| 左右比較・境界移動 | C、プレビューをドラッグ |
| 自動送り・一時停止 | T、P |
| 操作パネルを隠す・戻す | Tab |
| 整数倍と画面フィット・全画面 | I、F11 |
| PNG 保存 | F12。パネルを隠すと絵のみ保存 |
| 番号入力・メニューの取消、終了 | Esc。湖から開いた場合は元のゲームに復帰 |

標準のプレビューは 480×270 の絵を 2 倍にし、高解像度の操作パネルと合わせて 1440×810 に描画します。001 ～ 003 は拡大方法を比較するため、パネルを隠したときも 960×540 に出力します。003 は 384×216 の絵を使います。動く効果は時刻によって変化が小さくなるため、再生しながら確認してください。

**一覧と資料**

- [全154項目・見どころ・C++ API](docs/Effects.md) と [描画パイプラインと実装例](docs/Rendering.md)
- [オフライン比較ページ](dist/Pixelux-Effects.html) は HTML 単体で動きます。ダウンロードしたファイルを一般的なブラウザーで開いてください。番号、名前、API で検索でき、左右比較と RGB 差分の4倍表示に対応します。画像は時刻 0.86 秒で撮影した静止画です。
- [比較用の画素検査記録](docs/comparison.csv) には、RGB のいずれかが 3/255 以上変わった画素数、平均絶対差、最大差、左右比較の不一致数を記載しています。パネルは比較対象外です。

### コマンドライン

```powershell
.\dist\Pixelux\PixeluxGallery.exe --starred --tour --split
.\dist\Pixelux\PixeluxGallery.exe --list --starred
.\dist\Pixelux\PixeluxGallery.exe --id 13 --paused --time 0.86
.\dist\Pixelux\PixeluxGallery.exe --id 113 --clean --split --time 0.86 --capture captures\dither.png
.\dist\Pixelux\PixeluxGallery.exe --id 45 --clean --off --time 0.86 --capture captures\water-off.png
.\dist\Pixelux\LumenLake.exe --gallery --id 93
```

`--capture` はウィンドウを出さずに PNG を保存します。`--frames` を省くと指定時刻で静止し、過去の映像や粒子状態が必要な項目では直前のフレームを準備します。`--frames N` を指定すると、通常は指定時刻から毎秒60フレームの固定進行で N フレーム目を保存します。`--hidden` 単独での無期限実行は受け付けません。

## 湖を歩く

[**LumenLake.exe**](dist/Pixelux/LumenLake.exe) で桟橋から花の森へ歩けます。`F3` でギャラリーを呼び出せます。もう一度 `F3` を押すと、湖の解像度や旅人の位置を保ったまま戻ります。家の窓、遠くの城、木々、星などは C++ で描いています。

![月明かりの湖畔。480×270 の描画を 3 倍に拡大](docs/LumenLake.png)

[12秒のプレイ映像](docs/LumenLake.mp4) ・ [夕暮れ](docs/sunset.png) ・ [滝と鳥居](docs/shrine.png) ・ [等倍 PNG](docs/night.png)

| 操作 | キー |
|---|---|
| 移動、走る | A / D または左右矢印、左 Shift 併用 |
| ジャンプ | Space / W / ↑ |
| 手元や好きな場所から灯りを放つ | E または左クリック |
| 夜 → 夕暮れ → 朝 | T |
| 雨を切り替える | F2 |
| エフェクトギャラリーを開く・戻る | F3 |
| 桟橋に戻る、一時停止 | R、P |
| 内部解像度を切り替える | 1 ～ 6 |
| 整数倍表示と画面フィットを切り替える | I |
| 全画面、PNG 保存 | F11、F12 |
| 操作ガイド、終了 | F1、Esc |

### ドットの大きさ

数字キーで**描画するドット数そのもの**が変わります。小さな解像度ほどドットが大きくなります。切り替えても旅人の位置と時刻は維持されます。

| 1 | 2 | 3（初期値） | 4 | 5 | 6 |
|---|---|---|---|---|---|
| 256×144 | 320×180 | 480×270 | 640×360 | 960×540 | 1280×720 |

好きな幅と高さも指定できます。整数倍表示では端に余白が出る場合があります。画面が内部解像度より小さいときは縦横比を保って縮小します。どちらの表示方法でも最近傍サンプリングを使います。

```powershell
.\dist\Pixelux\LumenLake.exe --resolution 400x225 --window 1200x675
.\dist\Pixelux\LumenLake.exe --resolution 512x288 --fit --scene sunset --rain
.\dist\Pixelux\LumenLake.exe --scene dawn --at 805 --time 2 --capture captures\falls.png
```

- `--scene` は `night`、`sunset`、`dawn` の 3 種類です。`--at` は旅人の横位置で、183 ～ 870 の範囲です。
- `--capture` はウィンドウを表示せず、内部解像度で PNG を保存して終了します。`--frames N` で指定フレームまで進められます。グラフィックス出力可能なデスクトップと Vulkan が必要です。
- F12 で保存した画像は起動時の作業ディレクトリの `captures` に入ります。
- エンジンは各辺 1 ～ 4096、合計 8,388,608 画素まで受け付けます。デモは最小 120×68 で、16:9 を基準に高さで縮尺を決めます。極端に縦長の画面では風景の左右が切れます。

## ソースからビルド

検証環境は Windows x64、GCC 15.2（w64devkit）、CMake、Ninja、Radeon RX 9070 XT です。CMake 3.24 以上と C++20 コンパイラを用意してください。完全版 ZIP は `vendor` に GLFW 3.4、Vulkan-Headers、volk、LodePNG、Box2D、Lua、miniaudio、stb、nlohmann/json の元アーカイブを収録しています。CMake は最初に `PIXELUX_ARCHIVE_DIR`（既定は `vendor`）、次に `build/deps` を調べ、ファイルがない場合のみ取得します。どの経路でも SHA-256 を検証します。

```powershell
.\tools\build.ps1 -TestVulkan -Gallery
```

手動で行う場合は次のコマンドをプロジェクトのルートで実行します。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_TEST_VULKAN=ON
cmake --build build/game --parallel 8
ctest --test-dir build/game --output-on-failure
.\build\game\PixeluxGallery.exe
```

- `PIXELUX_TEST_VULKAN=ON` では、CPU 側の描画・物理・操作テストに加え、非表示ウィンドウで GPU 画素検査、6解像度の湖の再生、全154項目の OFF / ON と左右比較を検査します。ギャラリーでは各項目の原画像と、境界を中央に置いたパネルなしの比較、境界を25%または75%に動かしたパネル付きの比較を画素単位で照合します。
- GLSL を変更した場合は `./tools/shaders.ps1 -Compiler glslangValidator` の後に再ビルドしてください。付属の SPIR-V を使う通常のビルドではシェーダーコンパイラは不要です。
- MinGW 版を再配布用にまとめるにはビルド後に `./tools/package.ps1` を実行します。配布物には各依存ライブラリのライセンスが入ります。
- MinGW の完全版は `./tools/complete.ps1` で作成できます。比較用 HTML と、`vendor` または `build/deps` にある9つの依存ライブラリの ZIP が必要です。`-ArchiveDir` で ZIP の場所を指定できます。
- `./tools/catalogue.ps1 -Render` で GPU から比較用画像を作り直し、一覧、CSV、HTML を再生成します。PowerShell 7.2 以降を使用してください。`node tests/atlas.mjs` は HTML 内の JavaScript 構文と308枚分の PNG を検査します。
- `./tools/record-gallery.ps1` は★19項目の動画を再収録します。PowerShell 7.4 以降、FFmpeg、ffprobe が必要です。`./tools/gallery-icon.ps1` は蝶のアイコンを C++ の描画から再生成します。

`./tools/sdk.ps1` は既定の Release ビルドから MinGW 用 SDK を生成します。一般的な CMake インストール方法や最小構成については [開発ガイド](docs/Runtime.md) を参照してください。

`./tools/complete.ps1` の実行後に `./tools/verify-release.ps1` を実行すると、3種類の ZIP のハッシュ検査、展開した SDK のサンプルビルド、実行版との PNG の照合、12.0形式のデータとの照合、軽量なVulkan版とウィンドウ不要のCPU版の再ビルド、公開ヘッダーと移行ガイドのコンパイル、SDKのバージョン・コンポーネント検査を行えます。検証用のファイルは `build/verify-*` に残ります。

## 自分のゲームを作る

[最小のゲーム例](examples/starter.cpp) は外部素材なしで動きます。[PixeluxStarter.exe](dist/Pixelux/PixeluxStarter.exe) で A / D と Space を使って足場を登れます。スプライトを PNG に差し替える場合は `px::Sprite::load("hero.png")` を使ってください。

別プロジェクトからは Pixelux をサブディレクトリに置いて取り込みます。

```cmake
cmake_minimum_required(VERSION 3.24)
project(MyGame LANGUAGES C CXX)
add_subdirectory(Pixelux)
add_executable(MyGame main.cpp)
target_link_libraries(MyGame PRIVATE Pixelux::Pixelux)
```

`main.cpp` の最小例です。Space で内部解像度を変更できます。

```cpp
#include <pixelux/pixelux.hpp>

struct MyGame final : px::Game {
    void update(px::Context& ctx, float dt) override {
        if (ctx.input.pressed(px::Key::Escape)) ctx.quit = true;
        if (ctx.input.pressed(px::Key::Space)) {
            if (ctx.resolution.w == 320) ctx.setResolution(640, 360);
            else ctx.setResolution(320, 180);
        }
    }
    void draw(px::Frame& f, const px::Context&) override {
        auto& c = f.canvas;
        int w = c.width(), h = c.height();
        c.gradient(0, h, px::rgb(0x0e1649), px::rgb(0xf79091));
        c.ellipse(w/3, h/3, h/10, h/10, px::rgb(0xffefbf));
        f.reflect({h*2/3, px::rgb(0x16345e), 0.4f, 1.f, float(w/3)});
        f.light({w/3.f, h/3.f, h/3.f, px::rgb(0xffac61), 0.5f});
        f.fx.bloom = 0.25f;
    }
};

int main() {
    MyGame game;
    px::Config config;
    config.resolution = {320, 180};
    return px::run(game, config);
}
```

## 実装の読み方

| ファイル | 役割 |
|---|---|
| [ui.hpp](include/pixelux/ui.hpp) ・ [ui_design.hpp](include/pixelux/ui_design.hpp) ・ [ui_text.hpp](include/pixelux/ui_text.hpp) | UI 部品と入力、レイアウトと演出、フォントとリッチテキスト |
| [runtime.hpp](include/pixelux/runtime.hpp) | ゲーム制作で使う主要な API の一括読み込み |
| [modules.hpp](include/pixelux/modules.hpp) | 破壊可能地形、流体、物質、自然環境、手続き生成 |
| [scene.hpp](include/pixelux/scene.hpp) ・ [ecs.hpp](include/pixelux/ecs.hpp) | シーン、更新順序、コンポーネント、イベント |
| [tiles.hpp](include/pixelux/tiles.hpp) ・ [stream.hpp](include/pixelux/stream.hpp) | 外部マップ、可視範囲、保存と読み込み |
| [batch.hpp](include/pixelux/batch.hpp) ・ [graph.hpp](include/pixelux/graph.hpp) | GPU スプライト、材質、独自描画パス、計測 |
| [pixelux.hpp](include/pixelux/pixelux.hpp) | ゲームループ、入力、描画、カメラ、タイルマップ、光と水面の公開 API |
| [gameplay.hpp](include/pixelux/gameplay.hpp) | スプライトシートのアニメーションと、タイル境界を順に検査する矩形衝突判定 |
| [canvas.cpp](src/canvas.cpp) | クリッピング、アルファ合成、図形、PNG 読み書き、反転・拡縮描画 |
| [engine.cpp](src/engine.cpp) | 固定更新（既定120 Hz）、キー押下と長押し、マウス座標変換、画面モード |
| [time.hpp](include/pixelux/time.hpp) ・ [actions.hpp](include/pixelux/actions.hpp) | 更新周期、描画用の補間、記録と異なる周期での再生 |
| [tape.hpp](include/pixelux/tape.hpp) ・ [hash.hpp](include/pixelux/hash.hpp) | 端末入力の記録と再生、2回の実行を比べる状態ハッシュ。[使い方](docs/Pixelux15.md#端末の入力を丸ごと記録して再生する) |
| [frame.hpp](include/pixelux/frame.hpp) ・ [pipeline.cpp](src/pipeline.cpp) | フレームの構成、描画処理の依存関係と実行順 |
| [renderer.cpp](src/renderer.cpp) ・ [Vulkanの実装](src/vulkan) | GPUへのコマンド記録、リソースの寿命、各描画処理、PNG 用の読み戻し |
| [composite.hpp](include/pixelux/composite.hpp) | ステンシル、マスク、ブレンド、スプライト装飾 |
| [effects.hpp](include/pixelux/effects.hpp) | 材質、光源、波、LUT、レンズ、表示効果の設定 |
| [vfx.hpp](include/pixelux/vfx.hpp) | 天候、昼夜、風、粒子、軌跡、稲妻、衝撃波 |
| [world.comp](shaders/world.comp) | 水面と前景の合成、光源、影、霧の計算 |
| [lens.comp](shaders/lens.comp) と [warp.comp](shaders/warp.comp) | 光学効果、歪み、ピクセル効果 |
| [grade.comp](shaders/grade.comp) と [color.glsl](shaders/color.glsl) | 色補正、表示の再現、過去フレーム、減色 |
| [overlay.comp](shaders/overlay.comp) | 異なる解像度の合成、独立した描画先の重ね合わせ |
| [examples/gallery](examples/gallery) | 比較シーン、入力、表示パネル、各機能のサンプル |
| [present.frag](shaders/present.frag) | 内部解像度の画素を最近傍で表示し、必要に応じて sRGB を変換 |
| [lake.cpp](examples/lake.cpp) | 旅人の操作、ランタン、パーティクル、雨、時刻の切り替え |
| [art.hpp](examples/art.hpp) | ワールド座標、視差スクロール、静止背景のキャッシュ |

図形は CPU 側で RGBA8 キャンバスに描画します。スプライトとタイルには CPU と Vulkan の両方を使えます。色は `px::rgb(0xRRGGBB, alpha)` で指定し、直接 `data()` に書くときだけ乗算済みアルファを使います。`Frame::reflect` は呼び出した時点の画像を背景として保持します。以降の描画は水面より手前に重なります。水面は `Frame::reflectRegions` で画面ごとに最大16面を指定できます。光源は各画面で最大96個です。

動作検証は Windows x64 上で行っています。エディタは付属しません。
