// The title without any input: a demo match that Start ends, then a second one that ends by itself, then on to the main menu.
export default function* (pad) {
  const { game } = pad, demo = () => game.loaded("game") && game.mode === "DEMO";
  yield* pad.until(demo, "the first demo match");
  yield* pad.wait(1200);
  yield* pad.press("START", 2);
  yield* pad.until(() => !game.loaded("game"), "the demo to end");
  yield* pad.until(demo, "the second demo match");
  yield* pad.until(() => !game.loaded("game"), "it to end by itself", 9000);
  yield* pad.passTitle();
}
