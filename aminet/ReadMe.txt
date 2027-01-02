Mahjong Deluxe 1.4 beta
=======================

Requirements
  AmigaOS 3.x, 68030 or better, 1 MB Chip RAM, 16 MB Fast RAM and
  a graphics card with Picasso96 or CyberGraphX and a screen mode of 15 bit or
  more. Without a graphics card the game uses an AGA screen of 640 x 512 in 256
  colours. That is slower.

Start
  Double-click MahjongDeluxe. Keep the drawer "assets" next to the program.
  The program saves your progress and a log file in its own drawer, so do not
  run it from a write-protected disk.

How to play
  Remove all tiles in pairs. Two tiles go together when they show the same
  picture. A tile is free when no tile lies on it and its left or right side
  is open. Click one free tile, then the matching one.
  Esc leaves the board and saves the game. Continue in the main menu brings it
  back, also after a restart. One game is kept: the last one you left.
  Choose Level shows all layouts; a tick marks the solved ones.
  Relax mode has no clock. Timed mode counts points and keeps highscores.

Keys in the game
  H  hint                      F  full screen or window
  U  undo                      M  music on or off
  S  shuffle                   K  sound effects on or off
  B  next background           D  tile shadows on or off
  Esc  back to the menu

Keys in the menu
  J  music on or off           M  choose the screen mode
  Ctrl+A switches between graphics card and AGA screen, in the game too.
  Options also switches between English and German.
  Options shows a small picture of tile set and background. Click it to change.

If something goes wrong
  Look at MahjongDeluxe.log in the program's drawer.
  Picture wrong on the graphics card? Press Ctrl+A for the AGA screen. If you
  cannot see anything, remove the brackets from the tool type (AGA) in the icon
  of the program, or type MahjongDeluxe AGA in a Shell.
  To start from scratch, delete MahjongDeluxe12.save, MahjongDeluxe12.bak,
  MahjongDeluxe.game and MahjongDeluxe.stats.

Changes in 1.4 beta
  - The tiles are dealt anew at each start of a level and can always be solved.
    R starts again with the same tiles, and a game you left continues exactly
    as it was.
  - Statistics under Highscores: games played and solved, times and games
    solved in a row, for all levels and for the one played last. A game counts
    from the first pair you remove.
  - Easy, medium and hard only exist in Timed mode. Relax mode has all 200
    levels in one list.
  - New header above the board: red and violet marble in a golden frame,
    buttons like tiles and letters that are easier to read.
  - The margins beside the picture are black.

Changes in 1.3
  - Sharper tiles with larger, clearer symbols. They are stored in twice the
    resolution and reduced to exactly the size on the screen.
  - Backgrounds in true 4:3: the game fills the whole screen on 4:3 screens
    and on AGA.
  - The buttons are now in the header. The bar at the bottom is gone, which
    leaves more room for the board.

Changes in 1.2
  - 200 new levels: geometric shapes, patterns, animals, buildings and other
    pictures. Only level 1, the turtle, is still the same.
  - Ticks and scores therefore start afresh. Your settings are kept, and the
    files of 1.1 (MahjongDeluxe0921.save) are left alone.

Changes in 1.1
  - The tiles cast shadows, so the layers are easier to tell apart. The key D
    switches the shadows on and off.
  - Two new tile sets of marbled jade: Light Jade and Dark Jade.
  - New background: Golden Dragon.
  - Much faster on a 68030, above all on the AGA screen: title, menus, start of
    a level, shuffle and clicks on tiles.
  - Fixed: dark rectangles around some German buttons in the options.

Other icons
  The drawer "Icons" holds a MagicWB and a GlowIcons set. The MagicWB icons
  need the MagicWB colours, the GlowIcons need AmigaOS 3.5 or newer. To use a
  set, open a Shell in the game's drawer and type, for example:
    Copy Icons/GlowIcons/#?.txt.info ""
    Copy Icons/GlowIcons/MahjongDeluxe.info ""
    Copy Icons/GlowIcons/Drawer.info /MahjongDeluxe.info

Licence
  Program: GPL-3.0-or-later. The source code is in the drawer "Source".
  Graphics, sounds and layouts: CC BY-SA 4.0. All texts are in "Licences".

Credits
  Sound player: PFPlayer (PaulaFrame) by Foxman
  https://github.com/Foxxxxman/pfplayer
  Lettering: DejaVu fonts
  Title screen, Koi Pond, Stone Garden, Old Shrine, Fox Priestess and
  Golden Dragon: generated with ChatGPT
