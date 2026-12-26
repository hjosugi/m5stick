# 東京の天気、室温、スマホ通知をどう使い分けるか

**最初は追加購入なしで、東京の屋外の気温と傾きを試せます。** 室内と屋外の温度差を見たいときは ENV IV を 1 台足すのがおすすめです。机に置く場合はセンサーを本体から離し、手首や充電中の熱が測定に影響しないようにします。

## 今の WristClock で試せるもの

| 知りたいこと | 用意するもの | 測定や更新のしくみ |
| --- | --- | --- |
| 東京は寒いか、雨か | PC と USB | [設定アプリ](companion.md)で東京を選択。PC が [Open-Meteo](https://open-meteo.com/en/docs) の屋外の推定値を 15 分間隔で取得。元の時刻から 1 時間たつと更新を促す |
| 今いる部屋の温度と湿度 | [Unit ENV IV](https://docs.m5stack.com/en/unit/Unit_ENV-IV) と Grove ケーブル | 電源を切って Grove に接続。「室温・湿度」で A を押すと SHT40 を 1 回読む。PC 不要。BMP280 の気圧表示は拡張案 |
| 面が水平に近いか | IMU 搭載の Stick | 「傾き」で静止時の加速度を使う。水平な机と垂直な壁で試す。精密測定用の水準器には使わない |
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

PC と USB で連携する機能に加えて、[Android のブラウザーから USB で手動送信する試作](phone.md)があります。外出時に PC なしで使う場合は、次のように Bluetooth Low Energy（BLE）を使う方法があります。

| 端末 | 最初の目標 | 必要な実装と制約 |
| --- | --- | --- |
| iPhone | 電話や予定の新着を種類別に表示 | [Apple Notification Center Service](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleNotificationCenterServiceSpecification/Specification/Specification.html) と [Espressif の ANCS 例](https://github.com/espressif/esp-idf/tree/master/examples/bluetooth/nimble/ble_ancs) を参照。通知の共有許可が必要。切断時は古い項目を消し、再接続で購読し直す |
| Android | 選んだアプリの通知だけを腕に送る | スマホ側で通知アクセスを許可し、対象をパッケージ名で限定。[Companion Device Manager](https://developer.android.com/develop/connectivity/bluetooth/companion-device-pairing) で機器を選び、別途 BLE 接続とデータ転送を実装する |
| どちらも | 出発までの分数、次に曲がる向き、天気の更新 | スマホで予定や経路を処理し、時計には短い値と有効期限だけを渡す。移動履歴や予定の件名は既定で送らない |

通知を腕に出すと周囲からも見えます。[Apple の通知設計ガイド](https://developer.apple.com/design/human-interface-guidelines/notifications)を参考に、最初は件数だけを見せ、詳細は装着者の操作で開きます。ペアリング済みの相手だけに接続し、解除と履歴消去を両方の端末でできるようにします。

**確認コードの自動転送には依存しない設計です。** [Android 15 の通知保護](https://developer.android.com/about/versions/15/behavior-changes-all#otp-redaction)では、信頼されていない通知リスナーにワンタイムパスワードが渡らない場合があります。現行版で試せるのは、[自分で入力した番号の一時表示](companion.md#確認用の番号を短時間だけ表示する)です。実際の認証では送信元のアプリで内容を確認してください。
