# The Binding of Isaac

A black and white demake of The Binding of Isaac (Edmund McMillen and Florian Himsl, 2011) and its remake The Binding of Isaac: Rebirth (Nicalis, 2014). Isaac fights through randomly built floors of rooms, from the Basement to the Womb and beyond. His tears change with every item he picks up, and the changes stack. There are shops, devil and angel deals, cards and pills, and three difficulties.

You need an ESP32-S3 board.

## Controls

| Button | Action |
|---|---|
| D-pad | move |
| X / B / Y / A | cry tears up / down / left / right |
| SELECT | drop a bomb |
| START | use the active item |
| SELECT + START | use the card or pill |

The doors open when the room is cleared, bombs open cracked walls, and keys open locked doors and gold chests. To buy an item, walk over its price (devil deals cost heart containers). Find the boss of each floor and take the trapdoor.

## Build

To build and pack the cart, run `sh pack.sh`. You need the `tiny9` tool in `cli/dist/`.

## Rights

This is an unofficial, non-commercial fan demake. It is free, has no advertising and no monetization, and is not affiliated with, endorsed by or sponsored by Edmund McMillen, Florian Himsl or Nicalis.

The Binding of Isaac is © Edmund McMillen and Florian Himsl. The Binding of Isaac: Rebirth is © Nicalis and Edmund McMillen. The names of the items, enemies, bosses, floors, characters, cards and pills and the item quotes follow the original games. The sprites in `art/*.lua` are 1-bit pixel art drawn for this demake.

Every place has its own song. The songs are covers of the soundtracks by Danny Baranowsky (The Binding of Isaac and Wrath of the Lamb) and Ridiculon (Rebirth: "Genesis 22:10" on the title and "Devoid" in the Dark Room). The compositions are © Danny Baranowsky and Ridiculon. The melodies, the basses and the rhythms follow the originals. The chords and the instruments are arranged for this demake.

- From MIDI or note files: Sacrificial and Greed (MIDI by Raytay286, vgmusic.com), Pride (BitMidi), Genesis 22:10 (Online Sequencer 5755716) and Repentant (Online Sequencer 2129564).
- Transcribed from recordings of the soundtrack: the other songs.
