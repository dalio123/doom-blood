# Contributing

Bug reports and fixes are welcome.

## Reporting a bug

Say which version and system you use, which WAD, the level, and what you did. A saved game from just before the problem helps a lot. Never
attach a WAD from a game that is sold; Freedoom is fine.

## Changing the code

1. Read [how the code works](docs/ARCHITECTURE.md) and [how to build](docs/BUILDING.md).
2. Keep the original's behaviour, including its quirks: demos only play back correctly if every random number and every rounding is the same.
3. Before and after a change, run `blood check`, `blood test`, and `doom --trace` on the demos in your WAD. The traces should be identical,
   unless the change is meant to affect play. [TESTING.md](docs/TESTING.md) explains the commands.
4. If you change `src/web.blood`, `web/doom.js` or `app/main.c`, compare the builds with the shared session too.

**Style**
- Give every public function and type a `///` comment that says what a reader can't see from its name.
- Don't edit the generated files (`info`, `tables`, `strings`, `names`, `audiotab`). Change the script in `tools` and run it again.
- Use `@overflow(wrap)` only where the original relies on wraparound.

Never commit a WAD, a signing key or a built program.

By contributing you agree that your work is released under the GNU GPL, version 2 or later.
