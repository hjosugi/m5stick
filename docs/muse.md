# M5Stick で Muse と時計を使う

**初めに機種を確認します。** [Meta 公式 SDK](https://github.com/meta/muse-gadget-sdk/tree/09963075c537b223af5fca84a35e59fd831d0272/esp32) に StickS3 と StickC Plus2 のボード設定があります。初代 StickC、Plus、Plus SE は 4 MB Flash で、この2つの設定が使う 8 MB の配置とは合いません。手持ちの 4 MB 機で文字起こしを試すには、[Arduino の時計](watch.md)と [USB 音声メモ](usb.md)を使えます。

## 話す場所で機器を選ぶ

| 場所と目的 | まず試す構成 | 操作と制約 |
| --- | --- | --- |
| PC の前で日本語のメモを取る | 手持ちの StickC / Plus と [USB 音声メモ](usb.md) | A 長押しで録音。認識は PC 内で行い、結果は PC の端末に出る |
| 外出先で手首から質問する | StickS3 と 2.4 GHz のテザリング | 前面ボタンで送信。音声で返事を聞く場合は通話を有効にする |
| 机で近くから話す | [CoreS3](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/devices/README.md#L624-L635) または [Stack-Chan](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/devices/m5stack-stackchan.md) | 内蔵マイクで試す。CoreS3 は PWR 長押し、Stack-Chan は画面のマイクからも操作できる |
| 離れた場所から呼びかける | [reSpeaker XVF3800 と XIAO ESP32-S3](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/devices/seeed-respeaker-xvf3800.md) | 実験的対応。XIAO 搭載版、XMOS の 16 kHz I²S スレーブ版ファーム、音を出すにはスピーカーが必要。待ち受けは USB で有効化する。エコー除去経路が未検証のため通話は半二重 |

認識精度や集音距離はこのプロジェクトでは比較していません。候補を比べるときは同じ短い質問を各距離で繰り返し、呼びかけを検出した回数と質問が正しく伝わった回数を分けて記録すると、改善すべき箇所が分かります。

## 使う前に知っておくこと

- 前面ボタンを押して話し、離して送ります。通常の音声メモには文字で回答が返ります。`MUSE_CJK=1` は日本語などの字幕の**フォント**を加えます。認識精度やサービス側の言語対応は別です。
- 返事も音声で聞く場合は実験的な通話機能 `MUSE_CALLS=1` を使います。短押しで通話開始・終了、長押しで音声メモです。内蔵スピーカーのある StickS3 が向いています。Plus2 は受動ブザーを使うため小音量です。
- 「Hey Muse」は標準で無効です。[公式の説明](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/README.md)には Watcher と BOX-3 の実績があります。StickS3、Plus2 での検出率と電池持ちは未確認です。常時待受はマイクの消費電力も増えるため、以下の検証では使っていません。
- 録音の送信と AI の応答にはネットワークと Muse のサービスが必要です。内蔵マイクだけでオフラインの日本語文字起こしが完結する構成ではありません。

## Wi-Fi と初回設定

1. [セットアップ手順と機種ごとの制約](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/devices/README.md)を読み、既存ファームのバックアップと復元手段を用意します。StickS3 の出荷時 UiFlow2 は USB シリアルが見えないことがあります。Plus2 は CH9102 経由で公式スクリプトが 230400 baud を使います。
2. [SDK の利用条件](https://gadgets.muse.ai/sdk-terms)を確認し、自分の [SDK トークン](https://gadgets.muse.ai/settings/sdk-tokens)を用意します。以下のビルド検証ではトークンを使いません。自分の機器への導入後は公式手順に従い、端末の USB コンソールから設定できます。トークン入りのバイナリやバックアップ、設定ファイルを共有しないでください。
3. 対応ファームを導入したら、スマホの Muse アプリで Settings → Devices → Developer mode → Allow community devices を有効にします。Devices → Add Device から自分の機器を選び、本体の確認表示に従います。
4. 接続先には 2.4 GHz Wi-Fi を選びます。外出先ではテザリング側も確認します。PC の Wi-Fi 接続、M5Stick の Wi-Fi 接続、Muse のアカウントとのペアリングはそれぞれ別です。USB ケーブルを挿しただけで PC の接続設定は移りません。
5. 前面ボタンを押して短い質問を送り、字幕が返ることを確認します。テスト用の音声にも個人情報は入れません。

[公式 Web フラッシャーの機種表](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/web-flasher/boards.json)には StickS3 が `303a:1001`、Plus2 が `1a86:55d4` とあります。他の機種にも同じ ID があります。`0403:6001` は FTDI の USB シリアルで、初代・Plus・Plus SE を見分ける情報には足りません。

## ファームのビルドと容量

2026-12-26、ESP-IDF v6.0.3 と Muse SDK [09963075](https://github.com/meta/muse-gadget-sdk/commit/09963075c537b223af5fca84a35e59fd831d0272) を使い、トークンなしでビルドしました。数値は `muse-gadget.bin` のバイト数です。[標準の 8 MB 用パーティション表](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/partitions_muse_8mb.csv)では、更新用にアプリ領域が2つあり、**1つの上限は 4,063,232 バイト**です。

| 設定 | StickS3 | Plus2 | ビルド結果 |
| --- | ---: | ---: | --- |
| 日本語字幕 | 3,608,576 | 3,608,576 | 成功 |
| アプリ | 3,018,752 | 2,953,216 | 成功 |
| アプリ ＋ 通話 | 3,018,752 | 3,018,752 | 成功 |
| アプリ ＋ 日本語字幕 | 4,198,400 | 4,198,400 | 135,168 バイト超過。書き込み不可 |
| アプリ ＋ 日本語字幕、サイズ最適化版 | 3,936,256 | 3,870,720 | 成功。残り 124 KiB / 188 KiB |
| アプリ ＋ 通話 ＋ 日本語字幕、サイズ最適化版 | 4,001,792 | 3,936,256 | 成功。残り 60 KiB / 124 KiB |

[Waveshare S3 2.06](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/devices/waveshare-s3-206.md) も、32 MB の Flash に対して標準のアプリ領域は1面 4 MiB です。アプリ・通話・日本語字幕の同時有効化で標準設定は 69,632 バイト超過し、サイズ最適化版は 4,001,792 バイトで収まりました。

ビルド成功はコンパイル・リンクとパーティション検査の通過までです。起動後の空きメモリ、音声の遅延、日本語字幕の描画、通話の安定性は実機で確認する必要があります。

### 公式設定を再現する

[公式の手順](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/README.md)に沿って ESP-IDF v6.0.3 を有効にします。次の例では `m5stick` の隣に新しく SDK を取得します。ボードごとに依存関係を再生成するので、同一 SDK では1つずつビルドします。

```sh
git clone https://github.com/meta/muse-gadget-sdk.git ../muse-gadget-sdk
git -C ../muse-gadget-sdk switch --detach 09963075c537b223af5fca84a35e59fd831d0272
(
  cd ../muse-gadget-sdk/esp32
  export MUSE_SDK_TOKEN_FRAGMENT=''
  MUSE_CJK=1 tools/muse/board.sh build sticks3
  MUSE_APPS=1 tools/muse/board.sh build plus2
  MUSE_CALLS=1 MUSE_APPS=1 tools/muse/board.sh build sticks3
)
```

末尾の機種は `sticks3` または `plus2` を選びます。公式スクリプトはオプションの環境変数が空でなければ有効と判定するため、無効にするときは `0` を指定せず変数を解除します。

### 日本語字幕、時計アプリ、通話を一緒に入れる

[build-muse.sh](../build-muse.sh) はこの組み合わせを試すための実験用スクリプトです。上記と同じ SDK のコミットと ESP-IDF を使います。公式の `sdkconfig.defaults` は速度優先で、フォントとアプリ実行環境を一緒に足すと容量を超えました。そこで以下の2点を **ビルドごとに新しく作るコピーだけ** で変更しています。

1. コンパイラを `CONFIG_COMPILER_OPTIMIZATION_SIZE=y`（`-Os`）に変更。
2. `-Os` で [接続失敗時のメッセージ](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/components/muse/muse_chat_session.cpp#L1477) に `-Werror=format-truncation` が出たため、ホスト名を含む表示文の組み立てに `strlcpy` と `strlcat` を使用。警告設定・接続処理・署名・パーティション表はそのままです。

```sh
# m5stick の直下で、対象の1行を実行
MUSE_CALLS=1 bash build-muse.sh ../muse-gadget-sdk sticks3
MUSE_CALLS=1 bash build-muse.sh ../muse-gadget-sdk plus2
MUSE_CALLS=1 bash build-muse.sh ../muse-gadget-sdk s3-206
```

通話が要らないときは先頭の `MUSE_CALLS=1` を省きます。このスクリプトはトークンを指定せず、`build/` 以下の新しいディレクトリでコンパイルして終了します。実行ごとに数百 MB の空きが必要です。端末には書き込みません。速度や音の途切れ方に影響する可能性があるため、実機では通常の字幕版から試すことをおすすめします。

### 時計アプリを作る

[サンプル](../examples/jst-clock.c)は、[Muse Apps API 1.5](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/components/muse_apps/sdk/README.md) で動く WebAssembly です。Arduino の時計とは別に、Muse ファームの上で動きます。

```sh
make muse-test SDK=../muse-gadget-sdk
```

Clang（wasm32）、wasm-ld、Python 3、Node.js が必要です。SDK の `build.py` が提供する検査に加え、Node.js でモジュールを実行し、日時未同期、日本時間の日付と曜日、うるう日、年越し、復帰時の更新、録音・思考・発話・エラー表示、側面ボタンの終了を模擬します。SDK は信頼できる上記の版を指定してください。

本体で試すには、アプリ対応版の Muse を導入してメニューの Run apps を有効にします。PC 側の Python に `pyserial` を用意し、対象ポートを確認してから以下を実行します。USB 経由で時計アプリを一時実行するコマンドです。

```sh
python3 ../muse-gadget-sdk/esp32/tools/muse/app.py --port "${PORT:?対象ポートを設定}" build/jst-clock.wasm
```

- 時刻未同期なら `--:--`、同期後は UTC に9時間を足して日本時間の日付・曜日・時刻を表示します。画面が復帰したときと接続が変わったときにも表示を更新します。独立 RTC からの読み取りはしていません。
- 前面ボタンはファームの録音操作に渡します。時計は録音中などの状態を英語で示します。側面ボタンで終了して通常の Muse 画面に戻ります。時計アプリ自体は会話本文を読まず、録音データも保持しません。
- 8 MB 版の[標準配置](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/components/muse_apps/AGENTS.md)にはアプリ保存領域がありません。再起動後は再度読み込んでください。常時表示や自動起動は行いません。

## Watch Settings から通知元と都市を選ぶ

[Watch Settings](../examples/watch-settings.c) は Muse 用の小さな設定アプリです。**PC と、Run apps を有効にした Muse 端末**を使います。設定に使う端末は長方形の画面で、2 ボタンまたはタッチ入力が必要です。実際に通知や天気を受け取るのは [WristClock](watch.md) です。同時に使う場合は別の 2 台を接続します。設定だけなら時計をつながずに保存できます。

1. [PC の設定アプリ](companion.md)を用意します。リポジトリ直下で `make muse-settings-test SDK=../muse-gadget-sdk` を実行します。配布ファイルを使う場合は `watch-settings.wasm` を `build/watch-settings.wasm` に置きます。
2. `make settings` で「Muse から取り込む」を開き、対象の Muse 端末の USB ポートを選びます。「Watch Settings を一時起動」で、他のアプリが動いていないことを USB で確認してからこのファイルだけを送ります。通常の Muse アプリの画面を開いたままなら先に閉じます。
3. **A または画面の左半分**で値を切り替え、**B または右半分**で次の項目へ進みます。起動時は東京、全通知オフです。Weather で都市または Off を選び、Build、Calendar、Slack、Discord をそれぞれ On または Off にします。
4. Send to PC で A または左を押し、Ready のままにします。PC の **選択内容を確認** で都市と 4 アプリ分の選択が画面に入ります。それ以外に PC で追加した通知元は残ります。変更した後はもう一度 Send to PC で確定します。
5. 内容を確認し、PC 側で **設定を保存**します。連携中なら一度停止して開始し直します。USB を開くとリセットされる機種では取り込みができない場合があります。

コマンドで一時起動する場合は [公式ツール](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/tools/muse/app.py) も使えます。先に環境変数 `MUSE_PORT` に対象のポート名を指定します。

```sh
.local/voice/bin/python ../muse-gadget-sdk/esp32/tools/muse/app.py --port "${MUSE_PORT:?Muse のポートを指定}" build/watch-settings.wasm
```

PC は [SDK の USB コマンド](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/components/muse_apps/muse_apps.c) で実行中のアプリ名を確認し、Watch Settings のログにある都市番号と 4 項目の選択を読みます。アプリ名は本人確認には使えません。自分で用意した端末とアプリだけを接続してください。アプリは会話の読み取り権限を要求しません。確定操作を省く自動設定、時計の無線設定、ファームの書き換えは行いません。

WebAssembly の検査、ボタンとタッチの模擬操作、設定の転送と取り込みを PC でテストしています。実機のタッチ位置や USB 接続中の挙動は未確認です。

### Muse の音声で候補を選ぶ

音声は実験的な入力方法です。録音ボタンと、もう 1 つのボタンまたはタッチ入力を持つ端末で使えます。通常の操作で声を送ることはありません。

1. Send to PC の次の **Voice input** で A を押します。「Hold A to talk」が出たら A を押しながら 1 項目だけ話し、少し待って離します。音声は通常の Muse の音声メモとしてサービスに送られます。個人情報や確認番号は話さないでください。
2. 15 都市の名前、例えば「東京」「京都の天気」、または「天気オフ」と話せます。通知元は「ビルドをオン」「カレンダーオフ」「Slack をオン」「ディスコードをオフ」のように指定します。
3. 画面に出た候補を **A で採用、B で取消** します。タッチ画面では左で採用、右で取消です。「Try again」が出たら A で再試行、B で戻ります。採用後も Send to PC と PC での確認・保存が必要です。

[SDK の録音中の字幕](https://github.com/meta/muse-gadget-sdk/blob/09963075c537b223af5fca84a35e59fd831d0272/esp32/components/muse/muse_voice.c#L1325-L1332)を 100 ms 間隔で確認し、録音中に最後に取得できた短い字幕と定型句が一致したときだけ候補にします。字幕は途中で変わる場合があります。字幕が届かない端末ではボタンやタッチを使ってください。アプリは会話履歴を開かず、字幕や Muse の返答を設定ログに書きません。送信する設定は従来と同じ 5 項目です。WebAssembly 上で模擬字幕を使い、取消、録音失敗、長すぎる入力、候補の確定を検査しました。音声認識と端末の録音ボタンの動作は実機未確認です。
