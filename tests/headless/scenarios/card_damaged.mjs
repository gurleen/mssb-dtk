// A save with a wrong byte. At boot: does not delete it, does not go on without a save, deletes it and makes a new one.
export const card = "build/reference/cards/card_challenge.raw";
export const damage = [0xD700];
export default function* (pad) {
  yield* pad.passTitle({ answers: { ASK_DELETE_BAD_FILE: [false, true], ASK_WITHOUT_SAVE: false } });
}
