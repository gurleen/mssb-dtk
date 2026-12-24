// Chain Chomp Sprint alone at the third difficulty.
import { minigame, playWell, unlocked } from "./minigame_play.mjs";
export const { card, damage } = unlocked;
export default (pad) => minigame(pad, "CHAINCHOMP_SPRINT", { seed: 2, difficulty: 2, pages: 3, play: playWell });
