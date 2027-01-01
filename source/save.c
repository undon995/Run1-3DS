#include "save.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define MAGIC 0x314E5552u   /* RUN1 */

static int32_t sum(const Save *s) {
    const uint8_t *p = (const uint8_t *)s; uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(Save, check); ++i) h = (h ^ p[i]) * 16777619u;
    return (int32_t)h;
}
static int valid(const Save *s) {
    return s->magic == MAGIC && s->version == 3 && s->check == sum(s) && s->max_level >= 1 && s->max_level <= 51 && s->max_level_int >= 1 && s->max_level_int <= 51 &&
           s->max_diff >= 5 && s->max_diff <= 100 && s->max_diff_int >= 5 && s->max_diff_int <= 100 && s->costume >= 0 && s->costume < 8 && s->speed >= 0 && s->speed < 3;
}
void save_load(Save *s, const char *path, const char *old, const char *old_set) {
    FILE *f = fopen(path, "rb");
    if (f) { int ok = fread(s, sizeof *s, 1, f) == 1; fclose(f); if (ok && valid(s)) return; }
    memset(s, 0, sizeof *s);
    s->max_level = s->max_level_int = 1; s->max_diff = s->max_diff_int = 20;
    uint32_t v[8];                           /* keep progress from Beta 0.9 */
    if ((f = fopen(old, "rb"))) {
        if (fread(v, sizeof v, 1, f) == 1 && v[0] == 0x53314452u && v[1] == 2 && v[2] < 50) s->max_level = v[6] == 1 ? 51 : (int)v[2] + 1;
        fclose(f);
    }
    if ((f = fopen(old_set, "rb"))) {
        if (fread(v, 16, 1, f) == 1 && v[0] == 0x53554D52u && v[2] == 0) s->music_off = 1;
        fclose(f);
    }
}
int save_store(Save *s, const char *path) {
    s->magic = MAGIC; s->version = 3; s->check = sum(s);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(s, sizeof *s, 1, f) == 1;
    return fclose(f) == 0 && ok;
}
