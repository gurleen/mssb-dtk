import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const samples = JSON.parse(readFileSync(0, "utf8"));
const module = new WebAssembly.Module(readFileSync(process.argv[2]));
let events, states;
const env = {
    removeCurrentDrawingItem() { events.push(["remove"]); },
    getHandTrackFlags(timer) {
        const index = timers.indexOf(timer);
        assert.ok(index >= 0);
        events.push(["timer", index]);
        return states[index] === 2 ? 0x20000000 : 0;
    },
    ACTShareBoneDisplayObject(destination, id, source, node) {
        assert.equal(destination, lists[3]);
        const index = lists.indexOf(source);
        assert.ok(!source || index >= 0);
        events.push(["bind", id, index, node]);
    },
};
const wasm = new WebAssembly.Instance(module, {env}).exports;
const lists = [0, 1, 2, 3].map(i => wasm.listAddress(i));
const timers = [0, 1].map(i => wasm.timerAddress(i));
for (const [args, side, expected] of samples) {
    states = args.slice(3, 5);
    events = [];
    wasm.setup(...args);
    wasm.charView_extraHandTask();
    assert.equal(wasm.side(), side, String(args));
    assert.equal(wasm.cancelled(), 0, String(args));
    assert.deepEqual(events, expected, String(args));
}
assert.equal(samples.length, 2017);
console.log(samples.length + " Challenge animation slot and cancellation cases matched PowerPC");
