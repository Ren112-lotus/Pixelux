# Vulkan のスプライト・照明・後処理

[材質 ID と間接光の調整方法](Pixelux12.md) ・ [固定マップの再利用と実測値](Performance.md)

[開発ガイド](Runtime.md) ・ [全体の描画順](Rendering.md) ・ [実測値](Performance.md)

## フレーム全体の描画順

`FramePipeline::compile(frame)` が別視点の描画から画面への出力まで、そのフレームに必要な処理を選びます。たとえば粒子を送ると、粒子の更新と、発光をシーンへ加算する処理が計画に入ります。描画順はGPUがない環境からも[同じAPIで確認](Pixelux15.md#描画順を調べる)できます。

- [Vulkanのコマンド記録](../src/renderer.cpp) は描画計画の順に進みます。実行後の `FrameStats::stageDispatches` で処理ごとの呼び出し回数を調べられます。
- 各視点は粒子、色履歴、GPUバッファ、照明の再利用状態を個別に持ちます。`Frame::view` で追加した画面の最終画像を親のUI合成処理が参照します。
- [複数の粒子とUI](Pixelux15.md#粒子の継続とリセット) の使い方と [後処理グラフ](#後処理グラフ) を組み合わせられます。前景のUIは色調補正と後処理が終わった後に合成します。

## GPU でまとめて描く

`Frame::sprites` にスプライトを登録すると、Vulkan の計算シェーダーが画面外のインスタンスを除き、可視範囲をタイルに分配します。`vkCmdDispatchIndirect` で絵のあるタイルだけを処理します。タイル内は登録順のビット列を使うため、半透明な絵の前後関係を維持できます。拡大・回転・反転・親の変形に対応します。

以下の C++ 例は `<pixelux/runtime.hpp>` を読み込んで使えます。

```cpp
void drawTiles(px::Frame& f, const std::shared_ptr<const px::Sprite>& image) {
    auto texture = f.sprites.texture(image);
    for (int x = 0; x < 100; ++x) {
        px::Transform transform{{float(x * 12), 80}, .05f * x};
        f.sprites.draw(texture, transform.matrix());
    }
}
```

- `texture` の整数ハンドルはそのフレームのバッチ内で有効です。画像・材質への共有ポインタはフレームを跨いで保持します。同じ組み合わせを同じ順で登録するとアトラスの再転送を省けます。画像・材質そのものを差し替えるときは新しい不変オブジェクトを渡します。
- `draw` の矩形は元画像の切り取り範囲です。座標変換は切り取った領域の左上を基準にします。`SpriteRenderer::pivot` は基準点を動かします。`drawSprites` は ECS 上の可視スプライトを `layer` 昇順に並べ、同じ層では現在のコンポーネント走査順を維持します。
- 同じ水面側では、CPU キャンバスと CPU レイヤーを合成した上に GPU スプライトが載ります。水面の前と後では独立に合成されます。`Normal`、`Add`、`Subtract`、`Multiply`、`Screen`、`Overlay`、`Difference`、`Replace` の8種類に対応します。
- 1バッチの上限は 1,048,576 インスタンスです。大量に同じ画素へ重ねると、その画素を描く計算量も増えます。タイルは16ドット角から始まり、ビット列の容量が64 MiB に収まるまで大きくなります。実用上の規模は端末のバッファ制限や他の描画処理にも左右されます。

## 発光、法線、遮光

`Material2D` を使うとスプライトに合わせて材質画像が動きます。下の例では元画像の輝度から Sobel フィルタで法線を作り、スプライトを光らせます。発光する部分を限定するときは `emission` にアルファ付きの画像を設定します。

```cpp
void attachLamp(px::World& world, px::Entity id, std::shared_ptr<const px::Sprite> image) {
    auto mat = std::make_shared<px::Material2D>();
    mat->base.emission = px::rgb(0xff9933);
    mat->base.radiance = 3;
    mat->normals = std::make_shared<px::Sprite>(px::normalMap(*image));
    auto& renderer = world.add<px::SpriteRenderer>(id);
    renderer.image = image;
    renderer.material = mat;
}
```

描画時は `px::drawSprites(f.sprites, world)` を呼びます。材質画像はスプライト全体と同じ範囲に対応し、切り抜きや反転後も位置関係を保ちます。法線には逆転置行列を適用し、均一な拡大による傾きの変化を取り除きます。スプライトのアルファ、色のアルファ、マスクのアルファを掛け合わせて下の材質と合成します。

| チャンネル | 入力 |
|---|---|
| `normals` | R と G が法線の XY。おおむね128が正面 |
| `height`、`specular`、`depth` | それぞれ赤チャンネル。高さ、鏡面反射、奥行き |
| `emission` | RGB が発光色、アルファが倍率。`base.radiance` は最大16 |
| `mask` | アルファで材質の適用範囲を指定 |
| `base.occlusion` と `base.transmission` | 影を落とす強さと透過色。直射光の影で色付きのガラスに使えます |
| `base.lightMask` と `Light::mask` | 共通するビットのある光源だけを直接照明に使用 |

`f.surface()` で静止した地形の材質を描いた場合は、その上にスプライトの材質を合成します。材質を登録していないスプライトは既存の材質をそのまま利用します。CPU から材質を設定する `Material2D::stamp` は矩形内でマスクの透明部分を飛ばします。

## 距離場と Radiance Cascades

```cpp
void lighting(px::Frame& f) {
    px::Surface wall;
    wall.occlusion = 1;
    f.surface().fill({146,20,6,103}, wall);
    px::Surface fire;
    fire.emission = px::rgb(0xff9420);
    fire.radiance = 4;
    f.surface().fill({92,70,8,10}, fire);

    px::Light lamp{96,75,150,px::rgb(0xff974c),.8f};
    lamp.shadows = true;
    lamp.softness = 2;
    f.light(lamp);

    auto& lights = f.fx.lighting;
    lights.sdfShadows = true;
    lights.cascades.strength = .7f;
    lights.cascades.levels = 4;
    lights.cascades.spacing = 2;
}
```

`sdfShadows`、`showDistance`、または正の `cascades.strength` を指定したときだけ距離場を作ります。[distance.comp](../shaders/distance.comp) は遮光または発光する画素とそれ以外の画素を同時に Jump Flooding で探索し、最後に幅1の探索を繰り返します。外側が正、内側が負の近似符号付き距離です。`showDistance` で内側を赤、外側を水色に表示できます。

直射光は `Light::shadows` で光源ごとに影を有効にします。`sdfShadows=true` で何もない空間をまとめて進み、遮蔽物の近くで高さと透過色を評価します。`shadowSteps` は追跡の上限です。光源の少ない画面では距離場の計算を省いたほうが軽い場合があります。

[radiance.comp](../shaders/radiance.comp) は [Radiance Cascades の考え方](https://github.com/Yaazarai/GMShaders-Radiance-Cascades/blob/main/README.md) を使い、近距離は位置の密度、遠距離は方向の密度を上げます。各段でプローブの間隔は2倍、方向数と区間の長さは4倍になります。4本ずつ方向をまとめ、遠い段から順にサンプルを補間して合成します。既定の4段は距離 0 ～ 4、4 ～ 20、20 ～ 84、84 ～ 340 ドットを受け持ちます。

| 設定 | 目安 |
|---|---|
| `strength` | 0 で停止。まず 0.5 ～ 1 を試します |
| `levels` | 1 ～ 6 段。遠くまで光を集めるときに増やします |
| `spacing` | 1 ～ 32 ドット。既定は2。大きいほど計算量とメモリを抑えられます |
| `interval` | 最初の区間の長さ。既定は4ドット |
| `falloff` | 指数減衰の基準距離。既定は96ドット |
| `diffuse` | 発光しない遮蔽物から拾う色の強さ。0 ～ 1 |
| `sky` | 画面の外と追跡距離の先から入る RGB |
| `indirectOnly` | 間接光の成分だけを後段に渡します |

画面内の2D材質と直接照明を使う近似です。画面外の発光体は追跡できません。薄い壁、細い隙間、粗いプローブでの補間には光漏れが起こり得ます。まず `spacing` を小さくし、必要なら壁を厚くしてください。距離場と間接光の診断中にもレンズや色調整は適用されます。`lighting.indirect` は従来の近傍サンプル方式で、併用すると両方の効果が加算されます。

## 複数の水面

`reflectRegions` は画面ごとに1回呼び、1 ～ 16 個の `WaterRegion` をまとめて渡します。`bounds` は論理ピクセルの矩形、`water.y` は反射の基準線です。`y=0` の場合は矩形上端を使用します。基準線は 0 より大きく、画面の高さ未満にします。

```cpp
void pools(px::Frame& f, const std::shared_ptr<px::WaveField>& field,
           const std::shared_ptr<const px::Sprite>& shape) {
    px::WaterRegion left{{16,98,112,64}, {98,px::rgb(0x165780),.34f,1}, shape, field};
    px::WaterRegion right{{168,116,130,48}, {116,px::rgb(0x534871),.48f,.3f}};
    f.reflectRegions({left,right});
}
```

マスクのアルファを水面の矩形に合わせて拡大縮小します。領域が重なるときは指定した順に反射像を重ねます。反射元はすべて同じ背景です。`WaveField` を別々に渡すと、片方だけに波を起こせます。1面を画面下端まで広げるだけなら従来の `Frame::reflect` も使えます。水面の前に背景と水中の絵を描き、呼び出し後に岸辺や人物を描きます。

## 後処理グラフ

`RenderGraph` はレンズ・歪み・ソートの後、トーンマッピングの前に入ります。予約名 `scene` が元の HDR 画像です。次は明るい画素だけを縦横にぼかし、元の絵に加算する例です。

```cpp
std::shared_ptr<const px::RenderPlan> makeGlow() {
    using px::Post;
    px::RenderGraph g;
    g.add({"bright", Post::Threshold, "scene", "scene", {.8f}});
    g.add({"x", Post::Blur, "bright", "scene", {1,0,5}});
    g.add({"y", Post::Blur, "x", "scene", {0,1,5}});
    g.add({"result", Post::Add, "scene", "y", {.4f}});
    return g.compile("result");
}
```

シーンの準備時にコンパイルし、描画のたびに `f.graph = plan;` と設定します。出力から参照しない処理を取り除き、依存順を決定し、寿命が重ならない中間バッファを再利用します。循環、入力不足、重複名、17個以上の使用ノードは例外になります。メイン画面と `Frame::view` に別のプランを渡せます。

| 組み込み処理 | 入力とパラメータ |
|---|---|
| `Copy`、`Invert` | A、または 1 − A |
| `Tint` | A に先頭3成分の RGB を掛けます |
| `Add`、`Mix` | A に B × 係数を加算、または A から B に補間。先頭成分が係数 |
| `Multiply` | A と B を成分ごとに乗算 |
| `Threshold` | A の各成分から先頭の値を引き、負の値を0にします |
| `Blur` | 最初の2成分がサンプルの方向、3番目が半径 1 ～ 32 |

### 外部シェーダー

[実例 channel.comp](../shaders/channel.comp) と [共通定義 post.inc](../shaders/post.inc) を参照してください。SDK では `share/Pixelux/shaders` にあります。GLSL に変更を加えた場合は `glslangValidator -V channel.comp -o channel.comp.spv` でコンパイルします。

```cpp
std::shared_ptr<const px::RenderPlan> channels(const std::filesystem::path& spv) {
    px::RenderGraph g;
    g.add({"channels", px::Post::Custom, "scene", "scene", {1,1,1},
           px::ComputeShader::load(spv)});
    return g.compile("channels");
}
```

エントリーポイントは `main`、ワークグループは 8×8×1 です。set 0 の binding 0、1、2 は入力 A、入力 B、元の画面、3 は出力です。全バッファが左上原点、行優先の RGBA32F です。プッシュ定数は解像度、時間、処理番号、任意の float 12個で合計64バイトです。端数で画面外になるスレッドを `inBounds` で除外してください。

起動時に基本的な SPIR-V ヘッダー、エントリー、ワークグループとバインド番号を調べます。シェーダーの内容や添字の安全性は検証しません。信頼できるコードだけを使用してください。

[バッチの検査](../tests/batch.cpp) ・ [材質の検査](../tests/material.cpp) ・ [距離場、間接光と水面](../tests/radiance.cpp) ・ [グラフと外部シェーダー](../tests/graph.cpp)
