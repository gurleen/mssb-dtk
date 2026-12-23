// Compare a frame with both inputs known to a frame corrected after a prediction.
import assert from "node:assert/strict";
import { createReadStream, readFileSync } from "node:fs";
import { createInterface } from "node:readline";

const [, , binary, cases] = process.argv;
const module = new WebAssembly.Module(readFileSync(binary));
const lines = createInterface({ input: createReadStream(cases), crlfDelay: Infinity });
const records = lines[Symbol.asyncIterator]();
const spec = JSON.parse((await records.next()).value);

function machine() {
    const calls = [];
    const record = name => (...args) => { calls.push([name, ...args]); };
    const env = {
        playMenuInputSound: record("playMenuInputSound"),
        sndFXStartEx: record("sndFXStartEx"),
        changeScene: record("changeScene"),
        OSReport() { assert.fail("unexpected controller diagnostic"); },
        sndPopGroup() { assert.fail("no sound banks should be loaded"); },
    };
    const game = new WebAssembly.Instance(module, { env }).exports;
    const memory = Buffer.from(game.memory.buffer);
    const regions = {};
    for (const [key, [symbol, offset, size]] of Object.entries(spec.regions)) {
        const start = game[symbol].value + offset;
        regions[key] = memory.subarray(start, start + size);
        assert.equal(regions[key].length, size);
    }

    function advance(test) {
        calls.length = 0;
        // updateGameSettingsScreen selects one handler before the loop, even if team 0 changes the phase.
        const handle = game[spec.handlers[test.phase]];
        handle(0);
        handle(1);
    }

    function verify(test) {
        advance(test);
        for (const [key, region] of Object.entries(regions)) {
            assert.equal(region.toString("base64"), test.expected[key], key);
        }
        assert.deepEqual(calls, test.calls);
    }
    return { memory, regions, advance, verify };
}

const reference = machine();
const replay = machine();
let count = 0;
let corrections = 0;
for await (const line of records) {
    const test = JSON.parse(line);
    const { phase, mode, mapping, buttons } = test;
    try {
        for (const [key, region] of Object.entries(reference.regions)) {
            const bytes = Buffer.from(test.initial[key], "base64");
            assert.equal(bytes.length, region.length);
            bytes.copy(region);
        }
        // Predict neutral input for team 1. Save the pre-frame state in the other instance.
        reference.memory.copy(replay.memory);
        replay.regions.pads.fill(0, 6);
        replay.advance(test);
        if (replay.regions.menu.toString("base64") !== test.expected.menu) corrections++;
        // The two instances share a layout. Restore all linear memory and discard predicted effects.
        reference.memory.copy(replay.memory);
        replay.verify(test);
        reference.verify(test);
    } catch (cause) {
        throw new Error(JSON.stringify({ phase, mode, mapping, buttons }), { cause });
    }
    count++;
}
assert.equal(count, spec.total);
assert.ok(corrections > 0, "All neutral predictions left the same menu state");
console.log(`${count} paired inputs matched PowerPC before and after restore, including ${corrections} changed menus`);
