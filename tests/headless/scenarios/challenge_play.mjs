// Shared by the Challenge scenarios, not a scenario itself: plays Challenge mode with seeded random choices.
import { player, Random } from "./match_play.mjs";

const read = (game, path) => game.read(path);
const map = (game, member) => game.read(`main.g_Challenge.${member}`);

// menuControlPtr->sceneState of challenge_boardMain (challenge_board.c). The states before BOARD_IDLE = 18 are also challengeModeScreen's.
const IDLE = 18, WALKING = [19, 20], PAUSE = 65;
const NODE_KINDS = { captain: 0, toyField: 4, barrier: 5, shop: 6 };
export const boardState = (game) => game.screen === "CHALLENGE" && read(game, "menus.menuWorkBuffer.challengeFrames") > 0
  ? read(game, "main.g_MenuControl.sceneState") : -1;

// From the main menu to the board. difficulty: 0 to 2. captain: a row of the captain grid.
export function* newGame(pad, { difficulty = 0, captain = 0, port = 0 } = {}) {
  const { game } = pad;
  yield* pad.passTitle({ port });
  yield* pad.mainMenu("CHALLENGE", { port });
  yield* choose(pad, "STADIUM_SELECT", "menus.menuCursors.stadium", difficulty, "CAPTAIN_SELECT");
  yield* choose(pad, "CAPTAIN_SELECT", "menus.menuCursors.captain[0]", captain, "CHALLENGE");
}

function* choose(pad, screen, cursor, value, next) {
  const { game } = pad;
  yield* pad.screen(screen);
  yield* pad.wait(60);
  for (let i = 0; read(game, cursor) !== value; i++) {
    if (i > 40) throw new Error(`${cursor} stays ${read(game, cursor)}; ${game.status()}`);
    yield* pad.tap(i % 7 === 6 ? "DOWN" : "RIGHT", { off: 14 });
  }
  yield* pad.tapUntil("A", () => game.screen === next, { off: 40 });
}

// The first step from the player's node towards one that test() accepts: a direction, "" if the player is there, or undefined.
function direction(game, test) {
  const nodes = [...Array(51).keys()].map((i) => ({
    kind: map(game, `mapNodes[${i}].eventKind`), state: map(game, `mapNodes[${i}].state`), blocked: map(game, `mapNodes[${i}].isBlocked`),
    captain: map(game, `mapNodes[${i}].captain`), index: i }));
  const start = map(game, "currentNode"), seen = new Set([start]);
  if (test(nodes[start])) return "";
  for (const queue = [[start, undefined]]; queue.length;) {
    const [at, first] = queue.shift();
    for (const [i, name] of ["UP", "DOWN", "LEFT", "RIGHT"].entries()) {
      const to = read(game, `menus.challengeMapNodeLinks[${at}][${i}]`);
      if (to < 0 || seen.has(to) || nodes[to].state === 1 || nodes[to].blocked || nodes[to].kind >= 7) continue;
      seen.add(to);
      if (test(nodes[to])) return first ?? name;
      queue.push([to, first ?? name]);
    }
  }
  return undefined;
}

// Walks to a node. Ends early when something happens on the way, such as Bowser Jr.
function* walk(pad, test) {
  const { game } = pad;
  for (let i = 0; i < 60; i++) {
    const step = direction(game, test);
    if (!step) return step === "";
    pad.hold(step);
    for (let j = 0; j < 20 && boardState(game) === IDLE; j++) yield;
    pad.hold("-");
    yield* pad.until(() => !WALKING.includes(boardState(game)), "the player to arrive");
    if (boardState(game) !== IDLE) return false;
    yield* pad.wait(2);
  }
  return false;
}

// The text windows, questions, shop, missions and the other screens of the board.
function* press(pad, random, keys) {
  yield* pad.press(random.pick(keys), random.range(1, 4));
  yield* pad.wait(random.range(3, 14));
}
const TALK = ["A", "A", "A", "A", "A", "A", "B", "DOWN", "UP", "LEFT", "RIGHT", "START"];
const LISTS = ["A", "A", "A", "B", "DOWN", "DOWN", "DOWN", "UP", "LEFT", "RIGHT", "RIGHT", "START", "X", "Y", "L", "R", "Z"];

// Plays for a number of retraces, or until done(). goals: what to do on the map, in the order of their weights.
//   captain, shop, toyField, wander, host, lakitu, pause
// match: the options of player() in match_play.mjs. easy: turns on easy batting, auto fielding and auto running
// quit: how often to leave the board from the pause menu
export function* campaign(pad, { seed = 1, retraces = 4000, done = () => false, goals = { captain: 3, shop: 2, toyField: 1, wander: 3, host: 3, lakitu: 1, pause: 1 },
  match = {}, easy = false, quit = 0, keys = LISTS, talk = TALK } = {}) {
  const { game } = pad, random = new Random(seed), end = game.retrace + retraces, over = () => game.retrace >= end || done();
  const list = Object.entries(goals).flatMap(([name, weight]) => Array(weight).fill(name));
  let last = "";
  const note = (text) => { if (text !== last) pad.note(last = text); };
  while (!over()) {
    const state = boardState(game);
    if (game.loaded("game")) {
      const event = game.mode === "MINIGAMES" ? game.minigame : `${game.mode} against ${map(game, "opponentCaptain")}`;
      note(`${event}, coins ${map(game, "coins")}, stage ${map(game, "stage")}`);
      yield* player(pad, random, 0, () => over() || !game.loaded("game"), match);
    } else if (state === IDLE) {
      const goal = random.pick(list);
      note(goal);
      yield* pad.wait(random.range(1, 10));
      if (goal === "wander" || goal === "host") {
        const to = random.range(0, 50);
        yield* walk(pad, (node) => node.index === to);
        if (boardState(game) === IDLE) yield* pad.tap("A");
      } else if (goal === "lakitu") yield* pad.tap("R");
      else if (goal === "pause") yield* pad.tap("START");
      else if (yield* walk(pad, (node) => node.kind === NODE_KINDS[goal] && node.state === 0 && node.captain !== map(game, "captain"))) yield* pad.tap("A");
      yield* pad.wait(5);
    } else if (state === PAUSE) {
      const row = read(game, "menus.menuWorkBuffer.boardMenuCursor");
      if (row !== 3 || random.chance(quit)) yield* press(pad, random, ["A", "DOWN", "DOWN", "UP", "B"]);
      else yield* press(pad, random, ["DOWN", "UP"]);
    } else if (state > 0) yield* press(pad, random, state === 89 || state === 100 ? keys : talk);
    else if (game.screen === "CHARACTER_SELECT" || game.screen === "TEAM_MANAGEMENT") yield* press(pad, random, ["A", "A", "A", "START", "DOWN", "RIGHT", "UP", "LEFT", "X", "Y", "Z", "B"]);
    else if (easy && game.screen === "GAME_SETTINGS" && game.read("main.gameSettings.step") === 2 && game.read("main.gameSettings.control[0][0]") === 0) {
      yield* pad.tap("R", { off: 30 });
      yield* pad.tap("RIGHT DOWN RIGHT DOWN RIGHT B", { off: 20 });
    } else if (["TITLE", "MAIN_MENU"].includes(game.screen)) return note("left the board");
    else {
      yield* pad.wait(random.range(5, 20));
      yield* pad.press(random.pick(["A", "START"]), 2);
      yield;
    }
  }
}
