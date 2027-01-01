// Where everything is in the player's part, which app/Body.cs and app/Gta3.cs make out of the player's own GTA III for PS2.
#define HUANG_TEX 0x0
#define HUANG_TEX_PAL 0x15010
#define HUANG_FACE 0x15410
#define HUANG_FACE_PAL 0x1A420
static const struct { unsigned char bones[8], n; unsigned short count; unsigned v, i; } huang_part[8] = {{{0,1,2,0,0,0,0,0},3,648,0x1A820,0x1BC10},{{2,4,5,0,0,0,0,0},3,1014,0x1BEA0,0x1D290},{{5,6,7,8,9,0,0,0},5,789,0x1D690,0x1EA80},{{9,10,11,12,13,0,0,0},5,765,0x1EDA0,0x20190},{{13,14,15,0,0,0,0,0},3,534,0x20490,0x21150},{{3,0,0,0,0,0,0,0},1,1341,0x21370,0x22760},{{3,0,0,0,0,0,0,0},1,1275,0x22CA0,0x24090},{{3,0,0,0,0,0,0,0},1,756,0x24590,0x251C0},};
#define HUANG_BODY 5
#define HUANG_PARTS 8
static const signed char bone_up[16] = {-1,0,1,2,2,4,5,2,7,8,0,10,11,0,13,14};
static const float bone_rest[16][9] __attribute__((section(".rodata"))) = {{1}};  // empty: app/Body.cs reads the joints from the disc
enum { M_WALK,M_RUN,M_SPRINT,M_FIGHT,M_SWIM,M_TREAD,M_IDLE,M_GETIN_L,M_GETIN_R,M_OPEN_L,M_OPEN_R,M_OUT_L,M_OUT_R,M_PULL_L,M_PULL_R,M_SIT,M_PISTOL,M_RIFLE,M_LAUNCH,M_GLIDE,M_LAND,M_BAT,M_PUNCH,M_PUNCH2 };
static const struct { short at, n, ms; } huang_move[] = {{0,18,1167},{18,12,667},{30,10,500},{40,8,667},{48,16,1200},{64,12,1600},{76,10,2800},{86,10,633},{96,10,633},{106,12,933},{118,12,933},{130,10,600},{140,10,600},{150,14,1633},{164,14,1633},{178,1,33},{179,6,800},{185,5,1033},{190,3,133},{193,7,567},{200,4,233},{204,14,900},{218,7,367},{225,7,433}};
#define HUANG_KEYS 0x254C0
#define HUANG_SIZE 202960
#define STEPS_AT 183856
#define STEPS_WAS 199696
static const unsigned char steps_of[24][2] = {{0,18},{18,12},{30,10},{40,8},{0,0},{0,0},{48,10},{58,10},{68,10},{78,12},{90,12},{102,10},{0,0},{112,14},{0,0},{0,0},{126,6},{132,5},{0,0},{0,0},{0,0},{137,14},{151,7},{158,7}};
static const float bone_axes[16][12] __attribute__((section(".rodata"))) = {{1}};  // empty: app/Body.cs reads the joints from the disc
#define ANKLE 0.163f      // from the ankle down to the sole
static const float fist_up[3] = { 0.42508f,0.73432f,0.52915f }, fist_out[3] = { 0.01406f,0.57923f,-0.81510f };
