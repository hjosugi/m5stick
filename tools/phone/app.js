"use strict";

const el = id => document.getElementById(id);
const panel = document.querySelector("fieldset");
let link = null;
let busy = false;
let sending = false;
let radio = null;
let forecast = null;

function status(text, error=false) {
  el("result").textContent = text;
  el("result").classList.toggle("error", error);
}
function render() {
  el("state").textContent = link ? "Plus2 接続中" : "未接続";
  el("connect").textContent = link ? "切断" : "USB で接続";
  el("connect").disabled = busy || sending || !navigator.usb;
  el("bluetooth").disabled = busy || sending || !!link || !navigator.bluetooth;
  if (link) el("bleResult").textContent = "Bluetooth を使うには USB を切断してください。";
  panel.disabled = busy || !link;
  panel.hidden = !link;
  el("available").hidden = !link;
  if (link) {
    const available = ["時刻", link.weather && "天気", link.inbox && "メモ・番号"].filter(Boolean);
    el("available").textContent = available.join("、") + "を送れます。";
  }
  el("usbWeather").hidden = !!link && !link.weather;
  el("usbNote").hidden = el("usbNumber").hidden = !!link && !link.inbox;
  if (el("result").closest("[hidden]")) el("connect").parentElement.after(el("result"));
}
async function disconnect(keepDraft = false) {
  const old = link;
  link = null;
  forecast?.abort();
  if (old && navigator.bluetooth) el("bleResult").textContent = "時計で受信画面を開いてください。";
  el("digits").value = "";
  if (!keepDraft) el("note").value = "";
  render();
  if (old) await old.close().catch(() => {});
}
async function timed(action) {
  let timer;
  try {
    return await Promise.race([action, new Promise((_, reject) => {
      timer = setTimeout(() => reject(Error("時計から応答がありません。接続を確認してください")), 7000);
    })]);
  } finally {
    clearTimeout(timer);
  }
}
function bind(id, action) {
  el(id).onclick = async () => {
    if (busy) return;
    busy = true;
    const anchor = id === "connect" ? el(id).parentElement : el(id);
    anchor.after(el("result"));
    status("処理中です");
    render();
    try {
      await action();
    } catch (e) {
      status(e.name === "NotFoundError" ? "機器の選択を取り消しました" :
        e instanceof DOMException ? "USB に接続できません。ケーブルと使用状況を確認してください" : e.message, true);
    } finally {
      busy = false;
      render();
      el("result").scrollIntoView({block:"nearest"});
    }
  };
}
async function send(cmd, expected) {
  let reply;
  const port = link;
  if (!port) throw Error("USB が外れました。接続し直してください。");
  try {
    reply = await timed(port.request(cmd));
    if (port !== link) throw Error("USB が外れました。接続し直してください。");
    if (reply === "WC ERROR" && cmd.startsWith("WX ")) {
      link.weather = false;
      throw Error("時計の天気機能を確認してください。時刻合わせは引き続き使えます。");
    }
    if (reply === "WC ERROR") throw Error("時計画面に戻ってからもう一度送ってください。");
    if (!expected.test(reply)) throw Error("時計の応答が想定と異なります。再接続してください");
    return reply;
  } catch (e) {
    if (reply !== "WC ERROR") await disconnect(cmd.startsWith("NOTE "));
    throw e;
  }
}

async function sendPhoneTime(device) {
  const server = await device.gatt.connect();
  const service = await server.getPrimaryService("da0a29a0-82a3-43ad-a118-cf1af3bc54ef");
  const input = await service.getCharacteristic("da0a29a1-82a3-43ad-a118-cf1af3bc54ef");
  if (radio !== device) {
    device.gatt.disconnect();
    throw Error("送信を中止しました");
  }
  const time = new Date(Date.now() + 9*3600*1000).toISOString().slice(11,19);
  await input.writeValueWithResponse(new TextEncoder().encode("WC TIME " + time.replaceAll(":", "")));
  return time;
}

el("bluetooth").onclick = async () => {
  if (busy || sending || link) return;
  const result = el("bleResult");
  sending = true;
  render();
  try {
    result.textContent = "WristClock を選んでください。";
    radio = await navigator.bluetooth.requestDevice({
      filters: [{services: ["da0a29a0-82a3-43ad-a118-cf1af3bc54ef"]}]
    });
    result.textContent = "日本時間を送信中です。";
    const time = await timed(sendPhoneTime(radio));
    result.textContent = time + " を送りました。時計で時刻を確認し、15 秒以内に A で決定、B で取り消します。";
  } catch (e) {
    result.textContent = e.name === "NotFoundError" ? "機器の選択を取り消しました。" :
      "時計の受信画面と Bluetooth を確認し、受信画面を開き直してから再試行してください。";
  } finally {
    radio?.gatt.disconnect();
    radio = null;
    sending = false;
    render();
  }
};
if (!navigator.bluetooth) {
  el("bleResult").textContent = "Web Bluetooth が使えません。Android の Chrome で localhost または HTTPS から開いてください。";
}
bind("connect", async () => {
  if (link) {
    await disconnect();
    return status("切断しました");
  }
  const device = await Plus2.choose();
  status("機種と時計アプリを確認しています");
  try {
    await timed(device.open());
    link = device;
    const missing = [!device.inbox && "メモと番号には通知", !device.weather && "天気には天気機能"].filter(Boolean);
    status(missing.length ? missing.join("、") + "が必要です。" : "時計に送る項目を選んでください");
  } catch (e) {
    await device.close().catch(() => {});
    throw e;
  }
});
bind("sync", async () => {
  const date = new Date(Date.now() + 9*3600*1000);
  const time = date.toISOString().slice(11,19);
  const reply = await send("TIME " + time.replaceAll(":", ""), /^WC TIME (RTC|RAM) \d+$/);
  const seconds = date.getUTCHours()*3600 + date.getUTCMinutes()*60 + date.getUTCSeconds();
  if ((Number(reply.split(" ")[3]) - seconds + 86400) % 86400 > 1) throw Error("時計の時刻を確認してください");
  status("日本時間 " + time + " に合わせました");
});
bind("weather", async () => {
  status("東京の天気を取得しています");
  const url = "https://api.open-meteo.com/v1/forecast?latitude=35.68&longitude=139.76&timeformat=unixtime" +
              "&current=temperature_2m,relative_humidity_2m,weather_code";
  let data;
  forecast = new AbortController();
  const timeout = setTimeout(() => forecast?.abort(), 8000);
  try {
    const res = await fetch(url, {credentials:"omit",referrerPolicy:"no-referrer",signal:forecast.signal});
    if (!res.ok) throw Error();
    data = await res.json();
  } catch {
    if (!link) throw Error("USB が外れました。接続し直してください。");
    throw Error("天気を取得できません。インターネット接続を確認してください");
  } finally {
    clearTimeout(timeout);
    forecast = null;
  }
  await send(tokyoPacket(data, Math.floor(Date.now()/1000)), /^WC WX OK$/);
  status("東京の天気を送りました。時計の「天気・気温」（Weather）で確認できます");
});
bind("send", async () => {
  await send(phoneNote(el("note").value), /^WC INBOX [1-4]$/);
  el("note").value = "";
  status("メモを送りました。消灯中はまず点灯し、時計で B → A を押してください");
});
bind("number", async () => {
  const digits = el("digits").value;
  if (!/^[0-9]{4,8}$/.test(digits)) throw Error("半角数字を 4〜8 桁入力してください");
  el("digits").value = "";
  await send("CODE " + digits, /^WC INBOX [1-4]$/);
  status("番号を送りました。消灯中はまず点灯し、時計で B → A を押してください");
});
if (navigator.usb) {
  navigator.usb.addEventListener("disconnect", event => {
    if (event.device === link?.device) {
      disconnect();
      status("USB が外れました。接続し直してください。", true);
    }
  });
} else {
  status("WebUSB が使えません。Android の対応ブラウザーで localhost または HTTPS から開いてください", true);
}
window.addEventListener("pagehide", () => {
  radio?.gatt.disconnect();
  radio = null;
  disconnect();
});
render();
