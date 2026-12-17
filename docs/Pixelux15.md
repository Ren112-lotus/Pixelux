# Pixelux 1.2　ゲームへの組み込みと移行

[開発ガイド](Runtime.md) ・ [Astra の使い方](Astra.md) ・ [UI](UI.md) ・ [Vulkan](GPU.md) ・ [実測値](Performance.md)

![湖の上に浮かぶ蛍、火の粉、雪、魔法の光と4つの操作パネル](FourLights.png)

## まず画面で確かめる

`PixeluxShowcase.exe --mode 15` で「四つの光」を開きます。起動直後の月の湖からは左キーを1回押しても移動できます。上の4つのパネルの数字は対応するキーです。

| 操作 | 結果 |
|---|---|
| 5 / 6 / 7 / 8 または上のパネルをクリック | 蛍、火の粉、雪、魔法の粒子を個別に切り替える |
| Shift と同じ数字キー、または Shift とクリック | 対応するパネルの背景ぼかし、影、発光を切り替える |
| Space / C | 全体の切り替え / 左がオフ、右がオンの比較。境界はドラッグ可能 |
| 1～4 / H / P | 内部解像度を変更 / 操作表示を隠す / 時間を止める |
| F1 / Q | 計測画面とコンソール / 自動品質調整 |

撮影時も4つのスイッチを左から順に指定できます。下の例は蛍と雪を表示し、火の粉と魔法のパネルにだけ効果をかけます。

```
./PixeluxShowcase.exe --mode 15 --emitters 1010 --panels 0101 --capture lights.png
```

## 更新と入力記録

更新周期は [Timing](../include/pixelux/time.hpp) が管理します。既定の固定更新は120 Hzです。ゲーム内の速さを秒単位で決め、移動量やタイマーに `update` の `dt` を使います。録画などで `Config::limitFrames` が正の場合は初回に1回更新し、その後は表示ごとに仮想時間を進めます。`captureRate` の既定は60 Hzです。両方のレートを1～1,000 Hzで指定できます。

| 読み出し先 | 意味 |
|---|---|
| `Context::tick` / `time` | 完了済みの更新数と、`startTime + tick / tickRate` で求めた時刻。最初の `update` では0回 |
| `fixedDelta` / `frameDelta` | 1回の更新に渡す秒数 / 今回の描画で時計に加えた秒数。描画時のUIアニメーションには後者を渡す |
| `interpolation` | `draw` に入った時点で残った1更新未満の時間の割合。前回と今回の姿勢を補間するときに使う |
| `droppedSeconds` | 実時間が `maxFrameDelta` を超えて切り捨てられた累計秒数。上限の既定は0.1秒 |

12.0の `ActionTape` は記録間隔の既定が1/60秒でした。12.1以降はエンジンと同じ1/120秒です。古いファイルの `step` は保持します。実際に120 Hzで書いて1/60秒と保存していたデータは、記録時の更新周期が分かる場合に `apply` で1行ずつ再生してください。

```cpp
#include <pixelux/runtime.hpp>

struct Walk final : px::Game {
    px::ActionMap actions;
    px::ActionTape tape;
    float x=20;
    explicit Walk(px::Timing timing):tape(42,timing.fixedDelta()) {
        actions.bind("right",{px::Binding::key(px::Key::D)});
    }
    void update(px::Context& c,float dt) override {
        actions.update(c.input);
        tape.record(actions,dt);
        x+=48*dt*actions["right"].value;
    }
    void draw(px::Frame& f,const px::Context&) override {
        f.canvas.rect(int(x),72,8,12,px::rgb(0xffc373));
    }
};

int main() {
    px::Config cfg;
    cfg.timing.tickRate=120;
    Walk game(cfg.timing);
    return px::run(game,cfg);
}
```

`record(actions,dt)` は記録間隔と `dt` が違う場合に例外を送出します。新しいゲームではこの呼び方を推奨します。再生側は `tape.applyAtTick(再生開始からの更新番号, 更新Hz, actions)` を使います。高速な更新では押下・解放を1回ずつ渡し、低速な更新では区間内の押下・解放をまとめて渡します。同一区間に同じ入力が何度もあった場合、回数や順序は残りません。終端以降はアクションを解除して `false` を返します。ゲームの初期状態と乱数列はゲーム側で復元します。

[固定時計と入力](../tests/timing.cpp) ・ [実際のゲームループ](../tests/game_clock.cpp) ・ [12.0の記録の再生](../tests/legacy_data.cpp)

### 端末の入力を丸ごと記録して再生する

1.1.0 SDK に入力テープと部位別の比較を追加しました。[Agent ガイド](Agent.md) に再生と照合の実例があります。1.2.0 では、条件での停止と抽出、判定の重ね描き、画像比較を追加しました。1.1 向けのコードはそのままビルドできます。

[InputTape](../include/pixelux/tape.hpp) は、`Game::update` が受け取る `Input` を固定更新1回ごとに記録します。キー、長押しの繰り返し、マウスの座標とボタン、ゲームパッド、入力された文字が対象です。`ActionTape` と違ってアクションの割り当てを使わないので、既存のゲームを書き換えずに再生できます。IME の変換中の文字とクリップボードは記録しません。

```c++
px::InputTape session({.app="MyGame 1.2",.tickRate=120});
px::Config config;
config.record=&session;              // 最初の更新から記録する
px::run(game,config);
session.save("bug.tape");

auto tape=px::InputTape::load("bug.tape");
config.record=nullptr;
config.replay=&tape;                 // 端末の代わりにテープを渡す
config.hidden=config.virtualTime=config.quitAfterReplay=true;
// 記録開始時と同じ状態で作り直したゲームに適用する
px::runHeadless(freshGame,config);
```

| `Config` の項目 | 動作 |
|---|---|
| `record` | 空のテープを指定する。`update` に渡した入力を1更新ずつ追加する。再生中も追加するので、再生した区間と続きの操作を1本にできる |
| `replay` | 0番目の更新からテープの入力を渡す。テープが終わるか、実際の Esc を押すと、実際の端末に戻る。再生中は `Context::replaying` が真になり、F11 と F12 は働かない |
| `quitAfterReplay` | テープの最後の更新で終了する。最後のフレームは描画し、`capture` があれば保存する |
| `virtualTime` | `limitFrames` を指定しなくても、1フレームごとに `1/captureRate` 秒ずつ時計を進める |
| `drawOnDemand` | `capture` か `readback` があるフレームだけ描画する。デスクトップ版では Vulkan の初期化が残る |
| `headless` / `limitTicks` | `px::run` を CPU 実行へ切り替える / 更新回数の上限を指定する |
| `onTick` / `deterministic` | 更新直後に観測する / 非同期遷移で準備完了を待つ |

テープは必ず0番目の更新から始まります。ゲームは記録時と同じ初期状態から始めてください。起動オプションなど初期状態を決める情報は `TapeInfo::args` に、乱数の種は `seed` に入れておけます。`args` はゲームが検査して適用し、`seed` はエンジンが `Context::seed` に渡します。記録と再生で `tickRate` が違うと `run` が例外を送出します。`engine` と `app` の版は記録するだけで、照合はゲーム側で行います。

形式 1 の記録を引き続き読み込めます。途中の解像度変更やシーン読み込みの待機と反映が必要なときだけ形式 2 で `resolution`、`scene`（`wait` / `commit`）を保存します。

ファイルは1行に1つの JSON を並べたテキストです。1行目がヘッダーで、2行目以降は同じ入力が続いた更新をまとめた行です。`n` が更新数（省略時は1）で、書かれていない項目は0、偽、空として扱います。キーは `Key` の数値、ボタンは番号です。手で書いたファイルも読めます。項目名の誤りや範囲外の番号は行番号を添えて拒否します。

```
{"format":"pixelux-input-tape","version":1,"tickRate":120,"args":["--mint"]}
{"n":30}
{"edge":[68],"held":[68]}
{"n":89,"held":[68]}
{"clicks":[1],"buttons":[1],"inside":true,"mouse":[400,150]}
```

2回の実行が同じ状態になったかは [StateHash](../include/pixelux/hash.hpp) で比べられます。64ビットの FNV-1a で、構造体のパディングが混ざらないようにメンバーを1つずつ渡します。浮動小数点はビット列のまま扱います。保証の範囲は同じ実行ファイル、同じ PC です。CPU やコンパイラが違う場合の一致は確かめていません。

[テープの読み書き](../tests/tape.cpp) ・ [ゲームループでの再生](../tests/replay.cpp)

## 使うライブラリを選ぶ

既存ゲームは引き続き `Pixelux::Pixelux` と `<pixelux/runtime.hpp>` で始められます。ゲームの更新、UIツール、画像の書き出しなど、用途の限られたコードでは必要なターゲットだけをリンクできます。SDKと `add_subdirectory` で同じ名前を使います。

```cmake
find_package(Pixelux 1.2 CONFIG REQUIRED COMPONENTS Graphics Input UI)
add_executable(Preview preview.cpp)
target_link_libraries(Preview PRIVATE Pixelux::Graphics Pixelux::Input Pixelux::UI)
```

| ターゲット名の末尾 | 用途 | 主なヘッダー |
|---|---|---|
| Core | Canvas、PNG、ECS、時計、入力スナップショット、Context | [canvas](../include/pixelux/canvas.hpp)・[application](../include/pixelux/application.hpp) |
| Data / Assets | JSON、セーブ、素材の非同期読み込み、アーカイブ | [data](../include/pixelux/data.hpp)・[content](../include/pixelux/content.hpp) |
| Input | 入力割り当て、アクション・端末入力の記録と再生 | [actions](../include/pixelux/actions.hpp)・[tape](../include/pixelux/tape.hpp) |
| Headless | 固定ティック、CPU での画像出力 | [headless](../include/pixelux/headless.hpp) |
| Observation | 状態の収集、部位別の比較、性能診断 | [observation](../include/pixelux/observation.hpp)・[performance](../include/pixelux/performance.hpp) |
| Agent | 常駐 JSONL 制御、Headless と Observation を含む | [agent](../include/pixelux/agent.hpp) |
| Graphics | フレームの構築、描画順の決定、エフェクト、スプライト | [frame](../include/pixelux/frame.hpp)・[pipeline](../include/pixelux/pipeline.hpp) |
| Timeline / Animation | 時間補間、コルーチン、クリップ、カメラ | [timeline](../include/pixelux/timeline.hpp)・[animation](../include/pixelux/animation.hpp) |
| Scene / Gameplay / Tiles | Director、移動・経路探索、マップとストリーミング | [scene](../include/pixelux/scene.hpp)・[controller](../include/pixelux/controller.hpp)・[stream](../include/pixelux/stream.hpp) |
| UI / Debug | UI、組版、レイアウト、プロファイラ、コンソール | [ui_controls](../include/pixelux/ui_controls.hpp)・[debug](../include/pixelux/debug.hpp) |
| Audio / Physics / Lua | 音声、Box2D、Lua。各ビルドオプションが有効な場合 | [audio](../include/pixelux/audio.hpp)・[physics](../include/pixelux/physics.hpp)・[script](../include/pixelux/script.hpp) |
| Vulkan / Runtime | Vulkanバックエンド / ウィンドウ、入力、`px::run`。RuntimeはVulkan、Scene、Inputに依存 | [pixelux](../include/pixelux/pixelux.hpp) |
| Terrain / Fluid / Matter / Procedural / Nature | 選択式の環境シミュレーション。`Pixelux::Modules` で5つをまとめてリンク | [環境モジュール](Modules.md) |

`Pixelux::Pixelux` は有効な基本機能をすべてまとめます。環境シミュレーションを使うゲームでは、`Pixelux::Pixelux` に必要な環境ターゲットを追加します。ゲーム内の生態系や進行ルールを自動で更新する処理は入りません。

### ウィンドウを開かずに使う

ソースのルートで次を実行すると、Vulkan、GLFW、音声、物理、Luaの依存ソースを取得せずにツールとテストを作れます。`PIXELUX_BUILD_MODULES=OFF` で5つの環境モジュールも外せます。

```powershell
cmake -S . -B build/cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_WITH_VULKAN=OFF -DPIXELUX_WITH_AUDIO=OFF -DPIXELUX_WITH_PHYSICS=OFF -DPIXELUX_WITH_LUA=OFF
cmake --build build/cpu --parallel 6
ctest --test-dir build/cpu --output-on-failure
cmake --install build/cpu --prefix build/cpu-sdk
```

この構成でも `Canvas` の描画とPNG保存、`PixeluxBake`、`PixeluxDoctor`、`PixeluxAgent`、`PixeluxReplay`、`px::runHeadless`、`FramePipeline::compile` を利用できます。`px::run`、GPUシェーダーの実行、画面の表示にはVulkan版が必要です。SDKのサンプルをビルドすると、両構成で `Inspect` が描画の実行順を出力し、`Agent` が足場ゲームを操作します。

## 光とUIを同じ画面で制御する

次の関数をゲームの `draw` で毎回呼びます。480×270の風景に960×540のUIを重ね、蛍と火の粉を別々に動かします。右のパネルには独自の影を付けています。

```cpp
#include <pixelux/frame.hpp>

void evening(px::Frame& f,bool freezeFireflies) {
    px::GpuEmitter flies;
    flies.count=180;
    flies.origin={132,170};
    flies.spread={75,26};
    flies.velocity={0,-6};
    flies.acceleration={};
    flies.start=px::rgb(0xcafd68);
    flies.end=px::rgb(0x49dbbd);
    flies.twinkle=.8f;
    flies.timeScale=freezeFireflies?0.f:1.f;
    f.emit(101,flies);

    px::GpuEmitter embers;
    embers.count=360;
    embers.origin={344,190};
    embers.seed=81;
    embers.trail=.06f;
    f.emit(102,embers);

    auto& ui=f.overlay({960,540});
    ui.rect(28,30,60,5,px::rgb(0x93f2ce));
    ui.rect(806,30,74,5,px::rgb(0xffce79));
    px::OverlayFX panel;
    panel.region={16,16,150,36};
    panel.blur=3;
    panel.tint=px::rgb(0x0c3440,170);
    f.overlayEffect(panel);
    panel.region={794,16,150,36};
    panel.tint=px::rgb(0x451828,180);
    panel.shadow=.65f;
    f.overlayEffect(panel);
}
```

### 粒子の継続とリセット

- 各画面で `fx.particles` がID 0を使います。`emit` は追加の16系統を受け付け、合計上限は65,536粒子です。IDは0以外の64ビット整数です。登録の順番は変えられます。IDの重複と上限超過は例外になります。
- `Frame::begin` は毎回登録を消去します。同じ系統を次のフレームにも登録するとGPU上の粒子が継続します。1回省略するか `count=0` にすると、その系統の状態を解放します。`timeScale=0` なら位置と明滅を一時停止できます。指定範囲は0～4です。
- `restart=true`、個数やシードの変更でその系統だけを再生成します。`restart` はリセットしたいフレームだけ有効にします。解像度を変えた場合、時刻を戻した場合、`fx.resetHistory` を有効にした場合は画面全体の履歴を初期化します。
- 親画面と `Frame::view` は独立した領域を使います。両方で同じIDを使えます。`AdaptiveQuality::apply(frame)` はその画面内の粒子を予算に合わせて比例配分します。各画面で描画設定を組み立てた後に適用してください。

### 領域ごとにUIの効果を変える

`overlayEffect` の領域は最終出力のピクセル単位です。幅と高さは正の値にします。画面ごとに最大16か所を登録でき、重なった画素では最後に登録した領域が優先されます。残りの画素には従来の `fx.overlay` を適用します。追加領域の影と発光は領域内のアルファ値だけを参照します。背景のぼかしは背後の風景を参照し、UIの色を最後に1回合成します。

[実装例](../examples/showcase_scene.hpp) ・ [パネルの実装](../examples/showcase.cpp) ・ [実画素のテスト](../tests/regions.cpp)

### 描画順を調べる

`FramePipeline::compile` は別視点の準備から、スプライト、粒子、距離場、照明、間接光、露出、後処理、UI、画面表示までの依存関係を解決します。子画面の合成結果を親画面から参照できます。`Frame::graph` には既存の `RenderGraph::compile` の結果を指定でき、色調補正の前に独自のHDR処理を実行できます。

```cpp
#include <pixelux/frame.hpp>
#include <iostream>

void inspectFrame(const px::Frame& f) {
    auto plan=px::FramePipeline::compile(f);
    for(auto step:plan.steps()) {
        std::cout<<(step.secondary?"inset  ":"main   ")<<px::stageName(step.stage)<<'\n';
    }
}
```

`Config::profile` で受け取る `FrameStats` の `scheduledStages` と `RenderStep::bit()` を照合すると、その処理が計画に含まれるか分かります。`stageDispatches` は両画面の計算シェーダー実行回数です。距離場を再利用した場合など、計画に含まれていても実行回数が0になることがあります。F1のコンソールでも `stats passes`、`stats effects`、`stats clock` で直前のフレームを調べられます。

[処理順の詳細](Rendering.md) ・ [描画計画の検査](../tests/pipeline.cpp) ・ [後処理の拡張](GPU.md#後処理グラフ)

## 公開APIと互換性

正式版の起点は1.0.0です。新規プロジェクトは `find_package(Pixelux 1.2 CONFIG REQUIRED COMPONENTS Runtime)` を使います。範囲指定は `1.0...<2`、版の固定は `1.1.0 EXACT` です。

旧開発版12.0.0～15.0.0のソースは引き続き再ビルドできます。既存の `find_package(Pixelux 15 CONFIG REQUIRED)` などは移行用に受け付けます。旧版の範囲指定は開発版15.0.0を含む場合に対応します。旧版の `EXACT` 指定は正式版の番号に更新してください。

| 確認すること | APIと方針 |
|---|---|
| ヘッダーの版 | [version.hpp](../include/pixelux/version.hpp) の `px::version`、`px::versionString`、従来の `PIXELUX_VERSION` |
| 利用できるソースの範囲 | `px::supportsSource({12,0,0})`。正式版は1.0.0から現在のSDKまで。旧開発版は12.0.0～15.0.0 |
| リンクしたエンジンの版と機能 | `Pixelux::Pixelux` の `px::buildInfo()`。`has(px::Feature::Audio)` などでビルド時の構成を確認 |
| 実際に選ばれたGPU | `Config::deviceReady`。Vulkan対応SDKをビルドできたことと、実行環境でデバイスを初期化できることは別です |
| セーブや入力テープ | 保存形式の版はエンジンの版と独立。`SaveFile` の既存データと移行関数をそのまま使えます |

公開窓口は `include/pixelux` のヘッダーと本書のCMakeターゲットです。`src` 内部の型、Vulkanのバッファ配置、コンパイル済みオブジェクトのABIは互換範囲に含みません。構造体にメンバーを追加したため、ゲーム、プラグイン、ライブラリを同じヘッダーと互換ツールチェーンでクリーンビルドしてください。静的ライブラリのファイルを手作業で列挙していた場合は、分割後の依存ライブラリを解決できるCMakeターゲットへ移行してください。

1.0系の互換性検査では、既存の公開名、主要な関数の型、列挙値、集成体の初期化、セーブ・録画・アーカイブを確認します。公開構造体の追加フィールドは末尾に既定値付きで追加し、互換性に影響する既定値の変更は移行手順に記載します。

```cpp
#include <pixelux/version.hpp>

static_assert(px::supportsSource({12,0,0}));
bool hasMixer() {
    auto build=px::buildInfo();
    return build.version==px::version && build.has(px::Feature::Audio);
}
```

ソースからは `cmake --build build/game --target pixelux_headers` で全公開ヘッダーの単独コンパイルを検査できます。実行ファイルを配る際は [API検査](../tests/api.cpp) と [旧版データ検査](../tests/legacy_data.cpp) も実行してください。
