# Building Vintage Games

You need Python 3 with Pillow and Akai's [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) (made with version 1.2).

1. Put this repository into the SDK as `plugins/Vintage Games`.
2. Run these commands in the SDK folder, in this order:

```
python "plugins/Vintage Games/art/make_skin.py"
python tools/build.py "plugins/Vintage Games"
```

The first command draws the skin into `skins/`, the second one builds the plugin.

| Folder | What is in it |
|---|---|
| `src/` | The plugin (`VintageGames.cpp`) and one header with the rules of each game |
| `art/` | Python scripts that draw the skin. `art/devices/` and `art/factory/` hold pictures calculated with `panels.cpp` and `factory.cpp` (small path tracers); `panels_render.py` and `factory_render.py` make them again |
| `art/manual/` | Texts and script of the PDF manuals |
| `Content/` | The music of Coast Run, made by `art/music.py` |
| `test/` | A test for each game, and `preview_game.py`, which draws a page on the PC |
| `browser_images/` | The tile of the Sounds page, made by `art/arcade_tile.py` |

Some file names and parameter ids are older than the names of the games: `pong` is Scope Tennis, `breakout` is Break Beat Box, `duel` is Break Beat Box Duo. Parameters named `deca_` and `stack_` belong to games that were taken out; they do nothing.

Please keep `uid`, the parameter ids and their order as they are. Saved projects depend on them.
