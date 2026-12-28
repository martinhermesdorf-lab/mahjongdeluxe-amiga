# V0.9.21.5 ASM build verification

21 December 2026.

All 52 update archive files matched GitHub blob SHA-1 values (8 source/header files, Makefile, 33 assets, 10 tools). This checks the update package, not every historical repository file.

Clean local build from the reference test archive using rebuilt VBCC m68k, VASM 2.0d, VLINK and NDK 3.2. Command: `make NDK=/tmp/mjbuild/NDK3.2/Include_H` after `make clean`, with toolchain configured. Exit 0; eight existing warning 153 messages in mahjong.c line 173; zero errors. AmigaOS loadseg executable. SHA-256 of both original and rebuilt executable: `234fa8acc0042cf5fb52e9cde1f2d11aae70714e314aef1c53820cf0ab18ba48`.

Host GCC tests: 201/201 levels and 201 shuffle tests passed. User runtime tests previously 16/16 passed, including 16 MB Fast RAM and 1 MB Chip RAM. This was a local reference build, not a GitHub Actions run or fresh clone build. Physical hardware and final license/history review remain pending.
