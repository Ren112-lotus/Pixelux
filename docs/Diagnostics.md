# アセット診断とホットリロード

[目次](../README.md) ・ [開発ガイド](Runtime.md)

Pixelux 1.1 では、アセットの静的検査とホットリロードが同じ診断形式を使います。CLI の `PixeluxDoctor`、C++ の `px::Validator`、実行中の `px::HotReload` が出す結果は、どれも安定したコード（`PX2001` など）、重大度、ファイル、行と列、JSON Pointer、機械向けの詳細を持つ `px::Diagnostic` です。どちらも CPU だけで動き、`Pixelux::Assets` にリンクすれば使えます。

## PixeluxDoctor でアセットを検査する

```powershell
cmake --build build/game --target PixeluxDoctor
./build/game/PixeluxDoctor.exe --help-json
./build/game/PixeluxDoctor.exe assets
```

フォルダーは名前順にたどり、シンボリックリンクと `.` で始まるフォルダーは開きません。同じツリーからは常に同じ順番、同じ内容の報告が出ます。

```text
assets/data/bat.json: warning PX2003: Key 'hp' appears more than once; the last value wins (at /hp)
assets/data/bat.json: warning PX4403: Reference 'sprites/Bat.png' differs in letter case from 'sprites/bat.png' (at /sprite)
assets/data/slime.json:4:1: error PX2001: syntax error while parsing object key - unexpected '}'; expected string literal
assets/locale/en.json: warning PX4104: Placeholders {name} differ from {player} in ja.json (at /greet)
assets/locale/ja.json: warning PX4104: Placeholders {player} differ from {name} in en.json (at /greet)
assets/locale/ja.json: warning PX4102: Key 'quit' exists in en.json but not here (at /quit)
assets/sprites/hero.png: error PX3001: Missing PNG signature
FAILED: 6 files checked, 0 skipped, 2 errors, 5 warnings, 0 info
```

終了コードは、`--fail-on` 以上の指摘がなければ `0`、あれば `1`、引数の誤りや内部エラーは `2` です。CI では JSON で保存すると扱いやすくなります。`--output` は UTF-8 のままファイルへ書くので、PowerShell のリダイレクトで文字コードが変わる心配がありません。

```powershell
./build/game/PixeluxDoctor.exe --format json --output build/doctor.json --werror assets data
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```

```json
{
  "schema": "pixelux.doctor/1",
  "summary": {"files": 6, "skipped": 0, "errors": 2, "warnings": 5, "info": 0, "failOn": "error", "passed": false},
  "diagnostics": [
    {"code": "PX2003", "severity": "warning", "file": "assets/data/bat.json", "line": 0, "column": 0,
     "pointer": "/hp", "message": "Key 'hp' appears more than once; the last value wins", "context": {"key": "hp"}}
  ]
}
```

`line` と `column` は 1 始まりで、`0` は位置がないことを表します。列は UTF-8 の文字単位です。`pointer` は RFC 6901 の JSON Pointer で、該当しなければ空文字列です。キーの並びと項目の有無は `pixelux.doctor/1` の間は変えません。

| オプション | 内容 |
|---|---|
| `--format text\|json`、`--json` | 出力形式。既定は `text` |
| `--output <file>` | 標準出力の代わりにファイルへ書く |
| `--fail-on error\|warning\|info`、`--werror` | 終了コード `1` にする最低の重大度。既定は `error` |
| `--kind <glob>=<kind>` | 種類を指定する。`json` `png` `text` `atlas` `locale` `save` `pack` `skip` `auto` |
| `--ignore <glob>` | 一致するファイルとフォルダーを飛ばす |
| `--max-bytes <n>`、`--max-image <n>` | 読み込む最大バイト数（既定 64 MiB）、PNG の最大辺（既定 16384） |
| `--no-references` | JSON 内のファイル名を確かめない |
| `--hidden` | `.` で始まるファイルとフォルダーも検査する |
| `--quiet` | テキスト出力で info を隠し、問題がなければ何も出さない |
| `--codes` | 全コードの一覧（`--format json` とも併用可） |

glob の `*` と `?` は 1 つのフォルダー内、`**` はフォルダーをまたいで一致します。`/` を含まないパターンはどのフォルダーのファイル名にも一致します。

```powershell
./build/game/PixeluxDoctor.exe --kind "text/**/*.json=locale" --ignore "tmp/**" --ignore build assets
```

### 種類の判定と検査内容

| 種類 | 判定 | 主な検査 |
|---|---|---|
| JSON | `.json` | 構文と位置（PX2001）、深さ（PX2002）、重複キー（PX2003）、BOM（PX2005）、`"sprites/hero.png"` のような相対パスの参照先（PX4401〜PX4403） |
| PNG | `.png` | シグネチャ、CRC と展開（PX3001〜PX3002）、展開前の寸法上限（PX3003）、16 ビットの 8 ビット化（PX3004） |
| アトラス | 同名の `.png` がある、配列だけの JSON（`PixeluxBake atlas` の出力） | 各領域が 0〜4096 の整数 8 個か（PX4001）、画像と元の大きさの範囲内か（PX4002） |
| ローカライズ | `locale` `lang` `i18n` などのフォルダー内の JSON | 値が文字列か（PX4101）、閉じていない `{`（PX4103）、同じフォルダーの他言語にあるキーの欠け（PX4102）、プレースホルダーの違い（PX4104） |
| セーブ | `.pxs`、または `version` `data` `crc32` だけを持つ JSON | 形式（PX4202）、`SaveFile` と同じ CRC32（PX4201） |
| パック | `.pxa` | 開けるか（PX4301）、全エントリーの展開と CRC（PX4302） |
| テキスト | `.txt` `.csv` `.lua` `.md` など | UTF-8 として正しいか（PX1004）、空ファイル（PX1003） |

コードの範囲は、1xxx がファイル、2xxx が JSON、3xxx が PNG、4xxx が Pixelux のコンテンツ、5xxx がホットリロードです。番号は今後も変えません。一覧は `PixeluxDoctor --codes` または `px::diagnosticCatalog()` で得られます。

## C++ からゲーム固有の規則を加える

`px::Validator` は CLI と同じ検査を行い、ゲーム固有の JSON 規則を加えられます。独自のコードには `PX` 以外の接頭辞を使ってください。

```cpp
#include <pixelux/diagnostics.hpp>

constexpr px::DiagnosticCode badHp{"GAME001", px::Severity::Error, "HP must be positive"};

px::Validator validator;
validator.ignore("tmp/**");
validator.rule("data/enemies/*.json", [](const px::Json& enemy, px::ValidationContext& c) {
    if(enemy.value("hp", 0) <= 0) c.report(badHp, "hp must be positive", "/hp", {{"hp", enemy.value("hp", 0)}});
});
auto result = validator.run(std::filesystem::path("assets"));
std::cout << result.diagnostics.text();          // 人向け
px::writeJson("doctor.json", result.diagnostics.json());  // 機械向け
return result.failed() ? 1 : 0;
```

`px::parseJson`、`px::decodePng`、`px::validateAtlas`、`px::validateLocalization` は例外を投げずに診断を追加するので、独自のツールやエディターでもそのまま使えます。

## ホットリロード

`px::HotReload` は明示的に使ったときだけ動く、ポーリング型の監視です。登録したファイルだけを見て、`poll()` を呼んだときだけ確認します。リリースビルドでは作らなければ何も動きません。

```cpp
#include <pixelux/reload.hpp>

px::HotReload hot("assets");                         // 既定: 250 ms ごとに確認、150 ms 落ち着いてから読む
hot.validate(std::make_shared<px::Validator>());     // 読む前に PixeluxDoctor と同じ検査をする
hot.listen([](const px::ReloadEvent& e) {
    if(e.status != px::ReloadStatus::Applied) std::cerr << e.diagnostics.text();
});

px::Localization text;
auto ja = hot.locale("locale/ja.json", [&](const px::Json& j) { text.define("ja", j); });
auto hero = hot.sprite("sprites/hero.png", [&](const px::Sprite& s) { uploadHero(s); });
auto ui = hot.atlas("ui/atlas");                     // ui/atlas.json と ui/atlas.png をひとまとまりで扱う
auto enemy = hot.data<EnemyStats>("data/slime.json", [&](const EnemyStats& s) { slime.stats = s; });
auto bossData = hot.json("data/boss.json",
    [](const px::Json& j, px::ReloadSource& s) {     // 独自の検査。報告すれば適用されない
        if(j.value("hp", 0) <= 0) s.report(badHp, "hp must be positive", "/hp");
    },
    [&](const px::Json& j) { bossEnemy.configure(j); });

while(running) {
    hot.poll();                                      // メインスレッドで 1 フレームに 1 回
    // ...
}
```

既定では登録時に初回の読み込みを行います。埋め込みデータを使って開始する場合は `ReloadOptions::loadOnWatch=false` を指定すると、最初に時刻とサイズだけを記録します。`reload()` は全件を強制的に読みます。大量の画像を監視する場合は `interval` を 0 ms にして、各ティックの `pollSome(16)` で 16 件ずつ巡回できます。

更新は次の順に進みます。検証とデコードが成功するまではゲームに値を渡しません。適用ハンドラーで外部の変数を書き換える場合も、値をすべて検査してからまとめて更新してください。適用中に行った外部への書き込みは自動では取り消せません。

1. ファイルの時刻か大きさが変わったら、`settle` の間それ以上変わらないのを待つ。書き込み途中のファイルは読まない
2. 依存ファイルも含めて一度に読む。読んでいる間に変わった、またはエディターがロックしているときは `readRetries` 回まで待ち直す
3. 中身が前回と同じなら何もしない
4. `validate()` で設定した検査、デコード、独自の検査の順に行う。エラーが 1 つでもあれば `Rejected`
5. 適用ハンドラーを呼び、成功したときだけ新しい値に入れ替えて `revision` を進める。ハンドラーが例外を投げたら PX5003 で破棄する

拒否された更新は最後に成功した値をそのまま残します。`live.failed()` と `live.diagnostics()`、または `hot.diagnostics()` で今の問題を確かめられます。同じ壊れたファイルは一度だけ報告し、修正したファイルが安定した後の `poll()` で適用されます。ファイルを消した場合も最後の値を残し、PX5001 の警告を出します。起動時にまだないファイルを登録すると `ready()` が `false` のまま監視を続け、作られた時点で読み込みます。

`live.get()` が返す `std::shared_ptr<const T>` は不変のスナップショットで、他のスレッドからも読めます。リロード後も古いスナップショットは有効です。`poll()`、登録、`failed()`、`diagnostics()` はポーリングするスレッドから使ってください。

| 関数 | 内容 |
|---|---|
| `json(path, validate, apply)` | JSON と独自検査 |
| `data<T>(path, apply)` | `from_json` で `T` に変換。変換の失敗は PX2004 |
| `sprite(path, apply)` | PNG を `px::Sprite` に。寸法の上限は `Validator` の設定に従う |
| `text(path, apply)` | UTF-8 のテキスト |
| `atlas(prefix, apply)` | `<prefix>.json` と `<prefix>.png` から `px::SpriteAtlas` |
| `locale(path, apply)` | `Localization::define` に渡せる辞書 |
| `watch<T>(path, decode, apply)` | 任意の形式。`decode` 内の `source.read("other.bin")` は依存ファイルとして監視される |
| `reload()`、`reload(live)` | 時刻や内容に関係なく、すぐ読み直す |
| `unwatch(live)` | 監視をやめる |

`poll(now)` に時刻を渡すと、テストで間隔と待ち時間を決まった値で確かめられます。

## 制限

- OS のファイル通知は使わず、`poll()` のたびに登録ファイルの時刻と大きさを調べます。ファイル数が数千を超える場合は `interval` を長くしてください
- デコードは `poll()` を呼んだスレッドで同期して行います。大きなアセットの非同期読み込みは従来の `px::Assets` を使ってください
- ホットリロードは登録したファイルだけを扱い、新しく追加されたファイルを探しません
- パックの検査はディスク上の `.pxa` を直接開きます。ローカライズの判定はフォルダー名によるため、別の配置では `--kind` か `Validator::kind` で指定してください
