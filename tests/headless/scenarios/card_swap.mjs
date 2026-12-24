// Takes the card out and puts others in: while the options are saved, before a save, without a save and without room for one.
export const card = "build/reference/cards/card_options.raw";

const RUMBLE = 2; // OPTIONS_ITEM in options_screen.c

function* change(pad) {
  yield* pad.mainMenu("OPTIONS");
  yield* pad.screen("OPTIONS");
  yield* pad.wait(60);
  while (pad.game.read("menus.optionsWork.cursor") !== RUMBLE) yield* pad.tap("DOWN", { off: 20 });
  yield* pad.tap(pad.game.read("menus.optionsWork.rumble") ? "A RIGHT A" : "A LEFT A", { off: 20 });
  yield* pad.tap("B", { off: 1 });
}

export default function* (pad) {
  const { game } = pad, done = () => game.screen === "MAIN_MENU", message = () => game.enums.cardMessage[game.read("main.cardCheck.msgId")];
  yield* pad.passTitle();
  // Out while it checks the card, back for the second try.
  yield* change(pad);
  yield* pad.until(() => message() === "CHECKING_CARD", "the card check");
  pad.removeCard();
  yield* pad.until(() => message() === "NO_CARD", "the message");
  pad.insertCard();
  yield* pad.cardMessages(done);
  // Out while it saves.
  yield* change(pad);
  yield* pad.until(() => message() === "SAVING", "the save");
  yield* pad.wait(2);
  pad.removeCard();
  yield* pad.wait(100);
  pad.insertCard();
  yield* pad.cardMessages(done);
  // Another card, without a save. The game makes one.
  pad.removeCard();
  yield* pad.wait(20);
  pad.insertCard("empty");
  yield* change(pad);
  yield* pad.cardMessages(done);
  // Another card between the check and the save, until the game asks for the first one.
  yield* change(pad);
  yield* pad.until(() => message() === "SAVING", "the save");
  pad.insertCard("other");
  yield* pad.cardMessages(() => message() === "OTHER_CARD");
  pad.insertCard("build/reference/cards/card_options.raw");
  yield* pad.cardMessages(done);
  // Cards without room: the first is full, the second has too many files.
  pad.removeCard();
  yield* pad.wait(20);
  pad.insertCard("full");
  yield* change(pad);
  yield* pad.cardMessages(() => message() === "NO_SPACE");
  pad.insertCard("crowded");
  yield* pad.cardMessages(done, { NO_FREE_FILES: false });
}
