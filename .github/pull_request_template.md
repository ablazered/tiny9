## What and why

<!-- What does this change, and why? Link the issue if there is one. -->

## What you ran

<!-- The commands and what they reported, for example `./t9 test`, `./t9 build`, `tiny9 check game.lua`, `./t9 firmware BOARD`. -->

## Checklist

- [ ] `./t9 test` and `./t9 build` pass (or the change cannot affect them)
- [ ] A game: `tiny9 check` passes, and the license of the code and of every asset is stated
- [ ] A board: `python3 boards/tools/board_gen.py` was run and the generated files are committed, and `status` is accurate
- [ ] An engine change keeps the frozen specification (`docs/versioning.md`): a cart written against 1.0 still runs, and nothing in the API or the cart format is removed or changes its meaning
- [ ] Written with a language model: yes / no. If yes, the tool or model is named here: 
