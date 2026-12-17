# Astra 向け Pixelux 機能ガイド

**Pixelux 1.2.0** は C++20 と Vulkan を使う 2D ゲームエンジンです。Astra の風景を描くときは、まず光源と材質を置き、霧や水面、色調を調整します。雲や波は描画機能だけでも動かせます。地形や生態系の状態をゲームで扱いたいときは、環境モジュールを個別に選べます。

[1.0 の API と移行手順](Pixelux15.md) ・ [旧開発版8.0～12.0 の API と使用例](Pixelux12.md) ・ [15項目の比較デモ](../examples/showcase_scene.hpp) ・ [実測値](Performance.md)

[場面から探す](#場面から探す) · [描画と演出](#描画と演出) · [ゲームの仕組み](#ゲームの仕組み) · [自然環境](#自然環境) · [実装例と確認方法](#実装例と確認方法)

| 013　動的な影 | 045　水面反射 | 094　指定パレットへの減色 |
|:---:|:---:|:---:|
| ![右側で柱が光を遮り、床に影が伸びる](astra/013-shadow.png) | ![右側で塔と灯籠が水に映る](astra/045-water.png) | ![右側で空や桜の色が16色のパレットに揃う](astra/094-palette.png) |
| `Light::shadows` | `Frame::reflect` | `PaletteMode::Nearest` |

各画像とも **左が効果なし、右が効果あり** です。[ギャラリー](#windows-で見比べる) では境界線をドラッグして、同じ場所の変化を確認できます。

## Astraで1.1を使うとき

移動や環境シミュレーションの調整には [Agent と状態観測](Agent.md) を使えます。生成シードを固定し、座標や地形の変化を部位別に比較できます。画像・設定の検査と再読み込みは [診断ガイド](Diagnostics.md) にあります。

![蛍、火の粉、雪、魔法が重なる湖](FourLights.png)

- **風景と光**　蛍、火の粉、雪、魔法を別々の `GpuEmitter` に設定します。`Frame::emit` のIDは画面上の位置や登録順が変わっても固定します。魔法の発生時間や開放条件はAstraで決め、開始したフレームだけ `restart=true` を渡せます。
- **かばんや会話欄**　`Frame::overlay` に文字とアイコンを描き、枠ごとに `Frame::overlayEffect` の領域を指定します。会話欄だけをぼかしたり、選択肢の発光色だけを変更できます。
- **制作ツール**　マップや素材の検査には `Pixelux::Assets`、`Pixelux::Tiles`、`Pixelux::Graphics` を選べます。ゲームウィンドウの生成は不要です。天候の見た目だけを描く場合は環境シミュレーションをリンクする必要もありません。
- **動作の比較**　`PixeluxShowcase.exe --mode 15` で5～8を押すと4系統の粒子、Shiftと同じ数字でパネルの効果を切り替えられます。F1を押して `stats effects` を実行すると直前の個数が分かります。

## 場面から探す

| 作りたい場面 | Pixelux で組み合わせる機能 | Astra 側で決めること |
|---|---|---|
| 窓越しに街を見せる、氷の中の光をぼかす | `Surface::material`、`OpticalMaterial::glass` と `ice`、法線マップ | 素材の厚さ、色、屈折の方向、背景に描くもの |
| 雲の隙間を光が通る、舞い上がる蛍が光跡を残す | `Atmosphere`、`GpuEmitter`、`ToneMap::Cinema` | 時間帯の推移、注目させる場所、色味 |
| 洞窟に入ると足音が響く | `MotionCursor`、`Audio::room`、`obstruction` | 接地イベント、床材ごとの音、部屋の境界 |
| 移動床に乗り、坂に合わせて膝を曲げる | `PlatformController`、`Skeleton::solveIK`、`BlendTree` | 足の目標位置、歩行速度、次の動作への移行条件 |
| 言語別の会話を保存し、破損時に復旧する | `Localization`、`Font::fallback`、`SaveSlots`、`AutoSave` | 会話 ID、進行フラグ、翻訳、保存のタイミング |
| 月が映る湖を歩く | [水面反射](GPU.md#複数の水面)、波、屈折、光のにじみ | 水面の高さ、映す背景、手前に描く人物、波が起きる条件 |
| 雨上がりの道に街灯が映る | [天候と地表](#雨上がりの道を作る例)、水たまりのマスク、複数水面 | 雨の強さ、地面の高低、反射が見える水量 |
| 松明を持って洞窟を進む | [発光材質と影](GPU.md#発光法線遮光)、点光源、間接光、霧 | 光の色と範囲、遮光する壁、暗闇での視認ルール |
| 雪の森に足跡が残る | 降雪、積雪、融解、靴底の形、[風で揺れる草](Modules.md#風雨雪植生生き物) | 気温、接地のタイミング、跡が消える速さ |
| 地面を掘ると通路が開く | [画素単位の地形編集](#地面を掘って通路を作る)、衝突形状の再構築、影の更新 | 掘れる素材、必要な道具、変更の保存方法 |
| 鳥が群れて餌場へ向かう | [群れの移動](#群れと生態系を組み立てる)、近傍探索、行動ツリー、経路探索 | 餌場の選択、空腹、捕食、繁殖、個体数の変化 |
| 遠くまで探索できる世界 | [手続き生成](Modules.md#シードから地形を作る)、周辺チャンクの読み込み、[編集済みタイルの保存](Runtime.md#マップと大きな世界) | 地形と生物の分布、離れた場所の時間経過、永続化する状態 |
| かばんの中身を入れ替える | [伸縮グリッド、9スライス、ドラッグ、確認画面](UI.md)、方向キーでの移動 | 所持数、並べ替えの条件、ドロップ後の変更と保存 |
| ドット絵に読みやすい会話を重ねる | [高解像度 UI](Runtime.md#入力ui文字)、ルビ、文字送り、選択ボタン | 台詞、分岐条件、既読管理、翻訳データ |

### 雨上がりの道を作る例

雨粒を描くには標準の `Weather` が使えます。雨が止んだ後にも水たまりを残すには、`Pixelux::Nature` の `GroundCover` で地面の水量を更新します。足元の水量は、歩行音や移動速度を変える判定にも使えます。

<details>
<summary>320×180 の画面で下の36ドットを道にする C++ の例</summary>

```cpp
#include <pixelux/nature.hpp>

struct RainStreet {
    px::Weather weather;
    px::GroundCover ground{{320, 36}};

    void setRain(bool raining) {
        weather.transition({.rain = raining ? 0.6f : 0.0f}, 2.0f);
    }
    void update(float dt, float temperature) {
        weather.update(dt);
        ground.advance(dt, weather.current(), temperature);
    }
    void reflect(px::Frame& f) const {
        px::WaterRegion road{};
        road.bounds = {0, 144, 320, 36};
        road.water.y = 144;
        road.mask = std::make_shared<px::Sprite>(ground.puddles(0.2f));
        f.reflectRegions({road});
    }
};
```

- **シーン開始時**に `ground.at(x, y).height` でくぼみを作り、軒下は `exposure` を下げます。すべて同じ高さと露出度なら、路面全体が均等に濡れます。
- **固定更新**で `update` に経過秒数と Astra が決めた気温を渡します。雨を降らせるときに一度 `setRain(true)`、止めるときに一度 `setRain(false)` を呼びます。地面の水は雨が止んでも少しずつ蒸発します。
- **描画**では街灯や建物を描いてから上の `reflect` を呼びます。水量が 0.2 を超えたセルだけに景色が映ります。人物や手前の草はその後に描き、雨粒は `weather.draw(f, time)` で重ねます。

踏んだ場所に波を起こす場合は、シーンに保持した `WaveField` の共有ポインタを `road.wave` に渡し、接地時に `disturb`、固定更新で `advance` を呼びます。

</details>

## 描画と演出

[描画の流れ](Rendering.md) の基本は、背景 → 水面反射 → 手前の絵 → 照明・光学効果・色調整 → 高解像度 UI です。背景と手前の絵には、描画順を指定する `Frame::layer` も使えます。以下の API の名前空間は `px`、`f` は描画時に受け取る `px::Frame&` です。

### 画面、ドット、スプライト

| 目的 | 主な API と使い分け |
|---|---|
| ドットを大きくする | [`Config::resolution` と `Context::setResolution`](../include/pixelux/pixelux.hpp) で内部解像度を下げます。ウィンドウ寸法は `Config::window`、整数倍表示は `integerScale`、最近傍表示は `pixelPerfect` で設定します |
| 背景や図形を描く | [`Canvas` と `Sprite`](../include/pixelux/canvas.hpp) で図形、グラデーション、PNG の読み書き、切り抜き、反転、拡縮、サブピクセル描画。カメラ座標の丸めには `snap` を使えます |
| 模様を切り抜く、輪郭を光らせる | [`Composite`、`Stencil`、`SpriteStyle`](../include/pixelux/composite.hpp) で合成、マスク、輪郭、リムライト、消失、UV アニメーション。再利用する絵は `RenderTexture` に描けます |
| 多数のキャラクターやタイルを描く | [`Frame::sprites`](../include/pixelux/pixelux.hpp) に絵を登録すると、GPU が画面外の絵を除き、タイル単位で合成します。[`SpriteBatch` と `drawSprites`](../include/pixelux/batch.hpp) でキャラクターの位置、親の変形、描画順、材質を反映できます |
| 文字だけ細かくする、別カメラを重ねる | `Frame::overlay` で後処理を受けない高解像度 UI を合成します。`Frame::view` は独立した照明・色調を持つサブ画面を1つ描けます。入れ子はできません |

内部解像度の既定値は **480×270**。各辺 1 ～ 4,096、合計 8,388,608 画素以下です。解像度を変えて同じ範囲を映し続けるには、カメラの倍率や光源の位置・半径も合わせて調整します。[ランタンの例](../examples/runtime.cpp) では 320×180 と 640×360 を切り替えています。

### 光、水、粒子

| 機能 | できること | 入口 |
|---|---|---|
| 直接光と材質 | 点・スポット・平行・矩形の光源、法線、自己発光、鏡面反射、高さ、光源ごとの対象制御、透過色付きの影 | [`Light`、`Surface`、`SurfaceMap`](../include/pixelux/effects.hpp)、[`Material2D`、`normalMap`](../include/pixelux/batch.hpp) |
| 距離場と間接光 | 空間の空いた部分を飛ばして影を追跡。周辺色を拾う簡易照明と、距離ごとに方向数を変える Radiance Cascades を選べます | [`Lighting::sdfShadows`、`showDistance`、`indirect`、`cascades`](GPU.md#距離場と-radiance-cascades) |
| 水面 | 背景の映り込み、波紋、屈折、集光模様、角度による反射強度の変化、池ごとに独立した波とマスク | `Frame::reflect`、`reflectRegions`、`Water`、`WaveField` |
| 空と天候 | 距離・高さによる霧、疑似体積光、光芒、雲の影、昼夜、雨、雪、塵、風 | `Atmosphere`、[`DayCycle`、`Weather`、`Wind`](../include/pixelux/vfx.hpp) |
| 粒子と軌跡 | CPU 粒子は個別衝突、外力、子粒子、破片化に対応。大量の粒子は GPU で更新。帯、残像、稲妻、衝撃波も描けます | [`ParticleSystem`、`Trail`、`Afterimages`](../include/pixelux/vfx.hpp)、`f.fx.particles` |

**ランタンの光を作る例**　ランタン本体の発光色と強さは `Surface::emission` と `Surface::radiance` で指定します。周囲を照らす光源を `f.light` で追加し、壁に `Surface::occlusion` を設定して光源の `Light::shadows` を有効にすると影ができます。Radiance Cascades を使う場合は `f.fx.lighting.cascades.strength` を正の値にします。画面外の発光体は追跡できず、細い壁では光が漏れる場合があります。

画面ごとの上限は光源96個、水面16面、波紋16個、GPU 粒子は既存の `fx.particles` と追加16系統で合計65,536個です。複数の水面は1回の `reflectRegions` にまとめます。

### エフェクトを番号で探す

[全154項目の機能名・API・見どころ](Effects.md) はギャラリーと同じ順番です。下の ★ 欄は優先指定された19項目の番号です。シーン管理や物理など、ギャラリーの番号が付いていない機能もあります。

| 番号 | カテゴリと代表例 | ★ |
|---|---|---|
| 001–011 | [基本レンダリング](Effects.md#基本レンダリング)　ピクセルパーフェクト、解像度の混合、レイヤー、マスク | 001、002 |
| 012–030 | [ライティング・シャドウ](Effects.md#ライティングシャドウ)　ドット単位の照明、動的な影、法線、遮蔽 | 012、013 |
| 031–044 | [空間・環境表現](Effects.md#空間環境表現)　体積光、霧、視差、昼夜、天候 | 031、032 |
| 045–061 | [水面・マテリアル表現](Effects.md#水面マテリアル表現)　反射、歪み、屈折、発光、ノイズ | 045、046 |
| 062–076 | [パーティクル・VFX](Effects.md#パーティクルvfx)　粒子、軌跡、破片、模様の投影 | — |
| 077–091 | [光学・レンズ](Effects.md#光学レンズ)　ブルーム、ハレーション、フレア、被写界深度 | 077、078 |
| 092–111 | [色彩・階調](Effects.md#色彩階調)　色調補正、LUT、減色、トーンマッピング | 092、093、094 |
| 112–125 | [ピクセルアート](Effects.md#ピクセルアート)　ディザリング、パレット変換と循環、ドット単位の光と影 | 112、113、114、115、116、117 |
| 126–139 | [レトロディスプレイ](Effects.md#レトロディスプレイ)　CRT、VHS、液晶、フィルム表現 | — |
| 140–154 | [歪み・特殊効果](Effects.md#歪み特殊効果)　グリッチ、残像、輪郭検出、万華鏡、暗視 | — |

独自の効果は [`RenderGraph`](../include/pixelux/graph.hpp) で組み立てます。元の HDR 画像を分岐して、明るい領域だけをぼかし、元の絵と合成する、といった処理ができます。1画面で有効な処理は最大16ノード。独自の計算シェーダーには [SPIR-V の入出力仕様](GPU.md#外部シェーダー) があります。最終出力は SDR の RGBA8 です。

## ゲームの仕組み

基本ターゲットは `Pixelux::Pixelux`、まとめて読み込むヘッダーは [`<pixelux/runtime.hpp>`](../include/pixelux/runtime.hpp) です。物理、音声、Lua は既定で有効で、それぞれ個別に外せます。

小さなゲームは [`Game` の `update` と `draw` を実装し、`run` で起動](../examples/starter.cpp) できます。複数のシーンや多数のキャラクターを扱う場合は、[`Director` でシーンを切り替え](Runtime.md#シーンと更新順)、各シーンの `World` で位置・見た目・動作などを個体ごとに組み合わせます。これが Pixelux の ECS（エンティティ・コンポーネント・システム）です。

| 用途 | 提供する機能 | 入口 |
|---|---|---|
| シーンとポーズ | シーンの積み重ね、入れ替え、下の画面を残したメニュー、非同期準備、シーン間で保持する世界 | [`Director`、`Scene`](../include/pixelux/scene.hpp) |
| オブジェクト管理 | 世代付き ID、親子座標、型ごとのコンポーネント、実行順の指定、遅延操作、即時・予約イベント | [`World`、`Transform`、`Systems`、`Events`](../include/pixelux/ecs.hpp) |
| キー設定と入力 | キーボード、マウス、ホイール、文字入力、最大4台のゲームパッド、軸の遊び、割り当ての JSON 保存 | [`ActionMap`、`Binding`](../include/pixelux/input.hpp) |
| 移動と衝突 | タイルと矩形の移動・接地判定。回転する剛体、円、凸多角形、センサー、接触イベント、関節、レイ判定には Box2D を使用 | [`moveAndSlide`](../include/pixelux/gameplay.hpp) ／ [`Physics2D`](../include/pixelux/physics.hpp) |
| キャラクターとカメラ | Aseprite JSON のタグ・コマ時間・切り抜き、アニメーション遷移、ボーンとポーズ補間、カメラ追従・揺れ | [`SpriteSheet`、`Animator`、`Skeleton`、`CameraRig`](../include/pixelux/animation.hpp) |
| 時間演出 | 遅延実行、イージング付きの補間、中断、C++20 のコルーチンによる待機 | [`Timeline`、`Routine`](../include/pixelux/timeline.hpp) |
| UI の配置と見た目 | アンカー、伸縮、グリッド、9スライス、スキン、発光、表示と非表示、画面遷移 | [`Grid`、`UISkin`、`UIMotion`、`ScreenTransition`](../include/pixelux/ui_design.hpp) |
| UI の操作 | 画像ボタン、チェック、スライダー、文字編集、スクロール、ツールチップ、方向移動、ドラッグ、ポップアップ、モーダル | [`UI`](../include/pixelux/ui.hpp) ・ [実装例](UI.md) |
| 文字と台詞 | TTF・OTF・TTC、折り返し、縁取り、ルビ、文字送り、部分着色、アイコン、文字単位の動き | [`Font`、`TextStyle`、`RichText`](../include/pixelux/ui_text.hpp) |
| マップ制作 | Tiled の直交 TMJ・外部 TSJ、LDtk の外部レベル・IntGrid・エンティティ、オートタイル、可視範囲の列挙 | [`TileWorld`、`TileGrid`](../include/pixelux/tiles.hpp) |
| 広い世界 | 負の座標、32×32 タイル単位の非同期読み込み、カメラ近傍の精度維持、変更したチャンクの保存と再訪時の復元 | [`ChunkStream`](../include/pixelux/tiles.hpp)、[`TileView`、`PersistentTiles`](../include/pixelux/stream.hpp) |
| 経路と行動 | 進入コスト付き A*、近くの個体の検索、条件・順序・待機を組み合わせる行動ツリー | [`astar`、`SpatialIndex`、`Behavior`](../include/pixelux/ai.hpp) |
| 素材の読み込み | ワーカー、型別のキャッシュ、非同期読込、変更検出、再読込が失敗した際の旧データ保持 | [`Jobs`、`Assets`、`Asset<T>`](../include/pixelux/assets.hpp) |
| セーブと再利用 | 登録したコンポーネントと親子構造を JSON 化。セーブの破損検出とバージョン移行 | [`Prefabs`、`SaveFile`](../include/pixelux/data.hpp) |
| BGM と効果音 | WAV・MP3・FLAC・Ogg Vorbis、短い音の事前読み込みと長い曲のストリーミング、音量グループ、距離減衰、パン、フェード | [`Audio`、`Sound`](../include/pixelux/audio.hpp) |
| Lua 5.4 | 入力の取得、位置操作、生成・削除、イベント送出。C++ 関数を登録してゲーム専用の操作を追加 | [`Script`、`ScriptEvent`](../include/pixelux/script.hpp) |

### 実装前に確認する点

- **更新と描画**　`update` の既定は 120 Hz です。`Config::timing.tickRate` を変更したら、`ActionTape` も同じ間隔で初期化してください。描画のたびに `Frame` の光源、材質、エフェクト設定などが初期化されます。時刻や波の状態はシーンに保持し、`draw` でそのフレームに必要な値を渡します。描画時の UI には `Context::frameInput` を使います。
- **素材の形式**　Aseprite は PNG と JSON を使い、アトラスへの回転格納を無効にします。Tiled は直交マップを JSON 形式の TMJ で書き出します。日本語 UI は使用フォントに必要な文字があるか `Font::supports` で確認できます。Windows では IME の未確定文字を入力欄に表示し、候補一覧は OS に任せます。
- **保存の対象**　`Prefabs` には保存したい型を登録します。素材や剛体は永続 ID と設定から復元します。`PersistentTiles` は変更したタイルを扱い、終了前の `checkpoint()` で常駐中の変更も書き出します。削った地形の画素、植物の成長、個体の状態は別途保存方法を決めます。
- **構成の違い**　`PIXELUX_WITH_PHYSICS`、`PIXELUX_WITH_AUDIO`、`PIXELUX_WITH_LUA` が対象機能のビルド設定です。Lua は信頼できるゲーム用スクリプトを想定しています。[導入方法と対応形式](Runtime.md) も参照してください。

## 自然環境

5つのモジュールは必要なものを選べます。ビルド設定は `PIXELUX_BUILD_MODULES=ON` が既定です。すべて使う場合は `Pixelux::Modules` をリンクし、[`<pixelux/modules.hpp>`](../include/pixelux/modules.hpp) を読み込みます。

| リンク先 | 扱える状態と操作 | 主な API |
|---|---|---|
| `Pixelux::Terrain` | PNG や単色から作った地形を画素単位で加筆・削除。任意の形のスタンプ、点・線での判定、衝突用の矩形生成 | [`Terrain`、`TerrainCollider`](../include/pixelux/terrain.hpp) |
| `Pixelux::Fluid` | 速度、染料、熱の流れを格子上で計算。障害物を回り込む煙や水流を描き、速度を画像に出力 | [`FluidGrid`、`flowMap`](../include/pixelux/fluid.hpp) |
| `Pixelux::Matter` | 固体・粉・液体・気体のセルを移動。密度差による入れ替わり、着火、延焼、消火、燃え残り | [`MatterGrid`、`Phase`](../include/pixelux/matter.hpp) |
| `Pixelux::Nature` | 局所風と突風、草のしなり、雨水・雪・足跡、入水時の波と航跡、群れの移動、季節の色補間 | [`WindField`、`Vegetation`、`GroundCover`、`WaterInteraction`、`Flock`、`cycleColor`](../include/pixelux/nature.hpp) |
| `Pixelux::Procedural` | シードから起伏や境界模様を生成。チャンクをまたいで木や岩の間隔を保ちながら配置 | [`Generator`、`scatter`、`tiles`](../include/pixelux/procedural.hpp) |

**水の表現の選び方**　景色を映す湖には `Frame::reflect`、足元から広がる波には `WaveField`、地面にたまる雨には `GroundCover` を使います。川の流れを調べるなら `FluidGrid`、砂と水が穴に落ちてたまる様子を扱うなら `MatterGrid` が向いています。別々の状態を持つため、地形を掘った場所を水が通れるようにする場合は、Astra 側で流体の障害物も更新します。

### 地面を掘って通路を作る

1. アクションが成立したら、掘る位置を地形内の座標に変換し、`Terrain::eraseCircle` で削ります。結果はすぐ `solid` や `ray` で調べられます。
2. Box2D を使う場合は、`Physics2D::step` の前に `TerrainCollider::sync` を呼びます。変更のあった **32×32 画素**の区画を再構築します。マップの **32×32 タイル**とは単位が異なります。
3. 毎フレーム `Terrain::draw` で地形を描き、同じ位置で `stampSurface` を呼びます。遮光材質を残った画素にだけ設定すると、穴を通って光が届きます。
4. 再訪時にも穴を残すなら、削った後の地形や変更履歴をセーブに含めます。具体的な呼び出し順は [地形と物理の例](Modules.md#地形を削って物理と影に反映する) にあります。

### 群れと生態系を組み立てる

例えば「空腹になると餌場へ移動する鳥」なら、Astra が空腹度と餌の残量を管理し、`Behavior` で採食か移動かを選びます。目的地へ向かう加速度を `Flock::advance` に渡すと、Pixelux が近くの仲間との距離を取り、進行方向を揃え、群れに寄る動きを加えます。障害物を避ける経路が必要なら `astar` で途中の目標を求めます。

捕食、繁殖、植物の成長、画面外の時間経過はゲームのルールです。例えば遠くの群れを個体数と最終更新時刻だけで記録し、近づいたときに個体へ展開する設計も選べます。[環境モジュールの使用例](Modules.md#風雨雪植生生き物) と [行動・経路探索のテスト](../tests/ai.cpp) が参考になります。

## 実装例と確認方法

| 確認したいこと | リポジトリ内の例 |
|---|---|
| 複数の粒子、独立したUI効果、描画順 | [四つの光](../examples/showcase_scene.hpp) ・ [画素検証](../tests/regions.cpp) ・ [描画順の検証](../tests/pipeline.cpp) |
| アイテムの移動・確認、名前の編集、画面切り替え | [旅のかばん](../examples/ui_sample.hpp) ・ [操作テスト](../tests/ui_sample.cpp) |
| 最小限のゲームループ、歩行とジャンプ | [足場とプレイヤー](../examples/starter.cpp) |
| 入力、シーン、発光する物体、壁の影、描画解像度 | [ランタン](../examples/runtime.cpp) ・ [間接光の検査](../tests/radiance.cpp) |
| 昼夜や天候が変わる湖の描き方 | [シーン全体](../examples/lake.cpp) ・ [反射面の設定](../examples/distance.cpp) ・ [画面例](LumenLake.png) |
| エフェクトの番号と実装 | [ギャラリーの定義](../examples/gallery/catalogue.inc) ・ [項目別の描画](../examples/gallery/exhibits.cpp) ・ [★19項目の動画](PixeluxGallery.mp4) |
| 環境を更新したときの結果 | [地形・流体・物質・生成](../tests/simulation.cpp) ・ [風・雪・群れ・波](../tests/nature.cpp) |
| 描画が重いときの調べ方 | [`Config::profile` と `FrameStats`](Performance.md#自作ゲーム内の計測) ・ [描画順と負荷](Rendering.md#フレームの流れ) |

### Windows で見比べる

CMake 3.24 以上、Ninja、C++20 コンパイラ、Vulkan が動く環境で、リポジトリのルートから実行します。初回は不足している依存ライブラリをダウンロードします。[ビルド手順](../README.md#ソースからビルド) も参照してください。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/game --parallel 8 --target PixeluxShowcase PixeluxGallery PixeluxRuntime PixeluxUI
./build/game/PixeluxShowcase.exe --mode 4 --split --capture build/astra-glass.png
./build/game/PixeluxGallery.exe --list --starred
./build/game/PixeluxGallery.exe --id 45 --clean --split --time 0.86 --capture build/astra-water.png
```

最後の行で **045 水面反射** の比較画像を `build/astra-water.png` に保存できます。`--id` を 13、94 に変え、保存先を別の名前にすれば、冒頭の影と減色も同じ条件で比較できます。

- **UI を操作する**　`./build/game/PixeluxUI.exe` で起動します。F2 で設定、M でかばんの開閉、1 ～ 3 で UI の解像度変更、0 で自動調整に戻ります。
- **効果を一つずつ見る**　`./build/game/PixeluxGallery.exe` で起動します。番号を入力して Enter、Space で効果の切り替え、C で左が無効・右が有効の比較、P で一時停止、F で ★ に絞り込みます。
- **照明とドットの密度を比べる**　`./build/game/PixeluxRuntime.exe` で起動します。WASD でランタンを動かし、F1 で距離場、F2 で間接光の有無、F3 で間接光だけの表示を切り替えます。1 と 2 で解像度が変わります。
