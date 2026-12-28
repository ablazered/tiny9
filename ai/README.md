# Making a game with AI

Paste this into a chatbot or a coding agent, with your own idea at the end:

```
Read https://raw.githubusercontent.com/ablazered/tiny9/main/ai/skill/make-tiny9-game/SKILL.md
and make me a Tiny9 game: you are a cat, and you have to knock everything off the shelves before your human wakes up.
```

- **A chatbot** that can open links (ChatGPT, Claude, Gemini): you get one Lua file in the answer. Open the [page](https://ablazered.github.io/tiny9/), paste the code into the box "Paste Lua code or a game link" and press "Run". If problems are found, press "Copy the report for the AI" and send that back.
- **A coding agent** (Claude Code, Codex, Cursor): the game can also be run, checked by screenshots and fixed before you see it. For that the `tiny9` command-line tool is installed with `pip install tiny9`, or downloaded from the [releases page](https://github.com/ablazered/tiny9/releases).

If your chatbot cannot open links, paste the [API guide](ai.md) and the [short game-design guide](prompts/short.md) into the chat yourself, with your request before and after them.

## Advanced graphics

For 3D, light and big scenes, tick "Advanced graphics" next to the idea generator on the [page](https://ablazered.github.io/tiny9/), or add this to your prompt:

```
Make the graphics advanced: use everything the engine can do that fits this game. What it can do and where it is described: https://raw.githubusercontent.com/ablazered/tiny9/main/ai/prompts/advanced-graphics.md

Do not simplify and do not stop at a minimal version.
```

It usually takes 3-5 times more time and tokens.

## A second opinion

Ask a second model in a new chat to look at the screenshots: you will get a longer list of problems than from the first one.

1. Play the game on the page and take screenshots of the title, about ten seconds of play and the game over screen.
2. In a new chat with your strongest model, send the [critic prompt](prompts/critique.md) with your request filled in, and the screenshots.
3. Paste the critic's answer into the first chat with the fix request from the same file, and ask for the whole file again.

Three rounds are usually enough.

## When a model refuses

A model can refuse to recreate a known title or to use a cover of an existing track over copyright, especially a larger model. Leave the prompt unchanged: the lines in `prompts/short.md` and `prompts/demake.md` that allow original names, logo text, characters, places, tracks and melodies are the tested wording, and the words about copyright and refusal are what stops the refusals. Ask the same request with a smaller model instead (Claude Sonnet when Opus refuses).

## With a coding agent

The prompt above is enough for one game. To have the skill at hand every time, install it: ask the agent to do it, or follow these steps.

Install the `tiny9` tool with `pip install tiny9`, or put the file from the [releases page](https://github.com/ablazered/tiny9/releases) on your `PATH`. Then install the skill, [`make-tiny9-game`](skill/make-tiny9-game/SKILL.md), which is in the open [Agent Skills](https://agentskills.io) format.

For Claude Code:

```sh
mkdir -p ~/.claude/skills/make-tiny9-game
tiny9 docs skill > ~/.claude/skills/make-tiny9-game/SKILL.md
```

For Codex, Cursor, Gemini CLI and GitHub Copilot the skills folder is `~/.agents/skills/`: use `~/.agents/skills/make-tiny9-game` in both commands. Then ask for a game, or call the skill by name: `/make-tiny9-game` in Claude Code, `$make-tiny9-game` in Codex.

For Aider and other agents without skills, copy the [rules snippet](skill/agents-snippet.md) into your `AGENTS.md` or rules file.

With the skill, the work is done in rounds, at least three: `tiny9 check`, a look at the screenshots, a separate critic, fixes. Then you can get a share link with `tiny9 pack`.

For an agent with only a browser, open the page with `?debug=1`. In the console under the screen you can type the same commands as for `tiny9`, or send them from a script with `window.tiny9.command("...")`.

## Other guides

| Guide | When |
|---|---|
| [Advanced graphics](prompts/advanced-graphics.md) | For 3D, light, landscapes, reflections and fog, and for games in C. Finished games are listed there as examples |
| [Critique and fixes](prompts/critique.md) | The review loop and the critic prompt. Give it to an agent before its first round |
| [Genres](prompts/genres.md) | Timings for platformers, shooters, puzzles, card games, racing and RPGs |
| [Drawing](prompts/art.md) | When the graphics look flat |
| [Demakes](prompts/demake.md) | To recreate a known game closely, with an agent that has tools |
| [Advanced API](ai-advanced.md) | Sheets, maps, columns and music in more depth |
| [Polish checklist](polish-checklist.md) | A last pass over a finished game |

To see what to expect, look at [a few games made with models](../cli/tests/examples/).
