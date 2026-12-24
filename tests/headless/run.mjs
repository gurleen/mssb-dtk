#!/usr/bin/env node
// Runs build/headless/game.wasm (tools/build_headless.py) with the files of the disc, without graphics or sound.
//
//   node tests/headless/run.mjs [--input file.pad] [--retraces N] [--frames N] [--dump file.jsonl] [--quiet] ...
//
// --input     the controllers: a script from tests/headless/scenarios
// --driver    the controllers: a module that decides at each poll what to press (see README.md)
// --record    write what the driver pressed as a script
// --status    print the screen, the mode and so on each time they change
// --print     print a variable each time it changes: module.symbol.member or module.symbol+offset:type. May be repeated.
// --state-hash  write a hash of each variable that changes, one line per video frame, for compare.py
// --state-dump  N:file writes all variables at video frame N
// --build     the folder of the program (default build/headless)
// --layout    the description of the variables (default: state_layout.json in the folder of --build)
// --retraces  stop after N video frames (default: the script's stop, or 3600, or no limit with --frames or --driver)
// --frames    stop after N simulated frames, counted over all matches
// --dump      write the fields of tests/headless/state_fields.json after each simulated frame, one JSON line each
// --memory    write the whole memory after simulated frame N
// --card      the memory card in slot A: empty, other, unformatted, full, crowded or a file (default: what the script says, or none)
// --card-out  write the card to a file at the end
// --coverage  write the functions of the game that ran, by file. Needs a program of build_headless.py --coverage.
// --quiet     leave out the game's own reports
//
// It prints how far the game got and a hash of the memory. Two runs with the same arguments give the same hash.

import { createHash } from "node:crypto";
import { closeSync, existsSync, openSync, readFileSync, readSync, writeFileSync, writeSync } from "node:fs";
import { basename, dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { parseArgs } from "node:util";
import { cardBytes } from "./cards.mjs";
import { Game, Player, Printer } from "./game.mjs";
import { Script, writePads } from "./pads.mjs";
import { Layout, Tracker } from "./state.mjs";

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, "../..");
const { values: options } = parseArgs({
  options: {
    retraces: { type: "string" },
    frames: { type: "string", default: "Infinity" },
    input: { type: "string" },
    driver: { type: "string" },
    record: { type: "string" },
    status: { type: "boolean", default: false },
    print: { type: "string", multiple: true, default: [] },
    "state-hash": { type: "string" },
    "state-dump": { type: "string", multiple: true, default: [] },
    dump: { type: "string" },
    memory: { type: "string" },
    card: { type: "string" },
    "card-out": { type: "string" },
    coverage: { type: "string" },
    fields: { type: "string", default: join(here, "state_fields.json") },
    build: { type: "string", default: join(root, "build/headless") },
    layout: { type: "string" },
    quiet: { type: "boolean", default: false },
  },
});

if (options.input && options.driver) throw new Error("--input or --driver, not both");
let memory, swapped = 0, retraces = 0, frames = 0, output = "", polls = 0;
let game, printer, tracker, lastStatus;
if (options.driver || options.status || options.print.length || options["state-hash"] || options["state-dump"].length) {
  const layout = new Layout(options.layout ?? join(options.build, "state_layout.json"));
  game = new Game(layout, () => memory);
  if (options.print.length) printer = new Printer(game, options.print);
  if (options["state-hash"] || options["state-dump"].length) {
    tracker = new Tracker(layout, () => memory, { hashFile: options["state-hash"], dumps: options["state-dump"] });
  }
}
const pads = options.input ? new Script(options.input)
  : options.driver ? new Player(game, await import(pathToFileURL(options.driver)), basename(options.driver)) : undefined;
const lastRetrace = Number(options.retraces ?? pads?.stop ?? (options.frames === "Infinity" && !options.driver ? 3600 : Infinity));
let card = cardBytes(options.card ?? pads?.card, pads?.damaged); // slot 1 is always empty
const saveImage = options.record && game.layout.byKey.get("main:g_SaveImage");
const discFiles = { 1: "aaaa.dat", 2: "ZZZZ.dat" }; // the numbers are those of platform/include/platform.h
const descriptors = {};

class Finished extends Error {}

const text = (address, length) => new TextDecoder("latin1").decode(new Uint8Array(memory.buffer, address, length));

const TYPES = { u8: [1, "getUint8"], s8: [1, "getInt8"], u16: [2, "getUint16"], s16: [2, "getInt16"],
  u32: [4, "getUint32"], s32: [4, "getInt32"], f32: [4, "getUint32"] }; // f32: the bits

// Finds each field's address. A name that several files use for a static needs "unit", the name of the file.
function resolveFields(fields, symbols) {
  return fields.map((field) => {
    const found = (symbols[field.module]?.[field.symbol] ?? []).filter(([, , unit]) => !field.unit || unit.endsWith(`.${field.unit}`));
    if (found.length !== 1) throw new Error(`${field.module} has ${found.length} variables called ${field.symbol}`);
    const [size, read] = TYPES[field.type];
    const offset = Number(field.offset ?? 0), count = field.count ?? 1;
    if (offset + size * count > found[0][1]) throw new Error(`${field.name} is outside ${field.symbol}`);
    return { name: field.name, address: found[0][0] + offset, size, read, count, list: field.count !== undefined && count !== 1 };
  });
}

let fields = [], dump;
if (options.dump) {
  if (!existsSync(options.fields)) throw new Error(`${options.fields} does not exist`);
  fields = resolveFields(JSON.parse(readFileSync(options.fields, "utf8")), JSON.parse(readFileSync(join(options.build, "symbols.json"), "utf8")));
  dump = openSync(options.dump, "w");
}

function dumpState() {
  const view = new DataView(memory.buffer), values = {};
  for (const { name, address, size, read, count, list } of fields) {
    const all = Array.from({ length: count }, (_, i) => view[read](address + i * size, true));
    values[name] = list ? all : all[0];
  }
  output += JSON.stringify({ frame: frames, values }) + "\n";
  if (output.length > 1 << 20) {
    writeSync(dump, output);
    output = "";
  }
}

const host = {
  report(address, length) {
    if (!options.quiet || text(address, 9) === "[retrace ") process.stdout.write(text(address, length));
  },
  panic(address, length) {
    throw new Error(`The game stopped at retrace ${retraces}: ${text(address, length)}`);
  },
  readFile(entry, offset, destination, size) {
    const file = (descriptors[entry] ??= openSync(join(root, "orig/GYQE01/files", discFiles[entry]), "r"));
    const bytes = new Uint8Array(memory.buffer, destination, size);
    const read = readSync(file, bytes, 0, size, offset);
    bytes.fill(0, read); // the last file ends inside a block of 32 bytes
    return read > size - 32 ? size : read;
  },
  cardSize(slot) {
    while (pads?.swaps.length > swapped && pads.swaps[swapped][0] <= retraces) card = cardBytes(pads.swaps[swapped++][1]);
    return slot === 0 && !pads?.away.some(([first, last]) => first <= retraces && retraces <= last) ? card.length : 0;
  },
  readCard(slot, offset, destination, size) {
    new Uint8Array(memory.buffer, destination, size).set(card.subarray(offset, offset + size));
    if (saveImage && destination === saveImage.wasm && options.driver) {
      pads.allowed.push(`${retraces + 1}-${retraces + 2} main:g_SaveImage has the card's big-endian numbers until mcard.c has tested the checksum`);
    }
  },
  writeCard(slot, offset, source, size) {
    card.set(new Uint8Array(memory.buffer, source, size), offset);
  },
  retrace(count) {
    retraces = count;
    if (game) {
      game.retrace = count;
      const status = options.status && game.status();
      if (status && status !== lastStatus) console.log(`[retrace ${count}, poll ${polls}] ${lastStatus = status}`);
      printer?.retrace();
      tracker?.retrace(count, game.loaderState);
    }
    if (count >= lastRetrace || count >= pads?.end) throw new Finished();
  },
  readPads(address) {
    polls++;
    if (game) game.poll = polls;
    return pads ? writePads(new DataView(memory.buffer), address, pads.connected, pads.read()) : 0;
  },
  simulated() {
    frames++;
    if (game) game.frame = frames;
    if (dump !== undefined) dumpState();
    if (options.memory?.startsWith(`${frames}:`)) {
      writeFileSync(options.memory.slice(options.memory.indexOf(":") + 1), new Uint8Array(memory.buffer));
    }
    if (frames >= Number(options.frames)) throw new Finished();
  },
};

const module = new WebAssembly.Module(readFileSync(join(options.build, "game.wasm")));
const { exports } = new WebAssembly.Instance(module, { host });
memory = exports.memory;
const start = performance.now();
let failure;
try {
  exports.gameMain();
  failure = new Error("main returned");
} catch (error) {
  if (!(error instanceof Finished)) failure = error;
}
if (dump !== undefined) {
  writeSync(dump, output);
  closeSync(dump);
}
tracker?.close();
if (options.record && options.driver) {
  pads.stop = retraces;
  writeFileSync(options.record, pads.script()); // also after a failure: it shows how far the driver came
}
if (options["card-out"]) writeFileSync(options["card-out"], card);
if (options.coverage) { // also after a failure: what ran, ran
  const marks = new Uint8Array(memory.buffer), files = JSON.parse(readFileSync(join(options.build, "coverage.json"), "utf8"));
  writeFileSync(options.coverage, JSON.stringify(Object.fromEntries(Object.entries(files)
    .map(([file, { address, functions }]) => [file, functions.filter((_, i) => marks[address + i])]))));
}
const hash = createHash("sha256").update(new Uint8Array(memory.buffer)).digest("hex").slice(0, 16);
console.log(`${retraces} retraces, ${frames} simulated frames, ${((performance.now() - start) / 1000).toFixed(1)} s, memory ${hash}`);
if (failure) {
  console.error(failure.stack);
  process.exitCode = 1;
}
