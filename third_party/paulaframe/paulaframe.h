/* PaulaFrame (pfplayer) 0.2.4 - MOD player and sound effects for Paula, 68000 upwards.
 *
 * The mt_ names follow the published manual of ptplayer 6.4: same registers,
 * same results. Programs written for it can be rebuilt with this header or
 * linked as they are. The pf_ names are additions.
 *
 * For vbcc and m68k-amigaos-gcc. CUSTOM is always 0xdff000.
 * Effect calls belong to one level, the main program or one interrupt. The
 * other pf_ calls that concern effects belong to the same level.
 * README.txt lists the object files and what they contain. */
#ifndef PAULAFRAME_H
#define PAULAFRAME_H

#define PAULAFRAME_RELEASE "0.2.4"

#if defined(__VBCC__)
#define PF_R(type, name, reg) __reg(reg) type name
#elif defined(__GNUC__)
#define PF_R(type, name, reg) type name __asm(reg)
#else
#error Unknown compiler: see REFERENCE.txt for the registers
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* One sound effect. The sample starts with a zero word. */
typedef struct PtSfx {
    void *ptr;                      /* even address in Chip RAM */
    unsigned short len;             /* words */
    unsigned short period;
    unsigned short volume;          /* 0..64, untouched by the master volume */
    signed char channel;            /* 0..3, -1 = the least important voice */
    unsigned char priority;         /* 1..127, here up to 255 */
} PtSfx;

/* What mt_playfx returns: non-NULL if the effect was accepted. The contents
 * are private and differ from other players. Use pf_playfx for feedback. */
typedef struct PfVoice PfVoice;

/*--- published interface ---------------------------------------------------*/
#ifdef __OSCOMPAT
int mt_install(void);               /* 0: failed, do not call mt_remove */
void mt_remove(void);
extern const unsigned short pf_oserr; /* why it failed. With paulaframe_os_bildtakt.o also after success: PFOS_TIMER_A or
                                       * _B is in use elsewhere, the video frame drives the song */
enum { PFOS_VOICES = 1, PFOS_CIAB = 2, PFOS_TIMER_A = 4, PFOS_TIMER_B = 8 };
#else
void mt_install(PF_R(void *, custom, "a6"), PF_R(void *, vbr, "a0"), PF_R(unsigned char, pal, "d0"));
void mt_remove(PF_R(void *, custom, "a6"));
#endif
void mt_init(PF_R(void *, custom, "a6"), PF_R(void *, module, "a0"), PF_R(void *, samples, "a1"), PF_R(unsigned char, position, "d0"));
void mt_end(PF_R(void *, custom, "a6"));
void mt_soundfx(PF_R(void *, custom, "a6"), PF_R(void *, sample, "a0"), PF_R(unsigned short, words, "d0"),
                PF_R(unsigned short, period, "d1"), PF_R(unsigned short, volume, "d2"));
PfVoice *mt_playfx(PF_R(void *, custom, "a6"), PF_R(const PtSfx *, effect, "a0"));
void mt_loopfx(PF_R(void *, custom, "a6"), PF_R(const PtSfx *, effect, "a0"));
void mt_stopfx(PF_R(void *, custom, "a6"), PF_R(unsigned char, channel, "d0"));
void mt_musicmask(PF_R(void *, custom, "a6"), PF_R(unsigned char, mask, "d0"));
void mt_channelmask(PF_R(void *, custom, "a6"), PF_R(unsigned char, mask, "d0"));
void mt_mastervol(PF_R(void *, custom, "a6"), PF_R(unsigned short, volume, "d0"));
void mt_samplevol(PF_R(unsigned short, sample, "d0"), PF_R(unsigned char, volume, "d1"));
void mt_music(PF_R(void *, custom, "a6"));  /* objects vblank and no_timers */
void mt_dmaon(void);                        /* object no_timers */
void mt_setrep(void);                       /* object no_timers */
extern volatile unsigned char mt_Enable, mt_E8Trigger, mt_MusicChannels;

/*--- always present --------------------------------------------------------*/
/* Where the song goes on: returns << 16 | position << 8 | row. The upper word
 * counts how often the song has passed its end or jumped back (modulo 256). */
unsigned long pf_position(void);
/* E clocks per tick << 16 | ticks per row << 8 | tick within the row. Beats per
 * minute are 1773447 (NTSC 1789772) divided by the upper word. */
unsigned long pf_tempo(void);
/* Bits 0..3: voices on which effects still sound, loops included. */
unsigned long pf_busy(void);
/* Leaving a scene: takes no new effects, ends loops, lets the others finish.
 * Never waits. Call it once per frame until it returns 0, then mt_end or
 * mt_remove cut nothing off. mt_end or mt_musicmask open the voices again,
 * and the mask set before mt_end still holds. */
unsigned long pf_drain(PF_R(void *, custom, "a6"));

/*--- request numbers: objects extras, os_extras, diagnose -------------------*/
enum {
    PFS_UNKNOWN,                    /* rejected, never given or too old */
    PFS_WAITING,                    /* accepted, DMA not yet running */
    PFS_PLAYING,
    PFS_ENDED,                      /* played completely */
    PFS_DISPLACED,                  /* another effect took the voice before
                                       the player had noticed an end */
    PFS_STOPPED                     /* pf_cancel, mt_stopfx, mt_end, mt_remove */
};
/* As mt_playfx and mt_loopfx, but they return a number that is never given
 * twice, 0 = rejected. A channel of -128 | bits names the voices to choose
 * from: PF_LEFT, PF_RIGHT. The outcome of the last 8 requests of each voice
 * is kept. */
#define PF_LEFT  ((signed char)(-128 | 9))
#define PF_RIGHT ((signed char)(-128 | 6))
unsigned long pf_playfx(PF_R(void *, custom, "a6"), PF_R(const PtSfx *, effect, "a0"));
unsigned long pf_loopfx(PF_R(void *, custom, "a6"), PF_R(const PtSfx *, effect, "a0"));
unsigned long pf_state(PF_R(unsigned long, number, "d0"));
/* Stops this effect and no other one, 1 if it was still there. */
unsigned long pf_cancel(PF_R(void *, custom, "a6"), PF_R(unsigned long, number, "d0"));

/*--- ducking: objects extras, os_extras, diagnose ----------------------------*/
/* Music falls to remaining/64 while an effect of at least this priority plays
 * and returns slowly. Priority 0 or 64 remaining switches it off. */
void pf_duck(PF_R(unsigned char, remaining, "d0"), PF_R(unsigned char, priority, "d1"));

/*--- counters: object diagnose -----------------------------------------------*/
typedef struct {
    unsigned short lost;            /* ticks that never arrived */
    unsigned short late;            /* longest delay of a tick, E clocks (1.4 us) */
    unsigned short ignored;         /* commands without effect, for example 8xx */
    unsigned short next;            /* event[(next - 1) & 7] is the latest */
    /* voice: 1, 2, 4 or 8 */
    struct { unsigned char position, row, voice, zero; unsigned short note, command; } event[8];
} PfDiag;
PfDiag *pf_diag(void);              /* kept up to date, may be cleared */

#ifdef __cplusplus
}
#endif
#endif
