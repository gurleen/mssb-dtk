import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
wasm.memory.grow(1);
const memory = Buffer.from(wasm.memory.buffer);
const table = wasm.__heap_base.value;
const frames = table + 0x8500;
memory.writeUInt32LE(table, wasm.hugeAnimStruct.value + 0x68);

for (const [name, actor, links, selector, value, expected] of cases) {
    memory.fill(0, table, frames);
    for (const [field, target] of links) {
        memory.writeUInt32LE(table + target, table + field);
    }
    memory[wasm.g_Minigame.value + selector] = value;
    memory.fill(0xa5, frames, frames + 128);
    wasm[name](actor);
    // Check the entire frame block, including fields the callback should leave alone.
    const actual = Buffer.from(memory.subarray(frames, frames + 128)).swap16();
    assert.equal(actual.toString("hex"), expected, name + " actor " + actor + " selector " + value);
}
assert.equal(cases.length, 284);
console.log(cases.length + " minigame animation frame selections matched PowerPC");
