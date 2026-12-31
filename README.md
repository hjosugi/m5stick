# M5Stick を腕時計と音声端末にする

腕に着けた M5Stick で、時刻を読むたびに向きを直したり、使わないアプリを何度も送ったりする手間を減らします。
PC で必要な機能だけを入れ、手元で文字盤や秒の表示、自動回転を変えられます。
外出中は歩数を見たり、スマホから時刻を合わせたりできます。次回は前に選んだ構成から変更できます。

![初期構成の表示見本。左から時計、A で開く一覧、時計から B で開く電池の詳細](docs/default-240.png)

**時計に入れる機能を選ぶには `make manage`** を実行します。初回は時計と電池の詳細が選ばれています。機種を選び、番号でアプリを切り替え、`b` で保存してビルドします。Arduino IDE 用のスケッチだけ作るなら `s` です。本体に書き込む前に[選び方と容量の比較](docs/watch.md#時計に入れる機能を選ぶ)を参照してください。

| やりたいこと | ここから始める |
| --- | --- |
| 手元の StickC を時計にする | [時計・電池・傾き](docs/watch.md)を1つのスケッチで使う。通信もアカウントも不要 |
| 4 MB の StickC で日本語を文字にする | [USB 音声メモ](docs/usb.md)。本体の A を押している間だけ録音し、PC のローカルモデルで文字起こしする |
| 東京の天気やアプリの新着を見る | [設定アプリ](docs/companion.md)で都市と通知元を選ぶ。Linux PC と USB で接続 |
| Muse 側から設定を選ぶ | [Watch Settings](docs/muse.md#watch-settings-から通知元と都市を選ぶ) のボタン・タッチ・音声で候補を選び、PC で確認して保存 |
| Android から時計へ直接送る | [Bluetooth で時刻合わせ、Plus2 の USB で天気やメモ](docs/phone.md) |
| 歩数や音量、室温や気圧を測る | [本体センサーと ENV IV の使い方](docs/sensors.md) |
| PC から時計を合わせる | [USB で時刻と電池を確認する](docs/usb.md)。Wi-Fi 不要 |
| 腕元で話して Muse に質問する | [StickS3 と Plus2 の対応状況・実測サイズ](docs/muse.md)を見て、前面ボタンで録音する |
| Muse を使いながら時刻も見たい | [JST Clock](examples/jst-clock.c) をアプリ対応版の Muse で試す。日本時間の日付・曜日・時刻と録音状態を表示 |
| 次の工作を探す | [機種別の作例とアイデア](docs/projects.md)。天気、通知、ジェスチャー、赤外線など |
| Picoware や FlipLibrary が気になる | [JBlanked の作品から考える使い道](docs/jblanked.md)。移植時の操作や必要な部品も比較 |

## 時計からアプリを開く

`make manage` の **`d`** で時計の初期表示を変更できます。本体では **A で一覧を開き、A を長押し**すると、すぐに表示設定が開きます。A で変更、B で次へ、A 長押しで保存、B 長押しで取り消します。

![文字盤の見本。デジタル、秒を横に並べた表示、針と数字](docs/faces-240.png)

時計で前面の **A** を押し、側面の **B** で選んで **A** で開きます。時計から **B** で初期構成なら電池の詳細、通知を入れた場合は受信箱が開きます。通知元を選ぶまではデスクトップの通知を読みません。

![全部入りの表示見本。左から時計、アプリ一覧の先頭と末尾](docs/watch-240.png)

![PC 上の表示見本。東京の気温と湿度、外付けセンサーの温湿度、傾き](docs/sensors-240.png)

[USB の準備](docs/usb.md#準備とポートの確認)を済ませ、`make settings` で設定画面を開きます。[詳しい手順と画面見本](docs/companion.md)を参照してください。時計のファームと Muse は同時に 1 台では動きません。

## どの機種を腕に着けるか

すでに StickC を持っているなら、まず腕時計化キットだけで試すのがおすすめです。新しく買って Muse で会話したいなら **StickS3（K150）と腕時計化キット（A173）**。スピーカーがあり、机から離れてもボタンを押して話しかけられます。外出先では 2.4 GHz の Wi-Fi やテザリングが必要です。

| 本体とメーカー仕様 | 画面 | Flash / PSRAM | 電池 | 時計・音声に関わる違い | Muse 公式ビルド |
| --- | --- | --- | --- | --- | --- |
| [StickC](https://docs.m5stack.com/en/core/StickC) K016-C | 80×160 | 4 MB / — | 95 mAh | BM8563、マイク、IMU | 専用設定なし |
| [StickC Plus](https://docs.m5stack.com/en/core/StickC-Plus) K016-P | 135×240 | 4 MB / — | 120 mAh | BM8563、マイク、ブザー、IMU | 専用設定なし |
| [StickC Plus SE](https://docs.m5stack.com/en/core/StickC-Plus_SE) K016-P-SE | 135×240 | 4 MB / — | 120 mAh | 半透明オレンジ、BM8563、マイク、ブザー。IMU なし | 専用設定なし |
| [StickC Plus2](https://docs.m5stack.com/en/core/StickC-Plus2) K016-P2 | 135×240 | 8 MB / 2 MB | 200 mAh | BM8563、マイク、ブザー、IMU。音声再生は小音量 | `plus2` |
| [StickS3](https://docs.m5stack.com/en/core/StickS3) K150 | 135×240 | 8 MB / 8 MB | 250 mAh | マイク、1 W スピーカー、IMU、赤外線送受信。独立 RTC は仕様表に記載なし | `sticks3` |

BM8563 は本体の時計用 IC（RTC）です。StickC Plus は [電池持ちの目安と測り方](docs/watch.md#電池持ちの目安)も参照してください。

- [A173](https://shop.m5stack.com/products/watch-accessory-kit-for-m5stick-series) はストラップと固定具のセット。本体は別売りです。国内の掲載額は [A173 が759円](https://www.switch-science.com/products/11176)、[K150 が4,334円](https://www.switch-science.com/products/10921)。合わせて **税込5,093円**、送料別です。
- [K016-H2](https://www.switch-science.com/products/9420) は Plus2 本体とバンドのセット。上記販売店では確認時に売り切れでした。手持ちの Plus2 なら本体を買い直す必要はありません。
- 時計型のケースと大きなタッチ画面を優先するなら [Waveshare ESP32-S3-Touch-AMOLED-2.06](https://www.waveshare.com/product/esp32-s3-touch-amoled-2.06.htm) も候補です。[Picoware](https://github.com/jblanked/Picoware#supported-boards) と [Muse](https://github.com/meta/muse-gadget-sdk/blob/main/esp32/devices/waveshare-s3-206.md) にそれぞれ対応があります。ファームは入れ替えて使います。電池なしの販売形態と C6 版に注意してください。

## 検証範囲

2026-12-26 にソースと販売ページを確認しました。価格や在庫は変動します。Arduino の時計は4つのボード設定でコンパイルし、ボタン操作、通知の失効、センサー値の変換、音声転送を PC でテストしています。日本語の文字起こしには合成音声を使いました。Plus SE は独立したビルド対象に含めていません。Muse はファームのビルドと WebAssembly アプリの検査までです。

**2026-12-31 に StickC Plus 実機を v0.1.0 から更新しました。** 全機能入りのアプリ 1,026,256 バイトを書き込み、起動前にフラッシュ全体の 4 MB を照合しました。再起動後も RTC は PC の日本時間と 1 秒以内の差で、USB から機種・電池残量・通知と天気の対応状況・通知件数を取得できました。

**2026-12-27 に StickC Plus2 実機で v0.1.0 を確認しました。** 720,304 バイトの時計アプリを書き込み、全体を照合しました。BugPilot との起動切り替え、RTC 時刻合わせ、通知の受信と削除、未開封の見本番号が 60 秒で消えること、東京の天気の受信を確認しました。

今回追加した表示設定、IMU を使う機能、音量計、Android の USB・Bluetooth 接続、外付けセンサー、Muse 用アプリと電池持ちは実機未確認です。

本体の USB 名だけでは機種を断定できません。**4 MB 機に Plus2 用のイメージを書かないでください。** どの作例も自動では書き込みません。事前に現在のファームと設定を復元できることを確認してください。
