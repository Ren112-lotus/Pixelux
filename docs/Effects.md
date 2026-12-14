# Pixelux エフェクト一覧

全154項目のうち、★は優先指定の19項目です。ギャラリーで番号を入力して Enter を押すと、該当するシーンへ移動します。F で★だけを巡回できます。

[操作と実装ガイド](../README.md) ・ [★19項目の動画](PixeluxGallery.mp4) ・ [静止画を比較](../dist/Pixelux-Effects.html) ・ [画素比較の記録](comparison.csv)

番号のリンクから比較ページの該当箇所へ移動できます。比較画像は時刻 0.86 秒の出力です。ゲーム上での挙動はデモで確認してください。

## 優先項目

[001 Pixel Perfect Rendering](../dist/Pixelux-Effects.html#001) ・ [002 Dual Resolution Rendering](../dist/Pixelux-Effects.html#002) ・ [012 Pixel-aware Lighting](../dist/Pixelux-Effects.html#012) ・ [013 Dynamic 2D Shadow](../dist/Pixelux-Effects.html#013) ・ [031 Volumetric Lighting](../dist/Pixelux-Effects.html#031) ・ [032 Volumetric Fog](../dist/Pixelux-Effects.html#032) ・ [045 Water Reflection](../dist/Pixelux-Effects.html#045) ・ [046 Pixel Distortion](../dist/Pixelux-Effects.html#046) ・ [077 Bloom](../dist/Pixelux-Effects.html#077) ・ [078 Halation](../dist/Pixelux-Effects.html#078) ・ [092 Color Grading](../dist/Pixelux-Effects.html#092) ・ [093 LUT](../dist/Pixelux-Effects.html#093) ・ [094 Palette Quantization](../dist/Pixelux-Effects.html#094) ・ [112 Ordered Dithering](../dist/Pixelux-Effects.html#112) ・ [113 Blue Noise Dithering](../dist/Pixelux-Effects.html#113) ・ [114 Palette Mapping](../dist/Pixelux-Effects.html#114) ・ [115 Palette Cycling](../dist/Pixelux-Effects.html#115) ・ [116 Pixelated Bloom](../dist/Pixelux-Effects.html#116) ・ [117 Pixelated Shadow](../dist/Pixelux-Effects.html#117)


## 基本レンダリング

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [001](../dist/Pixelux-Effects.html#001) | ★ Pixel Perfect Rendering<br>ピクセルパーフェクト描画 | `Frame::filterBase` | 拡大した窓枠や星の輪郭に、中間色を挟まずドットを残します。 |
| [002](../dist/Pixelux-Effects.html#002) | ★ Dual Resolution Rendering<br>低解像度・高解像度の混合描画 | `Frame::overlay` | 背景を低解像度で描き、方位盤と蝶だけを細かなドットで重ねます。 |
| [003](../dist/Pixelux-Effects.html#003) | Integer Scaling<br>整数倍スケーリング | `px::viewport` | 384×216 の絵を整数倍に収め、列ごとのドット幅を揃えます。 |
| [004](../dist/Pixelux-Effects.html#004) | Pixel Snapping<br>ピクセル座標への補正 | `px::snap` | 蝶の位置を最寄りの整数座標に寄せ、羽の縁をくっきり保ちます。 |
| [005](../dist/Pixelux-Effects.html#005) | Subpixel Rendering<br>サブピクセル描画 | `Canvas::subpixel` | 蝶と光の粒を隣の画素に配分し、1ドット未満の移動を表します。 |
| [006](../dist/Pixelux-Effects.html#006) | HDR Rendering<br>高ダイナミックレンジ描画 | `Effects::hdr` | 強い照明の明るさを途中で切り捨てず、光の広がりに使います。 |
| [007](../dist/Pixelux-Effects.html#007) | Render Layer<br>描画レイヤー | `Frame::layer` | 蝶と円盤の描画順を変え、どちらが手前に重なるかを比べます。 |
| [008](../dist/Pixelux-Effects.html#008) | Render Texture<br>オフスクリーン描画 | `RenderTexture::snapshot` | 別の画面に描いた紋章を、縮小や反転を加えて周囲に並べます。 |
| [009](../dist/Pixelux-Effects.html#009) | Custom Blend Mode<br>カスタムブレンド | `Composite::custom` | 円と蝶の色を差の絶対値とスクリーンの組み合わせで合成します。 |
| [010](../dist/Pixelux-Effects.html#010) | Sprite Mask<br>スプライトマスク | `Composite::mask` | 蝶の透明度で模様を切り抜き、右に行くほど濃く映します。 |
| [011](../dist/Pixelux-Effects.html#011) | Stencil Mask<br>ステンシルマスク | `Stencil::stamp` | 蝶と縦線を別の値で記録し、蝶だけの範囲に模様を描きます。 |

## ライティング・シャドウ

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [012](../dist/Pixelux-Effects.html#012) | ★ Pixel-aware Lighting<br>ピクセル単位のライティング | `Frame::light` | 光源が通るたび、床のドットごとに明るさが変わります。 |
| [013](../dist/Pixelux-Effects.html#013) | ★ Dynamic 2D Shadow<br>動的な影 | `Light::shadows` | 動く光を柱が遮り、床を横切る影の長さと向きが変わります。 |
| [014](../dist/Pixelux-Effects.html#014) | Point Light<br>点光源 | `LightKind::Point` | 移動する灯りから離れるほど、床を照らす光が弱まります。 |
| [015](../dist/Pixelux-Effects.html#015) | Spot Light<br>スポットライト | `LightKind::Spot` | 光源の向きと開き角で、床を照らす範囲を扇形に絞ります。 |
| [016](../dist/Pixelux-Effects.html#016) | Directional Light<br>平行光源 | `LightKind::Directional` | 離れた柱にも同じ方向から光が当たり、平行な影が伸びます。 |
| [017](../dist/Pixelux-Effects.html#017) | Area Light<br>面光源 | `LightKind::Area` | 横長の発光面からの距離で、帯状の光の広がりを決めます。 |
| [018](../dist/Pixelux-Effects.html#018) | Ambient Light<br>環境光 | `Lighting::ambient` | 光源から遠い石畳や柱の暗部まで、環境光で明るくします。 |
| [019](../dist/Pixelux-Effects.html#019) | Normal Mapping<br>法線マッピング | `SurfaceImages::normals` | 宝石の面の向きに沿って、動く光の当たり方が変わります。 |
| [020](../dist/Pixelux-Effects.html#020) | Emission Mapping<br>自己発光 | `SurfaceImages::emission` | 宝石に描いた紋様が、外からの光が弱い場所でも輝きます。 |
| [021](../dist/Pixelux-Effects.html#021) | Specular Mapping<br>鏡面反射 | `SurfaceImages::specular` | 光の入射角と反射の強さに応じて、宝石の表面に艶が出ます。 |
| [022](../dist/Pixelux-Effects.html#022) | Height Mapping<br>高さ情報 | `SurfaceImages::height` | 宝石の中央を高くし、表面から光源までの角度を変えます。 |
| [023](../dist/Pixelux-Effects.html#023) | Soft Shadow<br>ソフトシャドウ | `Light::softness` | 光源の周囲からも影を計算し、柱から遠いほど境界をぼかします。 |
| [024](../dist/Pixelux-Effects.html#024) | Contact Shadow<br>接触影 | `Lighting::contact` | 柱の根元に短い影を落とし、石畳との接点を際立たせます。 |
| [025](../dist/Pixelux-Effects.html#025) | Colored Shadow<br>色付きの影 | `Surface::transmission` | 宝石を透過した光に色を付け、床に赤と青の影を落とします。 |
| [026](../dist/Pixelux-Effects.html#026) | Ambient Occlusion<br>環境遮蔽 | `Lighting::occlusion` | 周囲より低く光が届きにくい場所に、柔らかな陰を付けます。 |
| [027](../dist/Pixelux-Effects.html#027) | Global Illumination 2D<br>2D間接照明 | `Lighting::indirect` | 左右の発光帯の色が隣の石畳へ回り込む様子を近似します。 |
| [028](../dist/Pixelux-Effects.html#028) | Light Mask<br>光源の影響範囲制御 | `Surface::lightMask` | 左右の床を別のグループに分け、動く光を左側だけに当てます。 |
| [029](../dist/Pixelux-Effects.html#029) | Light Cookie<br>光源形状・模様の制御 | `Light::cookie` | 光源の前に模様を置き、床に回転する光の花を映します。 |
| [030](../dist/Pixelux-Effects.html#030) | Light Flickering<br>光源の明滅 | `Light::flicker` | 周期の違う明滅を重ね、灯りが不規則に揺らぐ様子を作ります。 |

## 空間・環境表現

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [031](../dist/Pixelux-Effects.html#031) | ★ Volumetric Lighting<br>疑似的な体積光 | `Atmosphere::volumeLight` | 霧の濃さと遮蔽物に応じて、琥珀色の光の通り道が浮かびます。 |
| [032](../dist/Pixelux-Effects.html#032) | ★ Volumetric Fog<br>疑似的な体積霧 | `Atmosphere::volumeFog` | 風に流される濃淡の異なる霧を重ね、山と家の間に奥行きを出します。 |
| [033](../dist/Pixelux-Effects.html#033) | God Rays<br>光芒 | `Atmosphere::rays` | 月明かりが雲の隙間を通り、放射状に伸びる筋を描きます。 |
| [034](../dist/Pixelux-Effects.html#034) | Distance Fog<br>距離による霧 | `Atmosphere::distanceFog` | 手前の桟橋よりも、遠い山や空を強く霞ませます。 |
| [035](../dist/Pixelux-Effects.html#035) | Height Fog<br>高さによる霧 | `Atmosphere::heightFog` | 画面の低いところに霧を溜め、水辺を淡い青で包みます。 |
| [036](../dist/Pixelux-Effects.html#036) | Atmospheric Scattering<br>疑似大気散乱 | `Atmosphere::scattering` | 月の周囲を暖色で、遠い空を青で照らします。 |
| [037](../dist/Pixelux-Effects.html#037) | Parallax Scrolling<br>視差スクロール | `Camera::project` | 手前の花と遠くの山が異なる速さで横に流れます。 |
| [038](../dist/Pixelux-Effects.html#038) | Depth Layering<br>疑似奥行き | `Surface::depth` | 空、湖、手前の風景に別々の奥行きを与え、霞の強さを変えます。 |
| [039](../dist/Pixelux-Effects.html#039) | Cloud Shadow<br>雲による影 | `Atmosphere::cloudShadow` | 動く雲の濃淡に合わせて、光と影が湖畔を横切ります。 |
| [040](../dist/Pixelux-Effects.html#040) | Dynamic Weather<br>動的な天候 | `Weather::transition` | 塵、雨、雪の量を徐々に変え、天気を移り変わらせます。 |
| [041](../dist/Pixelux-Effects.html#041) | Day/Night Cycle<br>昼夜サイクル | `DayCycle::sample` | 空と山、建物の色を15秒で一巡させます。 |
| [042](../dist/Pixelux-Effects.html#042) | Wind Simulation<br>風の表現 | `Wind::at` | 位置と時刻で変わる風が、草の穂と花びらを運びます。 |
| [043](../dist/Pixelux-Effects.html#043) | Vegetation Sway<br>草木の揺れ | `Wind::bend` | 根元は動かさず、茎の長さを保って風に合わせてしならせます。 |
| [044](../dist/Pixelux-Effects.html#044) | Rain / Snow / Dust<br>雨・雪・塵 | `Weather::draw` | 斜めに走る雨、舞う雪、ゆっくり漂う塵を重ねます。 |

## 水面・マテリアル表現

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [045](../dist/Pixelux-Effects.html#045) | ★ Water Reflection<br>水面反射 | `Frame::reflect` | 三重の塔と灯籠を水面に映し、波に合わせて輪郭を揺らします。 |
| [046](../dist/Pixelux-Effects.html#046) | ★ Pixel Distortion<br>ピクセル単位の歪み | `Water::distortion` | 反射像のサンプル位置をドット単位でずらします。 |
| [047](../dist/Pixelux-Effects.html#047) | Refraction<br>屈折 | `Water::refraction` | 水面の傾きで水中を見る方向が変わり、鯉の輪郭が曲がります。 |
| [048](../dist/Pixelux-Effects.html#048) | Ripple<br>水面の波紋 | `Frame::ripple` | 着水点から広がる輪が反射像を横切ります。 |
| [049](../dist/Pixelux-Effects.html#049) | Water Caustics<br>水中の集光模様 | `Water::caustics` | 水面を通った光が集まり、川底の石に網状の光が走ります。 |
| [050](../dist/Pixelux-Effects.html#050) | Wave Simulation<br>波の表現 | `WaveField::advance` | 格子上で波の高さと速度を更新し、波同士の干渉を描きます。 |
| [051](../dist/Pixelux-Effects.html#051) | Fresnel Effect<br>視線角度による反射変化 | `Water::fresnel` | 視線が水面と平行に近づくと、底の鯉より空の反射が強まります。 |
| [052](../dist/Pixelux-Effects.html#052) | Heat Haze<br>陽炎 | `Distortion::haze` | 水辺の空気がゆらぎ、桟橋や家の輪郭が横に歪みます。 |
| [053](../dist/Pixelux-Effects.html#053) | Dissolve<br>溶解・消失 | `SpriteStyle::dissolve` | 蝶が斑点状に消えながら、残った縁が橙色に輝きます。 |
| [054](../dist/Pixelux-Effects.html#054) | Hologram<br>ホログラム | `SpriteStyle::hologram` | 青緑の走査線と横ずれで、蝶を薄い投影像に変えます。 |
| [055](../dist/Pixelux-Effects.html#055) | Rim Light<br>輪郭光 | `SpriteStyle::rim` | 移動する光の方を向いた羽の縁だけが輝きます。 |
| [056](../dist/Pixelux-Effects.html#056) | Sprite Outline<br>輪郭線 | `SpriteStyle::outline` | 羽の外周に一定の太さの輪郭線を加えます。 |
| [057](../dist/Pixelux-Effects.html#057) | Inner Glow<br>内側発光 | `SpriteStyle::innerGlow` | 羽の輪郭から内側へ、青緑の光を広げます。 |
| [058](../dist/Pixelux-Effects.html#058) | Outer Glow<br>外側発光 | `SpriteStyle::outerGlow` | 蝶の外側の透明な領域に、柔らかな光を広げます。 |
| [059](../dist/Pixelux-Effects.html#059) | Procedural Noise<br>手続き型ノイズ | `px::noise` | 数式で作る濃淡を使い、羽の模様を時間とともに変えます。 |
| [060](../dist/Pixelux-Effects.html#060) | Flow Mapping<br>流体的なテクスチャ移動 | `SpriteStyle::flowMap` | 画素ごとの流れの向きに従って、羽の模様を渦状に動かします。 |
| [061](../dist/Pixelux-Effects.html#061) | UV Animation<br>UVアニメーション | `SpriteStyle::uvVelocity` | 絵を読む座標を時間とともに移動させ、端で繰り返します。 |

## パーティクル・VFX

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [062](../dist/Pixelux-Effects.html#062) | CPU Particle<br>CPUで粒子を個別にシミュレーション | `ParticleSystem::update` | CPUで火の粉を一つずつ動かし、寿命に応じて消します。 |
| [063](../dist/Pixelux-Effects.html#063) | GPU Particle<br>GPUで大量の粒子を並列に更新・描画 | `Effects::particles` | GPUで8,800個の粒子を並列に動かし、発光を重ねます。 |
| [064](../dist/Pixelux-Effects.html#064) | Pixel Particle<br>ピクセル単位の粒子 | `Particle::size` | 粒子の大きさを1ドットに揃え、細かな火の粉を描きます。 |
| [065](../dist/Pixelux-Effects.html#065) | Trail Rendering<br>軌跡描画 | `Trail::draw` | 二つの光が通った道を記録し、古い部分から細く消します。 |
| [066](../dist/Pixelux-Effects.html#066) | Ribbon Rendering<br>帯状描画 | `px::ribbon` | 幅と色を変えた複数の帯を、光の軌道に沿って編みます。 |
| [067](../dist/Pixelux-Effects.html#067) | Afterimage<br>残像 | `Afterimages::draw` | 過去の蝶の姿を時間の経過に合わせて薄く重ねます。 |
| [068](../dist/Pixelux-Effects.html#068) | Lightning<br>稲妻 | `px::lightning` | 二つの光を枝分かれする稲妻で結び、周囲も照らします。 |
| [069](../dist/Pixelux-Effects.html#069) | Shockwave<br>衝撃波 | `px::shockwave` | 発光する輪が広がり、輪に沿って背景が歪みます。 |
| [070](../dist/Pixelux-Effects.html#070) | Particle Collision<br>粒子衝突 | `ParticleSystem::collider` | 落下した粒子が青い足場に当たると跳ね返ります。 |
| [071](../dist/Pixelux-Effects.html#071) | Particle Lighting<br>粒子へのライティング | `ParticleSystem::lit` | 移動する暖色の光が、青灰色の粒子を横切ります。 |
| [072](../dist/Pixelux-Effects.html#072) | Particle Emission<br>粒子の自己発光 | `Particle::emission` | 粒子が自ら発光し、密集した場所ほど強く輝きます。 |
| [073](../dist/Pixelux-Effects.html#073) | Particle Sub Emitter<br>粒子からの追加発生 | `ParticleSystem::onDeath` | 親の粒子が消える位置で、新しい粒が花火のように弾けます。 |
| [074](../dist/Pixelux-Effects.html#074) | Vector Field<br>ベクトル場による粒子制御 | `ParticleSystem::field` | 場所によって異なる力が粒子の軌道を曲げます。 |
| [075](../dist/Pixelux-Effects.html#075) | Sprite Fragmentation<br>スプライトの破片化 | `ParticleSystem::fragment` | 羽の色を保った小さな破片が放射状に飛び散ります。 |
| [076](../dist/Pixelux-Effects.html#076) | Decal<br>地形などへの模様の投影 | `px::decal` | 石の表面だけに蝶の模様を重ね、目地には色を付けません。 |

## 光学・レンズ

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [077](../dist/Pixelux-Effects.html#077) | ★ Bloom<br>光のにじみ | `Effects::bloom` | 月や窓など明るい部分から、周囲へ柔らかな光をにじませます。 |
| [078](../dist/Pixelux-Effects.html#078) | ★ Halation<br>明部周辺のフィルム風光彩 | `Optics::halation` | 光の境界に、フィルムで生じる赤みを帯びた光彩を加えます。 |
| [079](../dist/Pixelux-Effects.html#079) | Lens Flare<br>レンズフレア | `Optics::flare` | 月と画面中央を結ぶ線上に、色の付いたレンズの反射像が並びます。 |
| [080](../dist/Pixelux-Effects.html#080) | Lens Dirt<br>レンズの汚れによる光の拡散 | `Optics::dirt` | レンズの小さな汚れが、強い光を受けた場所で浮かびます。 |
| [081](../dist/Pixelux-Effects.html#081) | Anamorphic Flare<br>横方向に伸びる光 | `Optics::anamorphic` | 窓や月の光が青みを帯びた横長の筋になります。 |
| [082](../dist/Pixelux-Effects.html#082) | Chromatic Aberration<br>色収差 | `Optics::aberration` | 画面の端に近いほど、輪郭の赤と青がずれます。 |
| [083](../dist/Pixelux-Effects.html#083) | Vignette<br>周辺減光 | `Effects::vignette` | 中央の明るさを保ちながら、周辺だけを暗くします。 |
| [084](../dist/Pixelux-Effects.html#084) | Lens Distortion<br>レンズ歪曲 | `Optics::lensDistortion` | 画面の中心からの距離に合わせて、風景を樽形に曲げます。 |
| [085](../dist/Pixelux-Effects.html#085) | Depth of Field<br>被写界深度 | `Optics::dof` | 家に焦点を合わせ、奥行きの異なる山や手前の花をぼかします。 |
| [086](../dist/Pixelux-Effects.html#086) | Bokeh<br>玉ボケ | `Optics::bokeh` | 焦点から外れた灯りを、輪郭の柔らかい光の玉にします。 |
| [087](../dist/Pixelux-Effects.html#087) | Motion Blur<br>モーションブラー | `Optics::motionBlur` | 移動を想定した向きに画素を引き伸ばし、速度感を出します。 |
| [088](../dist/Pixelux-Effects.html#088) | Radial Blur<br>放射状ブラー | `Optics::radialBlur` | 月を中心に景色を放射状にぼかし、奥行き方向の動きを作ります。 |
| [089](../dist/Pixelux-Effects.html#089) | Gaussian Blur<br>ガウシアンブラー | `Optics::gaussian` | 中心から離れるほど弱い重みで色を平均し、全体を柔らかくします。 |
| [090](../dist/Pixelux-Effects.html#090) | Directional Blur<br>方向性ブラー | `Optics::directionalBlur` | 画面のすべての点を同じ斜め方向にぼかします。 |
| [091](../dist/Pixelux-Effects.html#091) | Tilt Shift<br>ミニチュア風表現 | `Optics::tiltShift` | 桟橋付近にピントを残し、上下をぼかして模型のように見せます。 |

## 色彩・階調

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [092](../dist/Pixelux-Effects.html#092) | ★ Color Grading<br>総合的な色調補正 | `Effects::grade` | 陰影、彩度、色温度を組み合わせ、夜の色をまとめて整えます。 |
| [093](../dist/Pixelux-Effects.html#093) | ★ LUT<br>LUTによる色変換 | `ColorGrade::lut` | 3Dの色変換表を使い、青緑の影と琥珀色の光に変えます。 |
| [094](../dist/Pixelux-Effects.html#094) | ★ Palette Quantization<br>指定パレットへの減色 | `PaletteMode::Nearest` | 画素ごとに、指定した16色のうち最も近い色を選びます。 |
| [095](../dist/Pixelux-Effects.html#095) | Tone Mapping<br>HDRから出力階調への変換 | `ToneMap::ACES` | 明るすぎる部分をなだらかに圧縮し、出力できる階調に収めます。 |
| [096](../dist/Pixelux-Effects.html#096) | Exposure<br>露出調整 | `Effects::exposure` | 光の強さを一律に上げ、暗い石や樹木の細部を見せます。 |
| [097](../dist/Pixelux-Effects.html#097) | Auto Exposure<br>自動露出 | `ColorGrade::autoExposure` | 周囲の明るさが変わると、少し遅れて露出が追従します。 |
| [098](../dist/Pixelux-Effects.html#098) | White Balance<br>ホワイトバランス | `ColorGrade::whiteBalance` | 赤・緑・青の強さを別々に補正し、月の白さを変えます。 |
| [099](../dist/Pixelux-Effects.html#099) | Color Temperature<br>色温度 | `ColorGrade::temperature` | 冷たい夜の色を、暖かい橙色へ寄せます。 |
| [100](../dist/Pixelux-Effects.html#100) | Contrast<br>コントラスト | `ColorGrade::contrast` | 明るい部分と暗い部分の差を強めます。 |
| [101](../dist/Pixelux-Effects.html#101) | Saturation<br>彩度 | `ColorGrade::saturation` | 灰色からの色の差を大きくし、全体の色を鮮やかにします。 |
| [102](../dist/Pixelux-Effects.html#102) | Vibrance<br>自然な彩度補正 | `ColorGrade::vibrance` | すでに鮮やかな部分の変化を抑えつつ、くすんだ色を引き立てます。 |
| [103](../dist/Pixelux-Effects.html#103) | Hue Shift<br>色相変更 | `ColorGrade::hue` | 色相を回転させ、空や花の色を一斉に変えます。 |
| [104](../dist/Pixelux-Effects.html#104) | Color Curves<br>トーンカーブ | `ColorGrade::curves` | 赤・緑・青に別々の曲線を使い、暗部から明部への変化を整えます。 |
| [105](../dist/Pixelux-Effects.html#105) | Lift / Gamma / Gain<br>暗部・中間部・明部補正 | `ColorGrade::lift / gamma / gain` | 暗部、中間調、明部に効く補正を別々にかけます。 |
| [106](../dist/Pixelux-Effects.html#106) | Split Toning<br>明部・暗部の個別着色 | `ColorGrade::shadows / highlights` | 影には青緑、光には暖色を加えます。 |
| [107](../dist/Pixelux-Effects.html#107) | Posterization<br>階調の段階化 | `ColorGrade::posterize` | 各色を5段階にまとめ、空のグラデーションを帯状にします。 |
| [108](../dist/Pixelux-Effects.html#108) | Gradient Mapping<br>輝度に応じた色変換 | `ColorGrade::gradient` | 元の明るさに合わせ、紫から黄へ続くグラデーションを割り当てます。 |
| [109](../dist/Pixelux-Effects.html#109) | Monochrome<br>モノクロ化 | `ColorGrade::monochrome` | 色を取り除き、画素ごとの明るさだけで風景を描きます。 |
| [110](../dist/Pixelux-Effects.html#110) | Sepia<br>セピア調 | `ColorGrade::sepia` | 赤みと黄みを残し、古い写真のような色調にします。 |
| [111](../dist/Pixelux-Effects.html#111) | Color Inversion<br>色反転 | `ColorGrade::invert` | 赤・緑・青の明暗を反転し、ネガのような色にします。 |

## ピクセルアート

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [112](../dist/Pixelux-Effects.html#112) | ★ Ordered Dithering<br>規則的なディザリング | `Dither::Ordered` | 8×8の規則的な模様で、色数を増やさず中間色を表します。 |
| [113](../dist/Pixelux-Effects.html#113) | ★ Blue Noise Dithering<br>ブルーノイズによるディザリング | `Dither::BlueNoise` | 偏りの少ない細かな点で色を混ぜ、規則的な縞を抑えます。 |
| [114](../dist/Pixelux-Effects.html#114) | ★ Palette Mapping<br>パレットへの色割り当て | `PaletteMode::Luminance` | 画素の明るさを8段階に分け、深い青緑から淡い黄へ置き換えます。 |
| [115](../dist/Pixelux-Effects.html#115) | ★ Palette Cycling<br>パレットの循環アニメーション | `Palette::cycleHz` | パレットの一部の色だけを一定間隔で入れ替えます。 |
| [116](../dist/Pixelux-Effects.html#116) | ★ Pixelated Bloom<br>ドット感を維持したブルーム | `Optics::bloomPixel` | 光のにじみをドットのまとまりごとに計算し、角のある光彩を作ります。 |
| [117](../dist/Pixelux-Effects.html#117) | ★ Pixelated Shadow<br>ドット単位の影 | `Lighting::shadowPixel` | 柱が落とす影を粗い格子で計算し、階段状の縁を強調します。 |
| [118](../dist/Pixelux-Effects.html#118) | Pixelation<br>ピクセル化 | `Pixels::block` | 6×6ドットのまとまりを一つの色で表示します。 |
| [119](../dist/Pixelux-Effects.html#119) | Adaptive Pixelation<br>領域ごとのピクセルサイズ変更 | `Pixels::adaptive` | 遠景ほど大きなドットにし、手前の屋根には細部を残します。 |
| [120](../dist/Pixelux-Effects.html#120) | Pixel Sorting<br>ピクセルの並べ替え | `Pixels::sorting` | 横一列の明るい区間で画素を並べ替え、色を引き伸ばします。 |
| [121](../dist/Pixelux-Effects.html#121) | Color Bit Depth<br>色ビット深度の制限 | `Palette::bits` | 赤・緑・青を各2ビットに制限し、最大64色で描きます。 |
| [122](../dist/Pixelux-Effects.html#122) | Resolution Reduction<br>解像度の低下 | `Pixels::resolution` | 縦横の解像度を36%相当に落とし、粗いドットで描き直します。 |
| [123](../dist/Pixelux-Effects.html#123) | Pixel Outline<br>ピクセル単位の輪郭抽出 | `Pixels::outline` | 明暗の急な変化を拾い、屋根や雲の縁に暗い線を引きます。 |
| [124](../dist/Pixelux-Effects.html#124) | Pixel Displacement<br>ピクセル単位の変位 | `Pixels::displacement` | 小さな画素の塊ごとに、絵を読む位置をランダムにずらします。 |
| [125](../dist/Pixelux-Effects.html#125) | Pixelate Transition<br>ピクセル化による画面遷移 | `Pixels::transition` | 絵が最も粗くなった瞬間に、夜の湖と夕暮れの風景を入れ替えます。 |

## レトロディスプレイ

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [126](../dist/Pixelux-Effects.html#126) | CRT<br>ブラウン管風描画 | `Display::crt` | 湾曲、走査線、蛍光体の配列を組み合わせてブラウン管風にします。 |
| [127](../dist/Pixelux-Effects.html#127) | Scanline<br>走査線 | `Display::scanlines` | 1行おきに明るさを落とし、横方向の走査線を浮かべます。 |
| [128](../dist/Pixelux-Effects.html#128) | Phosphor Mask<br>蛍光体の配列再現 | `Display::phosphorMask` | 赤・緑・青の小さな発光点をずらして並べます。 |
| [129](../dist/Pixelux-Effects.html#129) | Phosphor Persistence<br>蛍光体の残光 | `Display::persistence` | 動いた光の明るさが、色ごとに異なる速さで減衰します。 |
| [130](../dist/Pixelux-Effects.html#130) | Screen Curvature<br>画面の湾曲 | `Display::curvature` | 表示面を丸く膨らませ、角を内側に曲げます。 |
| [131](../dist/Pixelux-Effects.html#131) | VHS<br>VHS風映像 | `Display::vhs` | 色にじみと走査位置の揺れで、アナログテープの乱れを表します。 |
| [132](../dist/Pixelux-Effects.html#132) | NTSC Artifact<br>アナログ映像信号の色にじみ | `Display::ntsc` | 明るさの輪郭を残したまま、横方向に色信号をにじませます。 |
| [133](../dist/Pixelux-Effects.html#133) | Analog Noise<br>アナログノイズ | `Display::noise` | 映像信号に不規則な明るさの揺れを重ねます。 |
| [134](../dist/Pixelux-Effects.html#134) | Signal Interference<br>信号干渉 | `Display::interference` | 画面を横切る帯に合わせて、明るさと表示位置を揺らします。 |
| [135](../dist/Pixelux-Effects.html#135) | LCD Grid<br>液晶画素の格子 | `Display::lcdGrid` | 小さな格子を重ね、液晶画素の境界を見せます。 |
| [136](../dist/Pixelux-Effects.html#136) | LCD Ghosting<br>液晶の残像 | `Display::ghosting` | 新しい色への切り替わりを遅らせ、動く光の後に残像を残します。 |
| [137](../dist/Pixelux-Effects.html#137) | Film Grain<br>フィルム粒子 | `Display::grain` | 映像の明るさに応じて変わる細かな粒状感を重ねます。 |
| [138](../dist/Pixelux-Effects.html#138) | Film Scratch<br>フィルムの傷 | `Display::scratch` | 縦に走る細い傷と、短く点滅する小さな斑点を重ねます。 |
| [139](../dist/Pixelux-Effects.html#139) | Film Flicker<br>フィルムの明滅 | `Display::flicker` | フレームごとの明るさを揺らし、映写時のちらつきを再現します。 |

## 歪み・特殊効果

| 番号 | 項目 | C++ API | 見どころ |
|---|---|---|---|
| [140](../dist/Pixelux-Effects.html#140) | Screen Distortion<br>画面全体の歪み | `Distortion::distortion` | 画面全体を縦横に波打たせ、湖と家の形を歪ませます。 |
| [141](../dist/Pixelux-Effects.html#141) | Shockwave Distortion<br>衝撃波による歪み | `Distortion::shockwave` | 中心から広がる輪の前後で背景を押し引きします。 |
| [142](../dist/Pixelux-Effects.html#142) | Glitch<br>グリッチノイズ | `Distortion::glitch` | 横帯ごとに画面をずらし、一部の色信号を分離します。 |
| [143](../dist/Pixelux-Effects.html#143) | RGB Split<br>RGBチャンネル分離 | `Distortion::split` | 画面全体で赤と青を左右にずらし、色の分かれた輪郭を作ります。 |
| [144](../dist/Pixelux-Effects.html#144) | Datamoshing<br>フレーム間圧縮破損風表現 | `Distortion::datamosh` | 前の映像の一部をブロック単位でずらし、映像の崩れを模します。 |
| [145](../dist/Pixelux-Effects.html#145) | Temporal Feedback<br>過去フレームの合成 | `Distortion::feedback` | 過去の映像をずらして重ね、動く光の軌道を長く残します。 |
| [146](../dist/Pixelux-Effects.html#146) | Screen Ripple<br>画面の波紋 | `Distortion::ripple` | 中心を囲む複数の波が、時間とともに画面を横切ります。 |
| [147](../dist/Pixelux-Effects.html#147) | Edge Detection<br>エッジ検出 | `Distortion::edge` | 隣り合う画素の明るさを比べ、輪郭を線として取り出します。 |
| [148](../dist/Pixelux-Effects.html#148) | Sharpen<br>鮮鋭化 | `Distortion::sharpen` | 隣の画素との色の差を強調し、細部をくっきりさせます。 |
| [149](../dist/Pixelux-Effects.html#149) | Emboss<br>エンボス加工 | `Distortion::emboss` | 斜め方向の明暗差から、浮き彫りのような陰影を作ります。 |
| [150](../dist/Pixelux-Effects.html#150) | Halftone<br>網点表現 | `Distortion::halftone` | 明るさを点の大きさに置き換え、印刷物の網点を表現します。 |
| [151](../dist/Pixelux-Effects.html#151) | ASCII<br>文字による映像表現 | `Distortion::ascii` | 小さな領域の明るさを、密度の違う文字の形に変えます。 |
| [152](../dist/Pixelux-Effects.html#152) | Kaleidoscope<br>万華鏡表現 | `Distortion::kaleidoscope` | 扇形に区切った風景を、鏡合わせで放射状に繰り返します。 |
| [153](../dist/Pixelux-Effects.html#153) | Thermal Vision<br>サーモグラフィー風表現 | `Distortion::thermal` | 元の明るさを青から赤へ変換し、熱分布のように見せます。 |
| [154](../dist/Pixelux-Effects.html#154) | Night Vision<br>暗視風表現 | `Distortion::nightVision` | 暗部を持ち上げて緑の濃淡に変換し、わずかなノイズを加えます。 |

この一覧は [catalogue.inc](../examples/gallery/catalogue.inc) から [catalogue.ps1](../tools/catalogue.ps1) で生成しています。
