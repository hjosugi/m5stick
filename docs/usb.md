# USB で時刻を合わせ、日本語の音声メモを取る

[WristClock](watch.md) を入れた Stick と PC をデータ通信対応の USB ケーブルで接続します。時刻合わせもマイクも Wi-Fi 設定は不要です。4 MB の StickC や Plus でも、文字起こしを PC 側に任せられます。`make manage` で構成する場合は、録音に「音声メモ」を選びます。時計と電池残量の表示はすべての構成で使えます。

![PC 上の表示見本。電池残量、マイク待機、録音中の順](usb-240.png)

**BugC などの台座は電源を切って外してから試してください。** [StickC Plus のマイクのクロック](https://docs.m5stack.com/en/core/StickC-Plus#microphone-mic-spm1423)と [BugChecker の台座通信用 SDA](https://github.com/hjosugi/m5bugc/blob/0703b0d/firmware/BugChecker/BugChecker.ino#L14-L17) は GPIO 0 を共用します。元のアプリを残す場合は書き換えず、下の `ports` と PC 上のテストだけを使えます。

## 準備とポートの確認

以下はリポジトリのルートから Linux、Python 3.13、uv で実行する例です。USB ツールにファームを書き込む機能はありません。

```sh
uv venv --python 3.13 .local/voice
uv pip install --python .local/voice/bin/python pyserial==3.5 audioop-lts==0.2.2 dbus-next==0.2.3
.local/voice/bin/python tools/watch.py ports
```

`ports` は USB ID に基づく候補です。シリアルポートは開きません。見分けづらい場合は対象のケーブルだけを抜き差しして一覧の変化を確認します。別の機種が同じ ID を使う場合もあります。

ここからは **WristClock を書き込み済みのポートだけ** を指定してください。接続時に本体が再起動する USB アダプターもあります。再起動すると通知と天気、 RAM の時刻が失われます。シリアルモニターを閉じ、本体を時計画面に戻してください。

```sh
# ポートは確認したものに置き換える
PORT=/dev/ttyUSB0
.local/voice/bin/python tools/watch.py --port "$PORT" status
.local/voice/bin/python tools/watch.py --port "$PORT" sync
```

音量計を選んだ場合もマイクのピンを使うので台座から外します。音量計の測定中は USB 録音を開始できません。

`status` は機種、時刻の保存先、時分秒、電池残量の目安を返します。`sync` は PC のローカル時刻を使います。日本時間で合わせる場合は PC のタイムゾーンを確認するか、コマンドの先頭に `TZ=Asia/Tokyo` を付けてください。RTC が使える機種では時分秒を書き込んで読み返し、日付は変更しません。`RAM` と出た場合は再起動後に合わせ直します。

### Plus2 で接続直後にエラーが出る場合

手元の StickC Plus2 では USB ポートを開くと再起動し、起動中に送った複数の状態確認にまとめて応答しました。旧版のツールでは、時刻が合っても確認エラーが出たり、録音待機に入っても PC にエラーが出たりします。最新版の [watch.py](../tools/watch.py) は遅れて届いた状態応答だけを読み飛ばします。この修正のために本体を書き直す必要はありません。

2026-12-26 に 旧版 `32605cd` の Plus2 実機で 3 回連続の時刻合わせ、再起動後の RTC 時刻と電池残量の取得、音声メモの待機・取消を確認しました。

## 1 回だけ録音する

保存先を指定して実行します。既存ファイルは上書きしません。

```sh
.local/voice/bin/python tools/watch.py --port "$PORT" voice --wav .local/memo.wav
```

1. 本体に `READY` が出たら、15 秒以内に前面の A を長押しします。待機中はマイクを開始しません。
2. `REC` が出てから話します。ボタンを離すと終了します。長さは最大 10 秒です。
3. 取り消す場合は側面の B を押します。途中まで届いた音声はこのツールでは保存しません。すでに送った分は PC に届いています。

本体の Flash に音声は書き込みません。録音中のデータは USB を通って PC に流れるので、信頼できる PC で使ってください。WAV には周囲の音声も含まれます。公開せず、不要になったら削除してください。

## 日本語を PC で文字起こしする

[多言語版 faster-whisper-small](https://huggingface.co/Systran/faster-whisper-small) を置いたディレクトリを指定します。音声を保存しない使い方です。依存パッケージとモデルの初回取得だけネット接続が必要です。すでにモデルがある場合は取得を省き、そのディレクトリを `--model` に渡してください。

```sh
uv pip install --python .local/voice/bin/python faster-whisper==1.2.1
.local/voice/bin/python -c "from huggingface_hub import snapshot_download; snapshot_download('Systran/faster-whisper-small', local_dir='.local/whisper-small')"
HF_HUB_OFFLINE=1 .local/voice/bin/python tools/watch.py --port "$PORT" voice --model .local/whisper-small
```

結果は PC の端末に日本語で出ます。記録を残すときだけ `--wav .local/memo.wav` を追加します。`voice` は文字起こしを表示するだけです。AI に質問して返事を受け取る用途は [Muse](muse.md) を参照してください。

## PC だけで確かめる

```sh
make test
make voice-test PYTHON=.local/voice/bin/python
```

[マイクの実装](../examples/WristClock/WristClock.ino)は 16 kHz、16 bit、モノラルで 40 ms ごとに 640 サンプルを受け取ります。3 本のバッファーを順番に使い、[IMA ADPCM](../examples/WristClock/Voice.h) で 320 バイトに圧縮します。115200 baud の 8N1 では毎秒 11,520 バイトが上限で、フレーム番号と CRC を含めて毎秒約 8,300 バイトを使います。[PC 側](../tools/watch.py)は順番、CRC、終了時の件数を調べ、異常時には音声を破棄します。

テストは本体と同じ C++ エンコーダーを使い、波形の復元、転送量、上限時間、破損、取消、保存先の重複を調べます。2026-12-26 に合成した日本語 3 文を圧縮・復号して [faster-whisper](https://github.com/SYSTRAN/faster-whisper) で内容を確認し、うち 1 文は Linux の仮想シリアルポートでも試しました。実機での集音、転送の安定性、肉声での認識精度は未確認です。
