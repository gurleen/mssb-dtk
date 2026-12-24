// The pause menu of Toy Field, each row: the help, how to play, goes on, and leaves for the main menu.
import { chooseCharacters, instructions, playRandomly, randomNumbers } from "./minigame_play.mjs";
const RESUME = 0, HELP = 1, HOW_TO_PLAY = 2, QUIT = 3, MENU = 3; // the rows; TOY_FIELD_PAUSE_STATE
export const ports = [0, 1];
export default function* (pad) {
  const { game } = pad, random = randomNumbers(2), control = (member) => game.read(`game.pauseControl.${member}`);
  const menu = () => game.gameStatus === "PAUSED" && control("state") === MENU;
  yield* pad.passTitle();
  yield* pad.mainMenu("TOY_FIELD");
  yield* chooseCharacters(pad, random, { players: ports });
  yield* instructions(pad, { innings: 1 });
  for (const [port, rows] of [[0, [HELP, HOW_TO_PLAY, RESUME]], [1, [HOW_TO_PLAY, HELP, RESUME]], [0, [QUIT]]]) {
    const end = game.poll + 700;
    yield* pad.together(...ports.map((p) => playRandomly(pad, p, randomNumbers(end + p), () => game.poll > end)));
    yield* pad.tapUntil("START", () => control("isPaused") !== 0 || game.gameStatus === "PAUSED", { port, off: 6 });
    for (const row of rows) {
      yield* pad.until(menu, "the pause menu", 600);
      while (control("cursor") !== row) yield* pad.tap("DOWN", { port });
      yield* pad.press("A", 2, { port });
      if (row === RESUME || row === QUIT) break;
      yield* pad.until(() => !menu(), "the page");
      yield* pad.wait(60);
      yield* pad.tap("RIGHT RIGHT LEFT DOWN R L", { port, off: 24 });
      yield* pad.tapUntil("B", menu, { port, off: 40 });
      yield* pad.wait(20);
    }
  }
  yield* pad.wait(30);
  for (let i = 0; game.screen !== "MAIN_MENU"; i++) {
    if (i > 60) throw new Error(`the game goes on; ${game.status()}`);
    yield* pad.tap(i % 3 ? "A" : "LEFT", { off: 20 });
  }
  yield* pad.wait(60);
}
