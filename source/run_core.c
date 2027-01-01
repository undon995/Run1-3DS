#include "run_core.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define T RC_TILE
#define R 15.0                   /* player radius */
static const double PI_ = 3.14159265358979323846;

static double default_random(void) { return rand() / ((double)RAND_MAX + 1.0); }
double (*rc_random)(void) = default_random;
static double fl_round(double x) { return floor(x + 0.5); }
static double dmin(double a, double b) { return a < b ? a : b; }
static double dmax(double a, double b) { return a > b ? a : b; }
static double half(double t) { return pow(0.5, t); }

/* ------------------------------------------------------------ colours */
uint32_t rc_min_brightness(uint32_t c) {              /* _-68._-7v */
    int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    double t = r * r + g * g + b * b;
    if (t >= 17424) return c < 0xFFFFFF ? c : 0xFFFFFF;
    if (!r && !g && !b) return 5000268;
    t = 132 / dmax(1, sqrt(t));
    return (((uint32_t)(t * r) << 16) & 0xFF0000) | (((uint32_t)(t * g) << 8) & 0xFF00) | ((uint32_t)(t * b) & 255);
}

static uint32_t scale_rgb(uint32_t c, double m) {     /* _-4O._-6c */
    if (m <= 0) return 0;
    uint32_t r = (uint32_t)dmin((c & 0xFF0000) * m, 0xFF0000) & 0xFF0000;
    uint32_t g = (uint32_t)dmin((c & 0xFF00) * m, 0xFF00) & 0xFF00;
    uint32_t b = (uint32_t)dmin((c & 0xFF) * m, 0xFF) & 0xFF;
    return r | g | b;
}

static int chan(double v) { return v <= 0 ? 0 : v >= 1 ? 255 : (int)(v * 255); }
uint32_t rc_hsl(int h, double s, double l) {          /* _-4Y._-3W */
    if (h >= 360) h %= 360; else if (h < 0) h = h % 360 + 360;
    s = dmax(0, dmin(1, s)); l = dmax(0, dmin(1, l));
    double c = l <= 0.5 ? 2 * l * s : 2 * (1 - l) * s, m = l - 0.5 * c, p = h / 60.0;
    double x = c * (1 - fabs(fmod(p, 2) - 1)), r = m, g = m, b = m;
    if (p < 1) { r += c; g += x; } else if (p < 2) { r += x; g += c; }
    else if (p < 3) { g += c; b += x; } else if (p < 4) { g += x; b += c; }
    else if (p < 5) { r += x; b += c; } else { r += c; b += x; }
    return (uint32_t)chan(r) << 16 | (uint32_t)chan(g) << 8 | (uint32_t)chan(b);
}

/* ------------------------------------------------------------- levels */
static void ring(uint8_t c[6][6]) {
    memset(c, 0, 36);
    for (int i = 1; i < 5; ++i) c[0][i] = c[5][i] = c[i][0] = c[i][5] = 1;
}

void rc_init(RcGame *g) {
    memset(g, 0, sizeof *g);
    g->jump = -445; g->gravity = 890;
    rc_set_character(g, 0);
    g->p.y = RC_PLAYER_Y; g->p.z = RC_PLAYER_Z;
}

void rc_set_character(RcGame *g, int skater) {        /* loadPlayerAnimation */
    g->max_fwd = skater ? 630 : 410;
    g->max_side = skater ? 330 : 240;
    g->side_stop = skater ? 500 : 600;
}

static void new_level(RcGame *g) {                    /* _-68 constructor defaults */
    g->deaths = 0; g->rot = g->rot_to = g->rot_raw = 0; g->rot_t = RC_ROT_TIME; g->angle = 0; g->pending = 0;
    g->normal = (RcVec){0, 0, 0}; g->ground_t = 0; g->jump_t = -1; g->jump_held = 1;
    g->to_x = g->to_y = g->from_x = g->from_y = 0; g->cam = (RcVec){0, 0, 0};
}

void rc_load_words(RcGame *g, const uint16_t *w, int count, uint32_t rgb) {   /* _-4u */
    new_level(g);
    int n = (count > 20 ? count : 20) + 2;
    if (n > RC_MAX_SEGS) n = RC_MAX_SEGS;
    g->segs = n;
    for (int i = 0; i < n; ++i) ring(g->cell[i]);
    for (int i = 1; i < n - 1 && i <= count; ++i) {
        unsigned v = w[i - 1];
        memset(g->cell[i], 0, 36);
        for (int k = 0; k < 4; ++k) {
            g->cell[i][4 - k][5] = (v >> (12 + k)) & 1;
            g->cell[i][5][1 + k] = (v >> (8 + k)) & 1;
            g->cell[i][1 + k][0] = (v >> (4 + k)) & 1;
            g->cell[i][0][4 - k] = (v >> k) & 1;
        }
    }
    g->color = rc_min_brightness(rgb);
    rc_rebuild(g);
}

uint8_t *rc_flat(RcGame *g, int c, int row) {
    if (row < 0 || row >= g->segs - 2 || c < 0 || c > 15) return NULL;
    uint8_t (*s)[6] = g->cell[row + 1];
    return c < 4 ? &s[c + 1][5] : c < 8 ? &s[5][8 - c] : c < 12 ? &s[12 - c][0] : &s[0][c - 11];
}

static void drift(double *pos, double *dir, double hard) {
    *dir = dmax(-0.4, dmin(0.4, (rc_random() - 0.5) + *dir));
    *pos = *pos + (rc_random() < hard / 150 ? *dir : 0);
    if (*pos >= 16) *pos -= 16; else if (*pos < 0) *pos += 16;
}

void rc_load_infinite(RcGame *g, double d) {          /* _-6U constructor */
    new_level(g);
    double hard = pow(d / 100, 1.3) * 90 + 10, a = 5, da = 0;
    double b = 11 + fl_round(4 * (rc_random() - 0.5)), db = 0, fill = 60 / pow(hard, 1.18);
    g->segs = 2 + (int)fl_round(30 + d * 0.5);
    ring(g->cell[0]); ring(g->cell[g->segs - 1]);
    for (int z = 1; z < g->segs - 1; ++z) {
        memset(g->cell[z], 0, 36);
        for (int c = 0; c < 16; ++c) {
            int na = (int)fabs(c - a); if (na > 8) na = 16 - na;
            int nb = (int)fabs(c - b); if (nb > 8) nb = 16 - nb;
            double v = fill * rc_random();
            v += fl_round(((rc_random() / (na * 0.2 + 1.3)) + 0.15) - hard * 0.0005);
            v += fl_round(((rc_random() / (nb * 0.3 + 1.5)) + 0.12) - hard * 0.0005);
            *rc_flat(g, c, z - 1) = v > 0.5;
        }
        if (z > 9 - hard * 0.0667) { drift(&a, &da, hard); drift(&b, &db, hard); }
    }
    static const struct { int h; double ds, l, dl; } hue[6] = {
        {200, .1, .35, .35}, {160, .1, .35, .35}, {120, .1, .3, .4}, {70, .1, .3, .4}, {30, .1, .25, .4}, {2, .05, .25, .3}};
    int k = (int)(d / 20); if (k < 0 || k > 5) k = 5;
    double h = fl_round(hue[k].h + rc_random() * 10), s = 1 - rc_random() * hue[k].ds, l = hue[k].l + rc_random() * hue[k].dl;
    g->color = rc_hsl((int)h, s, l);
    if (d >= 99) { h = fl_round(rc_random() * 5); g->color = rc_hsl((int)h, 1, 0.45 + rc_random() * 0.1); }
    g->color = rc_min_brightness(g->color);
    rc_rebuild(g);
}

void rc_rebuild(RcGame *g) {
    for (int i = 1; i <= 4; ++i) g->cell[i][5][3] = 1;  /* _-6v: there is always ground to start on */
    if (!g->placed) { g->placed = 1; g->p = (RcVec){T * 0.5, T * 1.5, -T * 0.5}; }
    rc_reset(g, 1);
}

void rc_reset(RcGame *g, int new_lvl) {               /* _-1x */
    g->rot = 0; g->angle = g->star_angle = 0; g->rot_t = RC_ROT_TIME; g->pending = 0;
    if (new_lvl) {
        g->p.x = dmax(-T * 2 + 16, dmin(T * 2 - 16, g->p.x));
        g->p.y = dmin(T * 2 - 15, g->p.y);
        g->p.z = -4.756 * g->max_fwd + (g->p.z - (int)g->p.z);
        g->deaths = 0;
    } else {
        g->p = (RcVec){T * 0.5, T * 1.5, -T * 0.5};
        g->v = (RcVec){0, 0, 0};
        ++g->deaths;
    }
}

int rc_complete(const RcGame *g) { return g->p.z > g->segs * T && g->p.y + 15 <= T * 2; }

/* ------------------------------------------------------------ physics */
static int at(const uint8_t c[6][6], int a, int b) { return a < 0 || a > 5 || b < 0 || b > 5 ? 0 : c[a][b]; }
int rc_cell(const RcGame *g, int x, int y, int z) {   /* _-2a */
    if (z > g->segs - 1) z = g->segs - 1;
    if (z < 0) z = 0;
    const uint8_t (*c)[6] = (const uint8_t (*)[6])g->cell[z];
    switch (g->rot_t > 0 && g->rot_t < RC_ROT_TIME ? g->rot_to : g->rot) {
        case 0: return at(c, y, x);
        case 1: return at(c, 5 - x, y);
        case 2: return at(c, 5 - y, 5 - x);
        default: return at(c, x, 5 - y);
    }
}

typedef struct { int x, y, z; } Idx;
static Idx idx(RcVec p) {                             /* _-3U */
    Idx i = {(int)floor((p.x + RC_HALF) / T), (int)floor((p.y + RC_HALF) / T), (int)floor(p.z / T)};
    return i;
}

/* Push the player out of a corner/edge at grid point (x,y,z), using only the
   axes in `m`. Velocity follows from the corrected position. */
enum { X = 1, Y = 2, Z = 4 };
static int push(RcGame *g, const RcVec *old, double dt, int x, int y, int z, int m, RcVec *n) {
    double dx = m & X ? (x * T - RC_HALF) - g->p.x : 0, dy = m & Y ? (y * T - RC_HALF) - g->p.y : 0, dz = m & Z ? z * T - g->p.z : 0;
    double d = dx * dx + dy * dy + dz * dz;
    if (!(d < R * R)) return 0;
    d = sqrt(d);
    if (m & X) { g->p.x = g->p.x - (((R / d) * dx) - dx); g->v.x = (g->p.x - old->x) / dt; }
    if (m & Y) { g->p.y = g->p.y - (((R / d) * dy) - dy); g->v.y = (g->p.y - old->y) / dt; }
    if (m & Z) { g->p.z = g->p.z - (((R / d) * dz) - dz); g->v.z = (g->p.z - old->z) / dt; }
    n->x = dx / d; n->y = dy / d; n->z = dz / d;
    return 1;
}

static void start_rotation(RcGame *g, int dir) {      /* "for" */
    while (dir < -1) dir += 4;
    while (dir > 2) dir -= 4;
    if (!dir) return;
    g->rot_raw = g->rot + dir;
    g->rot_to = (g->rot_raw + 8) & 3;
    g->v.x = g->normal.y == 1 ? (dir == -1 ? -30 : 30) : 0;
    g->v.y = 0;
    g->v.z = g->v.z / 3;
    double x = g->p.x, y = g->p.y;
    if (dir == -1) { g->to_x = y; g->to_y = -x; }
    else if (dir == 1) { g->to_x = -y; g->to_y = x; }
    else { g->to_x = -x; g->to_y = -y + 1; }
    switch (g->rot) {
        case 0: g->from_x = x; g->from_y = y; break;
        case 1: g->from_x = y; g->from_y = -x; break;
        case 2: g->from_x = -x; g->from_y = -y; break;
        default: g->from_x = -y; g->from_y = x; break;
    }
    g->rot_t = 0;
}

static void finish_rotation(RcGame *g) {              /* _-7l */
    g->p.x = dmin(T * 2 - 16.1, dmax(-T * 2 + 16.1, g->to_x));
    g->p.y = g->to_y;
    g->rot = g->rot_to;
    g->angle = g->star_angle = g->rot * 90;
    RcVec q = g->p; q.y += R;
    Idx i = idx(q);
    if (rc_cell(g, i.x, i.y, i.z) > 0) g->p.y = (-RC_HALF + i.y * T) - R;
    g->ground_t = 0.1 / 2;
}

static double ease(double t, double b, double c, double d) {   /* _-32, cubic in/out */
    c /= 2; t /= d / 2;
    if (t < 1) return b + c * t * t * t;
    t -= 2;
    return b + c * t * t * t + c * 2;
}

static void approach(RcGame *g, double dt, double target, double slow, double fast) {
    g->v.x = target - (target - g->v.x) * half(dt / (g->ground_t > 0.1 ? fast : slow));
}

void rc_step(RcGame *g, double dt, int left, int right, int jump) {   /* _-3B */
    if (dt <= 0) return;
    if (g->pending) { start_rotation(g, g->pending); g->pending = 0; }
    if (g->rot_t < RC_ROT_TIME) {
        g->rot_t += dt;
        if (g->rot_t >= RC_ROT_TIME) { finish_rotation(g); return; }
        if (!jump && g->rot_t > RC_ROT_TIME * 0.5) g->jump_held = 0;
        g->angle = g->star_angle = ease(g->rot_t, g->rot * 90, (g->rot_raw - g->rot) * 90, RC_ROT_TIME);
        double a = g->angle * PI_ / 180;
        g->cam.x = g->from_x - sin(a) * RC_PLAYER_Y;
        g->cam.y = g->from_y - cos(a) * RC_PLAYER_Y;
        return;
    }
    RcVec old = g->p, n;
    Idx i;
    g->normal = (RcVec){0, 0, 0};
    g->pending = 0;

    /* sideways speed */
    double was = g->v.x;
    if (right && !left) approach(g, dt, g->max_side, .28, .24);
    if (left && !right) approach(g, dt, -g->max_side, .28, .24);
    int pushing = (left && g->v.x < 0) || (right && g->v.x > 0);
    if (!pushing || (left && right)) {
        g->v.x = g->v.x * half(dt / (g->ground_t > 0.1 ? .23 : .27));
        if (g->p.x + R > T * 2) approach(g, dt, -g->max_side * 0.3, .28, .24);
        else if (g->p.x - R < -T * 2) approach(g, dt, g->max_side * 0.3, .28, .24);
        if (fabs(g->v.x) < 0.07 * g->max_side) g->v.x = 0;
    }
    int brake = (was > g->v.x) == (g->v.x > 0);
    if (fabs(was - g->v.x) > g->side_stop * dt * (brake ? 2 : 1)) {
        int down = was > g->v.x;
        g->v.x = was - ((g->side_stop * (down ? 1 : -1)) * dt) * (brake ? 2 : 1);
    }
    g->p.x = g->p.x + ((was + g->v.x) / 2) * dt;

    /* running off the side onto a neighbouring wall */
    if (g->v.x >= 0) {
        RcVec q = g->p; q.x += R; i = idx(q);
        int hit = i.x == 5 && rc_cell(g, i.x, i.y, i.z) > 0;
        if (hit || (g->p.x > T * 2 && g->p.y < T * 2)) g->pending = 1;
    }
    if (g->v.x <= 0) {
        RcVec q = g->p; q.x -= R; i = idx(q);
        int hit = i.x == 0 && rc_cell(g, i.x, i.y, i.z) > 0;
        if (hit || (g->p.x < -T * 2 && g->p.y < T * 2)) g->pending = -1;
    }

    /* falling and landing */
    was = g->v.y;
    g->v.y = g->v.y + g->gravity * dt;
    if (!g->pending) g->p.y = g->p.y + ((g->v.y + was) / 2) * dt;
    if (g->v.y > 0) {
        RcVec q = g->p; q.y += R; i = idx(q);
        if (old.y <= T * 2 && rc_cell(g, i.x, i.y, i.z) > 0) {
            g->p.y = (-RC_HALF + i.y * T) - R;
            g->v.y = 0; g->normal.y = 1; g->jump_t = -1;
            q = g->p; q.y += R; q.z += T * 0.2; i = idx(q);
            if (rc_cell(g, i.x, i.y, i.z) == 0) g->normal.y = 0.97;
        }
    } else if (g->p.y - R < -2 * T) {
        g->p.y = -2 * T + R; g->v.y = 0; g->pending = 2;
    }
    if (g->p.y > RC_HALF * 1.5) rc_reset(g, 0);

    /* forward speed */
    was = g->v.z;
    g->v.z = g->max_fwd - (g->max_fwd - g->v.z) * half(dt / (g->ground_t > 0.1 ? .22 : .26));
    if (!g->pending) g->p.z = g->p.z + ((g->v.z + was) / 2) * dt;
    if (g->p.z > (g->segs + 40) * T) g->p.z -= 20 * T;

    /* edges and corners of nearby tiles, in the original's order */
    i = idx(g->p);
    if (rc_cell(g, i.x, i.y + 1, i.z + 1) > 0 && push(g, &old, dt, 0, i.y + 1, i.z + 1, Y | Z, &n)) g->normal = n;
    i = idx(g->p);
    if (rc_cell(g, i.x, i.y + 1, i.z - 1) > 0 && push(g, &old, dt, 0, i.y + 1, i.z, Y | Z, &n)) g->normal = (RcVec){0, 0.95, 0};
    i = idx(g->p);
    if (rc_cell(g, i.x + 1, i.y + 1, i.z) > 0 && rc_cell(g, i.x, i.y + 1, i.z) == 0 && push(g, &old, dt, i.x + 1, i.y + 1, 0, X | Y, &n)) g->normal = n;
    i = idx(g->p);
    if (rc_cell(g, i.x - 1, i.y + 1, i.z) > 0 && rc_cell(g, i.x, i.y + 1, i.z) == 0 && push(g, &old, dt, i.x, i.y + 1, 0, X | Y, &n)) g->normal = n;
    i = idx(g->p);
    if (i.x + 1 == 5 && rc_cell(g, 5, i.y - 1, i.z) > 0) push(g, &old, dt, 5, i.y, 0, X | Y, &n);
    i = idx(g->p);
    if (i.x - 1 == 0 && rc_cell(g, 0, i.y - 1, i.z) > 0) push(g, &old, dt, 1, i.y, 0, X | Y, &n);
    i = idx(g->p);
    if (i.x + 1 == 5 && rc_cell(g, 5, i.y, i.z + 1) > 0 && push(g, &old, dt, 5, 0, i.z + 1, X | Z, &n) && right && !left) g->pending = 1;
    i = idx(g->p);
    if (i.x - 1 == 0 && rc_cell(g, 0, i.y, i.z + 1) > 0 && push(g, &old, dt, 1, 0, i.z + 1, X | Z, &n) && left && !right) g->pending = -1;
    i = idx(g->p);
    if (rc_cell(g, i.x - 1, i.y + 1, i.z + 1) > 0) push(g, &old, dt, i.x, i.y + 1, i.z + 1, X | Y | Z, &n);
    i = idx(g->p);
    if (rc_cell(g, i.x + 1, i.y + 1, i.z + 1) > 0) push(g, &old, dt, i.x + 1, i.y + 1, i.z + 1, X | Y | Z, &n);
    i = idx(g->p);
    if (i.x - 1 == 0 && rc_cell(g, 0, i.y - 1, i.z + 1) > 0) push(g, &old, dt, 1, i.y, i.z + 1, X | Y | Z, &n);
    i = idx(g->p);
    if (i.x + 1 == 5 && rc_cell(g, 5, i.y - 1, i.z + 1) > 0) push(g, &old, dt, 5, i.y, i.z + 1, X | Y | Z, &n);

    /* jumping: holding the key jumps again after 0.1 s on the ground */
    if (g->normal.y < 0.2) g->ground_t = 0; else g->ground_t += dt;
    if (jump) {
        if (g->ground_t > 0 && (g->ground_t > 0.1 || !g->jump_held)) {
            g->v.x += g->jump * g->normal.x; g->v.y += g->jump * g->normal.y; g->v.z += g->jump * g->normal.z;
            g->ground_t = 0; g->jump_t = 0;
        }
        g->jump_held = 1;
    } else {
        if (g->jump_t >= 0.05 && g->jump_t < 0.5) {       /* let go early = lower jump */
            g->v.y += g->gravity * dt * 0.4;
            if (g->jump_t < 0.5 * 0.2) g->v.y += g->gravity * dt * 0.4;
        }
        g->jump_held = 0;
    }
    if (g->jump_t >= 0) g->jump_t += dt;
}

/* ------------------------------------------------------------ drawing */
/* Tiles wholly outside this distance from the centre are skipped: 275 in the original (550 wide stage).
   The 3DS screen shows more at the sides, so the game raises it. */
double rc_view = 275;
static double mult(double mid, double cam) { double d = mid - cam; return 1 - (d + 2 * dmax(0, d - 1200)) * 0.0004; }

static void face(RcVec cam, double z, int r0, int c0, int r1, int c1, uint32_t rgb, int front, RcEmit emit, void *ctx) {
    double m = mult(z + T * 0.5, cam.z);
    uint32_t c = scale_rgb(rgb, m);
    if (!c) return;
    RcQuad q; q.rgb = c; q.alpha = m >= 0.1 ? 1 : m / 0.1; q.front = front;
    double x[2] = {-RC_HALF + c0 * T - cam.x, -RC_HALF + c1 * T - cam.x}, y[2] = {-RC_HALF + r0 * T - cam.y, -RC_HALF + r1 * T - cam.y};
    double f[2];
    for (int k = 0; k < 2; ++k) { double d = z + k * T - cam.z; if (d < 0) d = 0; f[k] = 650.0 / (d + 20) - 0.35; }
    double lo = 1e9, hi = -1e9, top = 1e9, bot = -1e9;
    for (int k = 0; k < 4; ++k) {
        int e = k == 1 || k == 2, far = k >= 2;
        double px = x[e] * f[far], py = y[e] * f[far];
        q.x[k] = (float)px; q.y[k] = (float)py;
        lo = dmin(lo, px); hi = dmax(hi, px); top = dmin(top, py); bot = dmax(bot, py);
    }
    if (bot < -rc_view || top > rc_view || hi < -rc_view || lo > rc_view) return;
    emit(ctx, &q);
}

/* One slice of tunnel. Neighbouring tiles of a wall are a single polygon. */
static void slice(const RcGame *g, RcVec cam, int s, double z, const uint32_t shade[5], int front, RcEmit emit, void *ctx) {
    const uint8_t (*c)[6] = (const uint8_t (*)[6])g->cell[s];
    struct { int8_t r0, c0, r1, c1, k; } f[16]; int n = 0;
    for (int w = 0; w < 4; ++w)
        for (int i = 1; i < 5; ++i) {
#define ON(j) (w == 0 ? c[0][j] : w == 1 ? c[5][j] : w == 2 ? c[j][0] : c[j][5])
            if (!ON(i)) continue;
            int e = i; while (e < 5 && ON(e)) ++e;
            if (w < 2) { f[n].r0 = f[n].r1 = w ? 5 : 1; f[n].c0 = i; f[n].c1 = e; f[n++].k = w ? 3 : 1; }
            else { f[n].c0 = f[n].c1 = w == 3 ? 5 : 1; f[n].r0 = i; f[n].r1 = e; f[n++].k = w == 3 ? 2 : 4; }
            i = e;
        }
    while (n--) face(cam, z, f[n].r0, f[n].c0, f[n].r1, f[n].c1, shade[f[n].k], front, emit, ctx);
}

void rc_draw(RcGame *g, int in_game, RcEmit emit, void *ctx) {   /* _-68.display */
    const uint32_t shade[5] = {g->color, scale_rgb(g->color, .97), scale_rgb(g->color, 1.06), scale_rgb(g->color, 1.03), scale_rgb(g->color, .94)};
    if (in_game == 2) in_game = 0;                    /* editor preview: caller placed the camera */
    else if (g->rot_t < RC_ROT_TIME) {}               /* rc_step moves the camera while turning */
    else if (!in_game) g->cam = (RcVec){0, 0, T};
    else {
        double x = g->p.x, y = g->p.y;
        switch (g->rot) {
            case 0: g->cam.x = x; g->cam.y = y - 50; break;
            case 1: g->cam.x = y - 50; g->cam.y = -x; break;
            case 2: g->cam.x = -x; g->cam.y = -y + 50; break;
            default: g->cam.x = -y + 50; g->cam.y = x; break;
        }
        g->cam.z = g->p.z - RC_PLAYER_Z;
    }
    RcVec cam = g->cam;
    int last = g->segs - 1, focus = in_game ? (int)(dmax(0, g->p.z / T) - 1) : -1, s;

    /* the exit tube carries on for as far as you can see */
    double z = last * T;
    if (cam.z < z + T ? mult(z + T * .5, cam.z) > 0 : 1) {
        int k = 0;
        while (mult(z + k * T + T * .5, cam.z) > 0) ++k;
        for (--k; k >= 0; --k) if (cam.z < z + (k + 1) * T) slice(g, cam, last, z + k * T, shade, 0, emit, ctx);
    }
    for (s = last - 1; s > focus && s > 0; --s) if (cam.z < (s + 1) * T) slice(g, cam, s, s * T, shade, 0, emit, ctx);
    if (s == focus && focus > 0 && cam.z < (s + 1) * T) slice(g, cam, s, s * T, shade, 0, emit, ctx);
    focus -= 4;
    for (; s >= focus && s > 0; --s) if (cam.z < (s + 1) * T) slice(g, cam, s, s * T, shade, in_game, emit, ctx);
    /* ...and so does the entrance, back towards the camera */
    if (cam.z < T)
        for (int k = -(int)dmax(0, ceil(-cam.z / T)) - 1; k <= 0; ++k)
            if (cam.z < (k + 1) * T) slice(g, cam, 0, k * T, shade, in_game && focus >= 0, emit, ctx);
}

/* ---------------------------------------------------------- animation */
void rc_anim_init(RcAnim *a, const int frames[RA_CLIPS], int skater) {
    memset(a, 0, sizeof *a);
    for (int i = 0; i < RA_CLIPS; ++i) { a->frames[i] = frames[i]; a->cur[i] = 1; }
    a->skater = skater; a->t = a->prev_t = 1; a->frame = 1;
}

static void skate_delay(RcAnim *a, double vz) { a->delay = vz < 400 ? 0.02 : vz < 625 ? 0.02 + (0.15 - 0.02) / 10 : 0.15; }

void rc_anim_step(RcAnim *a, double dt, int air, double vx, double vy, double vz) {   /* _-O._-1L */
    a->dir = vx < -70 ? -1 : vx > 70 ? 1 : 0;
    a->flip = 0;
    if (air || a->jumping) {
        a->jumping = 1;
        if (a->dir < 0) a->clip = RA_JUMP_SIDE;
        else if (a->dir > 0) { a->clip = a->frames[RA_JUMP_OTHER] ? RA_JUMP_OTHER : RA_JUMP_SIDE; a->flip = !a->frames[RA_JUMP_OTHER]; }
        else a->clip = RA_JUMP;
    } else if (a->dir < 0) a->clip = RA_RUN_SIDE;
    else if (a->dir > 0) { a->clip = a->frames[RA_RUN_OTHER] ? RA_RUN_OTHER : RA_RUN_SIDE; a->flip = !a->frames[RA_RUN_OTHER]; }
    else a->clip = RA_RUN;
    int total = a->frames[a->clip];
    if (a->jumping) {
        if (vy > 250) a->t = 10;
        else if (vy > -100) { a->t += 30 * dt; if (air && a->t > 10) a->t = 10; }
        else a->t = 2;
        if (!air && (a->cur[a->clip] < 10 || a->t > 14)) a->jumping = 0;
    } else {
        int h = total / 2;
        if (!a->skater) a->t += 0.06 * vz * dt;
        else if (a->delay > 0) a->delay -= dt;
        else {
            if (vz > 20) a->t += 0.06 * vz * dt;
            else if (fabs(vx) > 40) {
                a->t += 0.1 * fabs(vx) * dt;
                while (a->t > total / 2.0) { a->t -= total / 2.0; skate_delay(a, vz); }
                while (a->t < 1) a->t += total;
            } else a->t = 1;
            if (a->t > total + 1) { a->t -= total; skate_delay(a, vz); }
            if (a->t >= h && a->prev_t <= h) skate_delay(a, vz);
        }
        if (a->t > total + 1) a->t -= total;
    }
    a->frame = a->clip == RA_RUN_SIDE && a->flip ? ((int)a->t + 8) % 18 + 1 : (int)a->t;
    if (a->frame < 1) a->frame = 1;
    if (a->frame > total) a->frame = total;
    a->cur[a->clip] = a->frame;
    a->prev_t = a->t;
}
