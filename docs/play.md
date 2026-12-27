# Playing

Open the [Tiny9 page](https://ablazered.github.io/tiny9/) and pick a game. Sound is off until your first key press or tap. The page is a single HTML file, so to use it offline, download `index.html` from the [releases page](https://github.com/ablazered/tiny9/releases).

## Controls

| Button | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad or left stick |
| A | Z (also C, N) | Right face button |
| B | X (also V, M) | Bottom face button |
| X | A | Top face button |
| Y | S | Left face button |
| START, SELECT | Enter, Shift | Start, Back |
| MENU | Esc, Backspace | Center button |

On a phone the buttons are under the screen, or on both sides of it when you turn the phone sideways. Press "Full screen" under the console for a bigger picture. Next to it you can choose the screen, its colors and the dithering. The dithering can be changed while a game with colors or grays is running. In Firefox and Safari on a computer, Esc leaves full screen, so open the menu with Backspace there. MENU opens the system menu: volume, inverted colors, language, help for the current game, and a way back to the game list. Hold MENU and press up or down to change the volume, B to mute, X to swap black and white. All of these are under "Shortcuts" in the menu of the game list.

Saves are kept in your browser, separately for each game. If you leave a game halfway, you continue where you stopped the next time you open it. You lose the saves if you clear the site data in your browser.

## Your own files

Press "Choose a file" under "Add a game", drop the file on the console, or pick "Choose a file" on the shelf "Add a game" at the end of the game list.

| File | Opens in |
|---|---|
| `.ch8`, `.sc8`, `.xo8` | CHIP-8 |
| `.tap`, `.z80`, `.sna` | ZX Spectrum 48K |
| `.gb`, `.gbc` | Game Boy (`.gbc` games play in grayscale, as on the original Game Boy) |
| `.nes` | NES |
| `.sms`, `.gg`, `.sg` | Master System, Game Gear, SG-1000 |
| `.md`, `.gen`, `.bin`, `.smd` | Mega Drive (Genesis), in the browser only |
| `.ngp`, `.ngc`, `.ngpc` | Neo Geo Pocket, Neo Geo Pocket Color |
| `.lua`, `.t9` | Tiny9 |

For any other extension, you are asked which emulator to open the file with. A `.t9` or `.lua` file, a link and pasted code start at once. After a file for an emulator or a game received by sound (acoustic modem) you get the question "Start it now?": press A to start it, or B to keep it on its shelf with the cursor on it. If you added several games, you get the list "My games" with the cursor on the last one. The file is kept in your browser and is never sent anywhere. See [emulators and compatibility layers](platforms.md) for what each one can and can't run.

The repository contains no ROMs. The CHIP-8, ZX Spectrum, Game Boy, NES, Master System, Mega Drive and Neo Geo Pocket games on the page are free homebrew games, downloaded when the page is built. I don't encourage piracy. In particular, please don't type the name of your favorite childhood game followed by "rom" into a search engine.

## Sharing

Paste Lua code into the box "Paste Lua code or a game link", press "Run", then press "Copy link" under "Share this game". The whole game is in the link, which can be at most 64,000 characters long.

The link to a game that comes with the page is short, for example `https://ablazered.github.io/tiny9/?cart=ksp`.

To play a shared game, open its link or paste it into the same box. You can also paste the address of a `.lua` or `.t9` file, including the page of a file on GitHub or a gist with a single file. On other sites it works if they allow downloads from other pages (CORS).

You can add these to the page address:

| Address | Effect |
|---|---|
| `?cart=ksp` | Starts one game by its id |
| `?board=esp32s3-st7305-400x300` | Shows the screen of another board (run `tiny9 boards` to see the ids) |
| `?embed=1` | Only the screen and buttons, for embedding in an `<iframe>` |
| `?debug=1` | A text console under the screen that accepts `tiny9` commands |
| `#cart=...` | A shared game |
