// A card that was formatted for Japanese names. The game offers to format it.
export const card = "empty";
export const damage = [[0x25, 1], [0x1FD, 1], [0x1FF, 0x3F]]; // the encoding and its checksum
export default function* (pad) {
  yield* pad.passTitle({ answers: { ASK_FORMAT_ENCODING: [false, true], ASK_WITHOUT_SAVE: false } });
}
