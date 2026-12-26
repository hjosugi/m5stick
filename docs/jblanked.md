# JBlanked の作品を腕時計に応用する

[JBlanked の公開リポジトリ](https://github.com/jblanked?tab=repositories)から、短時間で情報を読む使い方や小画面の操作を選びました。下表の右列はこのプロジェクトで考えた応用です。元のファームや素材は同梱していません。

## Picoware を動かしたいとき

[Picoware の対応機種](https://github.com/jblanked/Picoware#supported-boards)には Cardputer ADV、Cardputer Zero、PicoCalc、Flipper Zero、Waveshare の 2.06 インチ腕時計などが載っています。2026-12-26 に確認した一覧で StickC 系と StickS3 は見つかりませんでした。ESP32 搭載というだけで、別機種のファームを流用することはできません。

**両方のファームを試すなら Waveshare の S3 版**が候補です。[ESP32-S3-Touch-AMOLED-2.06](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06) は 410×502 のタッチ画面、マイク2個、8 MB PSRAM、32 MB Flash を搭載。[Muse の機種別手順](https://github.com/meta/muse-gadget-sdk/blob/main/esp32/devices/waveshare-s3-206.md)では上側の BOOT が録音、下側の PWR が補助ボタンです。RTC、振動モーター、IMU、TF カードはこの Muse 設定では未統合です。C6 版はピンとメモリが違うため、`s3-206` 用イメージは使えません。

## 作品から何を取り入れるか

| 元の作品 | 注目した機能 | 腕元で使うなら |
| --- | --- | --- |
| [Picoware](https://github.com/jblanked/Picoware) | アプリ一覧、通知、エージェント | 時計を起点に、A と B でよく使う機能へ直接移動する。残りは一覧にまとめる |
| [FlipLibrary](https://github.com/jblanked/FlipLibrary) | 辞書、短い知識 | 英語を1つだけ出し、A で日本語に切り替える。[WristClock に実装済み](watch.md) |
| [FlipWeather](https://github.com/jblanked/FlipWeather) | 現在地と天気 | 自宅の最寄り地点を事前指定し、傘が要る時間帯と更新時刻を出す。GPS 追加を省ける |
| [FlipGemini](https://github.com/jblanked/FlipGemini) | 小画面での AI チャット | 音声で質問して短い回答を読む操作に置き換える。元のアプリは Flipper Zero 用チャットで、Muse の機能とは独立 |
| [FlipperHTTP](https://github.com/jblanked/FlipperHTTP) / [FlipperHTTP-App](https://github.com/jblanked/FlipperHTTP-App) | 複数アプリから使える通信処理と設定 | Wi-Fi 接続、期限切れ、再試行の処理を共通にする。M5Stick なら内蔵 Wi-Fi から始められる |
| [FlipSocial](https://github.com/jblanked/FlipSocial) | 短い投稿のやり取り | 外では未読件数だけ表示し、本人が押したときに本文を開く |
| [cardputer](https://github.com/jblanked/cardputer) / [PicoDuo](https://github.com/jblanked/PicoDuo) | 機器ごとの入出力と画面の扱い | キーボードのある端末と2ボタン端末の違いを入力処理で吸収する |
| [FlipWorld](https://github.com/jblanked/FlipWorld) / [Free-Roam](https://github.com/jblanked/Free-Roam) / [PicoGTA](https://github.com/jblanked/PicoGTA) | 小型機向けの移動、描画、ゲームの状態管理 | 自作の地図で短い散歩ゲームを作る。まず1画面、オフライン、2方向の移動で試す |
| [awesome-pico-calc](https://github.com/jblanked/awesome-pico-calc) / [awesome-busybar](https://github.com/jblanked/awesome-busybar) | 機種ごとの資料集 | 対象機種、必要な部品、確認できた範囲を一緒に載せる |

## 小さい画面に合わせる

初代 StickC の横向き画面は 160×80 です。幅16ドットの日本語なら計算上は10文字、左右に余白を置くと9文字が目安です。操作説明を下、現在の状態を上、読みたい情報を中央に置くと、同じ画面で時刻と単語を切り替えられます。

[WristClock の操作](../examples/WristClock/Watch.h)は PC 上で時刻を進めてテストできます。機能を追加するときは、消灯から復帰する最初の操作で意図せず送信や計測開始が起きないことも試してください。
