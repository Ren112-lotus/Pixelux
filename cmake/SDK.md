# Pixelux 7.0 開発用 SDK

C++20、CMake 3.24 以上、Vulkan 対応の環境を用意してください。配布 ZIP の静的ライブラリは Windows x64 の w64devkit、GCC 15.2 Release 用です。ソースからインストールした場合はインストール時と互換性のあるコンパイラを使用します。

`PixeluxSDK` の中で PowerShell を開き、サンプルをビルドできます。

```powershell
$sdk = (Get-Location).Path
cmake -S share/Pixelux/sample -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build --parallel 4
./build/Lantern.exe
```

WASD でランタンを動かし、F1 で距離場、F2 で間接光、F3 で間接光のみの表示を切り替えます。1 と 2 で内部解像度、Esc で終了です。`Starter.exe` は小さな足場ゲームです。

`./build/PixeluxUI.exe` でアイテムの移動、設定、確認画面を試せます。F2 で設定画面、M でかばんを開閉します。

- [UI の実装と操作](share/Pixelux/docs/UI.md)
- [プロジェクトの組み込み方と API](share/Pixelux/docs/Runtime.md)
- [照明、材質、複数水面、描画グラフ](share/Pixelux/docs/GPU.md)
- [自然環境と地形](share/Pixelux/docs/Modules.md)
- [性能計測](share/Pixelux/docs/Performance.md)
- [使用ライブラリの告知](share/Pixelux/licenses)

154項目の比較用 HTML、動画、ギャラリー本体、依存ライブラリのソースは完全版に収録しています。
