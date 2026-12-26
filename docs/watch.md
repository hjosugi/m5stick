# 通信を使わない腕時計

[WristClock](../examples/WristClock/WristClock.ino) は腕時計、ストップウォッチ、旅行用の日英フレーズ帳を1つにまとめた Arduino スケッチです。手首の向きに合わせて上下を反転できます。マイク、IMU、スピーカーの初期化を無効にし、Wi-Fi や Bluetooth は使いません。Muse を使いたいときは [JST Clock](muse.md) を参照してください。

初代 StickC の 160×80 画面を横向きにした表示見本です。実際の描画関数とフォントを使って PC 上で出力しています。

![時計、フレーズ帳、計測中のストップウォッチ](watch-160.png)

## 操作

前面が A、側面が B です。電源ボタンは操作に使いません。長押しは 0.75 秒です。

| 画面 | A を押す | B を押す | 長押し |
| --- | --- | --- | --- |
| 時計 | フレーズ帳を開く | ストップウォッチを開く | A で時刻合わせ、B で上下反転 |
| 時刻合わせ | 時 → 分 → 00 秒で確定 | 数字を1つ進める | A で取消、B で早送り |
| フレーズ帳 | 英語と日本語を切り替える | 次の表現へ進む | A で時計に戻る |
| ストップウォッチ | 開始・停止・再開 | 時計に戻る。計測は継続 | 停止中に A でゼロに戻す |

- 15 秒操作がないとバックライトが消えます。最初のボタン操作は再点灯にだけ使います。時刻合わせの途中なら変更を破棄し、フレーズ帳からは時計に戻ります。計測中は時計画面にも `running` と出ます。100時間以降は `100h+` です。
- `--:--` は未設定です。時刻合わせをすると、認識できた RTC には時分秒だけを書きます。RTC はローカル時刻として扱い、日付とタイムゾーンは変更しません。別のファームが UTC を保存していた場合は時差に注意してください。
- `RTC` は起動・再点灯時に時計 IC を読むモードです。`RAM` は起動中の経過時間を使い、電源断・リセット後に再設定が必要です。画面消灯中も CPU は動いています。
- フレーズは [Watch.h の phrases](../examples/WristClock/Watch.h) で交換できます。初代の画面で左右の余白を残す目安は半角19字、全角9字までです。

## ビルド

Arduino CLI、GNU Make、C++17 コンパイラを用意します。検証した版は Arduino CLI 1.5.1、M5Stack ESP32 3.3.8、M5Unified 0.2.19、M5GFX 0.2.26 です。以下はリポジトリ直下で実行します。

```sh
make test
make setup
make m5stack_stickc
```

`make test` は PC だけで実行できます。`make setup` は Arduino CLI の環境に指定版のボードとライブラリを導入します。既存の開発環境と分けるには、セットアップの前に次を同じシェルで実行します。

```sh
export ARDUINO_DIRECTORIES_DATA="$PWD/.arduino/data"
export ARDUINO_DIRECTORIES_DOWNLOADS="$PWD/.arduino/downloads"
export ARDUINO_DIRECTORIES_USER="$PWD/.arduino/user"
```

| 機種 | ビルド | Arduino CLI のボード指定 |
| --- | --- | --- |
| 初代 StickC | `make m5stack_stickc` | `m5stack:esp32:m5stack_stickc` |
| StickC Plus | `make m5stack_stickc_plus` | `m5stack:esp32:m5stack_stickc_plus` |
| StickC Plus2 | `make m5stack_stickc_plus2` | `m5stack:esp32:m5stack_stickc_plus2` |
| StickS3 | `make m5stack_sticks3` | `m5stack:esp32:m5stack_sticks3` |

`make build` で4設定すべてを検査できます。生成物は `build/<ボード名>/` に置きます。Plus SE は Plus と同じ画面と RTC を持つ候補ですが、使用したボードパッケージには専用の定義がなく、動作は未確認です。

## 画面を PC 上で検査する

Linux では SDL2 開発用ヘッダーと M5GFX があれば `make preview` で 160×80 と 240×135 の文字幅、行の重なり、画面からのはみ出しを検査できます。M5GFX の場所を変更した場合は次のように指定します。

```sh
make preview GFX="$ARDUINO_DIRECTORIES_USER/libraries/M5GFX/src"
```

出力は `build/watch-160.png` と `build/watch-240.png` です。液晶の発色、明るさ、ボタンの感触は実機で確認してください。

## 実機で確かめる順序

1. 本体ラベルと画面サイズを読み、PC に接続した機器と照合します。USB 名が `M5stack` や `USB Serial` だけのこともあります。[メーカーの接続手順](https://docs.m5stack.com/en/core/StickC-Plus)を参照してください。
2. 現在のファームの復元手段と、残したい設定のバックアップを確保します。Flash のコピーには個人設定が含まれる場合があります。Git 管理外の非公開の場所に置きます。
3. 機種が確定してから Arduino IDE で `examples/WristClock/WristClock.ino` を開き、機種とポートを選択して書き込みます。書き込みで現在のアプリは置き換わります。
4. 時刻を 23:59 に合わせ、00:00 になること、消灯からの復帰で時刻が進むことを確認します。ストップウォッチを動かした状態で時計に戻り、後から計測が続いているかも見ます。
5. 向きを反転し、フレーズ帳の日本語の端が切れないか確認します。USB を外して電池の持ちを測るときは、画面を点ける頻度も記録します。
