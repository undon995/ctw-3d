// First-person view maths. Shared by the PSP plugin and the PC test.
#ifndef FPCAM_H
#define FPCAM_H
typedef unsigned char u8_; typedef short s16_; typedef int s32_;
#define S16(p,o) (*(s16_*)((u8_*)(p)+(o)))
#define S32(p,o) (*(s32_*)((u8_*)(p)+(o)))
// game units: 4096 = 1.0, 65536 = a full turn
typedef struct { s32_ up, fwd; } FpOffset;

static int fp_atan2(int y, int x) {            // result in game angle units
    float ax = x < 0 ? -(float)x : (float)x, ay = y < 0 ? -(float)y : (float)y;
    float hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax, r, a;
    if (hi == 0.0f) return 0;
    r = lo / hi;
    a = r * (0.7853982f + (1.0f - r) * (0.2447f + 0.0663f * r));   // radians
    if (ay > ax) a = 1.5707963f - a;
    if (x < 0) a = 3.1415927f - a;
    if (y < 0) a = -a;
    return (int)(a * 10430.378f);
}
// Entity matrix at +28: s16[3][3], row 1 = facing. Position s32[3] at +48.
static int fp_apply(void *cam, const void *ped, const void *dir, const FpOffset *o) {   // dir: whose facing to use, the person or the vehicle
    int fx = S16(dir, 34), fy = S16(dir, 36);
    int yaw;
    if (fx * fx + fy * fy < 1024 * 1024) return 0;     // lying down: keep normal view
    yaw = fp_atan2(fx, fy);
    if (dir != ped && S32(dir, 124) > 2048 && S32(dir, 124) < 40960 && S32(dir, 128) > 1024 && S32(dir, 128) < 20480) {
        // at the front edge of the vehicle (+124: half its length, +128: half its height), so no roof or pillar is ever in the way
        int far = S32(dir, 124) - 1200 + o->fwd, up = S32(dir, 128) * 8 / 5;
        if (up > 6600) up = 6600;
        S32(cam, 256) = S32(dir, 48) + ((fx * far) >> 12);
        S32(cam, 260) = S32(dir, 52) + ((fy * far) >> 12);
        S32(cam, 264) = S32(dir, 56) + ((S16(dir, 38) * far) >> 12) + up + o->up;
    } else {
        S32(cam, 256) = S32(ped, 48) + ((fx * o->fwd) >> 12);
        S32(cam, 260) = S32(ped, 52) + ((fy * o->fwd) >> 12);
        S32(cam, 264) = S32(ped, 56) + o->up;
    }
    S16(cam, 300) = -364;                              // almost level (2 degrees down). Never exactly level: the game divides by the tilt, and a real PSP stops there
    S16(cam, 304) = (s16_)yaw;
    return 1;
}
#endif