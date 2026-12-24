// Toy Field: one player and three opponents, one inning, to the results.
import { toyField } from "./minigame_play.mjs";
const place = "IntendedLocation of a CPU fielder is what the last calls left on the stack: addresses, almost 0 as floats";
const direction = "a CPU fielder faces away from what other calls left on the stack, see minigameLeftoverZ in fielder.c";
export const allow = [
  ...["3298-3325", "3890-3908"].map((range) => `${range} game:g_Fielders ${direction}`),
  ...["3807-3824", "5201-5218", "6176-6195", "7396-7415", "11445-11462"].map((range) => `${range} game:g_Fielders ${place}`),
];
export default (pad) => toyField(pad);
