// Reads the running game's variables by name, and plays its controllers from a driver. For run.mjs. See README.md.

import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { BUTTONS, REST, buttonBits, formatState } from "./pads.mjs";
import { leaves, select } from "./state.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "../..");
const SCALARS = { u8: ["getUint8", 1], s8: ["getInt8", 1], u16: ["getUint16", 2], s16: ["getInt16", 2], u32: ["getUint32", 4], s32: ["getInt32", 4], f32: ["getFloat32", 4], f64: ["getFloat64", 8],
  u64: ["getBigUint64", 8], s64: ["getBigInt64", 8] };

// The names of an enum in the game's code, by value. name: its tag, or the first member if it has none.
function enumNames(file, name, prefix) {
  const code = readFileSync(join(root, file), "utf8").replace(/#if VERSION <= VERSION_JP\n[\s\S]*?#(else|endif).*\n/g, "");
  const text = code.match(/\benum\b[^{;]*\{[^}]*\}/g)?.find((text) => new RegExp(`\\b${name}\\b`).test(text));
  if (!text) throw new Error(`${file} has no enum ${name}`);
  const names = {};
  let value = 0;
  for (const line of text.split("\n").slice(1)) {
    const match = /^\s*(?:\/\*.*?\*\/\s*)?([A-Z]\w+)(?:\s*=\s*(\w+))?/.exec(line);
    if (!match) continue;
    if (match[2] !== undefined && !Number.isNaN(Number(match[2]))) value = Number(match[2]);
    names[value++] = match[1].replace(prefix, "");
  }
  return names;
}

export class Game {
  retrace = 0;
  poll = 0;
  frame = 0;

  constructor(layout, memory) {
    this.layout = layout;
    this.memory = memory;
    this.enums = {
      screen: enumNames("include/menus/system/menu_screen.h", "_MENU_SCREEN", "MENU_SCREEN_"),
      loader: enumNames("include/main/system/rel_loader.h", "_REL_LOADER", "REL_LOADER_"),
      mode: enumNames("include/mssbTypes.h", "_GAME_TYPE", "GAME_TYPE_"),
      minigame: enumNames("include/game/minigame/minigame_types.h", "_MINI_GAME_ID", "MINI_GAME_ID_"),
      gameStatus: enumNames("include/game/match_setup/game_logic_types.h", "_GAME_STATUS", "GAME_STATUS_"),
      cardMessage: enumNames("include/main/mcard/mcard_message_box.h", "_MCARD_MESSAGE", "MCARD_MESSAGE_"),
      mainMenu: enumNames("src/menus/main_menu/main_menu.c", "MAIN_MENU_OPTION_EXHIBITION", "MAIN_MENU_OPTION_"),
      titleStep: enumNames("src/main/frontend/boot_scenes.c", "_TITLE_STEP", "TITLE_STEP_"),
    };
    this.paths = new Map();
  }

  view() {
    return new DataView(this.memory().buffer);
  }

  // Takes "main.g_System.menuEntry", "game.g_Ball+0x10:f32" or "main.g_PadInput" apart. Returns { module, items: [address, read, name] }.
  // A path to a structure or an array gives all numbers in it.
  resolve(path) {
    const known = this.paths.get(path);
    if (known) return known;
    const match = /^(main|menus|game)[.:]((?:\w+\/)?[\w$]+)(?:\+(\w+))?((?:\.\w+|\[[\d*-]+\])*)(?::(\w+))?$/.exec(path);
    if (!match) throw new Error(`not a variable: ${path} (write module.symbol.member or module.symbol+offset:type)`);
    const [, module, name, offset, members, type] = match;
    const variable = this.layout.byKey.get(`${module}:${name}`);
    if (!variable) {
      const like = this.layout.variables.filter((v) => v.name.toLowerCase().includes(name.replace(/.*\//, "").toLowerCase())).slice(0, 8);
      throw new Error(`there is no variable ${module}:${name}${like.length ? `. Did you mean ${like.map((v) => v.key).join(", ")}?` : ""}`);
    }
    let items;
    if (type) {
      if (!SCALARS[type]) throw new Error(`${path}: the types are ${Object.keys(SCALARS).join(", ")}`);
      const [read, size] = SCALARS[type], address = variable.wasm + Number(offset ?? 0);
      if (Number(offset ?? 0) + size > variable.size) throw new Error(`${path} is outside the variable`);
      items = [[address, (view) => view[read](address, true), path]];
    } else {
      items = this.members(this.layout.types[variable.type], members, variable.wasm + Number(offset ?? 0), `${module}.${name}`);
      if (!items.length) throw new Error(`${path}: there is no such member`);
    }
    const found = { module, items };
    this.paths.set(path, found);
    return found;
  }

  members(type, path, address, prefix) {
    const found = select(type, path.match(/\.\w+|\[[\d*-]+\]/g) ?? []);
    return found.flatMap(([bit, bits, inner, name, isField]) => isField ? [[bit, bits, inner, name, true]] : leaves(inner, bit, name))
      .map(([bit, bits, inner, name, isField]) => {
        const at = address + (bit >> 3);
        if (isField) {
          return [at, (view) => {
            let value = 0;
            for (let i = 0; i < bits; i++) value += (view.getUint8(address + ((bit + i) >> 3)) >> ((bit + i) & 7) & 1) * 2 ** i;
            return value;
          }, prefix + name];
        }
        const [read] = SCALARS[(inner[0] === "p" ? "u" : inner[2]) + bits];
        return [at, (view) => view[read](at, true), prefix + name];
      });
  }

  // The value of a variable: a number, or an array of all numbers in a structure or an array. A module that is not loaded gives undefined.
  read(path) {
    const { module, items } = this.resolve(path);
    if (!this.loaded(module)) return undefined;
    const view = this.view(), values = items.map(([, read]) => read(view));
    return values.length === 1 ? values[0] : values;
  }

  // A number at any address, such as one that a pointer variable holds: game.peek(game.read("menus.pointer") + 8, "u16").
  peek(address, type) {
    return this.view()[SCALARS[type][0]](address, true);
  }

  // A member of a structure at an address: game.member(address, "MenuControl.currentScreen").
  member(address, path) {
    const [name] = path.split(/[.[]/);
    const type = this.layout.structures.get(name);
    if (!type) throw new Error(`the code has no structure called ${name}`);
    const items = this.members(type, path.slice(name.length), address, name), view = this.view();
    if (!items.length) throw new Error(`${path}: there is no such member`);
    return items.length === 1 ? items[0][1](view) : items.map(([, read]) => read(view));
  }

  // ---- What the game is doing

  get loaderState() { return this.peek(this.layout.byKey.get("main:relLoaderNode").wasm + 0x18, "u16"); }
  loaded(module) { return module === "main" || (module === "menus" ? this.loaderState === 10 : this.loaderState === 13 || this.loaderState === 14); }
  get loader() { return this.enums.loader[this.loaderState] ?? String(this.loaderState); }
  // The menu screen, such as "TITLE" or "MAIN_MENU" (MENU_SCREEN in menu_screen.h). "" outside the menus.
  get screen() { return this.loaded("menus") ? this.enums.screen[this.read("main.g_MenuControl.currentScreen")] : ""; }
  get menuReady() { return this.read("main.gameSetUpStep.preventCursorMovement[0]") === 0; }
  get mainMenuCursor() { return this.enums.mainMenu[this.read("menus.menuCursors.mainMenu")]; }
  get screenState() { return this.read("main.g_MenuControl.currentState"); }
  // The kind of match, such as "EXHIBITION_GAME" or "MINIGAMES" (GAME_TYPE in mssbTypes.h).
  get mode() { const mode = this.read("main.g_d_GameSettings.GameModeSelected"); return this.enums.mode[mode] ?? String(mode); }

  // The phase of the match or minigame, such as "LIVE_BALL" (GAME_STATUS in game_logic_types.h). "" while it loads.
  get gameStatus() {
    const status = this.read("game.g_GameLogic.gameStatus");
    return status === undefined ? "" : this.enums.gameStatus[status] ?? String(status);
  }
  get minigame() { return this.enums.minigame[this.read("game.g_Minigame.GameMode_MiniGame")]; }

  status() {
    const parts = [this.loader, `mode ${this.mode}`];
    if (this.loaded("menus")) parts.push(`screen ${this.screen}, state ${this.screenState}`);
    if (this.screen === "MAIN_MENU") parts.push(`cursor ${this.mainMenuCursor}`);
    const box = this.read("main.messageBox.state");
    if (this.read("main.messageBox.isOpen") && box === 2) parts.push(`message box, cursor ${this.read("main.messageBox.cursor")}`);
    if (this.loaded("game")) {
      parts.push(`load step ${this.read("game.g_SimulationControl.loadStep")}`);
      if (this.mode === "MINIGAMES") parts.push(`minigame ${this.minigame}`);
      parts.push(`game status ${this.gameStatus}`);
      parts.push(`inning ${this.read("game.g_Scores.Inning")}.${this.read("game.g_Scores.halfInning")}`);
    }
    return parts.join("; ");
  }
}

// Prints variables each time they change.
export class Printer {
  constructor(game, paths) {
    this.game = game;
    this.paths = paths;
    this.old = new Map();
    for (const path of paths) game.resolve(path);
  }

  retrace() {
    let view;
    for (const path of this.paths) {
      const { module, items } = this.game.resolve(path);
      if (!this.game.loaded(module)) {
        this.old.delete(path);
        continue;
      }
      view ??= this.game.view();
      const old = this.old.get(path), now = items.map(([, read]) => read(view));
      this.old.set(path, now);
      const changed = items.map((item, i) => i).filter((i) => old === undefined ? items.length === 1 || now[i] !== 0 : !Object.is(old[i], now[i]));
      if (!changed.length) continue;
      console.log(`[retrace ${this.game.retrace}, poll ${this.game.poll}] ${changed.slice(0, 40).map((i) => `${items[i][2]} = ${now[i]}`).join(", ")}${changed.length > 40 ? `, and ${changed.length - 40} more` : ""}`);
    }
  }
}

// The messages of cardMessages that close by themselves.
const WAITING = /^(CHECKING_CARD|CLOSE_WAITING|(CREAT|DELET|FORMATT|SAV|COPY|(STARTUP_)?LOAD)ING(_FILE|_BAD_FILE)?)$/;

// Runs a driver: a module whose default export is a generator function. It gets the Player, and each yield ends one poll.
export class Player {
  states = [REST, REST, REST, REST];
  lines = [];
  finished = false;

  constructor(game, module, name) {
    this.game = game;
    this.name = name;
    this.connected = module.ports ?? [0];
    this.extra = module.extra ?? 60;
    this.allowed = [...module.allow ?? []];
    this.card = module.card; // see cards.mjs
    this.damaged = (module.damage ?? []).map((place) => Array.isArray(place) ? place : [place, 0xff]);
    this.away = [];
    this.swaps = [];
    this.written = this.states;
    this.steps = module.default(this);
  }

  read() {
    if (!this.finished && this.steps.next().done) {
      this.finished = true;
      this.end = this.game.retrace + this.extra;
    }
    for (const port of this.connected) {
      const text = formatState(this.states[port]);
      if (text !== formatState(this.written[port])) this.lines.push(`${this.game.poll} ${port} ${text}`);
    }
    this.written = [...this.states];
    return this.states;
  }

  script() {
    return [`# Recorded from ${this.name} by run.mjs --record.`, ...this.connected.map((port) => `port ${port} connected`),
      `stop ${this.stop}`, ...this.card ? [`card 0 ${this.card}`] : [], ...this.damaged.map((numbers) => `card 0 damage ${numbers.map((n) => `0x${n.toString(16).toUpperCase()}`).join(" ")}`),
      ...this.away.map(([first, last]) => `card 0 out ${first}-${Math.min(last, this.stop)}`), ...this.swaps.map(([retrace, source]) => `card 0 swap ${retrace} ${source}`), ...this.allowed.map((text) => `allow ${text}`), ...this.lines, ""].join("\n");
  }

  note(text) {
    this.lines.push(`# ${text}`);
    console.log(`[retrace ${this.game.retrace}, poll ${this.game.poll}] ${text}`);
  }

  // Takes the memory card out of the slot or puts it back, from the next retrace on.
  removeCard() {
    this.away.push([this.game.retrace + 1, Infinity]);
  }

  // source: another card, as in "card 0 SOURCE". Without removeCard() before it, the game does not see an empty slot.
  insertCard(source) {
    if (this.away.at(-1)?.[1] === Infinity) this.away.at(-1)[1] = this.game.retrace;
    if (source) this.swaps.push([this.game.retrace + 1, source]);
  }

  // Sets what a port holds from now on. buttons: "A", "A+UP" or "-". more: { stick: [x, y], c: [x, y], l, r }.
  hold(buttons, { port = 0, ...more } = {}) {
    if (!this.connected.includes(port)) throw new Error(`port ${port} is not connected: export const ports = [...]`);
    this.states = this.states.with(port, { ...REST, ...more, buttons: buttonBits(buttons) });
  }

  // The rest are generators: call them with yield*.

  *wait(polls = 1) {
    for (let i = 0; i < polls; i++) yield;
  }

  *press(buttons, polls = 2, more = {}) {
    this.hold(buttons, more);
    yield* this.wait(polls);
    this.hold("-", { port: more.port ?? 0 });
  }

  // Presses each of the given buttons in turn: "DOWN DOWN A".
  *tap(sequence, { on = 2, off = 10, ...more } = {}) {
    for (const buttons of sequence.trim().split(/\s+/)) {
      yield* this.press(buttons, on, more);
      yield* this.wait(off);
    }
  }

  // The same in the menus: waits before each press until the menu takes one (it ignores the buttons while things move).
  *menu(sequence, { on = 2, off = 2, ...more } = {}) {
    for (const buttons of sequence.trim().split(/\s+/)) {
      for (let ready = 0; ready < 2; ready = this.game.menuReady ? ready + 1 : 0) { // a new screen shuts it one frame late
        yield* this.until(() => this.game.menuReady, "the menu to take a button");
        yield;
      }
      yield* this.press(buttons, on, more);
      yield* this.wait(off);
    }
  }

  // Goes to a row of the main menu, such as "MINIGAMES" or "CHALLENGE", and chooses it.
  *mainMenu(option, { port = 0 } = {}) {
    if (!Object.values(this.game.enums.mainMenu).includes(option)) throw new Error(`the main menu has no ${option}`);
    yield* this.screen("MAIN_MENU", 2); // MAIN_MENU_INPUT
    for (let i = 0; this.game.mainMenuCursor !== option; i++) {
      if (i === 8) throw new Error(`the cursor of the main menu does not reach ${option}`);
      yield* this.menu("DOWN", { port });
    }
    yield* this.menu("A", { port });
  }

  // Waits until test() is true. Gives up after limit polls: a driver that is lost should stop, not run on.
  *until(test, what = test.toString(), limit = 3600) {
    for (let i = 0; !test(); i++) {
      if (i >= limit) throw new Error(`the driver waited ${limit} polls for ${what}; ${this.game.status()}`);
      yield;
    }
  }

  // Presses buttons again and again until test() is true. buttons may be a function that decides each time.
  *tapUntil(buttons, test, { limit = 100, what = test.toString(), ...more } = {}) {
    for (let i = 0; !test(); i++) {
      if (i >= limit) throw new Error(`the driver pressed ${buttons} ${limit} times for ${what}; ${this.game.status()}`);
      yield* this.tap(typeof buttons === "function" ? buttons() : buttons, more);
    }
  }

  // Waits for a menu screen and, if given, its state.
  *screen(name, state, limit) {
    if (!Object.values(this.game.enums.screen).includes(name)) throw new Error(`there is no screen ${name}`);
    yield* this.until(() => this.game.screen === name && (state === undefined || this.game.screenState === state), `screen ${name}`, limit);
  }

  // Waits for a yes/no box and answers it.
  *answer(yes, { port = 0 } = {}) {
    const { game } = this, box = (member) => game.read(`main.messageBox.${member}`);
    yield* this.until(() => box("state") === 2, "a message box"); // MESSAGE_BOX_STATE_WAIT_INPUT
    if (box("cursor") !== (yes ? 0 : 1)) yield* this.tap(yes ? "LEFT" : "RIGHT", { port });
    yield* this.press("A", 2, { port });
    yield* this.until(() => box("state") !== 2, "the message box to close");
  }

  // Answers the messages about the memory card until test() is true. answers: { ASK_CREATE_FILE: false, ... } (MCARD_MESSAGE in
  // mcard_message_box.h), with an array for a message that comes several times. The answer to all others is yes.
  *cardMessages(test, answers = {}, { port = 0, limit = 3600, what = test.toString() } = {}) {
    const { game } = this, message = () => game.enums.cardMessage[game.read("main.cardCheck.msgId")] ?? "", count = {};
    for (let i = 0; !test(); i++) {
      if (i >= limit) throw new Error(`the driver waited ${limit} polls for ${what}, with the card message ${message()}; ${game.status()}`);
      const name = message(), answer = answers[name] ?? true;
      if (game.read("main.messageBox.state") !== 2 || WAITING.test(name)) {
        yield;
        continue;
      }
      count[name] = (count[name] ?? -1) + 1;
      yield* this.answer(Array.isArray(answer) ? answer[Math.min(count[name], answer.length - 1)] : answer, { port });
    }
  }

  // The same without a card: go on, without saving.
  *withoutCard(test, options) {
    yield* this.cardMessages(test, { NO_CARD: false }, options); // "Insert a card. Try again?" and "Go on without saving?"
  }

  // Presses Start on the title screen and goes on to the main menu. The title takes the button only once its logo has
  // stopped, and its music ends at once here, so the demo match starts one frame later unless Start comes in that frame.
  // answers: to the messages about the memory card.
  *passTitle({ port = 0, answers = { NO_CARD: false } } = {}) {
    const { game } = this, ready = () => {
      const scene = game.screen === "TITLE" && game.read("menus.titlePrompt");
      return scene && game.enums.titleStep[game.member(scene, "BootScene.step")] === "PRESS";
    };
    yield* this.until(ready, "the title screen to take Start");
    yield* this.press("START", 2, { port });
    yield* this.cardMessages(() => game.screen === "MAIN_MENU", answers, { port, what: "the main menu" });
  }

  // Runs several generators side by side, such as one for each player.
  *together(...generators) {
    for (let running = generators; running.length;) {
      running = running.filter((generator) => !generator.next().done);
      if (running.length) yield;
    }
  }
}

export { BUTTONS };
