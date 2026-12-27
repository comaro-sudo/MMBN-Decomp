# What Gemini does, in plain words

Written 2026-12-27 for anyone new to the project, no programming background needed. The technical version is in [`plan/decomp/09-cprep-queue.md`](../plan/decomp/09-cprep-queue.md) and the `decomp/notes/handoff-*.md` files.

**In one line:** Gemini is translating the game's original code, piece by piece, into code people can read.

## The starting point

Mega Man Battle Network 4 is stored on the cartridge as **machine code**: millions of tiny instructions like "load this number", "add 1" or "jump over there". The GBA's chip runs them fine, but for a person they're like a book written in barcodes.

## Gemini's job: one "cprep" round at a time

1. **Pick a topic.** Claude writes a handoff that names the topic, for example "how a hit takes HP away" or "Mega Man's emotions and Full Synchro".
2. **Find the functions.** Gemini locates the pieces of machine code that handle that topic. A *function* is a small recipe, like "subtract damage from HP, but never go below 0".
3. **Rewrite each one in C,** a language people can read. It has to do *exactly* the same thing, including the game's weird quirks and bugs. If the original does something strange when a timer hits 255, the C has to do the same strange thing.
4. **Write a test for each one,** such as "if HP is 1 and the damage is 50, HP should be 0".
5. **Check that nothing broke.** It rebuilds both games, Red Sun and Blue Moon, from the source and confirms they match the real cartridges byte for byte.
6. **Write a report back** saying what it did, what it's sure about and what it's guessing. Then Claude checks its work.

## Why do it

- **Ports.** Once a function is in C, the PC version (and later Wii U and 3DS) can run it directly instead of emulating the GBA chip. That's faster and easier to change.
- **Understanding.** Each round also turns up how the game really works. For example, round 21 found the exact code that puts MegaMan into Full Synchro when you land a counter hit.
- **Mods.** Readable code makes patches like Custom3 and StatMAX much easier and safer to build.

## Where Claude's agents come in

Gemini's C is just text until something checks it against the real game. Claude's "hook batch" agents (N1, N2, ... N14 so far) plug each C function into the PC version. While the game runs, both the original code and the C run and must give the same answer, millions of times. If they ever disagree, that's a bug to fix, and it goes into Gemini's next round. Batch N14, for example, found four of those.

## Where it's at (2026-12-27)

- 22 rounds done so far, out of about 47 planned.
- Each round adds about 10-20 functions.
- Round 24 is next: the battle runners, the code that runs every fighter's actions each frame.
