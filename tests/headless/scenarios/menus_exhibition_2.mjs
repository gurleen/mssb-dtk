// Two players press random buttons on the captain and character screens and leave them again.
import { roam } from "./random_menus.mjs";

export const ports = [0, 1];

export default (pad) => roam(pad, "EXHIBITION", { seed: 7, polls: 3500, ports, done: () => pad.game.loaded("game") });
