// Test builds only: how long each part of a picture takes, on the processor and on the graphics chip. Written to the memory card as numbers.
#define SITES 56
#define CLOSED 54
void copy_screen(int);
static const u32 site_to[SITES] = { 0x89efaec, 0x886f2b4, 0x8861aa8, 0x89f4754, 0x89efef4, 0x8aaab7c, 0x8a09a7c, 0x88d014c, 0x89f7c78, 0x89f6e24, 0x894b134, 0x8a89084, 0x8a09a7c, 0x89e0918, 0x88526ac, 0x89f04d4, 0x88526ac, 0x8861aa8, 0x88cfec0, 0x88e0ba8, 0x8a652d4, 0x8a8e0b0, 0x8a8df20, 0x8a8df20, 0x8ae3570, 0x8a8df20, 0x8a8df20, 0x8a8df20, 0x88526ac, 0x89f32c8, 0x88526ac, 0x8ae3570, 0x8840700, 0x887a0ec, 0x89ca4d8, 0x8ac6810, 0x8a9a6ac, 0x8ac23f0, 0x88c66b4, 0x89266e0, 0x88d04cc, 0x88e0c00, 0x88f71c8, 0x89f051c, 0x88b7bd4, 0x890ef40, 0x890e564, (u32)copy_screen, 0x8a13d54, 0x88615fc, 0x898c9e0, 0x88d014c, 0x886f3a0, 0x8a09b68, 0x89efed4, 0x8ae3cb4 };
static struct Times { u32 magic; int size, sites, block, pictures[3], ge_total[3], cpu_total[3], step, steps; struct { int n, cpu, ge; } site[SITES]; struct { u32 fn; int n, cpu, ge; } kind[48]; int tilt, tilts, fin, fins, cut, cuts, corners, signals, objects[2], mhz, cars, people; } times __attribute__((section(".data"))) = { 0x31575443 };
static volatile int phase __attribute__((section(".data"))) = -1, blocks __attribute__((section(".data"))) = 0;      // 0 processor, 1 graphics chip, 2 graphics chip with nearly no pixels
static int probe_at __attribute__((section(".data"))) = 0, last_kind __attribute__((section(".data"))) = 0, sent_marks __attribute__((section(".data"))) = 0; static u32 probe_from __attribute__((section(".data"))) = 0;
static volatile int ge_at __attribute__((section(".data"))) = 0; static volatile u32 ge_from __attribute__((section(".data"))) = 0;
volatile int slow_cpu __attribute__((section(".data"))) = 0, slow_chip __attribute__((section(".data"))) = 0;
#define NOW ((u32)game_time())
static void mark(int id) { if (sent_marks < 220) { u32 *p = GE; *p++ = 0x0E020000 | id; *p++ = 0x0C000000; GE = p; sent_marks++; times.signals++; } }
u32 probe_in(int i) {
    probe_at = i;
    if (phase == 0) probe_from = NOW;
    if (i == 1 && slow_cpu) { u32 t = NOW; while (NOW - t < (u32)slow_cpu); }
    if (i == 1 && slow_chip) { u32 *p = GE; int k; *p++ = 0xD4000000; *p++ = 0xD5000000; *p++ = 0x12800100; *p++ = 0x10080000; *p++ = 0x01A00000; for (k = 0; k < slow_chip; k++) *p++ = 0x0400FFFF; *p++ = 0xD5000000 | 271 << 10 | 479; GE = p; }
    if (phase > 0 && i > 0 && i < CLOSED) { mark(256 + i); last_kind = -1; if (i == 1 && phase == 2) { u32 *p = GE; *p++ = 0xD4000000; *p++ = 0xD5000000 | 15 << 10 | 15; GE = p; } }
    return site_to[i];
}
void probe_out(void) { int i = probe_at; if (phase == 0) { times.site[i].cpu += NOW - probe_from; times.site[i].n++; } if (i == 0) sent_marks = 0; }
void each(char *o, int unused, void (*fn)(char *)) {
    int k; u32 t; if (phase < 0) { fn(o); return; }
    for (k = 0; k < 47 && times.kind[k].fn != (u32)fn; k++) if (!times.kind[k].fn) { times.kind[k].fn = (u32)fn; break; }
    if (phase) { if (k != last_kind) { mark(512 + k); last_kind = k; } fn(o); return; }
    t = NOW; fn(o); times.kind[k].cpu += NOW - t; times.kind[k].n++;
}
static void ge_note(int next) { u32 t = NOW; int d = t - ge_from, a = ge_at; if (phase == 1) { if (a >= 512) times.kind[(a - 512) % 48].ge += d; else if (a >= 256) times.site[(a - 256) % SITES].ge += d; else times.site[0].ge += d; } ge_at = next; ge_from = t; }
extern void game_signal(int, void *); extern int io_write(int, const void *, int);
void signalled(int id, void *arg) { if (id >= 256) ge_note(id); else game_signal(id, arg); }
static void save_times(void) {
    int f, i; times.size = sizeof times; times.sites = SITES; times.block = blocks; times.mhz = gauge.value[1];
    for (i = 0; i < 48; i++) if (*(char *volatile *)(SLOTS + 0xC0 * i)) times.cars++;
    if ((f = io_open("ms0:/ctw_times.bin", blocks ? 0x0102 | 0x0200 : 0x0602, 0777)) >= 0) { io_write(f, &times, sizeof times); io_close(f); blocks++; } else blocks = 900;
    { u32 *p = (u32 *)&times; for (i = 1; i < (int)(sizeof times / 4); i++) p[i] = 0; }
}
static void probe_turn(void) {                          // 5 s processor, 5 s graphics chip, 2 s without pixels, then save
    static int n __attribute__((section(".data"))) = -300; n++;
    if (n < 0 || blocks >= 40) { phase = -1; return; }
    phase = n < 150 ? 0 : n < 300 ? 1 : n < 360 ? 2 : -1;
    if (n == 0) in_people = n_people = in_cut = n_cut = n_corner = 0;
    if (n == 150) { times.fin = in_people; times.fins = n_people; times.cut = in_cut; times.cuts = n_cut; times.corners = n_corner; }
    if (n >= 362) { save_times(); n = 0; phase = -1; }
}
