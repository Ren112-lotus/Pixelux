# Pixelux の開発と検証

Pixelux 1.2 は C++20 製の 2D ゲームエンジンです。最初に [資料索引](llms.txt) で作業対象を探してください。ゲーム操作の入門は [Agent ガイド](docs/Agent.md)、画像と JSON の検査は [診断ガイド](docs/Diagnostics.md) にあります。インストール済み SDK から始める場合は [README](README.md) のサンプル手順を使います。以下はソースのルートから実行します。

## 最初のビルド

CMake 3.24 以上、Ninja、C と C++20 のコンパイラが必要です。Windows x64 の検証環境は w64devkit GCC 15.2 と PowerShell 7 です。通常のビルドでシェーダーコンパイラは不要です。依存物は `vendor`、`build/deps`、固定 URL の順に探し、SHA-256 を検査します。Python 3 があると、別プロセスを使う標準入出力のテストも登録されます。

GPU のない環境や最初の動作確認では、専用のディレクトリで次を実行します。

```powershell
cmake -S . -B build/cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_WITH_VULKAN=OFF -DPIXELUX_WITH_AUDIO=OFF -DPIXELUX_WITH_PHYSICS=OFF -DPIXELUX_WITH_LUA=OFF
cmake --build build/cpu --parallel 6 --target all pixelux_headers
ctest --test-dir build/cpu --output-on-failure
./build/cpu/PixeluxAgent.exe --headless --ticks 120 --hash build/a.jsonl --record build/a.tape
./build/cpu/PixeluxAgent.exe --replay build/a.tape --verify build/a.jsonl
```

描画や物理、音声、Lua を変更したら、デスクトップ版でも検査します。Vulkan ドライバーとウィンドウを作れる環境が必要です。GPU が無ければ `PIXELUX_WITH_VULKAN=OFF` で物理や Lua を有効にした構成も選べます。

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DPIXELUX_TEST_VULKAN=ON
cmake --build build/game --parallel 6 --target all pixelux_headers pixelux_guide
ctest --test-dir build/game --output-on-failure
cmake --install build/game --prefix build/sdk
```

変更中は `ctest --test-dir build/game -R 'agent|headless|observation|tape|replay|doctor|reload' --output-on-failure` で対象を絞れます。テスト名と生成物は `ctest --test-dir build/game -N` と `CMakeLists.txt` で確認してください。配布物の作成と検証は [README](README.md) にあります。

## ゲームを操作する

```powershell
'{"cmd":"info"}','{"cmd":"step","ticks":30,"input":{"axis":1},"capture":"walk.png"}','{"cmd":"quit"}' | ./build/cpu/PixeluxAgent.exe --agent --output-dir build/run
```

1 行送って 1 行読み、`ok` と `tick` を確認します。`info` に利用可能なフィールド・入力・変更可能な値が載ります。ログは標準エラーに出します。`--help-json` で配布コマンドの仕様を取得できます。素材は `./build/cpu/PixeluxDoctor.exe --json docs/astra` でも確認できます。

## 変更時の注意

- 公開 API は `include/pixelux/`、実装は `src/`、依存関係は `cmake/Components.cmake`、SDK は `cmake/Install.cmake` と `tests/sdk/` です。公開ヘッダーは単独で読めるようにし、機能を無効にした構成で不要な依存物をリンクしないでください。
- `shaders/*.spv`、埋め込み用の `shaders.hpp`、生成された配布物を手で修正しません。GLSL を変更した場合は `./tools/shaders.ps1 -Compiler glslangValidator` で SPIR-V を再生成し、GPU テストで確認します。
- ゲーム状態は固定ティックの `update` で変え、`draw` と観測関数では変更しません。`Context::tick` と `seed` を使い、壁時計、スレッドの完了順、アドレス、所有者トークンを状態に含めないでください。ハッシュには将来の更新を左右する全メンバーを順序固定で入れます。
- テープ、セーブ、パックの書式を変える場合は従来の読み込みと異常系をテストします。`tests/fixtures` の期待値は仕様変更の理由を確認してから更新してください。結果や一時素材は作業ごとの `build/` 配下に分けてください。
