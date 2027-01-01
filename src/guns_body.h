// Weapons as real shapes. Which one: the game keeps the player's weapon number at +0x134; for other people the way they hold it has to do.
#include "guns.h"
extern int io_open(const char *, int, int), io_read(int, void *, int), io_close(int), mem_alloc(int, const char *, int, int, void *), mem_free(int); extern void *mem_head(int); extern void cache_out(void);
extern long long io_seek(int, long long, int);
static volatile int big_state __attribute__((section(".data")));
volatile int guns_at[2] __attribute__((section(".data"))) = { 0, 0 };       // the full set, the light set for the PSP-1000: where in our EBOOT.BIN (filled in by patch.py)
volatile int guns_state __attribute__((section(".data"))) = 0;              // frames waited; then -1 loaded, or what went wrong
static const unsigned char *guns __attribute__((section(".data"))) = 0;
static int guns_lite __attribute__((section(".data"))) = 0;
__attribute__((noinline)) static void guns_load(void) {
    int id, f, n = -1, size; unsigned char *p;
    if (guns_state < 0 || ++guns_state < 40) return;
    guns_state = -2; guns_lite = !big_state; size = guns_lite ? GUNS1_SIZE : GUNS_SIZE; if (!guns_at[0] || (id = mem_alloc(2, "guns", 0, size, 0)) < 0) return;
    p = mem_head(id); f = io_open("disc0:/PSP_GAME/SYSDIR/EBOOT.BIN", 1, 0);
    if (f >= 0) { io_seek(f, guns_at[guns_lite], 0); n = io_read(f, p, size); io_close(f); }
    if (n != size) { mem_free(id); guns_state = -3; return; }
    cache_out(); guns = p; guns_state = -1;
}
// how each is held: like which of the first ones
static const unsigned char gun_like[] = { G_PISTOL, G_SHOTGUN, G_AK, G_RIFLE, G_SMG, G_MINIGUN, G_FLAMER, G_ROCKET, G_BATON, G_BAT, G_SWORD, G_SAW, G_PISTOL, G_PISTOL, G_SMG, G_SHOTGUN, G_SHOTGUN, G_RIFLE, G_PISTOL, G_BATON, G_BATON };
static struct { float at[3]; u32 when; } prong __attribute__((section(".data"))) = { { 0 } };       // the front of the tazer in his hand
static int twin __attribute__((section(".data"))) = 0; static float twin_m[12] __attribute__((section(".data"))) = { 0 };      // a gun in each hand: the left one's place
// his two choices: what he shoots with (0) and what he throws (1)
static const char *slot(const char *ped, int which) { const char *q = *(const char *const *)(ped + 244 + 4 * (((const unsigned char *)ped)[224 + which] & 15)); return VALID(q) && !((u32)q & 3) ? q : 0; }
static int slot_kind(const char *q) {
    u32 v = S32(q,12), f, c; if (v < 0x08B40000 || v > 0x08BC8000 || v & 3) return 0;
    f = S32((char *)v,60); if (f < 0x08804000 || f > 0x08B40000 || f & 3) return 0; c = S32((char *)f,4); return c >> 16 == 0x3402 ? c & 0xFFFF : 0;
}
static struct { int left, kind; u32 from; int now; } toss __attribute__((section(".data"))) = { 0, 0, 0, 0 };        // now: -1 nothing, 0 about to throw, 1.. throwing
static void tossing(void) {
    const char *ped = *(const char *volatile *)0x08C0D160, *q; int k, t; toss.now = -1; if (!VALID(ped) || !(q = slot(ped, 1))) return;
    k = slot_kind(q); if (k != 20 && k != 21) { toss.kind = 0; return; }
    if (toss.kind == k && S32(q,16) == toss.left - 1) toss.from = FRAME;
    toss.kind = k; toss.left = S32(q,16); t = FRAME - toss.from;
    if (t >= 0 && t < 10) toss.now = 1 + t; else if (S32(ped,0x130) == 1) toss.now = 0;
}
static struct { float x, y; u32 when; } armed[16] __attribute__((section(".data"))) = { { 0 } }; static int armed_n __attribute__((section(".data"))) = 0;      // hands with a gun in them
static int resting __attribute__((section(".data"))) = 0;      // lying on the ground: no shots
static int gun_of_player(void) {
    static const signed char of[20] = { -1, G_BATON, G_BAT, G_SWORD, G_SAW, G_PISTOL, G_TWIN, G_REVOLVER, G_SMG, G_MP5, G_PUMP, G_SHOTGUN, G_DOUBLE, G_AK, G_RIFLE, G_MINIGUN, G_FLAMER, G_ROCKET, G_SNIPER, G_TASER };
    const char *ped = *(const char *volatile *)0x08C0D160; u32 w; if (!VALID(ped)) return -1;
    w = S32(ped,0x134); if (w >= 20) { const char *q = slot(ped, 0); w = q ? slot_kind(q) : 0; } twin = w == 6; return w < 20 ? of[w] : -1;
}
static int gun_of_pose(const float *m) {
    float l; int i = now.id;
    if (i == 256) return G_BATON; if (i == 234 || i == 235 || i == 231) return G_PISTOL; if (i == 237) return G_AK; if (i == 238 || i == 223) return G_SHOTGUN; if (i == 239) return G_SMG; if (i == 241 || i == 242) return G_MINIGUN; if (i == 228) return G_FLAMER;
    l = (m[6]*m[6] + m[7]*m[7] + m[8]*m[8]) / (m[0]*m[0] + m[1]*m[1] + m[2]*m[2] + 1e-6f);
    return l < 0.12f ? G_PISTOL : l < 0.25f ? G_SMG : l < 0.42f ? G_SHOTGUN : G_AK;
}
static void gun_part_(const float *m, int g) {
    float o[12]; int i, n = gun_part[guns_lite][g].n; u32 *p;
    for (i = 0; i < 12; i++) o[i] = i < 9 ? m[i] * 2 : m[i];
    if (guns_lite) { const float *s = (const float *)(guns + gun_part[1][g].v) - 8; for (i = 0; i < 9; i++) o[i] = m[i] * s[i / 3]; for (i = 0; i < 3; i++) o[9+i] = m[9+i] + m[i] * s[3] + m[3+i] * s[4] + m[6+i] * s[5]; }
    UPLOAD((void *)0x08C11EC0, o);
    p = GE; *p++ = (guns_lite ? 0x120000A1 : 0x12000121) | (n & 0x8000 ? 0x1000 : 0x800); p = go(p, 0x02, (const u32 *)(guns + gun_part[guns_lite][g].i)); p = go(p, 0x01, (const u32 *)(guns + gun_part[guns_lite][g].v)); *p++ = 0x04040000 | (n & 0x7FFF); GE = p;
}
__attribute__((noinline)) static void draw_gun(float *m, int g) {
    float s = SQRT(m[0]*m[0] + m[1]*m[1] + m[2]*m[2]), l = SQRT(m[6]*m[6] + m[7]*m[7] + m[8]*m[8]), k; int i, id = now.id, f = (int)now.frame, shot; u32 *p;
    if (g < 0 || !guns || s < 1e-4f || l < 1e-4f) return;
    k = s / l; for (i = 6; i < 9; i++) m[i] *= k;       // the old stick was stretched to the length in the picture; these have their own
    BIND(guns, guns + GUNS_PAL); p = GE; *p++ = 0xC6000101; GE = p; gun_part_(m, g);
    if (resting) return;
    armed[armed_n & 15].x = m[9]; armed[armed_n & 15].y = m[10]; armed[armed_n++ & 15].when = FRAME;
    shot = id == 231 ? (FRAME + (m == twin_m) * 5) % 10 < 2 : g == G_TASER ? id == 234 : (gun_like[g] < G_MINIGUN || g == G_REVOLVER) && ((gun_like[g] == G_PISTOL || gun_like[g] == G_SHOTGUN) ? (id == 234 || id == 238 || id == 223) && f < 2 : (id == 237 || id == 239 || id == 242) && (FRAME >> 1 & 1));
    if (g == G_TASER && is_player()) { for (i = 0; i < 3; i++) prong.at[i] = m[9+i] - m[6+i] * 0.205f + m[3+i] * 0.03f; prong.when = FRAME; }
    if (!shot) return;
    k = gun_part[guns_lite][g].tip / 4096.0f;
    { float a[12]; for (i = 0; i < 9; i++) a[i] = m[i]; for (i = 0; i < 3; i++) a[9+i] = m[9+i] - m[6+i] * k + m[3+i] * (gun_part[guns_lite][g].up / 4096.0f);
      p = GE; *p++ = 0x17000000; *p++ = 0x55FFFFFF; GE = p; gun_part_(a, g == G_TASER ? G_SPARK : G_FLASH); p = GE; *p++ = 0x17000001; *p++ = 0x55A4A4A4; GE = p; }
}
