> Outdated: describes the VBCC/VASM build used up to V0.9.21.6. Since V0.9.21.7 see [BUILD-GCC.md](BUILD-GCC.md).

# Build — V0.9.20.6 ASM

Required: host VBCC, m68k AmigaOS target package, VASM, VLINK, Amiga NDK headers and libraries. Configure aos68k and set NDK to the Include_H directory.

```sh
make NDK=/path/to/NDK3.2/Include_H
```

The Makefile uses vc +aos68k -cpu=68030 -O=1 -stack-check and vasmm68k_mot -m68030 -Fhunk. Output: MahjongDeluxe_0.9.20.6_ASM.exe (native Amiga Hunk, not Windows PE).

The original test archive build log records successful compilation with eight warning 153 messages in mahjong.c. User runtime tests passed 10/10. A fresh build from this GitHub checkout has not been verified. Runtime assets must be installed under assets/ beside the executable.
