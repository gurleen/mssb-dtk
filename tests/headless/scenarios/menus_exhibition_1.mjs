// One player goes with random presses from the captains to the start of an exhibition match, and back out of some screens on the way.
import { roam } from "./random_menus.mjs";

export default (pad) => roam(pad, "EXHIBITION", { seed: 1, polls: 4500, done: () => pad.game.loaded("game"), keys: "A:12 START:3 UP DOWN LEFT RIGHT B X Y Z R L" });
