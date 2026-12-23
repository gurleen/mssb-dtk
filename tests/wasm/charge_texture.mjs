import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const module = new WebAssembly.Module(readFileSync(process.argv[2]));
const env = {};
for (const {name} of WebAssembly.Module.imports(module)) {
    env[name] = () => assert.fail("unexpected callback " + name);
}

let events, actor, selected;
env.memcpy = (dst, src, length) => {
    memory.copyWithin(dst, src, src + length);
    return dst;
};
env.sin = Math.sin;
env.getCharacterPartPosition = (id, bone, dst) => {
    assert.deepEqual([id, bone, dst], [actor, 4, selected + 4]);
    events.push("position");
};
env.spawnChargeParticles = (scale, dst, src, params, channel) => {
    assert.deepEqual([dst, src, scale], [selected + 16, selected + 4, 2.5]);
    events.push(channel);
};
env.DCStoreRange = (addr, length) => {
    assert.deepEqual([addr, length], [texture, 64]);
    events.push("flush");
};
env.insertSceneTask = (callback, priority) => {
    assert.equal(priority, 1);
    events.push("trail");
    return task;
};

const wasm = new WebAssembly.Instance(module, {env}).exports;
const memory = Buffer.from(wasm.memory.buffer);
const texture = wasm.texture();
const task = wasm.task();
for (const [i, row] of cases.entries()) {
    const [id, slot, timer, flagged, mode, up, down, full, pixels, time, charge, state, expected, trail] = row;
    actor = id;
    selected = wasm.slots() + slot * 32;
    wasm.setup(id, slot, timer, flagged, mode);
    memory.fill(0xa5, texture, texture + 64);
    memory.fill(0xa5, task, task + 36);
    events = [];
    wasm.applyChargeAnimationEffect(id, up, down, full);
    const context = "charge case " + i;
    assert.equal(memory.toString("hex", texture, texture + 64), pixels, context);
    assert.equal(memory.readInt16LE(selected + 2), time, context);
    assert.equal(memory.readUInt32LE(selected + 28), charge, context);
    assert.equal(wasm.flags(slot), state, context);
    assert.deepEqual(events, expected, context);
    assert.deepEqual([memory.readUInt32LE(task + 20), memory.readUInt32LE(task + 24),
                      memory.readUInt32LE(task + 28), memory[task + 32]], trail, context);
}
assert.equal(cases.length, 2048);
console.log(cases.length + " charge textures, timers and callback sequences matched PowerPC");
