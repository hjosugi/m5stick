import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

const labels = new Map(), log = [];
let id = 1, touch = false;
function str(ptr) {
  const memory = new Uint8Array(instance.exports.memory.buffer);
  return new TextDecoder().decode(memory.slice(ptr, memory.indexOf(0, ptr)));
}
const {instance} = await WebAssembly.instantiate(readFileSync(process.argv[2]), {gadget:{
  sys_info(k) { return k === 6 ? Number(touch) : 320; },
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
