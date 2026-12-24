// Starts without a save: creates one, changes the options and saves them.
export const card = "empty";
export default function* (pad) {
  const { game } = pad;
  yield* pad.passTitle();
  yield* pad.mainMenu("OPTIONS");
  yield* pad.screen("OPTIONS");
  yield* pad.wait(60);
  yield* pad.tap("DOWN A RIGHT A DOWN A RIGHT A", { off: 20 });
  yield* pad.tap("B", { off: 20 });
  yield* pad.cardMessages(() => game.screen === "MAIN_MENU");
  // Again, but no to the question.
  yield* pad.mainMenu("OPTIONS");
  yield* pad.screen("OPTIONS");
  yield* pad.wait(60);
  yield* pad.tap("A RIGHT A B", { off: 20 });
  yield* pad.cardMessages(() => game.screen === "MAIN_MENU", { ASK_SAVE: false, ASK_KEEP_OPTIONS_UNSAVED: [false, true] });
}
