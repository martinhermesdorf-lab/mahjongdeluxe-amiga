/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SOUND_H
#define SOUND_H
enum { SND_PICK, SND_UNMATCH, SND_BUTTON, SND_MATCH, SND_WIN, SND_SHUFFLE, SND_COUNT };
extern int sound_on, music_on;
int SoundInit(void);        /* may be called again if the channels were in use; 1 = ready */
void SoundExit(void);
void SoundPlay(int id);
void SoundMusic(void);      /* apply music_on */
const char *SoundState(void);
#endif
