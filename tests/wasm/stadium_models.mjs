import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const cases = JSON.parse(readFileSync(0, "utf8"));
const module = new WebAssembly.Module(readFileSync(process.argv[2]));
let ram, events, table, count, regions, texture, allocated, randomCalls, order;

function model(ptr) {
    if (ptr === 0) return -1;
    const index = (ptr - table - 0x34) / 0x90;
    assert(Number.isInteger(index) && index >= 0 && index < count);
    return index;
}
const env = {
    _OSAllocFromHeap(align, size) {
        events.push(["alloc", align, size]);
        return regions[allocated++];
    },
    processStadiumFileObjects(types, length, files, indices) {
        assert.equal(length, 18);
        events.push(["index", ram.toString("hex", types, types + length)]);
        order.forEach((n, i) => ram.writeInt32LE(n, indices + 4 * i));
    },
    ActorObjectInitTable(n) {
        count = n;
        events.push(["table", n]);
        ram.fill(0, table, table + 0x34 + 0x90 * count);
        return table;
    },
    initActorObjectEntry(ptr, first, last, file, anim, extra) {
        assert.equal(ptr, table);
        events.push(["load", first, last, file, anim, extra]);
    },
    actorSetAnimBank(ptr, file) { events.push(["actorSetAnimBank", model(ptr), file]); },
    allocStadiumBoneAnimPipes(ptr) { events.push(["allocStadiumBoneAnimPipes", model(ptr), 0]); },
    storeActorDrawArgs(ptr, n) { events.push(["storeActorDrawArgs", model(ptr), n]); },
    bindMorphTracksToActor(file, ptr) { events.push(["anim", file, model(ptr)]); },
    insertSceneTask(fn, priority) { events.push(["queue", priority]); },
    acquireIndirectTexBuffer(w, h) {
        assert.deepEqual([w, h], [16, 16]);
        return texture;
    },
    getTiledTexelOffset(x, y, width, stride) {
        assert.equal(width, 16);
        assert.equal(stride, 2);
        return (y * width + x) * stride;
    },
    rand() { return (++randomCalls * 73) & 0x7fff; },
    memset(ptr, byte, size) {
        ram.fill(byte, ptr, ptr + size);
        return ptr;
    },
};
for (const name of [
    "setStadiumCleanupFunc", "ACTSetLoop", "relocateMorphFile", "bindMorphFile", "selectMorphTrack",
    "CTRLSetTranslation", "CTRLSetRotation", "CTRLSetScale", "CTRLBuildMatrix",
    "initBoundingBoxLimits", "transformVectorsUpdateBoundingBox", "storeBoundingBoxCoordinates", "GXSetIndTexMtx",
]) env[name] = () => {};
for (const { name } of WebAssembly.Module.imports(module)) {
    env[name] ??= () => { throw Error("Unexpected stadium call to " + name); };
}

const { exports: game } = new WebAssembly.Instance(module, { env });
const heap = game.memory.grow(1) * 65536;
ram = Buffer.from(game.memory.buffer);
regions = [heap, heap + 0x2000, heap + 0x4000, heap + 0x6000];
table = heap + 0x1000;
texture = heap + 0x7000;

for (const [args, indices, expected, counters, flags, slots, pixels] of cases) {
    events = [];
    order = indices;
    count = allocated = randomCalls = 0;
    game.loadDKJungle(game.setup(...args));
    assert.equal(randomCalls, 512);
    const context = "mode, pitchers, balls, obstacles = " + args.join(", ");
    assert.deepEqual(events, expected, context);
    const result = game.result();
    assert.equal(ram.toString("hex", result, result + 10), counters);
    flags.forEach((flag, i) => {
        const addr = table + 0x34 + i * 0x90 + 0x58;
        assert.equal(ram.toString("hex", addr, addr + 4), flag);
    });
    slots.forEach((slot, i) => {
        const base = regions[1] + i * 0xe8;
        const type = ram[base + 0x9d];
        const detail = Buffer.from(ram.subarray(base + 0xc0, base + 0xc8));
        // The ball uses a float at 0xc0 where other draws store four byte fields.
        if (type === 1) detail.subarray(0, 4).swap32();
        const link = type <= 1 ? ram.readUInt32LE(base + (type === 0 ? 0xbc : 0xa0)) : 0;
        const actual = [
            model(ram.readUInt32LE(base + 0x74)), ram.readUInt32LE(base + 0x78),
            ram.toString("hex", base + 0x9c, base + 0x9e),
            detail.toString("hex"),
            link ? link - regions[1] : null,
        ];
        assert.deepEqual(actual, slot, context + ", slot " + i);
    });
    assert.equal(ram.toString("hex", texture, texture + 512), pixels);
}
console.log(cases.length + " stadium model loads, draw tables and textures matched PowerPC");
