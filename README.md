# Amiga-MahjongDeluxe

Native Mahjong Solitaire for classic Amiga computers.

## English
**Download:** [GitHub](https://github.com/martinhermesdorf-lab/mahjongdeluxe-amiga/releases/latest) · [itch.io](https://ghost-cologne.itch.io/mahjong-deluxe) · [Aminet (V1.1, V1.3 will follow)](https://aminet.net/package/game/think/MahjongDeluxe1.1)

Current version: **V1.3 GCC** (2 January 2027). Target: AmigaOS 3.x, 68030, RTG/Picasso96 (or AGA as a fallback), 16 MB Fast RAM, 1 MB Chip RAM. C and 68k assembly, built with GCC only ([build instructions](docs/BUILD-GCC.md)). 200 layouts (70 easy, 70 medium, 60 hard), five tile sets, tile shadows, graphical menus, Relax and Timed modes, hints, undo, shuffle notification, level completion, persistent progress, resume of an unfinished game, level selection with previews, English and German texts, selectable fullscreen screen mode, tile set preview, six selectable backgrounds, music and sound effects. The beta of V1.3 was tested on real Amigas, with PiStorm and with a 68030 and AGA, and in FS-UAE.

### Changes in V1.3
- Sharper tiles with larger, clearer symbols. They are stored in twice the resolution and reduced to exactly the size on the screen.
- Backgrounds in true 4:3 (768 x 576). The game fills the whole screen on 4:3 screens and on AGA; wider screens keep margins at the sides.
- The buttons are in the header. The bar at the bottom is gone, which leaves more room for the board.

### Changes in V1.2
- 200 levels instead of 201. All but level 1, the turtle, are new: geometric shapes, patterns, animals, buildings and objects in clearly different outlines.
- The levels are sorted by difficulty: 70 easy, 70 medium, 60 hard.
- Ticks and scores start afresh, except for level 1. Settings are taken over from V1.1, whose files stay untouched.
- A game left unfinished in V1.1 cannot be continued.

Without a usable graphics card the game opens an AGA screen of 640 x 512 in 256 colours by itself. Ctrl+A switches between graphics card and AGA screen; the argument or tool type `AGA` forces the AGA screen. `tools/aga_palettes.py` computes its palettes, `tools/aga_pack.py` its ready made title and menu pictures; run both again after changing the pictures.

## Deutsch
**Download:** [GitHub](https://github.com/martinhermesdorf-lab/mahjongdeluxe-amiga/releases/latest) · [itch.io](https://ghost-cologne.itch.io/mahjong-deluxe) · [Aminet (V1.1, V1.3 folgt)](https://aminet.net/package/game/think/MahjongDeluxe1.1)

Aktuelle Version: **V1.3 GCC** (2. Januar 2027) mit 200 Leveln (70 leicht, 70 mittel, 60 schwer), deutschen und englischen Menüs, Level-Auswahl mit Vorschau, Fortsetzen angefangener Spiele, fünf Steinsets, Schatten der Steine, sechs wählbaren Hintergründen, Musik und Soundeffekten. Ohne nutzbare Grafikkarte wechselt das Spiel von selbst auf einen AGA-Bildschirm mit 640 x 512 in 256 Farben; Strg+A schaltet von Hand um. Gebaut ausschließlich mit GCC. Die Beta der V1.3 wurde auf echten Amigas getestet, mit PiStorm und mit 68030 und AGA, und in FS-UAE.

### Neu in V1.3
- Schärfere Steine mit größeren, klareren Symbolen. Sie werden in doppelter Auflösung gespeichert und genau auf die Bildschirmgröße verkleinert.
- Hintergründe in echtem 4:3 (768 x 576). Auf 4:3-Bildschirmen und auf AGA füllt das Spiel den ganzen Bildschirm, auf breiteren bleiben Ränder an den Seiten.
- Die Knöpfe stehen im Kopf. Die untere Leiste ist weggefallen, das Spielfeld hat mehr Platz.

### Neu in V1.2
- 200 statt 201 Level. Bis auf Level 1, die Schildkröte, sind alle neu: geometrische Formen, Muster, Tiere, Gebäude und Gegenstände mit deutlich verschiedenen Umrissen.
- Die Level sind nach Schwierigkeit sortiert: 70 leichte, 70 mittlere, 60 schwere.
- Häkchen und Punkte beginnen neu, außer bei Level 1. Die Einstellungen werden aus der V1.1 übernommen, deren Dateien unverändert bleiben.
- Ein in der V1.1 angefangenes Spiel lässt sich nicht fortsetzen.

## Repository status
This repository starts with V1.0; the development before it is summarised in the [changelog](CHANGELOG.md). See also the [roadmap](docs/ROADMAP.md).

## Levels
Level 1 is the traditional turtle. The other 199 are geometric shapes, patterns and small pictures, drawn for this game in `tools/level_shapes.py`. `tools/generate_levels.py` checks them, sorts them by difficulty and writes `src/levels.h`. They are new in V1.2.

## Sound
Effects (`assets/*.8svx`) and music (`assets/music.mod`) are original and synthesised by `tools/make_sounds.py`. They can be replaced: effects as uncompressed 8 bit mono IFF 8SVX with 4000 to 28000 Hz, music as a four channel ProTracker module. Playback uses [PFPlayer (PaulaFrame)](https://github.com/Foxxxxman/pfplayer) 0.2.4 by Foxman (`third_party/paulaframe`), a prebuilt object that is free for any use; its source is not published, see [LICENSE-EXCEPTION.txt](LICENSE-EXCEPTION.txt). M (in the game) or J (anywhere) switches the music, K the effects.

## Backgrounds
Koi Pond, River Valley, Stone Garden, Old Shrine, Fox Priestess and Golden Dragon. Options shows a small picture of the current one; click it or press B (in Options or in the game) for the next. River Valley is an original 3D scene, modelled and rendered with Blender by `tools/make_backgrounds.py`. Koi Pond, Stone Garden, Old Shrine, Fox Priestess and Golden Dragon were generated by the project owner with ChatGPT. `tools/background_assets.py` turns the pictures into game files.

## Aminet package
`make` and then `python3 tools/make_aminet.py OUTDIR` builds the drawer with icons, `MahjongDeluxe.lha` and `MahjongDeluxe.readme` (texts in `aminet/`). It uploads nothing. The archive contains the source code.

## Licensing / Lizenzierung
Original code GPL-3.0-or-later with an [additional permission](LICENSE-EXCEPTION.txt) for linking PFPlayer by Foxman; original assets and documentation CC BY-SA 4.0 where rights permit. Origins of all assets: [LICENSE-ASSETS.txt](LICENSE-ASSETS.txt).
