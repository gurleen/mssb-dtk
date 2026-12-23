import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const [actions, inputs, outputs, cases] = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
const data = new DataView(wasm.memory.buffer);

function addresses(fields) {
    return Object.entries(fields).flatMap(([name, members]) =>
        members.map(([offset, size]) => [wasm[name].value + offset, size * 8]));
}

const start = addresses(inputs);
const result = addresses(outputs);
const ai = new Uint8Array(wasm.memory.buffer, wasm.g_AiLogic.value, 0xbc);
const pitcher = new Uint8Array(wasm.memory.buffer, wasm.g_Pitcher.value, 0x178);
const state = new Uint8Array(wasm.memory.buffer, 0, wasm.__data_end.value);
const saved = new Uint8Array(state.length);
const [reset, prepare, move, select, curve] = actions.map(name => wasm[name]);
const pitchTypes = new Set();
let changed = 0;

function decide() {
    select();
    curve();
    return result.map(([address, bits]) => data["getUint" + bits](address, true));
}

for (const [i, [seed, initial, expected, next]] of cases.entries()) {
    ai.fill(0);
    pitcher.fill(0);
    wasm.srand(seed);
    start.forEach(([address, bits], j) => data["setUint" + bits](address, initial[j], true));
    reset();
    prepare();
    move();
    saved.set(state);

    // Predict a different base occupancy. Restore all static state, including
    // the SDK rand seed, before running the actual pitch selection again.
    const running = wasm.g_RunningLogic.value;
    const predicted = data.getUint16(running, true) === 1 ? 0x1111 : 1;
    data.setUint16(running, predicted, true);
    data.setUint16(running + 2, predicted, true);
    const guess = decide();
    state.set(saved);
    const actual = decide();
    assert.deepEqual(actual, expected, "pitch case " + i);
    assert.equal(wasm.rand(), next, "next random draw in case " + i);
    pitchTypes.add(ai[0x4a]);
    if (guess.some((v, j) => v !== actual[j])) changed++;
}
assert.equal(pitchTypes.size, 4);
assert.ok(changed > 0);
console.log(cases.length + " pitch sequences matched PowerPC after restore, including " + changed + " changed results");
