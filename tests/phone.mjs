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
incoming.push("Boot\r\nWC STA","TUS StickCPlus2 RTC 365 100\r\n","WC INBOX 0\r\n");
await port.open();
assert.deepEqual(output.splice(0),["WC STATUS\n","WC INBOX\n"]);
await port.close();
incoming.push("WC STATUS StickS3 RTC 365 50\n");
await assert.rejects(port.open());
assert.deepEqual(output.splice(0),["WC STATUS\n"]);
incoming.push("WC STATUS StickCPlus2 RTC 365 100\n","WC ERROR\n");
await assert.rejects(port.open());
assert.deepEqual(output.splice(0),["WC STATUS\n","WC INBOX\n"]);
await port.close();
console.log("Phone protocol, board selection, weather and message limits passed");
