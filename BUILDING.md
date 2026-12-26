# Building Vintage Games

You need Python 3 with Pillow and Akai's [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) (made with version 1.2).

1. Put this repository into the SDK as `plugins/Vintage Games`.
2. Copy `Pinball.bin` from the folder `Content` of the release zip into `Content/`. It holds the pictures of the pinball table and is too large for this page.
3. Copy `sdk/mpc_plugin.h` over `framework/mpc_plugin.h` of the SDK. The only change: the new function `formatName()`, with which a plugin can rename its parameters while it runs. Without it the plugin
   builds and runs too, but the MPC then writes "Knob 1" when you turn a Q-Link.
4. Run these commands in the SDK folder, in this order:

```
python "plugins/Vintage Games/art/make_skin.py"
python tools/build.py "plugins/Vintage Games"
```

The first command draws the skin into `skins/`, the second one builds the plugin.

| Folder | What is in it |
|---|---|
| `src/` | The plugin (`VintageGames.cpp`), Scope Tennis, Coast Run, and the way to draw on the screen (`screendraw.*`, by Jacob Sabella, MIT, with changes) |
| `src/games/` | The other games: one header with the rules and one with the picture of each |
| `art/` | Python scripts that draw the skin. `art/devices/` holds pictures calculated with `panels.cpp` and `live_panels.cpp` (small path tracers) |
| `art/manual/` | Texts and script of the PDF manuals |
| `Content/` | The music of Coast Run, made by `art/music.py`, and the pictures of Beat Belt and Pinball |
| `test/` | The tests, and scripts that draw a page on the PC |
| `browser_images/` | The tile of the Sounds page, made by `art/arcade_tile.py` |

The pictures in `Content/*.bin`, `src/games/space_pictures.h` and `caps*.h` were calculated with own programs that are not part of this repository.

Some file names and parameter ids are older than the names of the games: `pong` is Scope Tennis, `breakout` is Break Beat Box, `duel` is Break Beat Box Duo. Many parameters belong to older versions of the games (for example all named `deca_`); they do nothing.

Please keep `uid`, the parameter ids and their order as they are. Saved projects depend on them.
