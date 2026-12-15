# 自然環境を組み合わせる

[開発ガイド](Runtime.md) ・ [水面と光](GPU.md) ・ [シミュレーションの検査](../tests/simulation.cpp) ・ [環境の検査](../tests/nature.cpp)

13.0 以降は各環境ライブラリの依存先を個別に分けています。ウィンドウを開くゲームでは基本の `Pixelux::Pixelux` に必要なモジュールを追加します。単体の検査ツールでは使うモジュールだけをリンクできます。全機能を使う場合は `Pixelux::Modules` と `#include <pixelux/modules.hpp>` でまとめられます。

| ターゲット | ヘッダー | 担当する処理 |
|---|---|---|
| `Pixelux::Terrain` | `pixelux/terrain.hpp` | 地形の追加・削除、衝突形状と影の更新 |
| `Pixelux::Fluid` | `pixelux/fluid.hpp` | 流速、障害物、染料、熱の移流 |
| `Pixelux::Matter` | `pixelux/matter.hpp` | 粉、液体、気体の移動、密度差、燃焼と消火 |
| `Pixelux::Nature` | `pixelux/nature.hpp` | 風、草、積雪、足跡、水面への接触、群れ |
| `Pixelux::Procedural` | `pixelux/procedural.hpp` | ノイズ、散布、チャンクの手続き生成 |

```cmake
target_link_libraries(MyGame PRIVATE Pixelux::Pixelux Pixelux::Terrain Pixelux::Nature)
```

どのモジュールもゲームが呼び出した時点で進みます。エンジンは「地面を削る」「水が移る」「仲間から離れ過ぎない」といった処理を提供します。「何を壊せるか」「いつ実がなるか」「どの動物が何を食べるか」はゲーム側で決めます。例えば木を倒した場合は、ゲーム側で枝を落とし、地形の該当部分を消し、必要なら衝突形状を更新する順に進めます。

## 地形を削って物理と影に反映する

`Terrain` はアルファが0の画素を空気として扱います。任意の PNG、またはサイズと初期色で生成できます。`paint`、`paintCircle`、`eraseCircle`、`stamp` で形を変え、`solid` と `ray` ですぐに結果を調べられます。

```cpp
struct Bank {
    px::Physics2D physics;
    px::Terrain ground{{320,62}, px::rgb(0x354758)};
    px::TerrainCollider collider{physics};
    void dig(px::Vec2 point) {
        ground.eraseCircle(point, 8);
    }
    void update(float dt) {
        collider.sync(ground, {0,118});
        physics.step(dt);
    }
    void draw(px::Frame& f) {
        ground.draw(f.canvas, {0,118});
        px::Surface rock;
        rock.occlusion = 1;
        ground.stampSurface(f.surface(), {0,118}, rock);
    }
};
```

`dig` の位置は地形内のローカル座標です。`sync` は変更のあった 32×32 画素のブロックだけを再構築し、連続した範囲を長方形の静止物体として Box2D に渡します。判定の粒度はピクセル単位です。`TerrainCollider` より後まで `Physics2D` を保持します。物理連携を外した構成では `rebuildCollision` と `rectangles` で矩形群を使えます。`stampSurface` はそのフレームに残っている画素へ遮光材質を書きます。

## 水流や煙を計算する

`FluidGrid` はセル境界に流速、中心に染料と温度を保持する2次元の MAC 格子です。`project` の圧力反復で速度場の発散を抑えます。`advance` は移流、減衰、浮力、圧力投影を処理します。速度の単位はセル毎秒です。

```cpp
struct Smoke {
    px::FluidGrid field{{80,45}};
    Smoke() {
        field.settings.buoyancy = 4;
        for (int x=26; x<50; ++x) field.solid(x,22,true);
    }
    void update(float dt) {
        field.inject({36,37}, 2, {0,-12}, .08f, .5f);
        field.advance(dt);
    }
    void draw(px::Frame& f) {
        field.draw(f.canvas, {0,0,320,180}, px::rgb(0x9693cc), .65f);
    }
};
```

`velocity`、`density`、`temperature` は任意の位置をサンプルします。`flowMap(maxSpeed)` は速度を画像に変換します。`divergence` は圧力反復の効果を調べる指標です。既定は24反復、上限は512反復です。`advance` には短い固定刻みを渡し、1回の時間を0.5秒以下にします。大きすぎる速度で128回を超える内部ステップが必要になると例外になります。

## 砂、液体、火のセルを動かす

1セルに1種類の物質と燃焼時間を保持します。0は空、1 ～ 255 をゲームで定義します。粉と液体は下方、気体は上方へ進みます。移動は密度、移動確率、周辺の占有状態に従います。1回の `tick` 内で移動済みセルを二重に進めません。

```cpp
px::MatterGrid materials() {
    px::MatterGrid grid({128,72}, 37);
    grid.define(1, {.phase=px::Phase::Powder, .color=px::rgb(0xedbf6c), .density=2});
    grid.define(2, {.phase=px::Phase::Liquid, .color=px::rgb(0x389cf0), .extinguishes=true});
    grid.define(3, {.phase=px::Phase::Solid, .color=px::rgb(0x835341),
                    .flammability=.12f, .burnTicks=55, .residue=1});
    grid.set(42,10,1);
    grid.set(42,55,3);
    grid.ignite(42,55);
    return grid;
}
```

`flammability` は熱源が隣接するステップごとの着火確率です。`residue` には事前定義した種類を指定します。燃焼中に消火性の物質が隣接すると火が消えます。`draw(frame)` は燃えているセルの発光も設定します。描画回数による速度差を避けるには、ゲームの固定更新から一定間隔で `tick` を呼びます。

## 風、雨、雪、植生、生き物

```cpp
struct Meadow {
    px::WindField wind{{40,23},8};
    px::Vegetation grass;
    px::Weather weather;
    px::GroundCover soil{{320,32}};
    px::Flock birds;
    Meadow() {
        grass.blades.push_back({{90,148},12});
        weather.transition({.rain=.6f}, 4);
        birds.agents = {{{14,38},{24,1}}, {{21,45},{25,0}}};
    }
    void update(float dt) {
        weather.update(dt);
        wind.advance(dt);
        grass.advance(wind,dt);
        soil.advance(dt,weather.current(),8);
        birds.advance(dt, [](const px::Agent& a) {
            return (px::Vec2{160,55} - a.position) * .2f;
        });
    }
};
```

- `WindField` は障害物を置ける局所風と突風を持ち、`Vegetation` は風や接触による草のしなりと復元を計算します。`touch` は接触点と移動速度を受け取ります。
- `GroundCover` は地面の高さと露出度、雨による水分、積雪、融解、蒸発、低い方向への移動を扱います。`press` や靴底画像を用いる `stamp` で跡を付けます。`puddles` のアルファ画像を水面のマスクとして利用できます。
- `WaterInteraction::move` へ直前と現在の座標を渡すと、横切った水面に波を作り、水中の移動では航跡を作ります。固定更新で `advance` を呼び、描画時に `apply(frame)` で波とリングを渡します。独立した池には [領域ごとの波形](GPU.md#複数の水面) も使えます。
- `Flock` は近くの個体を空間ハッシュで探し、分離・整列・結合を計算します。引数の関数で目的地への加速度を加えられます。行動選択には `Behavior`、経路には `astar` が使えます。
- `cycleColor` に季節ごとの色と0 ～ 1の周期内位置を渡すと、最後の色と先頭を含めて補間します。日数、季節の長さ、成長や繁殖の条件はゲーム側に保持します。

## シードから地形を作る

`Generator` は格子勾配ノイズ、セルラーノイズ、複数オクターブの合成、尾根状の変換に対応します。`scatter` は領域外の近隣候補も評価して最小距離を保ちます。チャンクの生成順に依存しないため、ワーカーごとに同じシードを使えます。

```cpp
px::ChunkStream::Loader landscape(unsigned seed) {
    return [gen=px::Generator(seed)](px::ChunkKey k) {
        return gen.tiles(k, {.frequency=.015, .octaves=4}, [](int, int, float h) {
            int id = h < .44f ? 0 : h < .59f ? 1 : 2;
            return px::Tile{.index=id, .terrain=id+1};
        });
    };
}
```

`px::PersistentTiles tiles(jobs, "saves/shore/ground", landscape(17));` とすると、未保存のチャンクはシード17で生成し、編集済みの場所は保存ファイルから復元します。終了前に `tiles.checkpoint()` を呼びます。草、剛体、物質セルなどの状態を永続化する場合はゲーム側で対応する状態も保存してください。
