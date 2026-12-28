# Building with GCC

Only `binutils`, `gcc`, `libnix` (plus its dependencies newlib, sfdc and
amiga-netinclude) and the NDK 3.2 are needed.
Do not use the toolchain's `all` or `all-dist` targets: they also fetch vasm,
vbcc, vlink and ira.

    git clone https://github.com/AmigaPorts/m68k-amigaos-gcc
    cd m68k-amigaos-gcc
    make -j4 libnix libgcc PREFIX=/opt/amiga GCC_LANGUAGES=c,c++

Then, in this directory:

    make PREFIX=/opt/amiga

## Sound
`src/sound.c` links `third_party/paulaframe/paulaframe_os_extras.o` (prebuilt; GNU ld reads it directly). To render the sounds again: `python3 tools/make_sounds.py` (needs numpy).
`tests/audio/soundtest.c` plays everything without the game:
`m68k-amigaos-gcc -m68030 -O2 -mcrt=nix20 -s -o soundtest tests/audio/soundtest.c src/sound.c third_party/paulaframe/paulaframe_os_extras.o`
