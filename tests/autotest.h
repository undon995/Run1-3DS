/* Scripted play-through for the emulator. Only compiled with -DAUTOTEST (see tools/docker_build.sh),
   never part of the release build. Reads script.txt, one command per line:
     k HEX n     hold these keys for n frames      t X Y n   touch for n frames
     b n         let a look-ahead bot play until the level is complete, at most n frames
     w           skip to just before the end of the level
     s name      save both screens as name.bin     l text    write the game state to log.txt
   A frame always counts as 1/60 s, so a script always gives the same result. */
static struct { char cmd, arg[64]; int n, x, y; u32 keys; } at_line[400];
static int at_count, at_pos, at_left = -1, at_shot, at_quads, at_done;
static u32 at_prev, at_bot;
static u64 at_cpu_max, at_cpu_sum; static int at_frames;
static FILE *at_log;

static void at_open(void) {
    FILE *f = fopen(DIR_ "/script.txt", "r"); char b[128];
    at_log = fopen(DIR_ "/log.txt", "w");
    while (f && at_count < 400 && fgets(b, sizeof b, f)) {
        b[strcspn(b, "\r\n")] = 0; at_line[at_count].cmd = b[0]; at_line[at_count].n = 1;
        if (b[0] == 'k') sscanf(b + 1, "%lx %d", &at_line[at_count].keys, &at_line[at_count].n);
        else if (b[0] == 't') { sscanf(b + 1, "%d %d %d", &at_line[at_count].x, &at_line[at_count].y, &at_line[at_count].n); at_line[at_count].keys = KEY_TOUCH; }
        else if (b[0] == 'b') sscanf(b + 1, "%d", &at_line[at_count].n);
        else if (b[0] == 's' || b[0] == 'l') snprintf(at_line[at_count].arg, 64, "%s", b + 2);
        else if (b[0] != 'w') continue;
        ++at_count;
    }
    if (f) fclose(f);
}
static double at_try(RcGame *g, int a, int n, double dt) {
    for (int i = 0; i < n; ++i) { rc_step(g, dt, a % 3 == 1, a % 3 == 2, a > 2); if (g->deaths || (g->p.y > 185 && g->rot_t >= RC_ROT_TIME)) return -1e6 + g->p.z; }
    return g->p.z;
}
static u32 at_choose(void) {
    static RcGame g1, g2, g3; double best = -1e9, dt = timescale * (save.speed == 2 ? 2 : save.speed ? 1.5 : 1) / 60; int pick = 0;
    for (int a = 0; a < 6; ++a) {
        g1 = game; g1.deaths = 0; double v = at_try(&g1, a, 8, dt);
        if (v > -1e5) { double top = -1e9; for (int b = 0; b < 6; ++b) {
            g2 = g1; double w = at_try(&g2, b, 24, dt); if (w < -1e5) { if (w > top) top = w; continue; }
            for (int c = 0; c < 6; ++c) { g3 = g2; w = at_try(&g3, c, 34, dt); if (w > top) top = w; }
        } v = top; }
        if (v > best + 2) { best = v; pick = a; }
    }
    return (pick % 3 == 1 ? KEY_DLEFT : pick % 3 == 2 ? KEY_DRIGHT : 0) | (pick > 2 ? KEY_A : 0);
}
static C3D_RenderTarget *at_target[2];
static void at_dump(const char *name) {
    char p[160]; snprintf(p, sizeof p, DIR_ "/%s.bin", name); FILE *f = fopen(p, "wb"); if (!f) return;
    for (int i = 0; i < 2; ++i) {       /* 1024 bytes per column: Azahar only reads back whole 4 KB pages correctly */
        int w = i ? 320 : 400, n = w * 240 * 3; u8 *mid = linearMemAlign(n, 4096), *out = linearMemAlign(w * 1024, 4096); u32 dim = GX_BUFFER_DIM(480, w * 2);
        C3D_SyncDisplayTransfer((u32 *)at_target[i]->frameBuf.colorBuf, dim, (u32 *)mid, dim, AA_FLAGS);
        C3D_SyncTextureCopy((u32 *)mid, GX_BUFFER_DIM(720 / 16, 0), (u32 *)out, GX_BUFFER_DIM(720 / 16, 304 / 16), n, BIT(3));
        GSPGPU_InvalidateDataCache(out, w * 1024); fwrite(out, 1024, w, f); linearFree(mid); linearFree(out);
    }    fclose(f);
}
/* returns false while the picture is frozen for a screenshot */
static bool at_input(void) {
    u32 keys = 0;
    if (at_shot) { if (--at_shot == 0) { at_dump(at_line[at_pos].arg); ++at_pos; } return false; }
    while (at_pos < at_count) {
        int c = at_line[at_pos].cmd;
        if (c == 'w') { game.p = (RcVec){42.5, 154, game.segs * 85 - 60}; game.v = (RcVec){0, 0, 400}; starter = 51; ++at_pos; continue; }
        if (c == 's') { at_shot = 4; return false; }
        if (c == 'l') {
            fprintf(at_log, "%-26s screen=%d level=%d diff=%.0f z=%.0f/%d deaths=%d rot=%d complete=%d done=%d unl=%d pause=%d best=%ld/%ld inf=%.0f/%.0f costume=%ld speed=%ld quads=%d sound=%d cpu_avg=%.2fms cpu_max=%.2fms\n",
                at_line[at_pos].arg, screen, level, difficulty, game.p.z, game.segs * 85, game.deaths, game.rot, complete, mode_done, unlocked, paused, (long)save.max_level, (long)save.max_level_int,
                save.max_diff, save.max_diff_int, (long)save.costume, (long)save.speed, at_quads, audio_state(), at_frames ? at_cpu_sum / CPU_TICKS_PER_MSEC / at_frames : 0., at_cpu_max / CPU_TICKS_PER_MSEC);
            fflush(at_log); at_quads = 0; at_cpu_max = at_cpu_sum = 0; at_frames = 0; ++at_pos; continue;
        }
        if (at_left < 0) at_left = at_line[at_pos].n;
        if (at_left == 0 || (c == 'b' && complete)) { at_left = -1; ++at_pos; continue; }
        if (c == 'b') { if (at_left % 8 == 0) at_bot = at_choose(); keys = at_bot; }
        else { keys = at_line[at_pos].keys; touch.px = at_line[at_pos].x; touch.py = at_line[at_pos].y; }
        --at_left; break;
    }
    if (at_pos >= at_count && !at_done) { at_done = 1; fprintf(at_log, "END\n"); fclose(at_log); }
    held = keys; down = keys & ~at_prev; at_prev = keys; tapped = down & KEY_TOUCH;
    return true;
}
