/* Finds button presses that finish a level, using the real engine (beam search), and prints them as autotest commands.
   gcc -O2 -Iinclude tests/plan.c source/run_core.c source/original_maps.c -lm -o plan && ./plan LEVEL SPEED(0-2) SKATER IDLE_FRAMES LOADS */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "run_core.h"
#include "original_maps.h"
#ifndef W
#define W 400
#endif
#ifndef C
#define C 6                       /* frames per decision */
#endif
#ifndef DEPTH
#ifndef DEPTH
#define DEPTH 1200
#endif
#endif
typedef struct { RcGame g; int node; } St;
typedef struct { int parent; char act; } Node;
static St cur[W], next[W * 6]; static Node *node; static int nodes;
static double ts;
static int steps(RcGame *g, int a) {     /* same slicing as update_game() */
    double rest = ts / 60; int l = a % 3 == 1, r = a % 3 == 2, j = a > 2;
    for (; rest > .02; rest -= .02) rc_step(g, .02, l, r, j);
    rc_step(g, rest, l, r, j);
    return !g->deaths;
}
static double score(const RcGame *g) { return g->p.z + (g->rot_t < RC_ROT_TIME ? 100 : 0) - (g->p.y > 175 ? 150 : 0); }
static int cmp(const void *a, const void *b) { double x = score(&(*(St **)a)->g), y = score(&(*(St **)b)->g); return x < y ? 1 : x > y ? -1 : 0; }
int main(int c, char **v) {
    int lev = atoi(v[1]), sp = atoi(v[2]), sk = atoi(v[3]), idle = atoi(v[4]); int loads = c > 5 ? atoi(v[5]) : 2;
    const RunOriginalLevel *l = &run_original_levels[lev - 1]; static RcGame g; static const double speed[3] = {1, 1.5, 2};
    ts = (1 + lev * .005) * speed[sp]; node = malloc(sizeof *node * W * (size_t)DEPTH);
    rc_init(&g); rc_set_character(&g, sk); while (loads--) rc_load_words(&g, run_original_words + l->offset, l->length, l->color_rgb);
    for (int i = 0; i < 2; ++i) steps(&g, 3);
    for (int i = 0; i < idle; ++i) steps(&g, 0);
    double far = 0; int when = 0; int n = 1; cur[0].g = g; cur[0].node = -1;
    for (int d = 0; d < DEPTH && n; ++d) {
        int m = 0; for (int i = 0; i < n; ++i) if (cur[i].g.p.z > far && cur[i].g.p.y < 165) far = cur[i].g.p.z, when = d;
        for (int i = 0; i < n; ++i) for (int a = 0; a < 6; ++a) {
            St *s = &next[m]; *s = cur[i]; int ok = 1, won = 0;
            for (int k = 0; k < C && ok && !won; ++k) { ok = steps(&s->g, a); won = ok && rc_complete(&s->g); }
            if (!ok || s->g.p.y > 240) continue;
            s->node = cur[i].node * 8 + a; ++m;
            if (won) {
                int q = cur[i].node, t = 0; static char out[DEPTH + 1]; out[t++] = a;
                for (; q >= 0; q = node[q].parent) out[t++] = node[q].act;
                for (int z = t; z > 0;) { int b = out[--z], e = 1; while (z > 0 && out[z - 1] == b) --z, ++e; printf("k %x %d\n", (b % 3 == 1 ? 0x20 : b % 3 == 2 ? 0x10 : 0) | (b > 2), e * C); }
                fprintf(stderr, "level %d speed %d: finished in %.1f s\n", lev, sp, t * C / 60.); return 0;
            }
        }
        static St *ord[W * 6]; for (int i = 0; i < m; ++i) ord[i] = &next[i];
        qsort(ord, m, sizeof *ord, cmp);
        n = 0; static unsigned char seen[1 << 20]; memset(seen, 0, sizeof seen); static unsigned char room[1 << 16]; memset(room, 0, sizeof room);
        for (int i = 0; i < m && n < W; ++i) {       /* keep different situations, best first */
            const RcGame *p = &ord[i]->g; unsigned h = (unsigned)(int)floor(p->p.x / 12) * 7919u ^ (unsigned)(int)floor(p->p.y / 14) * 104729u ^ (unsigned)(int)floor(p->p.z / 20) * 1299709u ^ (unsigned)p->rot * 15485863u ^ (unsigned)(p->v.y > 0) * 32452843u ^ (unsigned)(int)floor(p->v.x / 100) * 49979687u;
            h = (h ^ h >> 13) & 0xFFFFF; if (seen[h]) continue;
            unsigned b = ((unsigned)p->rot * 31 + (unsigned)(int)floor(p->p.x / 42 + 50)) * 977 + (unsigned)(int)floor(p->p.z / 85 + 100); b &= 0xFFFF;
            if (room[b] >= 10) continue;             /* not too many in one place, so slower routes survive */
            ++room[b]; seen[h] = 1;
            cur[n] = *ord[i]; int e = ((cur[n].node % 8) + 8) % 8, pn = (cur[n].node - e) / 8; node[nodes].parent = pn; node[nodes].act = e; cur[n++].node = nodes++;
        }
    }
    fprintf(stderr, "level %d speed %d: NO ROUTE FOUND, stuck at row %d of %d (t=%.1f s)\n", lev, sp, (int)(far / RC_TILE), g.segs, when * C / 60.); return 1;
}
