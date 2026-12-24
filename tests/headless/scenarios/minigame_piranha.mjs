// Piranha Panic: two players and two opponents.
import { minigame, playWell } from "./minigame_play.mjs";
export const ports = [0, 1];
export default (pad) => minigame(pad, "PIRANHA_PANIC", { seed: 5, players: ports, extra: 2, play: playWell });
