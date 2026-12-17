# Pixelux 1.1.0 開発用 SDK

C++20 と CMake 3.24 以上を使用します。ゲームを表示するには Vulkan 対応の環境も用意してください。配布 ZIP の静的ライブラリは Windows x64 の w64devkit、GCC 15.2 Release 用です。ソースからインストールした場合はインストール時と互換性のあるコンパイラを使用します。

`PixeluxSDK` の中で PowerShell を開き、サンプルをビルドできます。

```powershell
$sdk = (Get-Location).Path
cmake -S share/Pixelux/sample -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build --parallel 4
./build/Inspect.exe
./build/Agent.exe --ticks 120 --record build/test.tape --hash build/ref.jsonl
./build/Agent.exe --replay build/test.tape --verify build/ref.jsonl
```

検査用の `Inspect` は描画処理の順番を表示します。`Agent` は足場ゲームを操作し、入力を保存・再生します。どちらも Vulkan を外した SDK でビルドできます。デスクトップ版には次のサンプルもあります。

`./build/Lantern.exe` を実行し、WASD でランタンを動かし、F1 で距離場、F2 で間接光、F3 で間接光のみの表示を切り替えます。1 と 2 で内部解像度、Esc で終了です。`Starter.exe` は小さな足場ゲームです。

`./build/PixeluxShowcase.exe` で15項目の描画を比較できます。左右キーで移動、Space で切り替え、C で左右比較します。15番では 5～8 で粒子、Shift と同じ数字でUIパネルの効果を切り替えます。素材をまとめるコマンドは `./bin/PixeluxBake.exe` です。

`./build/PixeluxUI.exe` でアイテムの移動、設定、確認画面を試せます。F2 で設定画面、M でかばんを開閉します。

## 自動操作と診断

`Pixelux::Agent` をリンクすると `Pixelux::Headless` と `Pixelux::Observation` が一緒に使えます。`Pixelux::Assets` には素材検査とホットリロードが入っています。対応する `find_package` の指定は `find_package(Pixelux 1.1 CONFIG REQUIRED COMPONENTS Agent Assets)` です。既存の C++ プロジェクトはヘッダーとライブラリを揃えて再ビルドします。

ツールを含む SDK では `./bin/PixeluxAgent.exe --agent` で標準入出力を通じて操作できます。`PixeluxReplay.exe` でテープやハッシュを調べ、`PixeluxDoctor.exe` で画像・設定の検査を行えます。各ツールに `--help-json` を指定すると JSON で利用方法を取得できます。

- [Agent、観測、リプレイ](share/Pixelux/docs/Agent.md)
- [診断とホットリロード](share/Pixelux/docs/Diagnostics.md)
- [資料索引](llms.txt)
- [1.0の機能、コンポーネント一覧、12.0からの移行](share/Pixelux/docs/Pixelux15.md)
- [旧開発版8.0～12.0 の機能と移行手順](share/Pixelux/docs/Pixelux12.md)
- [Astra 向け機能ガイド](share/Pixelux/docs/Astra.md)
- [UI の実装と操作](share/Pixelux/docs/UI.md)
- [プロジェクトの組み込み方と API](share/Pixelux/docs/Runtime.md)
- [照明、材質、複数水面、描画グラフ](share/Pixelux/docs/GPU.md)
- [自然環境と地形](share/Pixelux/docs/Modules.md)
- [性能計測](share/Pixelux/docs/Performance.md)
- [使用ライブラリの告知](share/Pixelux/licenses)

154項目の比較用 HTML、動画、ギャラリー本体、依存ライブラリのソースは完全版に収録しています。
