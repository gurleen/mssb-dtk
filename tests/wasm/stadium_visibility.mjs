import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const [modulePath, name] = process.argv.slice(2);
const cases = JSON.parse(readFileSync(0, "utf8"));
let view, projected, corners;
const env = {
    getCurrentDrawView() { return 2; },
    getDrawCamera(index) {
        assert.equal(index, 2);
        return camera;
    },
    PSMTXMultVec(matrix, input, output) {
        assert.deepEqual([matrix, input, output], [camera + 0x40, position, position]);
        new Float32Array(memory, output, 3).set(view);
    },
    PSMTX44MultVec(matrix, input, output) {
        assert.equal(matrix, camera);
        new Float32Array(memory, output, 3).set([...projected[corners.length], 0]);
        corners.push(Array.from(new Uint32Array(memory, input, 3)));
    },
};
const { instance } = await WebAssembly.instantiate(readFileSync(modulePath), { env });
const wasm = instance.exports;
const camera = wasm.__heap_base.value;
const position = camera + 0x100;
wasm.memory.grow(1);
const memory = wasm.memory.buffer;
const lengths = new Set();
for (const [i, sample] of cases.entries()) {
    let dimensions, expected, visible;
    [view, dimensions, projected, expected, visible] = sample;
    corners = [];
    const pos = new Float32Array(memory, position, 3);
    pos.fill(0);
    const result = wasm[name](position, ...dimensions);
    assert.deepEqual(pos, Float32Array.from(view), name + " transformed position " + i);
    assert.deepEqual(corners, expected, name + " projected corners " + i);
    assert.equal(result, visible, name + " visibility " + i);
    lengths.add(corners.length);
}
assert.deepEqual(lengths, new Set([0, 1, 2, 3, 4]));
console.log(cases.length + " " + name + " visibility cases matched PowerPC");
