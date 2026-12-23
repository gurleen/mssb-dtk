import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
const src = wasm.__heap_base.value;
const dst = src + 1024;
wasm.memory.grow(1);
const memory = Buffer.from(wasm.memory.buffer);
let checked = 0;
for (const [hex, srcStride, dstStride, results] of cases) {
    const samples = Buffer.from(hex, "hex");
    memory.set(samples, src);
    const output = memory.subarray(dst - 8, dst + 4 * dstStride + 8);
    for (const [mode, expected] of results.entries()) {
        output.fill(0xa5);
        wasm.fn_800E2C18(dst, dstStride, src, srcStride, mode & 1, mode >> 1);
        assert.equal(output.toString("hex"), expected, "Video block " + checked);
        assert.equal(memory.subarray(src, src + samples.length).toString("hex"), hex);
        checked++;
    }
}
assert.equal(checked, 4096);
console.log(checked + " HVQM4 prediction blocks matched PowerPC");
