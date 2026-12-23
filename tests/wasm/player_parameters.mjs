import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const [tables, cases] = JSON.parse(readFileSync(0, "utf8"));
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]));
const wasm = instance.exports;
const data = new DataView(wasm.memory.buffer);
for (const [name, hex] of Object.entries(tables)) {
    const bytes = Buffer.from(data.buffer, wasm[name].value, hex.length / 2);
    assert.equal(bytes.toString("hex"), hex, name);
}

const batter = wasm.g_Batter.value;
const pitcher = wasm.g_Pitcher.value;
for (const [id, hand, x, z, mode, expected] of cases) {
    data.setFloat32(batter, 0.25, true);
    data.setFloat32(batter + 4, -0.5, true);
    data.setInt16(batter + 0x62, id, true);
    data.setUint8(batter + 0x7b, hand);
    data.setFloat32(pitcher, x, true);
    data.setFloat32(pitcher + 4, 1, true);
    data.setFloat32(pitcher + 8, z, true);
    data.setUint8(wasm.g_GameLogic.value + 0x121, mode === 1 || mode === 2 ? 11 : 0);
    data.setUint8(wasm.g_Practice.value + 0x1db, mode === 2);
    data.setUint8(wasm.g_Minigame.value + 0x1a2a, mode === 3 ? 2 : 0);
    data.setInt16(batter + 0x66, mode === 4, true);
    data.setUint8(pitcher + 0x156, mode === 5);
    data.setUint8(batter + 0x93, 0);
    wasm.pitch_checkHitByPitch();
    assert.equal(data.getUint8(batter + 0x93), expected, JSON.stringify({ id, hand, x, z, mode }));
}
console.log(Object.keys(tables).length + " player tables and " + cases.length + " hit-by-pitch cases matched PowerPC");
