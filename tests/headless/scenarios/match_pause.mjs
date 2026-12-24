// The pause menu for the fielding and the batting player: position swaps with other pitchers and catchers, the controls, how to play, then quit.
import { exhibition, player, Random } from "./match_play.mjs";

export const ports = [0, 1];

const RESUME = 0, LINEUP = 3, CONTROLS = 4, HOW_TO_PLAY = 5, QUIT = 6; // PAUSE_OPTION
const PITCHER_WAITS = 1, CHOOSE = 2, QUIT_PROMPT = 7; // PITCHER_ACTION_STATE, PAUSE_MENU_STATE

const BUTTONS = {
  [LINEUP]: ["A", "A", "A", "UP", "DOWN", "LEFT", "RIGHT", "RIGHT", "DOWN", "X", "Y", "R", "L"],
  [CONTROLS]: ["UP", "DOWN", "DOWN", "LEFT", "RIGHT", "RIGHT", "A"],
  [HOW_TO_PLAY]: ["RIGHT", "RIGHT", "RIGHT", "LEFT", "A", "UP", "DOWN"],
};

function* pause(pad, random, side, options) {
  const { game } = pad, control = (name) => game.read(`game.pauseControl.${name}`);
  const team = () => game.read(`game.g_GameLogic.${side ? "teamBatting" : "teamFielding"}`);
  const choosing = () => control("screen") === (side ? 9 : 2) && control("state") === CHOOSE; // PAUSE_SCREEN
  const port = game.read(`game.g_GameLogic.teamPort[${team()}]`);
  yield* pad.tapUntil("START", () => control("isPaused") !== 0, { port, on: 2, off: 10 });
  yield* pad.until(choosing, "the pause menu", 600);
  const option = () => game.read(`game.pauseMenuOptions[0][${side}].options[${control("cursor")}]`);
  for (const wanted of options) {
    yield* pad.tapUntil(random.pick(["DOWN", "UP"]), () => option() === wanted, { port, on: 2, off: 10 });
    yield* pad.tap("A", { port, on: 2, off: 10 });
    if (wanted === RESUME) break;
    if (wanted === QUIT) {
      yield* pad.until(() => control("state") === QUIT_PROMPT, "the question");
      continue;
    }
    yield* pad.until(() => ![2, 9].includes(control("screen")), "the screen");
    yield* pad.wait(50);
    for (let i = 0; i < 26 && !choosing(); i++) yield* pad.tap(random.pick(BUTTONS[wanted]), { port, on: random.pick([2, 2, 20]), off: random.range(4, 14) });
    yield* pad.tapUntil("B", choosing, { port, on: 2, off: 30 });
    yield* pad.wait(20);
  }
  return port;
}

export default function* (pad) {
  const { game } = pad, random = new Random(5);
  yield* exhibition(pad, { captains: [8, 0], stadium: 3, twoPlayers: true, stars: 0, order: 1 });
  const ready = () => game.gameStatus === "AT_BAT" && game.read("game.g_Pitcher.pitcherActionState") === PITCHER_WAITS;
  const play = function* (frames) { // and on to the next pitch
    const seed = random.range(0, 1e6);
    for (let part = 0; part === 0 || !ready(); part++) {
      const end = game.retrace + (part ? 30 : frames), test = () => game.retrace >= end;
      yield* pad.together(...ports.map((port) => player(pad, new Random(seed + 2 * part + port), port, test)));
      yield* pad.wait(20);
    }
  };
  yield* play(300);
  yield* pause(pad, random, 0, [LINEUP, HOW_TO_PLAY, CONTROLS, RESUME]);
  yield* play(400);
  yield* pause(pad, random, 1, [HOW_TO_PLAY, CONTROLS, RESUME]);
  yield* play(250);
  yield* pause(pad, random, 0, [LINEUP, RESUME]);
  yield* play(400);
  const port = yield* pause(pad, random, 1, [QUIT]);
  yield* pad.wait(20);
  yield* pad.tap("B", { port, off: 30 });
  yield* pad.tap("A", { port, off: 30 });
  for (let i = 0; game.screen !== "MAIN_MENU"; i++) {
    if (i > 60) throw new Error(`the match goes on; ${game.status()}`);
    yield* pad.tap(i % 3 ? "A" : "LEFT", { port, on: 2, off: 20 });
  }
  yield* pad.wait(60);
}
