# Security policy

Security fixes are released for the latest Tiny9 1.0.x version.

## Reporting a problem

Report security problems through GitHub's private vulnerability reporting: open the Security tab of this repository and choose Report a vulnerability. Keep the report out of public issues.

Include the version or commit you used, what you tried and what happened. Attach a cartridge or a short script that reproduces the problem.

We aim to reply within two weeks and release the fix in a new 1.0.x version, with credit to you unless you'd rather we didn't.

## In scope

These are the kinds of problems we'd like you to report:

- A crafted `.t9` file makes the parser or loader read or write outside its buffers, hang, or do more than the format allows.
- A cartridge, share link or page parameter runs JavaScript in the page or sends data anywhere.
- A problem with the sound modem or Wi-Fi receiver, the two ways a board receives cartridges from outside. Memory errors, accepting cartridges that fail their checks, and damage to saves or flash are all in scope here.
- The `tiny9` tool has a memory error when reading a cartridge, ROM or picture.

## Out of scope

- Machine code inside a cartridge (`engine/aot/README.md`). It is deliberately run without isolation, so the player is asked to confirm on the board before machine code from a cartridge they installed is run.
- A program that wastes only its own execution time or memory. Both are limited by the engine.
- A bug in unmodified code in `engine/third_party/`, which you should report upstream. Bugs in our patches (listed in `engine/third_party/README.md`) are in scope.
- An attack that needs physical access to the board, such as reading flash over USB.
- A problem in a game or ROM downloaded from another project during the build. Report it to that project's authors.
