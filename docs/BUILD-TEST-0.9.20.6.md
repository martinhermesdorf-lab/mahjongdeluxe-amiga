# Build verification — V0.9.20.6 ASM

Local clean rebuild using the archive source snapshot whose eight source/header Git blob hashes and Makefile hash match the previously fetched repository files. Not a GitHub Actions run or direct clone.

VBCC, VASM 2.0d, VLINK, NDK 3.2; target 68030, native Amiga Hunk. Removed previous executable and scale.o before make. Exit status 0; eight warning 153 messages in mahjong.c line 173; no errors.

New executable compared byte-for-byte with the previously user-tested executable: identical.

SHA-256: `65a8b5baf3ea10ae47a1071e58ece0978507866befd2d91d33282682d9719669`

All 38 uploaded assets/tools matched expected Git blob hashes in the preceding verification. No new emulator runtime test performed.
