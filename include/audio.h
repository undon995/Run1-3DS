#ifndef AUDIO_H
#define AUDIO_H
enum { SFX_LIGHT, SFX_GO };
void audio_init(void);
void audio_exit(void);
int audio_state(void);
void audio_update(void);
void audio_music(int on);     /* starts from the beginning, like the original */
void audio_sfx(int which);
#endif
