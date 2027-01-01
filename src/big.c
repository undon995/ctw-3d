// Only on a PSP with the extra memory (2000, 3000 and later). Loaded high up in it, so the PSP-1000 does without.
// The longer view: the game itself keeps 3 x 3 cells of 60 m. Here a thread of its own reads the blocks (120 m) around
// them, 7 x 7, and makes of each cell a ready list for the graphics chip, which costs the processor nothing to draw.
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8; typedef short s16; typedef long long s64;
#define S32(p,o) (*(volatile int *)((char *)(p) + (o)))
#define U16(p,o) (*(const u16 *)((const char *)(p) + (o)))
#define F32(p,o) (*(const float *)((const char *)(p) + (o)))
#define CITY   0x08C12000
#define REG    0x08C109E0                                // what the game has in memory, by number
#define INDEX  0x08C109E4                                // where in GAME.PAK a number is
#define MADE   ((u32 *)0x0A540000)                       // shared parts, unpacked
#define PACKED ((u32 *)0x0A424000)                       // shared parts as the game keeps them
#define KINDS  0x4800
#define RAW    ((u8 *)0x0A440000)
#define OUT    ((u8 *)0x0A4C0000)
#define ROOM_  0x80000
#define ARENA  0x0A560000
#define END    0x0B720000
#define ROUND  0x0B720000                                   // from here to the end: finer copies of the cars close by (two halves), and the table used to make them
#define HALF   0x00060000
#define EDGES  0x0B7E0000
#define RING   5
#define FINE   1                                          // blocks this near are kept whole, those further out only with their big things
#define NB     150
#define REACH  560
#define NEAR_SIZE 5.0f                                    // smaller things are left out beyond the game's own cells
#define FAR_FROM  105.0f
#define GOOD(p) ((u32)(p) >= 0x08800000 && (u32)(p) < 0x0C000000)
#define io_read  ((int (*)(int, void *, u32))0x08B35094)
#define io_open  ((int (*)(const char *, int, int))0x08B350E4)
#define io_seek  ((s64 (*)(int, s64, int))0x08B350EC)
#define cache_out ((void (*)(void))0x08B352EC)
#define wait_us  ((int (*)(u32))0x08B35194)
#define thread_new ((int (*)(const char *, void *, int, int, u32, void *))0x08B3523C)
#define thread_go ((int (*)(int, int, void *))0x08B351E4)

typedef struct { u32 *list[2]; int n[2]; } Kind;                       // a shape: its two ready lists
typedef struct { float x, y, z, r; const Kind *k; u32 w[12]; } Piece;  // one thing: where, how big, which shape, its place for the chip
typedef struct { volatile int state; int bx, by, left, lack, coarse, stuck; u32 at, size; Piece *p[4]; int n[4]; } Block;       // state 0 free, 1 ready, 2 on its way out; pieces per cell
// for the hook, at a fixed place: keep the order
volatile struct { int ready, reach, bx, by, pictures, corners, cells, blocks, used, shared, failed, errors, budget, busy, data_at, data_size, tested, game_sky, line, look; } far_ __attribute__((section(".text.info"))) = { 0 };
static Block B[NB]; static u32 low = END;

void *memcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; if (!(((u32)a | (u32)b) & 3)) for (; n >= 4; n -= 4, a += 4, b += 4) *(u32 *)a = *(const u32 *)b; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, u32 n) { u8 *a = d; while (n--) *a++ = c; return d; }

// ---- unpacking (RFC 1951)
static const u8 *in, *in_end; static u8 *to, *to_0, *to_end; static u32 bits; static int nbits;
static u16 fastl[1024], fastd[1024]; static u16 cntl[16], cntd[16], syml[288], symd[32];
static inline void need(int n) { while (nbits < n) { bits |= (u32)(in < in_end ? *in : 0) << nbits; in++; nbits += 8; } }
static inline u32 get(int n) { u32 v; if (!n) return 0; need(n); v = bits & ((1u << n) - 1); bits >>= n; nbits -= n; return v; }
static int table(const u8 *len, int n, u16 *cnt, u16 *sym, u16 *fast) {
    u16 off[16], code[16]; int i, k, left = 1; for (i = 0; i < 16; i++) cnt[i] = 0; for (i = 0; i < n; i++) cnt[len[i]]++;
    cnt[0] = 0; for (i = 1; i < 16; i++) { left = left * 2 - cnt[i]; if (left < 0) return -1; }
    off[1] = 0; code[1] = 0; for (i = 1; i < 15; i++) { off[i+1] = off[i] + cnt[i]; code[i+1] = (code[i] + cnt[i]) << 1; }
    for (i = 0; i < 1024; i++) fast[i] = 0;
    for (i = 0; i < n; i++) { int l = len[i]; u32 c, r = 0; if (!l) continue; sym[off[l]++] = i; c = code[l]++; if (l > 10) continue;
        for (k = 0; k < l; k++) r |= (c >> k & 1) << (l - 1 - k); for (; r < 1024; r += 1u << l) fast[r] = i << 4 | l; }
    return 0; }
static inline int symbol(const u16 *cnt, const u16 *sym, const u16 *fast) {
    int f, code = 0, first = 0, index = 0, l; need(15); f = fast[bits & 1023]; if (f) { l = f & 15; bits >>= l; nbits -= l; return f >> 4; }
    for (l = 1; l < 16; l++) { int c = cnt[l]; code |= bits & 1; bits >>= 1; nbits--; if (code - c < first) return sym[index + (code - first)]; index += c; first = (first + c) << 1; code <<= 1; }
    return -1; }
static int unpack(const u8 *src, u32 n, u8 *dst, u32 room) {
    static const u16 lb[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 }, db[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const u8 le[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 }, de[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 }, order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    static u8 len[320]; int last, type, i; in = src + 2; in_end = src + n; to = to_0 = dst; to_end = dst + room; bits = 0; nbits = 0;
    do { last = get(1); type = get(2);
        if (type == 0) { u32 k; nbits &= ~7; bits &= (1u << nbits) - 1; k = get(16); get(16); if (to + k > to_end) return -1; while (k--) *to++ = get(8); continue; }
        if (type == 3) return -2;
        if (type == 1) { for (i = 0; i < 144; i++) len[i] = 8; for (; i < 256; i++) len[i] = 9; for (; i < 280; i++) len[i] = 7; for (; i < 288; i++) len[i] = 8; table(len, 288, cntl, syml, fastl); for (i = 0; i < 30; i++) len[i] = 5; table(len, 30, cntd, symd, fastd); }
        else { int nl = get(5) + 257, nd = get(5) + 1, nc = get(4) + 4; if (nl > 286 || nd > 30) return -3;
            for (i = 0; i < 19; i++) len[i] = 0; for (i = 0; i < nc; i++) len[order[i]] = get(3); if (table(len, 19, cntl, syml, fastl)) return -4;
            for (i = 0; i < nl + nd;) { int s = symbol(cntl, syml, fastl), p = 0, r; if (s < 0) return -5; if (s < 16) { len[i++] = s; continue; }
                if (s == 16) { if (!i) return -6; p = len[i-1]; r = 3 + get(2); } else r = s == 17 ? 3 + get(3) : 11 + get(7); if (i + r > nl + nd) return -7; while (r--) len[i++] = p; }
            { static u8 d[32]; for (i = 0; i < nd; i++) d[i] = len[nl + i]; if (table(len, nl, cntl, syml, fastl) || table(d, nd, cntd, symd, fastd)) return -8; } }
        for (;;) { int s = symbol(cntl, syml, fastl); if (s < 0) return -9; if (s < 256) { if (to >= to_end) return -10; *to++ = s; continue; } if (s == 256) break;
            s -= 257; if (s > 28) return -11; { int l = lb[s] + get(le[s]), d, e = symbol(cntd, symd, fastd); if (e < 0 || e > 29) return -12; d = db[e] + get(de[e]); if (d > to - to_0 || to + l > to_end) return -13; { const u8 *q = to - d; while (l--) *to++ = *q++; } }
            if (in > in_end + 8) return -14; }
    } while (!last);
    return to - to_0; }

// ---- room: blocks from the bottom, shared parts from the top (those stay)
static u32 room(u32 n) {
    u32 at = ARENA; int i, moved; n = (n + 63) & ~63;
    do { moved = 0; for (i = 0; i < NB; i++) if (B[i].state && B[i].size && at < B[i].at + B[i].size && B[i].at < at + n) { at = (B[i].at + B[i].size + 63) & ~63; moved = 1; } } while (moved);
    return at + n <= low ? at : 0; }
static u32 tex_size(const u8 *t) { u32 s = 16, i; int w = t[4], h = t[5], four = t[0] == 4; for (i = 0; i <= t[2]; i++) { u32 row = (1u << w) >> four; if (row < 16) row = 16; s += row << h; if (w) w--; if (h) h--; } return s + (four ? 64 : 1024); }
static int is_tex(const u8 *t) { return (t[0] == 4 || t[0] == 5) && t[1] < 2 && t[2] < 8 && t[3] < 2 && t[4] < 10 && t[5] < 10; }
static int crowded;                                       // a shared part had no room because a block is in the way
static u32 shared(int id) {                              // a part the game keeps packed for the whole city
    const u32 *p; int n; u32 at; if (id >= KINDS || !PACKED[id]) return 0; if (MADE[id]) return MADE[id] == 1 ? 0 : MADE[id];
    p = (const u32 *)PACKED[id]; if (crowded) return 0; MADE[id] = 1; if (p[0] != 0x41533031 || p[2] > ROOM_ || p[1] > ROOM_) return 0;
    at = (low - p[2] - 16) & ~15; if (at < ARENA + 0xC00000) return 0;
    { int i; for (i = 0; i < NB; i++) if (B[i].state && B[i].size && B[i].at + B[i].size > at) { if (B[i].state == 1) { B[i].left = far_.pictures; B[i].state = 2; } crowded = 1; }      // never on top of a block: that one goes first and is made again lower down
      if (crowded) { MADE[id] = 0; return 0; } }
    n = unpack((const u8 *)(p + 3), p[1], (u8 *)at, p[2] + 15); if (n < 24) { far_.errors++; return 0; }
    low = at; far_.shared = END - low; return MADE[id] = at; }

// ---- a block: parts we need are copied once, then the lists
// simpler versions of every shape (tools/simple.c): strips of corner numbers, level 0 for the middle distance, 1 for far away
static const u32 *D; static const u16 *shape(int block, int id) { const u32 *st = D + 4, *u = st + 59*42 + 2, *of = u + D[2]; int a, b; if (block < 0) block = 59*42; a = st[block]; b = st[block+1] - 1;
    while (a <= b) { int c = (a + b) / 2, v = u[c] & 0xFFFF; if (v == id) return (const u16 *)((const u8 *)(of + D[1] + 1) + of[u[c] >> 16]); if (v < id) a = c + 1; else b = c - 1; } return 0; }
static const u16 *skip(const u16 *q) { int n = *q++, i, m = 0; for (i = 0; i < n; i++) m += q[i]; return q + n + m; }
static u32 kept[1024]; static u16 kept_id[1024]; static int kept_n;                       // of this block: number, place in OUT, place in the end
static const u8 *local(int id) { int i, n = S32(OUT, 16); const u32 *d = (const u32 *)(OUT + S32(OUT, 20)); if (n > 1024) n = 1024; for (i = 0; i < n; i++) if ((d[2*i] & 0xFFFF) == (u32)id) return OUT + S32(OUT, 20) + d[2*i+1]; return 0; }
static u32 corners_at(const u8 *m) { return 24 + 52 * U16(m,0) + 8 * U16(m,2) + 16 * U16(m,4) + 8 * U16(m,8) + 24 * U16(m,12) + 6 * U16(m,14) + 6 * U16(m,16) + 8 * U16(m,18); }
static u32 mesh_size(const u8 *m) { return corners_at(m) + 12 * U16(m,6); }
static u32 keep(int id, u32 *used, u32 base) {           // base 0: only count
    int i; const u8 *p; u32 s; for (i = 0; i < kept_n; i++) if (kept_id[i] == id) return base ? base + kept[i] : 1;
    p = local(id); if (!p || ((u32)p & 3) || kept_n >= 1024) return 0; s = is_tex(p) ? tex_size(p) : mesh_size(p); if (p + s > OUT + ROOM_) return 0;
    kept_id[kept_n] = id; kept[kept_n++] = *used; *used += (s + 15) & ~15; return 1; }
static u32 find(int id, u32 *used, u32 base) { u32 a = keep(id, used, base); return a ? a : shared(id); }
static float size_of(const u8 *m) { int i; float r = 0; for (i = 0; i < 6; i++) { float v = F32(m, 48 + 4*i); if (v < 0) v = -v; if (v > r) r = v; } return r; }
static float sine(int a);
static void box(const u8 *m, const s16 *p, float ox, float oy, float *o) {       // middle and half size of a thing where it stands
    float s = sine(p[2]), c = sine(p[2] + 16384), x = (F32(m,48) + F32(m,60)) / 2, y = (F32(m,52) + F32(m,64)) / 2, hx = (F32(m,60) - F32(m,48)) / 2, hy = (F32(m,64) - F32(m,52)) / 2; if (hx < 0) hx = -hx; if (hy < 0) hy = -hy;
    o[0] = ox + p[3] / 128.0f + c * x + s * y; o[1] = oy + p[4] / 128.0f - s * x + c * y; o[2] = p[5] / 128.0f + (F32(m,56) + F32(m,68)) / 2; if (s < 0) s = -s; if (c < 0) c = -c; o[3] = c * hx + s * hy; o[4] = s * hx + c * hy; }
static float sine(int a) { float x, s; a = (s16)a; if (a > 16384) a = 32768 - a; if (a < -16384) a = -32768 - a; x = a * (3.14159265f / 32768); s = x * x; return x * (1 - s * (0.16666667f - s * (0.00833333f - s * 0.00019841f))); }
static inline u32 bitsof(float f) { union { float f; u32 u; } v; v.f = f; return v.u >> 8; }
static u32 *g;
static void texture(u32 t) {                             // as the game does it (8A88AE0)
    const u8 *h = (const u8 *)t; int four = h[0] == 4, i, w = h[4], y = h[5], row = (1 << w) >> four; u32 a = t + 16; if (row < 16) row = 16;
    *g++ = 0x1E000001; *g++ = 0x21000000 | (h[7] & 1); *g++ = 0xC2000001 | h[2] << 16; *g++ = 0xC3000000 | h[0]; *g++ = 0xC7000000 | (h[1] & 1) | (h[3] & 1) << 8; *g++ = 0xC8000001;
    for (i = 0; i <= h[2]; i++) { *g++ = 0xA0000000 | i << 24 | (a & 0xFFFFFF); *g++ = 0xA8000000 | i << 24 | (a >> 24) << 16 | row << four; *g++ = 0xB8000000 | i << 24 | w | y << 8; a += row << y; w--; y--; row >>= 1; if (row < 16) row = 16; if (w < 0) w = 0; if (y < 0) y = 0; }
    *g++ = 0xB0000000 | (a & 0xFFFFFF); *g++ = 0xB1000000 | (a >> 24) << 16; *g++ = 0xC4000000 | (four ? 2 : 32); *g++ = 0xCB000000; }
static int list_of(u32 mesh, u32 *used, u32 base, const u16 *S, int level) {
    const u8 *m = (const u8 *)mesh; int i, n = 0, thin = U16(m,10) & 4;
    const u8 *t = m + 24 + 52 * U16(m,0), *q = t + 8 * U16(m,2); u32 v = mesh + corners_at(m); if (level) for (i = 0; i < U16(m,2); i++) S = skip(S);
    *g++ = 0x48000000 | bitsof(F32(m,32)); *g++ = 0x49000000 | bitsof(F32(m,36)); *g++ = 0x4A000000 | bitsof(-F32(m,40)); *g++ = 0x4B000000 | bitsof(-F32(m,44));
    for (i = 0; i < U16(m,2); i++, t += 8) { int f = t[2], c1 = U16(q,0), ns = *S, z, clear = thin && (f & 0x10); u32 x = find(U16(t,0), used, base);
        if ((!thin || clear || (f & 4)) && ns && (x || U16(t,0) == 0xFFFF)) {
            if (x) texture(x); else { *g++ = 0x1E000000; *g++ = 0x21000000; }
            if (clear) { *g++ = 0x21000001; *g++ = 0x58000000 | t[3]; *g++ = 0xE7000001; *g++ = 0x24000001; *g++ = 0xDD020000; *g++ = 0xDC010103; *g++ = 0xE8000000; *g++ = 0xE9000000; }
            *g++ = 0x17000000 | !(f & 2); *g++ = 0x18000001; if (f & 0x40) *g++ = 0x47000000 | bitsof(32766.0f); *g++ = 0x1D000000 | !(f & 0x20);
            { u32 I = (u32)(S + 1 + ns); *g++ = 0x12001121; *g++ = 0x10000000 | (v >> 8 & 0xF0000); *g++ = 0x01000000 | (v & 0xFFFFFF); *g++ = 0x10000000 | (I >> 8 & 0xF0000); *g++ = 0x02000000 | (I & 0xFFFFFF); for (z = 0; z < ns; z++) { *g++ = 0x04040000 | S[1+z]; n += S[1+z]; } }
            if (f & 0x40) *g++ = 0x47000000 | bitsof(32763.0f);
            if (thin) { *g++ = 0xE7000000; *g++ = 0x23000001; *g++ = 0x580000FF; } }
        v += 12 * c1; q += 16 * t[5]; S = skip(S); }
    return n; }
static void place(const u8 *m, const s16 *p, float ox, float oy, u32 *o) { float k = F32(m, 72) * 32768, s = sine(p[2]) * k, c = sine(p[2] + 16384) * k, w[12]; int i;
    w[0] = c; w[1] = -s; w[2] = 0; w[3] = s; w[4] = c; w[5] = 0; w[6] = 0; w[7] = 0; w[8] = k; w[9] = ox + p[3] / 128.0f; w[10] = oy + p[4] / 128.0f; w[11] = p[5] / 128.0f; for (i = 0; i < 12; i++) o[i] = 0x3B000000 | bitsof(w[i]); }
static u16 kind_id[512]; static int kinds; static float least = NEAR_SIZE;
static int build(Block *b, u32 bytes) {
    int k, i, pass; u32 used = 0, lists = 0, base = 0; const s16 *p[4]; int np[4], total = S32(OUT,16), own = b->by * 59 + b->bx; const u16 *S; if (bytes < 128 || S32(OUT,20) < 0 || S32(OUT,20) + 8 * total > (int)bytes) return -1;
    kept_n = kinds = crowded = 0; for (i = 0; i < 4; i++) b->n[i] = 0;
    for (k = 0; k < 4; k++) { u32 o = 60 + (k ? S32(OUT, 4*k - 4) : 0); if (o + 12 > bytes || (o & 1)) return -2; np[k] = U16(OUT + o, 0); p[k] = (const s16 *)(OUT + o + 12 + 16 * U16(OUT + o, 4)); if ((u8 *)(p[k] + 6 * np[k]) > OUT + bytes) return -3; }
    for (k = 0; k < 4; k++) for (i = 0; i < np[k]; i++) { int id = (u16)p[k][6*i+1], j; u32 m; const u8 *h; for (j = 0; j < kinds; j++) if (kind_id[j] == id) break; if (j < kinds) { lists += sizeof(Piece); continue; }
        h = local(id); if (h ? is_tex(h) || size_of(h) < least || !shape(own, id) : !shape(-1, id)) continue; m = find(id, &used, 0); if (!m) continue; if (m != 1) h = (const u8 *)m; if (is_tex(h) || size_of(h) < least || kinds >= 512) continue;
        S = shape(m == 1 ? own : -1, id); kind_id[kinds++] = id; lists += sizeof(Piece) + sizeof(Kind) + 40; for (j = 0; j < 2 * U16(h,2); j++) { lists += 4 * *S; S = skip(S); }
        for (j = 0; j < U16(h,2); j++) { int x = U16(h, 24 + 52 * U16(h,0) + 8*j); u32 t = find(x, &used, 0); const u8 *th = t == 1 ? local(x) : (const u8 *)t; lists += 2 * 4 * (34 + (t && is_tex(th) ? 3 * th[2] : 0)); } }
    lists += 64; b->size = 0; if (crowded) return -7; base = room(used + lists); if (!base) return -4;
    for (i = 0; i < kept_n; i++) { const u8 *h = local(kept_id[i]); memcpy((void *)(base + kept[i]), h, is_tex(h) ? tex_size(h) : mesh_size(h)); }
    { Kind *K = (Kind *)(base + used); Piece *d = (Piece *)(K + kinds); g = (u32 *)d; for (k = 0; k < 4; k++) for (i = 0; i < np[k]; i++) { int j; for (j = 0; j < kinds; j++) if (kind_id[j] == (u16)p[k][6*i+1]) { g = (u32 *)((Piece *)g + 1); break; } }
    for (i = 0; i < kinds; i++) { u32 m = find(kind_id[i], &used, base); S = shape(local(kind_id[i]) ? own : -1, kind_id[i]); for (pass = b->coarse; pass < 2; pass++) { K[i].list[pass] = g; K[i].n[pass] = list_of(m, &used, base, S, pass); *g++ = 0x0B000000; } if (b->coarse) { K[i].list[0] = K[i].list[1]; K[i].n[0] = K[i].n[1]; } }
    for (k = 0; k < 4; k++) { float ox = (b->bx * 2 + (k & 1)) * 60 - 3510.0f, oy = (b->by * 2 + (k >> 1)) * 60 - 2490.0f; b->p[k] = d;
        for (i = 0; i < np[k]; i++) { const s16 *q = p[k] + 6*i; const u8 *m; float o[5], z; int j; for (j = 0; j < kinds; j++) if (kind_id[j] == (u16)q[1]) break; if (j == kinds) continue; m = (const u8 *)find((u16)q[1], &used, base);
            box(m, q, ox, oy, o); z = (F32(m,68) - F32(m,56)) / 2; if (z < 0) z = -z; d->x = o[0]; d->y = o[1]; d->z = o[2]; d->r = o[3] > o[4] ? o[3] + o[4] * 0.42f : o[4] + o[3] * 0.42f; if (z > d->r) d->r = z + d->r * 0.42f; else d->r += z * 0.42f;
            d->k = &K[j]; place(m, q, ox, oy, d->w); d++; b->n[k]++; } } }
    b->at = base; b->size = (u32)g - base; return 0; }

static int region(int x, int y) { const u8 *t = *(const u8 *volatile *)(CITY + 452); if (x < 0 || y < 0 || x >= 59 || y >= 42 || !GOOD(t)) return 0xFFFF; return U16(t, 22 + 118 * y + 2 * x); }
#define TABLE ((u8 *)0x0A552000)                          // the start of the original store: its carries (+4) and sector numbers (+44). The game itself may be reading the one with bigger pictures
static int fetch(int file, int id) {
    const u16 *t = (const u16 *)(TABLE + 44); int k, sectors, n; u32 at; if (id < 0 || id + 1 >= S32(TABLE, 36)) return -1; at = t[id]; sectors = (u16)(t[id+1] - t[id]);
    for (k = 1; k < 9; k++) if ((u32)id >= *(u32 *)(TABLE + 4*k)) at += 65536;
    if (!sectors || sectors * 2048 > ROOM_) return -2; if (io_seek(file, (s64)(at * 2048 + *(u32 *)(TABLE + 40)), 0) < 0) return -3;
    if (io_read(file, RAW, sectors * 2048) < 16 || *(u32 *)RAW != 0x41533031) return -4;
    n = *(int *)(RAW + 8); if (n < 0 || n > ROOM_ || *(u32 *)(RAW + 4) > ROOM_) return -5; k = unpack(RAW + 12, *(u32 *)(RAW + 4), OUT, ROOM_); return k == n ? n : -6; }
static int away(int d) { return d < 0 ? -d : d; } static int far_off(int x, int y, int cx, int cy) { x = away(x - cx); y = away(y - cy); return x > y ? x : y; }
static Block *have(int x, int y) { int i; for (i = 0; i < NB; i++) if (B[i].state == 1 && B[i].bx == x && B[i].by == y) return &B[i]; return 0; }
static int worker(int n, void *arg) {
    int file = -1, full = 0, wipe = 0, lx = -1, ly = -1, wiped = 0, tight = 99999, tabled = 0; __asm__ volatile("ctc1 %0, $31" :: "r"(0x01000000));      // no traps for tiny numbers
    for (;;) { int i, x, y, best = 99999, dd, wx = 0, wy = 0, cx = far_.bx, cy = far_.by; Block *b = 0, *old; u32 used = 0; int count = 0;
        if (far_.ready != 1) { wait_us(50000); continue; }
        if (!D) { int f = io_open("disc0:/PSP_GAME/SYSDIR/EBOOT.BIN", 1, 0); u32 at = (low - far_.data_size - 64) & ~63; if (f >= 0 && io_seek(f, far_.data_at, 0) >= 0 && io_read(f, (void *)at, far_.data_size) == far_.data_size && *(u32 *)at == 0x52414631) { ((int (*)(int))0x08B350A4)(f); low = at; cache_out(); D = (const u32 *)at; } else { far_.failed = -100; far_.ready = -1; continue; } }
        if (file < 0 && (file = io_open("disc0:/PSP_GAME/USRDIR/WAD/GAME.PAK", 1, 0)) < 0) { far_.failed = file; wait_us(1000000); continue; }
        if (!tabled) { if (io_read(file, TABLE, 0x9800) != 0x9800 || *(u32 *)TABLE != 0x504B3032) { far_.failed = -101; far_.ready = -1; continue; } tabled = 1; }
        for (i = 0; i < NB; i++) { if (B[i].state == 1 && (away(B[i].bx - cx) > RING + (full <= 0) || away(B[i].by - cy) > RING + (full <= 0))) { B[i].left = far_.pictures; B[i].state = 2; } if (B[i].state == 2 && (u32)(far_.pictures - B[i].left) > 4) B[i].state = 0; if (B[i].state) used += B[i].size, count++; }
        far_.used = used; far_.blocks = count;
        // Out of room? Shared parts of places long left behind are what fills it, and those are never put away one by one. So once, all goes and what is needed here comes back.
        if (wipe) { if (count) { for (i = 0; i < NB; i++) if (B[i].state == 1) { B[i].left = far_.pictures; B[i].state = 2; } wait_us(20000); continue; } for (i = 0; i < KINDS; i++) MADE[i] = 0; low = (u32)D; far_.shared = END - low; wipe = 0; full = 0; }
        if (cx != lx || cy != ly) { lx = cx; ly = cy; if (tight < 99999) tight += tight / 5 + 2; for (i = 0; i < NB; i++) B[i].stuck = 0; for (i = 0; i < NB; i++) if (B[i].state == 1 && B[i].lack) { B[i].left = far_.pictures; B[i].state = 2; } }      // moved on: those that did not fit get another chance
        best = tight; for (y = cy - RING; y <= cy + RING; y++) for (x = cx - RING; x <= cx + RING; x++) { int d = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d >= best) continue; old = have(x, y); if (!old || (!old->stuck && !old->lack && (old->coarse ? far_off(x, y, cx, cy) <= FINE : far_off(x, y, cx, cy) > FINE + 1))) { best = d; wx = x; wy = y; } }
        if (best == tight) { far_.busy = 0; wait_us(40000); continue; }
        far_.busy = 1; full--; if (S32(CITY, 17496) != CITY + 17496) { wait_us(8000); continue; }                  // the game is reading: it goes first
        for (i = 0; i < NB; i++) if (!B[i].state) { b = &B[i]; break; } if (!b) { wait_us(20000); continue; }
        old = have(wx, wy); b->bx = wx; b->by = wy; b->size = b->lack = b->stuck = 0; b->coarse = far_off(wx, wy, cx, cy) > FINE; least = b->coarse ? 14.0f : NEAR_SIZE; for (i = 0; i < 4; i++) b->n[i] = 0;
        i = region(wx, wy); if (i != 0xFFFF) { i = fetch(file, i); if (i > 0) i = build(b, i); if (i < 0) { b->size = 0; if (i == -7) { wait_us(100000); continue; } far_.failed = i; far_.errors++; if (old) { old->stuck = 1; continue; } if (i == -4) {
            // full: what lies furthest goes first, one at a time, and nothing that far is tried again until the player has moved on
            if (b->coarse) { tight = best; continue; }
            for (dd = best, old = 0, i = 0; i < NB; i++) if (B[i].state == 1) { int q = (B[i].bx - cx) * (B[i].bx - cx) + (B[i].by - cy) * (B[i].by - cy); if (q > dd) { dd = q; old = &B[i]; } }
            if (old) { tight = dd; old->left = far_.pictures; old->state = 2; wait_us(120000); continue; }
            if (END - low > far_.data_size + 0x200000 && far_.pictures - wiped > 900) { wipe = 1; wiped = far_.pictures; continue; } b->lack = 1; } for (i = 0; i < 4; i++) b->n[i] = 0; } }
        cache_out(); __asm__ volatile("sync"); if (old) { old->left = far_.pictures; old->state = 2; } b->state = 1; }
    return 0; }

__attribute__((section(".text.entry"))) int entry(int what, char *cam, u32 *ge);
// ---- the sky, and the light over everything. The game has one flat colour up there, because its own camera never sees it
#define SKY_T 0x08C19298                                   // the game's weather: clock at 11012 (4096 = one hour), kinds of weather now and next at 11024
typedef struct { u32 c; float x, y, z; } Dot; typedef struct { float u, v; u32 c; float x, y, z; } Puff;
typedef struct { float hour; u8 low[3], high[3], tint[3]; } Hour;                    // colour at the skyline, colour overhead, tint of the picture (128 = as it is)
static const Hour day[] = { { 0,{36,44,74},{6,11,30},{114,126,158} }, { 4.8f,{42,50,78},{10,16,36},{116,127,154} }, { 6.2f,{150,136,130},{72,84,108},{134,131,130} }, { 8,{152,164,176},{84,114,152},{136,137,146} }, { 13,{150,168,184},{76,112,158},{138,140,154} },
    { 16.5f,{154,164,172},{82,110,146},{138,138,146} }, { 18.6f,{172,142,118},{80,88,112},{142,134,126} }, { 19.8f,{112,88,88},{44,48,70},{134,127,126} }, { 21,{48,50,80},{9,14,36},{116,126,156} }, { 24,{36,44,74},{6,11,30},{114,126,158} } };
static Dot dome[2][8][36] __attribute__((aligned(64))), sun_[2][3][16] __attribute__((aligned(64))), star[2][92] __attribute__((aligned(64))); static Puff puff[2][8][24] __attribute__((aligned(64))); static u8 cloud_[64*64 + 64] __attribute__((aligned(64))); static u32 cloud_pal[256 + 16] __attribute__((aligned(64))); static int cloudy;
#define RAW_(p) ((void *)((u32)(p) | 0x40000000))
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static u32 rgb(const float *c, float a) { int i, v; u32 o = (u32)(a < 0 ? 0 : a > 255 ? 255 : a) << 24; for (i = 0; i < 3; i++) { v = (int)c[i]; if (v < 0) v = 0; if (v > 255) v = 255; o |= v << 8*i; } return o; }
static u32 dice = 12345; static int roll(void) { dice = dice * 1103515245 + 12345; return dice >> 16 & 255; }
static void clouds(void) {                                // soft lumps: four sizes of smoothed noise that repeats at the edges
    static u8 n[4][256]; int i, x, y, o; if (cloudy) return; cloudy = 1; for (o = 0; o < 4; o++) for (i = 0; i < 256; i++) n[o][i] = roll();
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { int v = 0; for (o = 0; o < 4; o++) { int s = 16 >> o, m = 64 / s - 1, a = x / s, b = y / s, fx = x % s * 256 / s, fy = y % s * 256 / s, p, q; fx = fx * fx / 256 * (768 - 2 * fx) / 256; fy = fy * fy / 256 * (768 - 2 * fy) / 256;
            #define N_(X,Y) n[o][((Y) & m & 15) * 16 + ((X) & m & 15)]
            p = N_(a,b) * (256 - fx) + N_(a+1,b) * fx; q = N_(a,b+1) * (256 - fx) + N_(a+1,b+1) * fx; v += (p / 256 * (256 - fy) + q / 256 * fy) >> (9 + o); }
        cloud_[y*64 + x] = v > 255 ? 255 : v; }
    for (i = 0; i < 256; i++) { int a = (i - 112) * 3; if (a < 0) a = 0; if (a > 210) a = 210; { int w = 255 - (a > 120 ? (a - 120) / 3 : 0); cloud_pal[i] = (u32)a << 24 | w << 16 | w << 8 | w; } } cache_out(); }
static float sky_low[3], sky_high[3], sky_tint[3], sky_clear, sky_hour;
volatile int new_sky = 0;                                // 0: sky, haze and light as in version 1 (the game's own); 1: our sky with sun, clouds and stars
static void weather(void) {
    float h = S32(SKY_T, 11012) / 4096.0f, t, grey, lum; int i = 0, k; static float clear = 1; if (!(h >= 0 && h < 24)) h = 12; while (i < 8 && day[i+1].hour <= h) i++; t = (h - day[i].hour) / (day[i+1].hour - day[i].hour); sky_hour = h;
    k = far_.look ? far_.look - 1 : S32(SKY_T, 11024); t = t < 0 ? 0 : t > 1 ? 1 : t; clear += ((k == 0 || k == 1 ? 1.0f : k == 2 ? 0.4f : 0.0f) - clear) * 0.02f; sky_clear = clear;
    for (k = 0; k < 3; k++) { sky_low[k] = mix(day[i].low[k], day[i+1].low[k], t); sky_high[k] = mix(day[i].high[k], day[i+1].high[k], t); sky_tint[k] = mix(day[i].tint[k], day[i+1].tint[k], t); }
    lum = (sky_low[0] + 2 * sky_low[1] + sky_low[2]) * 0.245f; grey = (1 - clear) * 0.85f;       // bad weather: grey all over
    for (k = 0; k < 3; k++) { sky_low[k] = mix(sky_low[k], lum * (k == 2 ? 1.06f : 1), grey); sky_high[k] = mix(sky_high[k], lum * (k == 2 ? 0.92f : 0.86f), grey); sky_tint[k] = mix(sky_tint[k], sky_tint[k] + (lum > 90 ? 16 : 0), grey); }
    far_.line = new_sky ? rgb(sky_low, 0) | 0x1000000 : 0; }
static u32 *shape_(u32 *ge, int type, int prim, const void *v, int n) { u32 a = (u32)v & 0x0FFFFFFF; *ge++ = 0x12000000 | type; *ge++ = 0x10000000 | (a >> 8 & 0xF0000); *ge++ = 0x01000000 | (a & 0xFFFFFF); *ge++ = 0x04000000 | prim << 16 | n; return ge; }
static void bearing(float az, float el, float r, float *o) { float c = sine((int)(el * 10430.4f) + 16384) * r; o[0] = sine((int)(az * 10430.4f) + 16384) * c; o[1] = sine((int)(az * 10430.4f)) * c; o[2] = sine((int)(el * 10430.4f)) * r; }
static const struct { u8 reg; u32 may; } state_[] = { { 0xC2,0xFFFFFF }, { 0xC3,0xF }, { 0x55,0xFFFFFF }, { 0x58,0xFF }, { 0x48,0xFFFFFF }, { 0x49,0xFFFFFF }, { 0x4A,0xFFFFFF }, { 0x4B,0xFFFFFF }, { 0xA0,0xFFFFFF }, { 0xA8,0xFFFFFF }, { 0xB8,0xFFFF }, { 0x1F,1 }, { 0x1E,1 }, { 0x1D,1 }, { 0x1C,1 }, { 0x17,1 }, { 0x22,1 }, { 0x23,1 }, { 0x21,1 }, { 0x50,1 }, { 0xE7,1 }, { 0xC0,0x3FF }, { 0xC5,0x1FFF7F }, { 0xC6,0x107 }, { 0xC7,0x101 }, { 0xC8,0xFF0003 }, { 0xC9,0x10107 }, { 0xDF,0x7FF }, { 0xE0,0xFFFFFF }, { 0xE1,0xFFFFFF }, { 0xDE,7 } };
#define STATES ((int)(sizeof state_ / sizeof state_[0]))
static u32 was_[STATES];
static void remember(const u32 *ge) { int i, k, left = STATES; for (i = 0; i < STATES; i++) was_[i] = 0; for (i = 1; i < 4000 && left; i++) { u32 v = ge[-i], c = v >> 24; if ((c < 0x17 || c > 0x23) && c != 0x50 && c < 0xC0) continue; for (k = 0; k < STATES; k++) if (state_[k].reg == c) { if (!was_[k] && !((v & 0xFFFFFF) & ~state_[k].may)) { was_[k] = v; left--; } break; } } }
static u32 *put_back(u32 *ge) { int i; for (i = 0; i < STATES; i++) if (was_[i]) *ge++ = was_[i]; return ge; }
static u32 *sky(char *cam, u32 *ge) {
    static const float rise[] = { -1.5707f, -0.16f, -0.015f, 0.05f, 0.13f, 0.26f, 0.50f, 0.90f, 1.5707f }, up[] = { 0, 0, 0, 0.10f, 0.28f, 0.52f, 0.78f, 0.95f, 1 }; static int flip; int i, k, j; float s[3], a, el, o[3], c[3], night; u32 at[3];
    flip ^= 1; clouds(); remember(ge); a = (sky_hour - 6) / 13.2f; el = a > -0.1f && a < 1.1f ? sine((int)(a * 32768)) * 1.0f : -1; if (a < 0 || a > 1) el = -0.25f; a = a < 0 ? 0 : a > 1 ? 1 : a; bearing(0.35f + a * 2.5f, el, 1, s);
    night = sky_hour < 5 || sky_hour > 20.6f ? 1 : sky_hour < 6 ? 6 - sky_hour : sky_hour > 19.6f ? sky_hour - 19.6f : 0; night *= sky_clear;
    for (k = 0; k < 3; k++) at[k] = bitsof(S32(cam, 256 + 4*k) / 4096.0f);
    *ge++ = 0x3A000000; for (i = 0; i < 12; i++) *ge++ = 0x3B000000 | (i < 9 ? bitsof(i % 4 == 0) : at[i-9]);
    *ge++ = 0x17000000; *ge++ = 0x1E000000; *ge++ = 0x1F000000; *ge++ = 0x1D000000; *ge++ = 0x22000000; *ge++ = 0x23000000; *ge++ = 0xE7000001; *ge++ = 0x21000000; *ge++ = 0x50000001; *ge++ = 0x1C000001;
    for (j = 0; j < 8; j++) { Dot *d = RAW_(dome[flip][j]); for (i = 0; i <= 16; i++) for (k = 0; k < 2; k++, d++) { float g, w; int q; bearing(i * 0.392699f, rise[j+k], 60, o); g = (o[0]*s[0] + o[1]*s[1] + o[2]*s[2]) / 60; if (g < 0 || el < -0.2f) g = 0; g *= g; g *= g; w = 1 - up[j+k];
            for (q = 0; q < 3; q++) c[q] = mix(sky_low[q], sky_high[q], up[j+k]) + (j + k > 2 ? g * sky_clear * (q == 0 ? 44 : q == 1 ? 32 : 16) * (0.4f + w) : 0); if (j + k < 2) { c[0] = 12 + sky_low[0] * 0.28f; c[1] = 12 + sky_low[1] * 0.27f; c[2] = 12 + sky_low[2] * 0.25f; } d->c = rgb(c, 255); d->x = o[0]; d->y = o[1]; d->z = o[2]; }
        ge = shape_(ge, 0x19C, 4, dome[flip][j], 34); }
    *ge++ = 0x21000001; *ge++ = 0xDF0000AA; *ge++ = 0xE0FFFFFF; *ge++ = 0xE1FFFFFF;             // from here on: light added to the sky
    if (night > 0.02f) { Dot *d = RAW_(star[flip]); u32 keep = dice; dice = 77; for (i = 0; i < 90; i++, d++) { int b_ = roll(); float v = (40 + b_ * b_ / 420) * night; bearing(roll() * 0.02454f, 0.10f + roll() * 0.0053f, 58, o); c[0] = c[1] = v; c[2] = v * 1.1f; d->c = rgb(c, 255); d->x = o[0]; d->y = o[1]; d->z = o[2]; } dice = keep; ge = shape_(ge, 0x19C, 0, star[flip], 90); }
    if (el > -0.2f && sky_clear > 0.05f) { float r[3], u[3], l; r[0] = -s[1]; r[1] = s[0]; r[2] = 0; l = r[0]*r[0] + r[1]*r[1]; l = l > 0.0001f ? 1 / __builtin_sqrtf(l) : 1; r[0] *= l; r[1] *= l; u[0] = r[1]*s[2]; u[1] = -r[0]*s[2]; u[2] = r[0]*s[1] - r[1]*s[0]; if (u[2] < 0) for (k = 0; k < 3; k++) u[k] = -u[k];
        for (j = 0; j < 3; j++) { static const float size[] = { 17, 6.5f, 2.6f }, power[] = { 0.13f, 0.24f, 0.9f }; Dot *d = RAW_(sun_[flip][j]); for (i = 0; i < 14; i++, d++) { float x = 0, y = 0, p = sky_clear * power[j]; if (i) { x = sine((i - 1) * 5461 + 16384) * size[j]; y = sine((i - 1) * 5461) * size[j]; p = j == 2 ? p * 0.35f : 0; }
                c[0] = 255 * p; c[1] = 226 * p * (0.72f + 0.28f * s[2]); c[2] = 170 * p * (0.45f + 0.55f * s[2]); d->c = rgb(c, 255); d->x = s[0]*57 + r[0]*x + u[0]*y; d->y = s[1]*57 + r[1]*x + u[1]*y; d->z = s[2]*57 + r[2]*x + u[2]*y; } ge = shape_(ge, 0x19C, 5, sun_[flip][j], 14); } }
    { u32 a_ = (u32)cloud_, p = (u32)cloud_pal; float drift = (far_.pictures % 30720) / 7680.0f, e = 26 * (1 - (1 - sky_clear) * 0.25f);      // clouds: a sheet overhead that thins out toward the skyline
        *ge++ = 0xDF000032; *ge++ = 0x1E000001; *ge++ = 0xC2000000; *ge++ = 0xC3000005; *ge++ = 0xC6000101; *ge++ = 0xC7000000; *ge++ = 0xC9000100; *ge++ = 0xA0000000 | (a_ & 0xFFFFFF); *ge++ = 0xA8000000 | (a_ >> 24) << 16 | 64; *ge++ = 0xB8000606; *ge++ = 0xB0000000 | (p & 0xFFFFFF); *ge++ = 0xB1000000 | (p >> 24) << 16; *ge++ = 0xC500FF03; *ge++ = 0xC4000020; *ge++ = 0xCB000000; *ge++ = 0xC8000001; *ge++ = 0xC0000000; *ge++ = 0x48000000 | bitsof(1); *ge++ = 0x49000000 | bitsof(1); *ge++ = 0x4A000000; *ge++ = 0x4B000000;
        for (j = 0; j < 8; j++) { Puff *d = RAW_(puff[flip][j]); for (i = 0; i <= 8; i++) for (k = 0; k < 2; k++, d++) { float x = (i - 4) * e, y = (j + k - 4) * e, q = (x*x + y*y) / (16 * e * e), g = q > 1 ? 0 : (1 - q); int n; d->u = x * 0.012f + drift; d->v = y * 0.012f + drift * 0.5f; d->x = x; d->y = y; d->z = 13 + 9 * g;
                for (n = 0; n < 3; n++) c[n] = mix(sky_low[n], sky_high[n], 0.25f) * 0.55f + sky_tint[n] * (night > 0.5f ? 0.10f : 0.62f) * (0.5f + 0.5f * sky_clear); d->c = rgb(c, 235 * g * (1 - 0.7f * night)); } ge = shape_(ge, 0x19F, 4, puff[flip][j], 18); } }
    return put_back(ge); }
// Paint and windows of cars: the car once more on top of itself, wearing a small round picture of sky, skyline and street that the chip lays on by the way each spot faces.
static u32 shine_[2][32*32] __attribute__((aligned(64))); static int shiny; volatile int gloss_ = 30;
static void polish(void) { int x, y; if (shiny) return; shiny = 1;
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) { float a = (x - 15.5f) / 15.5f, b = (y - 15.5f) / 15.5f, r = a * a + b * b, z, up, f, v, s; int c, d; if (r > 0.995f) { float q = 1 - (r - 0.995f) * 0.5f; a *= q; b *= q; r = 0.995f; }
        z = 1 - r; z = z <= 0 ? 0 : z; s = 1; { int k; for (k = 0; k < 12; k++) s = 0.5f * (s + z / s); } z = s; up = 2 * z * b; f = (1 - z) * (1 - z); f = 0.22f + 0.78f * f;
        v = up > 0.34f ? 0.50f + 0.35f * up : up > 0.10f + 0.07f * sine((int)(a * 40000)) ? 1.0f - (up - 0.10f) : up > -0.06f ? 0.20f : 0.07f;       // sky, bright rim above the roofs, roofs, street
        v *= f; { float g = (a - 0.22f) * (a - 0.22f) + (b - 0.52f) * (b - 0.52f); if (g < 0.030f) v += (0.030f - g) * 26; }                              // where the sun catches it
        v = v > 1 ? 1 : v; c = (int)(v * 236); d = (int)(v * 255); shine_[0][y*32 + x] = 0xFF000000 | d << 16 | (c + (d - c) / 2) << 8 | c; } cache_out(); }
static u32 fl(u32 c, float f) { return c << 24 | bitsof(f); }
// Where the game itself just put this piece of the car (doors, wheels and dents have places of their own, seen from the camera): its 13 words in the list.
static const u32 *car_from;
static const u32 *placed(const u32 *ge, u32 v) { int i, k; v = 0x01000000 | (v & 0xFFFFFF); for (i = 1; i < 900 || (ge - i > car_from && i < 9000); i++) if (ge[-i] == v) { for (k = i + 1; k < i + 40; k++) if (ge[-k] == 0x3A000000 && ge[1-k] >> 24 == 0x3B) return ge - k; return 0; } return 0; }
static u32 last(const u32 *ge, u32 reg, u32 otherwise) { int i; for (i = 1; i < 1500; i++) if (ge[-i] >> 24 == reg) return ge[-i]; return otherwise; }
static u32 *shine(u32 *ge, const char *cam, const u8 *m, const float *at) {
    const u32 *own = ge; float x = at[3] - S32(cam, 256) / 4096.0f, y = at[7] - S32(cam, 260) / 4096.0f, far = x * x + y * y, dim; int i, j; const u8 *t, *r; const u32 *w; u32 lamp[6], depth, v, a = (u32)shine_[0]; if (!GOOD(m) || far > 55 * 55 || U16(m,0) > 20 || U16(m,2) > 60) return ge;
    polish(); remember(ge); dim = far < 900 ? 1 : 1 - (far - 900) / 2125; if (dim < 0) dim = 0; { float l = (sky_low[0] + sky_low[1] + sky_low[2]) / 420; dim *= gloss_ * (l > 1 ? 1 : l < 0.45f ? 0.45f : l); }
    for (i = 0; i < 6; i++) lamp[i] = last(own, 0x66 + i, (0x66 + i) << 24 | (i % 3 == 2 ? 0x3F8000 : 0)); depth = last(own, 0x47, 0x4746FFF6);      // the game lays a faint shine over the paint itself, a hair nearer; ours goes nearer still
    *ge++ = fl(0x47, 32770); for (i = 0; i < 3; i++) { *ge++ = fl(0x66 + i, S32(cam, 172 + 12*i) / 4096.0f); *ge++ = fl(0x69 + i, S32(cam, 176 + 12*i) / 4096.0f); }                // right and up, as the camera sees them
    *ge++ = 0xC0000002; *ge++ = 0xC1000201; *ge++ = 0x60000000; *ge++ = 0x61000000; *ge++ = 0x483F8000; *ge++ = 0x493F8000; *ge++ = 0x4A000000; *ge++ = 0x4B000000; *ge++ = 0x1E000001; *ge++ = 0xC2000000; *ge++ = 0xC3000003; *ge++ = 0xC6000101; *ge++ = 0xC7000101; *ge++ = 0xC8000000;
    *ge++ = 0xC9000003; *ge++ = 0xA0000000 | (a & 0xFFFFFF); *ge++ = 0xA8000000 | (a >> 24) << 16 | 32; *ge++ = 0xB8000505; *ge++ = 0xCB000000; *ge++ = 0x17000000; *ge++ = 0x1F000000; *ge++ = 0x22000000; *ge++ = 0x21000001; i = (int)dim; if (i > 255) i = 255;
    *ge++ = 0xDF0000AA; *ge++ = 0xE0000000 | i << 16 | i << 8 | i; *ge++ = 0xE1FFFFFF; *ge++ = 0xDE000007; *ge++ = 0x23000001; *ge++ = 0xE7000001; *ge++ = 0x55FFFFFF; *ge++ = 0x580000FF;
    t = m + 24 + 52 * U16(m,0); r = t + 8 * U16(m,2); v = (u32)m + corners_at(m);
    for (i = 0; i < U16(m,2); i++, t += 8) { int n = U16(r, 0); *ge++ = 0x1D000000 | !(t[2] & 0x20); if (!(t[2] & 0x10) && (w = placed(own, v))) { for (j = 0; j < 13; j++) *ge++ = w[j]; *ge++ = 0x12000121; *ge++ = 0x10000000 | (v >> 8 & 0xF0000); *ge++ = 0x01000000 | (v & 0xFFFFFF); *ge++ = 0x04040000 | n; } v += 12 * n; r += 16 * t[5]; }
    *ge++ = 0xC0000100; *ge++ = 0xC1000000; *ge++ = 0xE7000000; *ge++ = 0x1F000000; *ge++ = 0xC9000100; for (i = 0; i < 6; i++) *ge++ = lamp[i]; *ge++ = depth; *ge++ = last(own, 0x60, 0x60000001); *ge++ = last(own, 0x61, 0x61000001); ge = put_back(ge); *ge++ = 0xCB000000; return ge; }
// Cars close by: every triangle becomes four, and the new corners lie on the curve that the directions at the old ones describe, so roofs, bonnets and arches are round.
// Made once for each kind of car; the game is handed the finer shape only while it draws that car.
typedef struct { u8 u, v; signed char n[3], pad; s16 p[3]; } Corner;
typedef struct { s16 a[3], b[3]; float d[3]; int n; } Edge;
static struct { const u8 *m; u32 sum; u8 *made; int half; } round_[32]; volatile int rounding = 1, rounds_made; static int half_, half_used, half_wait, round_turn, round_near; static u8 *lent_at; static const u8 *lent;
static const u8 **shape_at(int id) { const u8 *t = *(const u8 **)0x08C10A7C, *e = *(const u8 **)0x08C10A80; int h, i; if (!(GOOD(t) || ((u32)t & 0x3FFFC000) == 0x00010000) || !GOOD(e)) return 0;
    for (h = U16(t, 2 * (id & 2047)), i = 0; h != 0xFFFF && i < 60; i++) { const u8 *q = e + 12 * h; if (S32(q,4) == id) { q = *(const u8 **)q; if (!GOOD(q) || U16(q,8) != 5) return 0; return GOOD(*(const u8 **)(q + 16)) ? (const u8 **)(q + 16) : 0; } h = U16(q,8); } return 0; }
#define MEET(a, b) ((a)->p[0] == (b)->p[0] && (a)->p[1] == (b)->p[1] && (a)->p[2] == (b)->p[2])
static int before(const Corner *a, const Corner *b) { int k; for (k = 0; k < 3; k++) if (a->p[k] != b->p[k]) return a->p[k] < b->p[k]; return 0; }
static Edge *edge(const Corner *a, const Corner *b) { const Corner *c; u32 h; int i; if (before(b, a)) { c = a; a = b; b = c; }
    h = ((a->p[0] * 73 + a->p[1]) * 179 + a->p[2]) * 283 + ((b->p[0] * 47 + b->p[1]) * 131 + b->p[2]) * 1009; h ^= h >> 13;
    for (i = 0; i < 4096; i++, h++) { Edge *e = (Edge *)EDGES + (h & 4095); if (!e->n) { int k; for (k = 0; k < 3; k++) { e->a[k] = a->p[k]; e->b[k] = b->p[k]; e->d[k] = 0; } return e; } if (e->a[0] == a->p[0] && e->a[1] == a->p[1] && e->a[2] == a->p[2] && e->b[0] == b->p[0] && e->b[1] == b->p[1] && e->b[2] == b->p[2]) return e; } return (Edge *)EDGES; }
static void bend(const Corner *a, const Corner *b) { Edge *e = edge(a, b); float x = 0, y = 0; int k; for (k = 0; k < 3; k++) { float d = b->p[k] - a->p[k]; x += d * a->n[k]; y -= d * b->n[k]; } for (k = 0; k < 3; k++) e->d[k] -= (x * a->n[k] + y * b->n[k]) * (1 / 129032.0f); e->n++; }
static Corner *out_, *out_0;
static void put(const Corner *c) { *out_++ = *c; }
static void mid(const Corner *a, const Corner *b) { Corner *o = out_++; const Edge *e = edge(a, b); float d[3], l = 0, q = 0, n[3], r = 0; int k; for (k = 0; k < 3; k++) { float w = b->p[k] - a->p[k]; l += w * w; d[k] = e->n > 1 ? e->d[k] / e->n : 0; q += d[k] * d[k]; n[k] = a->n[k] + b->n[k]; r += n[k] * n[k]; }      // an edge with nothing on its other side stays straight, or gaps would open
    q = q > l * 0.0121f ? 0.11f * __builtin_sqrtf(l / q) : 1; r = r > 1 ? 127 / __builtin_sqrtf(r) : 0; o->u = (a->u + b->u + 1) >> 1; o->v = (a->v + b->v + 1) >> 1; o->pad = a->pad; for (k = 0; k < 3; k++) { o->p[k] = (s16)((a->p[k] + b->p[k]) * 0.5f + d[k] * q); o->n[k] = r > 0 ? (int)(n[k] * r) : a->n[k]; } }
static void strip(const Corner *c, int n, int odd) {      // n corners in a row, as two strips side by side
    int side, k; Corner first; for (side = 0; side < 2; side++) { Corner *at = out_; if (side) mid(c, c + 1); else put(c); first = *at; out_ = at;
        if (out_ > out_0) { Corner l = out_[-1]; put(&l); put(&first); } if (((out_ - out_0) & 1) != odd) put(&first); put(&first); if (side) put(c + 1);
        for (k = side; k + 1 < n; k += 2) { mid(c + k, c + k + 1); if (k + 2 < n) { mid(c + k, c + k + 2); mid(c + k + 1, c + k + 2); put(c + k + 2); } } } }
static const u8 *finer(const u8 *m) {
    int i, j, k, need = 0, nd, np, size = corners_at(m), n; u32 sum = U16(m,6) * 31 + (u32)m; const Corner *c = (const Corner *)(m + size); const u8 *D, *r; u8 *to_; for (i = 0; i < 24; i++) sum = (sum ^ ((const u32 *)c)[(U16(m,6) * 3 - 1) * i / 23]) * 16777619u;
    for (i = 0; i < 32; i++) if (round_[i].m == m && round_[i].made && round_[i].sum == sum) return round_[i].made; else if (round_[i].m == m) round_[i].m = 0;
    if (round_turn == far_.pictures) return 0; np = U16(m,0); nd = U16(m,2); D = m + 24 + 52 * np; r = D + 8 * nd; for (i = j = 0; i < nd; i++) { j += U16(r,0); r += 16 * D[8*i+5]; } if (j != U16(m,6) || j > 3000) return 0;                     // one new car a picture
    if (half_wait) { if (far_.pictures - half_wait < 4) return 0; for (i = 0; i < 32; i++) if (round_[i].made && round_[i].half == half_) round_[i].made = 0; half_wait = 0; half_used = 0; }
    { Edge *e = (Edge *)EDGES; for (i = 0; i < 4096; i++) e[i].n = 0; } r = D + 8 * nd;
    for (i = 0; i < nd; i++) { int at = 0; n = U16(r,0); for (j = 0; j + 2 < n; j++) if (MEET(c+j, c+j+1) || MEET(c+j+1, c+j+2) || MEET(c+j, c+j+2)) at = 0; else { bend(c+j, c+j+1); bend(c+j+1, c+j+2); bend(c+j, c+j+2); need += at ? 4 : 18; at = 1; } c += n; r += 16 * D[8*i+5]; }
    if (size + 12 * need + 128 > HALF) return 0; if (half_used + size + 12 * need + 128 > HALF) { half_ ^= 1; half_wait = far_.pictures; if (!half_wait) half_wait = 1; for (i = 0; i < 32; i++) if (round_[i].half == half_) round_[i].m = 0; return 0; }
    for (k = 0; k < 32; k++) if (!round_[k].m) break; if (k == 32) { k = round_turn & 31; } round_turn = far_.pictures;
    to_ = (u8 *)ROUND + half_ * HALF + half_used; memcpy(to_, m, size); c = (const Corner *)(m + size); out_ = (Corner *)(to_ + size); r = D + 8 * nd; { u8 *rr = to_ + (r - m); int all = 0;
        for (i = 0; i < nd; i++) { int at = -1; out_0 = out_; n = U16(r,0); for (j = 0; j + 2 <= n; j++) { int ok = j + 2 < n && !(MEET(c+j, c+j+1) || MEET(c+j+1, c+j+2) || MEET(c+j, c+j+2)); if (ok && at < 0) at = j; if (!ok && at >= 0) { strip(c + at, j + 2 - at, at & 1); at = -1; } }
            j = out_ - out_0; if (j < 3) { Corner z = c[0]; while (j < 3) { put(&z); j++; } } *(u16 *)rr = j; all += j; c += n; k = k; r += 16 * D[8*i+5]; rr += 16 * D[8*i+5]; }
        *(u16 *)(to_ + 6) = all; }
    half_used = (half_used + ((u8 *)out_ - to_) + 127) & ~63; round_[k].m = m; round_[k].sum = sum; round_[k].made = to_; round_[k].half = half_; rounds_made++; cache_out(); return to_; }
static const char *mine;
static const u8 *lend_(const char *it) { const u8 **w = shape_at(S32(it,32)), *m, *f; const float *at = *(const float **)(it + 48); const char *cam = *(const char **)0x08B542E0; float x, y; static int pic; lent_at = 0; if (!rounding || !w || !GOOD(at) || !GOOD(cam)) return w ? *w : 0; m = *w;
    if (pic != far_.pictures) { pic = far_.pictures; round_near = 0; } x = at[3] - S32(cam, 256) / 4096.0f; y = at[7] - S32(cam, 260) / 4096.0f; if (x * x + y * y > 32 * 32 || (it - 0x1C0 != mine && ((round_near >= 5 && x * x + y * y > 15 * 15) || round_near >= 10)) || U16(m,0) > 20 || U16(m,2) > 60 || !U16(m,2)) return m;
    f = finer(m); if (!f) return m; round_near++; lent = m; lent_at = (u8 *)w; *w = f; return f; }
// The game saves the commands of a car it drew and uses them again in the next picture: another shape needs new ones.
static void lend(char *it) { static struct { const char *it; const u8 *m; } had[64]; const u8 *f = lend_(it); int i = ((u32)it >> 6 ^ (u32)it >> 12) & 63; car_from = *(const u32 **)0x08C11EC0; if (had[i].it != it || had[i].m != f) { had[i].it = it; had[i].m = f; *(u32 *)(it + 24) = 0; } }
static void give_back(void) { if (lent_at) *(const u8 **)lent_at = lent; lent_at = 0; }
static const char *own_car(void) { const char *cam = *(const char **)0x08B542E0; const char **r; if (!GOOD(cam)) return 0; r = *(const char ***)(cam + 360); if (!GOOD(r) || !GOOD(*r)) return 0; return *(const u32 *)(*r + 4) == 0x08B6F278 ? *r : 0; }
// The light over the finished picture: every colour times the tint of the hour, times two. Above 128 is brighter, so sunny hours glow warm and nights go blue.
static u32 *grade(u32 *ge) {
    static struct { u32 c; s16 x, y, z, w; } q[2][32] __attribute__((aligned(64))); static int flip; int i, k; u32 c = rgb(sky_tint, 255); flip ^= 1; remember(ge);
    { u32 *d = RAW_(q[flip]); for (i = 0; i < 8; i++) for (k = 0; k < 2; k++) { *d++ = c; ((s16 *)d)[0] = 60 * (i + k); ((s16 *)d)[1] = 272 * k; d++; *d++ = 0; } }
    *ge++ = 0x17000000; *ge++ = 0x1E000000; *ge++ = 0x1F000000; *ge++ = 0x1D000000; *ge++ = 0x22000000; *ge++ = 0x23000000; *ge++ = 0xE7000001; *ge++ = 0x21000001; *ge++ = 0xDF000000;
    ge = shape_(ge, 0x80011C, 6, q[flip], 16);
    return put_back(ge); }
static void start(void) { int i, h, n; const u8 *e = *(const u8 **)(REG + 172); const u16 *t = *(const u16 **)(REG + 168); if (!GOOD(e) || (!GOOD(t) && (u32)t >> 16 != 0x4001 && (u32)t >> 16 != 0x0001)) return;      // the table sits in the small fast memory
    for (i = 0; i < KINDS; i++) MADE[i] = PACKED[i] = 0;
    for (i = 0; i < 2048; i++) for (h = t[i], n = 0; h != 0xFFFF && h < 4500 && n < 100; h = U16(e, 16*h + 14), n++) { u32 id = *(const u32 *)(e + 16*h + 8), p = *(const u32 *)(e + 16*h); if (id < KINDS && GOOD(p) && !(p & 3)) PACKED[id] = p; }
    if (!PACKED[0x74D]) return; far_.budget = 28000; i = thread_new("far", worker, 0x50, 0x2000, 0, 0); if (i < 0) { far_.failed = i; far_.ready = -1; return; } far_.ready = 1; thread_go(i, 0, 0); }
// what 0: begin. what 1: put the far cells of this picture on the list, returns its new end
int entry(int what, char *cam, u32 *ge) {
    if (what == 4) { lend(cam); return 0; }                  // cam: a car about to be drawn
    if (what == 3) { const u8 **w = shape_at(S32(cam,32)); if (gloss_ > 0 && w) ge = shine(ge, *(char **)0x08B542E0, *w, *(const float **)(cam + 48)); give_back(); return (int)ge; }       // and once it is
    if (what == 2 && gloss_ < 0) return (int)grade(ge);
    if (what == 2) mine = own_car();
    if (what == 2) return (int)ge;                        // the light over the scene stays the game's own
    if (what == 1) { weather(); if (new_sky) ge = sky(cam, ge); }
    float m[12], px, py, reach = 1e9f; int i, k, n = 0, cells = 0, x, y; static Block *seen[NB]; static int dist[NB]; int ns = 0;
    if (!far_.ready) { far_.reach = 0; if (!GOOD(*(u32 *)(CITY + 452)) || !*(u32 *)(CITY + 17492)) return (int)ge; start(); if (far_.ready != 1) return (int)ge; }
    if (what != 1 || far_.ready != 1) return (int)ge;
    for (i = 0; i < 12; i++) m[i] = S32(cam, 172 + 4*i) / 4096.0f; px = S32(cam, 256) / 4096.0f; py = S32(cam, 260) / 4096.0f;
    far_.bx = (int)(px + 3510) / 120; far_.by = (int)(py + 2490) / 120; far_.pictures++;
    for (y = far_.by - RING; y <= far_.by + RING; y++) for (x = far_.bx - RING; x <= far_.bx + RING; x++) { Block *b = have(x, y); float dx = x * 120 - 3510 - px, dy = y * 120 - 2490 - py;
        if (dx < 0) dx = dx + 120 < 0 ? -(dx + 120) : 0; if (dy < 0) dy = dy + 120 < 0 ? -(dy + 120) : 0; dx = dx > dy ? dx : dy;
        if (!b) { if (dx < reach) reach = dx; continue; } for (i = ns++; i > 0 && dist[i-1] > (int)dx; i--) { seen[i] = seen[i-1]; dist[i] = dist[i-1]; } seen[i] = b; dist[i] = (int)dx; }
    if (reach > REACH) reach = REACH; if (reach < 150) reach = 150; i = (int)reach; if (far_.reach < 150) far_.reach = 150; if (i > far_.reach) far_.reach += 2; if (i < far_.reach) { far_.reach -= 6; if (far_.reach < i) far_.reach = i; }
    { static const u32 as_scene[] = { 0x1C000001, 0xC6000101, 0x55FFFFFF, 0x580000FF, 0x56FFFFFF, 0x57FFFFFF, 0x54000000, 0xDBFF0206, 0x24000000, 0x17000001, 0xDE000007, 0xDF000032, 0xE0000000, 0xE1000000, 0x21000000, 0x22000000, 0x4746FFF6, 0xE7000000, 0x23000001 };      // what the game sets itself right after this
      for (i = 0; i < (int)(sizeof as_scene / 4); i++) *ge++ = as_scene[i]; }
    { static float strict = 0.06f; float end = far_.reach, side = end * 1.3f; int tested = 0;       // strict: how small a thing may look; follows what the chip can take
      for (i = 0; i < ns; i++) { float X = seen[i]->bx * 120 - 3450.0f, Y = seen[i]->by * 120 - 2430.0f, bz = -(m[2] * X + m[5] * Y + m[11]), bv = m[0] * X + m[3] * Y + m[9]; if (bv < 0) bv = -bv;
        if (bz < -190 || bv * 0.70f - bz * 0.714f > 190) continue;
        for (k = 0; k < 4; k++) { int cx = seen[i]->bx * 2 + (k & 1), cy = seen[i]->by * 2 + (k >> 1); const char *r = (const char *)CITY + 464 + 1892 * (cx % 3 * 3 + cy % 3); const Piece *p = seen[i]->p[k], *z = p + seen[i]->n[k];
            if (r[13] == 1 && (u8)r[14] == cx && (u8)r[15] == cy) continue;
            for (; p < z; p++) { float vx = m[0] * p->x + m[3] * p->y + m[6] * p->z + m[9], vz = -(m[2] * p->x + m[5] * p->y + m[8] * p->z + m[11]), d; int l; tested++; if (vx < 0) vx = -vx;
                if (vz < -p->r || vz - p->r > end || vx * 0.70f - vz * 0.714f > p->r) continue;
                d = vz > vx ? vz + vx * 0.4f : vx + vz * 0.4f; if (d - p->r > side || p->r < d * strict) continue;
                l = d - p->r * 0.5f > FAR_FROM; if (!p->k->n[l] || n + p->k->n[l] > 60000 || cells >= 700) continue;
                { u32 a = (u32)p->k->list[l]; int j; *ge++ = 0x3A000000; for (j = 0; j < 12; j++) *ge++ = p->w[j]; *ge++ = 0x10000000 | (a >> 8 & 0xF0000); *ge++ = 0x0A000000 | (a & 0xFFFFFF); n += p->k->n[l]; cells++; } } } }
      far_.tested = tested; if (n > far_.budget) strict += n > far_.budget * 5 / 4 ? 0.004f : 0.001f; else if (n < far_.budget * 9 / 10 && strict > 0.035f) strict -= 0.0005f; if (strict > 0.30f) strict = 0.30f; }
    *ge++ = 0x17000001; *ge++ = 0x1D000001; *ge++ = 0x1E000001; *ge++ = 0x21000000; far_.corners = n; far_.cells = cells; return (int)ge; }
