# 性能を測る

[開発ガイド](Runtime.md) ・ [GPU 描画](GPU.md) ・ [計測コード](../tools/benchmark.cpp)

## 更新負荷を JSON で調べる

`PixeluxAgent --ticks 1200 --profile perf.json` で最大 1024 仮想フレームの計測を保存できます。[常駐操作](Agent.md) の `{"cmd":"perf"}` は直近最大 1024 更新を集計します。描画を含むゲームでは `Config::profile` に渡された `FrameStats` を `std::deque` に保存し、`px::performanceReport(history, 1000.0 / 60)` に渡します。第 2 引数は 1 サンプルの予算（ms）です。`<pixelux/performance.hpp>` と `Pixelux::Observation` を使います。

`cpu` は更新・描画準備・コマンド記録の合計、`gpu` は取得できた GPU タイムスタンプです。測れない値は `null` です。`stages` は平均ミリ秒の大きい順で、各区間の p95 と最大値も示します。`overBudget` は CPU と GPU の長い方が予算を超えた回数です。`worstTick`、`peakAllocatedBytes`、`peakUploadedBytes` で重い時点とメモリ使用量を調べられます。CPU と GPU は重なって動くため合計してフレーム時間にしません。`limitingSide` は平均値による目安であり、GPU の時間がないときの `cpu-only` は GPU 側の余裕を意味しません。

## 1.1 の起動と実行ファイルの上限

2026年12月16日、Windows x64、Ryzen 7 9800X3D、Radeon RX 9070 XT、GCC 15.2、Ninja、Release で測定しました。[全サンプル](verification-1.1.json) は同時ビルドを止め、1 回の予熱後に別プロセスを 15 回起動した値です。時間にはプロセス生成、1 フレームの処理、終了を含みます。サイズは strip 前の実行ファイル単体で、音源や配布 ZIP を含みません。

| 対象 | バイト | 起動中央値 | p95 | サイズ上限 | 時間上限 |
|---|---:|---:|---:|---:|---:|
| PixeluxAgent、CPU 実行 | 5,049,229 | 7 ms | 8 ms | 6 MiB | 100 ms |
| 白凪 0.13.9 通常版、CPU 実行 | 15,269,722 | 25 ms | 28 ms | 18 MiB | 200 ms |
| 白凪 0.13.9 CPU 専用版 | 13,201,076 | 23 ms | 25 ms | 16 MiB | 200 ms |
| 白凪通常版、Vulkan で PNG 1 枚 | 同上の通常版 | 294 ms | 340 ms | 通常版と共通 | 1,400 ms |

サイズの基準は実測の 1.2 倍を 1 MiB 単位、時間は p95 の 4 倍を 100 ms 単位で切り上げました。白凪の CPU 実行は遅い方の p95 を共通に使います。15 回の最近順位法では p95 は最大値です。実機負荷やドライバー差に余裕を持たせた回帰検査で、他の PC での起動時間の保証値ではありません。

Release と MinSizeRel の CTest は 1 回の予熱と 5 回の本測定を直列に行い、サイズか時間の中央値が固定上限を超えると失敗します。レポートはビルド先の `agent_budget.json`、白凪では `startup_budget.json` と `vulkan_budget.json` に残ります。起動失敗やタイムアウトも失敗です。`suggestedMaxBytes` と `suggestedMaxMs` は再調整用の参考値です。

```powershell
ctest --test-dir build/game -L performance --output-on-failure
$exe = (Resolve-Path ./build/game/PixeluxAgent.exe).Path
cmake "-DPROGRAM=$exe" "-DARGS=--headless;--frames;1" -DRUNS=15 "-DREPORT=build/startup.json" -P cmake/CheckBudget.cmake
```

上限は CMake の `PIXELUX_AGENT_MAX_BYTES`、`PIXELUX_AGENT_MAX_MS`、白凪の `SHIRANAGI_MAX_BYTES`、`SHIRANAGI_HEADLESS_MAX_BYTES`、`SHIRANAGI_MAX_STARTUP_MS`、`SHIRANAGI_MAX_VULKAN_MS` で調整できます。0 でその項目の上限判定を省略できます。白凪の Vulkan 検査は `SHIRANAGI_TEST_VULKAN=ON` のときだけ有効です。

## 編集から動作確認までの時間

白凪のソースを別ディレクトリに写し、対象ファイルにコメントを追加して、再ビルド後に `--frames 1 --capture startup.png` で 1 枚保存しました。数値は並列 6、コンパイラキャッシュなし、ウォームビルドの中央値です。変更前は 3 回、変更後は 5 回ずつ測定しました。

| 変更ファイル | ビルド前→後 | 編集から PNG 保存までの合計 前→後 |
|---|---:|---:|
| `fighter.cpp` | 1.602 → 1.130 秒 | 2.062 → 1.629 秒 |
| `stage.hpp` | 5.163 → 1.949 秒 | 5.633 → 2.447 秒 |

ステージの型と読み取り窓口を分離し、JSON の照合や起動処理の再コンパイルを削減しました。音声の配置はコンパイルと並行します。`data.hpp` の公開 API は `Json` を直接使うため型を維持し、エンジン内では JSON のプリコンパイル済みヘッダーを共有しました。白凪の描画・移動側の共通ヘッダーからは JSON を外しました。結果はこれらの変更の合計です。

```powershell
./tools/measure-build.ps1 -Game ../Shiranagi -Pch -Jobs 6 -Runs 5 -Label local
```

ソース版の `build/measure-*/measure.json` に各回の秒数が残ります。`-Pch` を外すと事前コンパイルなしで比較できます。CMake では `PIXELUX_USE_PCH`（Pixelux は既定 OFF、白凪は ON）を使います。導入済みなら `PIXELUX_COMPILER_CACHE=ccache` または `sccache` を選べます。今回の計測にはどちらも使っていません。

## 11種類の負荷を比較する

`PixeluxBench` はウィンドウを隠して描画し、各条件で最初の12フレームを除外します。実行ごとに CSV を指定できます。幅、高さ、計測フレーム数はまとめて指定してください。省略時は 480×270、60フレームです。

```powershell
./build/game/PixeluxBench.exe results-480.csv 480 270 120
./build/game/PixeluxBench.exe results-960.csv 960 540 120
```

Windows x64、Radeon RX 9070 XT、GCC 15.2、Release ビルドでの一例です。表示先は両方とも 960×540、測定は各120フレームです。各欄は GPU 全体の中央値と95パーセンタイルをミリ秒で示します。CPU の更新、コマンド記録や画面取得待ちを含めたフレーム時間は、この数値から直接求められません。

| 条件 | 480×270 中央値 / P95 | 960×540 中央値 / P95 |
|---|---:|---:|
| 単色背景と標準の色処理 | 0.063 / 0.067 | 0.264 / 0.318 |
| 4×4 の半透明スプライト1万枚 | 0.173 / 0.206 | 0.346 / 0.437 |
| 10万枚を登録し、1,000枚が画面内 | 0.329 / 0.453 | 0.509 / 0.661 |
| 8光源、8枚の壁、通常の影 | 0.257 / 0.304 | 1.072 / 1.229 |
| 同条件で距離場を使う影 | 0.366 / 0.494 | 1.201 / 1.459 |
| 距離場と4段の Radiance Cascades | 0.763 / 1.056 | 2.308 / 2.544 |
| 上記の間接光、スプライト1万枚、粒子16,384個、ブルーム、ACES | 1.028 / 1.241 | 2.724 / 2.911 |
| 同じ複合描画で固定マップと距離場を再利用 | 0.839 / 1.009 | 1.834 / 1.957 |
| 粒子16,384個、1系統 | 0.076 / 0.135 | 0.307 / 0.376 |
| 粒子16,384個を16系統に分散 | 0.127 / 0.187 | 0.358 / 0.467 |
| 画面全体を16か所に分けてUIのぼかし・影・発光 | 0.156 / 0.220 | 0.508 / 0.590 |

[480×270 の CSV](performance-480.csv) ・ [960×540 の CSV](performance-960.csv)

複合描画の2行では、同じ絵を描いて固定マップの再利用だけを切り替えています。この測定で GPU 時間の中央値は 480×270 で 18.4%、960×540 で 32.7% 短くなりました。960×540 の1フレームの転送量は 10,861,424 B から 2,567,024 B に減り、計算シェーダーの実行回数は 25 回から 12 回に減りました。新しいマップに入れ替えた直後や材質付きスプライトが動く場面では、再計算が必要です。

8光源の例では通常の影の方が距離場の生成を含めた処理より短くなりました。長い影、薄い壁、間接光を併用する場合は実際の画面で判断してください。大量の絵を画面外から送ると CPU 側の準備や転送のコストも増えます。タイルマップでは `TileWorld::visit` または `TileView::visit` で可視範囲から登録すると、この負荷を減らせます。

粒子だけの2条件では、総数を変えず発生源を1系統から16系統へ増やしています。960×540 の GPU 時間の中央値は 0.307 ms から 0.358 ms に増えました。同じ画面内の発光を合成するバッファは共有され、各系統の状態だけが独立しています。最後のUIの条件は背景に16領域の効果を重ねたときの総時間です。

## 自作ゲーム内の計測

```cpp
#include <iostream>
void collectTimings(px::Config& c) {
    c.profile = [](const px::FrameStats& s) {
        if (s.frame % 120) return;
        std::cout << s.visible << '/' << s.submitted << " sprites, "
                  << s.gpuMs << " ms GPU, " << s.recordMs << " ms record, "
                  << s.allocatedBytes / 1048576.0 << " MiB buffers\n";
    };
}
```

| `FrameStats` の値 | 含まれる処理 |
|---|---|
| `reusedSurfaces`、`reusedFields` | 材質転送と距離場の再計算を省けた画面数。親と子の合計 |
| `updateMs` | 入力の処理と固定更新の合計 |
| `drawMs` | キャンバスの準備、ゲーム側の描画、レイヤー合成 |
| `recordMs` | Vulkan コマンドの記録、バッファの準備とアップロード |
| `gpuMs` | コマンドバッファ先頭と末尾の GPU タイムスタンプの差 |
| `gpu.secondary` | サブ画面の描画全体 |
| `gpu.sprites` | 転送、スプライトの選別と合成、材質、粒子更新 |
| `gpu.lighting` | 距離場、水面、直射光、影と霧 |
| `gpu.indirect` | 間接光、光芒、粒子加算 |
| `gpu.post` | 測光、後処理、独自グラフ、色変換、UI 合成 |
| `gpu.present` | 出力バッファから表示先に描く処理 |
| `submitted`、`visible`、`activeTiles` | インスタンス登録数、画面に重なる境界矩形の数、空でないタイルの数 |
| `allocatedBytes` | 2つの画面が保持する Vulkan バッファ容量の合計。ドライバーの確保単位やスワップチェーン等は含みません |
| `tick`、`updateSteps`、`droppedSeconds` | 累計の更新数、今回の描画までの更新数、実時間の切り捨て累計秒数 |
| `activeEmitters`、`activeParticles`、`restartedEmitters` | 画面ごとのGPU粒子の発生源数、粒子数、再初期化した系統数を合計 |
| `overlayRegions` | 追加したUI効果領域数。既存の `fx.overlay` は数えません |
| `scheduledStages`、`stageDispatches` | 計画内の処理を表すビット列、処理ごとの実行回数。詳細は[描画順を調べる](Pixelux15.md#描画順を調べる) |
| `uploadedBytes`、`dispatches` | ホスト側で書き込んだバッファのバイト数と計算シェーダーのディスパッチ回数 |

`Config::profile` はオプションです。GPU のカウンターを読むため、計測中はフレーム完了を待ちます。タイムスタンプが利用できないキューでは GPU 時間が −1 です。内訳は連続する計測区間です。各区間の中央値の合計と、フレーム全体の中央値は一致しない場合があります。

## メモリと負荷を抑える

- GPU の一時バッファは必要になったときに作り、内部解像度の変更まで容量を再利用します。画面のピクセル数を4倍にすると、多くのバッファも約4倍になります。
- まず `cascades.spacing` や影のサンプル間隔を調整します。高解像度で大きなグリッドを要求し、GPU のストレージバッファ上限を超えると例外になります。
- バッチのテクスチャは同じ不変データを再利用します。画面が変わらないときも全画素読み戻しを有効にすると同期が必要です。`Config::readback` は検証や録画など、必要なときに使います。
- この計測は合成した描画負荷です。物理、経路探索、ファイル読み込み、音声、ゲーム固有の処理を組み合わせた負荷は実際のゲームで別途測定してください。
