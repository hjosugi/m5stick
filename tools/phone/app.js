"use strict";

const el = id => document.getElementById(id);
const panel = document.querySelector("fieldset");
let link = null;
let busy = false;

function status(text, error=false) {
  el("result").textContent = text;
  el("result").classList.toggle("error", error);
}
function render() {
  el("state").textContent = link ? "Plus2 接続中" : "未接続";
  el("connect").textContent = link ? "切断" : "時計に接続";
  el("connect").disabled = busy || !navigator.usb;
  panel.disabled = busy || !link;
}
async function disconnect() {
  const old = link;
  link = null;
  el("digits").value = "";
  el("note").value = "";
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
    }
  };
}
async function send(cmd, expected) {
  try {
    const reply = await timed(link.request(cmd));
    if (!expected.test(reply)) throw Error("時計の応答が想定と異なります。再接続してください");
    return reply;
  } catch (e) {
    await disconnect();
    throw e;
  }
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
    status("時計に送る項目を選んでください");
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
  try {
    const res = await fetch(url, {credentials:"omit",referrerPolicy:"no-referrer",signal:AbortSignal.timeout(8000)});
    if (!res.ok) throw Error();
    data = await res.json();
  } catch {
    throw Error("天気を取得できません。インターネット接続を確認してください");
  }
  await send(tokyoPacket(data, Math.floor(Date.now()/1000)), /^WC WX OK$/);
  status("東京の天気を送りました。時計の「天気・気温」で確認できます");
});
bind("send", async () => {
  await send(phoneNote(el("note").value), /^WC INBOX [1-4]$/);
  el("note").value = "";
  status("メモを送りました。時計で B → A を押してください");
});
bind("number", async () => {
  const digits = el("digits").value;
  el("digits").value = "";
  if (!/^[0-9]{4,8}$/.test(digits)) throw Error("半角数字を 4〜8 桁入力してください");
  await send("CODE " + digits, /^WC INBOX [1-4]$/);
  status("番号を送りました。時計で B → A を押してください");
});
if (navigator.usb) {
  navigator.usb.addEventListener("disconnect", event => {
    if (event.device === link?.device) {
      disconnect();
      status("USB が外れました", true);
    }
  });
} else {
  status("WebUSB が使えません。Android の対応ブラウザーで localhost または HTTPS から開いてください", true);
}
window.addEventListener("pagehide", disconnect);
render();
