// The pause menu of a lesson: the help, goes on, the next lesson, and leaves for the main menu.
import { choosePractice, chooseRow, openPause, watch } from "./practice_play.mjs";
import { randomNumbers } from "./minigame_play.mjs";
const RESUME = 0, HELP = 1, NEXT_LESSON = 2, QUIT = 4, CHOOSE = 2; // PRACTICE_PAUSE_OPTION; PRACTICE_PAUSE_STATE
export default function* (pad) {
  const { game } = pad, random = randomNumbers(3), state = () => game.read("game.pauseControl.state");
  yield* pad.passTitle();
  yield* pad.mainMenu("PRACTICE");
  yield* choosePractice(pad, random, "BASERUNNING", 0);
  yield* watch(pad);
  yield* pad.wait(60);
  yield* openPause(pad);
  yield* chooseRow(pad, HELP);
  yield* pad.wait(60);
  yield* pad.tap("RIGHT LEFT LEFT RIGHT", { off: 40 });
  yield* pad.tapUntil("B", () => state() === CHOOSE, { off: 40 });
  yield* chooseRow(pad, RESUME);
  yield* pad.wait(90);
  yield* openPause(pad);
  yield* chooseRow(pad, NEXT_LESSON);
  yield* watch(pad, { skipAfter: 200 });
  yield* pad.wait(60);
  yield* openPause(pad);
  yield* chooseRow(pad, QUIT);
  yield* pad.wait(30);
  for (let i = 0; game.screen !== "MAIN_MENU"; i++) {
    if (i > 60) throw new Error(`the lesson goes on; ${game.status()}`);
    yield* pad.tap(i % 3 ? "A" : "LEFT", { off: 20 });
  }
  yield* pad.wait(60);
}
