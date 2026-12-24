// Barrel Batter: two players.
import { minigame, playWell } from "./minigame_play.mjs";
export const ports = [0, 1];
export default (pad) => minigame(pad, "BARREL_BATTER", { seed: 6, players: ports, play: playWell });
