// Smoother than the game's 30: it still works everything out 30 times a second (one "step"), and we draw a picture halfway between two steps as well.
// Level 0: every step gets both pictures (60 a second). Level 1: every second step (45). Level 2: the game as it was (30).
typedef long long s64_;
extern void game_step(void *), game_show(void *); extern s64_ game_time(void);
#define GAME ((void *)0x08BF4888)
#define SLOTS ((char *)0x08C0DF38)                      // everything that moves: him, passers-by, vehicles; one entry every 0xC0 bytes
#define WAITED (*(volatile int *)0x08B58FB0)            // screen refreshes since the last picture; the game waits for 2
#define GOOD(p) ((u32)(p) >= 0x08D00000 && (u32)(p) < 0x0C000000 && !((u32)(p) & 3))
typedef struct { void *who; int at[3]; short turn[10]; char *body[2]; int bat[2][3]; short bturn[2][10]; float shade[2]; } Spot;
// What is painted of a vehicle hangs on a place of its own (its body, and a motorcycle's lamps), which the game works out anew only when told to.
#define ROLLS(p) (*(u32 *)((p) + 4) == 0x08B6F278 || *(u32 *)((p) + 4) == 0x08B70AA0 || *(u32 *)((p) + 4) == 0x08B6D4E8)
static char *body_of(char *p, int j) { char *l; if (!ROLLS(p)) return 0; l = *(char **)(p + (j ? 0x300 : 0x1C0) + 44); return GOOD(l) && GOOD(*(char **)(p + (j ? 0x300 : 0x1C0) + 48)) ? l : 0; }
// Only a PSP-2000/3000 draws in between, so these live in its extra memory, between big.c and the shared parts of the city.
#define was ((Spot *)0x0A41C000)
#define is  (was + 48)
#define mid (was + 96)
_Static_assert(sizeof(Spot) * 144 <= 0x8000, "room");
volatile struct { int on, slow, rest, shown, steps, worst, late, rests, level, hold, debt; } fps __attribute__((section(".data"))) = { 1, 0, 0, 0, 0, 0, 0, 0, 0, 60, 0 };
static void note_all(Spot *s) { int i, j, k; for (i = 0; i < 48; i++) { char *p = *(char *volatile *)(SLOTS + 0xC0 * i); s[i].who = 0; if (!GOOD(p)) continue; s[i].who = p; for (k = 0; k < 3; k++) s[i].at[k] = S32(p, 48 + 4*k); for (k = 0; k < 9; k++) s[i].turn[k] = S16(p, 28 + 2*k);
    if (ROLLS(p)) for (k = 0; k < 2; k++) s[i].shade[k] = *(float *)(p + 0x1C0 + 140 + 16*k);
    for (j = 0; j < 2; j++) if ((s[i].body[j] = body_of(p, j)) != 0) { for (k = 0; k < 3; k++) s[i].bat[j][k] = S32(s[i].body[j], 20 + 4*k); for (k = 0; k < 9; k++) s[i].bturn[j][k] = S16(s[i].body[j], 2*k); } } }
static void place(const Spot *s, const Spot *only) {     // only: leave alone what the game has changed meanwhile
    int i, j, k; for (i = 0; i < 48; i++) { char *p = s[i].who; if (!p || *(char *volatile *)(SLOTS + 0xC0 * i) != p) continue;
        if (s[i].body[0] && ROLLS(p)) for (k = 0; k < 2; k++) *(float *)(p + 0x1C0 + 140 + 16*k) = s[i].shade[k];
        for (j = 0; j < 2; j++) if (s[i].body[j] && body_of(p, j) == s[i].body[j]) { char *l = s[i].body[j]; for (k = 0; k < 3; k++) S32(l, 20 + 4*k) = s[i].bat[j][k]; for (k = 0; k < 9; k++) S16(l, 2*k) = s[i].bturn[j][k]; p[(j ? 0x300 : 0x1C0) + 36] = 1; }
        if (only && (S32(p,48) != only[i].at[0] || S32(p,52) != only[i].at[1] || S32(p,56) != only[i].at[2])) continue;
        for (k = 0; k < 3; k++) S32(p, 48 + 4*k) = s[i].at[k]; for (k = 0; k < 9; k++) S16(p, 28 + 2*k) = s[i].turn[k]; }
}
static int halfway(void) {
    int i, j, k, n = 0; for (i = 0; i < 48; i++) { int far = 0; mid[i] = is[i]; if (!is[i].who || is[i].who != was[i].who) { mid[i].who = 0; continue; }
        for (k = 0; k < 3; k++) { int d = is[i].at[k] - was[i].at[k]; if (d > 20480 || d < -20480) far = 1; }        // 5 m in one step: put somewhere else, not moved
        for (k = 0; k < 9; k++) { int d = is[i].turn[k] - was[i].turn[k]; if (d > 3000 || d < -3000) far = 1; }
        if (far) { mid[i].who = 0; continue; }
        for (k = 0; k < 3; k++) mid[i].at[k] = was[i].at[k] + (is[i].at[k] - was[i].at[k]) / 2; for (k = 0; k < 9; k++) mid[i].turn[k] = (is[i].turn[k] + was[i].turn[k]) / 2; n++;
        for (k = 0; k < 2; k++) mid[i].shade[k] = is[i].body[0] == was[i].body[0] ? (is[i].shade[k] + was[i].shade[k]) * 0.5f : is[i].shade[k];
        for (j = 0; j < 2; j++) { if (is[i].body[j] != was[i].body[j]) { mid[i].body[j] = 0; continue; }
            for (k = 0; k < 3; k++) mid[i].bat[j][k] = was[i].bat[j][k] + (is[i].bat[j][k] - was[i].bat[j][k]) / 2; for (k = 0; k < 9; k++) mid[i].bturn[j][k] = (is[i].bturn[j][k] + was[i].bturn[j][k]) / 2; } }
    return n;
}
// What was drawn in the first picture carries a mark, so that it is not drawn twice in one. The step takes the marks off; the second picture needs them off again.
#define DRAWN ((char *)0x08C09CC0)
static void unmark(void) {
    char *end = DRAWN + 7016, *b, *o, *last; int k, g = 0;
    if (!DRAWN[7045]) return;
    for (b = *(char **)end; b != end && GOOD(b) && g++ < 64; b = *(char **)b) if (b[8]) for (k = 12; k < 116; k += 8) { int m = 0;
        last = b + k - 16; for (o = *(char **)(b + k); o != last && GOOD(o) && m++ < 2000; o = *(char **)(o + 16)) S32(o, 72) &= ~4; }
}
// Everybody is moved on at the end of the last picture of a step. A step with one picture shows the halfway point, so that the times between the places shown stay right.
// The game has two screens and starts drawing a picture only when the screen refreshes, because the next one to draw on is still being shown until then. A picture
// that takes the graphics chip 20 ms then costs two refreshes, 33 ms. With a third screen the chip can go on at once with the next picture.
// The third one lies where the game keeps a copy of the screen now and then (pause menu and such); as long as it does, we stay off it.
extern void wait_refresh(void), wait_us(int), game_drawn(int, void *), power_fast(int, int, int), game_copy(int), game_copied_a(void *, void *, void *, void *), game_copied_b(void *, void *, void *, void *); extern int send_list(void *, void *, int, void *);
#define GEVAR(o) (*(volatile int *)(0x08B60000 - (o)))
#define BUSY (*(volatile unsigned char *)0x08B58F94)    // the graphics chip is drawing, or done but not shown yet
#define PENDING GEVAR(28776)                            // list waiting for it, or -1
#define FLIP GEVAR(28760)                               // done, will be shown at the next refresh
#define LIST_NOW GEVAR(28748)
#define SCREEN(i) GEVAR(28732 - 4 * (i))
static volatile int third __attribute__((section(".data"))) = 1, playing __attribute__((section(".data"))) = 0, copied __attribute__((section(".data"))) = 0, prompt[2] __attribute__((section(".data"))) = { 0 }, last_two[2] __attribute__((section(".data"))) = { 1, 1 }, threes __attribute__((section(".data"))) = 0;
static volatile struct { int step, show, ge, lists, idle; u32 from; } cost __attribute__((section(".data"))) = { 0 };
#ifdef SHOWFPS
#include "probe.h"
#endif
void idle(void) {                                       // the game waits for the chip or for the screen
    u32 t = (u32)game_time(); if (playing && third && (PENDING != -1 || WAITED >= 2)) wait_us(300); else wait_refresh();
    cost.idle += (u32)game_time() - t;
}
void idle_us(int us) { u32 t = (u32)game_time(); wait_us(us); cost.idle += (u32)game_time() - t; }
void pick(void) {                                       // which screen the picture that is begun now goes to
    int i = LIST_NOW & 1, a = last_two[0], b = last_two[1], s;
    if (copied > 0) copied--;
    if (GEVAR(28716) != 0x110000 || GEVAR(28712) != 0x154000) return;            // not the usual layout
    if (playing && third && !copied) { for (s = 0; s == a || s == b; s++); prompt[i] = a != b; threes++; } else { s = a == 0; prompt[i] = 0; }
    SCREEN(i) = s == 2 ? 0x154000 : s * 0x88000; last_two[1] = a; last_two[0] = s;
}
// Whoever draws holds a lock until the chip is done with it, so processor and chip took turns. While playing only we draw, and there are two lists: let go of
// it once the list is written, and the next one can be made while the chip works on this one.
extern void cache_out(void), game_unlock(void); static volatile int ahead __attribute__((section(".data"))) = 1, unlocked[2] __attribute__((section(".data"))) = { 0 };
void list_done(void) { cache_out(); if (playing && third && ahead) { unlocked[LIST_NOW & 1] = 1; game_unlock(); } }
void unlock(void) { int i = GEVAR(28788) & 1; if (unlocked[i]) unlocked[i] = 0; else game_unlock(); }      // at the end of a list
void copy_screen(int a) { copied = 12; game_copy(a); }
void copied_a(void *a, void *b, void *c, void *d) { copied = 12; game_copied_a(a, b, c, d); }
void copied_b(void *a, void *b, void *c, void *d) { copied = 12; game_copied_b(a, b, c, d); }
int sent(void *l, void *stall, int cb, void *arg) {
    cost.from = (u32)game_time();
#ifdef SHOWFPS
    ge_from = cost.from; ge_at = 0;
#endif
    return send_list(l, stall, cb, arg);
}
void drawn(int id, void *arg) {
    int waiting = FLIP, next;
#ifdef SHOWFPS
    if (phase >= 0) { ge_note(0); times.ge_total[phase] += (u32)game_time() - cost.from; }
#endif
    cost.ge += (u32)game_time() - cost.from; cost.lists++; game_drawn(id, arg);
    next = PENDING; if (id >= 2 || waiting || !BUSY || !playing) return;          // two done within one refresh: the older one is still on the screen
    if (next == -1) { if (prompt[0] && prompt[1]) BUSY = 0; }
    else if (prompt[next & 1]) { PENDING = -1; sent((void *)GEVAR(28740 - 4 * (next & 1)), 0, GEVAR(28704), (void *)0x08B42820); }
}
static void timed(void) {
    u32 t = (u32)game_time(); int i = cost.idle; game_show(GAME); i = (int)((u32)game_time() - t) - (cost.idle - i); cost.show += i;
#ifdef SHOWFPS
    if (phase >= 0) { times.pictures[phase]++; times.cpu_total[phase] += i; }
#endif
}
#ifdef SHOWFPS
static void timed_step(void) { u32 t = (u32)game_time(); int i = cost.idle; (game_step)(GAME); i = (int)((u32)game_time() - t) - (cost.idle - i); cost.step += i; if (!phase) { times.steps++; times.step += i; } }
#define game_step(g) timed_step()
#define picture() { gauge.due = 1; timed(); }
#else
#define picture() timed()
#endif
static void loop(int n) {
    static int odd __attribute__((section(".data"))) = 0, good __attribute__((section(".data"))) = 0;
    static s64_ from __attribute__((section(".data"))) = 0; s64_ t = game_time(); int took, one; playing = 1;
    if (big_state != 2) { half = 0; raw.cam = 0; game_step(GAME); picture(); fps.steps++; fps.shown++; return; }
    if (!fps.on || fps.level > 1) {
        half = 0; raw.cam = 0; game_step(GAME); note_all(was); picture(); fps.steps++; fps.shown++; fps.debt = 0;
        if (fps.on && --fps.rest <= 0) { fps.level = 1; fps.rest = fps.hold; fps.slow = 18; good = 0; }
        return;
    }
    odd ^= 1; one = fps.level && odd && from; if (!fps.level) from = 0;
    half = 3; game_step(GAME); note_all(is); halfway();
    if (one) { half = 4; place(mid, 0); again(); picture(); fps.shown++; }      // move_on() puts everybody back
    else {
        half = 1; place(mid, 0); again(); picture(); place(is, mid); WAITED += 1;
        unmark(); half = 2; again(); picture(); WAITED += 1; fps.shown += 2;
    }
    half = 0; memcpy(was, is, 48 * sizeof(Spot)); fps.steps++;
    took = (int)(game_time() - t); if (took > fps.worst) fps.worst = took;
    // Level 1: two steps with three pictures should take four refreshes. What a pair takes longer is made up for by waiting one less afterwards.
    if (!fps.level) fps.debt = 0;
    else if (!one) from = t;
    else { fps.debt += (int)(t - from) + took - 66733; if (fps.debt < 0) fps.debt = 0; if (fps.debt > 33000) fps.debt = 33000; if (fps.debt > 8000) WAITED += 1; }
    // A street being read in costs a picture now and then, that is no reason to change. Only when it is late time after time (this PSP cannot keep up here)
    // go down one level, so that the game itself never runs slow; try the better one again after a while, less often if that fails.
    if (fps.level ? one && fps.debt > 12000 : took > 36500) {
        fps.late++; fps.slow += fps.level ? 6 : 3;
        if (fps.slow >= 36) { fps.level++; fps.slow = 0; fps.rests++; if (good < 90 && fps.hold < 480) fps.hold *= 2; fps.rest = fps.hold; good = 0; fps.debt = 0; }
        return;
    }
    if (fps.slow > 0) fps.slow--;
    if (++good > 300) fps.hold = 60;
    if (fps.level && --fps.rest <= 0) { fps.level = 0; fps.slow = 18; good = 0; }
}
