# M5Stick で作れるもの

「本リポジトリ」はソースとテストを同梱しています。「作例」はリンク先で実装を読めます。「案」は必要な部品・ソフトウェアを整理した段階です。リンク先のバイナリは動作検証していません。

## 外出先で使う

| 使い道 | 向く機種・追加物 | 最初に試すこと |
| --- | --- | --- |
| 腕時計・ストップウォッチ | C、Plus、Plus2、S3 とバンド | 本リポジトリの [WristClock](watch.md)。ボタンだけで時刻を合わせる |
| 旅行のフレーズ帳 | 同上。通信不要 | 本リポジトリの [日英6組](../examples/WristClock/Watch.h)。A で訳を見て B で次へ |
| 授業やイベント用の腕時計 | Plus2 | [ウェアラブル工作のワークショップ](https://github.com/romyaboudarham/M5StickCPlus2-Workshop)と、Plus 向けの[時計の作例](https://github.com/make2explore/M5StickCPlus-SmartWatch)を見比べる |
| 集中タイマー | C 系の RTC、Plus 系のブザー、S3 のスピーカー | 案。25 分後に画面と音で通知する。[RTC](https://github.com/m5stack/M5Unified/blob/master/examples/Basic/Rtc/Rtc.ino) と [ボタン](https://github.com/m5stack/M5Unified/blob/master/examples/Basic/Button/Button.ino)から始める |
| 雨の予報と傘の持ち出し表示 | 全機種と Wi-Fi | 案。家で設定地点の予報を取得し、外出時は降水確率と取得時刻だけを出す。[FlipWeather](jblanked.md) から考えた例 |
| 歩数の目安・手首を上げて点灯 | 加速度センサー搭載機。Plus SE は対象外 | 案。[IMU の作例](https://github.com/m5stack/M5Unified/blob/master/examples/Basic/Imu/Imu.ino)で静止、歩行、腕振りを比べる。歩数は実際に数えた値と照合する |
| 音の大きさを表示する | 内蔵マイク搭載機 | 案。[マイクの作例](https://github.com/m5stack/M5Unified/blob/master/examples/Basic/Microphone/Microphone.ino)で短い区間の振幅を棒にする。録音は保存しない。校正した騒音計の dB 値とは区別する |

## 音声アシスタント

| 使い道 | どこで処理するか | できるところまで |
| --- | --- | --- |
| 日本語で短い質問をする | Plus2 または S3 で録音し、Wi-Fi で Muse へ | [公式の対応版とビルド結果](muse.md)。話しかけるときだけ前面ボタンを押す |
| Muse の待機中に時刻を見る | 対応する Muse ファーム上の WebAssembly | 本リポジトリの [JST Clock](../examples/jst-clock.c)。日付をまたぐ日本時間の変換と録音ボタンの扱いを PC で検査 |
| Hermes と話す | S3 は音声端末。PC・自宅サーバー上のゲートウェイで処理する構成 | [第三者の StickS3 移植](https://github.com/moghalsaif/on-device-hermes-agent)。Muse と別のファーム。公式対応や実機動作は本リポジトリでは未検証 |
| 手元の 4 MB 機で音声メモ | StickC で押している間だけ収音し、PC・スマホで文字起こし | 案。最初は USB で短い音声を転送し、端末には録音中の表示と停止操作を用意する |
| 机のロボットと連携 | 腕側にメニュー、机側に音声と動作 | 案。腕の「タイマー開始」を自分のロボットに通知する。[Stack-Chan の Muse 構成](https://github.com/meta/muse-gadget-sdk/blob/main/esp32/devices/README.md)は別機種向け |

4 MB 機の録音は 16 kHz、16 bit、モノラルなら1秒で32,000バイト、8秒で256,000バイトです。RAM に全録音を残さず、例えば 20 ms ごとに640バイトを送る構成ならバッファを小さくできます。マイクが使えても、日本語の自由発話を単体で認識できるとは限りません。

## 机や家で使う

| 使い道 | 向く機種・追加物 | 作例と小さく試す方法 |
| --- | --- | --- |
| スライド送り | Plus2 と自分の PC | [プレゼン用ブレスレット](https://github.com/DongquanZheng/imu-wearable-presentation-controller)。まずボタンで前後移動、次に腕の動きを足す |
| 自宅の赤外線リモコン | S3 は送受信、C 系は内蔵送信 | [StickS3 の赤外線学習リモコン](https://github.com/WhippedFlunky/IRcito)。自分の照明のオン・オフを2つのボタンに割り当てる |
| 在席表示・会議中ランプ | 全機種と PC | 案。USB で空き・会議中・休憩を送り、予定の件名を出さずに色と文字で知らせる |
| ビルド通知 | 全機種と PC | 案。テストの実行中・成功・失敗を表示し、最後の更新から時間が経てば不明に戻す |
| 傾きで動く迷路 | IMU 搭載機 | 案。1画面の迷路を傾きで進み、前面ボタンで最初に戻す。[小型機向けゲームの参考](jblanked.md) |
| 室温・湿度の記録 | 対応する外付け温湿度センサー | 案。Grove のピンと電源条件を確認し、1分間隔で机の温度を表示する。基板の発熱と室温を混同しない |

新しいスケッチは [M5Unified](https://github.com/m5stack/M5Unified) と [M5GFX](https://github.com/m5stack/M5GFX) から始めると、画面サイズや入出力の違いを切り分けやすくなります。古い機種専用の作例は、元のライブラリ・機種・配線を先に確認してください。
