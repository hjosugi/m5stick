# 腕時計のセンサーを選ぶ

**最初は追加購入なしで、東京の屋外の気温と傾きを試せます。** 室内と屋外の温度差を見たいときは ENV IV を 1 台足すのがおすすめです。机に置く場合はセンサーを本体から離し、手首や充電中の熱が測定に影響しないようにします。

## 本体だけで使う

[管理メニュー](watch.md)の番号で個別に選びます。IMU は加速度・角速度を測る部品です。IMU のない Plus SE では、回転は手動にして、下の 4、7、8、10、11 を外します。センサーを読めない場合は測定値を更新せず、読めない旨を表示します。

| 番号 | 用途 | 腕での操作と注意点 |
| --- | --- | --- |
| 4 | 傾き | 静止中の画面と水平面の角度。水平は 0 度、垂直は 90 度。大きく動いている間は数値を隠す |
| 6 | [音声メモ](usb.md) | PC が待機を要求してから A 長押しの間だけ USB 転送。単独のアプリ一覧には出ない |
| 7 | 歩数 | 起動後の推定歩数。A で停止・再開、A 長押しでゼロ、B で時計へ。歩数は再起動でリセット。手を振るだけでも増える場合がある |
| 8 | 手首を上げて点灯 | 消灯後に一度文字盤を横や下に向け、上向きに戻す。机に置いたままでは点灯しない。表示設定の「手首点灯 / Raise」 で切り替える |
| 9 | 音量計 | 画面を開いている間だけマイクの振幅を上限に対する％で表示。dB への校正はしていない。音を保存・転送しない。A または B で停止 |
| 10 | 加速度・角速度 | A で X/Y/Z の加速度（1000 mg が 1 g）、角速度（度/秒）、IMU チップ温度を順に表示。チップ温度には本体の発熱も含まれる。未対応の値は表示しない |
| 11 | 傾き迷路 | 本体を傾けて丸を右下の四角まで運ぶ。A で最初に戻り、B で終了 |

![歩数、傾き迷路、音量計の表示見本](extras-240.png)

消灯中に加速度を読み続けるのは歩数または手首点灯を有効にした場合だけです。省電力を優先するなら両方外し、自動回転は「点灯時だけ」にします。自動回転は [M5StickC の回転例](https://zenn.dev/terrierscript/articles/2020-07-09-m5stick-c-imu-lcd-rotation)を参考に、加速度の X 成分で横画面の上下を決めます。連続 4 回安定するまで反転しません。必要な間は約 40 ms ごとに読み、終了時は M5Unified の sleep を要求します。機種によっては読み取りの停止だけです。実機で軸の向き、歩数の誤差、装着時の誤点灯、電流を確認してください。

## 外付けセンサーと PC の情報

| 知りたいこと | 用意するもの | 測定や更新のしくみ |
| --- | --- | --- |
| 東京は寒いか、雨か | PC と USB | [設定アプリ](companion.md)で東京を選択。PC が [Open-Meteo](https://open-meteo.com/en/docs) の屋外の推定値を 15 分間隔で取得。元の時刻から 1 時間たつと更新を促す |
| 今いる部屋の温度と湿度 | [Unit ENV IV](https://docs.m5stack.com/en/unit/Unit_ENV-IV) と Grove ケーブル | 電源を切って Grove に接続。「室温・湿度」で A を押すと SHT40 を 1 回読む。PC 不要。管理メニューは 5 番 |
| 今いる場所の気圧 | 同じ ENV IV | 12 番「気圧」で A を押すと [BMP280](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf) を 1 回読む。海面更正なしの hPa 値。温湿度とは別に選べる |
| PC のどのアプリに新着があるか | Linux PC と USB | 許可したアプリの名前と新着の有無を受信。通知本文は転送しない。受信履歴は最大 4 件、5 分で消える |

![見本の値。左から屋外、室内、傾き](sensors-160.png)

[StickC Plus2 の仕様とピン配置](https://docs.m5stack.com/en/core/StickC-Plus2)では外部の HY2.0-4P ポートは 1 個で、信号線は G32 と G33 です。まず電源を切ってユニット 1 個を接続し、公式の単体サンプルで応答を確認します。I²C 機器を増やす際はアドレス、電源、消費電流を確認します。同じポートの UART との同時使用は想定していません。Wi-Fi や画面の常時点灯を足す場合は電池の持ちも測ってください。

## センサーを追加して作れるもの

以下は追加のプログラムが必要です。最初は 1 種類だけを読み、故障や切断時は値を消す形にすると切り分けやすくなります。

| 使い道 | ユニット | 最初の試し方 |
| --- | --- | --- |
| 換気前後の CO₂ の変化 | [CO2](https://docs.m5stack.com/en/unit/Unit_CO2) | 机の固定位置で SCD40 の値と測定時刻を記録する。手に持ち、息を吹きかけた状態は避ける |
| 夜は画面を暗くする | [DLight](https://docs.m5stack.com/en/unit/Unit_DLight) | BH1750 の照度を読み、明るくする境界と暗くする境界を分けてちらつきを抑える |
| 手を近づけて画面を点灯 | [ToF4M](https://docs.m5stack.com/en/unit/Unit_ToF4M) | 距離が数回続けて近いときだけ点灯。反射が弱い場合や遮蔽物でも試す |
| 机にいる間だけ表示 | [TMOS PIR](https://docs.m5stack.com/en/unit/Unit_TMOS_PIR) | 人の存在と動きの変化を調べ、離席直後に消えないようにする |
| 散歩の速度や時刻 | [GPS v1.1](https://docs.m5stack.com/en/unit/Unit_GPS_v1.1) | UART で測位状態を確認し、現在の速度だけを表示。経路の保存は初期状態でオフにする |
| 机のタグで仕事と外出を切り替える | [RFID2](https://docs.m5stack.com/en/unit/Unit_RFID2) | 自分の目印用タグに表示設定を対応付ける。解錠や認証には使わない |
| コーヒー豆の残量 | [Weight-I2C](https://docs.m5stack.com/en/unit/Unit_Weight-I2C) とロードセル | 空容器でゼロを合わせ、既知の重さで校正してから残量を出す |
| 機器の表面温度の分布 | [Thermal2](https://docs.m5stack.com/en/unit/Unit_Thermal2) | MLX90640 の熱画像を縮小して表示し、色の範囲と最高温度を併記する |
| 植木鉢の乾き具合 | [Watering](https://docs.m5stack.com/en/unit/Unit_Watering) | まず土が乾いた時と水やり後の値を比較する。最初の版は表示だけにする |

## スマホと直接つなぐ場合の設計案

[Android のブラウザー](phone.md)から BLE で日本時間を送信できます。通知や天気など、以下の BLE 連携は今後の候補です。

| 端末 | 最初の目標 | 必要な実装と制約 |
| --- | --- | --- |
| Android | 天気やメモも手動送信 | [Chrome の Web Bluetooth](https://developer.chrome.com/docs/capabilities/bluetooth) から時計の GATT サービスに書き込む。対応ブラウザー、HTTPS または localhost、利用者による機器選択が必要 |
| iPhone | 電話や予定の新着を種類別に表示 | [Apple Notification Center Service](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleNotificationCenterServiceSpecification/Specification/Specification.html) と [Espressif の ANCS 例](https://github.com/espressif/esp-idf/tree/master/examples/bluetooth/nimble/ble_ancs) を参照。通知の共有許可が必要。切断時は古い項目を消し、再接続で購読し直す |
| Android | 選んだアプリの通知だけを腕に送る | スマホ側の専用アプリに通知アクセスを許可し、[NotificationListenerService](https://developer.android.com/reference/android/service/notification/NotificationListenerService) で対象をパッケージ名で限定。[Companion Device Manager](https://developer.android.com/develop/connectivity/bluetooth/companion-device-pairing) で機器を選び、別途 BLE 接続とデータ転送を実装する |
| どちらも | 出発までの分数、次に曲がる向き、天気の更新 | スマホで予定や経路を処理し、時計には短い値と有効期限だけを渡す。移動履歴や予定の件名は既定で送らない |

### StickC Plus での BLE の容量

表示設定とセンサーを追加する前の時計をコピーして、BLE の初期化、GATT サーバー、サービス 1 個、読み書き用の特性 1 個と広告開始を加えた場合のビルド結果です。アプリの値の受け渡し、ペアリング、再接続、スマホ側の実装を含みません。

| 構成 | アプリ本体（バイト） | 静的 RAM（バイト） |
| --- | ---: | ---: |
| 試作時の時計 | 692,016 | 31,120 |
| M5Stack ESP32 3.3.8 付属 BLE | 1,494,832 | 50,216 |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) 2.6.0 | 1,007,376 | 44,844 |

[現在の比較](watch.md#容量の比較)はスマホ時刻も含みます。この試作では NimBLE の方が 487,456 バイト小さくなりました。接続後の空きメモリと電池持ちは未測定です。

### 通知を扱う場合

通知を腕に出すと周囲からも見えます。[Apple の通知設計ガイド](https://developer.apple.com/design/human-interface-guidelines/notifications)を参考に、最初は件数だけを見せ、詳細は装着者の操作で開きます。ペアリング済みの相手だけに接続し、解除と履歴消去を両方の端末でできるようにします。

**確認コードの自動転送には依存しない設計です。** [Android 15 の通知保護](https://developer.android.com/about/versions/15/behavior-changes-all#otp-redaction)では、信頼されていない通知リスナーにワンタイムパスワードが渡らない場合があります。現行版で試せるのは、[自分で入力した番号の一時表示](companion.md#確認用の番号を短時間だけ表示する)です。実際の認証では送信元のアプリで内容を確認してください。
