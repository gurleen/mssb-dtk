import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const module = new WebAssembly.Module(readFileSync(process.argv[2]));
let emitter, pool, reverse, events;
const index = ptr => ptr ? (ptr - pool) / 80 : -1;
const bits = Buffer.alloc(4);
function floatBits(value) {
    bits.writeFloatLE(value);
    return bits.readUInt32LE();
}

const env = {
    sortParticleList(head, count) {
        assert.ok(count > 0 && count <= 11);
        events.push(["sort", index(head), count]);
        if (!reverse) return head;
        let prev = 0;
        for (let i = 0; i < count; i++) {
            const next = memory.readUInt32LE(head);
            memory.writeUInt32LE(prev, head);
            prev = head;
            head = next;
        }
        assert.equal(head, 0);
        return prev;
    },
    GXSetZMode(...args) { events.push(["depth", ...args]); },
    GXSetBlendMode(...args) { events.push(["blend", ...args]); },
    setParticleQuadSize(width, height) {
        events.push(["size", floatBits(width), floatBits(height)]);
    },
    drawParticleQuad(p, texture) {
        assert.equal(texture, emitter);
        events.push(["draw", index(p)]);
    },
};

const wasm = new WebAssembly.Instance(module, {env}).exports;
const memory = Buffer.from(wasm.memory.buffer);
let tested = 0;
for (const [initial, frames, sizes] of cases) {
    for (const [row, [start, end]] of sizes.entries()) {
        const offset = wasm.piranhaPanic_bombExplosionParams.value + 4 * (10 * row + 4);
        memory.writeInt32LE(start, offset);
        memory.writeInt32LE(end, offset + 4);
    }
    emitter = wasm.setup(initial.length);
    pool = memory.readUInt32LE(emitter + 12);
    for (const [i, [next, y, scale, width, height, alpha, delay, life, kind]] of initial.entries()) {
        const p = pool + 80 * i;
        memory.writeUInt32LE(next < 0 ? 0 : pool + next * 80, p);
        memory.writeUInt32LE(y, p + 8);
        memory.writeUInt32LE(scale, p + 16);
        memory.writeUInt32LE(width, p + 56);
        memory.writeUInt32LE(height, p + 60);
        memory[p + 67] = alpha;
        memory.writeInt16LE(delay, p + 72);
        memory.writeInt16LE(life, p + 74);
        memory[p + 76] = kind;
    }
    for (const [reorder, done, head, state, particles, expected] of frames) {
        reverse = reorder;
        events = [];
        const label = "emitter update " + tested++;
        assert.equal(wasm.piranhaPanic_updateBombExplosion(emitter), done, label);
        assert.equal(index(memory.readUInt32LE(emitter + 12)), head, label);
        assert.equal(wasm.countWord(), state, label);
        assert.deepEqual(events, expected, label);
        for (const [i, particle] of particles.entries()) {
            const p = pool + 80 * i;
            assert.deepEqual([
                index(memory.readUInt32LE(p)), memory.readUInt32LE(p + 8),
                memory.readUInt32LE(p + 16), memory.readUInt32LE(p + 56),
                memory.readUInt32LE(p + 60), memory[p + 67], memory.readInt16LE(p + 72),
                memory.readInt16LE(p + 74), memory[p + 76],
            ], particle, label + " particle " + i);
        }
    }
}
assert.equal(tested, 2304);
console.log(tested + " particle updates, list links and draw sequences matched PowerPC");
