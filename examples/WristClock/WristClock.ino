#include <M5Unified.h>
#include <esp_timer.h>
#include <Preferences.h>
#include "Face.h"
#include "Usb.h"
#if WC_BLE
#include "PhoneTime.h"
PhoneReceiver phone;
#endif
#if WC_VOICE
#include "Voice.h"
#endif

Watch watch;
M5Canvas face(&M5.Display);
bool useRtc = false;
uint64_t repeatAt = 0;
uint64_t refreshAt = 0;
uint64_t batteryAt = 0;
UsbLine usb;
bool waitForRelease = false;
Preferences settings;
bool storageReady = false;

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
  const bool saving = watch.mode == Watch::DisplayMenu && key == Watch::HoldA;
  const uint32_t before = watch.display.packed();
  if (watch.press(key, now)) saveTime(watch.seconds(now));
  if (before != watch.display.packed() || (watch.saveFailed && saving)) {
    if (!storageReady) storageReady = settings.begin("wristclock", false);
    watch.saveFailed = !storageReady || settings.putUInt("display", watch.display.packed()) != 4;
  }
  if (waking && useRtc) useRtc = readRtc();
  refreshAt = 0;
}

void battery() {
  watch.millivolts = M5.Power.getBatteryVoltage();
  watch.battery = watch.millivolts > 0 ? M5.Power.getBatteryLevel() : -1;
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
  if (!strcmp(line, "WC STATUS")) {
    battery();
    Serial.printf("WC STATUS %s %s %d %d\n", boardName(), useRtc ? "RTC" : "RAM",
                  watch.valid ? int(watch.seconds(nowMs())) : -1, watch.battery);
  } else if (!strcmp(line, "WC FEATURES")) {
    Serial.printf("WC FEATURES %d %d\n", WC_INBOX, WC_WEATHER);
  } else if (WC_WEATHER && watch.weather.update(line, nowMs())) {
    Serial.println("WC WX OK");
    refreshAt = 0;
#if WC_INBOX
  } else if (!strcmp(line, "WC INBOX")) {
    Serial.printf("WC INBOX %u\n", watch.inbox.count);
  } else if (watch.notify(line, nowMs())) {
    // Never echo the content of a notification, including temporary numbers.
    Serial.printf("WC INBOX %u\n", watch.inbox.count);
    if (watch.mode == Watch::Notices) waitForRelease = true;
    refreshAt = 0;
#endif
  } else if (seconds >= 0 && watch.mode == Watch::Clock) {
    watch.wake(nowMs());
    watch.sync(seconds, nowMs());
    saveTime(seconds);
    Serial.printf("WC TIME %s %u\n", useRtc ? "RTC" : "RAM", watch.seconds(nowMs()));
    refreshAt = 0;
  } else if (WC_VOICE && !strcmp(line, "WC VOICE") && M5.Mic.isEnabled() &&
             M5.BtnA.isReleased() && M5.BtnB.isReleased() && watch.armVoice(nowMs())) {
    Serial.println("WC READY");
    refreshAt = 0;
  } else if (WC_VOICE && !strcmp(line, "WC CANCEL") && watch.mode == Watch::Voice) {
    watch.mode = Watch::Clock;
    refreshAt = 0;
  } else {
    Serial.println("WC ERROR");
  }
}

#if WC_VOICE
bool cancelled() {
  if (M5.BtnB.isPressed()) return true;
  // A host may cancel while waiting for a frame (e.g. Ctrl-C).
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    const char* line = usb.feed(Serial.read());
    if (line) {
      const bool cancel = !strcmp(line, "WC CANCEL");
      usb.clear();
      if (cancel) return true;
    }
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
    if (!M5.BtnA.isHolding() || nowMs() - start >= 10000) break;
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
  watch.mode = Watch::Clock;
  watch.wake(nowMs());
  refreshAt = 0;
}
#endif

#if WC_ROOM
// Optional ENV IV on the external Grove port. Only touch it on explicit A.
void measureRoom() {
  watch.readRoom = false;
  watch.attempted = true;
  watch.room = {};
  auto& bus = M5.Ex_I2C;
  if (!bus.begin() || !bus.start(0x44, false, 100000)) return;
  bool sent = bus.write(uint8_t(0xfd));
  if (!bus.stop() || !sent) return;
  delay(10);
  if (!bus.start(0x44, true, 100000)) return;
  uint8_t buf[6];
  const bool read = bus.read(buf, sizeof buf, true);
  if (bus.stop() && read) watch.room.sample(buf);
}
#endif

#if WC_PRESSURE
void measurePressure() {
  watch.readPressure = false;
  watch.attempted = true;
  watch.pressure = 0;
  auto& bus = M5.Ex_I2C;
  constexpr uint8_t address = 0x76;
  uint8_t cal[24], data[6], status;
  if (!bus.begin() || bus.readRegister8(address, 0xd0, 100000) != 0x58 ||
      !bus.readRegister(address, 0x88, cal, sizeof cal, 100000) ||
      !bus.writeRegister8(address, 0xf4, 0x25, 100000)) return; // forced, oversampling x1
  delay(10);
  if (bus.readRegister(address, 0xf3, &status, 1, 100000) && !(status & 9) &&
      bus.readRegister(address, 0xf7, data, sizeof data, 100000))
    watch.pressure = pressureHpa(cal, data);
}
#endif

void pollImu(uint64_t now) {
  static uint64_t next = 0;
  static bool ready = false, active = false;
  if (!watch.needsImu(now)) {
    if (active) {
      if (ready && M5.Imu.sleep()) ready = false;
      active = false;
      watch.missingImu();
      next = 0;
    }
    return;
  }
  active = true;
  if (now < next) return;
  if (!ready) ready = M5.Imu.begin(&M5.In_I2C, M5.getBoard());
  next = now + (ready ? 40 : 2000);
  if (!ready) { watch.missingImu(); return; }
  const auto mask = M5.Imu.update();
  if (!(mask & m5::IMU_Class::sensor_mask_accel)) { watch.missingImu(); return; }
  const auto& data = M5.Imu.getImuData();
  const bool dark = watch.dark;
  watch.feedAccel(data.accel.x, data.accel.y, data.accel.z, now);
  if (dark && !watch.dark && useRtc) useRtc = readRtc();
  if (WC_MOTION && watch.mode == Watch::MotionData) {
    watch.gyroValid = mask & m5::IMU_Class::sensor_mask_gyro;
    for (int i = 0; i < 3; ++i) watch.gyro[i] = data.gyro.value[i];
    if (watch.page != 2 || !M5.Imu.getTemp(&watch.temperature)) watch.temperature = NAN;
  }
}

#if WC_SOUND
// Only this local meter uses the buffer. Never pass it to the USB recorder.
void pollSound(uint64_t now) {
  static int16_t samples[320];
  static bool pending = false;
  static uint64_t requested = 0;
  if (watch.mode != Watch::Sound) {
    if (pending) {
      M5.Mic.end();
      memset(samples, 0, sizeof samples);
      pending = false;
    }
    return;
  }
  if (pending) {
    if (now < requested + 40) return;
    if (M5.Mic.isRecording()) {
      if (now < requested + 500) return;
      M5.Mic.end();
      watch.sound = -2;
    } else watch.sound = soundPeak(samples, 320);
    memset(samples, 0, sizeof samples);
    pending = false;
  }
  if (watch.sound == -2) return;
  requested = now;
  pending = M5.Mic.isEnabled() && M5.Mic.record(samples, 320, 16000);
  if (!pending) { M5.Mic.end(); watch.sound = -2; }
}
#endif

void setup() {
  auto cfg = M5.config();
  cfg.internal_imu = false;
  cfg.internal_mic = WC_VOICE || WC_SOUND;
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
  storageReady = settings.begin("wristclock", false);
  if (storageReady) {
    const uint32_t saved = settings.getUInt("display", watch.display.packed());
    watch.display = DisplayOptions::restore(saved);
    if (saved != watch.display.packed()) settings.remove("display");
  }
  watch.wake(nowMs());
  watch.startOrientation(nowMs());
}

void loop() {
  M5.update();
  const uint64_t now = nowMs();
  const bool wasDark = watch.dark;
  const bool wasFlipped = watch.flipped;
  const bool awaiting = watch.mode == Watch::Voice;
  const auto previous = watch.mode;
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
  if (previous != watch.mode) refreshAt = 0;
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    if (const char* line = usb.feed(Serial.read())) {
      command(line);
      usb.clear();
    }
  }
  if (WC_VOICE && awaiting && watch.mode != Watch::Voice && watch.mode != Watch::Recording)
    Serial.println("WC CANCEL");
#if WC_BLE
  if (watch.mode == Watch::PhoneTime) {
    if (previous != Watch::PhoneTime && !phone.begin()) {
      phone.end();
      watch.proposal = -2;
    }
    if (watch.offerTime(phone.received(), now)) refreshAt = 0;
  } else if (previous == Watch::PhoneTime) phone.end();
#endif
#if WC_ROOM
  if (watch.readRoom && watch.mode == Watch::Room) measureRoom();
#endif
#if WC_PRESSURE
  if (watch.readPressure && watch.mode == Watch::Pressure) measurePressure();
#endif
#if WC_SOUND
  pollSound(now);
#endif
  pollImu(now);
  if (wasFlipped != watch.flipped) {
    M5.Display.setRotation(watch.flipped ? 3 : 1);
    refreshAt = 0;
  }
  if (watch.dark) {
    if (!wasDark) M5.Display.setBrightness(0);
  } else if (wasDark || now >= refreshAt) {
    if (now >= batteryAt || (previous != watch.mode && watch.mode == Watch::Battery)) battery();
    renderFace(face, watch, useRtc, nowMs());
    face.pushSprite(0, 0);
    if (wasDark) M5.Display.setBrightness(72);
    refreshAt = now + (watch.mode == Watch::MazeGame || watch.mode == Watch::Sound ? 80 : 200);
  }
#if WC_VOICE
  if (watch.mode == Watch::Recording) recordVoice();
#endif
  delay(15);
}
