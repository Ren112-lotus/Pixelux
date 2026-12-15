# Pixelux 12.0　光と材質、ゲーム開発のための新機能

[1.0への移行と新しいAPI](Pixelux15.md) ・ [開発ガイド](Runtime.md) ・ [Astra の場面別ガイド](Astra.md) ・ [UI](UI.md) ・ [描画順](Rendering.md) ・ [GPU 計測](Performance.md)

![月明かりと水面のある夜景を描く比較デモ](Showcase.png)

## 最初に試す

Windows 版は `PixeluxShowcase.exe` を開きます。C++ から組み込む場合は `find_package(Pixelux 12 CONFIG REQUIRED)`、リンク先は `Pixelux::Pixelux`、一括ヘッダーは `<pixelux/runtime.hpp>` です。以下の C++ 例はこのヘッダーを読み込んだ状態を想定しています。

| 操作 | 結果 |
|---|---|
| 左右、ホイール、LB / RB | 項目を移動。下の目盛りを押すと直接選択 |
| Space、パッドの A | 選んだ効果のオン・オフ |
| C、画面上でドラッグ | 左がオフ、右がオン。同じ時刻の絵を比べて境界を移動 |
| 1～4 | 内部解像度を 320×180、480×270、640×360、960×540 に切り替え |
| H、P、F12 | パネルを隠す、風景の時間を止める、PNG を保存 |
| M、R | 音楽を再生・一時停止、残響を森・ホール・洞窟の順に変更。音声有効時のみ |
| F1、Q | コンソールと負荷グラフ、自動品質調整の切り替え |

### 比較できる15項目

| 番号 | 見る場所 | 主な API |
|---|---|---|
| 01 | 月明かりと湖の総合例 | `Effects` の組み合わせ |
| 02 | 窓の灯りが壁に沿って広がる範囲 | `Lighting::cascades`、`Frame::useSurface` |
| 03 | 灯りの輪郭が何段に分かれるか | `Lighting::bands` |
| 04、05 | 丸い飾りを透かして見た雲と山の輪郭 | `OpticalMaterial::glass`、`ice` |
| 06 | 水際の泡、深い場所の色、波紋 | `Water::shoreFoam`、`absorption` |
| 07、08 | 月の前の雲、手前の霧と光の散乱 | `Atmosphere::clouds`、`shafts` |
| 09、10 | 同じ紋章の凹凸、反射色とハイライト | `normalMap`、`OpticalMaterial::metallic` |
| 11 | 明るい夕空の色と暗部の階調 | `ToneMap::Cinema` |
| 12 | 桟橋の上を流れる光の粒と軌跡 | `GpuEmitter` |
| 13 | 山の稜線と屋根を動かしたときの滑らかさ | `CameraRig::pixelCamera` |
| 14 | 「夜明けの紋章」の背後に透ける風景、文字の発光 | `OverlayFX` |
| 15 | 蛍・火の粉・雪・魔法の同時表示、4つのパネル。5～8とShiftで切り替え | `Frame::emit`、`Frame::overlayEffect`（14.0以降） |

起動時の番号は `--mode 1` ～ `--mode 15` です。`--off`、`--split`、`--clean`、`--size 1` ～ `--size 4` を併用できます。`--check` は UI の切り替えボタンを除外して各比較の画素差を検査します。`--proof` は同じ検査を行いながらオン・オフの PNG 30 枚を保存します。従来の154項目は [別のギャラリー](Effects.md) にあります。

```powershell
./PixeluxShowcase.exe --mode 4 --split --capture glass.png
./PixeluxShowcase.exe --mode 12 --clean --capture sparks.png
./PixeluxShowcase.exe --proof comparisons
./PixeluxShowcase.exe --sound lake.wav
```

[表示と操作](../examples/showcase.cpp) ・ [全項目のパラメーター](../examples/showcase_scene.hpp) ・ [音響の例](../examples/showcase_music.hpp)

## 描画の設定

![ガラスの効果を左右に並べた比較。左は透明な枠、右は山や空の像が屈折する](Optics.png)

### ガラスと氷

先にキャンバスへ背景を描きます。`Surface::material` の 0 は従来の材質、1～15 はそのフレームの `fx.materials` を参照します。材質番号は必要なときにだけ追加領域を使います。奥行きと光源マスクの精度はどちらも16ビットです。

```cpp
void glass(px::Frame& frame) {
    frame.fx.materials[1] = px::OpticalMaterial::glass(px::rgb(0xbef9f7));
    frame.fx.materials[1].thickness = 16;
    frame.fx.materials[2] = px::OpticalMaterial::ice();
    auto& surface = frame.surface();
    for (int y = -28; y <= 28; ++y) {
        for (int x = -28; x <= 28; ++x) {
            if (x*x + y*y > 28*28) continue;
            px::Surface pane;
            pane.normal = {x/29.f, y/29.f};
            pane.material = 1;
            surface.set(120+x, 90+y, pane);
        }
    }
}
```

- `thickness` は屈折の距離と吸収に効きます。`ior` は屈折率、`roughness` は映り込みの広さ、`dispersion` は色の分離、`frost` は霜の量です。金属光沢は `metallic` と光源から作ります。
- 屈折は画面内の照明前の背景と手前レイヤーから参照します。画面外や隠れた物体の復元、複数のガラスを順に通る光路、水面反射を再帰的に屈折させる処理はありません。
- `SurfaceImages::material` と `Material2D::material` は画像の赤チャンネルを整数の材質番号として読みます。番号 1 には赤の値 1 を使います。`Surface::transmission` は影を透過する光の色、`OpticalMaterial::transmission` は背景が透ける強さです。

### 光、法線、雲、水

```cpp
void lightScene(px::Frame& frame) {
    auto& lighting = frame.fx.lighting;
    lighting.bands = 6;
    lighting.wrap = .18f;
    lighting.sdfShadows = true;
    auto& gi = lighting.cascades;
    gi.strength = .8f;
    gi.edgeGuard = .9f;
    gi.saturation = 1.12f;
    px::Light light{92, 64, 105, px::rgb(0xffcf89), 1.35f};
    light.shadows = true;
    frame.light(light);
    px::Surface wall;
    wall.height = 1;
    wall.occlusion = 1;
    frame.surface().fill({122, 32, 3, 92}, wall);
    px::Surface lamp;
    lamp.emission = light.color;
    lamp.radiance = 2;
    frame.surface().fill({89, 61, 7, 7}, lamp);
}
```

光の回り込みには [Radiance Cascades](GPU.md) を使います。`edgeGuard` を 1 に近づけるほど、補間時に壁の反対側のサンプルを除外します。細い遮蔽物には小さい `spacing` を選んでください。距離場と有限本の光線を使う近似なので、小さな光源や薄い壁は見落とすことがあります。

| 表現 | 設定方法 |
|---|---|
| 透明部分を含む絵から法線を作る | `px::normalMap(sprite, px::NormalSettings{})`。`bevel` で縁、`radius` で広い起伏、`detail` で細かい絵柄を調整。繰り返すタイルには `wrap=true` |
| 雲と光の散乱 | `fx.atmosphere.clouds`、`coverage`、`cloudLine` で雲を配置。`shafts` と `anisotropy` で太陽方向の散乱を調整。`samples` は 2～32。材質マップがあるときは遠景の `depth` を 0.5 より大きく設定 |
| 水面 | 背景を描いたら `Water` の `y`、`absorption`、`shoreFoam`、`refraction` を決めて `frame.reflect(water)` を呼び、その後に手前の物体を描く。個別の水域にも設定可能 |
| 色 | `fx.grade.toneMap = px::ToneMap::Cinema`。暗部の `toe`、明部の `shoulder`、ハイライトの彩度低下 `highlightDesaturation` を調整。LUT と併用可能 |
| 粒子 | `count` を 1～65,536 にし、`attractor` を中心に `attraction` と `swirl` で吸引と旋回。`drag` は減速、`trail` は秒単位の尾、`endSize` は消える直前の大きさ。尾は描画負荷を抑えるため最大18ドット |

### カメラと UI

```cpp
px::Camera cameraFor(px::Frame& frame, const px::CameraRig& rig) {
    auto camera = rig.pixelCamera(frame, {960, 540});
    auto& ui = frame.overlay({960, 540});
    ui.rect(36, 44, 270, 80, px::rgb(0x101935, 92));
    auto& panel = frame.fx.overlay;
    panel.region = {36, 44, 270, 80};
    panel.blur = 4;
    panel.glow = .36f;
    panel.shadow = .7f;
    return camera;
}
```

`rig.follow` を更新時に呼び、描画時には上の関数が返すカメラでワールド座標を投影します。整数位置からの端数は拡大合成で反映されます。UI は出力座標に固定されます。内部 480×270、出力 960×540 の場合は 0.5 ドット刻みで動きます。等倍では移動の細かさは増えません。視界の端は最寄りの画素で補います。

`OverlayFX::region` は出力座標の矩形で、空なら出力全体に適用します。`blur` は背景の論理画素、`radius` と `shadowOffset` は UI の出力画素です。`dissolve` は 0 で通常表示、1 で消えます。ひとつのフレームで指定できる領域は1つです。別の `Frame::view` は独立した設定を持ちます。

## 素材と保存

### 素材をまとめる

実行版では `PixeluxBake.exe`、SDK では `bin/PixeluxBake.exe` を使います。Windows のファイル名は Unicode で受け取ります。コマンドに渡した出力先の既存ファイルは更新されるため、出力用のフォルダーを分けてください。

```powershell
./PixeluxBake.exe atlas baked/icons art/gem.png art/key.png
./PixeluxBake.exe normal baked/relief.png baked/icons.png
./PixeluxBake.exe pack baked/game.pxa baked/icons.png baked/icons.json baked/relief.png
./PixeluxBake.exe verify baked/game.pxa
```

`atlas` は透明な外周を切り、各領域の縁を1画素延ばして配置します。キーは拡張子を除いたファイル名です。`pack` はファイル名を拡張子付きで使います。同名の素材を使う場合は C++ の `AtlasBuilder::add` と `AssetPack::addFile` で別々の名前を付けてください。

```cpp
void drawIcon(px::Canvas& canvas) {
    auto atlas = px::SpriteAtlas::load("baked/icons.png", "baked/icons.json");
    auto gem = atlas.regions.at("gem");
    auto r = gem.source;
    canvas.blit(atlas.image, r, {32+gem.offset.x, 32+gem.offset.y, r.w, r.h});
    auto pack = px::AssetPack::load("baked/game.pxa");
    auto relief = pack.sprite("relief.png");
    auto info = px::Json::parse(pack.text("icons.json"));
}
```

実際のゲームでは読み込み結果をシーン間で保持します。`AssetPack` は圧縮された各項目をメモリに保持し、要求時に個別に展開して CRC を照合します。1項目の展開後は最大256 MiB、パックは最大512 MiB、最大65,536件です。CRC は破損検知用です。

`Assets::watch` で依存ファイルを登録し、開発中に `pump(true)` を呼ぶと変更時に再読み込みします。`inspect()` は状態、リビジョン、依存ファイル、使用量を返します。`budget(bytes)` で解放できるキャッシュを古い順に整理します。参照中の素材、ドライバーのメモリ、計測対象外の型は予算を超える場合があります。

### 翻訳とセーブ

```cpp
void saveExample(const std::filesystem::path& folder) {
    px::Localization messages;
    messages.define("ja", {{"found", "{name}を入手"}});
    messages.select("ja-JP", "en");
    auto line = messages.get("found", {{"name", "夜明けの紋章"}});
    px::SaveSlots slots(folder, 2, 8);
    slots.migrate(1, [](px::Json& data) { data["coins"] = 0; });
    px::AutoSave timer(30);
    timer.dirty();
    auto write = [&] { slots.save(1, {{"coins", 20}, {"item", "dawn"}}); };
    timer.tick(1.f/60, write);
    timer.flush(write);
    auto saved = slots.load(1);
    if (saved.recovered) { /* 直近の正常な世代を読み込んだことを通知する */ }
}
```

辞書はキーと文字列の JSON オブジェクトです。選択した地域、基本言語、予備言語の順に探し、最後はキー自体を返します。`Font::fallback` に登録した書体で不足するグリフを補えます。

`SaveSlots` はスロットごとに世代を作ります。差分の方が小さく、復元結果が一致するときだけ差分を記録し、一定回数で全体を保存します。前の全体保存とその差分は回復用に残ります。保存先は1つの書き込み元から使用します。`SaveFile` はチェックサムと整形後の JSON を含めて64 MiB までです。`AutoSave` はゲーム中ずっと保持し、変更時に `dirty`、更新時に `tick`、終了前に `flush` を呼びます。コールバックが例外を送出した場合は未保存の状態が残ります。

## 音響

`PIXELUX_WITH_AUDIO=ON` で有効です。`Audio::open` は音声デバイスの再生を開始します。デバイスを開かずに `Audio::mix` で48 kHz ステレオの波形を生成することもできます。

```cpp
#ifdef PIXELUX_WITH_AUDIO
px::Voice chime(px::Audio& audio, std::shared_ptr<const px::Sound> sound) {
    audio.room(px::Room::cave());
    px::Play options;
    options.position = px::Vec2{180, 84};
    options.reverb = .68f;
    auto voice = audio.play(sound, options);
    const std::array walls{px::AcousticWall{{96, 40, 6, 100}, .7f}};
    px::Vec2 ear{52, 84};
    audio.listener(ear);
    audio.filter(voice, px::obstruction(ear, *options.position, walls), 8500);
    return voice;
}
#endif
```

- `Room::forest`、`hall`、`cave` は共有の残響設定です。`Audio::send` は各音の送り量、`Audio::filter` は遮蔽率とローパスの周波数を変更します。移動する音源はゲーム側で再計算します。`AmbientZone::weight` は矩形の外で減衰する重みを返します。
- `Audio::stems` は同じ長さの音源をサンプル単位でそろえてループ再生します。`gain` で各パートをフェードします。`crossfade` は音源やファイルを等電力で切り替えます。空きが足りなければ切り替えず、無効な `Voice` を返します。
- `meter` で左右のピーク、実効値、クリップ数、発音数を確認できます。デモの `--sound` はオリジナルの2つの音源を混ぜた12秒の WAV を書き出します。

## キャラクターと操作

```cpp
void moveExample(const px::Input& input, float dt) {
    px::ActionMap actions;
    actions.bind("move", {px::Binding::key(px::Key::A, -1),
                          px::Binding::key(px::Key::D),
                          px::Binding::axis(px::PadAxis::LeftX)});
    actions.bind("jump", {px::Binding::key(px::Key::Space)});
    actions.bind("drop", {px::Binding::key(px::Key::S)});
    px::PlatformController player;
    player.teleport({20, 42});
    std::array floor{px::Platform{1, {0, 60}, {64, 16}},
                     px::Platform{2, {64, 44}, {32, 16}, px::PlatformKind::Ascending},
                     px::Platform{3, {96, 44}, {64, 6}, px::PlatformKind::OneWay}};
    px::ActionTape tape(42, dt);
    actions.update(input);
    tape.record(actions, dt);
    player.step(dt, px::PlatformInput::actions(actions), floor);
}
```

`actions`、`player`、`tape` はゲームではメンバー変数にし、固定更新ごとに最後の3行を呼びます。`dt` は `Game::update` から渡します。12.1 から既定の記録間隔は固定更新と同じ 1/120 秒です。古い記録を別の更新周期で読む場合は `applyAtTick` を利用できます。座標は右が正の X、下が正の Y。`Body::position` は左上、`Platform::id` は毎回同じ正の番号です。リスポーン時は `teleport` で接地情報も初期化します。

- `Ascending` は右上がり、`Descending` は右下がり。`OneWay` は下から通過でき、上から降りるときは `drop` を使います。移動床は tick 開始時の位置と、その tick 中の変位 `delta` を渡し、全員の `step` 後に位置を進めます。回転床や剛体間の反力は対象外です。
- `Movement` の `coyote` は足場を離れた後の猶予、`jumpBuffer` は着地直前の先行入力、`jumpCut` はジャンプを早く離したときの上昇速度の倍率です。`PlatformState` から接地した床の ID、法線、着地、挟まれた状態を取得できます。
- `captureBinding` は新しく入ったキー、ボタン、軸を検出します。`Binding::key(Key::K).with(Key::Control)` のように修飾キーを追加できます。`radialStick` はアナログ入力の遊びと感度、`PressBuffer` は入力の保持とリピートを扱います。
- `ActionTape::save` と `load` で操作を保存し、記録と同じ周期なら `apply(tick, actions)` で再生します。12.1以降は `applyAtTick(tick, hz, actions)` で異なる周期にも合わせられます。記録対象は名前付きのアクションです。ゲームの初期状態、乱数の利用順、更新刻みはゲーム側で合わせます。物理や GPU の出力を機種間で完全一致させる機能ではありません。

### 骨格、ブレンド、イベント

```cpp
px::Pose armPose(px::Vec2 target) {
    px::Skeleton rig;
    rig.add({});
    rig.add({0, {{18, 0}}});
    rig.add({1, {{14, 0}}});
    auto pose = rig.sample({}, 0);
    auto result = rig.solveIK(pose, 2, target, 1, .9f);
    return pose;
}
```

`solveIK` は末端の原点と直上の2関節を使います。対象の2本の骨は正の均一スケールが必要です。届かない目標には長さを保って近づき、結果の `tip`、`error`、`reached` を返します。多関節や角度制限には `solveChain` を使います。目標と結果は `root` で変換した後の座標系です。

`BlendTree` は一次元の線形補間と二次元の距離に応じた重み付けに対応します。各モーションの長さに対し同じ位相でサンプルします。上半身だけ別の動きを重ねるときは `Skeleton::layer` で骨ごとの重みを渡します。`MotionCursor::advance` は時間順に並べた `Motion::events` から今回通過したイベントを返します。逆再生と複数ループに対応し、開始点を除き終点を含みます。ループの終端と次の先頭に別々のイベントを置けば両方が発火します。

## 負荷の調整と診断

```cpp
struct Tools {
    px::AdaptiveQuality quality;
    px::Profiler profiler{240};
    void bind(px::Config& config) {
        config.profile = [this](const px::FrameStats& stats) {
            profiler.record(stats);
            quality.observe(stats);
        };
    }
    void draw(px::Frame& frame, std::shared_ptr<const px::SurfaceMap> snapshot) {
        auto zone = profiler.zone("lighting");
        frame.useSurface(snapshot);
        frame.fx.lighting.sdfShadows = true;
        quality.apply(frame.fx);
    }
};
```

- `frame.useSurface` に同じ読み取り専用マップを渡すと、GPU 上の材質を再利用します。マップの内容が変わったら新しいオブジェクトに置き換えてください。`frame.surface()` を呼ぶとそのフレーム用の編集可能なコピーに切り替わります。動的な材質付きスプライトを重ねる場合は距離場を再計算します。
- `AdaptiveQuality` は有効な効果の設定後に1回だけ適用します。既定で16.667 msを目安に、負荷が高い状態が続けば間接光の密度、影、雲のサンプル数、粒子数を段階的に抑えます。余裕が続くと品質を戻します。GPU 計測が使えない場合は CPU の更新・描画・記録時間を参考にします。
- `Config::deviceReady` は選択された Vulkan デバイス名、バージョン、ヒープ容量、バッファー上限などを返します。ヒープ容量は空き容量とは異なります。`FrameStats::reusedSurfaces` と `reusedFields` で再利用回数を確認できます。
- `Profiler::summary` は記録した期間の平均と95パーセンタイル、`saveCsv` はフレーム別の数値を出します。`Config::profile` を使うと GPU の完了待ちが入るため、製品ビルドでは必要な場合だけ接続してください。
- `DebugOverlay` は `World` と `Assets` を渡すと `entities`、`select NAME`、`move X Y`、`assets` などを利用できます。表示中はゲーム側への入力を止めてください。比較デモの F1 では `stats`、`effect off`、`effect on` を試せます。

## 以前のプロジェクトを移行する

| 追加された版 | 公開機能 | 確認できるテスト |
|---|---|---|
| 8.0 | 素材、ローカライズ、セーブ、計測とデバッグ | [content](../tests/content.cpp) ・ [debug](../tests/debug.cpp) |
| 9.0 | 残響、遮蔽、音楽の切り替え | [acoustics](../tests/acoustics.cpp) |
| 10.0 | 光、透明材質、雲、色調、粒子、カメラ、UI 描画 | [optics](../tests/optics.cpp) |
| 11.0 | IK、ブレンド、足場、入力とリプレイ | [motion](../tests/motion.cpp) ・ [controller](../tests/controller.cpp) |
| 12.0 | GPU バッファーの再利用と負荷に応じた描画品質、配布ツール | [retained](../tests/retained.cpp) ・ [debug](../tests/debug.cpp) |

1. 既存の SDK と混ぜず、CMake の `find_package` を12に更新し、エンジンと利用側を両方再ビルドします。公開構造体と共有するシェーダー定数のサイズが変わりました。
2. 新しい視覚効果は指定した場合だけ有効です。従来の `normalMap(sprite, strength)`、`ActionMap` の5要素の設定、`SaveFile` の形式を引き続き利用できます。`SaveSlots` を導入する場合は旧ファイルのデータを明示的に保存し直します。
3. ソース版で GLSL を変更した場合は `./tools/shaders.ps1` で SPIR-V を更新してから再ビルドします。付属のバイナリを使う場合はシェーダーコンパイラは不要です。
4. `PIXELUX_BUILD_MODULES=OFF` にしても本ガイドの描画と操作を使えます。`PIXELUX_WITH_AUDIO=OFF` では音源と音響デモが除外されます。`PIXELUX_BUILD_TOOLS=OFF` で素材コマンドのビルドを省けます。
