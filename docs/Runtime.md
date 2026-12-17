# Pixelux 1.2 開発ガイド

[1.0の機能と移行手順](Pixelux15.md) ・ [旧開発版8.0～12.0 の機能と移行手順](Pixelux12.md) ・ [Astra 向け機能ガイド](Astra.md)

[目次](../README.md) ・ [GPU 描画](GPU.md) ・ [環境モジュール](Modules.md) ・ [性能計測](Performance.md)

## ゲームを動かす

C++20 と CMake 3.24 以上を使います。画面表示には Vulkan 対応のデスクトップ環境が必要です。通常のビルドでは付属の SPIR-V を使います。非表示の GPU 描画テストでも Vulkan ドライバーを使います。シミュレーションや素材検査は [GPU を使わずに実行](Agent.md) できます。

### 同梱 SDK を使う

MinGW x64 版 SDK は w64devkit の GCC 15.2 用です。ZIP を展開し、`PixeluxSDK` フォルダーの親で以下を実行してください。出力先の `game` は任意の名前に変えられます。

```powershell
$sdk = (Resolve-Path ./PixeluxSDK).Path
cmake -S "$sdk/share/Pixelux/sample" -B game -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build game --parallel 4
./game/Lantern.exe
```

ランタンを動かす例のソースは `share/Pixelux/sample/runtime.cpp` です。独自のプロジェクトでは次の `CMakeLists.txt` と `main.cpp` を用意してください。

```cmake
cmake_minimum_required(VERSION 3.24)
project(MyGame LANGUAGES CXX)
find_package(Pixelux 1.2 CONFIG REQUIRED)
add_executable(MyGame main.cpp)
target_link_libraries(MyGame PRIVATE Pixelux::Pixelux)
```

### ソースから使う

`add_subdirectory(Pixelux)` で取り込む場合はプロジェクトで C と C++ の両方を有効にします。上の `find_package` の行を置き換えるだけで、リンクするターゲット名は共通です。別のコンパイラやビルド構成の SDK を作るときは Pixelux のルートで実行します。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_INSTALL=ON
cmake --build build/game --parallel 8
cmake --install build/game --prefix ./out/PixeluxSDK
```

完全版に同梱した `vendor` の依存アーカイブを CMake がハッシュで検証します。`vendor` が無いときは `build/deps`、続いてダウンロード先を確認します。再配布に使うライブラリの告知は SDK の `share/Pixelux/licenses` 内にあります。

| CMake オプション | 既定値 | 有効にすると使える機能 |
|---|---|---|
| `PIXELUX_WITH_VULKAN` | ON | Vulkan、GLFW、Runtime、画面表示。OFF で [CPUだけのビルド](Pixelux15.md#ウィンドウを開かずに使う) |
| `PIXELUX_WITH_AUDIO` | ON | `Audio` ・ `Sound` ・ miniaudio |
| `PIXELUX_WITH_PHYSICS` | ON | `Physics2D` ・ Box2D ・ `TerrainCollider` |
| `PIXELUX_WITH_LUA` | ON | `Script` ・ Lua 5.4 |
| `PIXELUX_BUILD_MODULES` | ON | 独立した環境ライブラリ5つ。必要なものだけリンク |
| `PIXELUX_BUILD_DEMO` | 単体ビルド時 ON | ギャラリー、湖、Starter、Runtime |
| `PIXELUX_BUILD_TOOLS` | 単体ビルド時 ON | Agent、Replay、Doctor、Bake。いずれも CPU で使用可能 |
| `PIXELUX_USE_PCH` | OFF | よく使うヘッダーをライブラリ内で事前コンパイル |
| `PIXELUX_COMPILER_CACHE` | 空 | `ccache` または `sccache` を指定してコンパイラ起動時に利用 |
| `PIXELUX_BUILD_BENCHMARK` | 単体ビルド時 ON | `PixeluxBench` |
| `PIXELUX_INSTALL` | 単体ビルド時 ON | CMake の SDK インストールと依存ライブラリの告知 |
| `BUILD_TESTING` | 単体ビルド時 ON | CTest のユニットテスト |
| `PIXELUX_TEST_VULKAN` | OFF | GPU の実画素検査と描画例の再生検査 |

`#include <pixelux/runtime.hpp>` でゲーム側の主な API をまとめて使えます。環境モジュールの一括ヘッダーは `<pixelux/modules.hpp>` です。ビルド時間を短縮したければファイルごとに個別のヘッダーを選べます。SDK では必要な機能を `find_package(Pixelux 1.1 CONFIG REQUIRED COMPONENTS Audio Physics Lua Terrain)` のように指定することもできます。

## シーンと更新順

`Game` に `update` と `draw` を実装する最小構成に加え、複数のシーンを切り替える `Director` が使えます。次の `main.cpp` は左右キーで光点を動かす例です。

```cpp
#include <pixelux/runtime.hpp>

struct Room final : px::Scene {
    px::Entity player;
    px::ActionMap controls;
    void enter(px::Director&) override {
        player = world.create("hero", {{160,90}});
        controls.bind("walk", {
            px::Binding::key(px::Key::Left, -1),
            px::Binding::key(px::Key::Right),
            px::Binding::axis(px::PadAxis::LeftX)
        });
    }
    void update(px::Director&, px::Context& c, float dt) override {
        controls.update(c.input);
        auto& p = world.get<px::Transform>(player).position;
        p.x = std::clamp(p.x + controls["walk"].value * 90 * dt, 4.f, 316.f);
        if (c.input.pressed(px::Key::Escape)) c.quit = true;
    }
    void draw(px::Frame& f, const px::Context&) override {
        auto p = world.matrix(player).origin;
        f.canvas.clear(px::rgb(0x11152b));
        f.canvas.ellipse(int(p.x), int(p.y), 3, 3, px::rgb(0xffeba4));
        f.light({p.x,p.y,32,px::rgb(0xff9640),1});
    }
};
int main() {
    px::Director game;
    game.push(std::make_unique<Room>());
    px::Config cfg;
    cfg.resolution = {320,180};
    return px::run(game, cfg);
}
```

- 更新は `Config::timing.tickRate` で決めた固定刻みです。既定は120 Hzです。描画1回の間に更新が複数回実行される場合と、更新を挟まない場合があります。`Config::limitFrames` を正の値にすると、初回は1ステップ、その後は描画ごとに `1 / captureRate` 秒ずつ進めます。既定は 1/60 秒です。描画時に `Context::interpolation` で残りの割合、`frameDelta` で描画間隔を取得できます。
- `Director` は素材を公開し、キュー先頭の遷移を1件処理します。最上位の `Scene::update`、遅延操作、`Systems` の順で進めます。システムは phase の小さい順、同値なら登録順です。各処理の終了後に `World::flush`、全システムの後にイベント配信と再度の `flush` を行います。
- `push` は現在のシーンを停止し、`pop` は元のシーンを再開します。`replace` で差し替え、`transparent=true` で下のシーンも描画します。シーンを跨いで残すデータには `Director::persistent` を使えます。
- `load(factory)` はワーカーでシーンを構築します。`enter` はメインスレッドで呼ばれます。準備中は既存のシーンが動き、生成失敗時は `loadError()` にエラーが残ります。コールバック内での遷移要求は次の更新境界から処理されます。
- `Frame::begin` で各描画設定を毎回リセットします。時間を跨ぐ状態は `Scene` かコンポーネント側に保存します。

### ECS、親子関係、イベント

`World::create` は常に `Transform` を付けます。`Entity` は所有ワールドと世代を記録します。`alive(e)` で生存確認し、保存時にはゲームの永続 ID を使ってください。親を削除すると子も削除されます。`parent(e,p)` はローカル座標を保持し、`matrix(e)` は全祖先を合成します。右が +X、下が +Y、回転は時計回りのラジアンです。

```cpp
struct Speed { px::Vec2 value; };
void install(px::Scene& room) {
    auto e = room.world.create("mote");
    room.world.add<Speed>(e, Speed{{12,-6}});
    room.systems.add("drift", [](px::World& w, float dt) {
        w.each<px::Transform, Speed>([&](px::Entity id, auto& t, auto& s) {
            t.position = t.position + s.value * dt;
            if (t.position.y < -20)
                w.defer([id](px::World& current) { current.destroy(id); });
        });
    });
}
```

コンポーネントは移動構築と移動代入が `noexcept` の型にします。密な配列を使うので追加・削除により参照が変わります。`each` 中は値を編集でき、構造変更には `defer` を使えます。`world.events.on<T>(fn)` の戻り値を保持している間だけ購読が有効です。`send` は即時、`post` は次の `dispatch` で配信します。

## 入力、UI、文字

[UI ガイド](UI.md) ・ [旅のかばん](../examples/ui_sample.hpp) ・ [操作テスト](../tests/ui_controls.cpp)

- `ActionMap` はキーボード、マウス、ホイール、最大4台のゲームパッドのボタン・軸を統合します。複数のバインドを加算して −1 ～ 1 に制限し、`pressed`、`released`、`down`、`value` を返します。`save` と `load` で割り当てを JSON に保存・復元します。
- `Context::input` は固定更新、`Context::frameInput` は描画時の UI 用です。I、F11、F12 の組み込み操作は `Config::shortcuts=false` で無効になります。
- `Font` は信頼できる TTF / OTF / TTC ファイルを読みます。`Font::system()` は日本語フォントを優先し、見つからない場合は他の候補を試します。`supports` で文字を確認してください。`TextStyle` の折り返し、縁取り、文字送り、`Font::ruby` に対応します。Windows の変換候補一覧は OS が表示します。複雑な文字組みには対応しません。
- `UI` は毎フレーム組み立てます。安定した重複しない非ゼロ ID を渡します。`button`、`slider`、`checkbox`、`field`、`scroll` を使えます。`scroll` の後は `popClip` が必要です。

```cpp
struct Hud {
    px::UI ui{px::Font::system()};
    float glow = .25f;
    void draw(px::Frame& f, const px::Context& c) {
        ui.begin(f.overlay({960,540}), c.frameInput);
        ui.label({12,12,160,24}, "Bloom");
        ui.slider(1, {12,40,160,20}, glow);
        ui.end();
        f.fx.bloom = glow;
    }
};
```


## 素材と保存

[静的検査とホットリロード](Diagnostics.md) では `PixeluxDoctor` と `HotReload` の診断形式、入力検証、最後の正常な素材を保持する方法を説明します。`Director` の自動再読み込みは入力の記録中、再生中、決定実行中は止まります。

`Director::assets` は指定したルートの相対パスを解決します。`assets.sprite("hero.png")`、`assets.text("dialogue.json")`、`assets.load<T>(file, decoder)` は非同期に読み込みます。キャッシュは型と正規化したパスの組で共有します。読み込み関数を変える場合は別の型かパスを使います。

- `Asset<T>::get()` は現在の `shared_ptr<const T>` を返します。初回の読み込み中は空です。`ready()`、`loading()`、`revision()`、`error()` で状態を取得します。`wait()` は完了を待ち、失敗を例外で通知します。
- `Director::hotReload=true` で約0.25秒おきに変更時刻とサイズを検査します。変更前のスナップショットを使いながら別スレッドで再読込し、成功時に交換します。`assets.collect()` で未使用のキャッシュを回収します。
- 単体で使う場合は `Jobs` を `Assets` や `ChunkStream` より長く保持します。`pump(true)` はメインスレッドで結果を反映してファイルも再確認します。ワーカーが同じプールの別タスクを待つと停止することがあるので、独立した仕事を `jobs.submit` に渡します。

`Prefabs` は登録した型を JSON と相互変換します。`capture` と `spawn` が部分木、`snapshot` と `restore` が全ルートを扱います。`Transform` と名前は標準で保存されます。物理ハンドル、外部素材、コールバックなどは識別子や設定を保存し、復元後に作り直します。

```cpp
struct Health { int hp; };
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Health, hp)

void saveRoom(px::World& world, const std::filesystem::path& file) {
    px::Prefabs schema;
    schema.component<Health>("health");
    px::SaveFile saves(2);
    saves.migrate(1, [](px::Json& value) { value["day"] = 1; });
    saves.save(file, {{"day", 4}, {"objects", schema.snapshot(world)}});
    auto data = saves.load(file);
    auto loaded = schema.restore(data.at("objects"));
}
```

`SaveFile` はバージョンと CRC32 を記録します。同じフォルダーの一時ファイルへ書き込み、完了後に既存ファイルと置き換えます。移行処理は古いバージョンから1段ずつ適用します。CRC32 は破損検出用で、暗号化や署名の機能はありません。JSON 読み込みの既定上限は 64 MiB です。

## アニメーション、カメラ、時間

| 用途 | 使用する API |
|---|---|
| Aseprite の JSON と PNG | `SpriteSheet::aseprite` は配列とハッシュ形式、タグ、所要時間、トリミング位置を読み込みます。アトラス内の回転格納は無効にしてください |
| ステート遷移 | `Animator::state`、`transition`、`play`、`update`。現在の `frame()` と更新中に通過した `markers()` を参照できます |
| ボーン | `Skeleton::add` で親から順に登録し、`sample` で `Motion` を補間します。`blend` でポーズを混ぜ、`matrices` または `draw` で適用します |
| カメラ | `CameraRig::follow` でデッドゾーン、追従、境界、`shake` を合成します。`worldPoint` は画面位置をワールドに戻します |
| 時間演出 | `Timeline::after`、`tween`、`start`、`cancel` を使い、固定更新から `update(dt)` を呼びます |

```cpp
px::Routine flash(float& glow) {
    glow = 1;
    co_yield px::Wait{.1f};
    glow = 0;
}
```

`timeline.start(flash(glow))` が参照する変数はコルーチンより長く保持します。`Wait{0}` は次の更新まで待ちます。

## マップと大きな世界

- `TileWorld::tiled` は直交 TMJ、外部 TSJ、グループ、通常レイヤー、無限マップのチャンク、オブジェクト、プロパティに対応します。タイル ID は数値配列、base64、base64 + zlib に対応します。反転は [Tiled のフラグ仕様](https://doc.mapeditor.org/en/stable/reference/global-tile-ids/) に従います。XML の TMX、画像レイヤー、gzip / zstd は対象外です。
- `TileWorld::ldtk` はプロジェクト内・外部レベル、タイル、IntGrid、エンティティとフィールドを読みます。元形式は [LDtk の JSON スキーマ](https://ldtk.io/files/JSON_SCHEMA.json) を参照してください。素材や当たり判定の割り当てにはゲーム側のルールを使います。
- `map.loadImages()` の後に `map.draw(canvas,camera)` を呼ぶか、`map.visit` から GPU に渡します。タイルのアニメーションやマップ上のオブジェクトの挙動はゲーム側で定義します。

```cpp
void drawMap(px::Frame& f, const px::TileWorld& map, px::Camera camera) {
    map.visit(f.canvas.size(), camera,
        [&](const px::TileAtlas& sheet, px::Rect source, px::Affine pose, px::Color tint) {
            f.sprites.draw(sheet.sprite, pose, source, tint);
        });
}
```

`TileGrid` は負のタイル座標にも対応する 32×32 セル単位のマップです。`autotile` に16または256個の候補を渡せます。`ChunkStream` はカメラ周辺を優先してワーカーで準備します。永続化したい場合は `PersistentTiles` が変更したチャンクだけを圧縮し、チェックサム付きの `.pxchunk` に保存します。

```cpp
void editMap(px::Jobs& jobs, const std::filesystem::path& folder) {
    px::PersistentTiles map(jobs, folder, [](px::ChunkKey key) {
        px::TileChunk result;
        if (key.y == 0) result.at(0,0) = {1};
        return result;
    });
    map.focus({-1,0}, 2);
    map.wait();
    map.set(-3, 5, {7,0,0,1});
    map.checkpoint();
}
```

`focus(k,2)` は中心から半径2の正方形、最大25チャンクを要求します。プレイ中は更新ごとに `pump` し、読み込み済みの範囲を描画します。`wait` はロード画面やテストで使えます。未読領域への編集は例外になります。保存中に戻った場合はメモリ内の最新版を使います。

`set` と `edit` で行った変更は追い出し時に書き込みキューに入ります。**ゲーム終了時やワールドの切替時に `checkpoint()` を呼んでください。** 常駐したままの変更も保存し、保留中の書き込みを待ちます。保存失敗時は例外が届きます。原因を取り除いた後に同じインスタンスで再試行できます。保存先はワールド、レイヤー、生成シードごとに分け、同じディレクトリへの同時書き込みを避けます。

`TileView` は整数のタイル原点とピクセル単位の小数オフセットを持ちます。`move` で原点を正規化し、`pick` と `project` で相互変換します。`visit` はカメラからの差分を使うため、遠い場所でも近隣のドットの精度を保てます。物体の座標も原点付近に保つには、一定距離ごとに `World::shiftOrigin(delta)` を呼びます。物理を使う場合は下記の `Physics2D::shiftOrigin` を1回だけ呼び、ゲーム固有の座標やカメラにも同じ移動を適用します。

## 物理と経路探索

`Physics2D` は Box2D 2.4.1 を使います。位置・長さはピクセル、速度はピクセル毎秒、角度はラジアンです。既定は 32 px/m、重力は下向き 320 px/s² です。

```cpp
void addBall(px::Scene& room, px::Physics2D& physics) {
    auto e = room.world.create("ball", {{100,12}});
    physics.attach(room.world, e, {}, px::Shape::circle(6));
    physics.create({px::BodyKind::Static,{160,168}}, px::Shape::box({320,16}));
    room.systems.add("physics", [&physics](px::World& w, float dt) {
        physics.step(w, dt, 2);
    });
}
```

`physics` は登録したシステムより長く保持します。1ワールドごとに1つの `Physics2D` を用い、剛体は親のないエンティティに取り付けます。形状は矩形、円、3 ～ 8 頂点の凸多角形です。`addShape` で複数の形状を組み合わせられます。

- 物理に結び付けたオブジェクトの移動には `velocity`、`impulse`、`force`、`teleport` を使用します。静止・キネマティックな剛体はステップ開始時に ECS の位置を読みます。動的な剛体の姿勢は計算後に `Transform` へ戻ります。
- `World::events` に `Contact` が届きます。`sensor`、`category`、`mask` で接触の種類を設定できます。`ray` と `query` は探索、`hinge` と `link` は接続、`debug` は判定の可視化に使います。
- 取り付けだけを解除するには `detach(world,e)` を呼びます。エンティティを削除した場合は次の `step(world,dt)` で物理側も破棄されます。単独生成した剛体は `destroy(id)` で破棄します。
- `physics.shiftOrigin(world, delta)` はルートの位置と物理ワールドの両方から差分を引き、接続を維持します。過去の座標を使う接触イベントは先に配信してください。

経路探索の `astar` には探索矩形と進入コスト関数を渡します。1以上が移動コスト、0 または無限大が通行不可です。斜め移動では両側が空いていることを確認します。探索上限の既定値は10万ノードです。`SpatialIndex` は近いエンティティを集め、`Behavior` の `selector`、`sequence`、`task` は行動の遷移を扱います。行動ツリーの実行状態はエージェントごとに持たせます。

## 音声

`Audio` の内部形式は 48 kHz、ステレオ、浮動小数点です。WAV、MP3、FLAC、Ogg Vorbis に対応します。短い音には `Sound::load` と `play`、長い曲には `stream` を使います。`stream` の既定は音楽バスでループ再生です。

```cpp
struct GameSound {
    px::Audio audio;
    std::shared_ptr<const px::Sound> chime =
        std::make_shared<px::Sound>(px::Sound::tone(659.25f,.15f));
    void start() { audio.open(); }
    px::Voice ring(px::Vec2 place) {
        return audio.play(chime, {.volume=.35f, .position=place, .range=240});
    }
};
```

`listener` と `locate` は位置による左右バランスと減衰、`gain` はボイス単位・バス単位の音量、`stop(voice,seconds)` はフェード停止に使えます。空きがなければ無効な `Voice` が返ります。再生を終えたデータとスレッドは `collect` で回収できます。

### 音声スレッドと命令キュー

デバイス再生中は音声スレッドが再生位置、フェード、フィルター、残響を管理します。ゲーム側で複数のスレッドから呼んだ操作は送信側で直列化し、固定長のリングバッファを通じて音声側に渡します。音声側はゲーム側のロックを取らず、届いた命令をブロックの先頭で順番に反映します。ゲームの更新が止まっても、再生中の音声やフェードは進みます。

- `playing()` は受け付けた再生・一時停止・即時停止と、音声側から通知された終了を反映します。`meter()` は直近の合成結果です。
- キュー容量は `max(4096, maxVoices * 2)` 件です。1ブロックで通常は最大1024件を処理し、境界にかかった `stems()` や `crossfade()` はまとめて完了します。
- 満杯時は送信側だけが空きを待ちます。約250ミリ秒経っても必要な空きができない場合は、送信前に `std::runtime_error` を送出します。毎フレーム大量の同じ設定を送る場合は、ゲーム側で変更分だけ送ると負荷を抑えられます。
- 音源の破棄とデコード用スレッドの終了処理はゲーム側で行います。停止した音源は音声側の処理が済んでから回収できるので、ゲーム側で `collect()` を定期的に呼んでください。
- `close()` はデバイスを停止して未処理の命令を反映します。その後の `mix()` や再度の `open()` では同じ再生位置から続きます。

音声デバイスを開かずに `mix` に左右交互の配列を渡すとオフラインで合成します。ストリームの準備も待ちます。`Sound::saveWav` で16ビット WAV に保存できます。`AudioDevice::Null` は実際のスピーカーへ出力せず、デバイスのコールバックを検査するための設定です。

## Lua とゲームのルール

`Script::file` と `load` は Lua 5.4 のテキストを読みます。新しい状態での読み込みに成功してから切り替えます。`script.tick(world, actions, dt)` は Lua の `update(dt)` を呼びます。

```lua
function update(dt)
    local p = px.getPosition("hero")
    p[1] = p[1] + px.action("walk").value * 90 * dt
    px.setPosition("hero", p)
    if p[1] > 280 then px.emit("exit", { room = 2 }) end
end
```

この例は前述の光点の移動処理を Lua に移す場合のコードです。C++ と二重に移動させないようにします。位置はローカル座標です。`px.spawn` と `px.despawn` は名前でエンティティを扱います。重複しない名前を使ってください。`px.emit` は `ScriptEvent` として C++ に届きます。`bind` でゲーム独自の関数を提供できます。

Lua と C++ の間では JSON 化できるスカラー、文字列、配列、オブジェクトを渡します。配列は1から始まる連続した整数キー、オブジェクトは文字列キーです。空のテーブルはオブジェクトになります。Lua の `nil` はテーブル中の項目を取り除きます。命令数制限は既定で1回の呼び出しにつき50万命令です。VM のメモリやネイティブ関数の時間は制限しません。自分で管理するスクリプトを対象にしてください。

`Script` の既定シードは 0 です。`Script(inputTape)`、`Script(actionTape)` または `Script(500000, ctx.seed)` で再現用のシードを渡します。`math.random` と引数を省略した `math.randomseed()` は時計に依存しません。

## 検証用の入口

[常駐操作・状態取得・決定実行](Agent.md) ・ [性能の計測](Performance.md) ・ [ヘッドレスの試験](../tests/headless.cpp) ・ [Agent の試験](../tests/agent.cpp)

- [公開 API](../tests/api.cpp) ・ [入力記録と固定更新](../tests/timing.cpp) ・ [12.0データの互換性](../tests/legacy_data.cpp) ・ [GPUの複数領域](../tests/regions.cpp) ・ [端末入力の記録](../tests/tape.cpp) ・ [記録の再生](../tests/replay.cpp)

- [ECS・非同期素材・シーン・保存](../tests/runtime.cpp) ・ [マップ読込](../tests/tiles.cpp) ・ [大規模マップと保存の再試行](../tests/stream.cpp)
- [物理と入力](../tests/physics.cpp) ・ [アニメーションと時間制御](../tests/animation.cpp) ・ [UI](../tests/ui.cpp) ・ [AI](../tests/ai.cpp)
- [音声](../tests/audio.cpp) ・ [スクリプト](../tests/script.cpp) ・ [GPU による動作例](../examples/runtime.cpp)
