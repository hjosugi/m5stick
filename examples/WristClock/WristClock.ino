#include <M5Unified.h>
#include <esp_timer.h>
#include "Face.h"

Watch watch;
M5Canvas face(&M5.Display);
bool useRtc = false;
uint64_t repeatAt = 0;
uint64_t refreshAt = 0;

uint64_t nowMs() { return esp_timer_get_time() / 1000; }

bool readRtc() {
  m5::rtc_time_t t;
  if (!M5.Rtc.isEnabled() || M5.Rtc.getVoltLow() || !M5.Rtc.getTime(&t) ||
      t.hours < 0 || t.hours > 23 || t.minutes < 0 || t.minutes > 59 ||
      t.seconds < 0 || t.seconds > 59) return false;
  watch.sync(t.hours * 3600 + t.minutes * 60 + t.seconds, nowMs());
  return true;
}

void handle(Watch::Key key, uint64_t now) {
  const bool waking = watch.dark;
  if (watch.press(key, now) && M5.Rtc.isEnabled()) {
    const m5::rtc_time_t t(watch.hour, watch.minute, 0);
    useRtc = M5.Rtc.getRtcInstancePtr()->setDateTime(nullptr, &t);
  }
  if (waking && useRtc) useRtc = readRtc();
  refreshAt = 0;
}

void setup() {
  auto cfg = M5.config();
  cfg.internal_imu = false;
  cfg.internal_mic = false;
  cfg.internal_spk = false;
  M5.begin(cfg);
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
  if (M5.BtnA.wasClicked()) handle(Watch::TapA, now);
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
  if (wasFlipped != watch.flipped) M5.Display.setRotation(watch.flipped ? 3 : 1);
  if (watch.dark) {
    if (!wasDark) M5.Display.setBrightness(0);
  } else if (now >= refreshAt) {
    renderFace(face, watch, useRtc, nowMs());
    face.pushSprite(0, 0);
    if (wasDark) M5.Display.setBrightness(72);
    refreshAt = now + 200;
  }
  delay(15);
}
