# The Ur-Quan Masters: first-person 3D planet landings

An unofficial mod of [The Ur-Quan Masters](https://sc2.sourceforge.net/) 0.8.0 (the open-source
Star Control II) that turns planet landings into a first-person 3D trip: from orbit, through the
atmosphere, down to the ground, and back up again. Everything else in the game is unchanged.

**[Watch the demo video](https://github.com/joshHug/uqm-lander3d/releases/tag/v0.1)**

| | |
|---|---|
| ![Atmospheric entry](docs/entry.jpg) | ![An ocean world](docs/ocean.jpg) |
| ![A lava world](docs/lava.jpg) | ![Local wildlife](docs/monsters.jpg) |

The original game code still decides damage, pickups and hazards. The mod draws the result in 3D,
with terrain built from each planet's own map. Steering is smooth instead of 16-directional, you can
drive in reverse, and shots go exactly where you look. Press **F3** at any time for the classic 2D view.

## Build and run

You need a GPU with OpenGL 4.1 and SDL2. This has only been built and tested on an Apple Silicon Mac.
The code is meant to be portable, but Linux and Windows are untested.

**1. Install the prerequisites (macOS).** Install Xcode's command line tools and
[Homebrew](https://brew.sh), then:

```bash
xcode-select --install
brew install libogg libpng libvorbis sdl2
```

For other systems, see [sc2/INSTALL](sc2/INSTALL).

**2. Get the code.** The game's graphics, music and voices are included, so nothing else is needed.

```bash
git clone --depth 1 https://github.com/joshHug/uqm-lander3d.git
cd uqm-lander3d/sc2
```

**3. Build.** The first run shows a settings menu. The defaults are fine: press Enter to accept them.

```bash
./build.sh uqm
```

**4. Play.** Run it from the `sc2` folder so it finds its content:

```bash
./uqm-debug
```

The default is a debug build, which runs fine. If you pick the release build in the settings menu, the
program is called `uqm` instead.

## How to land

Start a new game, fly to a planet and enter orbit. Choose **Scan**, then **Dispatch**, pick a spot, and
confirm. The window grows for the landing and shrinks back afterwards.

| Key (default "Arrows" controls) | Action |
|---|---|
| Up / Down | Drive forward / reverse |
| Left / Right | Turn |
| Return or Right Ctrl | Fire. Hold during descent or ascent to speed it up |
| Right Shift | Take off |
| F3 | Switch between 3D and classic 2D (remembered) |
| F11 | Full screen |

Lightning, earthquakes, fires and most of the wildlife will kill your crew, as in the original.

## Known limits

- Tested mostly with scripted play on about a dozen worlds, not a full playthrough.
- If OpenGL 4.1 isn't available, landings are meant to fall back to the classic view. That path is untested.

## What was changed

New files, all in `sc2/src/uqm/planets/`: `lander3d.c` (renderer), `lander3d_models.c` (models),
`lander3d_shaders.h` and `lander3d.h`. Existing files that were changed each say so, with a date, at the
top. There are also small build fixes for Apple Silicon and recent Xcode. For the full list, compare
against upstream commit `d6583f225`:

```bash
git fetch --unshallow
git diff d6583f225 HEAD --stat
```

## The prompt

The mod was made with Claude Code. This was the first prompt, word for word:

> mod the copy of urquan masters on this computer so that the lander levels are a full 3D first person experience in higher resolution than usual. it should go from orbit to ground good luck

A few short follow-up messages came after it.

## License and credits

The Ur-Quan Masters is copyright (C) 1992, 2002 Toys for Bob, Inc. It was created by Paul Reiche III and
Fred Ford, and is maintained by [The Ur-Quan Masters project](https://sourceforge.net/projects/sc2/).
See [sc2/AUTHORS](sc2/AUTHORS) for everyone involved. This mod is not affiliated with or endorsed by them.

- **Code**, including everything added by this mod: GNU General Public License, version 2 or later.
- **Content** (graphics, sounds, music, voices, dialogue), and the screenshots and demo video made from it:
  [Creative Commons Attribution-NonCommercial-ShareAlike 2.5](https://creativecommons.org/licenses/by-nc-sa/2.5/).
  It is copyright (C) 1992, 1993, 2002 Toys for Bob, Inc. or its respective creators.
  **Non-commercial use only.** The content files are unmodified.
- **Documentation**: [Creative Commons Attribution 2.0](https://creativecommons.org/licenses/by/2.0/).

The full texts are in [LICENSE](LICENSE), a copy of the original [sc2/COPYING](sc2/COPYING). There is no
warranty.

The 3D mod was written by Claude (Anthropic's AI model) at Josh Hug's direction.
