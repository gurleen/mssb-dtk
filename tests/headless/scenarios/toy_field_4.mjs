// Toy Field: four players, one inning, to the results.
import { toyField } from "./minigame_play.mjs";
export const ports = [0, 1, 2, 3];
export default (pad) => toyField(pad, { seed: 4, players: ports });
