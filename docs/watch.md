# 腕時計とアプリ一覧

[WristClock](../examples/WristClock/WristClock.ino) は Wi-Fi や Bluetooth の設定なしで使える Arduino スケッチです。マイクを使うのは [USB 音声メモ](usb.md) の録音中だけです。[天気と通知](companion.md)は PC から USB で受け取ります。

![初代 StickC の表示見本。時計、日英フレーズ、アプリ一覧を PC で描画](watch-160.png)

## 操作

前面が A、側面が B です。長押しは 0.75 秒です。時計で A を押すと「通知」「天気・気温」「日英フレーズ」「電池残量」「傾き」「室温・湿度」「時刻合わせ」「画面反転」「時計に戻る」を選べます。

| 画面 | A を押す | B を押す | 長押し |
| --- | --- | --- | --- |
| 時計 | アプリ一覧を開く | 通知を開く | A で時刻合わせ、B で上下反転 |
| アプリ一覧 | 選んだ項目を開く | 次の項目へ | どちらでも時計に戻る |
| 通知 | 1 件を開く | 次の通知へ。最後で時計に戻る | A で選択中の通知を削除、B で時計に戻る |
| 時刻合わせ | 時 → 分 → 00 秒で確定 | 数字を 1 つ進める | A で取消、B で早送り |
| 日英フレーズ | 英語と日本語を切り替える | 次の表現へ | どちらでも時計に戻る |
| 室温・湿度 | 外付け ENV IV を 1 回読む | 時計に戻る | どちらでも時計に戻る |
| 天気・気温、電池残量、傾き | 時計に戻る | 時計に戻る | 同じ |

![電池残量、USB マイク待機、録音中の見本](usb-160.png)

### 時計の表示と消灯

- 15 秒操作がないとバックライトが消えます。最初のボタン操作は再点灯にだけ使います。時刻合わせの途中なら変更を破棄し、フレーズ帳からは時計に戻ります。新着通知が時計画面に届くと再点灯し、件数を表示します。
- `--:--` は未設定です。時刻合わせをすると、認識できた RTC には時分秒だけを書きます。RTC はローカル時刻として扱い、日付とタイムゾーンは変更しません。別のファームが UTC を保存していた場合は時差に注意してください。
- 秒数の右のパーセントは電池残量の目安です。電圧が取れない場合は残量を省略します。[USB ツール](usb.md)でも電池残量を確認し、PC の時刻を設定できます。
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

出力は `build/watch-160.png`、`build/watch-240.png`、`build/usb-160.png`、`build/usb-240.png`、`build/inbox-160.png`、`build/inbox-240.png`、`build/sensors-160.png`、`build/sensors-240.png` です。液晶の発色、明るさ、ボタンの感触は実機で確認してください。

## 実機で確かめる順序

1. 本体ラベルと画面サイズを読み、PC に接続した機器と照合します。USB 名が `M5stack` や `USB Serial` だけのこともあります。[メーカーの接続手順](https://docs.m5stack.com/en/core/StickC-Plus)を参照してください。
2. 現在のファームの復元手段と、残したい設定のバックアップを確保します。Flash のコピーには個人設定が含まれる場合があります。Git 管理外の非公開の場所に置きます。
3. 機種が確定してから Arduino IDE で `examples/WristClock/WristClock.ino` を開き、機種とポートを選択して書き込みます。書き込みで現在のアプリは置き換わります。別のアプリと起動領域を切り替えている場合は、起動時の照合や復元手順を確認するまで通常の書き込みを行わないでください。
4. 時刻を 23:59 に合わせ、00:00 になること、消灯からの復帰で時刻が進むことを確認します。A で一覧を開き、B で選択して A で開けるかも確認します。
5. 向きを反転し、フレーズ帳の日本語の端が切れないか確認します。USB を外して電池の持ちを測るときは、画面を点ける頻度も記録します。
