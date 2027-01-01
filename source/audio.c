/* Original soundtrack (DefineSound 643) and countdown beeps (644, 645). */
#include <3ds.h>
#include <string.h>
#include "audio.h"
extern const u8 run_music_pcm_start[], run_music_pcm_end[], beep_light_start[], beep_light_end[], beep_go_start[], beep_go_end[];
#define RATE 22050
#define SAMPLES 4096
#define BUFS 4
static s16 *mem, *sfx_mem[2];
static u32 sfx_len[2];
static ndspWaveBuf wb[BUFS], sb[4];
static size_t total, cursor;
static bool ok, playing;
static int next_sfx;

static void fill(int i) {
    s16 *d = mem + i * SAMPLES;
    for (size_t left = SAMPLES; left;) {
        size_t n = total - cursor < left ? total - cursor : left;
        memcpy(d, run_music_pcm_start + cursor * 2, n * 2);
        d += n; left -= n; cursor = (cursor + n) % total;
    }
    memset(&wb[i], 0, sizeof wb[i]);
    wb[i].data_pcm16 = mem + i * SAMPLES; wb[i].nsamples = SAMPLES;
    DSP_FlushDataCache(wb[i].data_pcm16, SAMPLES * 2);
    ndspChnWaveBufAdd(0, &wb[i]);
}
static s16 *load(const u8 *a, const u8 *b, u32 *n) {
    s16 *p = linearAlloc(b - a);
    *n = (b - a) / 2;
    if (p) { memcpy(p, a, b - a); DSP_FlushDataCache(p, b - a); }
    return p;
}
int audio_state(void) { return !ok ? 0 : playing ? 2 + (int)cursor : 1; }   /* 0 = no sound available (used by the tests) */
void audio_init(void) {
    total = (run_music_pcm_end - run_music_pcm_start) / 2;
    if (R_FAILED(ndspInit())) {              /* no sdmc:/3ds/dspfirm.cdc: a console stays silent, but Azahar/Citra never look inside it */
        static u8 blank[0x400]; s64 emulator = 0;
        if (R_FAILED(svcGetSystemInfo(&emulator, 0x20000, 0)) || !emulator) return;    /* Citra says 1, Azahar 2 */
        ndspUseComponent(blank, sizeof blank, 0xFF, 0xFF);
        if (R_FAILED(ndspInit())) return;
    }
    mem = linearAlloc(BUFS * SAMPLES * 2);
    sfx_mem[SFX_LIGHT] = load(beep_light_start, beep_light_end, &sfx_len[SFX_LIGHT]);
    sfx_mem[SFX_GO] = load(beep_go_start, beep_go_end, &sfx_len[SFX_GO]);
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (int c = 0; c < 5; ++c) {
        float mix[12] = {0}; mix[0] = mix[1] = .65f;
        ndspChnReset(c); ndspChnSetInterp(c, NDSP_INTERP_LINEAR); ndspChnSetRate(c, RATE); ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16); ndspChnSetMix(c, mix);
    }
    ok = mem && sfx_mem[0] && sfx_mem[1];
}
void audio_music(int on) {
    if (!ok || on == playing) return;
    playing = on; ndspChnWaveBufClear(0); cursor = 0;
    if (on) for (int i = 0; i < BUFS; ++i) fill(i);
}
void audio_update(void) {
    if (ok && playing) for (int i = 0; i < BUFS; ++i) if (wb[i].status == NDSP_WBUF_DONE) fill(i);
}
void audio_sfx(int w) {
    if (!ok) return;
    int i = next_sfx; next_sfx = (next_sfx + 1) & 3;
    ndspChnWaveBufClear(1 + i); memset(&sb[i], 0, sizeof sb[i]);
    sb[i].data_pcm16 = sfx_mem[w]; sb[i].nsamples = sfx_len[w]; ndspChnWaveBufAdd(1 + i, &sb[i]);
}
void audio_exit(void) { if (mem) { ndspExit(); ok = false; } }
