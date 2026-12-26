#include <M5Unified.h>
#include <esp_timer.h>
#include "Face.h"
#include "Usb.h"
#include "Voice.h"

Watch watch;
M5Canvas face(&M5.Display);
bool useRtc = false;
uint64_t repeatAt = 0;
uint64_t refreshAt = 0;
uint64_t batteryAt = 0;
UsbLine usb;
bool waitForRelease = false;

uint64_t nowMs() { return esp_timer_get_time() / 1000; }

bool readRtc() {
  m5::rtc_time_t t;
  if (!M5.Rtc.isEnabled() || M5.Rtc.getVoltLow() || !M5.Rtc.getTime(&t) ||
      t.hours < 0 || t.hours > 23 || t.minutes < 0 || t.minutes > 59 ||
      t.seconds < 0 || t.seconds > 59) return false;
  watch.sync(t.hours * 3600 + t.minutes * 60 + t.seconds, nowMs());
  return true;
}

void saveTime(unsigned seconds) {
  useRtc = false;
  if (!M5.Rtc.isEnabled()) return;
  const m5::rtc_time_t t(seconds / 3600, seconds / 60 % 60, seconds % 60);
  if (M5.Rtc.getRtcInstancePtr()->setDateTime(nullptr, &t)) useRtc = readRtc();
}

void handle(Watch::Key key, uint64_t now) {
  const bool waking = watch.dark;
  if (watch.press(key, now)) saveTime(watch.seconds(now));
  if (waking && useRtc) useRtc = readRtc();
  refreshAt = 0;
}

void battery() {
  watch.battery = M5.Power.getBatteryVoltage() > 0 ? M5.Power.getBatteryLevel() : -1;
  batteryAt = nowMs() + 10000;
}

const char* boardName() {
  switch (M5.getBoard()) {
    case m5::board_t::board_M5StickC: return "StickC";
    case m5::board_t::board_M5StickCPlus: return "StickCPlus";
    case m5::board_t::board_M5StickCPlus2: return "StickCPlus2";
    case m5::board_t::board_M5StickS3: return "StickS3";
    default: return "unknown";
  }
}

void command(const char* line) {
  const int seconds = UsbLine::seconds(line);
  const bool timer = !strcmp(line, "WC VOICE TIMER");
  if (!strcmp(line, "WC STATUS")) {
    battery();
    Serial.printf("WC STATUS %s %s %d %d\n", boardName(), useRtc ? "RTC" : "RAM",
                  watch.valid ? int(watch.seconds(nowMs())) : -1, watch.battery);
  } else if (seconds >= 0 && watch.mode == Watch::Clock) {
    watch.wake(nowMs());
    watch.sync(seconds, nowMs());
    saveTime(seconds);
    Serial.printf("WC TIME %s %u\n", useRtc ? "RTC" : "RAM", watch.seconds(nowMs()));
    refreshAt = 0;
  } else if ((timer || !strcmp(line, "WC VOICE")) && M5.Mic.isEnabled() &&
             M5.BtnA.isReleased() && M5.BtnB.isReleased() && watch.armVoice(nowMs(), timer)) {
    Serial.println("WC READY");
    refreshAt = 0;
  } else if (watch.propose(UsbLine::timerSeconds(line), nowMs())) {
    // A press already in progress must not confirm a newly displayed time.
    waitForRelease = true;
    Serial.printf("WC CONFIRM %u\n", watch.proposed);
    refreshAt = 0;
  } else if (!strcmp(line, "WC CANCEL") && watch.awaitingInput()) {
    watch.mode = Watch::Clock;
    refreshAt = 0;
  } else {
    Serial.println("WC ERROR");
  }
}

bool cancelled() {
  if (M5.BtnB.isPressed()) return true;
  // A host may cancel while waiting for a frame (e.g. Ctrl-C).
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    const char* line = usb.feed(Serial.read());
    if (line && !strcmp(line, "WC CANCEL")) return true;
  }
  return false;
}

// Only entered from a fresh physical hold after the USB prompt is visible.
void recordVoice() {
  using V = VoiceEncoder;
  V encoder;
  static int16_t pcm[3][V::samples];
  uint8_t data[V::bytes];
  unsigned frames = 0;
  const uint64_t start = nowMs();
  bool ok = M5.Mic.begin();
  if (ok) Serial.println("WC REC");
  // M5Unified takes two asynchronous requests. Queuing a third means the
  // oldest is complete. Never transmit a block after detecting release.
  for (unsigned i = 0; ok && frames < V::limit; ++i) {
    M5.update();
    if (cancelled()) { ok = false; break; }
    if (!M5.BtnA.isHolding() || nowMs() - start >= 10000 ||
        (watch.deadline && nowMs() >= watch.deadline)) break;
    ok = M5.Mic.record(pcm[i % 3], V::samples, V::rate);
    if (!ok || i < 2) continue;
    M5.update();
    if (cancelled()) { ok = false; break; }
    if (!M5.BtnA.isHolding()) break;
    encoder.encode(pcm[(i - 2) % 3], data);
    Serial.printf("D %u %u\n", frames, unsigned(V::crc(data)));
    ok = Serial.write(data, sizeof data) == sizeof data;
    ++frames;
  }
  const uint64_t drainUntil = nowMs() + 250;
  while (M5.Mic.isRecording() && nowMs() < drainUntil) delay(1);
  if (M5.Mic.isRecording()) ok = false;
  M5.Mic.end();
  memset(pcm, 0, sizeof pcm);
  if (ok && frames) Serial.printf("WC END %u\n", frames);
  else Serial.println("WC CANCEL");
  waitForRelease = true;
  watch.finishVoice(ok && frames, nowMs());
  refreshAt = 0;
}

void setup() {
  auto cfg = M5.config();
  cfg.internal_imu = false;
  cfg.internal_mic = true;  // Configure pins only. recordVoice starts the mic.
  cfg.internal_spk = false;
  M5.begin(cfg);
  Serial.begin(115200);
  M5.BtnA.setHoldThresh(750);
  M5.BtnB.setHoldThresh(750);
  M5.Display.setRotation(1);
  M5.Display.setBrightness(72);
  face.setColorDepth(8);
  if (!face.createSprite(M5.Display.width(), M5.Display.height())) {
    M5.Display.println("Display buffer error");
    for (;;) delay(1000);
  }
  useRtc = readRtc();
}

void loop() {
  M5.update();
  const uint64_t now = nowMs();
  const bool wasDark = watch.dark;
  const bool wasFlipped = watch.flipped;
  const bool awaiting = watch.awaitingInput();
  if (waitForRelease) {
    waitForRelease = M5.BtnA.isPressed() || M5.BtnB.isPressed();
  } else if (M5.BtnA.wasClicked()) handle(Watch::TapA, now);
  else if (M5.BtnA.wasHold()) handle(Watch::HoldA, now);
  else if (M5.BtnB.wasClicked()) handle(Watch::TapB, now);
  else if (M5.BtnB.wasHold()) {
    handle(Watch::HoldB, now);
    repeatAt = now + 300;
  } else if (watch.editing() && M5.BtnB.isHolding() && now >= repeatAt) {
    handle(Watch::HoldB, now);
    repeatAt = now + 120;
  }
  watch.idle(now);
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    if (const char* line = usb.feed(Serial.read())) command(line);
  }
  if (awaiting && !watch.awaitingInput() && watch.mode != Watch::Recording) {
    if (watch.mode == Watch::Timer) Serial.printf("WC START %u\n", watch.proposed);
    else Serial.println("WC CANCEL");
  }
  if (wasFlipped != watch.flipped) M5.Display.setRotation(watch.flipped ? 3 : 1);
  if (watch.dark) {
    if (!wasDark) M5.Display.setBrightness(0);
  } else if (wasDark || now >= refreshAt) {
    if (now >= batteryAt) battery();
    renderFace(face, watch, useRtc, nowMs());
    face.pushSprite(0, 0);
    if (wasDark) M5.Display.setBrightness(72);
    refreshAt = now + 200;
  }
  if (watch.mode == Watch::Recording) recordVoice();
  delay(15);
}
