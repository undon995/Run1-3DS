/* Run (Player_03, 2008) for Nintendo 3DS. Screens and flow follow Run.swf. */
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "run_core.h"
#include "original_maps.h"
#include "gfx.h"
#include "audio.h"
#include "save.h"

#ifdef AUTOTEST
#define DIR_ "sdmc:/3ds/Run1_autotest"      /* never touches the player's own save */
#else
#define DIR_ "sdmc:/3ds/Run1_2008_3DS"
#endif
#define K 0.6f                         /* Flash stage (550x400) -> 3DS */
#define LEVELS RUN_ORIGINAL_LEVEL_COUNT
#define MAX_LEN 200
#define GREY C2D_Color32(130, 130, 130, 255)

#define SHEETS X(stars) X(menu) X(select) X(credits) X(pause_adv) X(pause_inf) X(done_adv) X(done_inf) X(done_int) X(unlock) X(chars0) X(chars1) X(starter0) X(starter1) X(starter2) X(ui)
#define X(n) extern const u8 t3x_##n[], t3x_##n##_end[];
SHEETS
#undef X
#define X(n) S_##n,
enum { SHEETS S_COUNT };
#undef X
static C2D_SpriteSheet sheet[S_COUNT];

enum { MENU, SELECT, CREDITS, GAME, EDIT };
enum { M_ADV, M_INF, M_EDIT, M_CREDITS, M_NORMAL, M_FAST, M_INTENSE, M_COUNT };
static int screen, cursor;
static Save save;
static RcGame game;
static RcAnim anim;
static RcQuad quads[1024];
static int quad_n;
static float ox;                       /* x of the stage's left edge on the current screen */
static u32 down, held;
static touchPosition touch;
static bool tapped, quit;
static float hover[M_COUNT];           /* button highlight animation frames */
static float costume_x;
/* play state */
static int infinite, level = 1, playtest;
static double difficulty = 20, starter, text_t, timescale = 1;
static int beeps, complete, can_go, paused, pause_sel, mode_done, unlocked = -1;
static char title[128];
/* editor */
static uint16_t edit_words[MAX_LEN];
static int edit_len = 30, edit_row, edit_brush = -1, edit_colour;
static const uint32_t palette[] = {0x4F7BFF, 0x00FFFF, 0x4EFE5F, 0xFFFF00, 0xFF9900, 0xFF0000, 0xFF66CC, 0xB266FF, 0xD3D3D3};
#define PALETTE ((int)(sizeof palette / sizeof *palette))

/* ------------------------------------------------------------ helpers */
static float sx(float x) { return ox + x * K; }
static void img(int s, int i, float x, float y, float scale, float alpha, bool flip, const u32 *tint) {
    C2D_Image im = C2D_SpriteSheetGetImage(sheet[s], i);
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, tint ? (*tint & 0xFFFFFF) | (u32)(alpha * 255) << 24 : C2D_Color32(0, 0, 0, (int)(alpha * 255)), tint ? 1 : 0);
    C2D_DrawImageAt(im, x, y, 0, &t, flip ? -scale : scale, scale);
}
static float text_width(const GfxFont *f, const char *s, float k) {
    float w = 0;
    for (; *s; ++s) for (int i = 0; i < f->n; ++i) if (f->g[i].ch == (u8)*s) { w += f->g[i].adv * k; break; }
    return w;
}
static void text(const GfxFont *f, const char *s, float x, float y, float k, u32 c, int align) {   /* y = baseline */
    if (align) x -= text_width(f, s, k) * (align == 1 ? .5f : 1);
    for (; *s; ++s)
        for (int i = 0; i < f->n; ++i) {
            const GfxGlyph *g = &f->g[i];
            if (g->ch != (u8)*s) continue;
            if (g->img >= 0 && x > -40 && x < 440) img(S_ui, g->img, k == 1 ? roundf(x + g->x) : x + g->x * k, k == 1 ? roundf(y + g->y) : y + g->y * k, k, 1, false, &c);
            x += g->adv * k; break;
        }
}
static bool tap(float x, float y, float w, float h) {        /* stage coordinates, bottom screen */
    float px = (touch.px + 5) / K, py = touch.py / K;
    return tapped && px >= x && px < x + w && py >= y && py < y + h;
}
static bool tap_px(int x, int y, int w, int h) { return tapped && touch.px >= x && touch.px < x + w && touch.py >= y && touch.py < y + h; }
static bool hold_px(int x, int y, int w, int h) { return (held & KEY_TOUCH) && touch.px >= x && touch.px < x + w && touch.py >= y && touch.py < y + h; }
static void store(void) { save_store(&save, DIR_ "/run.sav"); }
static int costumes(void) {
    static const int need[8] = {0, 0, 0, 4, 9, 19, 29, 50};
    for (int i = 0; i < 8; ++i) if (need[i] >= save.max_level) return i;
    return 8;
}
static int intense_open(void) { return save.max_level > LEVELS || save.max_diff > 99; }
static void wear(int c) {
    save.costume = c; rc_set_character(&game, c == 7); rc_anim_init(&anim, gfx_char_frames[c], c == 7); store();
}
static void set_speed(int s) { if (s < 2 || intense_open()) { save.speed = s; store(); } }
static uint32_t level_rgb(int l) { return run_original_levels[l].color_rgb; }

/* --------------------------------------------------------- level flow */
static void load_level(void) {
    title[0] = 0;
    if (playtest) { rc_load_words(&game, edit_words, edit_len, palette[edit_colour]); timescale = 1; return; }
    if (infinite) { rc_load_infinite(&game, difficulty); timescale = 1 + difficulty / 300; return; }
    const RunOriginalLevel *l = &run_original_levels[level - 1];
    rc_load_words(&game, run_original_words + l->offset, l->length, level_rgb(level - 1));
    timescale = 1 + level * 0.005;
    if (level == 1) strcpy(title, "Use the Circle Pad to move and A to jump.");
    else if (l->tutorial) snprintf(title, sizeof title, "%s", l->tutorial);
}
static void begin(void) { load_level(); starter = 1; text_t = 1; beeps = complete = can_go = paused = mode_done = 0; screen = GAME; }
static void leave(void) { screen = MENU; infinite = playtest = paused = mode_done = 0; unlocked = -1; level = 1; store(); }
static void finish(void) {             /* the "level complete" frame script */
    int intense = save.speed == 2;
    complete = 1; can_go = 0;
    if (playtest) return;
    if (infinite) {
        double *best = intense ? &save.max_diff_int : &save.max_diff;
        if (difficulty == 99) { ++save.inf_done; if (*best != 100) difficulty = 100; }
        else difficulty = fmin(difficulty + (game.deaths ? fmax(5 - game.deaths / sqrt(difficulty), 2) : 10), 99);
        if (*best < difficulty) *best = difficulty;
        if (save.max_diff < difficulty) save.max_diff = difficulty;
        mode_done = difficulty > 99;
    } else {
        int32_t *best = intense ? &save.max_level_int : &save.max_level; int before = costumes();
        ++level;
        if (level > *best) *best = level;
        if (save.max_level < save.max_level_int) save.max_level = save.max_level_int;
        mode_done = level > LEVELS;
        if (costumes() > before && !mode_done) unlocked = costumes() - 1;
    }
    store();
}

static void update_game(double dt) {
    if (unlocked >= 0) {
        if ((down & KEY_A) || tap(228, 300, 110, 50)) { wear(unlocked); unlocked = -1; }
        else if ((down & KEY_B) || tap(375, 345, 120, 45)) unlocked = -1;
        return;
    }
    if (mode_done) { if ((down & KEY_A) || tapped) leave(); return; }
    if (paused) {
        enum { P_MENU, P_PICK, P_RANDOM, P_NORMAL, P_FAST, P_INTENSE, P_MUSIC, P_SOUND, P_BACK, P_COUNT };
        static const short r[P_COUNT][4] = {{0, 0, 165, 38}, {0, 40, 180, 38}, {0, 82, 165, 38}, {10, 183, 110, 23}, {10, 206, 110, 22}, {10, 228, 110, 24}, {405, 320, 125, 32}, {405, 355, 125, 32}, {10, 350, 110, 45}};
        int act = -1, old = save.speed;
#define OK_(i) (!((i) == P_RANDOM && !infinite) && !((i) == P_INTENSE && !intense_open()) && !((i) == P_PICK && playtest))
        int d = (down & KEY_DOWN) ? 1 : (down & KEY_UP) ? -1 : 0;
        if (d) do pause_sel = (pause_sel + d + P_COUNT) % P_COUNT; while (!OK_(pause_sel));
        for (int i = 0; i < P_COUNT; ++i) if (OK_(i) && tap(r[i][0], r[i][1], r[i][2], r[i][3])) act = pause_sel = i;
        if (down & KEY_A) act = pause_sel;
        if (infinite && pause_sel == P_PICK && (down & (KEY_LEFT | KEY_RIGHT))) {
            double top = fmin(99, save.speed == 2 ? save.max_diff_int : save.max_diff);
            difficulty = fmax(5, fmin(top, floor(difficulty + .5) + ((down & KEY_RIGHT) ? 5 : -5))); begin(); paused = 1;
        }
        if (act == P_MENU) { leave(); return; }
        if (act == P_PICK && !infinite) { int l = level > LEVELS ? LEVELS : level; leave(); level = l; screen = SELECT; load_level(); return; }
        if (act == P_RANDOM) { begin(); return; }
        if (act >= P_NORMAL && act <= P_INTENSE) set_speed(act - P_NORMAL);
        if (save.speed != old && save.speed == 2 && !infinite && level > save.max_level_int) { level = save.max_level_int; begin(); paused = 1; }
        if (act == P_MUSIC) { save.music_off ^= 1; store(); }
        if (act == P_SOUND) { save.sound_off ^= 1; store(); }
        if (act == P_BACK || (down & (KEY_START | KEY_B))) paused = 0;
        return;
    }
    if ((down & KEY_START) || tap_px(250, 0, 70, 40)) { paused = 1; pause_sel = 8; return; }
    if (playtest && (down & KEY_SELECT)) { screen = EDIT; playtest = 0; return; }

    static const double speed[3] = {1, 1.5, 2};
    circlePosition c; hidCircleRead(&c);
    int left = (held & KEY_DLEFT) || c.dx < -40 || hold_px(0, 60, 80, 180), right = (held & KEY_DRIGHT) || c.dx > 40 || hold_px(80, 60, 80, 180);
    int jump = (held & (KEY_A | KEY_B | KEY_L | KEY_R | KEY_DUP)) || hold_px(160, 60, 160, 180);
    double t = fmin(.2, dt * timescale * speed[save.speed]), rest = t;
    for (; rest > .02; rest -= .02) rc_step(&game, .02, left, right, jump);
    rc_step(&game, rest, left, right, jump);
    if (game.rot_t >= RC_ROT_TIME) rc_anim_step(&anim, t, game.normal.y == 0, game.v.x, game.v.y, game.v.z);

    if (text_t < 250) text_t += 20 * t;
    if (game.p.z > 0) starter = 51;
    else if (starter < 51) {
        static const int at[3] = {12, 26, 41};
        starter = fmax(2, fmin(51, starter + 12 * t));
        if (beeps < 3 && starter >= at[beeps]) { if (!save.sound_off) audio_sfx(beeps == 2 ? SFX_GO : SFX_LIGHT); ++beeps; }
    }
    if (!complete) { if (starter >= 51 && rc_complete(&game)) finish(); return; }
    if (!jump) can_go = 1;
    if (!infinite && !playtest && (down & KEY_Y)) { --level; begin(); }
    else if (can_go && jump) { if (playtest) { screen = EDIT; playtest = 0; } else begin(); }
}

/* -------------------------------------------------------------- menus */
static const short item[M_COUNT][5] = {{37, 93, 0, 70, 260}, {37, 165, 0, 142, 235}, {37, 239, 0, 216, 200}, {37, 355, 0, 332, 160}, {399, 323, 1, 312, 90}, {399, 346, 1, 335, 90}, {399, 368, 1, 357, 90}};
static void update_menu(double dt) {
    int act = -1;
    if (down & (KEY_DOWN | KEY_UP)) { do cursor = (cursor + ((down & KEY_DOWN) ? 1 : M_COUNT - 1)) % M_COUNT; while (cursor == M_INTENSE && !intense_open()); }
    if (down & KEY_A) act = cursor;
    for (int i = 0; i < M_COUNT; ++i)
        if (!(i == M_INTENSE && !intense_open()) && tap(item[i][0] - 20, item[i][3], item[i][4], item[i][2] ? 22 : 46)) act = cursor = i;
    int n = costumes(), c = save.costume;
    if (down & (KEY_LEFT | KEY_L)) c = c > 0 ? c - 1 : 0;
    if (down & (KEY_RIGHT | KEY_R)) c = c < n - 1 ? c + 1 : n - 1;
    if (tap(245, 150, 303, 95)) { int i = (int)floorf(((touch.px + 5) / K - 244.8f - costume_x) / 55); if (i >= 0 && i < n) c = i; }
    if (c != save.costume) wear(c);
    float want = -save.costume * 55 + 303 * .5f - 37.5f;
    costume_x += (want - costume_x) * fminf(1, (float)dt * 10);
    for (int i = 0; i < M_COUNT; ++i) hover[i] = fmaxf(1, fminf(11, hover[i] + (i == cursor ? 30 : -30) * (float)dt));
    infinite = playtest = 0;
    if (act == M_ADV) {
        int top = save.speed == 2 ? save.max_level_int : save.max_level;
        level = top > LEVELS ? 1 : top;
        if (save.max_level == 1 || (save.max_level_int == 1 && save.speed == 2)) begin();
        else { screen = SELECT; load_level(); }
    } else if (act == M_INF) { infinite = 1; difficulty = fmin(99, save.speed == 2 ? save.max_diff_int : save.max_diff); begin(); }
    else if (act == M_EDIT) { screen = EDIT; edit_row = 0; }
    else if (act == M_CREDITS) screen = CREDITS;
    else if (act >= M_NORMAL) set_speed(act - M_NORMAL);
    if (down & KEY_START) quit = true;
}
static void update_select(void) {
    int top = save.speed == 2 ? save.max_level_int : save.max_level, old = level;
    if (top > LEVELS) top = LEVELS;
    if ((down & KEY_LEFT) || tap(95, 300, 80, 75)) --level;
    if ((down & KEY_RIGHT) || tap(380, 300, 80, 75)) ++level;
    if (down & KEY_L) level = level > 5 ? level - 5 : 1;
    if (down & KEY_R) level = level + 5 > top ? top : level + 5;
    if (level < 1) level = top;
    if (level > top) level = 1;
    if (level != old) load_level();
    if ((down & KEY_A) || tap(108, 55, 335, 235) || tap(228, 300, 95, 75)) begin();
    else if ((down & KEY_B) || tap(10, 355, 100, 45)) { screen = MENU; level = 1; }
}

/* ------------------------------------------------------------- editor */
/* level.txt uses the original game's own format: 0xTILES|title|0xRRGGBB */
static int bit_of(int c) { return c < 4 ? 12 + (3 - c) : c < 8 ? 8 + (7 - c) : c < 12 ? 4 + (11 - c) : c - 12 >= 0 ? 3 - (c - 12) : 0; }
static void edit_save(void) {
    FILE *f = fopen(DIR_ "/level.txt", "w");
    if (!f) return;
    fprintf(f, "0x"); for (int i = 0; i < edit_len; ++i) fprintf(f, "%04X", edit_words[i]);
    fprintf(f, "||0x%06lX\n", (unsigned long)palette[edit_colour]); fclose(f);
}
static void edit_load(void) {
    static char b[2048]; FILE *f = fopen(DIR_ "/level.txt", "r");
    for (int i = 0; i < MAX_LEN; ++i) edit_words[i] = i < 30 ? 0x0F00 : 0;
    if (!f) return;
    b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f);
    char *p = strstr(b, "0x"); int n = 0;
    if (!p) return;
    for (p += 2; n < MAX_LEN; ++n, p += 4) { char h[5] = {0}; if (strspn(p, "0123456789ABCDEFabcdef") < 4) break; memcpy(h, p, 4); edit_words[n] = strtoul(h, NULL, 16); }
    if (n) edit_len = n < 20 ? 20 : n;
    if ((p = strrchr(b, '|'))) { uint32_t c = strtoul(p + 1, NULL, 16); for (int i = 0; i < PALETTE; ++i) if (palette[i] == c) edit_colour = i; }
}
#define ROWS 15
#define CELL 14
static int cell_x(int c) { return 2 + c * CELL + c / 4 * 5; }
static const char *const edit_btn[8] = {"Play", "Color", "Longer", "Shorter", "Fill", "Clear", "Save", "Menu"};
static void update_edit(void) {
    circlePosition c; hidCircleRead(&c);
    static int tick; ++tick;
    if (((held & KEY_DUP) || c.dy > 40) && tick % 4 == 0) ++edit_row;
    if (((held & KEY_DDOWN) || c.dy < -40) && tick % 4 == 0) --edit_row;
    int act = -1;
    for (int i = 0; i < 8; ++i) if (tap_px(246, 2 + i * 30, 74, 28)) act = i;
    if (down & (KEY_A | KEY_START)) act = 0;
    if (down & KEY_X) act = 1;
    if (down & KEY_R) act = 2;
    if (down & KEY_L) act = 3;
    if (down & KEY_B) act = 7;
    if (act == 1) edit_colour = (edit_colour + 1) % PALETTE;
    if (act == 2 && edit_len < MAX_LEN) edit_words[edit_len++] = 0;
    if (act == 3 && edit_len > 20) --edit_len;
    if (act == 4 || act == 5) for (int i = 0; i < edit_len; ++i) edit_words[i] = act == 4 ? 0xFFFF : 0;
    if (act == 6 || act == 0 || act == 7) edit_save();
    if (edit_row > edit_len - ROWS) edit_row = edit_len - ROWS;
    if (edit_row < 0) edit_row = 0;
    if (!(held & KEY_TOUCH)) edit_brush = -1;
    else if (touch.px < 244 && touch.py >= 15) {
        int r = edit_row + ROWS - 1 - (touch.py - 15) / CELL, k = -1;
        for (int i = 0; i < 16; ++i) if (touch.px >= cell_x(i) && touch.px < cell_x(i) + CELL) k = i;
        if (k >= 0 && r >= 0 && r < edit_len) {
            int m = 1 << bit_of(k);
            if (edit_brush < 0) edit_brush = !(edit_words[r] & m);
            if (edit_brush) edit_words[r] |= m; else edit_words[r] &= ~m;
        }
    }
    if (act == 0) { playtest = 1; infinite = 0; begin(); }
    else if (act == 7) screen = MENU;
    else { rc_load_words(&game, edit_words, edit_len, palette[edit_colour]); game.cam = (RcVec){0, 0, (edit_row + 1) * RC_TILE - 60}; }
}

/* ------------------------------------------------------------ drawing */
static void collect(void *ctx, const RcQuad *q) { (void)ctx; if (quad_n < (int)(sizeof quads / sizeof *quads)) quads[quad_n++] = *q; }
static void tunnel(int front, float cx, float cy, float s, float angle) {
    float a = angle * (float)M_PI / 180, c = cosf(a) * s, n = sinf(a) * s;
    for (int i = 0; i < quad_n; ++i) {
        const RcQuad *q = &quads[i]; float x[4], y[4];
        if (q->front != front) continue;
        for (int k = 0; k < 4; ++k) { x[k] = cx + q->x[k] * c - q->y[k] * n; y[k] = cy + q->x[k] * n + q->y[k] * c; }
        u32 col = C2D_Color32(q->rgb >> 16, q->rgb >> 8 & 255, q->rgb & 255, (int)(q->alpha * 255));
        C2D_DrawTriangle(x[0], y[0], col, x[1], y[1], col, x[2], y[2], col, 0);
        C2D_DrawTriangle(x[0], y[0], col, x[2], y[2], col, x[3], y[3], col, 0);
    }
}
static void stars(float cx, float angle) {
    C2D_Image im = C2D_SpriteSheetGetImage(sheet[S_stars], 0);
    float a = angle * (float)M_PI / 180, c = cosf(a), s = sinf(a);
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
        float dx = i * 330, dy = j * 240;
        C2D_DrawImageAtRotated(im, cx + dx * c - dy * s, 120 + dx * s + dy * c, 0, a, NULL, 1, 1);
    }
}
static void runner(int c, int clip, int frame, bool flip, float x, float y, float s, float alpha) {
    int i = gfx_char_first[c][clip] + frame - 1, sh = i < gfx_char_half ? S_chars0 : S_chars1;
    C2D_Image im = C2D_SpriteSheetGetImage(sheet[sh], i - (sh == S_chars1 ? gfx_char_half : 0));
    float w = im.subtex->width, left = flip ? -(gfx_char[i].x + w) : gfx_char[i].x;
    img(sh, i - (sh == S_chars1 ? gfx_char_half : 0), x + left * s, y + gfx_char[i].y * s, s, alpha, flip, NULL);
}
static void speed_buttons(float x, float y, int sel) {       /* x,y of the first circle */
    for (int i = 0; i < (intense_open() ? 3 : 2); ++i) {
        float px = sx(x) - 8, py = (y + i * 22.5f) * K - 8;
        img(S_ui, UI_SMALL + (sel == i ? 10 : 0), px, py, 1, 1, false, NULL);
        if (save.speed == i) img(S_ui, UI_CHECK_SMALL, px, py, 1, 1, false, NULL);
    }
    if (intense_open()) img(S_ui, UI_INTENSE, sx(x + 46) - 48, (y + 45) * K - 12, 1, 1, false, NULL);
}
static void draw_stage(float w, int top) {                    /* menus: same picture on both screens, the lower one is tappable */
    ox = (w - 330) / 2; float mid = w / 2;
    if (screen == SELECT) {
        C2D_DrawRectSolid(0, 0, 0, w, 240, C2D_Color32(0, 0, 0, 255)); stars(mid, 0);
        quad_n = 0; rc_draw(&game, 0, collect, NULL); tunnel(0, sx(275), 160 * K, K * .5f, 0);
        C2D_DrawRectSolid(0, 0, 0, sx(110), 240, C2D_Color32(0, 0, 0, 255)); C2D_DrawRectSolid(sx(440), 0, 0, w, 240, C2D_Color32(0, 0, 0, 255));
        img(S_select, 0, ox, 0, 1, 1, false, NULL);
        char b[8]; snprintf(b, sizeof b, "%d", level); 
        for (int i = 0; i < 9; ++i) if (i != 4) text(&font_big, b, sx(275) + i % 3 - 1, 210 + i / 3, 1, C2D_Color32(0, 0, 0, 255), 1);
        text(&font_big, b, sx(275), 211, 1, GREY, 1);
        return;
    }
    stars(mid, 0);
    if (screen == CREDITS) { img(S_credits, 0, ox, 0, 1, 1, false, NULL); return; }
    img(S_menu, 0, ox, 0, 1, 1, false, NULL);
    for (int i = 0; i < 4; ++i) {
        float x = sx(item[i][0]) - 14, y = item[i][1] * K - 14;
        img(S_ui, UI_BIG + (int)(hover[i] + .5f) - 1, x, y, 1, 1, false, NULL);
        int inten = save.speed == 2;
        if ((i == M_ADV && (inten ? save.max_level_int : save.max_level) > LEVELS) || (i == M_INF && (inten ? save.max_diff_int : save.max_diff) == 100)) img(S_ui, UI_CHECK_BIG, x, y, 1, 1, false, NULL);
    }
    speed_buttons(399, 323, cursor - M_NORMAL);
    for (int i = 0, n = costumes(); i < n; ++i) {
        float x = costume_x + 55 * i + 25 + (i == save.costume ? 12.5f : i > save.costume ? 25 : 0), e = fminf(x - 25, 303 - x - 25);
        float a = fminf(1, e / 40 * 2);
        if (a > 0) runner(i, 0, 1, false, sx(244.8f + x), 194.3f * K, i == save.costume ? 1.5f * 50 / 54.5f : 50 / 54.5f, a);
    }
    if (top) text(&font_tiny, "L / R change character", sx(545), 236, 1, GREY, 2);
}
static void draw_unlock(float w) {
    static float t = 1; t += 10 / 60.f; if (t >= gfx_char_frames[unlocked][0] + 1) t = 1;     /* called once per screen */
    ox = (w - 330) / 2; C2D_DrawRectSolid(0, 0, 0, w, 240, C2D_Color32(0, 0, 0, 255));
    img(S_unlock, 0, ox, 0, 1, 1, false, NULL); runner(unlocked, 0, (int)t, false, w / 2, 120, 100 / 54.5f, 1);
}
static void draw_game_top(void) {
    ox = 35;
    stars(200, mode_done ? 0 : (float)game.star_angle);
    if (mode_done) {
        img(infinite ? S_done_inf : save.speed == 2 ? S_done_int : S_done_adv, 0, ox, 0, 1, 1, false, NULL);
        text(&font_ui, "Press A to continue.", 200, 232, 1, GREY, 1); return;
    }
    quad_n = 0; rc_draw(&game, 1, collect, NULL);
    float a = (float)game.angle;
    tunnel(0, 200, 120, K, a);
    runner(save.costume, anim.clip, anim.frame, anim.flip, 200, (200 + 50 * (650.0f / 300 - .35f)) * K, 1, 1);
    tunnel(1, 200, 120, K, a);
    if (text_t < 250 && title[0]) text(&font_level, title, sx(268.95f + 285.5f - (float)(text_t - 1) * (2621.15f / 249) + 2), 46, 1, C2D_Color32(0, 204, 0, 255), 0);
    int f = (int)(starter + .5);
    if (f < 51 && gfx_starter[f - 1] != 255) {
        int i = gfx_starter[f - 1]; img(S_starter0 + i / 24, i % 24, sx(0) + 62, 60, 1, 1, false, NULL);
        if (f < 41) {
            char b[24];
            if (playtest) strcpy(b, "Level"); else if (infinite) snprintf(b, sizeof b, "%d%%", (int)(difficulty + .5)); else snprintf(b, sizeof b, "Level %d", level);
            text(&font_start, b, 200, 109, 1, C2D_Color32(58, 228, 1, 255), 1);
        }
    }
    if (complete && unlocked < 0) {
        u32 green = C2D_Color32(58, 228, 1, 255);
        img(S_ui, UI_COMPLETE, sx(0) + 60, 92, 1, 1, false, NULL);
        text(&font_small, "Press A to continue", 200, 142, 1, green, 1);
        if (!infinite && !playtest) text(&font_small, "Press Y to replay level", 200, 160, 1, green, 1);
    }
    if (unlocked >= 0) draw_unlock(400);
}
static void draw_pause(float w) {
    ox = (w - 330) / 2;
    C2D_DrawRectSolid(0, 0, 0, w, 240, C2D_Color32(0, 0, 0, 255)); stars(w / 2, 0);
    img(infinite ? S_pause_inf : S_pause_adv, 0, ox, 0, 1, 1, false, NULL);
    speed_buttons(26, 195, pause_sel - 3);
    if (infinite) { char b[32]; snprintf(b, sizeof b, "%d%%", (int)(difficulty + .5)); text(&font_ui, b, sx(150), 41, 1, GREY, 0);
        if (pause_sel == 1) {                                  /* left / right arrows after the number */
            float x = sx(150) + text_width(&font_ui, b, 1) + 6;
            C2D_DrawTriangle(x, 36, GREY, x + 6, 31, GREY, x + 6, 41, GREY, 0); C2D_DrawTriangle(x + 18, 36, GREY, x + 12, 31, GREY, x + 12, 41, GREY, 0);
        } }
    static const short mark[9][3] = {{4, 30, 155}, {4, 70, 170}, {4, 113, 150}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {416, 346, 106}, {411, 381, 114}, {20, 388, 82}};
    const short *m = mark[pause_sel];
    if (m[2]) C2D_DrawRectSolid(sx(m[0]), m[1] * K, 0, m[2] * K, 1.5f, C2D_Color32(200, 200, 200, 255));
    text(&font_ui, "Mute Music", sx(417), 205, 1, GREY, 0); text(&font_ui, "Mute Sound", sx(411), 226, 1, GREY, 0);
    for (int i = 0; i < 2; ++i) if (i ? save.sound_off : save.music_off) img(S_ui, UI_CHECK_SMALL, sx(392) - 8, (336 + 35 * i) * K - 8, 1, 1, false, NULL);
}
static void draw_edit(void) {
    char b[48]; u32 on = C2D_Color32(palette[edit_colour] >> 16, palette[edit_colour] >> 8 & 255, palette[edit_colour] & 255, 255);
    static const char *const wall[4] = {"Right", "Floor", "Left", "Ceiling"};
    C2D_DrawRectSolid(0, 0, 0, 320, 240, C2D_Color32(0, 0, 0, 255));
    for (int i = 0; i < 4; ++i) text(&font_tiny, wall[i], cell_x(i * 4) + 28, 11, 1, GREY, 1);
    for (int r = 0; r < ROWS; ++r) for (int c = 0; c < 16; ++c) {
        int row = edit_row + ROWS - 1 - r; bool t = row < edit_len && (edit_words[row] >> bit_of(c) & 1);
        C2D_DrawRectSolid(cell_x(c), 15 + r * CELL, 0, CELL - 1, CELL - 1, t ? on : row < 4 && c == 5 ? C2D_Color32(70, 70, 70, 255) : C2D_Color32(32, 32, 32, 255));
    }
    for (int i = 0; i < 8; ++i) { C2D_DrawRectSolid(246, 2 + i * 30, 0, 74, 28, C2D_Color32(45, 45, 45, 255)); text(&font_ui, edit_btn[i], 283, 20 + i * 30, 1, C2D_Color32(190, 190, 190, 255), 1); }
    snprintf(b, sizeof b, "Row %d of %d", edit_row + 1, edit_len); text(&font_tiny, b, 122, 237, 1, GREY, 1);
}
static void draw_controls(void) {
    u32 box = C2D_Color32(28, 28, 32, 255), hi = C2D_Color32(60, 60, 66, 255);
    stars(160, 0);
    C2D_DrawRectSolid(3, 63, 0, 75, 174, hold_px(0, 60, 80, 180) ? hi : box); C2D_DrawRectSolid(82, 63, 0, 75, 174, hold_px(80, 60, 80, 180) ? hi : box); C2D_DrawRectSolid(163, 63, 0, 154, 174, hold_px(160, 60, 160, 180) ? hi : box);
    text(&font_ui, "Left", 40, 155, 1, GREY, 1); text(&font_ui, "Right", 120, 155, 1, GREY, 1); text(&font_ui, "Jump", 240, 155, 1, GREY, 1);
    text(&font_ui, "Options", 314, 20, 1, GREY, 2);
    if (playtest) text(&font_tiny, "Press Select to edit", 6, 20, 1, GREY, 0);
}

/* Each screen is drawn at twice its size and averaged down by the display hardware, which smooths every edge. */
#define AA_FLAGS (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_XY))
static C3D_RenderTarget *make_target(gfxScreen_t s, int w) {
    C3D_RenderTarget *t = C3D_RenderTargetCreate(480, w * 2, GPU_RB_RGBA8, -1);
    if (!t) svcBreak(USERBREAK_PANIC);
    C3D_RenderTargetSetOutput(t, s, GFX_LEFT, AA_FLAGS);
    return t;
}
static void begin_screen(C3D_RenderTarget *t, int w) { C2D_TargetClear(t, C2D_Color32(0, 0, 0, 255)); C2D_SceneBegin(t); C2D_SceneSize(240, w, true); }
static void set_filter(int s, GPU_TEXTURE_FILTER_PARAM f) { C3D_TexSetFilter(C2D_SpriteSheetGetImage(sheet[s], 0).tex, f, f); }

#ifdef AUTOTEST
#include "../tests/autotest.h"
#endif

int main(void) {
    gfxInitDefault(); C3D_Init(C3D_DEFAULT_CMDBUF_SIZE); C2D_Init(C2D_DEFAULT_MAX_OBJECTS); C2D_Prepare();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_RenderTarget *top = make_target(GFX_TOP, 400), *bottom = make_target(GFX_BOTTOM, 320);
#ifdef AUTOTEST
    at_target[0] = top; at_target[1] = bottom;
#endif
#define X(n) sheet[S_##n] = C2D_SpriteSheetLoadFromMem(t3x_##n, t3x_##n##_end - t3x_##n);
    SHEETS
#undef X
    for (int i = 0; i < S_COUNT; ++i) if (!sheet[i]) svcBreak(USERBREAK_PANIC);
    mkdir("sdmc:/3ds", 0777); mkdir(DIR_, 0777);
    srand((unsigned)osGetTime());
    save_load(&save, DIR_ "/run.sav", DIR_ "/save.dat", DIR_ "/settings.dat");
    if (save.costume >= costumes()) save.costume = 0;
    rc_view = 390;                                             /* half the diagonal of the 400x240 screen */
    rc_init(&game); wear(save.costume); edit_load(); costume_x = -save.costume * 55 + 114; audio_init();
    u64 last = svcGetSystemTick();
    while (aptMainLoop() && !quit) {
        hidScanInput(); down = hidKeysDown(); held = hidKeysHeld(); tapped = down & KEY_TOUCH;
        if (held & KEY_TOUCH) hidTouchRead(&touch);
        u64 now = svcGetSystemTick(); double dt = (now - last) / (double)SYSCLOCK_ARM11; last = now;
        if (dt > .2) dt = 0;                                   /* like the original: skip time after a long stall */
#ifdef AUTOTEST
        if (!at_log && !at_done) { srand(1); at_open(); }
        dt = 1 / 60.; u64 at_start = svcGetSystemTick(); if (!at_input()) dt = 0; else
#endif
        switch (screen) {
            case MENU: update_menu(dt); break;
            case SELECT: update_select(); break;
            case CREDITS: if ((down & (KEY_A | KEY_B)) || tap(10, 355, 100, 45)) screen = MENU; break;
            case GAME: update_game(dt); break;
            default: update_edit(); break;
        }
        audio_music(screen == GAME && !save.music_off); audio_update();
#ifdef AUTOTEST
        u64 at_wait = svcGetSystemTick();
#endif
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
#ifdef AUTOTEST
        at_start += svcGetSystemTick() - at_wait;
#endif
        /* pictures shown at their own size stay sharp; enlarged or turning ones are smoothed */
        bool big = screen != GAME || unlocked >= 0;
        set_filter(S_chars0, big ? GPU_LINEAR : GPU_NEAREST); set_filter(S_chars1, big ? GPU_LINEAR : GPU_NEAREST);
        set_filter(S_stars, screen == GAME && fmod(game.star_angle, 90) != 0 ? GPU_LINEAR : GPU_NEAREST);
        begin_screen(top, 400);
        if (screen == GAME) { if (paused) draw_pause(400); else draw_game_top(); }
        else if (screen == EDIT) { stars(200, 0); quad_n = 0; rc_draw(&game, 2, collect, NULL); tunnel(0, 200, 120, K, 0); }
        else draw_stage(400, 1);
        begin_screen(bottom, 320);
        if (screen == GAME) { if (paused) draw_pause(320); else if (unlocked >= 0) draw_unlock(320); else if (mode_done) stars(160, 0); else draw_controls(); }
        else if (screen == EDIT) draw_edit();
        else draw_stage(320, 0);
#ifdef AUTOTEST
        if (quad_n > at_quads) at_quads = quad_n;
        at_start = svcGetSystemTick() - at_start; at_cpu_sum += at_start; ++at_frames; if (at_start > at_cpu_max) at_cpu_max = at_start;
#endif
        C3D_FrameEnd(0);
    }
    store(); audio_exit();
    for (int i = 0; i < S_COUNT; ++i) C2D_SpriteSheetFree(sheet[i]);
    C2D_Fini(); C3D_Fini(); gfxExit();
    return 0;
}
