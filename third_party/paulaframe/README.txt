PaulaFrame (pfplayer) 0.2.4
===========================

PaulaFrame, or pfplayer for short, is a player for ProTracker modules and
sound effects on the Amiga, 68000 and up, for your own games and demos. It
offers the calls of ptplayer 6.4, so a program can switch by linking another
object file.

This is a pre-1.0 version. It has been tested in the emulator (FS-UAE as A500
with Kickstart 1.3, as A1200 and A4000 with Kickstart 3.1) and on a real A4000
with a 68060. Version 0.2.1 also ran on a real A1200 with a 68040. Reports
from other real machines are very welcome.

New in 0.2.4: when a program plays many sound effects over the music, the most
expensive single frame costs less time, 11 to 19 % less on the A500 and A1200
with 200 effects per second. Notes hidden by an effect are worked out only
when they are needed. The code is about 3 KB larger. Nothing changes for your
program, link the new object file and that is all.


Try it
------
PF_DEMO.adf   boots on the A500 and A1200 and plays a module.
PFPlay        the small program from that disk, for hard disk: double click,
              or in the Shell PFPlay <module> [effect.raw]
              Window: O open module, Space pause, E sound effect, Esc quit


Use it in your program
----------------------
1. Pick an object file from "objects" and link it instead of ptplayer.o:

   paulaframe.o                  takes over the hardware (the usual choice for
                                 games that switch the system off)
   paulaframe_os.o               with AmigaOS, uses audio.device and
                                 ciab.resource (OSCOMPAT)
   paulaframe_extras.o           like paulaframe.o, plus request numbers,
                                 choice of side and music ducking
   paulaframe_os_extras.o        the same with AmigaOS
   paulaframe_os_bildtakt.o      with AmigaOS, keeps playing by the video frame
                                 if another program holds one CIA-B timer
   paulaframe_ptplayerklang.o    sounds like ptplayer 6.4 where it differs
   paulaframe_os_ptplayerklang.o the same with AmigaOS
   paulaframe_minimal.o          music only (MINIMAL)
   paulaframe_vblank.o           you call mt_music once per frame
                                 (VBLANK_MUSIC)
   paulaframe_no_timers.o        you also call mt_dmaon and mt_setrep, no CIA
                                 is touched (NO_TIMERS)
   paulaframe_sdata.o            data relative to A4 (SDATA)
   paulaframe_diagnose.o         extras plus counters for debugging

2. C programs include "include/paulaframe.h" (vbcc, m68k-amigaos-gcc).
   Define __OSCOMPAT before the include if you link one of the _os objects.
   Assembler programs use the registers in REFERENCE.txt.

3. Look at "examples": example.c and example.s with AmigaOS, extras.c for the
   additions, takeover.s without the operating system. build.sh builds them.

The shortest program with AmigaOS:

   #define __OSCOMPAT
   #include "paulaframe.h"
   #define CUSTOM ((void *)0xdff000)

   if (!mt_install()) return 20;       /* audio hardware in use */
   mt_init(CUSTOM, module, 0, 0);      /* module in Chip RAM */
   mt_Enable = 1;                      /* music plays */
   mt_playfx(CUSTOM, &effect);         /* sound effect */
   ...
   mt_end(CUSTOM);
   mt_remove();


Good to know
------------
- Samples lie in Chip RAM at an even address and start with a zero word.
- Start effects from one place only: either the main program or one interrupt.
- PaulaFrame follows ProTracker. Compared with ptplayer 6.4, tremolo (7xy) has
  its full depth and vibrato goes on during 6xy. If you tuned your song for
  ptplayer, use one of the "ptplayerklang" objects.
- Effects start at once, after about 1 ms, instead of on the next tick.
- mt_playfx returns a pointer to private data. Only test it for 0.
- Size: about 18 KB, music only 11.5 KB. Stack in the interrupt: at most
  152 bytes.
- The source code is not included at the moment.


Free for everyone
-----------------
Use it, sell your game with it, pass it on. You don't have to ask, pay or
credit anyone. See LICENSE.txt.

If you write your program with an AI, give it include/paulaframe.h and
REFERENCE.txt. They describe every call.


Thanks
------
To the authors of vasm, vlink and vbcc, which PaulaFrame is built with.
PaulaFrame contains no code from ptplayer.
