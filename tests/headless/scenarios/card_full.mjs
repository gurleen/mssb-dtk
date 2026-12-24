// A card without free blocks. Yes would open the console's own card menu. The game goes on without saving.
export const card = "full";
export default function* (pad) {
  yield* pad.passTitle({ answers: { NO_SPACE_QUIT: false, ASK_WITHOUT_SAVE: [false, true] } });
}
