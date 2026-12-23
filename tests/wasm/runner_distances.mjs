import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const [names, pairs] = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
const a = wasm.__heap_base.value;
wasm.memory.grow(1);
const data = new DataView(wasm.memory.buffer, a, 16);
data.setUint32(4, 0x10321915, true);
data.setUint32(12, 0x1439111a, true);
for (const [left, right, expected] of pairs) {
    data.setFloat32(0, left, true);
    data.setFloat32(8, right, true);
    for (const [i, name] of names.entries()) {
        const actual = wasm[name](a, a + 8) >>> 0;
        assert.equal(actual, expected[i], `${name}(${left}, ${right})`);
    }
}
console.log(`${names.length * pairs.length} runner distance comparisons matched PowerPC`);
