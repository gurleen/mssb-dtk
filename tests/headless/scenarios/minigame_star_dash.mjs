// Star Dash: three players and an opponent. A save has unlocked it.
import { minigame, unlocked } from "./minigame_play.mjs";
export const ports = [0, 1, 2];
export const { card, damage } = unlocked;
export default (pad) => minigame(pad, "STAR_DASH", { seed: 4, players: ports });
