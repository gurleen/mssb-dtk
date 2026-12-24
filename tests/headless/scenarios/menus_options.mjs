// The options: every row, page and value with random presses, out to the main menu and in again.
import { roam } from "./random_menus.mjs";

export default (pad) => roam(pad, "OPTIONS", { seed: 1, polls: 3000 });
