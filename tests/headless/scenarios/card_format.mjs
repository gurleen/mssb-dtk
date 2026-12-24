// A card that was never formatted. At boot: formats it only when asked again, and makes the save only when asked again.
export const card = "unformatted";
export default function* (pad) {
  yield* pad.passTitle({ answers: { ASK_FORMAT_BROKEN: [false, true], ASK_CREATE_FILE: [false, true], ASK_WITHOUT_SAVE: false } });
}
