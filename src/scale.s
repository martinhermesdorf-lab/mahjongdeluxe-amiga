| SPDX-License-Identifier: GPL-3.0-or-later
| GNU as syntax (m68k-amigaos-as)
	.text
	.even
	.globl _ScaleRow68k
| a0 source RGBA, a1 destination, d0 output width, d1 source width,
| d2 starting source numerator (output x * source width), d3 count,
| d4 output bytes per pixel (3 or 4). Preserve nonvolatile registers.
_ScaleRow68k:
	movem.l d2-d7/a2,-(sp)
	tst.l d3
	beq.s 9f
	move.l d2,d5
	divu.l d0,d5
	move.l d5,d6
	mulu.l d0,d6
	sub.l d6,d2
	lsl.l #2,d5
	adda.l d5,a0
	move.l d1,d5
	divu.l d0,d5
	move.l d5,d6
	mulu.l d0,d6
	sub.l d6,d1
	lsl.l #2,d5
1:
	cmpi.l #4,d4
	bne.s 2f
	move.l (a0),(a1)+
	bra.s 3f
2:
	move.b (a0),(a1)+
	move.b 1(a0),(a1)+
	move.b 2(a0),(a1)+
3:
	adda.l d5,a0
	add.l d1,d2
	cmp.l d0,d2
	blo.s 4f
	sub.l d0,d2
	addq.l #4,a0
4:
	subq.l #1,d3
	bne.s 1b
9:
	movem.l (sp)+,d2-d7/a2
	rts

| ULONG CgxWritePixelArray(base, src, srcx, srcy, srcmod, rp, dx, dy, w, h, fmt)
| C stack arguments -> cybergraphics.library/WritePixelArray (LVO -126)
	.even
	.globl _CgxWritePixelArray
_CgxWritePixelArray:
	movem.l d2-d7/a6,-(sp)
	move.l 32(sp),a6
	move.l 36(sp),a0
	move.l 52(sp),a1
	movem.l 40(sp),d0-d2
	movem.l 56(sp),d3-d7
	jsr -126(a6)
	movem.l (sp)+,d2-d7/a6
	rts

| BOOL CgxIsCyberModeID(base, id): cybergraphics.library/IsCyberModeID (LVO -54)
	.even
	.globl _CgxIsCyberModeID
_CgxIsCyberModeID:
	move.l a6,-(sp)
	move.l 8(sp),a6
	move.l 12(sp),d0
	jsr -54(a6)
	move.l (sp)+,a6
	rts
