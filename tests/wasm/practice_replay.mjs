import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
wasm.memory.grow(1);
const memory = new DataView(wasm.memory.buffer);
const script = wasm.__heap_base.value;
const practice = wasm.g_Practice.value;
const scene = wasm.g_System.value + 0x28;
const controls = wasm.g_Controls.value;
const state = new Uint8Array(wasm.memory.buffer, practice, 0x1f0);
let checked = 0;

for (const [batting, port, commands, frames] of cases) {
    commands.forEach((word, i) => memory.setUint16(script + i * 2, word, true));
    memory.setUint32(wasm.g_GameLogic.value + 4, batting, true);
    memory.setUint32(wasm.g_GameLogic.value + 8, 1 - batting, true);
    state.fill(0);
    memory.setUint32(practice + 0x20, script, true);
    memory.setUint32(practice + 0x24, port, true);
    new Uint8Array(wasm.memory.buffer, controls, 0x40).fill(0);
    memory.setUint8(scene, 0);
    for (const [frame, expected] of frames.entries()) {
        if (frame === 5) {
            state[0x1cc] = 1;
            // Predict no input, then restore before applying the actual press.
            const saved = state.slice();
            const savedScene = memory.getUint8(scene);
            wasm.playPracticeCPUInputs();
            assert.equal(state[0x1cf], 1);
            state.set(saved);
            memory.setUint8(scene, savedScene);
            memory.setUint16(controls + port * 16 + 6, 0x100, true);
        }
        wasm.playPracticeCPUInputs();
        assert.equal(memory.getUint32(practice + 0x20, true), script);
        const actual = Buffer.from(state);
        actual.writeUInt32LE(0, 0x20);
        const flag = memory.getUint8(scene).toString(16).padStart(2, "0");
        assert.equal(actual.toString("hex") + flag, expected,
            `batting team ${batting}, port ${port}, frame ${frame}, script ${commands}`);
        checked++;
    }
}
console.log(`${checked} practice frames matched PowerPC, including ${cases.length} input corrections`);
