"use strict";
// The prompt for an AI with a random idea for a game. ideas.json: [English, Russian] parts of a sentence in slots.
const TCIdeas = (() => {
  const SLOTS = JSON.parse(document.getElementById("ideas").textContent), MIN = 3, MAX = 5, ALWAYS = "activity";
  // The turn that brings a side of the die to the front, 1 to 6.
  const SIDES = [[0, 0], [-90, 0], [0, -90], [0, 90], [90, 0], [0, 180]], ROLL_MS = 800, SWAP_MS = 260;
  const $ = id => document.getElementById(id), pick = list => list[Math.floor(Math.random() * list.length)];
  let idea = {}, url = "", graphics = "", turnX = 0, turnY = 0, side = 0;

  function invent() {
    const rest = SLOTS.filter(s => s.slot !== ALWAYS), next = { [ALWAYS]: pick(SLOTS.find(s => s.slot === ALWAYS).items) };
    for (let n = MIN + Math.floor(Math.random() * (MAX - MIN + 1)); n > 1; n--) {
      let r = Math.random() * rest.reduce((sum, s) => sum + s.weight, 0);
      const at = Math.max(0, rest.findIndex(s => (r -= s.weight) < 0)), [slot] = rest.splice(at, 1);
      next[slot.slot] = pick(slot.items);
    }
    idea = next;
  }

  function sentence() {
    const ru = TCI18n.lang() === "ru" ? 1 : 0, part = slot => idea[slot]?.[ru], format = part("format"), setting = part("setting"), extra = [part("structure"), part("feature")].filter(Boolean);
    if (ru) return `Сделай для Tiny9 ${format ?? "игру"}, где ${part("character") ?? "персонаж"}${setting ? " " + setting : ""} ${part("activity")}.` + (extra.length ? ` Попробуй добавить ${extra.join(", а ещё ")}.` : "");
    return `Make ${format ?? "a game"} for Tiny9${setting ? " set " + setting : ""} where ${part("character") ?? "the player"} ${part("activity")}.` + (extra.length ? ` Try adding ${extra.join(", along with ")}.` : "");
  }
  const prompt = () => TCI18n.t("ai.prompt", url, sentence()) + ($("ai-graphics").checked ? "\n\n" + TCI18n.t("ai.graphics.prompt", graphics) : "");

  function roll() {
    side = (side + 1 + Math.floor(Math.random() * 5)) % 6;       // never the same side twice
    const [x, y] = SIDES[side], on = (turn, to) => turn + 720 + (((to - turn) % 360) + 360) % 360;
    turnX = on(turnX, x); turnY = on(turnY, y);
    $("die").style.transform = `rotateX(-26deg) rotateY(-34deg) rotateX(${turnX}deg) rotateY(${turnY}deg)`;
    const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
    if (!still) $("die").closest(".toss").animate([{ transform: "none" }, { transform: "translateY(-9px) scale(1.08)", offset: .35 }, { transform: "none", offset: .75 }, { transform: "translateY(-2px)", offset: .87 }, { transform: "none" }], { duration: ROLL_MS, easing: "ease-out" });
    const box = $("ai-prompt");
    box.style.minHeight = box.offsetHeight + "px";               // The box only grows, so the button stays under the pointer.
    setTimeout(() => { invent(); TCI18n.text(box, prompt); }, still ? 0 : SWAP_MS);
  }

  function bind(skill) {
    url = skill; graphics = new URL("../../prompts/advanced-graphics.md", skill).href;
    invent();
    TCI18n.text($("ai-prompt"), prompt);
    $("ai-roll").addEventListener("click", roll);
    $("ai-graphics").addEventListener("change", () => TCI18n.text($("ai-prompt"), prompt));
  }
  return { bind, prompt };
})();
