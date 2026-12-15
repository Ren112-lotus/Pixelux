# Pixelux の描画とエフェクト

[12.0 の描画と材質の使い方](Pixelux12.md) ・ [比較デモの設定](../examples/showcase_scene.hpp)

[ギャラリーの使い方](../README.md) ・ [全154項目の表](Effects.md) ・ [GPU 描画と独自シェーダー](GPU.md) ・ [検証用のシーン](../examples/gallery)

## フレームの流れ

[FramePipeline](../include/pixelux/pipeline.hpp) から各フレームの描画順を取得できます。[計画の実装](../src/pipeline.cpp) ・ [Vulkanの記録](../src/renderer.cpp) ・ [実行順を表示する例](Pixelux15.md#描画順を調べる)

`px::Game::update` の既定は 120 Hz です。変更は `Config::timing.tickRate` で指定します。位置、時刻、粒子、波などをゲームオブジェクトに保持し、`draw` ではその時点の絵を構成します。`Frame::begin` が毎フレーム、キャンバス、各設定、光源、マップ、レイヤーを初期化します。前のフレームの設定を使うときも `draw` で再設定してください。

| 順番 | 処理 | 主な実装 |
|---|---|---|
| 1 | CPU で図形、スプライト、タイル、レイヤー、ステンシルを合成 | [canvas.cpp](../src/canvas.cpp)・[composite.cpp](../src/composite.cpp) |
| 2 | Vulkan に色、材質、光源、波形、色変換表を渡す | [gpu_settings.cpp](../src/gpu_settings.cpp) |
| 2a | GPU でスプライトを選別し、色・材質を合成 | [cull.comp](../shaders/cull.comp)・[raster.comp](../shaders/raster.comp)・[material.comp](../shaders/material.comp) |
| 3 | 距離場の生成、粒子の並列更新、水面と前景の合成、直接光、影、霧 | [particles.comp](../shaders/particles.comp)・[world.comp](../shaders/world.comp) |
| 4 | 間接光、光芒、GPU 粒子の加算、Radiance Cascades、自動露出の測光 | [radiance.comp](../shaders/radiance.comp)・ [indirect.comp](../shaders/indirect.comp)・[meter.comp](../shaders/meter.comp) |
| 5 | ガウシアンブラー、レンズ効果、座標変換、画素の並べ替え | [gaussian.comp](../shaders/gaussian.comp)・[lens.comp](../shaders/lens.comp)・[warp.comp](../shaders/warp.comp)・[sort.comp](../shaders/sort.comp) |
| 5a | 独自の HDR 後処理グラフ | [graph.cpp](../src/graph.cpp)・[post.inc](../shaders/post.inc) |
| 6 | 露出、トーンマッピング、色調、画面特性、時間方向の合成、減色 | [grade.comp](../shaders/grade.comp)・[color.glsl](../shaders/color.glsl) |
| 7 | 高解像度の文字や別画面を合成し、ウィンドウへ表示 | [overlay.comp](../shaders/overlay.comp)・[present.frag](../shaders/present.frag) |

必要な処理だけを実行します。照明から光学処理までは浮動小数点 RGBA の中間バッファを使い、出力は SDR の RGBA8 です。`Effects::hdr` は 1 を上回る輝度を保持します。HDR10 モニターへ信号を送る機能は含みません。描画色はドット絵の色を保つため、通常の画像の RGB 値を基準に合成します。

## ★001・002　解像度を分ける

![低解像度の景色に高解像度の方位盤を重ねる](DualResolution.png)

`Config::resolution` でゲームのドット数を、`Config::window` で最初のウィンドウサイズを決めます。実行中は `Context::setResolution(w,h)` で変更できます。整数倍の余白を使うかは `Context::integerScale`、最終表示の最近傍と線形補間は `Context::pixelPerfect` で選びます。`Frame::filterBase` は高解像度レイヤーへ拡大するときの補間です。

```cpp
// Config::resolution = {320,180} のゲームで draw から呼ぶ
void drawSky(px::Frame& f) {
    f.canvas.gradient(0, 180, px::rgb(0x12204a), px::rgb(0xe89199));
    f.canvas.ellipse(102, 54, 23, 23, px::rgb(0xffefc8));
    f.filterBase = false;
    auto& ui = f.overlay({960,540});
    ui.rect(36, 34, 143, 1, px::rgb(0x91ffde));
    ui.rect(36, 32, 80, 5, px::rgb(0x91ffde));
}
```

`overlay` の透明な領域からゲームが見えます。`destination` に描画先の矩形を指定すると、パネルの中にゲーム画面を収められます。PNG と `Config::readback` は画面の余白を含まない最終合成サイズです。コールバック内で受け取る画素は、その呼び出しの間だけ有効です。

### 描画順と別の画面

- `f.layer(20).image` などの描画は番号の小さい順に `canvas` の上に合成します。`f.flushLayers()` で途中合成もできます。`Layer::style` で使うマスクとステンシルは、合成まで生存させてください。
- CPU で再利用する絵には `RenderTexture` を使い、`snapshot()` で独立した `Sprite` を取り出します。`Sprite` の色はストレートアルファ、`Canvas::data()` は乗算済みアルファです。
- GPU 上で別の照明や色調を使う場合は `f.view({160,90}, {20,20,320,180})` が返す `Frame&` に描きます。最後にその矩形へ最近傍で合成します。3番目の引数を `0.5f` にすると左半分だけが表示されます。4番目は仕切り線の色です。独立した描画先は1つで、入れ子にはできません。

## ★012・013・031・032・117　光、影、霧

![影を計算しない左半分と動的な影が付く右半分](Shadow.png)

`SurfaceMap` は各ドットの法線、光沢、高さ、発光、遮蔽、透過色、奥行き、光源マスクを保持します。高さは地面が 0、奥行きはカメラ側が 0 です。下の例では、床を横切る光源が柱の向こうに影を作ります。

```cpp
void drawPillar(px::Frame& f) {
    auto& c = f.canvas;
    c.clear(px::rgb(0x344363));
    c.rect(225, 90, 20, 88, px::rgb(0x68bbb8));
    px::Surface stone;
    stone.height = 1;
    stone.occlusion = 1;
    stone.depth = .2f;
    f.surface().fill({225,90,20,88}, stone);

    px::Light lamp{158, 116 + 44 * std::sin(f.fx.time), 250, px::rgb(0xffb65d), 1.5f};
    lamp.shadows = true;
    f.light(lamp);
    f.fx.lighting.ambient = {.34f,.41f,.62f};
    f.fx.lighting.shadowPixel = 3;
    f.fx.atmosphere.volumeFog = .22f;
    f.fx.atmosphere.volumeLight = .38f;
}
```

- `px::LightKind` で点、スポット、平行、矩形の面光源を選べます。位置、半径、面の大きさ、影の柔らかさは論理ドット単位です。スポットの角度は度数法で指定します。
- `occlusion` が 0 の面は影を落としません。1 の場合は `transmission` が黒なら光を遮り、色付きならその色を透過させます。`Light::mask` と `Surface::lightMask` のビットが重なるときだけ直接光が当たります。
- `SurfaceMap::stamp` に `SurfaceImages` を渡すと、PNG などから法線の RG、高さ・光沢・深度の R、マスクの A、発光色を読み込めます。光源の模様は `Light::cookie` へ渡し、64×64 に変換して投影します。
- 光源は各画面96個までです。影は高さマップ上を辿り、`shadowSteps` で最大サンプル数を指定できます。広い光源を多数置くときは、影が必要な光源だけ `shadows` を有効にしてください。

## ★045・046　水面

```cpp
void river(px::Frame& f, const px::WaveField& waves) {
    px::Water water{169, px::rgb(0x153859), .32f, .86f, 139};
    water.distortion = 1.5f;
    water.transmission = .38f;
    water.refraction = .7f;
    water.caustics = .2f;
    water.fresnel = .45f;
    f.reflect(water);
    f.waves(waves);
    f.ripple({{180,219}, 32, 4, 8, 10});
    f.canvas.rect(26, 182, 45, 4, px::rgb(0x321f38));
}
```

`reflect` の前に、水面より上に反射させる絵、下に水中の絵を描きます。呼び出すとその時点までの絵が保持され、以降の描画は手前に重なります。`reflect` は水平な1面、[`reflectRegions`](GPU.md#複数の水面) はマスク付きで画面ごとに最大16面を扱えます。水平線は `0 < y < 高さ` の範囲です。`distortion` は反射像のずれ、`refraction` は水中の屈折、`transmission` は水中の見えやすさを制御します。

`WaveField` はゲーム側で保持してください。`disturb({x,y}, radius, delta)` で格子に変位を与え、`advance(dt)` で減衰する波を進めます。単位は格子のセルです。`Frame::ripple` は画面の論理ドットで指定する独立した波紋で、16個まで重ねられます。

## ★077・078・092～094・112～116　光彩と色

![左はパレット減色、右はブルーノイズを加えた減色](BlueNoise.png)

```cpp
void finish(px::Frame& f) {
    auto& fx = f.fx;
    fx.bloom = .56f;
    fx.optics.threshold = .59f;
    fx.optics.halation = .36f;
    fx.optics.bloomPixel = 3;
    fx.grade.contrast = 1.08f;
    fx.grade.saturation = 1.13f;
    fx.grade.shadows = {0,.018f,.05f};
    fx.grade.highlights = {.08f,.025f,0};

    static const auto lut = std::make_shared<px::Lut3D>(
        px::Lut3D::generate(17, [](px::Vec3 v) {
            return px::Vec3{v.x*1.04f, v.y, v.z*.94f+.04f};
        }));
    fx.grade.lut = lut;
    fx.grade.lutAmount = .75f;
    auto& p = fx.palette;
    p.colors = {px::rgb(0x10112b), px::rgb(0x323663), px::rgb(0x518184),
                px::rgb(0x75ccc3), px::rgb(0xfcab76), px::rgb(0xfff3c6)};
    p.mode = px::PaletteMode::Nearest;
    p.dither = px::Dither::BlueNoise;
    p.strength = .15f;
}
```

- `bloom` は明るい部分を周囲ににじませます。`halation` は赤みの強い光彩、`bloomPixel` は光彩を計算する格子の幅です。
- `Lut3D::load("look.cube")` は各辺2 ～ 65サンプルの 3D LUT に対応します。R が最も速く変わる配列順で、`DOMAIN_MIN` と `DOMAIN_MAX` を扱います。計算した表は保管し、毎フレーム同じ `shared_ptr` を渡せます。
- 2 ～ 256色のパレットを指定できます。`Nearest` は近い色、`Luminance` は明るさ、`IndexedRed` は赤成分の値をインデックスとして使います。特定の色を循環させるときは `cycleStart`、`cycleCount`、`cycleHz` を指定します。速度は1秒あたりの移動エントリ数で、負値にも対応します。
- `Dither::Ordered` は 8×8 の Bayer 行列、`Dither::BlueNoise` は周期境界の 64×64 の順位表を使います。パターンを時間方向に固定して、静止時のちらつきを防いでいます。ディザは色数制限の前に適用します。厳密にパレット内だけの色を表示する場合は最終拡大に最近傍を使ってください。

## 粒子と時間

`<pixelux/vfx.hpp>` を追加すると `ParticleSystem`、`Weather`、`Wind`、`Trail`、`Afterimages`、`DayCycle` が使えます。位置は論理ドット、速度は毎秒の移動量、時間は秒で指定します。

```cpp
#include <pixelux/vfx.hpp>

struct Sparks {
    px::ParticleSystem cpu{600};
    Sparks() {
        cpu.gravity = {0,80};
        cpu.collider = px::ParticleSystem::floor(216);
    }
    void update(float dt) {
        px::Particle spark;
        spark.position = {180,170};
        spark.velocity = {15,-42};
        spark.lifetime = 2;
        spark.emission = 1.5f;
        cpu.emit(spark);
        cpu.update(dt);
    }
    void draw(px::Frame& f) {
        cpu.draw(f);
        auto& gpu = f.fx.particles;
        gpu.count = 4096;
        gpu.origin = {276,177};
        gpu.spread = {40,8};
        gpu.turbulence = 23;
        gpu.glow = .55f;
    }
};
```

CPU の粒子は衝突処理、外力、寿命終了時の子粒子の発生を個別に設定できます。GPU 側は画面ごとに `fx.particles` と追加16系統で合計65,536個です。`count` や `seed` を変更した系統だけが初期化されます。複数の発生源は [ID付きの登録例](Pixelux15.md#粒子の継続とリセット) を参照してください。

`Effects::time` がシェーダーの時刻です。カメラの切り替えやシーンの入れ替えでは `resetHistory=true` としてください。露出計、GPU 粒子、前フレームの合成状態を作り直します。再生を止めるときは時刻を固定し、残像などを保持する場合は `holdHistory=true` にします。デモでは時間を使う比較用に、過去のフレームを先に描画しています。

## 表現の範囲

- 体積光・霧、大気散乱、反射、間接照明は、画面内の色や深度、高さを利用する 2D 向けの近似です。`lighting.indirect` は周辺の光を1回集め、`lighting.cascades` は距離と方向を分割して光を集めます。面光源は矩形上の近い点からの距離で強度を求めます。
- 被写界深度や可変サイズのドットには `Surface::depth` を使います。モーションブラーの移動方向は `Optics::motion` で与えます。画素ソートは横64ドットのブロック内で、しきい値以上の連続した画素を並べ替えます。
- CRT、VHS、NTSC、フィルム、データモッシュ、暗視などは見た目を作る処理です。動画の圧縮データや実際の温度を取得する機能はありません。
- ギャラリーは各機能を個別に確認する構成です。自作ゲームでは `f.fx` の複数の値、光源、材質、粒子を同じフレームに指定できます。各項目の詳細は [C++ のシーン実装](../examples/gallery) と [シェーダー](../shaders) を参照してください。
