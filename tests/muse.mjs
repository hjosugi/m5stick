import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

// Exercise the compiled module, substituting only the gadget SDK's host calls.
let now = 0n, connected = 0, exited = false, talk = false;
const text = new Map();
let next = 2;
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
  gadget: {
    ui_set() { return 0; },
    ui_create() { return next++; },
    ui_set_text(id, prop, ptr) {
      const bytes = new Uint8Array(instance.exports.memory.buffer);
      const end = bytes.indexOf(0, ptr);
      assert.ok(end >= ptr);
      text.set(id, new TextDecoder().decode(bytes.slice(ptr, end)));
      return 0;
    },
    sys_time() { return now; },
    sys_info(key) { assert.equal(key, 12); return connected; },
    sys_timer(id, ms, repeat) {
      assert.deepEqual([id, ms, repeat], [1, 1000, 1]);
      return 0;
    },
    muse_talk_key(on) { talk = !!on; },
    muse_mode() { return 0; },
    sys_exit() { exited = true; },
  },
});
const { on_start, on_event } = instance.exports;
on_start();
assert.deepEqual([...text.values()], ['JST', '--:--', 'Offline', 'Side: exit']);
assert.equal(talk, true);
now = BigInt(Date.parse('2026-12-31T14:59:59Z'));
on_event(8, 1, 0);
assert.equal(text.get(3), '23:59');
now += 1000n;
on_event(8, 1, 0);
assert.equal(text.get(3), '00:00');
connected = 1;
for (const [mode, expected] of ['Hold to talk', 'Listening', 'Thinking', 'Speaking', 'Muse error'].entries()) {
  on_event(11, mode, 0);
  assert.equal(text.get(4), expected);
}
on_event(2, 1, 2);
assert.equal(exited, false);
on_event(2, 2, 2);
assert.equal(exited, true);
