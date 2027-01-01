#ifndef SAVE_H
#define SAVE_H
#include <stdint.h>
typedef struct {
    uint32_t magic, version;
    int32_t max_level, max_level_int;        /* 1-based, 51 = everything finished */
    double max_diff, max_diff_int;
    int32_t inf_done, costume, speed, music_off, sound_off, check;
} Save;
void save_load(Save *s, const char *path, const char *old_path, const char *old_settings);
int save_store(Save *s, const char *path);
#endif
