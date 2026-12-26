import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

const labels = new Map(), log = [];
let id = 1, touch = false, buttons = 0;
let talk = 0, mode = 0, timer = 0, caption = "";
function str(ptr) {
  const memory = new Uint8Array(instance.exports.memory.buffer);
  return new TextDecoder().decode(memory.slice(ptr, memory.indexOf(0, ptr)));
}
const {instance} = await WebAssembly.instantiate(readFileSync(process.argv[2]), {gadget:{
  sys_info(k) { return k === 6 ? Number(touch) : k === 7 ? buttons : 320; },
  sys_timer(n, ms, repeat) { assert.deepEqual([n,ms,repeat], [1,100,1]); timer = n; return 0; },
  sys_timer_stop() { timer = 0; return 0; },
  muse_talk_key(on) { talk = on; },
  muse_mode() { return mode; },
  muse_caption(p, size) {
    assert.equal(mode, 1);
    const data = new TextEncoder().encode(caption);
    const mem = new Uint8Array(instance.exports.memory.buffer, p, size);
    mem.set(data.slice(0, size-1));
    mem[Math.min(size-1, data.length)] = 0;
    return data.length;
  },
  ui_set() { return 0; },
  ui_create() { return ++id; },
  ui_set_text(i, prop, ptr) { labels.set(i, str(ptr)); return 0; },
  sys_log(p) { log.push(str(p)); }
}});
instance.exports.on_start();
const press = button => instance.exports.on_event(2, button, 2);
assert.equal(labels.get(3), "Tokyo");
assert.deepEqual(log, ['WCSET pending']);
press(2);
press(1);
press(2);
press(1);
press(2);
press(2);
press(2);
press(1);
assert.equal(log.at(-1), 'WCSET 01 1100');
press(2);
press(1);
assert.equal(log.at(-1), 'WCSET pending');
assert.equal(labels.get(3), "Sapporo");
for(let i = 0; i < 14; i++) press(1);
assert.equal(labels.get(3), 'Off');
for(let i = 0; i < 5; i++) press(2);
press(1);
assert.equal(log.at(-1), 'WCSET 00 1100');

// The same build works on a touch-only screen. Crossing the centre cancels.
touch = true;
instance.exports.on_start();
const tap = (x, release=x) => {
  instance.exports.on_event(4, x, 100);
  instance.exports.on_event(6, release, 100);
};
assert.equal(labels.get(7), '< Change   Next >');
tap(50, 200);
assert.equal(labels.get(6), 'Tokyo');
tap(50);
assert.equal(labels.get(6), 'Sapporo');
for (let i=0; i<5; i++) tap(200);
assert.equal(labels.get(7), '< Export   Next >');
tap(50);
assert.equal(log.at(-1), 'WCSET 02 0000');

// Voice input is optional and reads only live captions. Confirmation is local.
touch = false;
buttons = (1 << 1) | (1 << 2);
instance.exports.on_start();
const event = (type, a) => instance.exports.on_event(type, a, 0);
const change = m => event(11, mode = m);
const advance = n => { for (let i = 0; i < n; ++i) press(2); };
const say = (words, end=2) => {
  press(1);
  assert.equal(talk, 1);
  change(1);
  assert.equal(timer, 1);
  for (const part of words) {
    caption = part;
    event(8, 1);
  }
  change(end);
  assert.equal(talk, 0);
  assert.equal(timer, 0);
  caption = "札幌";
  event(8, 1); // Late timer and replies must not change the candidate.
  change(0);
};
advance(5);
press(1);
assert.equal(log.at(-1), "WCSET 01 0000");
advance(1);
assert.equal(labels.get(8), "Voice input");
say(["大阪の天気。"]);
assert.equal(labels.get(9), "Osaka");
press(2); // cancel
assert.equal(log.at(-1), "WCSET 01 0000");
for (const phrase of ["東京にしないで", "東京と大阪", "札幌".repeat(30), ""]) {
  say(["東京", phrase]);
  assert.equal(labels.get(9), "Try again");
  press(2);
}
say(["東京"], 4);
assert.equal(labels.get(9), "Try again");
press(2);
say(["京都の天気"]);
assert.equal(labels.get(9), "Kyoto");
press(1);
assert.equal(log.at(-1), "WCSET pending");
advance(5);
press(1);
assert.equal(log.at(-1), "WCSET 08 0000");
advance(1);
say(["Slack をオン。"]);
assert.equal(labels.get(8), "Slack");
assert.equal(labels.get(9), "On");
press(1);
advance(2);
press(1);
assert.equal(log.at(-1), "WCSET 08 0010");
advance(1);
say(["スラックオフ"]);
press(1);
advance(2);
press(1);
assert.equal(log.at(-1), "WCSET 08 0000");
assert.ok(log.every(x => /^WCSET (pending|[0-9]{2} [01]{4})$/.test(x)));
