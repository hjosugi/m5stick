"use strict";

// USB CDC ACM on the 1a86:55d4 adapter. Do not pulse DTR or RTS.
class Plus2 {
  constructor(device) {
    this.device = device;
  }
  static async choose() {
    return new Plus2(await navigator.usb.requestDevice({
      filters: [{vendorId: 0x1a86, productId: 0x55d4}]
    }));
  }
  async open() {
    const usb = this.device;
    await usb.open();
    if (!usb.configuration) await usb.selectConfiguration(1);
    const interfaces = usb.configuration.interfaces;
    const control = interfaces.find(i => i.alternate.interfaceClass === 2 &&
                                          i.alternate.interfaceSubclass === 2);
    const data = interfaces.find(i => i.alternate.interfaceClass === 10);
    if (!control || !data) throw Error("Plus2 の USB 端子を確認できません");
    const endpoint = direction => data.alternate.endpoints.find(
      ep => ep.direction === direction && ep.type === "bulk");
    this.rx = endpoint("in");
    this.tx = endpoint("out");
    if (!this.rx || !this.tx) throw Error("USB の通信先がありません");
    await usb.claimInterface(control.interfaceNumber);
    await usb.claimInterface(data.interfaceNumber);
    // SET_LINE_CODING, 115200 baud, one stop bit, no parity, 8 data bits.
    const coding = await usb.controlTransferOut({
      requestType:"class", recipient:"interface", request:0x20, value:0,
      index:control.interfaceNumber
    }, Uint8Array.of(0, 194, 1, 0, 0, 0, 8));
    if (coding.status !== "ok" || coding.bytesWritten !== 7) throw Error("USB の初期設定に失敗しました");
    // Wait for boot before sending the first query. Never send content until
    // both the model and the current app protocol have replied.
    await new Promise(resolve => setTimeout(resolve, 1500));
    const status = await this.request("STATUS", true);
    if (!/^WC STATUS StickCPlus2 (RTC|RAM) (-?\d+) (-?\d+)$/.test(status)) {
      throw Error("Plus2 の時計を起動してください");
    }
    const features = await this.request("FEATURES");
    if (features === "WC ERROR") {
      // The original USB firmware had no capability query.
      const inbox = await this.request("INBOX");
      if (inbox !== "WC ERROR" && !/^WC INBOX [0-4]$/.test(inbox))
        throw Error("時計の機能を確認できません");
      this.inbox = inbox !== "WC ERROR";
      this.weather = true;
    } else {
      const match = /^WC FEATURES ([01]) ([01])$/.exec(features);
      if (!match) throw Error("時計の機能を確認できません");
      this.inbox = match[1] === "1";
      this.weather = match[2] === "1";
    }
  }
  async close() {
    if (this.device.opened) await this.device.close();
  }
  async request(cmd, boot = false) {
    const bytes = new TextEncoder().encode("WC " + cmd + "\n");
    const sent = await this.device.transferOut(this.tx.endpointNumber, bytes);
    if (sent.status !== "ok" || sent.bytesWritten !== bytes.length) throw Error("USB 送信に失敗しました");
    let line = "";
    for (let i=0; i<128; i++) {
      const packet = await this.device.transferIn(this.rx.endpointNumber, this.rx.packetSize);
      if (packet.status !== "ok") break;
      line += new TextDecoder().decode(packet.data);
      const lines = line.split("\n");
      line = lines.pop();
      for (const entry of lines) {
        const text = entry.trim();
        if (text.startsWith("WC ") && (!boot || text.startsWith("WC STATUS "))) return text;
      }
    }
    throw Error("時計からの返信を確認できません");
  }
}

function phoneNote(text) {
  const normalized = text.normalize("NFKC").trim();
  let width = 0;
  for (const char of normalized) {
    if (!/^[ -~\u3000-\u30ff\u4e00-\u9fff\uff01-\uff5e]$/u.test(char)) {
      throw Error("絵文字など、時計で使えない文字が含まれています");
    }
    width += char.charCodeAt(0) < 128 ? 1 : 2;
  }
  if (!width) throw Error("メモを入力してください");
  if (width > 18) throw Error("半角 " + (width - 18) + " 文字分短くしてください");
  const hex = Array.from(new TextEncoder().encode(normalized), n => n.toString(16).padStart(2,"0")).join("");
  return "NOTE 50686f6e65 " + hex;
}

function tokyoPacket(data, now) {
  const v = data.current, units = data.current_units;
  const sky = [[0,1],[2,3],[45,48],[51,53,55,56,57,61,63,65,66,67,80,81,82],
               [71,73,75,77,85,86],[95,96,99]].findIndex(group => group.includes(v?.weather_code));
  const age = now - v?.time;
  if (sky < 0 || units?.time !== "unixtime" || units.temperature_2m !== "°C" ||
      units.relative_humidity_2m !== "%" || !Number.isInteger(v.time) || age < 0 || age >= 3600 ||
      !Number.isFinite(v.temperature_2m) || v.temperature_2m < -90 || v.temperature_2m > 65 ||
      !Number.isInteger(v.relative_humidity_2m) || v.relative_humidity_2m < 0 || v.relative_humidity_2m > 100) {
    throw Error("天気の時刻や値を確認できません");
  }
  return ["WX", "Tokyo", Math.round(v.temperature_2m*10), v.relative_humidity_2m, sky, age].join(" ");
}
