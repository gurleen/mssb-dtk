// Loads the save of card_challenge at boot. On the list of Challenge files: copies, overwrites, deletes, starts over a file and leaves again.
import { file, list } from "./card_play.mjs";

export const card = "build/reference/cards/card_challenge.raw";
export default function* (pad) {
  const { game } = pad;
  yield* pad.passTitle();
  yield* pad.mainMenu("CHALLENGE");
  yield* file(pad, 0, "COPY");
  yield* pad.wait(60);
  yield* pad.tap("A", { off: 30 }); // to file 1, which is empty
  yield* file(pad, 1, "COPY");
  yield* pad.wait(60);
  yield* pad.tap("DOWN A", { off: 30 }); // to file 0, which is used
  yield* file(pad, 1, "DELETE");
  yield* list(pad);
  yield* file(pad, 0, "CANCEL");
  yield* pad.wait(40);
  yield* pad.tapUntil("B", () => game.screen === "MAIN_MENU", { off: 60 });
}
