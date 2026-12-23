import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
let flushed = [], syncs = 0;
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
    env: {
        OSReport() { throw new Error("Unexpected movie buffer error"); },
        // Each 32-byte line of the texture is flushed once. One sync ends the frame.
        DCFlushRange(line, size) { flushed.push([line, size]); },
        PPCSync() { syncs++; },
    },
});
const wasm = instance.exports;
const src = wasm.__heap_base.value;
const dst = src + 8192;
wasm.memory.grow(1);
const memory = Buffer.from(wasm.memory.buffer);
const guard = Buffer.alloc(32, 0xa5);
const formats = [wasm.YUV2RGB_, wasm.YUV2RGB];
let checked = 0;
for (const [width, height, hex, results] of cases) {
    const samples = Buffer.from(hex, "hex");
    memory.set(samples, src);
    for (const [mode, expected] of results.entries()) {
        const end = dst + width * height * (mode === 0 ? 2 : 4);
        memory.fill(0xa5, dst - 32, end + 32);
        flushed = [];
        syncs = 0;
        formats[mode](src, dst, width, height);
        assert.equal(syncs, 1);
        const lines = Array.from({ length: (end - dst) / 32 }, (_, i) => [dst + 32 * i, 32]);
        assert.deepEqual(flushed.sort((a, b) => a[0] - b[0]), lines);
        // The converters store packed 32-bit words in the host's byte order.
        const tile = Buffer.from(memory.subarray(dst, end)).swap32();
        assert.equal(tile.toString("hex"), expected, "Movie texture " + checked);
        assert.deepEqual(memory.subarray(dst - 32, dst), guard);
        assert.deepEqual(memory.subarray(end, end + 32), guard);
        assert.deepEqual(memory.subarray(src, src + samples.length), samples);
        checked++;
    }
}
assert.equal(checked, 1024);
console.log(checked + " RGB565 and RGBA8 movie textures matched PowerPC");
