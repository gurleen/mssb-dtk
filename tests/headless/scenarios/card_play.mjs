// Shared by the card_* scenarios, not a scenario itself: Challenge mode with a memory card.

const OPTIONS = ["FIRST", "CONTINUE", "STRONG_FIRST", "COPY", "DELETE", "CANCEL"]; // FILE_OPTION in challenge_save_select.c
const CHOOSE_FILE = 5, FILE_MENU = 6; // saveSelectState
const IDLE = 18, PAUSE = 65, ASK_SAVE = 81, ASK_NO_SAVE = 83; // the states of challenge_boardMain
const BOARD_MENU = ["CLOSE", "GROWTH", "SAVE", "QUIT"];

export const boardState = (game) => game.screen === "CHALLENGE" && game.read("menus.menuWorkBuffer.challengeFrames") > 0
  ? game.read("main.g_MenuControl.sceneState") : -1;

// On the list of the three files: opens the menu of a file and chooses an option.
export function* file(pad, number, option) {
  const { game } = pad, state = () => game.read("menus.saveSelectState");
  yield* list(pad);
  while (game.read("menus.menuCursors.challengeSaveFile") !== number) yield* pad.tap("DOWN", { off: 20 });
  yield* pad.press("A");
  yield* pad.until(() => state() === FILE_MENU, "the menu of the file");
  yield* pad.wait(40);
  for (let i = 0; game.read("menus.menuCursors.challengeFileAction") !== OPTIONS.indexOf(option); i++) {
    if (i === 6) throw new Error(`file ${number} has no option ${option}`);
    yield* pad.tap("DOWN", { off: 15 });
  }
  yield* pad.press("A");
}

export function* list(pad) {
  const { game } = pad;
  yield* pad.screen("CHALLENGE_SAVE_SELECT");
  yield* pad.cardMessages(() => game.read("menus.saveSelectState") === CHOOSE_FILE && game.read("main.messageBox.state") !== 2 && !game.read("main.messageBox.isOpen"), {}, { what: "the list of files" });
  yield* pad.wait(40);
}

// The difficulty and the captain of a new game, up to the board. captain: a row of the captain grid.
export function* newGame(pad, { difficulty = 0, captain = 0 } = {}) {
  yield* choose(pad, "STADIUM_SELECT", "menus.menuCursors.stadium", difficulty, "CAPTAIN_SELECT");
  yield* choose(pad, "CAPTAIN_SELECT", "menus.menuCursors.captain[0]", captain, "CHALLENGE");
  yield* board(pad);
}

function* choose(pad, screen, cursor, value, next) {
  const { game } = pad;
  yield* pad.screen(screen);
  yield* pad.wait(60);
  for (let i = 0; game.read(cursor) !== value; i++) {
    if (i > 40) throw new Error(`${cursor} stays ${game.read(cursor)}; ${game.status()}`);
    yield* pad.tap(i % 7 === 6 ? "DOWN" : "RIGHT", { off: 14 });
  }
  yield* pad.tapUntil("A", () => game.screen === next, { off: 40 });
}

// Waits for the map, past the texts of the introduction.
export function* board(pad) {
  const { game } = pad;
  yield* pad.screen("CHALLENGE");
  const start = game.retrace;
  for (let i = 0; boardState(game) !== IDLE; i++) { // Start skips the introduction
    if (i === 400) throw new Error(`the board stays in state ${boardState(game)}`);
    yield* pad.tap(i % 2 ? "A" : "START", { off: 12 });
  }
  yield* pad.wait(20);
  for (const offset of ["CC8", "D38", "F44", "FB4", "11C0", "1230"]) {
    pad.allowed.push(`${start}-${game.retrace} main:hugeAnimStruct+0x${offset} allocHandItemSets writes over old mirrorBones, which are set again before their use`);
  }
}

// Opens the pause menu of the board and chooses a row.
export function* boardMenu(pad, row) {
  const { game } = pad;
  yield* pad.press("START");
  yield* pad.until(() => boardState(game) === PAUSE, "the pause menu");
  while (game.read("menus.menuWorkBuffer.boardMenuCursor") !== BOARD_MENU.indexOf(row)) yield* pad.tap("DOWN", { off: 12 });
  yield* pad.press("A");
}

// Answers the question whether to save before leaving the board, and the next one if the answer is no.
export function* quit(pad, save) {
  const { game } = pad;
  yield* pad.until(() => boardState(game) === ASK_SAVE, "the question whether to save");
  yield* pad.wait(40);
  yield* pad.press(save ? "A" : "B");
  if (save) return;
  yield* pad.until(() => boardState(game) === ASK_NO_SAVE, "the question whether to leave");
  yield* pad.wait(40);
  yield* pad.press("A");
}
