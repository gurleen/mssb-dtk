// Creates the save, starts a Challenge game, saves it from the map, quits with another save and goes on with it.
import { board, boardMenu, file, list, newGame, quit } from "./card_play.mjs";

export const card = "empty";
export default function* (pad) {
  const { game } = pad;
  yield* pad.passTitle();
  yield* pad.mainMenu("CHALLENGE");
  yield* file(pad, 0, "FIRST");
  yield* newGame(pad);
  yield* boardMenu(pad, "SAVE");
  yield* pad.screen("CHALLENGE_SAVE_SELECT");
  yield* pad.cardMessages(() => game.screen === "CHALLENGE");
  yield* board(pad);
  yield* boardMenu(pad, "QUIT");
  yield* quit(pad, true);
  yield* pad.cardMessages(() => game.screen === "MAIN_MENU");
  yield* pad.mainMenu("CHALLENGE");
  yield* file(pad, 0, "CONTINUE");
  yield* board(pad);
}
