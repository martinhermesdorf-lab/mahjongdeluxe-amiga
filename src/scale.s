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
	cmpi.l #4,d4
	bne.s 5f
| 4 bytes per pixel
	bra.s 2f
1:
	sub.l d0,d2
	addq.l #4,a0
	subq.l #1,d3
	beq.s 9f
2:
	move.l (a0),(a1)+
	adda.l d5,a0
	add.l d1,d2
	cmp.l d0,d2
	bhs.s 1b
	subq.l #1,d3
	bne.s 2b
	bra.s 9f
| 3 bytes per pixel. All but the last are written as longwords whose last byte the next one covers.
5:
	subq.l #1,d3
	beq.s 8f
	tst.l d1
	bne.s 7f
	cmpi.l #4,d5
	bne.s 7f
4:					| same size: only drop the fourth byte
	move.l (a0)+,(a1)
	addq.l #3,a1
	subq.l #1,d3
	bne.s 4b
	bra.s 8f
6:
	sub.l d0,d2
	addq.l #4,a0
	subq.l #1,d3
	beq.s 8f
7:
	move.l (a0),(a1)
	adda.l d5,a0
	addq.l #3,a1
	add.l d1,d2
	cmp.l d0,d2
	bhs.s 6b
	subq.l #1,d3
	bne.s 7b
8:
	move.b (a0)+,(a1)+
	move.b (a0)+,(a1)+
	move.b (a0)+,(a1)+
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

| Dither and map true colour pixels to pens, see AgaWrite in main.c.
| a0 pixels, a1 pens, a2 tables of this line (red; green at +2048, blue at +4096;
| 4 words, one for each x&3, for every value), a3 pen for each 15 bit colour, d0 pixels/4.
	.macro MAPPIXEL k,skip
	move.b (a0)+,d1
	move.w (\k,a2,d1.w*8),d2
	move.b (a0)+,d1
	or.w (\k,a4,d1.w*8),d2
	move.b (a0)+,d1
	or.w (\k,a5,d1.w*8),d2
	.if \skip
	addq.l #1,a0
	.endif
	move.b (a3,d2.w),(a1)+
	.endm
	.macro MAPROW name,skip
	.even
	.globl \name
\name:
	movem.l d2/a4-a5,-(sp)
	lea 2048(a2),a4
	lea 4096(a2),a5
	moveq #0,d1
	bra.s 2f
1:
	MAPPIXEL 0,\skip
	MAPPIXEL 2,\skip
	MAPPIXEL 4,\skip
	MAPPIXEL 6,\skip
2:
	subq.l #1,d0
	bpl.s 1b
	movem.l (sp)+,d2/a4-a5
	rts
	.endm
	MAPROW _AgaMap3,0
	MAPROW _AgaMap4,1
