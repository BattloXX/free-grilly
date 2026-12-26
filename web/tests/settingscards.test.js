const test = require("node:test");
const assert = require("node:assert");
const fs = require("node:fs");
const path = require("node:path");

// A card that is missing from LAYOUT is built but never shown, without any error (the Loxone card was)
test("every settings card has a place on the page", () => {
  const source = fs.readFileSync(path.join(__dirname, "..", "js", "settings.js"), "utf8");
  const list = (name) => new Function("return " + source.match(new RegExp("const " + name + " = (\\[.*\\]);"))[1])();
  const cards = [...source.matchAll(/^    \{ id: "(\w+)", title:/gm)].map((match) => match[1]);
  assert.ok(cards.length >= 7);
  const placed = list("LAYOUT").flat();
  cards.forEach((id) => assert.ok(placed.includes(id), id + " is missing from LAYOUT"));
  assert.deepEqual([...placed].sort(), [...list("PHONE_ORDER")].sort());
});
