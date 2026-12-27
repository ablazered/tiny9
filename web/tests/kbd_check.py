from lib import OUT
from lib import rafs  # noqa: E402
LOAD = "([kind, src, id]) => tc.load(kind, new TextEncoder().encode(src), id)"
# Save format: one length byte and the text, or byte 255 for cancel. The program's update count is at offset 100.
PROGRAM = """
local n = 0
function _update()
  n = n + 1
  save_put(100, string.char(n % 255 + 1))
  if btnp(BTN_A) then kbd_open("Name?", "ab", 8) end
  local r = kbd()
  if r == false then save_put(0, "\\255") elseif r then save_put(0, string.char(#r) .. r) end
end
function _draw() cls(0) rectfill(0, 0, 5, 5, 7) end
"""
RESULT = """(() => {
  tc.flushSave();
  const s = atob(localStorage.getItem('tc-save-v1:kbd-test') || '');
  if (!s) return null;
  const b = Uint8Array.from(s, c => c.charCodeAt(0));
  return b[0] === 255 ? 'canceled' : new TextDecoder().decode(b.slice(1, 1 + b[0]));
})()"""
OPEN = "tc.exports.kbd_active()"
UPDATES = "(() => { tc.flushSave(); const s = atob(localStorage.getItem('tc-save-v1:kbd-test') || ''); return s.length > 100 ? s.charCodeAt(100) : -1; })()"


def check_kbd(env) -> None:
    expect, tap_key = env.expect, env.tap_key
    page = env.page(env.page_url, "kbd")
    page.evaluate("localStorage.removeItem('tc-save-v1:kbd-test')")
    page.evaluate(LOAD, ["lua", PROGRAM, "kbd-test"])
    rafs(page, 18)
    expect(page.evaluate("tc.error()") is None and page.evaluate(OPEN) == 0, "kbd: the program runs and no keyboard is open")

    tap_key(page, "z")
    rafs(page, 20)
    expect(page.evaluate(OPEN) == 1, "kbd: kbd_open opens the keyboard after the frame")
    page.screenshot(path=str(OUT / "web-kbd-open.png"))
    n = page.evaluate(UPDATES)
    rafs(page, 20)
    expect(page.evaluate(UPDATES) == n, "kbd: the program gets no update while the keyboard is open")

    page.keyboard.type("zxas")
    page.keyboard.press("Backspace")
    page.evaluate("dispatchEvent(new KeyboardEvent('keydown', { key: 'é', code: 'Semicolon', bubbles: true }))")
    page.keyboard.press("ArrowRight")
    page.keyboard.press("Tab")
    rafs(page, 10)
    expect(page.evaluate(OPEN) == 1, "kbd: typing and the arrows leave the keyboard open (Shift and Enter are not buttons)")
    page.screenshot(path=str(OUT / "web-kbd-typed.png"))
    page.keyboard.press("Enter")
    rafs(page, 24)
    expect(page.evaluate(OPEN) == 0, "kbd: Enter is done")
    result = page.evaluate(RESULT)
    expect(result == "abzxaé", f"kbd: the program reads the typed text ({result!r})")
    expect(page.evaluate(UPDATES) != n, "kbd: the program runs again")

    tap_key(page, "z")
    rafs(page, 20)
    expect(page.evaluate(OPEN) == 1, "kbd: a second entry opens (the pad keys worked again after the first)")
    page.keyboard.press("Escape")
    rafs(page, 24)
    expect(page.evaluate(OPEN) == 0 and page.evaluate(RESULT) == "canceled", f"kbd: Esc cancels ({page.evaluate(RESULT)!r})")
    n = page.evaluate(UPDATES)
    rafs(page, 20)
    expect(page.evaluate(UPDATES) != n, "kbd: the system menu did not open: the program is running")

    tap_key(page, "z")
    rafs(page, 20)
    page.keyboard.press("Backspace"); page.keyboard.press("Backspace"); page.keyboard.press("Backspace")
    page.evaluate("dispatchEvent(new KeyboardEvent('keydown', { key: '😀', code: 'KeyE', bubbles: true }))")
    page.keyboard.press("Enter")
    rafs(page, 24)
    expect(page.evaluate(RESULT) == "", f"kbd: Backspace deletes the default, a character the font lacks is not typed ({page.evaluate(RESULT)!r})")
    page.close()
