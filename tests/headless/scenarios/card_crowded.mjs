// A card with 127 files, the most there can be. Yes would open the console's own card menu. The game goes on without saving.
export const card = "crowded";
export default function* (pad) {
  yield* pad.passTitle({ answers: { NO_FREE_FILES_QUIT: false, ASK_WITHOUT_SAVE: [false, true] } });
}
