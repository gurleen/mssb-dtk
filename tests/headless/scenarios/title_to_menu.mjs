// Start at the title, on without a memory card, then up and down in the main menu with the D-pad and the sticks.
export const ports = [0];

export default function* (pad) {
  const { game } = pad;
  yield* pad.passTitle();
  yield* pad.screen("MAIN_MENU", 2); // MAIN_MENU_INPUT
  pad.note(game.status());
  for (const button of ["DOWN", "DOWN", "DOWN", "UP"]) {
    yield* pad.menu(button);
    pad.note(game.status());
  }
  for (const stick of [[0, -80], [0, 90], [0, -20], [60, 0]]) { // far enough, far enough, inside the dead zone, sideways
    yield* pad.until(() => game.menuReady, "the menu to take the stick");
    yield* pad.press("-", 8, { stick });
    yield* pad.wait(8);
    pad.note(game.status());
  }
  yield* pad.press("-", 8, { c: [0, -80] });
}
