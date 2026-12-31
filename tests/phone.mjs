import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import vm from "node:vm";

const sandbox = {TextEncoder, TextDecoder, setTimeout:fn=>fn()};
const {Plus2, phoneNote, tokyoPacket} = vm.runInNewContext(
  readFileSync(new URL("../tools/phone/plus2.js", import.meta.url),"utf8") +
  "\n({Plus2, phoneNote, tokyoPacket})", sandbox);
assert.equal(phoneNote("東京"), "NOTE 50686f6e65 e69db1e4baac");
assert.equal(phoneNote("　ＡB　"), "NOTE 50686f6e65 4142");
for (const s of ["", "🔥", "0123456789012345678", "改行\n禁止", "あ".repeat(10)]) {
  assert.throws(() => phoneNote(s));
}
const sample = {current:{time:10,temperature_2m:7.8,relative_humidity_2m:50,weather_code:60},
  current_units:{time:"unixtime",temperature_2m:"°C",relative_humidity_2m:"%"}};
assert.throws(() => tokyoPacket(sample,20));
sample.current.weather_code=61;
assert.equal(tokyoPacket(sample,20), "WX Tokyo 78 50 3 10");
assert.throws(() => tokyoPacket(sample,9));
assert.throws(() => tokyoPacket(sample,3610));

const output = [], incoming = [];
const device = {
  configuration:{interfaces:[
    {interfaceNumber:0,alternate:{interfaceClass:2,interfaceSubclass:2}},
    {interfaceNumber:1,alternate:{interfaceClass:10,endpoints:[
      {endpointNumber:2,direction:"out",type:"bulk",packetSize:32},
      {endpointNumber:2,direction:"in",type:"bulk",packetSize:64}
    ]}}
  ]},
  async open(){ this.opened = true; },
  async close(){ this.opened = false; },
  async claimInterface(n){ assert.ok([0,1].includes(n)); },
  async controlTransferOut(req, data){
    assert.equal(req.request,32);
    assert.deepEqual(Array.from(data), [0,194,1,0,0,0,8]);
    return {status:"ok",bytesWritten:7};
  },
  async transferOut(n,bytes){
    assert.equal(n,2);
    output.push(new TextDecoder().decode(bytes));
    return {status:"ok",bytesWritten:bytes.length};
  },
  async transferIn(n,bytes){
    assert.equal(n,2);
    assert.equal(bytes,64);
    assert.ok(incoming.length);
    return {status:"ok",data:new DataView(new TextEncoder().encode(incoming.shift()).buffer)};
  }
};
const port = new Plus2(device);
incoming.push("Boot\r\nWC STA","TUS StickCPlus2 RTC 365 100\r\n","WC ERROR\r\n","WC INBOX 0\r\n");
await port.open();
assert.deepEqual(output.splice(0),["WC STATUS\n","WC FEATURES\n","WC INBOX\n"]);
assert.ok(port.inbox);
await port.close();
incoming.push("WC STATUS StickS3 RTC 365 50\n");
await assert.rejects(port.open());
assert.deepEqual(output.splice(0),["WC STATUS\n"]);
incoming.push("WC STATUS StickCPlus2 RTC 365 100\n","WC ERROR\n","WC ERROR\n");
await port.open();
assert.equal(port.inbox,false);
assert.deepEqual(output.splice(0),["WC STATUS\n","WC FEATURES\n","WC INBOX\n"]);
await port.close();
for (const flags of ["0 0", "1 0", "0 1", "1 1", "2 1"]) {
  incoming.push("WC STATUS StickCPlus2 RTC 365 100\n","WC FEATURES " + flags + "\n");
  if (flags.startsWith("2")) await assert.rejects(port.open());
  else {
    await port.open();
    assert.equal(port.inbox,flags[0]==="1");
    assert.equal(port.weather,flags[2]==="1");
  }
  await port.close();
}
console.log("Phone protocol, board selection, weather and message limits passed");

// Use the real click handler and a disposable GATT transport. No USB, no phone.
const elements = new Map();
function element(key) {
  if (!elements.has(key)) elements.set(key, {classList:{toggle(){}}, closest(){return null;}});
  return elements.get(key);
}
let fail = "", closes = 0;
const writes = [];
const gatt = {
  disconnect() { ++closes; },
  async connect() { if (fail==="connection") throw Error(); return this; },
  async getPrimaryService(id) {
    assert.equal(id, "da0a29a0-82a3-43ad-a118-cf1af3bc54ef");
    return this;
  },
  async getCharacteristic(id) {
    assert.equal(id, "da0a29a1-82a3-43ad-a118-cf1af3bc54ef");
    return this;
  },
  async writeValueWithResponse(bytes) {
    if (fail==="write") throw Error();
    writes.push(new TextDecoder().decode(bytes));
  },
};
const browser = {
  window:{addEventListener(){}}, document:{getElementById:element,querySelector:element},
  navigator:{bluetooth:{async requestDevice(options) {
    assert.equal(options.filters[0].services[0],"da0a29a0-82a3-43ad-a118-cf1af3bc54ef");
    if (fail==="cancel") throw new DOMException("cancelled", "NotFoundError");
    return {gatt};
  }}},
  setTimeout, clearTimeout, TextEncoder, DOMException,
  Date:class extends Date {static now(){return Date.parse("2026-12-31T15:03:07Z");}},
};
vm.runInNewContext(readFileSync(new URL("../tools/phone/app.js", import.meta.url),"utf8"),browser);
const button = element("bluetooth");
for (fail of ["cancel","connection","write",""]) {
  await Promise.all([button.onclick(), button.onclick()]);
  assert.equal(button.disabled,false);
  assert.equal(writes.length,fail ? 0 : 1);
}
assert.deepEqual(writes,["WC TIME 000307"]);
assert.equal(closes,3);
assert.match(element("bleResult").textContent,/A .*B/);
console.log("BLE clock: cancellation, retry, one JST proposal, disconnect passed");

// The weather action can finish after the USB device was removed. It may
// also hide its own section when older firmware has no weather support.
const weather = element("usbWeather");
const result = element("result");
let scrolled = false;
result.scrollIntoView = ({block}) => {scrolled = block === "nearest" && !result.closest();};
const attach = key => { result.parent = key; };
result.closest = () => result.parent === weather && weather.hidden ? weather : null;
element("connect").parentElement = {after:() => attach(null)};
element("weather").after = () => attach(weather);
element("number").after = () => attach(element("usbNumber"));
const setPort = () => vm.runInNewContext('link={weather:true,inbox:true,close:async()=>{},request:async()=>"WC ERROR"};render()',browser);
setPort();
browser.AbortController = AbortController;
browser.tokyoPacket = tokyoPacket;
const response = {ok:true,json:async()=>({...sample,current:{...sample.current,time:Math.floor(browser.Date.now()/1000)-3}})};
browser.fetch = async()=>response;
await element("weather").onclick();
assert.ok(weather.hidden);
assert.equal(result.closest(),null);
assert.ok(scrolled);
assert.match(result.textContent,/天気機能/);
assert.equal(element("fieldset").disabled,false);
setPort();
let finish;
browser.fetch = () => new Promise(resolve => {finish = resolve;});
const running = element("weather").onclick();
await vm.runInNewContext("disconnect()",browser);
finish(response);
await running;
assert.match(result.textContent,/USB/);
assert.equal(element("fieldset").disabled,true);
setPort();
for (const invalid of ["123","123456789","１２３４","ABC12345"]) {
  element("digits").value=invalid;
  await element("number").onclick();
  assert.equal(element("digits").value,invalid);
  assert.match(result.textContent,/半角数字/);
}
element("note").value = "再送";
vm.runInNewContext('link.request = async () => {throw Error("timeout")}', browser);
await assert.rejects(vm.runInNewContext('send("NOTE 41 42", /^WC INBOX/)',browser));
assert.equal(element("note").value,"再送");
await vm.runInNewContext("disconnect()",browser);
assert.equal(element("note").value,"");
