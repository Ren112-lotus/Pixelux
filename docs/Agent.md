# ゲームを起動したまま操作・観測する

[開発ガイド](Runtime.md) ・ [入力テープ](Pixelux15.md#端末の入力を丸ごと記録して再生する) ・ [診断と再読み込み](Diagnostics.md) ・ [性能](Performance.md)

Pixelux 1.2 の `PixeluxAgent` は [足場ゲーム](../examples/starter_game.hpp) を 120 Hz で進める実行例です。[Agent](../include/pixelux/agent.hpp) を組み込むと、自作ゲームにも同じ操作を追加できます。通信は起動したプロセスの標準入出力を使います。開いている別のゲームには接続しません。通信ポート、常駐サービス、ネットワークは不要です。

## 30 ティック歩いて位置を確認する

実行版の展開先で `./PixeluxAgent.exe --agent --output-dir run` を起動します。SDK では `./bin/PixeluxAgent.exe`、ソースからはビルド先の実行ファイルを使います。次を順に 1 行ずつ送ってください。

```jsonl
{"cmd":"info"}
{"id":1,"cmd":"step","ticks":30,"input":{"axis":1},"fields":["position","velocity","collision"],"capture":"walk.png"}
{"id":2,"cmd":"hash"}
{"id":3,"cmd":"save","path":"walk.tape"}
{"id":4,"cmd":"reset"}
{"id":5,"cmd":"replay","path":"walk.tape"}
{"id":6,"cmd":"hash"}
{"id":7,"cmd":"quit"}
```

`run/walk.png` に停止時の絵が保存されます。2 と 6 の `hashes` が一致すれば、同じ入力で同じ観測対象を再現できました。実際のパイプ操作は [Python の動作確認](../tools/agent-smoke.py) を参照してください。

## pixelux-agent/1 の仕様

- UTF-8 の JSON オブジェクトを 1 行送るごとに 1 行を返してフラッシュします。待機中はゲーム時間が止まります。初期値は `tick=0` です。入力上限は 1 行 1 MiB、ネストは 64 階層まで。重複キー、未知のコマンドや項目、不正な型を拒否します。
- 応答には `ok`、完了した更新数 `tick`、その状態を作った更新の 0 起点の番号 `t`（`tick-1`、未更新なら `null`）があり、オプションの `id` は文字列や整数などのスカラーをそのまま返します。失敗時は `error` が入ります。次の行で続行できます。撮影やゲームのコールバックで途中失敗した場合も、戻った `tick` を確認してください。既に行った更新は巻き戻りません。
- `path` と `capture` は `--output-dir` 直下のファイル名です。先頭のドット、ディレクトリ、別ドライブ、シンボリックリンクは指定できません。画像には `.png`、入力記録には `.tape` を使います。同名ファイルは置換されるため並列実行では保存先を分けてください。

| cmd | 要求に加える項目 | 結果 |
|---|---|---|
| `info` | なし | 版、ティックレート、シード、起動引数、コマンド、観測項目、独自入力、変更可能な値、撮影方法 |
| `query` | 任意で `fields` に名前の配列 | 現在の `state`。項目を省略するか空配列にすると全項目 |
| `step` | `ticks`（既定 1、最大 100000）か、到達したい更新数 `to`。`input`、`fields`、`capture`、`debug`、`scale` は省略可 | `advanced`、更新後の `state`、終了したかを示す `stopped`、要求した場合は画像情報 |
| `measure` | `step` と同じ。既定の上限は 4096 ティック | `step` の内容と、毎回の更新後の `tick`、`t`、`state` を並べた `samples` |
| `until` | `condition`、`maxTicks`（既定 4096）。`step` の `input` 以降に加えて `before`、`after`、`sheet` | 条件が成り立った更新で停止。`matched`、その更新の `match`、撮影した `frames` |
| `events` | `condition`、`ticks` か `to`、`limit`（既定 64、最大 256）。`step` の `input` 以降も指定可 | 条件が成り立った更新だけを `events` に並べる。総数 `matches` と、上限で省いたかを示す `truncated` |
| `input` | `input` に保持する入力一式。`{}` で解除 | 次回以降の `step` と `measure` に使う入力を置換 |
| `hash` | なし | `hashes` に部位ごとの 16 桁の 16 進数 |
| `capture` | `path`。任意で `debug`、`scale` | `capture` に相対パス、`width`、`height`、`tick`、`t`、`backend` |
| `debug` | 任意で `layers` に名前の配列 | 登録された図形を `shapes` に、レイヤーの説明を `layers` に返す。画像は作らない |
| `compare` | `a` と `b` に PNG 名。任意で `diff`、`tolerance`（0～255）、`view`（`panels` か `marked`） | `same`、`different`、`total`、`ratio`、`maxDelta`、`sizes`、違う範囲 `box` |
| `save` / `replay` | `path` | 起動時からのテープ保存、またはテープの初期状態から最後までの再生 |
| `reset` | 任意で `args` に文字列配列、`seed` に 0～4294967295 | 初期状態に戻る。省略値はプロセス起動時の設定。生成失敗時は従来のセッションを維持 |
| `set` | `name` と `value` | 登録した値を変更して `state` を返す |
| `call` | `name` と任意の `args` | 登録した操作の `result` を返す |
| `perf` | なし | `performance` に直近最大 1024 ティックの更新コスト。撮影・通信時間は含まない |
| `quit` | なし | 最後の応答を返して終了。標準入力の EOF でも終了 |

`step.input` はその要求だけに適用する完全な入力スナップショットです。`input` コマンドで保持した入力の上書きには使いません。押した瞬間、繰り返し、クリック、ホイール、確定文字は最初の 1 ティックで消費します。`set` や `call` の変更は端末の入力にできないため、それ以降の `save` は `reset` または `replay` まで失敗します。

入力は [Input](../include/pixelux/devices.hpp) の番号か名前で指定します。`held`、`edge`、`repeat` は 0～511 のキー番号か `"F"`、`"Space"`、`"F5"`、`"Num1"`、`"RightShift"` などのキー名の配列、`buttons`、`clicks` は 0～7 の番号か `"Left"`、`"Right"`、`"Middle"` の配列です。パッドの `held`、`edge` には `"A"`、`"LB"`、`"Start"` なども使えます。大文字と小文字は区別しません。知らない名前は更新前に拒否します。C++ からは `keyCode()`、`mouseCode()`、`padCode()`、`keyName()` で同じ対応を引けます。`mouse` は整数の画素座標、`cursor` は正規化した座標で、どちらも 2 要素です。`scroll` は数値、`inside`、`mouseDown`、`clicked`、`cancelled` は真偽値、`typed` は Unicode 符号位置の配列です。`pads` は `slot` が 0～3 の昇順で、各要素に `held`、`edge`（番号 0～14）と 6 要素の `axes` を指定できます。

```jsonl
{"cmd":"step","input":{"held":["D"],"edge":["Space"],"pads":[{"slot":0,"held":["A"],"axes":[0,0,0,0,0,0]}]}}
{"cmd":"set","name":"speed","value":60}
{"cmd":"measure","ticks":12,"fields":["position"],"input":{"axis":-1}}
```

足場ゲームの独自入力は `axis`（−1、0、1）と `jump`（真偽値）です。`speed` と `gravity` は 0 より大きく 2000 以下の数値にできます。各ゲームの `info` で登録名を調べてください。`info.notes` には、ゲームが登録した入力名と観測項目の説明が入ります。

## 条件で止める、出来事だけを取り出す

1.2.0（2026-12-17）で追加しました。`until` は条件が成り立つ更新まで進めて止まり、`events` は決めた回数だけ進めて、条件が成り立った更新だけを返します。毎回の状態を `measure` で受け取って探す必要はありません。

```jsonl
{"cmd":"until","condition":"rose(collision.ground)","maxTicks":600,"input":{"jump":true},"capture":"land.png","before":8,"after":8,"sheet":"land-sheet.png"}
{"cmd":"events","ticks":600,"condition":"changed(jumps)","fields":["jumps","position"]}
{"cmd":"step","to":240}
```

- 条件は `==`、`!=`、`<`、`<=`、`>`、`>=`、`&&`、`||`、`!`、丸括弧で書きます。左辺と右辺には、観測項目の経路（`collision.ground`、`velocity[1]`）、数値、`true`、`false`、`null`、引用符で囲んだ文字列を置けます。比較を省いた経路は、真、0 以外の数値、空でない文字列・配列・オブジェクトのときに成り立ちます。
- `changed(経路)` は直前の更新から値が変わったとき、`rose(経路)` は偽から真に、`fell(経路)` は真から偽に変わったときに成り立ちます。最初の更新は、要求を受けた時点の状態と比べます。直前の状態にその項目が無いときは `null` として比べるので、`reach != null && changed(reach.kind)` のように現在の状態だけを守れば足ります。
- 存在しない項目やメンバーを書くと、1 回も更新せずにエラーを返します。大小比較は数値どうしか文字列どうしに限ります。`null` との大小比較は偽です。長さは 4096 文字、入れ子は 32 段までです。
- `until` は一致した更新で止まり、`match` にその更新の `tick`、`t`、`state` を返します。`maxTicks` まで一致しなければ `matched` は `false` で、`maxTicks` 回進んだ位置に止まります。
- `before` と `after` は一致の前後に撮る枚数で、合わせて 63 枚までです。`capture` が `land.png` なら、`land-000152.png` のように更新数を 6 桁で付けた名前で保存します。`frames` の各要素には `path`、`tick`、`t`、一致からの差 `offset` が入ります。`sheet` を指定すると全コマを 1 枚に並べ、各コマに差と更新数を書き込みます。一覧の名前はコマの名前と重ならないものにします。一覧が 2^27 画素を超える組み合わせ、長すぎるファイル名は、更新を進める前に拒否します。`after` の分だけ先へ進むので、応答の `tick` と `state` は最後のコマのものです。
- 一致より前のコマは、初期状態に戻して同じ入力記録をもう一度再生して撮ります。再生後のハッシュが 1 回目と違えば失敗にし、1 回目の状態に戻します。再生は起動時からなので、一致する可能性のある更新数が `maxTicks`（既定 100000）を超える要求は拒否します。`set` と `call` は入力記録に残らないため、使った後は `reset` を送るまで `before` を指定できません。
- `events` の `capture` は一致ごとに同じ規則の名前で 1 枚保存します。撮影するときの `limit` は 64 までです。`to` は到達したい更新数で、現在より後の値にします。

バッチ実行では `--trace-when "rose(grounded)"` で、条件が成り立った更新だけをトレースに書けます。条件にはトレースの全項目を使えます。`--trace-fields` で出力を絞っていても同じです。C++ では `TraceOptions::when` に指定します。ハッシュ記録は間引きません。

## 判定を絵に重ねる

ゲームが `AgentGame::debug` に図形を登録していれば、撮影時に `debug` を付けて重ねられます。`true` は全レイヤー、名前の配列は指定したレイヤーだけです。`scale` は 1～8 の整数で、絵を補間なしで拡大してから線と名前を描きます。元の絵の 1 画素より細い線になるので、ドット絵の輪郭と見比べられます。

```jsonl
{"cmd":"capture","path":"hit.png","debug":["hurt","hit"],"scale":3}
{"cmd":"debug","layers":["hit"]}
```

`debug` コマンドは同じ図形を数値で返します。座標は拡大前の撮影画素で、x は右、y は下です。レイヤー名と説明は `info.debugLayers` にあります。図形は撮影した画像に後から描くため、ゲームの状態やハッシュは変わりません。ゲーム内の描画と違い、GPU の後処理はかかりません。

## 画像を比べる

```jsonl
{"cmd":"compare","a":"before.png","b":"after.png","diff":"diff.png"}
```

`compare` は出力先にある 2 枚を画素ごとに比べます。`tolerance` は 1 チャンネルあたりの許容差です。`diff` を指定すると、変更前、変更後、違う画素を赤紫で示した灰色の絵を横に並べて保存します。`"view":"marked"` は 3 枚目だけを保存します。`diff` に比較元と同じファイルは指定できません。大きさが違う 2 枚は左上を合わせて重ね、どちらかの絵がある範囲を分母にします。片方にしかない画素は `tolerance` にかかわらず違う画素に数えます。一方が横に長く他方が縦に長いときの、どちらの絵も届かない角は数えず、差分の絵でも暗いままにします（1.2.1 で修正。1.2.0 はこの角も数えていました）。素材の差し替え前後のように別々の実行で撮った 2 枚は、`PixeluxReplay image` で比べます。

## 入力記録と回帰検証

```powershell
./PixeluxAgent.exe --ticks 120 --record a.tape --trace a.jsonl --trace-fields position,collision --hash ref.jsonl --profile perf.json
./PixeluxAgent.exe --replay a.tape --hash actual.jsonl --verify ref.jsonl --capture last.png
./PixeluxReplay.exe inspect a.tape
./PixeluxReplay.exe diff ref.jsonl actual.jsonl
./PixeluxReplay.exe image before.png after.png diff.png --tolerance 2
```

バッチ実行は成功 0、読み書きや引数のエラー 1、不一致 2 で終了します。`diff` は JSONL を 1 行ずつ比較し、最初に違う `tick`、`parts`、期待値と実測値、比較した行数を返します。欠落と余分な行も検出します。ハッシュ行は `{"t":0,"actor":"0123456789abcdef"}` のように書き、`t` は昇順にします。`--hash-every N` で間引いた参照を `PixeluxAgent --verify` で使うときは同じ間隔を指定します。独自の記録が不等間隔の場合は `ReplayVerifier::nextTick()` の時点で `compare()` し、最後に `finish()` を呼ぶと参照行だけを照合できます。`t` は 0 起点の更新番号で、常駐 API の `tick` は更新を終えた回数です。常駐 API の応答、`samples`、`events`、撮影情報にも同じ `t` が入るので、`ReplayTrace` が書くトレースやハッシュの行とはこの値で突き合わせます。独自の形式で記録するゲームは、数え方を `notes` で説明してください。`image` は同じなら 0、違えば 2 で終了し、`--marked` で違いだけの絵を保存します。

`--ticks N` は N 回更新します。`--frames N` は初回を 1 更新とし、以後は仮想フレームごとに進みます。既定の 120 Hz と 60 fps では 600 フレームで 1199 更新です。テープを最後まで再生するには上限を省きます。`--profile` と `perf` の実測時間は状態比較には含めません。

## C++ への組み込み

```cmake
find_package(Pixelux 1.2 CONFIG REQUIRED COMPONENTS Agent)
add_executable(MyAgent main.cpp)
target_link_libraries(MyAgent PRIVATE Pixelux::Agent)
```

```cpp
#include <pixelux/agent.hpp>
#include <pixelux/frame.hpp>
#include <iostream>

struct Counter final : px::Game {
    unsigned x = 0;
    void update(px::Context& ctx, float) override {
        if (ctx.input.down(px::Key::D)) x = (x + 1) % 320;
    }
    void draw(px::Frame& f, const px::Context&) override {
        f.canvas.pixel(int(x), 20, px::rgb(0x33bbdd));
    }
};

int main() {
    px::Agent agent([](const px::Fields& args, uint32_t seed) {
        if (!args.empty()) throw std::invalid_argument("No startup flags");
        px::AgentGame app;
        auto game = std::make_unique<Counter>();
        auto* g = game.get();
        app.game = std::move(game);
        app.config.resolution = {320,180};
        app.config.seed = seed;
        app.state.field("x", [g] { return g->x; });
        app.state.part("actor", [g] { return px::StateHash().add(g->x).value(); });
        app.notes = {{"x", "the dot's column, 0 to 319"}};
        app.debugLayers = {{"actor", "the dot that draw() plots"}};
        app.debug = [g](px::DebugDraw& shapes) {
            shapes.box("actor", {float(g->x), 20}, {float(g->x) + 1, 21}, px::rgb(0xff4040), "dot");
        };
        return app;
    }, {.app="Counter"});
    return agent.serve(std::cin, std::cout);
}
```

- ファクトリーが新しいゲームを所有する `AgentGame` を返します。引数はテープからも渡るため、ゲームの初期状態に必要なものだけを許可してください。出力先やネットワーク、実行コードはゲームの入力に含めません。
- [実装例](../examples/agent.cpp) の `controls` は入力の別名、`parameters` は設定、`commands` は独自操作を登録します。値を検査してから代入します。`notes` は入力名や観測項目の説明で、`info` にそのまま出ます。`debug` は [DebugDraw](../include/pixelux/inspect.hpp) に箱、線、矢印、点を撮影画素で追加し、使うレイヤー名を `debugLayers` に説明付きで登録します。未登録のレイヤーを要求されたら拒否します。`debug` はゲームの状態を変えてはいけません。状態観測関数には副作用を持たせず、参照先の寿命をゲームと揃えます。
- [Observation](../include/pixelux/observation.hpp) に `world("entities",world)` を登録すると、Transform を持つ各要素のローカル ID、名前、親、変換、ワールド位置を取得できます。`observeContacts(physics.contacts())` は最新の物理更新で開始・終了した接触を返します。物理を使う場合は `Pixelux::Physics` もリンクします。
- `part` がなければフィールドごとに JSON をハッシュ化します。個別の `part` を登録したら登録部位だけを比較します。将来の更新に関係する内部値も `StateHash::all` に加えます。`ReplayTrace` は `Config::onTick` から更新ごとに `sample()` を呼び、最後に `finish()` で比較漏れと書き込み結果を確認します。
- [Headless](../include/pixelux/headless.hpp) の `step` は指定した回数だけ直接更新します。`runHeadless` は `limitTicks`、`limitFrames`、または `replay` と `quitAfterReplay` で終了条件を与えます。デスクトップ版でも `Config::headless=true` なら `px::run` がウィンドウ作成前にこの関数を呼びます。ゲーム独自のオーディオや外部処理はゲーム側で停止します。

## 撮影範囲と再現性

既定の `canvas` は CPU の画布、背景、レイヤー、オーバーレイを合成します。GPU のスプライトバッチ、照明、反射、ポスト処理は対象外です。最終描画を確認するときはデスクトップ版の `--agent --gpu-capture` を使います。初回撮影時に非表示の GLFW ウィンドウと Vulkan デバイスを用意し、撮影ごとに描画履歴をリセットします。連続描画で蓄積する残像等は通常プレイと異なります。独自のゲームでは `Pixelux::Runtime` を追加して `<pixelux/capture.hpp>` の `px::vulkanCapture()` を `AgentOptions::capture` に設定できます。

再現性を確かめる条件は同じ PC、同じ実行ファイル、同じ素材・初期状態・固定ティックレート・シードです。`InputTape` のシードは `Context::seed` に反映されます。`Script(tape)` は Lua の乱数を同じシードで始めます。`Director` は非同期シーンの待機と反映を記録どおりに行い、記録・再生・決定実行中は自動リロードを止めます。自分で登録した `HotReload` のポーリングも止めてください。計算には実時間、アドレス、プロセス全体で割り当てる所有者トークンを使わず、`Entity::localId()`、`BodyId::id`、`JointId::id` などを使います。別の CPU、コンパイラ、外部 I/O を含むゲーム全体での一致は保証していません。
