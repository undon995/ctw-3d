// one entry per animation of the game: leg frames of 9 bytes or upper body frames of 15 bytes. Empty here: app/People.cs works them out of the player's own disc.
static const struct { unsigned short at, n; } pose_index[276] __attribute__((section(".rodata"))) = {{1}};
static const signed char pose_data[23358] __attribute__((section(".rodata"))) = {1};
