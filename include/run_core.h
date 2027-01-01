#ifndef RUN_CORE_H
#define RUN_CORE_H
/* Direct translation of the game classes in Run.swf (Player_03, 2008).
   Obfuscated Flash names are given in comments so the code can be audited
   against the bytecode; tests/ runs both side by side. */
#include <stdint.h>

#define RC_TILE 85.0
#define RC_HALF 255.0            /* _-6H = tile * 3 */
#define RC_ROT_TIME 0.4          /* _-22 */
#define RC_MAX_SEGS 202
#define RC_PLAYER_Y 50.0         /* _-1o.initial */
#define RC_PLAYER_Z 280.0

typedef struct { double x, y, z; } RcVec;

typedef struct {
    uint8_t cell[RC_MAX_SEGS][6][6];  /* [segment][row][column]; only the 4 walls are used */
    int segs;                         /* playable rows + 2 end caps */
    uint32_t color;
    int deaths;
    /* player (_-1o) */
    RcVec p, v;
    double max_fwd, max_side, side_stop, jump, gravity;
    /* level state (_-68) */
    int rot, rot_to, rot_raw;         /* _-36, _-A, _-0v */
    double rot_t;                     /* _-4z */
    double angle;                     /* sprite rotation, degrees */
    double star_angle;
    int pending;                      /* _-0X */
    RcVec normal;                     /* _-4T */
    double ground_t;                  /* _-6F */
    double jump_t;                    /* var */
    int jump_held;                    /* _-1v */
    double to_x, to_y;                /* _-8M */
    double from_x, from_y;            /* _-4E */
    RcVec cam;
    int placed;                       /* player has been put into a level before */
} RcGame;

typedef struct { float x[4], y[4]; uint32_t rgb; float alpha; int front; } RcQuad;
typedef void (*RcEmit)(void *ctx, const RcQuad *q);

/* player animation state (_-O, and _-19 for the last character) */
enum { RA_RUN, RA_JUMP, RA_RUN_SIDE, RA_JUMP_SIDE, RA_RUN_OTHER, RA_JUMP_OTHER, RA_CLIPS };
typedef struct {
    int frames[RA_CLIPS];             /* 0 = clip not present */
    int skater;                       /* uses the _-19 rules */
    double t, prev_t, delay;
    int dir, jumping;
    int clip, flip, frame;            /* output: frame is 1-based */
    int cur[RA_CLIPS];
} RcAnim;

void rc_init(RcGame *g);
void rc_set_character(RcGame *g, int skater);
void rc_load_words(RcGame *g, const uint16_t *words, int count, uint32_t rgb);
void rc_load_infinite(RcGame *g, double difficulty);
void rc_rebuild(RcGame *g);
void rc_reset(RcGame *g, int new_level);
void rc_step(RcGame *g, double dt, int left, int right, int jump);
int  rc_complete(const RcGame *g);
int  rc_cell(const RcGame *g, int x, int y, int z);
void rc_draw(RcGame *g, int in_game, RcEmit emit, void *ctx);
uint32_t rc_min_brightness(uint32_t rgb);
uint32_t rc_hsl(int h, double s, double l);
uint8_t *rc_flat(RcGame *g, int c, int row);   /* editor addressing, 16 tiles around */

void rc_anim_init(RcAnim *a, const int frames[RA_CLIPS], int skater);
void rc_anim_step(RcAnim *a, double dt, int airborne, double vx, double vy, double vz);

extern double (*rc_random)(void);
extern double rc_view;
#endif
