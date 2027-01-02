# Changelog / Entwicklungsverlauf

Reconstructed from project archives, archived README/test reports and previous development conversations. Reported runtime tests are not new tests performed for this document.

| Version | Changes / Änderungen | Validation |
|---|---|---|
| 0.2 | Initial project | Archive available |
| 0.3 | Native Amiga prototype, 144 tiles, mouse and keyboard | Startup and solved level reported |
| 0.4 | Title screen, Buddha/Koi background, Relax and timed modes, Undo | Timer flicker reported |
| 0.4.1 | Separate timer updates | Flicker fix reported |
| 0.5 | Resizable window, proportional rendering, two-tile gold hint | Startup failure |
| 0.5.1 DEBUG | Window startup fixes and diagnostics | Startup confirmed; timed-mode flicker |
| 0.5.2 | Offscreen rendering | User reported working |
| 0.6 | Shuffle, no-move detection, five timed shuffles, 50-point penalty, unlimited Relax shuffle | 8/8 reported tests passed |
| 0.7 | Traditional motifs, ivory tiles, mouse-driven menu | 10/10 reported tests passed |
| 0.8 | Persistent progress, timed highscores, window and settings persistence | 10/10 reported tests passed |
| 0.9 | 201 layouts including turtle, three tile sets, RTG fullscreen | Layouts replaced in 0.9.21, tile sets in 0.9.18 |
| 0.9.1 | Matching by 34 motifs instead of pair numbers | Memory corruption reported |
| 0.9.2 | Sprite cropping, drawing order and transparent text fixes | Set switching crash reported |
| 0.9.3 | Preloaded sets, removed intermediate RTG buffer | Sets 1 and 3 reported working |
| 0.9.4 | Removed problematic set 2 | Two sets retained |
| 0.9.5 | Rowwise rendering, hint outlines | Fullscreen and text regressions |
| 0.9.6 | Bitmap font, fullscreen and hint fixes | Fullscreen background missing |
| 0.9.7 | Blockwise RGB background | Slow redraw and flicker |
| 0.9.8 | Dirty-region rendering | Window flicker improved |
| 0.9.9 | Separated dirty regions | Regression testing required |
| 0.9.10 | Persistent aligned scratch buffer | Faster fullscreen; exit Guru |
| 0.9.11 | Exit cleanup and logging | Exit Guru persisted |
| 0.9.12 | RGBA background | Slow redraw; initial crash improvement |
| 0.9.13 | Replacement derived set 2, three selectable sets | Occasional exit Guru |
| 0.9.14 DEBUG | Automatic 128 KiB stack, memory-aware background allocation and composition | Automatic stack confirmed |
| 0.9.15 ASM | 68030 assembly scaling/copy, self-test and C fallback | Faster rendering; flicker remained |
| 0.9.16 ASM | Composition before visible drawing, partial hint/menu updates | User reported smooth rendering at 128 MB Fast RAM |
| 0.9.17 ASM | Persistent hint pair during selection; clears on removal of hinted tile or reset actions | Archive reports 201/201 level checks passed; Amiga runtime test pending |
| 0.9.18 ASM | Three independently redesigned tile sets: Classic Blue, Jade Classic, Classic Lilac | Hint issue reported |
| 0.9.18.1 ASM | Hint selection fix | User retest passed |
| 0.9.19 ASM | Compact tile spacing | 13/13 passed |
| 0.9.20 ASM | Graphical title and main menu | Iterative UI testing |
| 0.9.20.1–0.9.20.4 ASM | Marble, gold bitmap text, saved screen mode, smoother title and button borders | 12/13 final interim tests |
| 0.9.20.5 ASM | Direct Play, Game Settings under Options, improved small text | 15/15 passed |
| 0.9.20.6 ASM | Debug output redirected to log file; clean exit | 10/10 passed; target memory confirmed by user |

| 0.9.21 ASM | 201 newly generated layouts; 71 easy, 70 medium, 60 hard | Menu slowdown reported |
| 0.9.21.1 ASM | Bounded graphics cache | Improved, still slow |
| 0.9.21.2 ASM | Menu composition and dirty regions | Menus improved |
| 0.9.21.3 ASM | Splash optimization | 46/49 regression tests passed; progression issue |
| 0.9.21.4 ASM | Level completion menu and progression | 19/19 passed; missing shuffle notification reported |
| 0.9.21.5 ASM | No-move notification and shuffle action | 16/16 passed, target memory confirmed |
| 0.9.21.6 ASM | Purple marble HUD, antialiased text, clickable game buttons | Last VBCC/VASM build |
| 0.9.21.7 GCC | Built with GCC, GNU as, GNU ld and libnix; no vbcc, vasm or vlink code | Emulated 68030 test passed |
| 0.9.22 GCC | Screen mode requester for fullscreen, private screen | Squeezed display at 1280x1024 16M reported (FS-UAE) |
| 0.9.22.1 GCC | Screen depth taken from the mode; board composed in bands when memory is short | FS-UAE: user reported running cleanly |
| 0.9.23 GCC | Tile set preview in Options | FS-UAE: user reported working |
| 0.9.24 GCC | Music and six sound effects, switches in Options and with J and K | FS-UAE with AROS ROM, 1 MB Chip and 16 MB Fast RAM: playback, pause, exit |
| 0.9.25 GCC | Menu headings and credits centred; lettering on one baseline and no longer cut off, area-averaged when scaled down; marble calmed behind the title (it looked like a dash in front of it); credits say PRE-RELEASE VERSION | Emulated 68030 with RTG stand-in: all menu pages, two levels, 800x600 and 1280x720. FS-UAE with AROS ROM, no RTG: start and menu; user reported working |
| 0.9.26 GCC | M switches the music during the game (J still works; in the menu M stays the screen mode) | Emulated 68030 with RTG stand-in; FS-UAE with AROS ROM, no RTG: recorded audio |
| 0.9.27 GCC | Three selectable backgrounds: Koi Pond and the new Fox Shrine and River Valley (original 3D scenes). Small picture and button in Options next to the tile set, B switches in Options and during the game; the choice is saved. Only the current picture is kept in memory | Emulated 68030 with RTG stand-in: switching in window and fullscreen, restart, missing picture file, two levels. Not yet tested with Picasso96 |
| 0.9.28 GCC | Backgrounds revised: River Valley with a winding river and stony banks; Fox Shrine seen from 25 degrees further left | Emulated 68030 with RTG stand-in: switching in window and fullscreen. Not yet tested with Picasso96 |
| 0.9.29 GCC | Three more backgrounds generated by the project owner with ChatGPT: Stone Garden, Old Shrine, Fox Priestess | Emulated 68030 with RTG stand-in: all six in Options and in the game, window and fullscreen, restart. Not yet tested with Picasso96 |
| 0.9.30 GCC | Background Fox Shrine removed; Koi Pond, River Valley, Stone Garden, Old Shrine and Fox Priestess remain | Emulated 68030 with RTG stand-in: all five in Options and in the game, window and fullscreen, restart. Not yet tested with Picasso96 |
| 0.9.31 GCC | Credits name Foxman as the author of PFPlayer; licence exception for the player; version string; Aminet package with icons, guide and source code | Emulated 68030 with RTG stand-in: menu pages and one level. FS-UAE with AROS ROM, no RTG: icons read, start with a Workbench message. User reported backgrounds, tile sets, screen mode and music working in FS-UAE |
| 0.9.32 GCC | An unfinished game is saved on leaving the board and can be continued; German texts, switched under Options, German on first start if the system prefers it; level selection with pictures of the layouts and ticks for solved levels; buttons blend into the panel at any position | Emulated 68030 with RTG stand-in: save, resume, clock, damaged save files, both languages, window and fullscreen up to 1920x1080. FS-UAE with AROS ROM, no RTG: start and menu. Not yet tested with Picasso96 |
| 0.9.33 GCC | AGA fallback: without a usable graphics card the game opens a 640 x 512 screen with 256 colours, dithered with a palette for each picture; Ctrl+A, the argument `AGA` or the tool type `AGA` choose it by hand; small letters of the status lines keep their thin strokes in small windows | 0.9.32 merged by the owner. 0.9.33: scenarios in the RTG emulator with and without graphics card; FS-UAE with AROS, AGA and 1 MB Chip RAM: title, menu, board, background change, about 430 KB Chip RAM free with sound. Not tested: Picasso96, original Kickstart, real hardware |
| 0.9.34 GCC | AGA screen: wait for the blitter before pictures are written; on a fast emulated CPU a fill that was still running overwrote the last bitplane and the upper part of a picture had wrong colours | 0.9.33: fault reported by the owner with FS-UAE as A1200; the screenshot shows bitplane 8 holding the fill colour. 0.9.34: the RTG emulator now reports such overlaps, none left in the AGA scenarios; FS-UAE with AROS: start and menu. The fault itself could not be reproduced here; the owner retested with FS-UAE as A1200 and confirmed the fix |
| 0.9.35 GCC | The level selection without previews is gone from the game settings, which now only hold Relax and Timed; levels are chosen with Choose Level in the main menu; the keys 1, 2, 3, L and R only work there | Emulated 68030 with RTG stand-in and AGA screen, both languages. Not yet tested on real hardware |
| 1.0 GCC | First full version: version texts, asset origins listed in LICENSE-ASSETS.txt, free Fast RAM in the log; the game itself is the same as 0.9.35 | The owner tested the game before 1.0 on a real Amiga with PiStorm, it ran very well. 1.0: 201/201 levels and 201 shuffles passed; 14 scenarios in the RTG emulator, with graphics card and on the AGA screen; FS-UAE with AROS, AGA and 1 MB Chip RAM: about 430 KB Chip RAM free with sound. Not tested: original 68030 |
| 1.1 beta GCC | Tiles throw soft shadows on the layers below and on the background, so that the heights are easier to tell apart (suggested by a user of the a1k forum); D switches them in the game, the choice is saved | Emulated 68030 with RTG stand-in: window, 1280x1024 fullscreen and AGA screen; after eight pairs (AGA: six) the partial updates equal a full redraw pixel by pixel. A full redraw of a large board takes about one and a half times as long there. Not yet tested: Picasso96, real hardware |
| 1.1 beta GCC, second build | Two new tile sets of marbled jade, Light Jade and Dark Jade; the AGA palettes now take their colours into account | Emulated 68030 with RTG stand-in, window and AGA screen: options in English and German, board, three pairs, all five backgrounds with the AGA palettes, choice saved. Not yet tested: Picasso96, real hardware |
| 1.1 beta GCC, third build | Sixth background Golden Dragon, generated by the project owner with ChatGPT; no more dark rectangles around the German buttons for music, effects and background after switching them | Emulated 68030 with RTG stand-in, window and AGA screen: options, switching through all six, choice saved. Not yet tested: Picasso96, real hardware |
| 1.1 beta GCC, fifth build | Much faster on a 68030: new levels and shuffles check their solution with a list of free tiles that is kept up to date instead of comparing all tiles again and again; the AGA screen is written directly (dither and mapping in assembly, own conversion to bitplanes) instead of through WriteChunkyPixels; title and menu pictures for the AGA screen come ready made from `assets/aga.pack` (`tools/aga_pack.py`); faster scaling, tiles, shadows, status lines and gold text; unchanged status lines are not drawn again; the title appears before the other pictures are read; tile sets are read when first needed; the log shows the time for the board and for clicks | The owner ran the fourth build on a real 68030 with 16 MB and AGA: it works but is sluggish. Fifth build, emulated 68030 counted as 50 MHz, AGA, processor time without disk and Chip RAM access: title 6.6 to 0.3 s, first menu 5.2 to 0.5 s, start of level 1 12.9 to 1.6 s, shuffle 19.5 to 1.6 s, click on a tile 0.6 to 0.08 s. `tests/test_engine.c`: all 201 levels, hints and shuffles are the same as before. Ten scenarios with graphics card and AGA: every picture equal to the fourth build pixel by pixel, apart from the running clock. Also without `aga.pack`, with WriteChunkyPixels and with little memory. FS-UAE with AROS, AGA and 1 MB Chip RAM: title, menu, board, hint, shuffle, background. Nine levels played to the end on the emulated AGA screen with guarded memory blocks. The owner tested it on a real 68030 with AGA and reports it is much faster; log: first menu 9.1 to 1.6 s, options 3.1 to 1.3 s, background change in the menu 4.3 to 1.1 s, board 1.2 to 1.5 s. Not yet tested: Picasso96 |
| 1.1 GCC | Release of 1.1: version texts, Aminet texts with a list of changes; the game itself is the same as the fifth beta build | The owner tested the fifth beta build on a real 68030 with 16 MB and AGA and on an Amiga with PiStorm. 1.1: the program unpacked from the Aminet archive runs in the emulated 68030, menu pages and a board with RTG stand-in and on the AGA screen; the source code in the archive builds the same program |
| 1.2 beta GCC | 200 levels instead of 201; all but level 1, the turtle, are new: geometric shapes, patterns and small pictures in clearly different outlines (`tools/level_shapes.py`), sorted by number of tiles and by how far careless play gets; 70 easy, 70 medium, 60 hard. Progress in new files (`MahjongDeluxe12.save`): settings and the result of level 1 are taken over from 1.1, whose files stay untouched; a game left unfinished in 1.1 cannot be continued | The owner found the old levels too similar. 200/200 levels and 200 shuffles passed on the host; emulated 68030 with RTG stand-in: all pages of the level selection, three levels played to the end with guarded memory, resume, settings taken over from a 1.1 file; AGA screen: menus and a board. Not yet tested: Picasso96, real hardware |
| 1.2 GCC | Release of 1.2: version texts; the game itself is the same as the beta build | The owner tried the beta and approved the release; on which system is not recorded. 1.2: the program unpacked from the Aminet archive runs in the emulated 68030: level selection, boards, a level of each group played to the end, AGA screen. Not recorded: Picasso96, real hardware |
| 1.3 beta GCC | Sharper tiles: pictures in twice the resolution (96x120, 256 colours per set, same memory), reduced by averaging and sharpened once per set and size, instead of picking single pixels for every tile; all tiles of a board have the same size; larger and simpler symbols. Backgrounds 768x576, true 4:3; the picture fills screens from 5:4 to 4:3, such as AGA 640x512, without margins, wider ones get margins at the sides | The owner found the symbols blurred and asked for true 4:3. Emulated 68030 with RTG stand-in and AGA screen: ten scenarios in window, 800x600, 1280x1024 and 1920x1080, whole levels with guarded memory, 5 MB of memory; after eight pairs the partial updates equal a full redraw pixel by pixel. Counted as 50 MHz, AGA: start of level 1 takes 2.5 instead of 1.6 s when the size of the tiles is new, clicks as before, menus up to 8 % longer because the picture is larger. Not yet tested: Picasso96, real hardware |
