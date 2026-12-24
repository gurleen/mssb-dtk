// Wall Ball: three players and an opponent.
import { minigame, playWell } from "./minigame_play.mjs";
export const ports = [0, 1, 2];
export default (pad) => minigame(pad, "WALLBALL", { seed: 4, players: ports, extra: 1, play: playWell });
