import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const samples = JSON.parse(readFileSync(0, "utf8"));
const draws = [];
function draw(vertices, colors, count) {
    draws.push([
        Array.from(new Float32Array(memory.buffer, vertices, count * 3)),
        Array.from(new Uint32Array(memory.buffer, colors, count)),
    ]);
}
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
    env: { sin: Math.sin, cos: Math.cos, drawColoredSpriteFan: draw },
});
const { memory, drawUIAnimDisc, __heap_base } = instance.exports;
const shape = __heap_base.value, matrix = shape + 0x100, style = shape + 0x200;
memory.grow(1);
const view = new DataView(memory.buffer);
for (const [i, [segments, extent, hidden, offsets, colors, transform, expected]] of samples.entries()) {
    new Int16Array(memory.buffer, shape + 0x14, 2).set(offsets);
    view.setUint8(shape + 0x25, Number(hidden)); // first bit-field on wasm32
    new Uint32Array(memory.buffer, style + 0x20, 2).set(colors);
    view.setUint16(style + 0x34, segments, true);
    view.setUint8(style + 0x36, extent);
    new Float32Array(memory.buffer, matrix, 12).set(transform);
    draws.length = 0;
    drawUIAnimDisc(shape, matrix, style);
    assert.deepEqual(draws, expected, "Sprite fan case " + i);
}
console.log(samples.length + " sprite fans matched the PowerPC draw calls");
