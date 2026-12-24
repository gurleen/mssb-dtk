// The memory card that a script asks for, as cards.py makes it for the original: keep the two alike. See README.md.

import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "../..");
const BLOCK = 0x2000, SYSTEM = 5, MEGABIT = 0x20000, SMALL = 4 * MEGABIT; // a small card has 59 blocks for files
const PUBLIC = 4, FORMATTED = 0x8000012345678n;

// Writes the sum and its inverse of size bytes at start.
function checksum(view, start, size, place) {
  let sum = 0, inverse = 0;
  for (let i = 0; i < size; i += 2) {
    sum = (sum + view.getUint16(start + i)) & 0xffff;
    inverse = (inverse + (view.getUint16(start + i) ^ 0xffff)) & 0xffff;
  }
  view.setUint16(place, sum === 0xffff ? 0 : sum);
  view.setUint16(place + 2, inverse === 0xffff ? 0 : inverse);
}

// A formatted card with files of another game.
function withFiles(size, lengths, time = FORMATTED) {
  const card = new Uint8Array(size).fill(0xff), view = new DataView(card.buffer);
  card.fill(0, 20, 0x26);
  view.setBigUint64(12, time);
  for (let i = 0, random = time; i < 12; i++) { // the serial number
    random = BigInt.asIntN(64, random * 1103515245n + 12345n) >> 16n;
    card[i] = Number(random & 0xffn);
    random = (BigInt.asIntN(64, random * 1103515245n + 12345n) >> 16n) & 0x7fffn;
  }
  view.setUint16(0x22, size / MEGABIT);
  checksum(view, 0, 0x1fc, 0x1fc);
  for (let copy = 0; copy < 2; copy++) {
    const dir = BLOCK * (1 + copy), fat = BLOCK * (3 + copy);
    let start = SYSTEM;
    card.fill(0, fat, fat + BLOCK);
    lengths.forEach((length, i) => {
      const entry = dir + 0x40 * i;
      card.fill(0, entry + 7, entry + 0x3c);
      card.set(new TextEncoder().encode("XXXX00"), entry);
      card.set(new TextEncoder().encode(`file ${i}`), entry + 8);
      view.setUint32(entry + 0x2c, 0xffffffff);
      view.setUint16(entry + 0x32, 1);
      card[entry + 0x34] = PUBLIC;
      view.setUint16(entry + 0x36, start);
      view.setUint16(entry + 0x38, length);
      for (let i = 1; i <= length; i++, start++) view.setUint16(fat + 2 * start, i < length ? start + 1 : 0xffff);
    });
    view.setUint16(dir + 0x1ffa, copy);
    checksum(view, dir, 0x1ffc, dir + 0x1ffc);
    [copy, size / BLOCK - start, start - 1].forEach((value, i) => view.setUint16(fat + 4 + 2 * i, value));
    checksum(view, fat + 4, BLOCK - 4, fat);
  }
  return card;
}

export function cardBytes(source, damaged = []) {
  if (source === undefined) return new Uint8Array(0);
  const card = source === "unformatted" ? new Uint8Array(SMALL).fill(0xff)
    : source === "empty" ? withFiles(SMALL, [])
    : source === "other" ? withFiles(SMALL, [], FORMATTED + 1n)
    : source === "full" ? withFiles(SMALL, [SMALL / BLOCK - SYSTEM])
    : source === "crowded" ? withFiles(4 * SMALL, Array(127).fill(1))
    : new Uint8Array(readFileSync(resolve(root, source)));
  if (card.length < SMALL || card.length % SMALL) throw new Error(`${source} is not a memory card: it has ${card.length} bytes`);
  for (const [offset, bits] of damaged) card[offset] ^= bits;
  return card;
}
