"use strict";
const byId = id => document.getElementById(id);
const selected = new Set(), apps = new Set();
let saved, active = false, revision = 0;

async function api(action, data = {}) {
  const res = await fetch("/api/" + action, {
    method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(data)
  });
  const result = await res.json();
  if (!res.ok) throw Error(result.error || "処理できませんでした");
  return result;
}
function feedback(message, error = false) {
  byId("feedback").classList.toggle("error", error);
  byId("feedback").textContent = message;
}
function on(id, handler) {
  byId(id).onclick = async event => {
    const button = event.currentTarget;
    button.disabled = true;
    try { await handler(); } catch (e) { feedback(e.message, true); }
    finally { button.disabled = false; }
  };
}
function current() {
  return {city:byId("city").value, apps:[...selected].sort()};
}
function update(changed = true) {
  byId("selected").textContent = selected.size + " 件を選択";
  byId("count").textContent = selected.size ? "INBOX 1/1" : "INBOX";
  byId("preview").textContent = [...selected].at(-1) || "通知なし";
  if (changed) {
    revision++;
    feedback("未保存の変更があります。選択後に「設定を保存」を押してください。");
  }
}
function render() {
  const box = byId("choices");
  box.replaceChildren();
  const query = byId("search").value.trim().toLowerCase();
  for (const name of apps) {
    if (!name.toLowerCase().includes(query) || (byId("only").checked && !selected.has(name))) continue;
    const label = document.createElement("label"), check = document.createElement("input");
    check.type = "checkbox";
    check.checked = selected.has(name);
    check.onchange = () => {
      if (check.checked) selected.add(name); else selected.delete(name);
      update();
      if (byId("only").checked) render();
    };
    label.append(check, document.createTextNode(name));
    box.append(label);
  }
  if (!box.childElementCount) {
    const empty = document.createElement("p");
    empty.textContent = "該当するアプリはありません";
    box.append(empty);
  }
}
function ports(list) {
  for (const id of ["device", "muse"]) {
    const picker = byId(id), last = picker.value;
    picker.replaceChildren(new Option("ポートを選択", ""));
    for (const [name, hint] of Object.entries(list)) {
      picker.add(new Option(name + " · " + hint, name));
    }
    if (Object.hasOwn(list, last)) picker.value = last;
  }
}
function status(info) {
  active = info.active;
  byId("state").textContent = (active ? info.device + "　" : "") + info.message;
  byId("state").classList.toggle("error", info.message.startsWith("接続終了"));
  byId("connect").textContent = active ? "連携を停止" : "連携を開始";
  if (active && info.device) byId("device").value = info.device;
  byId("device").disabled = active;
}
async function init() {
  const data = await api("init");
  ports(data.ports);
  saved = data.profile;
  byId("city").add(new Option("天気を受信しない", ""));
  for (const [value, name] of Object.entries(data.cities)) byId("city").add(new Option(name, value));
  byId("city").value = saved.city;
  for (const name of saved.apps) selected.add(name);
  for (const name of [...selected, ...data.choices]) apps.add(name);
  render();
  update(false);
  status(data);
  feedback("設定はこの PC に保存されます。USB 連携は別に開始できます。");
  byId("city").onchange = () => update();
  byId("search").oninput = render;
  byId("only").onchange = render;
  byId("search").onkeydown = event => {
    if (event.key === "Enter" && !event.isComposing) byId("add").click();
  };
  on("add", () => {
    const name = byId("search").value.trim();
    if (!/^[\p{L}\p{N}_. +\-]{1,64}$/u.test(name)) throw Error("アプリ名を入力してください。文字・数字・空白・.・+・- が使えます。");
    apps.add(name);
    selected.add(name);
    byId("search").value = "";
    byId("only").checked = true;
    render();
    update();
  });
  on("clear", () => { selected.clear(); byId("only").checked = false; render(); update(); });
  on("refresh", async () => { ports((await api("ports")).ports); feedback("USB ポートの一覧を更新しました"); });
  on("save", async () => {
    const before = revision;
    saved = (await api("save", current())).profile;
    if (revision === before) feedback(active ? "保存しました。連携を停止し、再度開始すると反映されます。" : "この PC に設定を保存しました");
  });
  on("connect", async () => {
    if (active) return status(await api("stop"));
    if (!byId("device").value) throw Error("WristClock のポートを選択してください");
    if (saved.city !== current().city || JSON.stringify([...saved.apps].sort()) !== JSON.stringify(current().apps)) {
      throw Error("変更を保存してから連携を開始してください");
    }
    status(await api("start", {device:byId("device").value, profile:current()}));
  });
  function museDevice() {
    const device = byId("muse").value;
    if (!device || byId("device").value === device) throw Error("時計とは別の Muse のポートを選んでください");
    return device;
  }
  on("launch", async () => {
    await api("launch", {device:museDevice()});
    feedback("Watch Settings を起動しました。Muse 側で設定を選んでください。");
  });
  on("import", async () => {
    const {profile} = await api("muse", {device:museDevice()});
    for (const name of ["Build", "Calendar", "Slack", "Discord"]) selected.delete(name);
    for (const name of profile.apps) selected.add(name);
    byId("city").value = profile.city;
    byId("search").value = "";
    byId("only").checked = true;
    render(); update();
    feedback("Muse の候補を取り込みました。都市と通知元を確認して保存してください。");
  });
  setInterval(async () => {
    try { status(await api("status")); }
    catch { byId("state").textContent = "設定ツールとの接続が切れました"; }
  }, 3000);
}
init().catch(e => feedback(e.message, true));
