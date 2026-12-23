// DSIjump - an original auto-runner for Nintendo DS / DSi (libnds)
// Menu: tap PLAY on the touchscreen (or press A / START), or ICONS to pick a cube icon.
// Game: hold or tap A / B / X / Up / touchscreen to jump. START or PAUSE button = pause.
// SELECT = back to menu.
// PLAY opens the level select: LEFT / RIGHT choose a level, A or the play button starts it.
// Touch buttons bounce while held and register when you let go. Screens fade to black when switching.
// Roller (ball) portal: tap to flip gravity while the ball is touching the floor or ceiling.
// Level: converted from the player's own Geometry Dash level "Dsi Test L1".

#include <nds.h>
#include <string.h>

#define SW 256
#define SH 192
#define GROUND 160
#define TILE 16
#define PLAYER_X 48          // fixed on-screen x of the cube
#define SPEED 640            // 8.8 fixed: 2.5 px / frame
#define GRAVITY 80           // 8.8 fixed: 0.3125 px / frame^2 (was 64)
#define JUMP_VEL 1190        // 8.8 fixed: ~4.65 px / frame -> jump peak ~34 px (2.1 blocks, like the original game)
// Background colour: the darkest and brightest parts of the background picture (each channel 0-31).
#define BG_DARK_R 0
#define BG_DARK_G 1
#define BG_DARK_B 3
#define BG_LIGHT_R 7
#define BG_LIGHT_G 12
#define BG_LIGHT_B 24
#define MAXC(a, b) ((a) > (b) ? (a) : (b))
#define BG_MAXC MAXC(BG_LIGHT_R, MAXC(BG_LIGHT_G, BG_LIGHT_B))
// The same colour at full brightness. The ground and the bottom screen are tinted with it so everything matches.
#define BG_HUE_R (BG_LIGHT_R * 31 / BG_MAXC)
#define BG_HUE_G (BG_LIGHT_G * 31 / BG_MAXC)
#define BG_HUE_B (BG_LIGHT_B * 31 / BG_MAXC)
static int ceilY = 24;                // y of the ceiling (set per level)
#define CEIL ceilY
#define GL_UP 52             // glider thrust (8.8 fixed)
#define GL_DOWN 44           // glider fall (8.8 fixed)
#define GL_MAX 640           // glider max vertical speed (8.8 fixed)
#define BALL_GRAV 128        // roller gravity (8.8 fixed): 0.5 px / frame^2
#define BALL_KICK 384        // roller push-off speed when flipping (8.8 fixed): 1.5 px / frame
#define BALL_SPIN 192        // roller roll speed: 1/16 degree per frame (192 = 12 deg)
#define BUF_FRAMES 6         // a tap a few frames before landing still counts for the roller
#define ROT_SPEED 96         // cube spin in the air: 1/16 degree per frame (96 = 6 deg; ~180 deg per jump)

// Main-menu buttons on the bottom screen
#define BTN_X 68
#define BTN_W 120
#define BTN_H 48
#define PLAY_Y 28
#define ICONS_Y 100

// Level picker strip on the main menu (bottom screen)
#define LV_Y 162
#define LV_H 26
#define LV_W 30
#define LV_LX 50
#define LV_RX 176

// In-game bottom screen: progress bar + pause / resume buttons
#define PB_X 16
#define PB_Y 28
#define PB_W 224
#define PB_H 12
#define PAUSE_Y 96
// Pause button: the whole picture is the button
#define PZ_X 8
#define PZ_Y 92
#define PZ_W 240
#define PZ_H 56
#define RESUME_Y 64
#define QUIT_Y 128

// Icon picker layout (bottom screen)
#define IC_CELL 34
#define IC_OX 26
#define IC_OY 2
#define IC_COLS 6
#define BK_X 93
#define BK_Y 174
#define BK_W 70
#define BK_H 16

// ---------- level data ----------
// Every object has a centre (cx, cy) in pixels (cy = height above the ground) and a rotation:
//   blocks, half blocks, spikes, small spikes, pads: 0..3 = quarter turns clockwise from "up" (after any flips).
//   coins: rot = which coin it is.   portals: rot 255 = works on the whole column (the older levels),
//   otherwise the player has to touch the portal (which is one block wide and three tall).
enum { O_BLOCK, O_SLAB, O_SPIKE, O_SSPIKE, O_PAD_Y, O_PAD_B, O_PAD_P, O_ORB_Y, O_ORB_B, O_ORB_G, O_ORB_R, O_ORB_P, O_COIN,
       O_P_SHIP, O_P_CUBE, O_P_FLIP, O_P_NORMAL, O_P_BALL, O_P_UFO, O_P_BIG, O_P_MINI };
typedef struct { s16 cx; s16 cy; u8 type; u8 rot; } Obj;

static const Obj level1[] = {
    {232, 8, O_SPIKE, 0},
    {248, 8, O_SPIKE, 0},
    {424, 8, O_SPIKE, 0},
    {440, 8, O_SPIKE, 0},
    {504, 24, O_P_FLIP, 255},
    {536, 56, O_P_NORMAL, 255},
    {568, 24, O_P_SHIP, 255},
    {728, 8, O_BLOCK, 0},
    {728, 24, O_BLOCK, 0},
    {728, 40, O_BLOCK, 0},
    {728, 56, O_SPIKE, 0},
    {824, 24, O_BLOCK, 0},
    {824, 40, O_SPIKE, 0},
    {840, 24, O_BLOCK, 0},
    {840, 40, O_SPIKE, 0},
    {856, 24, O_BLOCK, 0},
    {856, 40, O_SPIKE, 0},
    {856, 120, O_BLOCK, 0},
    {872, 24, O_BLOCK, 0},
    {872, 40, O_SPIKE, 0},
    {872, 120, O_BLOCK, 0},
    {888, 24, O_BLOCK, 0},
    {888, 40, O_SPIKE, 0},
    {904, 8, O_BLOCK, 0},
    {904, 24, O_BLOCK, 0},
    {904, 40, O_BLOCK, 0},
    {920, 40, O_BLOCK, 0},
    {920, 56, O_BLOCK, 0},
    {920, 72, O_BLOCK, 0},
    {920, 88, O_BLOCK, 0},
    {920, 104, O_SPIKE, 0},
    {1080, 8, O_P_BALL, 255},
    {1304, 8, O_SPIKE, 0},
    {1464, 128, O_SPIKE, 2},
    {1624, 8, O_SPIKE, 0},
    {1784, 128, O_SPIKE, 2}
};

static const Obj level2[] = {
    {152, 8, O_SPIKE, 0},
    {280, 8, O_SPIKE, 0},
    {296, 8, O_SPIKE, 0},
    {392, 8, O_BLOCK, 0},
    {392, 24, O_BLOCK, 0},
    {424, 8, O_BLOCK, 0},
    {504, 8, O_SPIKE, 0},
    {520, 8, O_SPIKE, 0},
    {536, 8, O_SPIKE, 0},
    {632, 8, O_SPIKE, 0},
    {648, 8, O_SPIKE, 0},
    {664, 8, O_SPIKE, 0},
    {744, 8, O_BLOCK, 0},
    {744, 24, O_BLOCK, 0},
    {808, 8, O_BLOCK, 0},
    {808, 24, O_BLOCK, 0},
    {808, 40, O_BLOCK, 0},
    {872, 8, O_BLOCK, 0},
    {872, 24, O_BLOCK, 0},
    {872, 40, O_BLOCK, 0},
    {872, 56, O_BLOCK, 0},
    {936, 8, O_BLOCK, 0},
    {936, 24, O_BLOCK, 0},
    {936, 40, O_BLOCK, 0},
    {936, 56, O_BLOCK, 0},
    {936, 72, O_BLOCK, 0},
    {1000, 8, O_BLOCK, 0},
    {1000, 24, O_BLOCK, 0},
    {1000, 40, O_BLOCK, 0},
    {1000, 56, O_BLOCK, 0},
    {1000, 72, O_BLOCK, 0},
    {1000, 88, O_BLOCK, 0},
    {1016, 88, O_BLOCK, 0},
    {1032, 8, O_BLOCK, 0},
    {1032, 24, O_BLOCK, 0},
    {1032, 40, O_BLOCK, 0},
    {1032, 56, O_BLOCK, 0},
    {1032, 88, O_BLOCK, 0},
    {1048, 56, O_BLOCK, 0},
    {1048, 88, O_BLOCK, 0},
    {1064, 8, O_BLOCK, 0},
    {1064, 24, O_BLOCK, 0},
    {1064, 56, O_BLOCK, 0},
    {1064, 88, O_BLOCK, 0},
    {1080, 24, O_BLOCK, 0},
    {1080, 56, O_BLOCK, 0},
    {1080, 88, O_BLOCK, 0},
    {1080, 104, O_SPIKE, 0},
    {1096, 24, O_BLOCK, 0},
    {1096, 56, O_BLOCK, 0},
    {1096, 88, O_BLOCK, 0},
    {1096, 104, O_SPIKE, 0},
    {1112, 24, O_BLOCK, 0},
    {1112, 56, O_BLOCK, 0},
    {1112, 88, O_BLOCK, 0},
    {1112, 104, O_SPIKE, 0},
    {1128, 8, O_BLOCK, 0},
    {1128, 24, O_BLOCK, 0},
    {1128, 56, O_BLOCK, 0},
    {1128, 88, O_BLOCK, 0},
    {1144, 56, O_BLOCK, 0},
    {1144, 88, O_BLOCK, 0},
    {1160, 8, O_BLOCK, 0},
    {1160, 24, O_BLOCK, 0},
    {1160, 40, O_BLOCK, 0},
    {1160, 56, O_BLOCK, 0},
    {1160, 88, O_BLOCK, 0},
    {1176, 88, O_BLOCK, 0},
    {1192, 8, O_BLOCK, 0},
    {1192, 24, O_BLOCK, 0},
    {1192, 40, O_BLOCK, 0},
    {1192, 56, O_BLOCK, 0},
    {1192, 72, O_BLOCK, 0},
    {1192, 88, O_BLOCK, 0},
    {1208, 120, O_P_SHIP, 255},
    {1288, 8, O_BLOCK, 0},
    {1288, 24, O_BLOCK, 0},
    {1288, 40, O_BLOCK, 0},
    {1288, 56, O_BLOCK, 0},
    {1288, 72, O_BLOCK, 0},
    {1288, 88, O_BLOCK, 0},
    {1288, 104, O_SPIKE, 0},
    {1352, 136, O_SPIKE, 2},
    {1352, 152, O_BLOCK, 0},
    {1416, 8, O_BLOCK, 0},
    {1416, 24, O_BLOCK, 0},
    {1416, 40, O_BLOCK, 0},
    {1416, 56, O_BLOCK, 0},
    {1416, 72, O_BLOCK, 0},
    {1416, 88, O_BLOCK, 0},
    {1416, 104, O_SPIKE, 0},
    {1480, 136, O_SPIKE, 2},
    {1480, 152, O_BLOCK, 0},
    {1512, 8, O_BLOCK, 0},
    {1512, 24, O_BLOCK, 0},
    {1512, 40, O_BLOCK, 0},
    {1512, 56, O_BLOCK, 0},
    {1512, 72, O_BLOCK, 0},
    {1512, 104, O_P_BALL, 255},
    {1528, 72, O_BLOCK, 0},
    {1528, 136, O_BLOCK, 0},
    {1528, 152, O_BLOCK, 0},
    {1544, 72, O_BLOCK, 0},
    {1544, 136, O_BLOCK, 0},
    {1560, 72, O_BLOCK, 0},
    {1560, 136, O_BLOCK, 0},
    {1576, 72, O_BLOCK, 0},
    {1576, 136, O_BLOCK, 0},
    {1592, 72, O_BLOCK, 0},
    {1592, 88, O_SPIKE, 0},
    {1592, 136, O_BLOCK, 0},
    {1608, 72, O_BLOCK, 0},
    {1608, 136, O_BLOCK, 0},
    {1624, 72, O_BLOCK, 0},
    {1624, 136, O_BLOCK, 0},
    {1640, 72, O_BLOCK, 0},
    {1640, 136, O_BLOCK, 0},
    {1656, 72, O_BLOCK, 0},
    {1656, 136, O_BLOCK, 0},
    {1672, 8, O_BLOCK, 0},
    {1672, 24, O_BLOCK, 0},
    {1672, 40, O_BLOCK, 0},
    {1672, 56, O_BLOCK, 0},
    {1672, 72, O_BLOCK, 0},
    {1672, 120, O_SPIKE, 2},
    {1672, 136, O_BLOCK, 0},
    {1688, 8, O_BLOCK, 0},
    {1688, 136, O_BLOCK, 0},
    {1688, 152, O_BLOCK, 0},
    {1704, 8, O_BLOCK, 0},
    {1704, 24, O_BLOCK, 0},
    {1704, 40, O_BLOCK, 0},
    {1704, 56, O_BLOCK, 0},
    {1720, 56, O_BLOCK, 0},
    {1720, 152, O_BLOCK, 0},
    {1736, 56, O_BLOCK, 0},
    {1736, 152, O_BLOCK, 0},
    {1752, 56, O_BLOCK, 0},
    {1752, 72, O_SPIKE, 0},
    {1752, 152, O_BLOCK, 0},
    {1768, 56, O_BLOCK, 0},
    {1768, 152, O_BLOCK, 0},
    {1784, 56, O_BLOCK, 0},
    {1784, 152, O_BLOCK, 0},
    {1800, 56, O_BLOCK, 0},
    {1800, 152, O_BLOCK, 0},
    {1816, 56, O_BLOCK, 0},
    {1816, 152, O_BLOCK, 0},
    {1832, 8, O_BLOCK, 0},
    {1832, 24, O_BLOCK, 0},
    {1832, 40, O_BLOCK, 0},
    {1832, 56, O_BLOCK, 0},
    {1832, 152, O_BLOCK, 0},
    {1848, 152, O_BLOCK, 0},
    {1864, 152, O_BLOCK, 0},
    {1880, 136, O_SPIKE, 2},
    {1880, 152, O_BLOCK, 0}
};

// "stereo madness 2 DSI", converted from your own level file.
static const Obj level3[] = {
    {152, 8, O_SPIKE, 0},
    {280, 3, O_SSPIKE, 0},
    {296, 8, O_SPIKE, 0},
    {424, 8, O_BLOCK, 0},
    {424, 24, O_BLOCK, 0},
    {472, 40, O_SPIKE, 3},
    {488, 29, O_SSPIKE, 2},
    {488, 40, O_BLOCK, 0},
    {488, 51, O_SSPIKE, 0},
    {499, 40, O_SSPIKE, 1},
    {520, 1, O_PAD_Y, 0},
    {568, 8, O_BLOCK, 3},
    {568, 24, O_BLOCK, 3},
    {568, 40, O_BLOCK, 0},
    {584, 8, O_BLOCK, 0},
    {584, 40, O_BLOCK, 0},
    {600, 8, O_BLOCK, 0},
    {600, 40, O_BLOCK, 0},
    {616, 8, O_BLOCK, 0},
    {616, 40, O_BLOCK, 1},
    {632, 8, O_BLOCK, 0},
    {632, 24, O_BLOCK, 0},
    {648, 8, O_BLOCK, 0},
    {648, 24, O_BLOCK, 0},
    {656, 60, O_SLAB, 0},
    {656, 72, O_SPIKE, 0},
    {664, 8, O_BLOCK, 0},
    {664, 24, O_BLOCK, 0},
    {672, 60, O_SLAB, 0},
    {672, 72, O_SPIKE, 0},
    {680, 8, O_BLOCK, 0},
    {680, 24, O_BLOCK, 0},
    {688, 60, O_SLAB, 0},
    {688, 72, O_SPIKE, 0},
    {696, 8, O_BLOCK, 0},
    {696, 24, O_BLOCK, 0},
    {712, 8, O_BLOCK, 0},
    {712, 24, O_BLOCK, 0},
    {728, 8, O_BLOCK, 0},
    {728, 40, O_BLOCK, 0},
    {728, 53, O_SSPIKE, 0},
    {744, 8, O_BLOCK, 0},
    {744, 40, O_BLOCK, 0},
    {760, 8, O_BLOCK, 0},
    {760, 40, O_BLOCK, 0},
    {776, 8, O_BLOCK, 0},
    {776, 40, O_BLOCK, 0},
    {792, 8, O_BLOCK, 0},
    {792, 40, O_BLOCK, 1},
    {808, 8, O_BLOCK, 0},
    {808, 24, O_BLOCK, 0},
    {808, 40, O_SPIKE, 0},
    {824, 8, O_BLOCK, 0},
    {824, 24, O_BLOCK, 0},
    {824, 35, O_SSPIKE, 0},
    {840, 8, O_BLOCK, 0},
    {840, 24, O_BLOCK, 0},
    {840, 76, O_SLAB, 0},
    {856, 8, O_BLOCK, 0},
    {856, 24, O_BLOCK, 0},
    {856, 76, O_SLAB, 0},
    {872, 8, O_BLOCK, 0},
    {872, 24, O_BLOCK, 0},
    {872, 35, O_SSPIKE, 0},
    {888, 8, O_BLOCK, 0},
    {888, 24, O_BLOCK, 0},
    {888, 40, O_SPIKE, 0},
    {904, 8, O_BLOCK, 0},
    {904, 40, O_BLOCK, 0},
    {920, 8, O_BLOCK, 0},
    {920, 40, O_BLOCK, 0},
    {936, 8, O_BLOCK, 0},
    {936, 40, O_BLOCK, 0},
    {952, 8, O_BLOCK, 0},
    {952, 40, O_BLOCK, 0},
    {954, 56, O_SPIKE, 0},
    {968, 8, O_BLOCK, 0},
    {968, 40, O_BLOCK, 0},
    {968, 56, O_SPIKE, 0},
    {982, 56, O_SPIKE, 0},
    {984, 8, O_BLOCK, 0},
    {984, 40, O_BLOCK, 0},
    {1000, 8, O_BLOCK, 0},
    {1000, 40, O_BLOCK, 0},
    {1016, 8, O_BLOCK, 0},
    {1016, 40, O_BLOCK, 0},
    {1032, 8, O_BLOCK, 1},
    {1032, 24, O_BLOCK, 1},
    {1032, 40, O_BLOCK, 1},
    {1064, 60, O_SLAB, 0},
    {1080, 60, O_SLAB, 0},
    {1096, 44, O_SLAB, 0},
    {1112, 44, O_SLAB, 0},
    {1128, 44, O_SLAB, 0},
    {1144, 44, O_SLAB, 0},
    {1160, 44, O_SLAB, 0},
    {1160, 56, O_SPIKE, 0},
    {1192, 60, O_SLAB, 0},
    {1208, 60, O_SLAB, 0},
    {1240, 28, O_SLAB, 0},
    {1240, 92, O_SLAB, 0},
    {1256, 28, O_SLAB, 0},
    {1256, 92, O_SLAB, 0},
    {1272, 28, O_SLAB, 0},
    {1272, 92, O_SLAB, 0},
    {1304, 60, O_SLAB, 0},
    {1320, 60, O_SLAB, 0},
    {1384, 76, O_SLAB, 0},
    {1448, 92, O_SLAB, 0},
    {1512, 108, O_SLAB, 0},
    {1528, 4, O_PAD_B, 0},
    {1576, 124, O_SLAB, 0},
    {1592, 124, O_SLAB, 0},
    {1640, 92, O_SLAB, 0},
    {1640, 156, O_SLAB, 0},
    {1656, 92, O_SLAB, 0},
    {1656, 156, O_SLAB, 0},
    {1672, 92, O_SLAB, 0},
    {1672, 156, O_SLAB, 0},
    {1720, 76, O_SLAB, 0},
    {1720, 172, O_SLAB, 0},
    {1736, 76, O_SLAB, 0},
    {1736, 172, O_SLAB, 0},
    {1784, 60, O_SLAB, 0},
    {1784, 182, O_PAD_B, 2},
    {1784, 188, O_SLAB, 0},
    {1792, 168, O_COIN, 0},
    {1800, 60, O_SLAB, 0},
    {1800, 182, O_PAD_B, 2},
    {1800, 188, O_SLAB, 0},
    {1848, 56, O_P_FLIP, 0},
    {1848, 92, O_SLAB, 0},
    {1864, 92, O_SLAB, 0},
    {1864, 200, O_SPIKE, 3},
    {1864, 216, O_SPIKE, 3},
    {1864, 232, O_SPIKE, 3},
    {1880, 92, O_SLAB, 0},
    {1880, 184, O_SPIKE, 2},
    {1880, 200, O_BLOCK, 0},
    {1880, 216, O_BLOCK, 0},
    {1880, 232, O_BLOCK, 0},
    {1896, 92, O_SLAB, 0},
    {1896, 200, O_SPIKE, 1},
    {1896, 216, O_SPIKE, 1},
    {1896, 232, O_SPIKE, 1},
    {1912, 92, O_SLAB, 0},
    {1928, 92, O_SLAB, 0},
    {1936, 85, O_SSPIKE, 2},
    {1944, 92, O_SLAB, 0},
    {1944, 99, O_SSPIKE, 0},
    {1952, 80, O_SPIKE, 2},
    {1960, 92, O_SLAB, 0},
    {1960, 104, O_SPIKE, 0},
    {1968, 85, O_SSPIKE, 2},
    {1976, 92, O_SLAB, 0},
    {1992, 92, O_SLAB, 0},
    {2008, 92, O_SLAB, 0},
    {2024, 85, O_SSPIKE, 2},
    {2024, 92, O_SLAB, 0},
    {2024, 99, O_SSPIKE, 0},
    {2040, 80, O_SPIKE, 2},
    {2040, 92, O_SLAB, 0},
    {2040, 104, O_SPIKE, 0},
    {2056, 80, O_SPIKE, 2},
    {2056, 92, O_SLAB, 0},
    {2088, 8, O_BLOCK, 3},
    {2088, 24, O_BLOCK, 3},
    {2088, 40, O_BLOCK, 3},
    {2088, 56, O_BLOCK, 0},
    {2104, 8, O_BLOCK, 0},
    {2104, 56, O_BLOCK, 0},
    {2120, 8, O_BLOCK, 0},
    {2120, 56, O_BLOCK, 0},
    {2120, 104, O_SPIKE, 3},
    {2120, 120, O_SPIKE, 3},
    {2120, 136, O_SPIKE, 3},
    {2136, 8, O_BLOCK, 0},
    {2136, 56, O_BLOCK, 0},
    {2136, 88, O_SPIKE, 2},
    {2136, 104, O_BLOCK, 0},
    {2136, 120, O_BLOCK, 0},
    {2136, 136, O_BLOCK, 0},
    {2152, 8, O_BLOCK, 0},
    {2152, 56, O_BLOCK, 0},
    {2152, 104, O_SPIKE, 1},
    {2152, 120, O_SPIKE, 1},
    {2152, 136, O_SPIKE, 1},
    {2160, 232, O_P_NORMAL, 0},
    {2168, 8, O_BLOCK, 0},
    {2168, 56, O_BLOCK, 0},
    {2184, 8, O_BLOCK, 0},
    {2184, 56, O_BLOCK, 0},
    {2200, 8, O_BLOCK, 0},
    {2200, 56, O_BLOCK, 0},
    {2200, 67, O_SSPIKE, 0},
    {2216, 8, O_BLOCK, 0},
    {2216, 56, O_BLOCK, 0},
    {2216, 72, O_SPIKE, 0},
    {2232, 8, O_BLOCK, 0},
    {2232, 56, O_BLOCK, 0},
    {2248, 8, O_BLOCK, 0},
    {2248, 56, O_BLOCK, 0},
    {2264, 8, O_BLOCK, 0},
    {2264, 56, O_BLOCK, 0},
    {2280, 8, O_BLOCK, 0},
    {2280, 56, O_BLOCK, 0},
    {2296, 8, O_BLOCK, 0},
    {2296, 56, O_BLOCK, 0},
    {2296, 136, O_SPIKE, 3},
    {2312, 8, O_BLOCK, 0},
    {2312, 56, O_BLOCK, 0},
    {2312, 65, O_PAD_Y, 0},
    {2312, 120, O_SPIKE, 2},
    {2312, 136, O_BLOCK, 0},
    {2328, 8, O_BLOCK, 0},
    {2328, 56, O_BLOCK, 0},
    {2328, 120, O_SPIKE, 2},
    {2328, 136, O_BLOCK, 0},
    {2344, 8, O_BLOCK, 0},
    {2344, 56, O_BLOCK, 0},
    {2344, 120, O_SPIKE, 2},
    {2344, 136, O_BLOCK, 0},
    {2360, 8, O_BLOCK, 0},
    {2360, 56, O_BLOCK, 0},
    {2360, 120, O_SPIKE, 2},
    {2360, 136, O_BLOCK, 0},
    {2376, 8, O_BLOCK, 0},
    {2376, 56, O_BLOCK, 0},
    {2376, 65, O_PAD_Y, 0},
    {2376, 120, O_SPIKE, 2},
    {2376, 136, O_BLOCK, 0},
    {2392, 8, O_BLOCK, 0},
    {2392, 56, O_BLOCK, 0},
    {2392, 120, O_SPIKE, 2},
    {2392, 136, O_BLOCK, 0},
    {2408, 8, O_BLOCK, 0},
    {2408, 56, O_BLOCK, 0},
    {2408, 120, O_SPIKE, 2},
    {2408, 136, O_BLOCK, 0},
    {2424, 8, O_BLOCK, 0},
    {2424, 56, O_BLOCK, 0},
    {2424, 120, O_SPIKE, 2},
    {2424, 136, O_BLOCK, 0},
    {2440, 8, O_BLOCK, 0},
    {2440, 56, O_BLOCK, 0},
    {2440, 65, O_PAD_Y, 0},
    {2440, 120, O_SPIKE, 2},
    {2440, 136, O_BLOCK, 0},
    {2456, 8, O_BLOCK, 0},
    {2456, 56, O_BLOCK, 0},
    {2456, 136, O_SPIKE, 1},
    {2472, 8, O_BLOCK, 0},
    {2472, 56, O_BLOCK, 0},
    {2488, 8, O_BLOCK, 0},
    {2488, 56, O_BLOCK, 0},
    {2488, 184, O_BLOCK, 3},
    {2488, 200, O_BLOCK, 3},
    {2488, 216, O_BLOCK, 3},
    {2488, 232, O_BLOCK, 3},
    {2488, 248, O_BLOCK, 3},
    {2488, 264, O_BLOCK, 3},
    {2488, 280, O_BLOCK, 3},
    {2488, 296, O_BLOCK, 3},
    {2488, 312, O_BLOCK, 3},
    {2488, 328, O_BLOCK, 3},
    {2488, 344, O_BLOCK, 3},
    {2488, 360, O_BLOCK, 3},
    {2504, 8, O_BLOCK, 0},
    {2504, 56, O_BLOCK, 0},
    {2504, 184, O_BLOCK, 2},
    {2504, 360, O_BLOCK, 0},
    {2520, 8, O_BLOCK, 0},
    {2520, 56, O_BLOCK, 0},
    {2520, 65, O_PAD_Y, 0},
    {2520, 104, O_P_FLIP, 0},
    {2520, 184, O_BLOCK, 2},
    {2520, 360, O_BLOCK, 0},
    {2536, 8, O_BLOCK, 0},
    {2536, 56, O_BLOCK, 0},
    {2536, 184, O_BLOCK, 2},
    {2536, 360, O_BLOCK, 0},
    {2552, 8, O_BLOCK, 0},
    {2552, 56, O_BLOCK, 0},
    {2552, 184, O_BLOCK, 2},
    {2552, 360, O_BLOCK, 0},
    {2568, 8, O_BLOCK, 0},
    {2568, 72, O_BLOCK, 3},
    {2568, 88, O_BLOCK, 3},
    {2568, 104, O_BLOCK, 3},
    {2568, 120, O_BLOCK, 3},
    {2568, 136, O_BLOCK, 0},
    {2568, 147, O_SSPIKE, 0},
    {2568, 184, O_BLOCK, 2},
    {2568, 360, O_BLOCK, 0},
    {2584, 8, O_BLOCK, 0},
    {2584, 136, O_BLOCK, 1},
    {2584, 147, O_SSPIKE, 0},
    {2584, 184, O_BLOCK, 2},
    {2584, 360, O_BLOCK, 0},
    {2600, 8, O_BLOCK, 0},
    {2600, 120, O_BLOCK, 0},
    {2600, 131, O_SSPIKE, 0},
    {2600, 184, O_BLOCK, 2},
    {2600, 360, O_BLOCK, 0},
    {2616, 8, O_BLOCK, 0},
    {2616, 120, O_BLOCK, 0},
    {2616, 184, O_BLOCK, 2},
    {2616, 360, O_BLOCK, 0},
    {2632, 8, O_BLOCK, 0},
    {2632, 120, O_BLOCK, 0},
    {2632, 173, O_SSPIKE, 2},
    {2632, 184, O_BLOCK, 2},
    {2632, 360, O_BLOCK, 0},
    {2648, 8, O_BLOCK, 0},
    {2648, 120, O_BLOCK, 0},
    {2648, 168, O_SPIKE, 2},
    {2648, 184, O_BLOCK, 2},
    {2648, 360, O_BLOCK, 0},
    {2664, 8, O_BLOCK, 0},
    {2664, 120, O_BLOCK, 0},
    {2664, 184, O_BLOCK, 2},
    {2664, 360, O_BLOCK, 0},
    {2680, 8, O_BLOCK, 0},
    {2680, 120, O_BLOCK, 0},
    {2680, 184, O_BLOCK, 2},
    {2680, 360, O_BLOCK, 0},
    {2696, 8, O_BLOCK, 0},
    {2696, 120, O_BLOCK, 0},
    {2696, 131, O_SSPIKE, 0},
    {2696, 184, O_BLOCK, 2},
    {2696, 360, O_BLOCK, 0},
    {2712, 8, O_BLOCK, 0},
    {2712, 120, O_BLOCK, 0},
    {2712, 184, O_BLOCK, 2},
    {2712, 360, O_BLOCK, 0},
    {2728, 8, O_BLOCK, 0},
    {2728, 120, O_BLOCK, 0},
    {2728, 184, O_BLOCK, 2},
    {2728, 360, O_BLOCK, 0},
    {2744, 8, O_BLOCK, 1},
    {2744, 24, O_BLOCK, 1},
    {2744, 40, O_BLOCK, 1},
    {2744, 56, O_BLOCK, 1},
    {2744, 72, O_BLOCK, 1},
    {2744, 88, O_BLOCK, 1},
    {2744, 104, O_BLOCK, 1},
    {2744, 120, O_BLOCK, 1},
    {2744, 168, O_SPIKE, 2},
    {2744, 184, O_BLOCK, 2},
    {2744, 200, O_BLOCK, 1},
    {2744, 216, O_BLOCK, 1},
    {2744, 232, O_BLOCK, 1},
    {2744, 248, O_BLOCK, 1},
    {2744, 264, O_BLOCK, 1},
    {2744, 280, O_BLOCK, 1},
    {2744, 296, O_BLOCK, 1},
    {2744, 312, O_BLOCK, 1},
    {2744, 328, O_BLOCK, 1},
    {2744, 344, O_BLOCK, 1},
    {2744, 360, O_BLOCK, 1},
    {2760, 152, O_P_NORMAL, 0},
    {2792, 76, O_SLAB, 0},
    {2808, 76, O_SLAB, 0},
    {2824, 76, O_SLAB, 0},
    {2856, 8, O_BLOCK, 3},
    {2856, 24, O_BLOCK, 3},
    {2856, 40, O_BLOCK, 3},
    {2856, 56, O_BLOCK, 3},
    {2856, 72, O_BLOCK, 0},
    {2856, 88, O_SPIKE, 0},
    {2872, 8, O_BLOCK, 1},
    {2872, 24, O_BLOCK, 1},
    {2872, 40, O_BLOCK, 1},
    {2872, 56, O_BLOCK, 1},
    {2872, 72, O_BLOCK, 1},
    {2872, 83, O_SSPIKE, 0},
    {2904, 60, O_SLAB, 0},
    {2920, 60, O_SLAB, 0},
    {2920, 88, O_SPIKE, 2},
    {2920, 104, O_BLOCK, 0},
    {2936, 60, O_SLAB, 0},
    {2936, 88, O_SPIKE, 2},
    {2936, 104, O_BLOCK, 0},
    {2968, 8, O_BLOCK, 0},
    {2968, 24, O_BLOCK, 0},
    {2968, 40, O_SPIKE, 0},
    {3016, 44, O_SLAB, 0},
    {3016, 56, O_SPIKE, 0},
    {3032, 44, O_SLAB, 0},
    {3032, 56, O_SPIKE, 0},
    {3048, 44, O_SLAB, 0},
    {3048, 56, O_SPIKE, 0},
    {3080, 3, O_SSPIKE, 0},
    {3096, 3, O_SSPIKE, 0},
    {3096, 24, O_ORB_Y, 0},
    {3112, 3, O_SSPIKE, 0},
    {3128, 3, O_SSPIKE, 0},
    {3144, 8, O_BLOCK, 3},
    {3144, 24, O_BLOCK, 3},
    {3144, 40, O_BLOCK, 0},
    {3160, 8, O_BLOCK, 0},
    {3160, 40, O_BLOCK, 0},
    {3160, 88, O_SPIKE, 3},
    {3176, 8, O_BLOCK, 0},
    {3176, 40, O_BLOCK, 0},
    {3176, 72, O_SPIKE, 2},
    {3176, 88, O_BLOCK, 0},
    {3192, 8, O_BLOCK, 0},
    {3192, 40, O_BLOCK, 0},
    {3192, 72, O_SPIKE, 2},
    {3192, 88, O_BLOCK, 0},
    {3208, 8, O_BLOCK, 0},
    {3208, 40, O_BLOCK, 0},
    {3208, 88, O_SPIKE, 1},
    {3224, 8, O_BLOCK, 0},
    {3224, 40, O_BLOCK, 0},
    {3240, 8, O_BLOCK, 0},
    {3240, 40, O_BLOCK, 0},
    {3240, 51, O_SSPIKE, 0},
    {3256, 8, O_BLOCK, 0},
    {3256, 40, O_BLOCK, 0},
    {3256, 56, O_SPIKE, 0},
    {3272, 8, O_BLOCK, 0},
    {3272, 40, O_BLOCK, 0},
    {3288, 8, O_BLOCK, 0},
    {3288, 40, O_BLOCK, 0},
    {3304, 8, O_BLOCK, 0},
    {3304, 40, O_BLOCK, 0},
    {3320, 8, O_BLOCK, 0},
    {3320, 40, O_BLOCK, 0},
    {3320, 168, O_BLOCK, 0},
    {3336, 8, O_BLOCK, 0},
    {3336, 40, O_BLOCK, 0},
    {3336, 49, O_PAD_Y, 0},
    {3336, 88, O_P_FLIP, 0},
    {3336, 168, O_BLOCK, 0},
    {3352, 8, O_BLOCK, 0},
    {3352, 40, O_BLOCK, 0},
    {3352, 168, O_BLOCK, 0},
    {3368, 8, O_BLOCK, 0},
    {3368, 40, O_BLOCK, 0},
    {3368, 168, O_BLOCK, 0},
    {3384, 8, O_BLOCK, 0},
    {3384, 40, O_BLOCK, 0},
    {3384, 51, O_SSPIKE, 0},
    {3384, 168, O_BLOCK, 0},
    {3400, 8, O_BLOCK, 0},
    {3400, 40, O_BLOCK, 0},
    {3400, 56, O_SPIKE, 0},
    {3416, 8, O_BLOCK, 0},
    {3416, 40, O_BLOCK, 0},
    {3416, 56, O_SPIKE, 0},
    {3432, 8, O_BLOCK, 0},
    {3432, 40, O_BLOCK, 0},
    {3432, 56, O_SPIKE, 0},
    {3432, 152, O_BLOCK, 0},
    {3448, 8, O_BLOCK, 0},
    {3448, 40, O_BLOCK, 0},
    {3448, 56, O_SPIKE, 0},
    {3448, 152, O_BLOCK, 0},
    {3464, 8, O_BLOCK, 1},
    {3464, 24, O_BLOCK, 1},
    {3464, 40, O_BLOCK, 1},
    {3464, 56, O_SPIKE, 0},
    {3464, 152, O_BLOCK, 0},
    {3480, 152, O_BLOCK, 0},
    {3528, 136, O_BLOCK, 0},
    {3544, 136, O_BLOCK, 0},
    {3560, 136, O_BLOCK, 0},
    {3576, 136, O_BLOCK, 0},
    {3624, 152, O_BLOCK, 0},
    {3640, 152, O_BLOCK, 0},
    {3640, 168, O_BLOCK, 0},
    {3656, 168, O_BLOCK, 0},
    {3663, 8, O_PAD_Y, 3},
    {3663, 24, O_PAD_Y, 3},
    {3663, 40, O_PAD_Y, 3},
    {3663, 56, O_PAD_Y, 3},
    {3672, 8, O_BLOCK, 3},
    {3672, 24, O_BLOCK, 3},
    {3672, 40, O_BLOCK, 3},
    {3672, 56, O_BLOCK, 0},
    {3672, 65, O_PAD_Y, 0},
    {3672, 104, O_P_NORMAL, 0},
    {3672, 168, O_BLOCK, 0},
    {3688, 8, O_BLOCK, 0},
    {3688, 56, O_BLOCK, 0},
    {3688, 65, O_PAD_Y, 0},
    {3688, 168, O_BLOCK, 0},
    {3704, 8, O_BLOCK, 0},
    {3704, 56, O_BLOCK, 0},
    {3704, 65, O_PAD_Y, 0},
    {3720, 8, O_BLOCK, 1},
    {3720, 24, O_BLOCK, 1},
    {3720, 40, O_BLOCK, 1},
    {3720, 56, O_BLOCK, 1},
    {3720, 65, O_PAD_Y, 0},
    {3729, 8, O_PAD_Y, 1},
    {3729, 24, O_PAD_Y, 1},
    {3729, 40, O_PAD_Y, 1},
    {3729, 56, O_PAD_Y, 1},
    {3759, 8, O_PAD_Y, 3},
    {3759, 24, O_PAD_Y, 3},
    {3759, 40, O_PAD_Y, 3},
    {3759, 56, O_PAD_Y, 3},
    {3759, 72, O_PAD_Y, 3},
    {3759, 88, O_PAD_Y, 3},
    {3759, 104, O_PAD_Y, 3},
    {3768, 8, O_BLOCK, 3},
    {3768, 24, O_BLOCK, 3},
    {3768, 40, O_BLOCK, 3},
    {3768, 56, O_BLOCK, 3},
    {3768, 72, O_BLOCK, 3},
    {3768, 88, O_BLOCK, 3},
    {3768, 104, O_BLOCK, 0},
    {3768, 113, O_PAD_Y, 0},
    {3784, 8, O_BLOCK, 0},
    {3784, 104, O_BLOCK, 0},
    {3784, 113, O_PAD_Y, 0},
    {3800, 8, O_BLOCK, 0},
    {3800, 104, O_BLOCK, 0},
    {3800, 113, O_PAD_Y, 0},
    {3816, 8, O_BLOCK, 1},
    {3816, 24, O_BLOCK, 1},
    {3816, 40, O_BLOCK, 1},
    {3816, 56, O_BLOCK, 1},
    {3816, 72, O_BLOCK, 1},
    {3816, 88, O_BLOCK, 1},
    {3816, 104, O_BLOCK, 1},
    {3816, 113, O_PAD_Y, 0},
    {3825, 8, O_PAD_Y, 1},
    {3825, 24, O_PAD_Y, 1},
    {3825, 40, O_PAD_Y, 1},
    {3825, 56, O_PAD_Y, 1},
    {3825, 72, O_PAD_Y, 1},
    {3825, 88, O_PAD_Y, 1},
    {3825, 104, O_PAD_Y, 1},
    {3855, 8, O_PAD_Y, 3},
    {3855, 24, O_PAD_Y, 3},
    {3855, 40, O_PAD_Y, 3},
    {3855, 56, O_PAD_Y, 3},
    {3855, 72, O_PAD_Y, 3},
    {3855, 88, O_PAD_Y, 3},
    {3855, 104, O_PAD_Y, 3},
    {3855, 120, O_PAD_Y, 3},
    {3855, 136, O_PAD_Y, 3},
    {3855, 152, O_PAD_Y, 3},
    {3864, 8, O_BLOCK, 3},
    {3864, 24, O_BLOCK, 3},
    {3864, 40, O_BLOCK, 3},
    {3864, 56, O_BLOCK, 3},
    {3864, 72, O_BLOCK, 3},
    {3864, 88, O_BLOCK, 3},
    {3864, 104, O_BLOCK, 3},
    {3864, 120, O_BLOCK, 3},
    {3864, 136, O_BLOCK, 3},
    {3864, 152, O_BLOCK, 0},
    {3864, 161, O_PAD_Y, 0},
    {3880, 8, O_BLOCK, 0},
    {3880, 152, O_BLOCK, 0},
    {3880, 161, O_PAD_Y, 0},
    {3896, 8, O_BLOCK, 0},
    {3896, 152, O_BLOCK, 0},
    {3896, 161, O_PAD_Y, 0},
    {3912, 8, O_BLOCK, 0},
    {3912, 104, O_BLOCK, 1},
    {3912, 120, O_BLOCK, 1},
    {3912, 136, O_BLOCK, 1},
    {3912, 152, O_BLOCK, 1},
    {3912, 161, O_PAD_Y, 0},
    {3921, 104, O_PAD_Y, 1},
    {3921, 120, O_PAD_Y, 1},
    {3921, 136, O_PAD_Y, 1},
    {3921, 152, O_PAD_Y, 1},
    {3928, 8, O_BLOCK, 0},
    {3928, 88, O_BLOCK, 0},
    {3944, 8, O_BLOCK, 0},
    {3944, 88, O_BLOCK, 0},
    {3944, 184, O_ORB_Y, 0},
    {3960, 8, O_BLOCK, 0},
    {3960, 88, O_BLOCK, 0},
    {3976, 8, O_BLOCK, 0},
    {3976, 88, O_BLOCK, 0},
    {3992, 8, O_BLOCK, 0},
    {3992, 88, O_BLOCK, 0},
    {4008, 8, O_BLOCK, 0},
    {4008, 88, O_BLOCK, 0},
    {4008, 184, O_P_SHIP, 0},
    {4024, 8, O_BLOCK, 0},
    {4024, 88, O_BLOCK, 0},
    {4040, 8, O_BLOCK, 0},
    {4040, 88, O_BLOCK, 0},
    {4040, 264, O_BLOCK, 3},
    {4040, 280, O_BLOCK, 3},
    {4040, 296, O_BLOCK, 3},
    {4040, 312, O_BLOCK, 3},
    {4040, 328, O_BLOCK, 3},
    {4040, 344, O_BLOCK, 3},
    {4040, 360, O_BLOCK, 3},
    {4040, 376, O_BLOCK, 3},
    {4040, 392, O_BLOCK, 3},
    {4040, 408, O_BLOCK, 3},
    {4040, 424, O_BLOCK, 3},
    {4040, 440, O_BLOCK, 3},
    {4040, 456, O_BLOCK, 3},
    {4040, 472, O_BLOCK, 3},
    {4040, 488, O_BLOCK, 3},
    {4056, 8, O_BLOCK, 0},
    {4056, 88, O_BLOCK, 0},
    {4056, 264, O_BLOCK, 2},
    {4056, 408, O_BLOCK, 0},
    {4072, 8, O_BLOCK, 0},
    {4072, 88, O_BLOCK, 0},
    {4072, 264, O_BLOCK, 2},
    {4072, 408, O_BLOCK, 0},
    {4088, 8, O_BLOCK, 0},
    {4088, 88, O_BLOCK, 0},
    {4088, 264, O_BLOCK, 2},
    {4088, 408, O_BLOCK, 0},
    {4104, 8, O_BLOCK, 0},
    {4104, 88, O_BLOCK, 0},
    {4104, 264, O_BLOCK, 2},
    {4104, 408, O_BLOCK, 0},
    {4120, 8, O_BLOCK, 0},
    {4120, 88, O_BLOCK, 0},
    {4120, 264, O_BLOCK, 2},
    {4120, 408, O_BLOCK, 0},
    {4136, 8, O_BLOCK, 0},
    {4136, 88, O_BLOCK, 0},
    {4136, 264, O_BLOCK, 2},
    {4136, 408, O_BLOCK, 0},
    {4152, 8, O_BLOCK, 0},
    {4152, 88, O_BLOCK, 0},
    {4152, 264, O_BLOCK, 2},
    {4152, 408, O_BLOCK, 0},
    {4168, 8, O_BLOCK, 0},
    {4168, 88, O_BLOCK, 0},
    {4168, 264, O_BLOCK, 2},
    {4168, 408, O_BLOCK, 0},
    {4184, 8, O_BLOCK, 0},
    {4184, 88, O_BLOCK, 0},
    {4184, 264, O_BLOCK, 2},
    {4184, 408, O_BLOCK, 0},
    {4200, 8, O_BLOCK, 0},
    {4200, 88, O_BLOCK, 0},
    {4200, 264, O_BLOCK, 2},
    {4200, 408, O_BLOCK, 0},
    {4216, 8, O_BLOCK, 0},
    {4216, 88, O_BLOCK, 0},
    {4216, 264, O_BLOCK, 2},
    {4216, 408, O_BLOCK, 0},
    {4232, 8, O_BLOCK, 0},
    {4232, 88, O_BLOCK, 0},
    {4232, 264, O_BLOCK, 2},
    {4232, 408, O_BLOCK, 0},
    {4248, 8, O_BLOCK, 0},
    {4248, 88, O_BLOCK, 0},
    {4248, 264, O_BLOCK, 2},
    {4248, 408, O_BLOCK, 0},
    {4264, 8, O_BLOCK, 0},
    {4264, 88, O_BLOCK, 0},
    {4264, 264, O_BLOCK, 2},
    {4264, 408, O_BLOCK, 0},
    {4280, 8, O_BLOCK, 0},
    {4280, 88, O_BLOCK, 0},
    {4280, 264, O_BLOCK, 2},
    {4280, 408, O_BLOCK, 0},
    {4296, 8, O_BLOCK, 0},
    {4296, 104, O_BLOCK, 0},
    {4296, 120, O_BLOCK, 0},
    {4296, 136, O_BLOCK, 0},
    {4296, 152, O_SPIKE, 0},
    {4296, 184, O_P_FLIP, 0},
    {4296, 216, O_SPIKE, 2},
    {4296, 232, O_BLOCK, 0},
    {4296, 248, O_BLOCK, 0},
    {4296, 408, O_BLOCK, 0},
    {4312, 8, O_BLOCK, 0},
    {4312, 88, O_BLOCK, 0},
    {4312, 264, O_BLOCK, 2},
    {4312, 408, O_BLOCK, 0},
    {4328, 8, O_BLOCK, 0},
    {4328, 88, O_BLOCK, 0},
    {4328, 264, O_BLOCK, 2},
    {4328, 408, O_BLOCK, 0},
    {4344, 8, O_BLOCK, 0},
    {4344, 88, O_BLOCK, 0},
    {4344, 264, O_BLOCK, 2},
    {4344, 408, O_BLOCK, 0},
    {4360, 8, O_BLOCK, 0},
    {4360, 88, O_BLOCK, 0},
    {4360, 264, O_BLOCK, 2},
    {4360, 408, O_BLOCK, 0},
    {4376, 8, O_BLOCK, 0},
    {4376, 88, O_BLOCK, 0},
    {4376, 264, O_BLOCK, 2},
    {4376, 408, O_BLOCK, 0},
    {4392, 8, O_BLOCK, 0},
    {4392, 88, O_BLOCK, 0},
    {4392, 264, O_BLOCK, 2},
    {4392, 408, O_BLOCK, 0},
    {4408, 8, O_BLOCK, 0},
    {4408, 88, O_BLOCK, 0},
    {4408, 264, O_BLOCK, 2},
    {4408, 408, O_BLOCK, 0},
    {4424, 8, O_BLOCK, 0},
    {4424, 88, O_BLOCK, 0},
    {4424, 264, O_BLOCK, 2},
    {4424, 408, O_BLOCK, 0},
    {4440, 8, O_BLOCK, 0},
    {4440, 88, O_BLOCK, 0},
    {4440, 264, O_BLOCK, 2},
    {4440, 408, O_BLOCK, 0},
    {4456, 8, O_BLOCK, 0},
    {4456, 24, O_BLOCK, 0},
    {4456, 40, O_BLOCK, 0},
    {4456, 56, O_BLOCK, 0},
    {4456, 72, O_BLOCK, 0},
    {4456, 88, O_BLOCK, 0},
    {4456, 264, O_BLOCK, 2},
    {4456, 280, O_BLOCK, 0},
    {4456, 296, O_BLOCK, 0},
    {4456, 312, O_BLOCK, 0},
    {4456, 328, O_BLOCK, 0},
    {4456, 344, O_BLOCK, 0},
    {4456, 360, O_BLOCK, 0},
    {4456, 376, O_BLOCK, 0},
    {4456, 392, O_BLOCK, 0},
    {4456, 408, O_BLOCK, 0},
    {4552, 104, O_BLOCK, 2},
    {4552, 120, O_BLOCK, 2},
    {4552, 136, O_BLOCK, 2},
    {4552, 152, O_BLOCK, 2},
    {4552, 168, O_SPIKE, 0},
    {4552, 200, O_P_NORMAL, 0},
    {4552, 232, O_SPIKE, 2},
    {4552, 248, O_BLOCK, 2},
    {4616, 24, O_BLOCK, 0},
    {4792, 104, O_BLOCK, 2},
    {4792, 120, O_BLOCK, 2},
    {4792, 136, O_SPIKE, 0},
    {4792, 168, O_P_FLIP, 0},
    {4792, 200, O_SPIKE, 2},
    {4792, 216, O_BLOCK, 2},
    {4792, 232, O_BLOCK, 2},
    {4792, 248, O_BLOCK, 2},
    {4920, 8, O_BLOCK, 0},
    {5016, 136, O_P_NORMAL, 0},
    {5016, 232, O_P_NORMAL, 0},
    {5168, 240, O_COIN, 1},
    {5272, 104, O_BLOCK, 0},
    {5272, 120, O_BLOCK, 0},
    {5272, 136, O_BLOCK, 0},
    {5272, 152, O_SPIKE, 0},
    {5272, 184, O_P_FLIP, 0},
    {5272, 216, O_SPIKE, 2},
    {5272, 232, O_BLOCK, 0},
    {5272, 248, O_BLOCK, 0},
    {5288, 99, O_SSPIKE, 0},
    {5288, 253, O_SSPIKE, 2},
    {5304, 99, O_SSPIKE, 0},
    {5304, 253, O_SSPIKE, 2},
    {5320, 99, O_SSPIKE, 0},
    {5320, 253, O_SSPIKE, 2},
    {5336, 99, O_SSPIKE, 0},
    {5336, 253, O_SSPIKE, 2},
    {5352, 99, O_SSPIKE, 0},
    {5352, 200, O_SPIKE, 3},
    {5352, 216, O_SPIKE, 3},
    {5352, 253, O_SSPIKE, 2},
    {5368, 99, O_SSPIKE, 0},
    {5368, 184, O_SPIKE, 2},
    {5368, 200, O_BLOCK, 3},
    {5368, 216, O_BLOCK, 0},
    {5368, 232, O_SPIKE, 0},
    {5368, 253, O_SSPIKE, 2},
    {5384, 99, O_SSPIKE, 0},
    {5384, 184, O_SPIKE, 2},
    {5384, 200, O_BLOCK, 2},
    {5384, 216, O_BLOCK, 1},
    {5384, 232, O_SPIKE, 0},
    {5384, 253, O_SSPIKE, 2},
    {5400, 99, O_SSPIKE, 0},
    {5400, 200, O_SPIKE, 1},
    {5400, 216, O_SPIKE, 1},
    {5400, 253, O_SSPIKE, 2},
    {5416, 99, O_SSPIKE, 0},
    {5416, 253, O_SSPIKE, 2},
    {5432, 99, O_SSPIKE, 0},
    {5432, 253, O_SSPIKE, 2},
    {5448, 99, O_SSPIKE, 0},
    {5448, 136, O_SPIKE, 3},
    {5448, 152, O_SPIKE, 3},
    {5448, 253, O_SSPIKE, 2},
    {5464, 99, O_SSPIKE, 0},
    {5464, 120, O_SPIKE, 2},
    {5464, 136, O_BLOCK, 3},
    {5464, 152, O_BLOCK, 0},
    {5464, 168, O_SPIKE, 0},
    {5464, 253, O_SSPIKE, 2},
    {5480, 99, O_SSPIKE, 0},
    {5480, 120, O_SPIKE, 2},
    {5480, 136, O_BLOCK, 2},
    {5480, 152, O_BLOCK, 1},
    {5480, 163, O_SSPIKE, 0},
    {5480, 253, O_SSPIKE, 2},
    {5496, 99, O_SSPIKE, 0},
    {5496, 136, O_SPIKE, 1},
    {5496, 152, O_SPIKE, 1},
    {5496, 216, O_SPIKE, 3},
    {5496, 232, O_SPIKE, 3},
    {5496, 253, O_SSPIKE, 2},
    {5512, 99, O_SSPIKE, 0},
    {5512, 205, O_SSPIKE, 2},
    {5512, 216, O_BLOCK, 3},
    {5512, 232, O_BLOCK, 0},
    {5512, 243, O_SSPIKE, 0},
    {5512, 253, O_SSPIKE, 2},
    {5528, 99, O_SSPIKE, 0},
    {5528, 200, O_SPIKE, 2},
    {5528, 216, O_BLOCK, 2},
    {5528, 232, O_BLOCK, 1},
    {5528, 243, O_SSPIKE, 0},
    {5528, 253, O_SSPIKE, 2},
    {5544, 99, O_SSPIKE, 0},
    {5544, 216, O_SPIKE, 1},
    {5544, 232, O_SPIKE, 1},
    {5544, 253, O_SSPIKE, 2},
    {5560, 104, O_SPIKE, 0},
    {5560, 136, O_P_NORMAL, 0},
    {5560, 168, O_SPIKE, 2},
    {5560, 184, O_BLOCK, 0},
    {5560, 200, O_BLOCK, 0},
    {5560, 216, O_BLOCK, 0},
    {5560, 232, O_BLOCK, 0},
    {5560, 248, O_BLOCK, 0},
    {5576, 99, O_SSPIKE, 0},
    {5576, 253, O_SSPIKE, 2},
    {5592, 99, O_SSPIKE, 0},
    {5592, 253, O_SSPIKE, 2},
    {5608, 99, O_SSPIKE, 0},
    {5608, 253, O_SSPIKE, 2},
    {5624, 99, O_SSPIKE, 0},
    {5624, 136, O_SPIKE, 3},
    {5624, 253, O_SSPIKE, 2},
    {5640, 99, O_SSPIKE, 0},
    {5640, 120, O_SPIKE, 2},
    {5640, 136, O_BLOCK, 0},
    {5640, 152, O_SPIKE, 0},
    {5640, 253, O_SSPIKE, 2},
    {5656, 8, O_BLOCK, 0},
    {5656, 24, O_BLOCK, 0},
    {5656, 40, O_BLOCK, 0},
    {5656, 56, O_BLOCK, 0},
    {5656, 72, O_BLOCK, 0},
    {5656, 88, O_BLOCK, 0},
    {5656, 99, O_SSPIKE, 0},
    {5656, 136, O_SPIKE, 1},
    {5656, 253, O_SSPIKE, 2},
    {5656, 264, O_BLOCK, 2},
    {5656, 280, O_BLOCK, 0},
    {5656, 296, O_BLOCK, 0},
    {5656, 312, O_BLOCK, 0},
    {5656, 328, O_BLOCK, 0},
    {5656, 344, O_BLOCK, 0},
    {5656, 360, O_BLOCK, 0},
    {5656, 376, O_BLOCK, 0},
    {5656, 392, O_BLOCK, 0},
    {5672, 8, O_BLOCK, 0},
    {5672, 88, O_BLOCK, 0},
    {5672, 99, O_SSPIKE, 0},
    {5672, 200, O_SPIKE, 3},
    {5672, 253, O_SSPIKE, 2},
    {5672, 264, O_BLOCK, 2},
    {5672, 392, O_BLOCK, 0},
    {5688, 8, O_BLOCK, 0},
    {5688, 88, O_BLOCK, 0},
    {5688, 99, O_SSPIKE, 0},
    {5688, 184, O_SPIKE, 2},
    {5688, 200, O_BLOCK, 0},
    {5688, 216, O_SPIKE, 0},
    {5688, 253, O_SSPIKE, 2},
    {5688, 264, O_BLOCK, 2},
    {5688, 392, O_BLOCK, 0},
    {5704, 8, O_BLOCK, 0},
    {5704, 88, O_BLOCK, 0},
    {5704, 99, O_SSPIKE, 0},
    {5704, 200, O_SPIKE, 1},
    {5704, 253, O_SSPIKE, 2},
    {5704, 264, O_BLOCK, 2},
    {5704, 392, O_BLOCK, 0},
    {5720, 8, O_BLOCK, 0},
    {5720, 88, O_BLOCK, 0},
    {5720, 99, O_SSPIKE, 0},
    {5720, 253, O_SSPIKE, 2},
    {5720, 264, O_BLOCK, 2},
    {5720, 392, O_BLOCK, 0},
    {5736, 8, O_BLOCK, 0},
    {5736, 88, O_BLOCK, 0},
    {5736, 99, O_SSPIKE, 0},
    {5736, 253, O_SSPIKE, 2},
    {5736, 264, O_BLOCK, 2},
    {5736, 392, O_BLOCK, 0},
    {5752, 8, O_BLOCK, 0},
    {5752, 88, O_BLOCK, 0},
    {5752, 99, O_SSPIKE, 0},
    {5752, 136, O_SPIKE, 3},
    {5752, 216, O_SPIKE, 3},
    {5752, 253, O_SSPIKE, 2},
    {5752, 264, O_BLOCK, 2},
    {5752, 392, O_BLOCK, 0},
    {5768, 8, O_BLOCK, 0},
    {5768, 88, O_BLOCK, 0},
    {5768, 99, O_SSPIKE, 0},
    {5768, 120, O_SPIKE, 2},
    {5768, 136, O_BLOCK, 0},
    {5768, 152, O_SPIKE, 0},
    {5768, 200, O_SPIKE, 2},
    {5768, 216, O_BLOCK, 0},
    {5768, 232, O_SPIKE, 0},
    {5768, 253, O_SSPIKE, 2},
    {5768, 264, O_BLOCK, 2},
    {5768, 392, O_BLOCK, 0},
    {5784, 8, O_BLOCK, 0},
    {5784, 88, O_BLOCK, 0},
    {5784, 99, O_SSPIKE, 0},
    {5784, 136, O_SPIKE, 1},
    {5784, 216, O_SPIKE, 1},
    {5784, 253, O_SSPIKE, 2},
    {5784, 264, O_BLOCK, 2},
    {5784, 392, O_BLOCK, 0},
    {5800, 8, O_BLOCK, 0},
    {5800, 24, O_BLOCK, 0},
    {5800, 56, O_BLOCK, 0},
    {5800, 88, O_BLOCK, 0},
    {5800, 99, O_SSPIKE, 0},
    {5800, 253, O_SSPIKE, 2},
    {5800, 264, O_BLOCK, 2},
    {5800, 280, O_BLOCK, 0},
    {5800, 312, O_BLOCK, 0},
    {5800, 344, O_BLOCK, 0},
    {5800, 376, O_BLOCK, 0},
    {5800, 392, O_BLOCK, 0},
    {5816, 8, O_BLOCK, 0},
    {5816, 40, O_BLOCK, 0},
    {5816, 72, O_BLOCK, 0},
    {5816, 104, O_BLOCK, 0},
    {5816, 136, O_BLOCK, 0},
    {5816, 144, O_SPIKE, 0},
    {5816, 176, O_P_CUBE, 0},
    {5816, 176, O_P_MINI, 0},
    {5816, 208, O_SPIKE, 2},
    {5816, 232, O_BLOCK, 0},
    {5816, 264, O_BLOCK, 0},
    {5816, 296, O_BLOCK, 0},
    {5816, 328, O_BLOCK, 0},
    {5816, 360, O_BLOCK, 0},
    {5816, 392, O_BLOCK, 0},
    {5832, 108, O_SLAB, 0},
    {5832, 115, O_SSPIKE, 0},
    {5848, 24, O_BLOCK, 0},
    {5848, 40, O_BLOCK, 0},
    {5848, 56, O_BLOCK, 0},
    {5848, 72, O_BLOCK, 0},
    {5848, 88, O_BLOCK, 0},
    {5848, 104, O_BLOCK, 0},
    {5864, 108, O_SLAB, 0},
    {5880, 8, O_BLOCK, 3},
    {5880, 24, O_BLOCK, 3},
    {5880, 40, O_BLOCK, 3},
    {5880, 56, O_BLOCK, 3},
    {5880, 72, O_BLOCK, 3},
    {5880, 88, O_BLOCK, 3},
    {5880, 104, O_BLOCK, 0},
    {5880, 113, O_PAD_Y, 0},
    {5896, 8, O_BLOCK, 1},
    {5896, 24, O_BLOCK, 1},
    {5896, 40, O_BLOCK, 1},
    {5896, 56, O_BLOCK, 1},
    {5896, 72, O_BLOCK, 1},
    {5896, 88, O_BLOCK, 1},
    {5896, 104, O_BLOCK, 0},
    {5896, 113, O_PAD_Y, 0},
    {5928, 152, O_ORB_Y, 0},
    {5992, 296, O_BLOCK, 0},
    {6008, 8, O_BLOCK, 0},
    {6008, 24, O_BLOCK, 0},
    {6008, 40, O_BLOCK, 0},
    {6008, 56, O_BLOCK, 0},
    {6008, 72, O_BLOCK, 0},
    {6008, 88, O_BLOCK, 0},
    {6008, 97, O_PAD_P, 0},
    {6008, 136, O_P_BIG, 0},
    {6008, 136, O_P_UFO, 0},
    {6008, 175, O_PAD_P, 2},
    {6008, 184, O_BLOCK, 0},
    {6008, 200, O_BLOCK, 0},
    {6008, 216, O_BLOCK, 0},
    {6008, 232, O_BLOCK, 0},
    {6008, 248, O_BLOCK, 0},
    {6008, 264, O_BLOCK, 0},
    {6008, 280, O_BLOCK, 0},
    {6024, 8, O_BLOCK, 0},
    {6024, 40, O_BLOCK, 0},
    {6024, 51, O_SSPIKE, 0},
    {6024, 205, O_SSPIKE, 2},
    {6024, 216, O_BLOCK, 2},
    {6024, 280, O_BLOCK, 0},
    {6040, 8, O_BLOCK, 0},
    {6040, 40, O_BLOCK, 0},
    {6040, 51, O_SSPIKE, 0},
    {6040, 205, O_SSPIKE, 2},
    {6040, 216, O_BLOCK, 2},
    {6040, 280, O_BLOCK, 0},
    {6056, 8, O_BLOCK, 0},
    {6056, 40, O_BLOCK, 0},
    {6056, 51, O_SSPIKE, 0},
    {6056, 205, O_SSPIKE, 2},
    {6056, 216, O_BLOCK, 2},
    {6056, 280, O_BLOCK, 0},
    {6072, 8, O_BLOCK, 0},
    {6072, 40, O_BLOCK, 0},
    {6072, 51, O_SSPIKE, 0},
    {6072, 205, O_SSPIKE, 2},
    {6072, 216, O_BLOCK, 2},
    {6072, 280, O_BLOCK, 0},
    {6088, 8, O_BLOCK, 0},
    {6088, 40, O_BLOCK, 0},
    {6088, 51, O_SSPIKE, 0},
    {6088, 205, O_SSPIKE, 2},
    {6088, 216, O_BLOCK, 2},
    {6088, 296, O_BLOCK, 0},
    {6104, 8, O_BLOCK, 0},
    {6104, 40, O_BLOCK, 0},
    {6104, 51, O_SSPIKE, 0},
    {6104, 77, O_SSPIKE, 2},
    {6104, 88, O_BLOCK, 3},
    {6104, 99, O_SSPIKE, 0},
    {6104, 157, O_SSPIKE, 2},
    {6104, 168, O_BLOCK, 3},
    {6104, 184, O_BLOCK, 3},
    {6104, 200, O_BLOCK, 0},
    {6104, 280, O_BLOCK, 0},
    {6120, 8, O_BLOCK, 0},
    {6120, 40, O_BLOCK, 0},
    {6120, 51, O_SSPIKE, 0},
    {6120, 77, O_SSPIKE, 2},
    {6120, 88, O_BLOCK, 1},
    {6120, 99, O_SSPIKE, 0},
    {6120, 157, O_SSPIKE, 2},
    {6120, 168, O_BLOCK, 2},
    {6120, 184, O_ORB_R, 0},
    {6120, 280, O_BLOCK, 0},
    {6136, 8, O_BLOCK, 0},
    {6136, 40, O_BLOCK, 0},
    {6136, 51, O_SSPIKE, 0},
    {6136, 77, O_SSPIKE, 2},
    {6136, 88, O_BLOCK, 1},
    {6136, 99, O_SSPIKE, 0},
    {6136, 157, O_SSPIKE, 2},
    {6136, 168, O_BLOCK, 2},
    {6136, 184, O_BLOCK, 1},
    {6136, 200, O_BLOCK, 1},
    {6136, 280, O_BLOCK, 0},
    {6152, 8, O_BLOCK, 0},
    {6152, 40, O_BLOCK, 0},
    {6152, 51, O_SSPIKE, 0},
    {6152, 205, O_SSPIKE, 2},
    {6152, 216, O_BLOCK, 2},
    {6152, 280, O_BLOCK, 0},
    {6168, 8, O_BLOCK, 0},
    {6168, 40, O_BLOCK, 0},
    {6168, 51, O_SSPIKE, 0},
    {6168, 205, O_SSPIKE, 2},
    {6168, 216, O_BLOCK, 2},
    {6168, 296, O_BLOCK, 0},
    {6184, 8, O_BLOCK, 0},
    {6184, 40, O_BLOCK, 0},
    {6184, 51, O_SSPIKE, 0},
    {6184, 205, O_SSPIKE, 2},
    {6184, 216, O_BLOCK, 2},
    {6184, 280, O_BLOCK, 0},
    {6200, 8, O_BLOCK, 0},
    {6200, 40, O_BLOCK, 0},
    {6200, 51, O_SSPIKE, 0},
    {6200, 205, O_SSPIKE, 2},
    {6200, 216, O_BLOCK, 2},
    {6200, 280, O_BLOCK, 0},
    {6216, 8, O_BLOCK, 0},
    {6216, 40, O_BLOCK, 0},
    {6216, 51, O_SSPIKE, 0},
    {6216, 205, O_SSPIKE, 2},
    {6216, 216, O_BLOCK, 2},
    {6216, 280, O_BLOCK, 0},
    {6232, 8, O_BLOCK, 0},
    {6232, 40, O_BLOCK, 0},
    {6232, 51, O_SSPIKE, 0},
    {6232, 72, O_BLOCK, 2},
    {6232, 88, O_BLOCK, 3},
    {6232, 104, O_BLOCK, 3},
    {6232, 114, O_SSPIKE, 0},
    {6232, 172, O_SSPIKE, 2},
    {6232, 184, O_BLOCK, 3},
    {6232, 194, O_SSPIKE, 0},
    {6232, 205, O_SSPIKE, 2},
    {6232, 216, O_BLOCK, 2},
    {6232, 280, O_BLOCK, 0},
    {6248, 8, O_BLOCK, 0},
    {6248, 40, O_BLOCK, 0},
    {6248, 51, O_SSPIKE, 0},
    {6248, 72, O_BLOCK, 2},
    {6248, 87, O_ORB_R, 0},
    {6248, 104, O_BLOCK, 0},
    {6248, 114, O_SSPIKE, 0},
    {6248, 172, O_SSPIKE, 2},
    {6248, 184, O_BLOCK, 1},
    {6248, 194, O_SSPIKE, 0},
    {6248, 205, O_SSPIKE, 2},
    {6248, 216, O_BLOCK, 2},
    {6248, 296, O_BLOCK, 0},
    {6264, 8, O_BLOCK, 0},
    {6264, 40, O_BLOCK, 0},
    {6264, 51, O_SSPIKE, 0},
    {6264, 72, O_BLOCK, 1},
    {6264, 88, O_BLOCK, 1},
    {6264, 104, O_BLOCK, 0},
    {6264, 114, O_SSPIKE, 0},
    {6264, 172, O_SSPIKE, 2},
    {6264, 184, O_BLOCK, 1},
    {6264, 194, O_SSPIKE, 0},
    {6264, 205, O_SSPIKE, 2},
    {6264, 216, O_BLOCK, 2},
    {6264, 280, O_BLOCK, 0},
    {6280, 8, O_BLOCK, 0},
    {6280, 40, O_BLOCK, 0},
    {6280, 51, O_SSPIKE, 0},
    {6280, 144, O_P_MINI, 0},
    {6280, 205, O_SSPIKE, 2},
    {6280, 216, O_BLOCK, 2},
    {6280, 280, O_BLOCK, 0},
    {6296, 8, O_BLOCK, 0},
    {6296, 40, O_BLOCK, 0},
    {6296, 51, O_SSPIKE, 0},
    {6296, 205, O_SSPIKE, 2},
    {6296, 216, O_BLOCK, 2},
    {6296, 280, O_BLOCK, 0},
    {6312, 8, O_BLOCK, 0},
    {6312, 40, O_BLOCK, 0},
    {6312, 51, O_SSPIKE, 0},
    {6312, 205, O_SSPIKE, 2},
    {6312, 216, O_BLOCK, 2},
    {6312, 280, O_BLOCK, 0},
    {6328, 8, O_BLOCK, 0},
    {6328, 40, O_BLOCK, 0},
    {6328, 51, O_SSPIKE, 0},
    {6328, 205, O_SSPIKE, 2},
    {6328, 216, O_BLOCK, 2},
    {6328, 264, O_BLOCK, 0},
    {6328, 280, O_BLOCK, 0},
    {6328, 296, O_BLOCK, 0},
    {6344, 8, O_BLOCK, 0},
    {6344, 24, O_BLOCK, 0},
    {6344, 40, O_BLOCK, 0},
    {6344, 56, O_BLOCK, 0},
    {6344, 72, O_BLOCK, 0},
    {6344, 88, O_BLOCK, 0},
    {6344, 99, O_SSPIKE, 0},
    {6344, 157, O_SSPIKE, 2},
    {6344, 168, O_BLOCK, 0},
    {6344, 184, O_BLOCK, 0},
    {6344, 200, O_BLOCK, 0},
    {6344, 216, O_BLOCK, 0},
    {6344, 232, O_BLOCK, 0},
    {6344, 248, O_BLOCK, 0},
    {6360, 51, O_SSPIKE, 0},
    {6360, 205, O_SSPIKE, 2},
    {6376, 51, O_SSPIKE, 0},
    {6376, 205, O_SSPIKE, 2},
    {6392, 51, O_SSPIKE, 0},
    {6392, 205, O_SSPIKE, 2},
    {6397, 168, O_SSPIKE, 3},
    {6408, 51, O_SSPIKE, 0},
    {6408, 157, O_SSPIKE, 2},
    {6408, 168, O_BLOCK, 0},
    {6408, 179, O_SSPIKE, 0},
    {6408, 205, O_SSPIKE, 2},
    {6413, 72, O_SSPIKE, 3},
    {6419, 168, O_SSPIKE, 1},
    {6424, 51, O_SSPIKE, 0},
    {6424, 61, O_SSPIKE, 2},
    {6424, 72, O_BLOCK, 0},
    {6424, 83, O_SSPIKE, 0},
    {6424, 205, O_SSPIKE, 2},
    {6435, 72, O_SSPIKE, 1},
    {6440, 51, O_SSPIKE, 0},
    {6440, 205, O_SSPIKE, 2},
    {6456, 51, O_SSPIKE, 0},
    {6456, 205, O_SSPIKE, 2},
    {6472, 51, O_SSPIKE, 0},
    {6472, 205, O_SSPIKE, 2},
    {6477, 104, O_SSPIKE, 3},
    {6488, 51, O_SSPIKE, 0},
    {6488, 93, O_SSPIKE, 2},
    {6488, 104, O_BLOCK, 0},
    {6488, 115, O_SSPIKE, 0},
    {6488, 205, O_SSPIKE, 2},
    {6493, 184, O_SSPIKE, 3},
    {6499, 104, O_SSPIKE, 1},
    {6504, 51, O_SSPIKE, 0},
    {6504, 173, O_SSPIKE, 2},
    {6504, 184, O_BLOCK, 0},
    {6504, 195, O_SSPIKE, 0},
    {6504, 205, O_SSPIKE, 2},
    {6515, 184, O_SSPIKE, 1},
    {6520, 51, O_SSPIKE, 0},
    {6520, 205, O_SSPIKE, 2},
    {6536, 51, O_SSPIKE, 0},
    {6536, 205, O_SSPIKE, 2},
    {6552, 8, O_BLOCK, 0},
    {6552, 24, O_BLOCK, 0},
    {6552, 40, O_BLOCK, 0},
    {6552, 56, O_BLOCK, 0},
    {6552, 72, O_BLOCK, 0},
    {6552, 88, O_BLOCK, 0},
    {6552, 104, O_SPIKE, 0},
    {6552, 136, O_P_BIG, 0},
    {6552, 168, O_SPIKE, 2},
    {6552, 184, O_BLOCK, 0},
    {6552, 200, O_BLOCK, 0},
    {6568, 8, O_BLOCK, 0},
    {6568, 40, O_BLOCK, 0},
    {6568, 216, O_BLOCK, 2},
    {6568, 232, O_BLOCK, 0},
    {6568, 248, O_BLOCK, 0},
    {6568, 264, O_BLOCK, 0},
    {6568, 280, O_BLOCK, 0},
    {6568, 296, O_BLOCK, 0},
    {6568, 312, O_BLOCK, 0},
    {6584, 8, O_BLOCK, 0},
    {6584, 40, O_BLOCK, 0},
    {6584, 216, O_BLOCK, 2},
    {6584, 312, O_BLOCK, 0},
    {6600, 8, O_BLOCK, 0},
    {6600, 40, O_BLOCK, 0},
    {6600, 216, O_BLOCK, 2},
    {6600, 312, O_BLOCK, 0},
    {6616, 8, O_BLOCK, 0},
    {6616, 40, O_BLOCK, 0},
    {6616, 216, O_BLOCK, 2},
    {6616, 312, O_BLOCK, 0},
    {6632, 8, O_BLOCK, 0},
    {6632, 40, O_BLOCK, 0},
    {6632, 216, O_BLOCK, 2},
    {6632, 312, O_BLOCK, 0},
    {6648, 8, O_BLOCK, 0},
    {6648, 40, O_BLOCK, 0},
    {6648, 216, O_BLOCK, 2},
    {6648, 312, O_BLOCK, 0},
    {6664, 8, O_BLOCK, 0},
    {6664, 40, O_BLOCK, 0},
    {6664, 216, O_BLOCK, 2},
    {6664, 312, O_BLOCK, 0},
    {6680, 8, O_BLOCK, 0},
    {6680, 40, O_BLOCK, 0},
    {6680, 136, O_P_FLIP, 0},
    {6680, 216, O_BLOCK, 2},
    {6680, 312, O_BLOCK, 0},
    {6696, 8, O_BLOCK, 0},
    {6696, 40, O_BLOCK, 0},
    {6696, 216, O_BLOCK, 2},
    {6696, 312, O_BLOCK, 0},
    {6712, 8, O_BLOCK, 0},
    {6712, 40, O_BLOCK, 0},
    {6712, 216, O_BLOCK, 2},
    {6712, 312, O_BLOCK, 0},
    {6728, 8, O_BLOCK, 0},
    {6728, 40, O_BLOCK, 0},
    {6728, 216, O_BLOCK, 2},
    {6728, 312, O_BLOCK, 0},
    {6744, 8, O_BLOCK, 0},
    {6744, 40, O_BLOCK, 0},
    {6744, 216, O_BLOCK, 2},
    {6744, 312, O_BLOCK, 0},
    {6760, 8, O_BLOCK, 0},
    {6760, 40, O_BLOCK, 0},
    {6760, 216, O_BLOCK, 2},
    {6760, 312, O_BLOCK, 0},
    {6776, 8, O_BLOCK, 0},
    {6776, 40, O_BLOCK, 0},
    {6776, 216, O_BLOCK, 2},
    {6776, 312, O_BLOCK, 0},
    {6792, 8, O_BLOCK, 0},
    {6792, 40, O_BLOCK, 0},
    {6792, 216, O_BLOCK, 2},
    {6792, 312, O_BLOCK, 0},
    {6808, 8, O_BLOCK, 0},
    {6808, 24, O_BLOCK, 0},
    {6808, 40, O_BLOCK, 0},
    {6808, 56, O_BLOCK, 0},
    {6808, 72, O_BLOCK, 0},
    {6808, 88, O_SPIKE, 0},
    {6808, 120, O_P_CUBE, 0},
    {6808, 120, O_P_MINI, 0},
    {6808, 152, O_SPIKE, 2},
    {6808, 168, O_BLOCK, 0},
    {6808, 184, O_BLOCK, 0},
    {6808, 200, O_BLOCK, 0},
    {6808, 216, O_BLOCK, 1},
    {6808, 232, O_BLOCK, 1},
    {6808, 248, O_BLOCK, 1},
    {6808, 264, O_BLOCK, 1},
    {6808, 280, O_BLOCK, 0},
    {6808, 296, O_BLOCK, 1},
    {6808, 312, O_BLOCK, 1},
    {6808, 328, O_BLOCK, 1},
    {6808, 344, O_BLOCK, 1},
    {6808, 360, O_BLOCK, 1},
    {6856, 216, O_P_NORMAL, 0},
    {6936, 136, O_ORB_Y, 0},
    {6968, 8, O_BLOCK, 3},
    {6968, 24, O_BLOCK, 3},
    {6968, 40, O_BLOCK, 3},
    {6968, 56, O_BLOCK, 3},
    {6968, 72, O_BLOCK, 3},
    {6968, 88, O_BLOCK, 3},
    {6968, 104, O_BLOCK, 0},
    {6984, 8, O_BLOCK, 0},
    {6984, 104, O_BLOCK, 0},
    {7000, 8, O_BLOCK, 0},
    {7000, 104, O_BLOCK, 0},
    {7016, 8, O_BLOCK, 0},
    {7016, 104, O_BLOCK, 0},
    {7032, 8, O_BLOCK, 0},
    {7032, 104, O_BLOCK, 0},
    {7048, 8, O_BLOCK, 0},
    {7048, 104, O_BLOCK, 0},
    {7064, 8, O_BLOCK, 0},
    {7064, 104, O_BLOCK, 0},
    {7080, 8, O_BLOCK, 0},
    {7080, 104, O_BLOCK, 0},
    {7080, 120, O_SPIKE, 0},
    {7096, 8, O_BLOCK, 0},
    {7096, 104, O_BLOCK, 0},
    {7112, 8, O_BLOCK, 0},
    {7112, 104, O_BLOCK, 0},
    {7128, 8, O_BLOCK, 0},
    {7128, 104, O_BLOCK, 0},
    {7144, 8, O_BLOCK, 0},
    {7144, 104, O_BLOCK, 0},
    {7160, 8, O_BLOCK, 0},
    {7160, 104, O_BLOCK, 0},
    {7176, 8, O_BLOCK, 0},
    {7176, 104, O_BLOCK, 0},
    {7192, 8, O_BLOCK, 0},
    {7192, 104, O_BLOCK, 0},
    {7208, 8, O_BLOCK, 0},
    {7208, 104, O_BLOCK, 0},
    {7208, 115, O_SSPIKE, 0},
    {7224, 8, O_BLOCK, 0},
    {7224, 104, O_BLOCK, 0},
    {7224, 120, O_SPIKE, 0},
    {7240, 8, O_BLOCK, 0},
    {7240, 104, O_BLOCK, 0},
    {7240, 136, O_P_FLIP, 0},
    {7240, 168, O_BLOCK, 2},
    {7240, 184, O_BLOCK, 3},
    {7240, 200, O_BLOCK, 3},
    {7240, 216, O_BLOCK, 3},
    {7240, 232, O_BLOCK, 3},
    {7240, 248, O_BLOCK, 3},
    {7240, 264, O_BLOCK, 3},
    {7256, 8, O_BLOCK, 0},
    {7256, 104, O_BLOCK, 0},
    {7256, 168, O_BLOCK, 2},
    {7256, 264, O_BLOCK, 2},
    {7272, 8, O_BLOCK, 0},
    {7272, 104, O_BLOCK, 0},
    {7272, 168, O_BLOCK, 2},
    {7272, 264, O_BLOCK, 2},
    {7288, 8, O_BLOCK, 0},
    {7288, 104, O_BLOCK, 0},
    {7288, 168, O_BLOCK, 2},
    {7288, 264, O_BLOCK, 2},
    {7304, 8, O_BLOCK, 1},
    {7304, 24, O_BLOCK, 1},
    {7304, 40, O_BLOCK, 1},
    {7304, 56, O_BLOCK, 1},
    {7304, 72, O_BLOCK, 1},
    {7304, 88, O_BLOCK, 1},
    {7304, 104, O_BLOCK, 1},
    {7304, 168, O_BLOCK, 2},
    {7304, 264, O_BLOCK, 2},
    {7320, 168, O_BLOCK, 2},
    {7320, 264, O_BLOCK, 2},
    {7336, 168, O_BLOCK, 2},
    {7336, 264, O_BLOCK, 2},
    {7352, 157, O_SSPIKE, 2},
    {7352, 168, O_BLOCK, 2},
    {7352, 264, O_BLOCK, 2},
    {7368, 152, O_SPIKE, 2},
    {7368, 168, O_BLOCK, 2},
    {7368, 264, O_BLOCK, 2},
    {7384, 168, O_BLOCK, 2},
    {7384, 264, O_BLOCK, 2},
    {7400, 168, O_BLOCK, 2},
    {7400, 264, O_BLOCK, 2},
    {7416, 168, O_BLOCK, 2},
    {7416, 264, O_BLOCK, 2},
    {7432, 168, O_BLOCK, 2},
    {7432, 264, O_BLOCK, 2},
    {7448, 152, O_SPIKE, 2},
    {7448, 168, O_BLOCK, 2},
    {7448, 264, O_BLOCK, 2},
    {7464, 168, O_BLOCK, 2},
    {7464, 264, O_BLOCK, 2},
    {7480, 136, O_ORB_B, 0},
    {7480, 168, O_BLOCK, 2},
    {7480, 264, O_BLOCK, 2},
    {7496, 168, O_BLOCK, 2},
    {7496, 264, O_BLOCK, 2},
    {7512, 88, O_ORB_Y, 0},
    {7512, 168, O_BLOCK, 2},
    {7512, 264, O_BLOCK, 2},
    {7528, 168, O_BLOCK, 2},
    {7528, 264, O_BLOCK, 2},
    {7544, 157, O_SSPIKE, 2},
    {7544, 168, O_BLOCK, 2},
    {7544, 264, O_BLOCK, 2},
    {7560, 152, O_SPIKE, 2},
    {7560, 168, O_BLOCK, 2},
    {7560, 264, O_BLOCK, 2},
    {7576, 72, O_ORB_Y, 0},
    {7576, 152, O_SPIKE, 2},
    {7576, 168, O_BLOCK, 2},
    {7576, 184, O_BLOCK, 1},
    {7576, 200, O_BLOCK, 1},
    {7576, 216, O_BLOCK, 1},
    {7576, 232, O_BLOCK, 1},
    {7576, 248, O_BLOCK, 1},
    {7576, 264, O_BLOCK, 1},
    {7608, 8, O_BLOCK, 3},
    {7608, 24, O_BLOCK, 3},
    {7608, 40, O_BLOCK, 0},
    {7624, 8, O_BLOCK, 0},
    {7624, 40, O_BLOCK, 0},
    {7640, 8, O_BLOCK, 0},
    {7640, 40, O_BLOCK, 0},
    {7656, 8, O_BLOCK, 0},
    {7656, 40, O_BLOCK, 0},
    {7672, 8, O_BLOCK, 0},
    {7672, 40, O_BLOCK, 0},
    {7688, 8, O_BLOCK, 0},
    {7688, 40, O_BLOCK, 0},
    {7704, 8, O_BLOCK, 0},
    {7704, 40, O_BLOCK, 0},
    {7720, 8, O_BLOCK, 1},
    {7720, 24, O_BLOCK, 1},
    {7720, 40, O_BLOCK, 1},
    {7720, 56, O_SPIKE, 0},
    {7744, 36, O_PAD_B, 0},
    {7752, 56, O_ORB_Y, 0},
    {7800, 72, O_ORB_Y, 0},
    {7800, 136, O_COIN, 2},
    {7800, 152, O_ORB_B, 0},
    {7832, 88, O_ORB_G, 0},
    {7912, 152, O_P_NORMAL, 0},
    {7960, 136, O_ORB_G, 0},
    {7992, 120, O_ORB_G, 0},
    {8024, 8, O_BLOCK, 0},
    {8024, 24, O_BLOCK, 0},
    {8024, 40, O_BLOCK, 0},
    {8024, 56, O_BLOCK, 0},
    {8024, 72, O_BLOCK, 0},
    {8024, 88, O_BLOCK, 0},
    {8024, 104, O_SPIKE, 0},
    {8024, 136, O_P_BALL, 0},
    {8024, 136, O_P_BIG, 0},
    {8024, 168, O_SPIKE, 2},
    {8024, 184, O_BLOCK, 0},
    {8024, 200, O_BLOCK, 0},
    {8024, 216, O_BLOCK, 0},
    {8024, 232, O_BLOCK, 0},
    {8024, 248, O_BLOCK, 0},
    {8024, 264, O_BLOCK, 0},
    {8024, 280, O_BLOCK, 0},
    {8024, 296, O_BLOCK, 0},
    {8024, 312, O_BLOCK, 0},
    {8024, 328, O_BLOCK, 0},
    {8024, 344, O_BLOCK, 0},
    {8056, 92, O_SLAB, 0},
    {8072, 92, O_SLAB, 0},
    {8088, 92, O_SLAB, 0},
    {8104, 92, O_SLAB, 0},
    {8104, 164, O_SLAB, 2},
    {8120, 92, O_SLAB, 0},
    {8120, 104, O_SPIKE, 0},
    {8120, 164, O_SLAB, 2},
    {8136, 140, O_SLAB, 0},
    {8136, 158, O_PAD_B, 2},
    {8136, 164, O_SLAB, 2},
    {8152, 140, O_SLAB, 0},
    {8168, 140, O_SLAB, 0},
    {8168, 180, O_SLAB, 2},
    {8184, 140, O_SLAB, 0},
    {8184, 147, O_SSPIKE, 0},
    {8184, 180, O_SLAB, 2},
    {8200, 174, O_PAD_B, 2},
    {8200, 180, O_SLAB, 2},
    {8216, 152, O_ORB_G, 0},
    {8232, 56, O_BLOCK, 0},
    {8248, 56, O_BLOCK, 0},
    {8280, 136, O_ORB_G, 0},
    {8328, 200, O_BLOCK, 2},
    {8344, 108, O_SLAB, 0},
    {8344, 200, O_BLOCK, 2},
    {8360, 108, O_SLAB, 0},
    {8376, 108, O_SLAB, 0},
    {8376, 136, O_SPIKE, 2},
    {8376, 148, O_SLAB, 2},
    {8392, 108, O_SLAB, 0},
    {8408, 108, O_SLAB, 0},
    {8408, 120, O_SPIKE, 0},
    {8424, 174, O_PAD_B, 2},
    {8424, 180, O_SLAB, 2},
    {8472, 104, O_ORB_Y, 0},
    {8520, 56, O_BLOCK, 0},
    {8520, 124, O_SLAB, 0},
    {8536, 56, O_BLOCK, 0},
    {8536, 124, O_SLAB, 0},
    {8552, 124, O_SLAB, 0},
    {8568, 124, O_SLAB, 0},
    {8568, 136, O_SPIKE, 0},
    {8568, 168, O_P_NORMAL, 0},
    {8648, 88, O_ORB_B, 0},
    {8648, 132, O_SLAB, 2},
    {8648, 200, O_BLOCK, 2},
    {8664, 132, O_SLAB, 2},
    {8664, 200, O_BLOCK, 2},
    {8680, 132, O_SLAB, 2},
    {8696, 88, O_P_FLIP, 0},
    {8696, 88, O_P_MINI, 0},
    {8696, 120, O_SPIKE, 2},
    {8696, 132, O_SLAB, 2},
    {8712, 132, O_SLAB, 2},
    {8728, 56, O_BLOCK, 0},
    {8728, 132, O_SLAB, 2},
    {8744, 56, O_BLOCK, 0},
    {8744, 132, O_SLAB, 2},
    {8760, 132, O_SLAB, 2},
    {8776, 92, O_SLAB, 0},
    {8776, 127, O_PAD_Y, 2},
    {8776, 132, O_SLAB, 2},
    {8792, 92, O_SLAB, 0},
    {8792, 120, O_SPIKE, 2},
    {8792, 132, O_SLAB, 2},
    {8808, 92, O_SLAB, 0},
    {8808, 200, O_BLOCK, 2},
    {8824, 92, O_SLAB, 0},
    {8824, 97, O_PAD_Y, 0},
    {8824, 200, O_BLOCK, 2},
    {8840, 92, O_SLAB, 0},
    {8840, 104, O_SPIKE, 0},
    {8840, 148, O_SLAB, 2},
    {8856, 148, O_SLAB, 2},
    {8872, 143, O_PAD_Y, 2},
    {8872, 148, O_SLAB, 2},
    {8888, 136, O_SPIKE, 2},
    {8888, 148, O_SLAB, 2},
    {8904, 104, O_ORB_Y, 0},
    {8952, 116, O_SLAB, 2},
    {8952, 128, O_SPIKE, 0},
    {8968, 116, O_SLAB, 2},
    {8984, 116, O_SLAB, 2},
    {9016, 132, O_SLAB, 2},
    {9032, 132, O_SLAB, 2},
    {9032, 200, O_BLOCK, 2},
    {9048, 132, O_SLAB, 2},
    {9048, 200, O_BLOCK, 2},
    {9050, 123, O_SSPIKE, 2},
    {9064, 88, O_P_FLIP, 0},
    {9128, 136, O_ORB_G, 0},
    {9144, 56, O_BLOCK, 0},
    {9160, 56, O_BLOCK, 0},
    {9192, 120, O_ORB_Y, 0},
    {9240, 124, O_SLAB, 0},
    {9256, 124, O_SLAB, 0},
    {9272, 56, O_BLOCK, 0},
    {9272, 124, O_SLAB, 0},
    {9272, 152, O_ORB_G, 0},
    {9288, 56, O_BLOCK, 0},
    {9288, 124, O_SLAB, 0},
    {9288, 136, O_SPIKE, 0},
    {9352, 104, O_P_FLIP, 0},
    {9368, 148, O_SLAB, 2},
    {9384, 124, O_SLAB, 0},
    {9384, 148, O_SLAB, 2},
    {9384, 216, O_BLOCK, 2},
    {9400, 124, O_SLAB, 0},
    {9400, 136, O_SPIKE, 2},
    {9400, 148, O_SLAB, 2},
    {9400, 216, O_BLOCK, 2},
    {9416, 124, O_SLAB, 0},
    {9416, 148, O_SLAB, 2},
    {9432, 124, O_SLAB, 0},
    {9448, 100, O_SLAB, 2},
    {9448, 124, O_SLAB, 0},
    {9464, 100, O_SLAB, 2},
    {9464, 117, O_SSPIKE, 2},
    {9464, 124, O_SLAB, 0},
    {9480, 8, O_BLOCK, 0},
    {9480, 24, O_BLOCK, 0},
    {9480, 40, O_BLOCK, 0},
    {9480, 56, O_BLOCK, 0},
    {9480, 72, O_SPIKE, 0},
    {9480, 104, O_P_SHIP, 0},
    {9480, 136, O_SPIKE, 2},
    {9480, 152, O_BLOCK, 0},
    {9480, 168, O_BLOCK, 0},
    {9480, 184, O_BLOCK, 0},
    {9480, 200, O_BLOCK, 0},
    {9480, 216, O_BLOCK, 0},
    {9480, 232, O_BLOCK, 0},
    {9480, 248, O_BLOCK, 0},
    {9496, 8, O_BLOCK, 0},
    {9512, 8, O_BLOCK, 0},
    {9512, 184, O_SPIKE, 0},
    {9528, 8, O_BLOCK, 0},
    {9544, 8, O_BLOCK, 0},
    {9544, 24, O_SPIKE, 0},
    {9560, 8, O_BLOCK, 0},
    {9576, 8, O_BLOCK, 0},
    {9576, 120, O_SPIKE, 3},
    {9576, 152, O_SPIKE, 3},
    {9581, 136, O_SSPIKE, 3},
    {9592, 8, O_BLOCK, 0},
    {9592, 104, O_SPIKE, 2},
    {9592, 120, O_BLOCK, 0},
    {9592, 136, O_BLOCK, 3},
    {9592, 152, O_BLOCK, 0},
    {9592, 168, O_SPIKE, 0},
    {9608, 8, O_BLOCK, 0},
    {9608, 109, O_SSPIKE, 2},
    {9608, 120, O_BLOCK, 2},
    {9608, 152, O_BLOCK, 0},
    {9608, 163, O_SSPIKE, 0},
    {9624, 8, O_BLOCK, 0},
    {9624, 104, O_SPIKE, 2},
    {9624, 120, O_BLOCK, 0},
    {9624, 136, O_BLOCK, 1},
    {9624, 152, O_BLOCK, 0},
    {9624, 168, O_SPIKE, 0},
    {9635, 136, O_SSPIKE, 1},
    {9640, 8, O_BLOCK, 0},
    {9640, 120, O_SPIKE, 1},
    {9640, 152, O_SPIKE, 1},
    {9656, 8, O_BLOCK, 0},
    {9672, 8, O_BLOCK, 0},
    {9672, 56, O_SPIKE, 3},
    {9672, 88, O_SPIKE, 3},
    {9677, 72, O_SSPIKE, 3},
    {9688, 8, O_BLOCK, 0},
    {9688, 40, O_SPIKE, 2},
    {9688, 56, O_BLOCK, 0},
    {9688, 72, O_BLOCK, 3},
    {9688, 88, O_BLOCK, 0},
    {9688, 104, O_SPIKE, 0},
    {9704, 8, O_BLOCK, 0},
    {9704, 45, O_SSPIKE, 2},
    {9704, 56, O_BLOCK, 2},
    {9704, 88, O_BLOCK, 0},
    {9704, 99, O_SSPIKE, 0},
    {9720, 8, O_BLOCK, 0},
    {9720, 40, O_SPIKE, 2},
    {9720, 56, O_BLOCK, 0},
    {9720, 72, O_BLOCK, 1},
    {9720, 88, O_BLOCK, 0},
    {9720, 104, O_SPIKE, 0},
    {9731, 72, O_SSPIKE, 1},
    {9736, 8, O_BLOCK, 0},
    {9736, 56, O_SPIKE, 1},
    {9736, 88, O_SPIKE, 1},
    {9752, 8, O_BLOCK, 0},
    {9752, 24, O_BLOCK, 0},
    {9752, 40, O_BLOCK, 0},
    {9752, 56, O_BLOCK, 0},
    {9752, 72, O_BLOCK, 0},
    {9752, 88, O_BLOCK, 0},
    {9752, 104, O_BLOCK, 0},
    {9752, 136, O_P_FLIP, 0},
    {9752, 168, O_BLOCK, 0},
    {9752, 184, O_BLOCK, 0},
    {9752, 200, O_BLOCK, 0},
    {9752, 216, O_BLOCK, 0},
    {9752, 232, O_BLOCK, 0},
    {9752, 248, O_BLOCK, 0},
    {9752, 264, O_BLOCK, 0},
    {9752, 280, O_BLOCK, 0},
    {9768, 8, O_BLOCK, 0},
    {9768, 184, O_BLOCK, 0},
    {9768, 280, O_BLOCK, 0},
    {9784, 8, O_BLOCK, 0},
    {9784, 184, O_BLOCK, 0},
    {9784, 280, O_BLOCK, 0},
    {9800, 8, O_BLOCK, 0},
    {9800, 56, O_SPIKE, 3},
    {9800, 88, O_SPIKE, 3},
    {9800, 184, O_BLOCK, 0},
    {9800, 280, O_BLOCK, 0},
    {9805, 72, O_SSPIKE, 3},
    {9816, 8, O_BLOCK, 0},
    {9816, 40, O_SPIKE, 2},
    {9816, 56, O_BLOCK, 0},
    {9816, 72, O_BLOCK, 3},
    {9816, 88, O_BLOCK, 0},
    {9816, 104, O_SPIKE, 0},
    {9816, 184, O_BLOCK, 0},
    {9816, 280, O_BLOCK, 0},
    {9832, 8, O_BLOCK, 0},
    {9832, 45, O_SSPIKE, 2},
    {9832, 56, O_BLOCK, 2},
    {9832, 88, O_BLOCK, 0},
    {9832, 99, O_SSPIKE, 0},
    {9832, 168, O_SPIKE, 0},
    {9832, 184, O_BLOCK, 0},
    {9832, 280, O_BLOCK, 0},
    {9848, 8, O_BLOCK, 0},
    {9848, 40, O_SPIKE, 2},
    {9848, 56, O_BLOCK, 0},
    {9848, 72, O_BLOCK, 1},
    {9848, 88, O_BLOCK, 0},
    {9848, 104, O_SPIKE, 0},
    {9848, 184, O_BLOCK, 0},
    {9848, 264, O_BLOCK, 0},
    {9859, 72, O_SSPIKE, 1},
    {9864, 8, O_BLOCK, 0},
    {9864, 56, O_SPIKE, 1},
    {9864, 88, O_SPIKE, 1},
    {9864, 184, O_BLOCK, 0},
    {9864, 280, O_BLOCK, 0},
    {9880, 8, O_BLOCK, 0},
    {9880, 184, O_BLOCK, 0},
    {9880, 280, O_BLOCK, 0},
    {9896, 8, O_BLOCK, 0},
    {9896, 184, O_BLOCK, 0},
    {9896, 280, O_BLOCK, 0},
    {9912, 8, O_BLOCK, 0},
    {9912, 184, O_BLOCK, 0},
    {9912, 280, O_BLOCK, 0},
    {9928, 8, O_BLOCK, 0},
    {9928, 24, O_SPIKE, 0},
    {9928, 72, O_SPIKE, 3},
    {9928, 104, O_SPIKE, 3},
    {9928, 184, O_BLOCK, 0},
    {9928, 280, O_BLOCK, 0},
    {9933, 88, O_SSPIKE, 3},
    {9944, 8, O_BLOCK, 0},
    {9944, 56, O_SPIKE, 2},
    {9944, 72, O_BLOCK, 0},
    {9944, 88, O_BLOCK, 3},
    {9944, 104, O_BLOCK, 0},
    {9944, 120, O_SPIKE, 0},
    {9944, 184, O_BLOCK, 0},
    {9944, 280, O_BLOCK, 0},
    {9960, 8, O_BLOCK, 0},
    {9960, 61, O_SSPIKE, 2},
    {9960, 72, O_BLOCK, 2},
    {9960, 104, O_BLOCK, 0},
    {9960, 115, O_SSPIKE, 0},
    {9960, 168, O_SPIKE, 0},
    {9960, 184, O_BLOCK, 0},
    {9960, 280, O_BLOCK, 0},
    {9976, 8, O_BLOCK, 0},
    {9976, 56, O_SPIKE, 2},
    {9976, 72, O_BLOCK, 0},
    {9976, 88, O_BLOCK, 1},
    {9976, 104, O_BLOCK, 0},
    {9976, 120, O_SPIKE, 0},
    {9976, 184, O_BLOCK, 0},
    {9976, 280, O_BLOCK, 0},
    {9987, 88, O_SSPIKE, 1},
    {9992, 8, O_BLOCK, 0},
    {9992, 24, O_SPIKE, 0},
    {9992, 72, O_SPIKE, 1},
    {9992, 104, O_SPIKE, 1},
    {9992, 184, O_BLOCK, 0},
    {9992, 280, O_BLOCK, 0},
    {10008, 8, O_BLOCK, 0},
    {10008, 184, O_BLOCK, 0},
    {10008, 280, O_BLOCK, 0},
    {10024, 8, O_BLOCK, 0},
    {10024, 24, O_BLOCK, 0},
    {10024, 40, O_BLOCK, 0},
    {10024, 56, O_BLOCK, 0},
    {10024, 72, O_BLOCK, 0},
    {10024, 88, O_BLOCK, 0},
    {10024, 104, O_BLOCK, 0},
    {10024, 136, O_P_CUBE, 0},
    {10024, 168, O_BLOCK, 0},
    {10024, 184, O_BLOCK, 0},
    {10024, 200, O_BLOCK, 0},
    {10024, 216, O_BLOCK, 0},
    {10024, 232, O_BLOCK, 0},
    {10024, 248, O_BLOCK, 0},
    {10024, 264, O_BLOCK, 0},
    {10024, 280, O_BLOCK, 0},
    {10056, 184, O_P_NORMAL, 0}
};

typedef struct { const Obj *objs; int count; int cols; int ceil; const char *name; int gd; } LevelInfo;
static const LevelInfo levels[] = {
    { level1, (int)(sizeof(level1) / sizeof(level1[0])), 121, 24, "DSI TEST L1", 0 },
    { level2, (int)(sizeof(level2) / sizeof(level2[0])), 127, 0, "DSI TEST 2", 0 },
    { level3, (int)(sizeof(level3) / sizeof(level3[0])), 638, 0, "STEREO MADNESS 2 DSI", 1 },   // gd = full-height camera + ship/ball/UFO corridors
};
#define NUM_LEVELS ((int)(sizeof(levels) / sizeof(levels[0])))

static const Obj *level = level1;
static int numObj, levelCols, levelGd, coinTotal;
#define NUM_OBJ numObj
#define LEVEL_COLS levelCols
static int selLevel = 0;
static int bestPct[NUM_LEVELS];          // best progress per level, 0-100 (kept until the DS is switched off)

static void setLevel(int i) {
    level = levels[i].objs;
    numObj = levels[i].count;
    levelCols = levels[i].cols;
    ceilY = levels[i].ceil;
    levelGd = levels[i].gd;
    coinTotal = 0;
    for (int k = 0; k < numObj; k++) if (level[k].type == O_COIN) coinTotal++;
}

static u16 buf[SW * SH];      // top screen
static u16 subbuf[SW * SH];   // bottom screen
static u16 *target = buf;     // what rect() draws into
static u16 *subGfx;

#define COL(r, g, b) (RGB15(r, g, b) | BIT(15))

static void rect(int x, int y, int w, int h, u16 c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        u16 *p = &target[(y + j) * SW + x];
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

// ---------- textures (from your block / spike / ground / pause pictures) ----------
// Each picture is multiplied by a tint colour (0-31 per channel). 31,31,31 shows it exactly as drawn.
#define BLOCK_TINT_R 31
#define BLOCK_TINT_G 31
#define BLOCK_TINT_B 31
#define SPIKE_TINT_R 31
#define SPIKE_TINT_G 31
#define SPIKE_TINT_B 31
#define GROUND_TINT_R BG_HUE_R      // the ground follows the background colour
#define GROUND_TINT_G BG_HUE_G
#define GROUND_TINT_B BG_HUE_B

// Grey levels 0-31 (255 = transparent for the spike).
static const u8 blockTex[16 * 16] = {
    31,27,27,27,27,27,27,27,27,27,27,27,27,27,27,31,
    27,0,0,0,0,0,0,0,0,0,0,0,0,0,0,27,
    27,0,0,0,0,0,0,0,0,0,0,0,0,0,0,27,
    27,0,0,0,0,0,0,0,0,0,0,0,0,0,0,27,
    27,0,0,0,0,0,0,0,0,0,0,0,0,0,0,27,
    28,0,0,0,0,0,0,0,0,0,0,0,0,0,0,28,
    28,0,0,0,0,0,0,0,0,0,0,0,0,0,0,28,
    28,0,0,0,0,0,0,0,0,0,0,0,0,0,0,28,
    29,0,0,0,0,0,0,0,0,0,0,0,0,0,0,29,
    29,0,0,0,0,0,0,0,0,0,0,0,0,0,0,29,
    29,0,0,0,0,0,0,0,0,0,0,0,0,0,0,29,
    30,0,0,0,0,0,0,0,0,0,0,0,0,0,0,30,
    30,0,0,0,0,0,0,0,0,0,0,0,0,0,0,30,
    30,0,0,0,0,0,0,0,0,0,0,0,0,0,0,30,
    31,0,0,0,0,0,0,0,0,0,0,0,0,0,0,31,
    31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31
};
// How solid each block pixel is, 0 (see-through) to 31 (solid). The block fades out towards the bottom.
static const u8 blockAlpha[16 * 16] = {
    31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,
    31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,
    31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,
    31,30,30,30,30,30,30,30,30,30,30,30,30,30,30,31,
    31,28,28,28,28,28,28,28,28,28,28,28,28,28,28,31,
    30,25,25,25,26,25,25,26,26,25,26,26,26,26,26,30,
    30,23,23,23,23,23,23,23,23,23,23,23,23,23,23,30,
    30,20,20,20,20,20,20,21,21,21,21,21,21,21,21,30,
    29,18,18,18,18,18,18,18,18,18,18,18,18,18,18,29,
    29,15,15,15,15,15,15,15,16,15,15,15,15,16,15,29,
    29,13,13,13,13,13,13,13,13,13,13,13,13,13,13,29,
    28,10,10,10,10,10,10,10,10,10,10,10,10,10,10,28,
    28,8,8,8,8,8,8,8,8,8,8,8,8,8,8,28,
    28,5,5,5,5,5,5,5,5,5,6,5,5,5,6,28,
    27,3,3,3,3,3,3,3,3,3,3,3,3,3,3,27,
    31,27,27,27,27,27,27,27,27,27,27,27,27,27,27,31
};
static const u8 spikeTex[16 * 16] = {
    255,255,255,255,255,255,255,28,25,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,16,11,255,255,255,255,255,255,255,
    255,255,255,255,255,255,27,3,1,24,255,255,255,255,255,255,
    255,255,255,255,255,255,15,1,1,11,255,255,255,255,255,255,
    255,255,255,255,255,27,3,1,1,2,24,255,255,255,255,255,
    255,255,255,255,255,15,1,1,1,1,10,255,255,255,255,255,
    255,255,255,255,27,3,1,1,1,1,1,23,255,255,255,255,
    255,255,255,255,15,1,1,1,1,1,1,10,255,255,255,255,
    255,255,255,27,3,1,1,1,1,1,1,1,23,255,255,255,
    255,255,255,16,2,2,2,2,2,2,2,2,11,255,255,255,
    255,255,27,5,3,3,3,3,3,3,3,3,4,24,255,255,
    255,255,17,6,6,6,6,5,6,6,6,6,6,13,255,255,
    255,27,9,8,8,8,8,8,8,8,8,8,8,8,26,255,
    255,20,11,11,11,11,11,11,11,11,11,11,11,11,17,255,
    29,15,15,15,15,15,15,15,15,15,15,15,15,15,15,26,
    25,19,19,19,19,19,19,19,19,19,19,19,19,19,19,23
};
static const u8 groundTex[32 * 32] = {
    31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,31,
    31,29,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,28,29,31,
    31,28,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,27,31,
    31,28,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,27,31,
    30,27,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,26,30,
    30,27,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,26,30,
    30,27,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,26,29,
    29,27,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,25,29,
    29,26,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,24,25,29,
    28,25,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,24,28,
    27,24,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,23,27,
    26,23,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,22,26,
    25,23,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,22,25,
    24,22,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,21,24,
    23,21,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,19,20,23,
    22,20,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,18,19,22,
    21,19,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,18,21,
    20,18,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,17,20,
    19,17,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,19,
    18,16,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,18,
    17,15,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,14,17,
    15,14,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,16,
    14,13,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,13,15,
    13,12,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,11,12,14,
    12,11,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,11,13,
    11,10,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,10,12,
    10,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,11,
    9,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,10,
    8,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,9,
    7,7,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,9,
    6,6,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,6,8,
    6,5,6,5,5,6,6,5,6,5,6,6,5,6,6,5,6,6,6,6,6,6,5,6,6,6,5,6,6,6,6,7
};

#define PAUSE_IMG_W 232
#define PAUSE_IMG_H 21
static const u16 pausePal[32] = { 0x0000, 0xAFDF, 0xAFBF, 0xAB9F, 0xAB9F, 0xA77F, 0x9F7F, 0xA77F, 0x9F5F, 0x9B3F, 0x973F, 0x931F, 0x9F3F, 0xA33D, 0x931F, 0x8B1F, 0x8EFF, 0x8ADF, 0x8EDF, 0x9ADA, 0x8A59, 0x9635, 0x85D3, 0x8DAF, 0x852D, 0x84C8, 0x8085, 0x8043, 0x8021, 0x8000, 0x8000, 0x8000 };
static const u8 pauseRle[] = {
    4,0,11,31,133,0,9,31,65,0,2,31,1,29,1,28,3,27,1,31,3,0,1,31,1,25,1,24,7,22,1,20,3,22,1,24,1,26,1,31,
    128,0,1,27,1,24,2,22,5,20,2,22,1,24,1,26,1,31,61,0,1,31,1,24,2,20,4,17,1,24,1,31,1,0,1,31,1,24,15,15,
    1,24,2,0,4,31,10,0,7,31,20,0,3,31,5,0,3,31,7,0,6,31,21,0,8,31,7,0,2,31,1,29,1,28,1,29,1,31,18,0,
    1,26,1,17,11,15,1,17,1,20,1,26,1,31,4,0,4,31,8,0,5,31,13,0,2,31,3,28,2,31,7,0,6,31,5,0,1,26,3,15,
    3,17,1,15,1,20,1,31,1,0,1,31,1,20,1,15,13,17,1,15,1,22,1,31,1,28,1,22,2,20,1,22,1,28,6,0,1,31,1,26,
    1,24,7,22,1,24,1,26,1,31,16,0,1,29,1,24,2,22,1,27,3,0,1,27,1,23,2,22,1,25,1,31,2,0,1,31,1,27,1,24,
    6,22,1,23,1,24,1,25,1,28,13,0,1,31,1,26,2,24,8,22,1,24,1,25,1,30,2,0,1,31,1,26,1,24,4,20,1,22,1,24,
    1,27,1,31,15,0,1,24,1,15,12,17,1,15,1,17,1,26,3,0,1,31,1,24,2,20,1,22,1,26,6,0,1,26,1,23,4,22,1,25,
    1,31,2,0,1,26,2,24,1,26,1,31,2,0,1,29,1,25,1,22,5,20,1,22,1,25,1,31,2,0,1,31,1,26,1,24,6,22,2,24,
    1,26,1,29,1,31,1,24,1,15,5,17,1,15,1,22,1,31,1,0,1,31,1,21,1,10,2,11,9,16,1,11,1,16,1,11,1,24,1,31,
    1,20,4,15,1,20,1,29,4,0,1,31,1,24,10,15,1,17,1,20,1,26,14,0,1,31,1,24,3,15,1,20,1,28,1,0,1,28,1,20,
    3,15,1,17,1,26,2,0,1,26,1,17,10,15,1,20,1,26,12,0,1,25,13,15,1,23,1,30,1,31,1,24,1,17,7,15,1,17,1,24,
    1,31,13,0,1,31,1,23,1,11,1,18,7,16,3,11,1,16,1,18,1,11,1,20,1,30,1,0,1,31,1,23,4,15,1,17,1,27,4,0,
    1,27,1,17,5,15,1,17,1,28,1,0,1,31,1,20,2,15,1,20,1,29,1,0,1,26,1,20,4,15,1,17,4,15,1,20,1,26,1,31,
    1,24,1,17,10,15,1,20,1,28,1,23,1,11,1,18,3,16,1,18,1,11,1,23,1,31,2,0,1,26,1,21,1,22,1,20,1,11,6,14,
    1,11,1,18,2,20,1,22,1,29,1,24,1,11,4,17,1,11,1,24,1,31,3,0,1,31,1,20,1,15,7,17,1,16,2,17,1,15,1,18,
    1,27,13,0,1,28,1,18,3,17,1,15,1,22,1,29,1,22,1,15,3,17,1,15,1,22,1,31,1,0,1,23,1,11,10,17,1,11,1,22,
    1,31,10,0,1,31,1,22,1,15,11,17,1,15,1,20,1,31,1,23,1,11,1,16,7,17,1,16,1,11,1,24,1,31,12,0,1,31,1,22,
    1,10,1,18,5,14,1,11,1,18,1,24,1,25,1,23,1,18,2,14,1,16,1,26,1,30,1,26,1,16,4,17,1,11,1,20,1,31,3,0,
    1,24,1,15,5,17,1,18,1,27,1,0,1,31,1,20,1,16,1,17,1,18,1,28,1,29,1,20,1,11,7,17,1,16,1,17,1,16,1,17,
    1,28,1,22,1,15,10,17,1,11,1,25,1,23,1,10,1,18,4,14,1,11,1,25,4,0,2,31,1,27,8,14,1,26,3,31,1,28,1,18,
    1,14,5,16,1,18,1,27,3,0,1,31,1,20,1,11,7,16,2,18,1,11,1,18,1,11,1,22,1,31,12,0,1,25,1,11,5,16,1,20,
    6,16,1,18,1,28,1,31,1,22,1,11,1,18,5,16,1,11,1,16,1,18,1,16,1,11,1,24,1,31,11,0,1,24,1,11,1,16,1,11,
    7,16,3,11,1,24,1,26,1,11,1,18,3,16,3,11,5,16,1,26,12,0,1,31,1,21,1,10,6,14,1,9,1,23,1,31,1,0,1,31,
    1,20,1,10,1,14,1,10,1,25,1,31,1,20,1,11,1,18,3,16,1,18,1,11,1,25,3,0,1,23,1,11,1,18,4,16,1,18,1,28,
    1,0,1,31,1,20,1,11,1,16,1,18,1,31,1,25,1,11,1,18,6,16,2,18,2,11,1,16,1,27,1,20,1,11,6,16,1,11,2,18,
    2,11,1,27,1,22,1,10,4,14,1,10,1,18,1,27,6,0,1,26,1,14,6,10,1,18,1,28,2,0,1,30,1,23,1,10,6,14,1,10,
    1,22,1,31,2,0,1,29,1,19,1,11,6,14,1,25,1,28,1,27,1,20,1,11,1,10,1,20,1,31,12,0,1,24,1,10,5,14,1,11,
    7,14,1,26,1,31,1,22,1,10,5,14,1,10,1,20,2,26,2,25,1,29,12,0,1,30,2,25,1,23,1,11,5,14,1,18,1,24,2,25,
    1,31,1,21,1,10,3,14,1,10,1,22,1,25,1,18,1,11,3,14,1,10,1,22,1,31,11,0,1,31,1,21,1,9,1,14,5,10,1,9,
    1,20,1,27,1,28,1,25,1,18,2,10,1,9,2,26,1,10,6,14,1,10,1,20,1,30,2,0,1,23,1,10,4,14,1,11,1,19,1,29,
    1,0,1,31,1,20,1,11,1,14,1,18,1,29,1,23,1,10,6,14,1,10,1,20,1,29,1,24,1,18,1,22,1,31,1,20,1,10,5,14,
    1,10,1,22,2,26,2,25,1,31,1,22,1,9,1,14,3,10,1,9,1,20,1,31,6,0,1,26,1,10,6,9,1,14,1,27,2,0,1,28,
    1,19,1,10,1,14,6,10,1,14,1,27,2,0,1,28,1,18,1,10,1,14,5,10,1,26,2,31,1,20,2,10,1,20,1,31,11,0,1,31,
    1,22,1,9,1,14,4,10,1,14,5,10,1,14,1,10,1,25,1,31,1,21,1,9,1,14,3,10,1,14,1,9,1,21,4,31,15,0,1,31,
    1,25,1,9,1,14,2,10,1,14,1,9,1,21,1,31,1,0,1,31,1,28,1,18,4,10,1,14,1,27,1,31,1,24,1,9,1,14,3,10,
    1,19,1,28,11,0,1,31,1,21,1,6,1,10,7,9,1,14,1,19,2,9,1,10,1,12,1,10,1,28,1,21,1,9,1,14,5,10,1,14,
    1,9,1,25,2,0,1,23,1,9,1,14,2,10,1,14,1,10,1,20,1,29,1,0,1,31,1,20,2,10,1,14,1,28,1,23,1,9,1,14,
    6,10,1,14,1,24,1,31,1,28,2,29,1,19,1,10,1,14,3,10,1,14,1,9,1,23,4,31,1,30,1,23,1,6,1,10,2,9,1,10,
    1,6,1,23,1,31,6,0,1,26,6,12,1,8,1,13,1,27,2,0,1,24,1,6,1,10,6,9,1,10,1,6,1,23,1,31,1,0,1,28,
    1,19,1,9,1,10,5,9,1,19,1,21,1,19,1,9,1,10,1,9,1,21,1,31,11,0,1,31,1,20,1,9,1,10,10,9,1,10,1,9,
    1,23,1,31,1,21,1,9,1,10,6,9,1,19,2,21,1,27,16,0,1,24,1,9,1,10,2,9,1,10,1,9,1,21,1,29,2,0,1,26,
    5,9,1,19,1,28,1,0,1,26,1,10,4,9,1,10,1,26,11,0,1,31,1,21,1,6,9,12,1,8,3,12,1,6,1,23,1,27,1,9,
    1,12,6,9,1,10,1,9,1,20,1,30,1,31,1,23,1,9,1,10,2,9,1,10,1,9,1,19,1,31,1,0,1,31,1,20,2,9,1,14,
    1,28,1,25,1,6,1,10,8,9,1,19,1,26,1,31,1,28,1,19,1,9,1,10,6,9,1,20,1,21,1,23,1,28,1,31,1,23,1,6,
    4,12,1,6,1,24,1,31,6,0,1,26,7,8,1,13,1,27,1,0,1,29,1,19,1,6,1,12,1,13,1,19,1,8,4,12,1,8,1,13,
    1,27,1,0,1,27,1,19,1,8,7,12,1,6,1,8,1,12,1,8,1,6,1,25,1,31,11,0,1,29,1,19,1,8,12,12,1,6,1,21,
    1,31,1,21,1,6,7,12,1,8,1,6,1,3,1,24,16,0,1,24,1,6,4,12,1,6,1,21,1,31,2,0,1,25,1,8,3,12,1,8,
    1,19,1,28,1,0,1,28,1,19,1,8,3,12,1,8,1,25,11,0,1,31,1,21,1,6,8,8,4,6,1,12,1,23,1,31,1,23,1,6,
    2,12,1,19,1,8,5,12,1,8,1,25,1,30,1,23,1,6,4,12,1,6,1,19,1,31,1,0,1,30,1,19,1,6,2,12,1,27,1,29,
    1,19,1,6,8,12,1,6,1,19,1,27,1,29,1,19,1,8,7,12,3,6,1,26,1,31,1,25,1,6,4,8,1,6,1,25,7,0,1,26,
    1,6,1,8,3,6,1,8,1,6,1,13,1,27,1,0,1,25,1,6,1,12,1,5,2,24,1,6,4,8,1,12,1,6,1,24,1,31,1,27,
    1,13,1,6,6,8,4,6,1,19,1,24,1,31,12,0,1,27,1,13,1,6,12,8,1,6,1,21,1,31,1,21,1,6,6,8,1,6,1,12,
    2,13,1,25,16,0,1,24,1,6,1,12,3,8,1,6,1,21,1,31,2,0,1,26,5,8,1,13,1,27,1,0,1,28,1,19,1,6,4,8,
    1,26,11,0,1,31,1,21,1,5,1,8,5,6,1,8,1,6,1,19,2,21,1,24,1,26,1,31,1,28,1,13,1,8,1,6,1,21,1,26,
    6,8,1,6,1,21,1,31,1,24,1,6,1,12,3,8,1,6,1,19,1,29,1,0,1,31,1,19,1,6,1,8,1,19,1,28,1,0,1,27,
    1,19,1,6,7,8,1,12,1,5,1,21,1,31,1,19,1,6,6,8,1,6,2,13,1,19,1,27,1,0,1,26,1,8,1,6,3,8,1,6,
    1,25,7,0,1,25,7,5,1,13,1,27,1,31,1,21,1,4,1,8,1,5,1,26,1,28,1,13,4,6,1,8,1,5,1,19,1,30,1,28,
    1,13,1,5,6,6,1,19,1,21,1,23,1,25,1,28,1,31,13,0,1,26,1,8,2,6,1,8,5,6,1,13,3,6,1,8,1,5,1,19,
    1,31,1,21,1,5,1,8,3,6,1,8,1,5,1,19,2,26,1,27,1,31,16,0,1,23,1,3,1,8,2,6,1,8,1,5,1,21,1,31,
    2,0,1,27,1,13,3,6,1,8,1,5,1,25,1,31,1,27,1,13,2,6,1,8,1,6,1,13,1,27,11,0,1,31,1,21,1,3,1,7,
    4,5,1,7,1,4,1,21,1,28,3,31,1,0,1,29,1,24,1,5,1,8,1,5,1,24,1,31,1,19,1,5,1,8,4,6,1,13,1,28,
    1,26,1,5,1,8,2,6,1,8,2,6,1,26,1,31,1,27,1,13,1,6,1,5,1,19,1,30,3,31,1,23,1,13,6,6,1,8,1,5,
    1,19,1,28,1,19,1,5,1,8,3,6,1,8,1,5,1,21,2,26,1,28,1,31,1,0,1,30,1,19,1,4,3,5,1,3,1,25,7,0,
    1,25,1,4,5,5,1,4,1,13,2,28,1,13,3,5,2,19,1,7,7,5,1,26,1,30,1,13,7,5,1,26,2,31,16,0,1,26,2,5,
    1,3,1,19,1,24,1,3,1,7,1,3,1,24,1,21,1,3,1,7,3,5,1,13,1,29,1,21,1,3,1,7,3,5,1,7,1,3,1,21,
    3,31,1,28,1,31,15,0,1,23,1,3,1,7,2,5,1,7,1,3,1,21,1,31,2,0,1,30,1,19,1,3,1,7,2,5,1,4,1,19,
    1,27,1,23,1,3,1,7,1,5,1,7,1,4,1,19,1,30,11,0,1,31,1,21,1,2,1,7,4,5,1,7,1,2,1,23,1,31,4,0,
    1,31,1,21,1,3,1,7,1,5,1,13,1,19,1,13,5,5,1,7,1,3,1,24,1,29,1,13,6,5,1,19,1,23,1,19,1,5,1,7,
    1,3,1,21,1,31,1,26,1,19,1,23,1,31,1,24,1,3,1,7,6,5,1,19,1,29,1,19,1,4,4,5,1,7,1,3,1,24,3,31,
    1,29,1,0,1,31,1,23,1,4,2,13,1,19,1,23,1,29,7,0,1,25,1,3,5,4,1,3,1,13,1,30,1,25,1,3,2,5,1,3,
    2,1,1,2,1,4,1,5,3,4,1,7,1,2,1,23,1,31,1,19,1,3,1,5,1,4,2,5,1,4,1,7,1,26,18,0,1,25,1,4,
    1,7,1,2,1,21,1,31,1,21,1,1,1,21,1,31,1,21,1,2,1,7,1,4,1,5,1,4,1,7,1,28,1,21,1,2,1,7,5,4,
    1,5,3,19,1,13,1,25,15,0,1,23,1,2,1,7,2,4,1,7,1,2,1,21,1,31,3,0,1,24,1,1,1,7,3,5,1,4,1,7,
    2,4,2,5,1,7,1,2,1,24,1,31,11,0,1,31,1,23,1,1,1,7,4,4,1,7,1,1,1,23,1,30,4,0,1,27,1,7,1,4,
    1,5,1,4,2,1,1,2,1,3,1,5,3,4,1,7,1,2,1,19,1,31,1,23,1,2,1,7,4,5,1,4,1,2,1,3,1,5,1,7,
    1,3,1,25,1,31,1,21,1,1,1,3,2,19,1,4,5,5,1,7,1,3,1,19,1,31,1,19,1,3,1,5,5,4,1,7,4,19,1,26,
    1,0,1,31,1,25,3,21,1,24,1,29,7,0,1,26,1,3,2,4,2,3,1,4,1,2,1,13,1,31,1,23,1,1,1,7,1,2,1,19,
    3,23,1,13,1,3,4,4,1,2,1,19,1,31,1,19,1,2,5,4,1,7,1,26,18,0,1,25,1,2,1,7,1,2,1,21,1,30,1,28,
    1,25,1,29,1,30,1,23,1,1,1,7,3,4,1,3,1,27,1,23,1,1,1,7,6,4,2,2,1,3,1,1,1,21,1,31,14,0,1,23,
    1,1,1,7,3,4,1,1,1,21,1,31,3,0,1,29,1,19,1,1,1,7,3,4,1,3,4,4,1,1,1,21,1,30,13,0,1,23,1,1,
    1,4,4,3,1,7,1,1,1,23,1,31,4,0,1,25,1,2,1,7,1,3,1,13,3,23,1,19,1,2,4,4,1,3,1,13,1,28,1,29,
    1,19,1,1,1,7,6,4,1,7,1,1,1,21,2,31,1,19,1,1,1,7,2,2,7,4,1,1,1,24,1,31,1,19,1,2,1,7,5,4,
    1,3,2,2,1,3,1,1,1,24,1,31,1,27,1,19,3,2,1,1,1,23,1,31,6,0,1,28,1,13,1,1,4,2,1,1,1,19,1,31,
    1,19,1,1,2,2,1,27,3,31,1,23,1,1,4,2,1,1,1,13,1,31,1,21,1,1,4,2,1,1,1,13,1,28,18,0,1,25,1,1,
    1,2,1,1,1,23,1,31,4,0,1,25,1,1,4,2,1,1,1,26,1,25,2,1,8,2,2,1,1,24,1,31,14,0,1,25,1,1,4,2,
    1,1,1,23,1,31,4,0,1,27,1,19,2,1,1,2,2,3,2,2,2,1,1,21,1,28,14,0,1,25,2,1,4,2,2,1,1,25,1,31,
    4,0,1,23,1,1,1,2,1,1,1,24,3,31,1,25,1,1,4,2,1,1,1,2,1,27,1,31,1,26,1,19,1,1,2,2,2,3,2,2,
    1,1,1,19,1,28,1,0,1,30,1,26,1,19,1,1,3,2,2,3,2,2,2,1,1,21,1,29,1,31,1,23,1,1,9,2,1,1,1,2,
    1,26,1,31,1,25,1,1,2,4,1,7,1,1,1,19,1,31,7,0,1,26,1,21,1,13,2,7,1,13,1,21,1,26,1,31,1,24,2,19,
    1,23,1,30,3,0,1,27,1,21,1,13,2,7,1,13,1,19,1,24,1,30,1,27,1,21,1,13,2,7,1,13,1,19,1,25,1,31,18,0,
    1,28,1,21,1,13,1,19,1,27,5,0,1,29,1,21,1,13,2,7,1,13,1,21,2,29,1,23,2,19,1,13,3,7,2,13,1,19,1,21,
    1,24,1,31,15,0,1,29,1,23,1,19,1,13,1,7,1,13,1,21,1,27,6,0,1,29,1,23,1,19,1,7,3,2,1,7,1,19,1,24,
    1,31,15,0,1,30,1,23,1,19,1,13,2,7,1,13,1,19,1,24,1,31,5,0,1,25,2,19,1,21,1,28,3,0,1,29,1,23,1,13,
    2,7,1,13,1,19,1,23,1,29,2,0,1,28,1,23,1,13,3,2,1,4,1,19,1,23,1,30,4,0,1,29,1,24,1,19,1,7,4,2,
    1,7,1,19,1,24,1,31,2,0,1,28,1,23,1,19,2,13,3,7,2,13,1,19,1,21,1,25,1,31,1,0,1,27,1,13,3,1,1,2,
    1,24,1,31,8,0,1,31,1,29,2,27,1,28,2,31,1,0,2,31,1,30,1,31,5,0,1,31,1,29,2,27,1,28,2,31,2,0,1,31,
    1,28,2,27,1,28,2,31,20,0,1,31,1,28,2,31,6,0,1,31,1,28,2,27,1,28,1,31,2,0,2,31,1,29,1,28,3,27,1,28,
    1,29,3,31,17,0,2,31,2,27,1,28,1,31,8,0,2,31,1,27,3,25,1,27,2,31,17,0,2,31,3,27,1,28,2,31,7,0,1,31,
    1,29,1,31,5,0,1,31,1,29,2,27,1,28,2,31,4,0,1,31,1,29,1,26,2,25,1,26,2,31,6,0,2,31,1,27,3,25,1,26,
    1,27,2,31,4,0,2,31,1,29,1,28,3,27,1,28,1,29,3,31,3,0,1,26,1,23,1,21,1,23,1,26,1,31,227,0,3,31,237,0
};

static u16 blockPx[16 * 16], spikePx[16 * 16], groundPx[32 * 32];
static u8 blockA32[16 * 16];                       // block opacity rescaled to 0..32 (filled at start-up)
static u16 pausePx[PAUSE_IMG_W * PAUSE_IMG_H];      // 0 = transparent

static u16 shade(int l, int r, int g, int b) {
    return (u16)COL(r * l / 31, g * l / 31, b * l / 31);
}

static void loadTextures(void) {
    for (int i = 0; i < 16 * 16; i++) {
        blockPx[i] = shade(blockTex[i], BLOCK_TINT_R, BLOCK_TINT_G, BLOCK_TINT_B);
        blockA32[i] = (u8)((blockAlpha[i] * 32 + 15) / 31);
        spikePx[i] = spikeTex[i] == 255 ? 0 : shade(spikeTex[i], SPIKE_TINT_R, SPIKE_TINT_G, SPIKE_TINT_B);
    }
    for (int i = 0; i < 32 * 32; i++)
        groundPx[i] = shade(groundTex[i], GROUND_TINT_R, GROUND_TINT_G, GROUND_TINT_B);
    int k = 0;
    for (unsigned i = 0; i + 1 < sizeof(pauseRle); i += 2)
        for (int n = 0; n < pauseRle[i] && k < PAUSE_IMG_W * PAUSE_IMG_H; n++)
            pausePx[k++] = pausePal[pauseRle[i + 1]];
}

// Draw a 16x16 texture whose pixels have an opacity (0-31), blending it over what is already on screen.
// Blend two RGB555 colours with no division. a = 0..32 (32 = all fg). The three colour channels are spread
// into separate fields of one 32-bit word, so a single multiply blends all of them at once.
static inline u16 blend555(u16 fg, u16 bg, u32 a) {
    u32 f = fg & 0x7FFF, b = bg & 0x7FFF;
    f = (f | (f << 16)) & 0x03E07C1FU;
    b = (b | (b << 16)) & 0x03E07C1FU;
    u32 r = ((f * a + b * (32 - a)) >> 5) & 0x03E07C1FU;
    return (u16)(r | (r >> 16) | 0x8000);
}


// Draw a 16x16 texture (0 = transparent), optionally upside down.


// ---------- tiny 5x9 bitmap font (only the letters we need) ----------
typedef struct { char c; u8 r[9]; } Glyph;
static const Glyph font[] = {
    {'D', {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E,0x00,0x00}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E,0x00,0x00}},
    {'I', {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F,0x00,0x00}},
    {'j', {0x02,0x00,0x06,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'u', {0x00,0x00,0x11,0x11,0x11,0x13,0x0D,0x00,0x00}},
    {'m', {0x00,0x00,0x1A,0x15,0x15,0x15,0x15,0x00,0x00}},
    {'p', {0x00,0x00,0x16,0x19,0x11,0x11,0x1E,0x10,0x10}},
    {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10,0x00,0x00}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F,0x00,0x00}},
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11,0x00,0x00}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04,0x00,0x00}},
    {'C', {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F,0x00,0x00}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E,0x00,0x00}},
    {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11,0x00,0x00}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E,0x00,0x00}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11,0x00,0x00}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E,0x00,0x00}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F,0x00,0x00}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11,0x00,0x00}},
    {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10,0x00,0x00}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F,0x00,0x00}},
    {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0x00,0x00}},
    {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C,0x00,0x00}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D,0x00,0x00}},
    {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11,0x00,0x00}},
    {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04,0x00,0x00}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11,0x00,0x00}},
    {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11,0x00,0x00}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F,0x00,0x00}},
    {'%', {0x19,0x1A,0x02,0x04,0x08,0x0B,0x13,0x00,0x00}},
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E,0x00,0x00}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E,0x00,0x00}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F,0x00,0x00}},
    {'3', {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E,0x00,0x00}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02,0x00,0x00}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E,0x00,0x00}},
    {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E,0x00,0x00}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08,0x00,0x00}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E,0x00,0x00}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C,0x00,0x00}},
    {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04,0x00,0x00}},
};

static int textWidth(const char *s, int scale) { return ((int)strlen(s) * 6 - 1) * scale; }

static void drawText(const char *s, int x, int y, int scale, u16 c) {
    for (; *s; s++, x += 6 * scale) {
        for (unsigned k = 0; k < sizeof(font) / sizeof(font[0]); k++) {
            if (font[k].c != *s) continue;
            for (int row = 0; row < 9; row++)
                for (int col = 0; col < 5; col++)
                    if (font[k].r[row] & (1 << (4 - col)))
                        rect(x + col * scale, y + row * scale, scale, scale, c);
            break;
        }
    }
}

// ---------- logo (run-length encoded, 31 colours) ----------
#define LOGO_W 240
#define LOGO_H 50
static const u16 logoPal[32] = { 0x0000, 0xFFFF, 0xB7FC, 0xAFFA, 0xABF9, 0xABF9, 0xABF9, 0xABF9, 0xA3F6, 0x9BF1, 0x9BF1, 0x9BF1, 0x9BF0, 0xEFDE, 0xABF9, 0xA3F6, 0x9BF0, 0xD379, 0xD6F7, 0x972E, 0x92AC, 0x9E6D, 0xA9EE, 0x9969, 0x90E6, 0x88A4, 0x8863, 0x8021, 0x8000, 0x8000, 0x8000, 0x8000 };
static const u8 logoRle[] = {
    1,0,34,1,12,0,20,1,13,0,8,1,13,0,31,1,3,0,9,1,13,0,9,1,14,0,16,1,6,0,28,1,10,0,2,1,1,23,30,26,
    1,23,1,13,1,1,10,0,1,1,1,18,19,22,2,1,10,0,1,1,1,18,7,22,2,1,10,0,1,1,1,18,1,24,12,26,1,23,1,18,
    1,1,1,18,12,22,1,18,1,1,1,0,2,1,1,18,6,22,1,18,1,1,11,0,1,1,1,18,1,25,6,26,1,22,1,1,12,0,2,1,
    1,22,12,26,1,25,1,22,1,1,4,0,1,1,1,13,1,23,24,26,1,23,2,1,9,0,1,1,1,23,32,31,1,23,1,1,9,0,1,1,
    1,18,20,31,1,25,1,1,9,0,1,1,1,18,8,31,1,25,1,1,10,0,1,1,1,26,14,31,1,25,1,22,14,31,1,22,2,1,1,23,
    8,31,1,22,1,1,9,0,1,1,1,18,9,31,1,18,1,13,11,0,1,1,1,22,15,31,1,18,1,13,3,0,1,1,1,25,26,31,1,23,
    1,1,9,0,1,13,1,26,1,28,1,18,29,17,1,27,1,29,1,13,9,0,1,1,1,25,1,28,18,22,1,24,1,31,2,18,8,0,1,1,
    1,25,1,28,6,22,1,24,1,31,2,18,9,0,1,18,1,31,1,24,12,17,1,25,2,31,1,27,12,22,1,27,1,28,1,1,1,13,1,31,
    1,26,6,22,1,27,1,28,1,13,9,0,1,1,1,22,1,28,1,22,5,17,1,22,1,28,1,23,1,1,11,0,1,1,1,24,1,28,1,18,
    11,17,1,22,1,28,1,22,1,13,3,0,1,13,1,31,1,25,24,17,2,27,1,13,9,0,1,1,1,26,1,31,1,17,28,3,1,14,1,27,
    1,28,1,13,9,0,1,1,1,25,1,31,1,17,17,2,1,23,1,28,1,18,1,13,8,0,1,1,1,25,1,31,1,17,5,2,1,23,1,28,
    1,18,1,17,9,0,1,18,1,30,1,24,1,2,1,7,10,3,1,25,1,30,1,28,1,26,12,2,1,27,1,29,1,13,1,18,1,30,1,24,
    6,2,1,27,1,31,1,13,9,0,1,1,1,22,1,31,1,22,1,2,1,7,2,3,1,2,1,19,1,31,1,23,1,13,11,0,1,1,1,24,
    1,31,1,17,1,2,9,3,1,2,1,21,1,31,1,22,1,13,3,0,1,13,1,30,1,25,1,2,1,5,21,3,1,14,1,28,1,27,1,13,
    9,0,1,1,1,26,1,31,1,17,28,14,1,15,1,27,1,28,1,13,9,0,1,1,1,25,1,31,1,17,16,7,1,3,1,23,1,31,1,18,
    1,13,8,0,1,1,1,25,1,31,1,17,1,5,3,7,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,9,14,1,4,
    1,25,2,31,1,26,1,2,10,7,1,15,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,15,3,7,1,15,1,27,1,29,1,13,9,0,
    1,1,1,22,1,31,1,22,1,2,1,7,2,14,1,3,1,19,1,31,1,23,1,1,11,0,1,1,1,24,1,31,1,18,1,3,9,14,1,3,
    1,21,1,31,1,22,1,1,3,0,1,13,1,31,1,25,1,2,1,7,21,14,1,15,1,28,1,27,1,13,9,0,1,1,1,26,1,31,6,19,
    1,6,1,5,9,6,1,4,1,15,5,19,1,4,3,6,1,4,1,14,1,27,1,28,1,18,3,13,7,1,1,25,1,31,1,17,1,3,1,14,
    1,6,1,14,1,4,1,15,1,19,8,16,1,19,1,15,1,24,1,31,1,18,1,13,4,0,5,1,1,25,1,31,1,17,1,3,1,14,1,6,
    1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,
    6,6,1,14,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,1,14,1,4,1,14,1,27,1,31,1,13,6,1,
    4,13,1,22,1,30,1,22,1,2,1,7,1,4,1,14,1,3,1,19,1,30,1,24,4,13,1,1,2,0,2,1,4,13,1,24,1,30,1,18,
    1,3,1,7,7,6,1,14,1,3,1,21,1,30,1,23,5,13,1,31,1,25,1,2,1,7,1,14,7,6,1,4,1,14,5,19,1,15,1,3,
    3,6,1,4,1,15,1,28,1,27,4,13,2,1,4,0,1,1,1,26,1,31,1,20,5,19,1,6,1,5,9,6,1,4,1,15,5,19,1,4,
    3,6,1,4,1,14,1,27,1,31,3,28,1,27,1,23,1,1,1,18,3,22,1,23,1,27,1,28,1,17,1,3,1,14,2,6,1,4,1,16,
    11,19,1,24,1,31,1,18,1,13,2,0,1,18,1,1,1,18,3,22,1,23,1,27,1,28,1,17,1,3,1,14,1,6,1,14,1,3,1,23,
    1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,
    1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,1,6,1,4,1,14,1,26,1,28,2,23,2,22,1,18,1,1,1,18,1,26,
    1,27,3,28,1,31,1,22,1,2,1,7,1,4,1,14,1,3,1,19,1,31,1,30,2,28,1,27,1,26,1,22,3,1,1,22,2,27,2,28,
    2,31,1,18,1,3,1,7,7,6,1,14,1,3,1,21,1,31,4,28,1,26,1,22,1,28,1,25,1,2,1,7,1,14,7,6,1,4,1,14,
    5,19,1,15,1,3,3,6,1,4,1,15,1,28,1,31,3,28,1,27,1,23,2,1,3,0,1,13,1,26,1,30,1,19,1,16,1,19,1,16,
    1,19,1,16,1,6,1,5,9,6,1,4,1,15,1,19,2,16,1,19,1,15,1,4,3,6,1,4,1,14,1,26,5,27,1,31,1,26,7,31,
    1,17,1,3,1,14,2,6,1,4,1,15,10,19,1,9,1,24,1,30,1,18,1,13,2,0,1,1,1,18,7,31,1,17,1,3,1,14,1,6,
    1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,
    7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,1,6,1,4,1,14,1,28,6,31,1,23,1,28,1,31,
    5,27,1,22,1,2,1,7,1,4,1,14,1,3,1,19,5,27,1,28,1,31,1,18,1,1,1,22,1,31,6,27,1,17,1,3,1,7,7,6,
    1,14,1,3,1,21,5,27,1,30,2,31,1,25,1,2,1,7,1,14,7,6,1,4,1,7,4,16,1,19,1,15,1,4,3,6,1,4,1,15,
    1,26,5,27,1,31,1,22,1,1,3,0,1,1,1,25,1,31,5,24,1,23,1,14,1,5,8,6,1,14,1,3,1,21,4,24,1,23,1,4,
    3,6,1,4,1,7,1,14,3,2,2,17,1,28,2,31,1,22,1,18,4,22,1,2,1,5,2,6,1,14,1,3,1,19,11,20,1,24,1,31,
    1,18,1,17,2,0,1,1,1,23,1,28,1,22,1,18,4,22,1,17,1,4,2,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,
    1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,
    1,24,1,2,1,7,1,4,1,6,1,4,1,7,1,21,5,22,1,28,2,31,1,23,1,17,5,2,1,3,1,7,1,4,1,6,1,4,1,7,
    1,2,1,17,2,2,1,17,1,22,1,28,1,22,1,1,1,23,1,28,1,22,1,17,5,2,1,14,9,6,1,4,1,14,4,2,1,17,1,22,
    1,28,1,31,1,25,1,2,1,7,1,14,7,6,1,4,1,15,5,24,1,19,1,3,1,14,2,6,1,4,1,7,1,14,1,17,2,2,1,17,
    1,18,1,28,1,24,1,13,3,0,1,1,1,18,6,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,24,4,31,1,25,1,2,1,7,
    1,4,3,6,1,4,2,5,1,7,1,3,1,15,1,31,1,28,1,30,1,18,5,2,1,3,3,6,1,14,1,3,1,24,12,31,1,27,1,13,
    1,18,2,0,1,1,1,23,1,31,1,18,5,2,1,3,3,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,
    1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,
    1,4,3,6,1,3,4,2,1,14,1,31,1,28,1,30,1,23,1,2,1,7,3,5,1,7,5,6,1,4,3,5,1,6,1,3,1,21,1,31,
    1,22,1,1,1,23,1,31,1,22,1,2,1,7,3,5,1,7,6,4,5,6,1,4,3,5,1,6,1,3,1,23,2,31,1,25,1,2,1,7,
    1,14,6,6,1,14,1,3,1,15,5,31,1,22,1,2,1,7,4,6,1,4,2,5,1,7,1,3,1,15,1,31,1,24,1,13,4,0,1,1,
    1,13,3,18,1,22,1,28,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,28,2,22,1,28,1,24,1,2,1,7,1,4,6,6,
    1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,3,4,7,4,6,1,14,1,3,1,23,1,28,1,25,9,24,1,23,1,18,1,13,3,0,
    1,1,1,23,1,31,1,18,1,3,4,7,4,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,
    1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,3,6,
    1,14,3,7,1,14,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,14,2,6,1,14,9,6,1,14,1,3,1,21,1,31,1,22,1,1,
    1,23,1,31,1,22,1,2,1,7,1,14,1,6,2,14,5,15,1,14,1,4,8,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,
    6,6,1,14,1,3,1,15,1,28,1,27,1,18,1,23,1,28,1,22,1,2,1,7,7,6,1,14,1,3,1,15,1,31,1,24,1,13,6,0,
    1,1,1,13,1,1,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,1,7,
    1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,7,6,1,14,1,3,1,23,1,31,1,18,16,1,1,23,1,31,
    1,18,1,2,1,14,7,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,
    1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,
    1,31,1,28,1,31,1,23,1,2,1,7,1,4,12,6,1,14,1,3,1,21,1,28,1,23,1,13,1,23,1,28,1,22,1,2,1,7,2,6,
    1,3,1,15,5,19,1,15,1,3,8,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,6,6,1,14,1,3,1,15,1,28,1,27,
    1,13,1,22,1,28,1,22,1,2,1,7,7,6,1,14,1,3,1,15,1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,
    7,6,1,14,1,3,1,23,1,31,2,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,
    1,14,7,6,1,14,1,3,1,23,1,28,1,25,12,24,3,23,1,22,1,24,1,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,
    2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,
    1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,12,6,
    1,14,1,3,1,21,5,31,1,22,1,2,1,7,2,6,1,3,1,15,5,19,1,15,1,3,8,6,1,14,1,3,1,23,2,31,1,25,1,2,
    1,7,1,14,6,6,1,14,1,3,1,15,5,31,1,22,1,2,1,7,7,6,1,14,1,3,1,15,1,31,1,24,1,13,9,0,1,13,1,31,
    1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,
    1,31,1,28,1,31,1,18,1,2,1,14,7,6,1,14,1,3,1,24,20,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,2,18,
    9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,
    1,13,1,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,12,6,1,14,
    1,3,1,21,1,26,1,25,1,26,1,25,1,26,1,18,1,2,1,7,2,6,1,4,1,15,5,19,1,15,1,4,8,6,1,14,1,3,1,23,
    2,31,1,25,1,2,1,7,1,14,6,6,1,14,1,3,1,15,1,25,2,26,1,25,1,26,1,22,1,2,1,7,7,6,1,14,1,3,1,15,
    1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,
    1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,8,6,1,4,1,15,17,18,1,25,1,28,1,31,1,18,
    1,2,1,7,7,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,
    1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,
    1,28,1,31,1,23,1,2,1,7,1,4,14,6,1,7,6,2,1,3,2,6,1,14,1,3,1,21,1,25,3,24,1,25,1,21,1,3,1,14,
    7,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,7,6,1,4,1,7,1,3,5,2,1,3,1,7,7,6,1,14,1,3,1,15,
    1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,
    1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,9,6,1,3,17,2,1,24,2,31,1,18,1,2,1,7,
    7,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,
    1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,
    1,23,1,2,1,7,1,4,8,6,7,4,6,7,3,6,1,14,1,3,1,21,5,31,1,22,1,2,1,7,7,6,1,14,1,3,1,23,2,31,
    1,25,1,2,1,7,1,14,10,6,5,7,6,6,4,4,1,3,1,15,1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,
    7,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,
    1,2,1,14,9,6,17,14,1,5,1,25,2,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,2,18,9,0,1,18,1,31,1,24,
    1,2,1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,
    1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,7,6,1,4,1,14,5,15,6,14,1,4,
    3,6,1,14,1,3,1,21,1,28,1,24,1,18,1,23,1,28,1,22,1,2,1,7,7,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,
    1,14,10,6,4,14,1,4,6,6,4,15,1,14,1,19,1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,
    1,3,1,23,1,31,1,18,1,13,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,
    25,6,1,14,1,3,1,24,2,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,1,18,9,1,1,0,1,18,1,31,1,24,1,2,
    1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,
    1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,7,6,1,4,1,15,5,19,1,15,1,3,8,6,
    1,14,1,3,1,21,1,31,1,22,1,1,1,22,1,31,1,22,1,2,1,7,7,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,
    19,6,1,4,1,14,5,19,1,20,1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,
    1,18,1,13,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,25,6,1,14,1,3,
    1,24,2,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,1,18,1,22,6,25,1,23,1,18,1,1,1,18,1,31,1,24,1,2,
    1,7,1,4,8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,
    1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,7,6,1,4,1,15,5,19,1,15,1,3,8,6,
    1,14,1,3,1,21,1,31,1,23,1,1,1,22,1,31,1,22,1,2,1,7,7,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,
    19,6,1,4,1,14,5,19,1,20,1,31,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,1,14,7,6,1,14,1,3,1,23,1,31,
    1,18,1,13,1,31,1,24,1,2,1,7,1,4,6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,14,25,6,1,14,1,3,
    1,24,2,31,1,18,1,2,1,7,7,6,1,14,1,3,1,23,1,31,1,27,8,31,1,28,1,13,1,18,1,31,1,24,1,2,1,7,1,4,
    8,6,1,3,1,25,2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,1,4,
    6,6,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,2,1,7,1,4,7,6,1,4,1,15,5,19,1,15,1,4,8,6,1,14,1,3,
    1,21,1,31,1,23,1,1,1,22,1,31,1,22,1,2,1,7,7,6,1,14,1,3,1,23,2,31,1,25,1,2,1,7,1,14,20,6,1,14,
    5,19,1,20,1,28,1,24,1,13,9,0,1,13,1,31,1,26,1,2,1,7,8,4,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,24,
    1,2,1,7,7,4,1,14,1,3,1,15,1,31,1,28,1,31,1,18,1,2,1,7,25,6,1,14,1,3,1,24,2,31,1,18,1,2,1,7,
    7,6,1,14,1,3,1,23,2,31,1,28,1,18,5,17,1,23,1,31,1,18,1,13,1,31,1,24,1,2,1,7,8,4,1,14,1,3,1,25,
    2,31,1,26,1,2,1,7,1,14,7,6,1,4,1,14,1,27,1,29,1,13,1,18,1,31,1,24,1,2,1,7,7,6,1,14,1,3,1,15,
    1,31,1,28,1,31,1,23,1,2,1,7,7,4,1,14,1,3,1,19,5,25,1,21,1,3,4,14,4,4,1,14,1,3,1,21,1,31,1,23,
    1,1,1,22,1,31,1,22,1,2,1,7,7,4,1,14,1,3,1,23,2,31,1,25,1,2,1,7,10,4,10,14,1,3,1,15,6,25,1,31,
    1,23,1,1,9,0,1,13,1,31,1,26,1,14,9,6,1,14,1,3,1,23,1,31,1,18,1,13,1,31,1,25,9,6,1,7,1,6,1,15,
    1,31,1,28,1,31,1,19,1,3,1,14,26,4,1,3,1,24,2,31,1,21,1,3,1,14,7,4,1,14,1,3,1,23,1,31,1,28,1,31,
    1,15,1,3,2,4,1,6,1,3,1,23,1,30,2,18,1,31,1,25,12,6,1,25,2,31,1,26,1,14,1,3,8,4,1,3,1,14,1,27,
    1,29,1,13,1,18,1,31,1,25,1,3,1,5,7,4,1,14,1,3,1,15,1,31,1,28,1,31,1,23,1,4,1,14,7,6,1,14,1,3,
    1,19,5,31,1,23,1,3,8,6,1,14,1,3,1,21,1,31,1,23,1,1,1,22,1,31,1,21,1,3,1,14,7,6,1,14,1,3,1,23,
    2,31,1,26,1,6,1,7,21,6,1,15,1,28,5,31,1,25,2,13,9,0,1,13,1,31,1,27,1,16,9,9,1,16,1,9,1,24,1,31,
    1,18,1,13,1,31,1,25,1,9,1,10,7,9,1,11,1,9,1,19,1,31,1,28,1,31,1,20,1,15,27,9,1,8,1,25,2,31,1,20,
    1,8,9,9,1,8,1,24,1,31,1,28,1,31,1,19,1,9,1,16,1,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,1,9,
    1,10,8,9,1,10,1,9,1,25,2,31,1,27,1,16,11,9,1,27,1,29,1,1,1,13,1,31,1,25,10,9,1,8,1,19,1,31,1,28,
    1,31,1,24,1,9,1,16,7,9,1,16,1,9,1,20,1,30,1,24,1,18,1,22,1,30,1,23,1,16,4,19,1,16,3,9,1,16,1,9,
    1,20,1,31,1,23,1,1,1,23,1,31,1,20,1,9,1,16,7,9,1,16,1,9,1,23,2,31,1,26,1,11,10,9,1,16,12,19,1,28,
    1,27,4,18,1,1,1,13,10,0,1,13,1,31,1,27,1,16,9,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,1,9,9,11,
    1,9,1,19,1,31,1,28,1,31,1,23,17,20,1,16,10,12,1,11,1,25,2,31,1,20,1,9,1,16,7,12,1,16,1,9,1,24,1,31,
    1,28,1,31,1,19,1,9,2,11,1,16,1,9,1,24,1,28,2,22,1,28,1,25,1,9,10,11,1,9,1,25,2,31,1,27,5,20,1,19,
    5,12,1,16,1,27,1,29,1,13,1,18,1,31,1,25,1,11,9,12,1,11,1,19,1,31,1,28,1,31,1,24,1,9,1,16,7,11,1,16,
    1,9,1,20,1,31,1,23,1,1,1,22,1,31,1,24,5,20,1,19,1,9,2,11,1,16,1,9,1,20,1,31,1,23,1,1,1,23,1,31,
    1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,11,11,1,16,12,20,1,28,1,27,1,1,3,18,12,0,1,13,1,31,1,27,
    1,16,9,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,1,9,9,11,1,9,1,19,1,31,1,28,1,31,1,23,17,20,1,16,
    1,9,9,11,1,9,1,25,2,31,1,20,1,9,1,16,7,11,1,16,1,9,1,24,1,31,1,28,1,31,1,19,1,9,2,11,1,16,1,9,
    1,24,4,31,1,25,1,9,10,11,1,9,1,25,2,31,1,27,6,20,1,9,3,11,1,9,1,16,1,27,1,31,2,27,1,31,1,25,1,9,
    9,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,7,11,1,16,1,9,1,20,1,31,1,24,1,1,1,22,1,31,1,24,5,20,
    1,19,1,9,2,11,1,16,1,9,1,20,1,31,1,23,1,1,1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,
    11,11,1,16,12,20,1,28,1,27,1,13,15,0,1,13,1,31,1,27,1,16,9,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,
    1,9,9,11,1,9,1,19,1,31,1,28,1,30,1,20,1,19,16,20,1,16,1,9,9,11,1,9,1,25,2,31,1,20,1,9,1,16,7,11,
    1,16,1,9,1,24,1,31,1,28,1,31,1,19,1,9,3,11,1,9,1,23,4,24,1,23,1,9,10,11,1,9,1,25,1,31,1,28,1,27,
    5,20,1,19,4,11,1,9,1,16,1,27,1,28,2,31,1,28,1,25,1,9,9,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,
    7,11,1,16,1,9,1,20,1,31,1,24,1,1,1,22,1,28,1,24,5,20,1,19,1,9,2,11,1,16,1,9,1,20,1,31,1,23,1,1,
    1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,11,11,1,16,12,20,1,28,1,27,1,13,15,0,1,13,1,31,
    1,27,1,16,9,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,1,9,8,11,1,16,1,9,1,19,3,31,1,25,17,24,1,19,
    1,9,8,11,1,16,1,9,1,25,2,31,1,20,1,9,1,16,7,11,1,16,1,9,1,24,1,31,1,28,1,31,1,19,1,9,4,11,6,9,
    11,11,1,9,1,25,2,31,1,28,5,24,1,23,1,9,5,11,5,19,1,16,10,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,
    7,11,1,16,1,9,1,20,1,31,1,24,1,1,1,18,1,31,6,27,1,20,1,9,1,16,1,11,1,16,1,9,1,20,1,31,1,23,1,1,
    1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,16,12,27,1,31,1,24,1,1,15,0,1,13,
    1,31,1,27,1,16,9,11,1,16,1,9,1,24,1,31,2,18,1,31,1,25,1,9,5,11,5,9,1,19,1,31,2,27,18,31,1,19,1,9,
    5,11,3,9,1,10,1,9,1,25,2,31,1,20,1,9,1,16,4,11,3,9,1,11,1,9,1,24,1,31,1,28,1,31,1,19,1,9,5,11,
    4,16,7,11,6,9,1,25,1,29,1,23,6,31,1,25,1,9,1,10,15,9,5,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,
    4,11,3,9,1,11,1,9,1,20,1,31,1,23,2,1,1,22,1,28,5,31,1,20,1,9,1,11,1,9,1,11,1,9,1,20,1,31,1,23,
    1,1,1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,19,12,31,1,25,2,13,15,0,1,13,
    1,31,1,27,1,16,9,11,1,16,1,9,1,24,1,31,1,18,1,13,1,31,1,25,1,9,5,11,5,19,1,20,1,31,1,25,1,13,9,18,
    7,22,1,26,1,28,1,19,1,9,4,11,6,16,1,25,2,31,1,20,1,9,1,16,3,11,6,16,1,24,1,31,1,28,1,31,1,19,1,9,
    16,11,6,19,1,25,1,31,2,18,1,22,1,18,2,22,1,28,1,25,18,16,4,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,
    3,11,1,16,5,19,1,20,1,31,1,23,1,13,1,18,1,1,4,13,1,23,1,30,1,20,5,19,1,23,1,31,1,23,1,1,1,23,1,31,
    1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,16,1,28,1,27,1,18,11,13,16,0,1,13,1,31,1,27,
    1,16,9,11,1,16,1,9,1,24,1,28,2,22,1,28,1,25,1,9,4,11,1,16,6,20,1,31,1,25,1,1,9,13,6,1,1,13,1,25,
    1,30,1,19,1,9,3,11,1,9,1,19,5,20,1,26,2,31,1,20,1,9,1,16,2,11,1,9,1,19,5,20,1,25,1,31,1,30,1,31,
    1,19,1,9,15,11,1,16,6,20,1,26,1,31,1,18,3,13,1,1,1,13,1,31,1,26,17,20,1,19,1,9,3,11,1,9,1,19,1,31,
    1,28,1,31,1,24,1,9,1,16,2,11,1,9,1,16,5,20,1,23,1,31,1,23,1,1,5,0,1,1,1,22,1,31,1,23,5,20,1,23,
    1,31,1,23,1,1,1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,16,1,31,1,26,1,1,
    27,0,1,13,1,31,1,27,1,16,9,11,1,16,1,9,1,24,4,31,1,26,1,9,4,11,1,16,6,20,1,31,1,25,1,13,9,0,1,13,
    1,18,1,25,6,31,1,19,1,9,3,11,1,9,1,19,5,20,1,26,2,31,1,20,1,9,1,16,2,11,1,9,1,19,5,20,1,25,1,31,
    1,30,1,31,1,19,1,9,15,11,1,16,6,20,1,25,1,30,1,18,4,0,1,18,1,31,1,26,17,20,1,19,1,9,3,11,1,9,1,19,
    1,31,1,28,1,31,1,24,1,9,1,16,2,11,1,9,1,16,5,20,1,23,1,31,1,23,1,1,5,0,1,1,1,22,1,31,1,23,1,19,
    3,20,1,19,1,23,1,31,1,22,1,1,1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,16,
    1,31,1,26,1,13,27,0,1,13,1,31,1,27,1,16,9,11,1,16,1,9,1,20,4,24,1,23,1,9,4,11,1,16,6,20,1,28,1,25,
    1,13,9,0,1,1,1,25,1,31,6,27,1,19,1,9,3,11,1,9,1,19,4,20,1,19,1,25,2,31,1,20,1,9,1,16,2,11,1,9,
    1,19,4,20,1,19,1,25,2,28,1,31,1,19,1,9,15,11,1,16,6,20,1,25,1,31,2,18,3,0,1,18,1,30,1,25,1,19,16,20,
    1,19,1,9,3,11,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,2,11,1,9,1,16,5,20,1,23,1,28,1,23,1,13,5,0,
    1,1,1,22,1,28,1,23,5,20,1,23,1,28,1,23,1,1,1,23,1,31,1,20,1,9,1,16,7,11,1,16,1,9,1,23,2,31,1,26,
    10,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,1,31,1,27,1,16,11,11,6,9,4,11,1,9,1,16,1,27,5,28,1,31,1,23,
    1,1,9,0,1,13,1,31,1,27,7,16,3,11,1,16,1,9,1,23,1,25,2,24,1,25,1,24,1,27,2,31,1,20,1,9,1,16,1,11,
    1,16,1,9,1,20,1,25,2,24,1,25,1,24,1,27,3,31,1,19,1,9,1,16,13,11,1,9,1,16,1,27,5,28,1,31,1,27,1,13,
    4,0,1,13,1,31,1,27,16,24,1,25,1,23,1,9,1,16,1,11,1,16,1,9,1,19,1,31,1,28,1,31,1,24,1,9,1,16,1,11,
    1,16,1,9,1,19,6,28,1,31,1,22,1,13,5,0,1,1,1,18,1,31,7,28,1,31,1,18,1,1,1,23,1,31,1,20,1,9,1,16,
    7,11,1,16,1,9,1,23,2,31,1,26,10,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,1,31,1,27,1,11,5,9,6,11,6,16,
    5,9,1,16,1,27,1,31,3,28,1,27,1,23,1,1,1,18,9,0,1,13,1,28,1,27,1,16,9,9,1,11,1,9,1,24,6,31,1,28,
    1,31,1,20,1,9,1,11,1,9,1,11,1,9,1,23,6,31,1,23,1,26,1,31,1,19,16,9,1,16,1,27,1,31,3,28,1,27,1,25,
    1,18,1,1,4,0,1,1,1,22,18,31,1,24,1,9,1,11,3,9,1,19,1,31,1,28,1,31,1,24,1,9,1,11,3,9,1,19,2,31,
    2,28,2,27,1,22,1,1,1,18,6,0,1,1,1,22,2,27,3,28,2,27,1,22,2,1,1,22,1,31,1,20,1,9,1,16,3,11,4,9,
    1,11,1,9,1,23,2,31,1,26,6,9,4,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,1,31,1,27,6,19,1,9,11,11,6,19,
    1,27,1,28,1,18,3,13,1,1,1,13,10,0,1,13,1,28,1,27,1,19,11,16,1,24,1,30,1,23,4,18,1,23,1,31,1,20,5,16,
    1,23,1,30,1,23,4,18,1,1,1,26,1,31,1,20,17,19,1,27,1,28,1,18,5,13,6,0,1,1,16,18,1,22,1,30,1,24,5,16,
    1,19,1,31,1,30,1,31,1,24,5,19,1,20,1,31,1,26,4,13,1,1,1,18,8,0,1,1,7,13,1,1,1,18,1,1,1,22,1,31,
    1,20,1,9,1,16,2,11,1,9,1,16,5,19,1,24,2,31,1,27,6,19,1,9,3,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,
    1,31,1,27,6,20,1,9,11,11,6,20,2,28,1,13,15,0,1,13,2,28,12,20,1,24,1,31,1,18,1,1,2,13,1,1,1,23,1,31,
    1,23,5,20,1,24,1,31,1,22,1,1,2,13,1,18,1,1,1,26,1,31,18,20,1,28,1,27,1,13,13,0,1,13,1,18,12,13,1,1,
    1,18,1,31,1,25,6,20,1,31,1,30,1,31,1,25,6,20,1,31,1,25,1,1,23,0,1,1,1,22,1,31,1,20,1,9,1,16,2,11,
    1,9,1,19,5,20,1,24,2,31,1,27,6,20,1,9,3,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,1,30,1,27,5,20,1,19,
    1,9,11,11,1,19,5,20,2,28,1,13,15,0,1,13,2,28,12,20,1,24,1,31,2,18,2,0,1,1,1,23,1,31,1,23,5,20,1,24,
    1,31,1,22,1,13,3,0,1,13,1,25,1,31,18,20,1,28,1,27,1,13,27,0,2,18,1,31,1,25,6,20,1,31,1,28,1,30,1,25,
    1,19,5,20,1,31,1,25,1,13,23,0,1,1,1,22,1,31,1,20,1,9,1,16,2,11,1,9,1,19,4,20,1,19,1,24,1,31,1,30,
    1,27,5,20,1,19,1,9,3,11,1,9,1,16,1,31,1,26,1,13,27,0,1,13,1,31,1,27,6,20,1,9,11,11,6,20,1,27,1,29,
    1,13,15,0,1,13,1,29,1,27,11,20,1,19,1,24,1,28,1,18,1,13,2,0,1,1,1,23,1,28,1,23,1,19,3,20,1,19,1,24,
    1,28,1,22,1,13,3,0,1,1,1,26,1,28,1,23,17,20,1,27,1,28,1,13,28,0,1,18,1,28,1,25,1,19,5,20,1,30,2,31,
    1,25,5,20,1,23,1,28,1,25,1,13,23,0,1,1,1,22,1,31,1,20,1,9,1,16,2,11,1,9,1,19,5,20,1,24,1,30,1,31,
    1,27,6,20,1,9,3,11,1,9,1,16,1,31,1,26,1,13,27,0,1,1,1,24,6,31,1,25,1,9,1,16,9,11,1,9,1,25,6,31,
    1,24,1,1,15,0,1,1,1,26,1,31,12,25,1,27,1,31,2,18,2,0,1,1,1,22,1,31,6,25,1,26,1,31,1,18,1,13,3,0,
    1,1,1,22,20,31,1,23,1,1,28,0,1,18,1,31,1,27,6,25,1,31,1,26,1,28,8,31,1,22,1,1,23,0,1,1,1,22,1,31,
    1,20,1,9,1,16,1,11,1,16,1,9,1,20,1,31,1,28,5,31,1,28,6,31,1,24,1,9,1,16,1,11,1,16,1,9,1,16,1,31,
    1,26,1,13,27,0,1,1,1,13,1,23,3,26,1,27,1,31,1,25,12,9,1,25,1,31,1,27,3,26,1,23,1,1,1,13,15,0,1,1,
    1,18,1,28,13,31,1,22,1,1,3,0,2,13,1,25,7,31,1,23,1,1,1,18,3,0,2,1,1,22,18,26,1,23,1,1,1,13,28,0,
    1,1,1,22,7,31,1,26,1,13,1,18,1,24,6,26,1,22,1,1,1,18,23,0,1,1,1,22,1,31,1,20,1,9,1,11,1,9,1,11,
    1,9,1,20,1,31,1,27,3,26,1,25,1,18,1,13,1,23,3,26,1,27,1,31,1,24,1,9,1,11,3,9,1,16,1,31,1,26,1,13,
    28,0,2,1,3,13,1,18,1,31,1,25,1,16,1,19,8,16,1,19,1,16,1,25,1,31,1,18,3,13,1,1,1,13,17,0,1,1,1,13,
    13,18,1,1,1,18,4,0,2,1,7,18,1,1,1,18,5,0,2,1,18,13,1,1,1,13,30,0,1,1,1,13,6,18,10,13,1,1,1,18,
    24,0,1,1,1,22,1,31,1,20,1,16,1,19,1,16,1,19,1,16,1,20,1,31,1,23,4,13,1,1,1,13,1,1,3,13,1,18,1,31,
    1,24,1,16,1,19,1,16,1,19,1,16,1,19,1,31,1,26,1,13,32,0,2,18,1,31,1,25,12,20,1,26,1,31,1,13,1,18,24,0,
    12,18,9,0,6,18,62,0,6,18,35,0,1,1,1,22,1,31,1,23,5,20,1,23,1,31,1,22,1,1,8,0,2,18,1,31,1,25,6,20,
    1,31,1,26,1,13,33,0,1,18,1,30,1,25,12,20,1,26,1,30,1,18,155,0,1,1,1,22,1,31,1,23,5,20,1,23,1,31,1,22,
    1,13,9,0,1,18,1,31,1,25,6,20,1,31,1,26,1,13,33,0,1,18,1,31,1,25,12,20,1,26,1,31,1,18,155,0,1,1,1,22,
    1,28,1,23,5,20,1,23,1,28,1,22,1,13,9,0,1,18,1,30,1,25,6,20,1,28,1,27,1,13,33,0,1,13,1,30,1,28,12,26,
    1,31,1,28,1,13,155,0,1,1,1,18,1,31,1,27,5,26,1,27,1,31,1,22,1,13,9,0,1,13,1,31,1,28,6,26,1,31,1,24,
    1,1,33,0,1,1,1,18,1,27,12,31,1,27,1,18,1,1,156,0,1,1,1,23,7,31,1,23,1,1,1,18,9,0,1,1,1,22,1,28,
    6,31,1,26,2,13,34,0,1,1,1,13,1,17,10,13,1,18,1,13,1,1,1,22,156,0,2,1,1,13,1,17,5,13,1,1,1,18,11,0,
    1,1,1,13,1,17,4,13,1,18,1,1,1,13,38,0,1,18,194,0,1,18,255,0,13,0
};
static u16 logoPx[LOGO_W * LOGO_H];       // decoded at start-up, 0 = transparent

static void loadLogo(void) {
    int k = 0;
    for (unsigned i = 0; i + 1 < sizeof(logoRle); i += 2)
        for (int n = 0; n < logoRle[i] && k < LOGO_W * LOGO_H; n++)
            logoPx[k++] = logoPal[logoRle[i + 1]];
}

static void drawLogo(int x, int y) {
    for (int j = 0; j < LOGO_H; j++)
        for (int i = 0; i < LOGO_W; i++) {
            u16 p = logoPx[j * LOGO_W + i];
            if (p) target[(y + j) * SW + x + i] = p;
        }
}

// ---------- scrolling background (run-length encoded, 32 brightness levels) ----------
// The picture is 288 px wide (1.5x bigger than before). Only the rows that fit the screen are stored.
#define BG_W 288
#define BG_H 192
// Colour of the darkest and brightest parts of the picture (each channel 0-31). Change these to re-tint it.
static const u8 bgRle[] = {
    47,5,1,4,1,5,6,6,63,5,1,4,6,6,87,5,7,6,63,5,1,4,6,6,46,5,1,4,7,6,63,5,1,4,6,6,87,5,7,6,63,5,1,4,6,6,47,5,
    7,6,64,5,6,6,87,5,7,6,63,5,1,4,6,6,47,5,78,6,86,5,7,6,63,5,1,4,6,6,47,5,78,6,86,5,7,6,63,5,1,4,6,6,47,5,1,6,
    76,7,1,6,86,5,7,7,64,5,5,7,47,6,1,5,1,6,76,7,85,6,2,5,7,7,62,6,2,5,5,7,47,6,1,5,1,6,6,7,64,6,6,7,86,6,1,5,
    7,7,63,6,1,5,5,7,47,6,1,5,7,7,63,6,1,5,6,7,86,6,1,5,7,7,63,6,1,5,6,7,47,5,7,7,63,6,1,5,6,7,87,6,7,7,63,6,
    1,5,60,7,63,6,1,5,7,7,86,6,7,7,63,6,1,5,60,7,63,6,1,5,7,7,86,6,7,7,63,6,1,5,5,7,55,8,63,6,1,5,1,7,5,8,1,7,
    86,6,7,8,63,6,1,5,60,8,1,7,62,6,1,5,1,7,5,8,1,7,86,6,7,8,63,6,1,5,28,8,25,7,7,8,63,7,1,5,6,8,85,7,2,6,7,8,
    62,7,2,6,27,8,25,7,1,6,1,7,6,8,63,7,1,6,6,8,85,7,2,6,7,8,63,7,1,6,28,8,24,7,1,6,1,7,6,8,63,7,1,6,6,8,86,7,
    1,6,7,8,63,7,1,6,28,8,26,7,6,8,63,7,1,6,6,8,87,7,7,8,63,7,1,6,5,8,22,9,1,8,26,7,6,9,63,7,1,6,1,8,5,9,1,8,
    84,7,1,6,1,7,7,9,63,7,1,6,27,9,1,8,26,7,6,9,63,7,1,6,1,8,5,9,1,8,85,7,1,8,7,9,63,7,1,6,27,9,1,8,26,7,6,9,
    63,7,1,6,100,9,63,7,1,6,27,9,1,8,26,7,6,9,1,8,62,7,1,6,100,9,63,7,1,6,27,9,25,8,1,7,1,8,6,9,63,8,1,6,100,9,62,8,
    1,7,1,6,6,9,17,8,5,9,24,8,1,7,1,8,6,9,63,8,1,6,100,9,63,8,1,7,6,9,16,8,1,7,5,9,24,8,1,7,1,8,6,9,63,8,1,6,
    7,9,85,8,8,9,63,8,1,7,6,9,16,8,1,7,5,9,24,8,1,7,1,8,6,9,63,8,1,7,7,9,86,8,7,9,63,8,1,7,6,9,16,8,1,7,4,10,
    1,9,26,8,6,10,63,8,1,7,1,9,5,10,1,9,86,8,7,10,63,8,1,7,5,10,1,9,16,8,1,7,4,10,1,9,26,8,6,10,63,8,1,7,1,9,5,10,
    1,9,86,8,7,10,63,8,1,7,5,10,1,9,16,8,1,7,4,10,1,9,26,8,6,10,63,8,1,7,6,10,1,9,86,8,7,10,63,8,1,7,5,10,1,9,16,8,
    1,7,4,10,1,9,26,8,6,10,1,9,62,8,1,7,6,10,1,9,86,8,7,10,63,8,1,7,5,10,17,9,1,7,4,10,25,9,1,8,1,9,6,10,63,9,1,7,
    6,10,85,9,2,8,7,10,62,9,1,8,1,7,5,10,17,9,1,8,4,10,25,9,1,8,1,9,6,10,63,9,1,7,6,10,85,9,2,8,7,10,63,9,1,7,6,10,
    16,9,1,8,4,11,1,10,24,9,1,8,1,9,6,11,63,9,1,7,1,10,5,11,86,9,1,8,7,11,63,9,1,8,5,11,1,10,16,9,1,8,4,11,1,10,26,9,
    6,11,63,9,1,8,1,10,5,11,1,10,86,9,7,11,63,9,1,8,5,11,1,10,16,9,1,8,4,11,1,10,26,9,6,11,63,9,1,8,6,11,1,10,86,9,7,11,
    63,9,1,8,5,11,1,10,16,9,1,8,4,11,1,10,26,9,6,11,63,9,1,8,6,11,1,10,86,9,7,11,1,9,63,8,5,11,1,10,16,9,1,8,4,11,1,10,
    26,9,6,11,63,9,1,8,6,11,1,10,86,9,8,11,63,10,5,11,1,10,16,9,1,8,4,11,1,10,26,9,6,11,63,9,1,8,6,11,1,10,86,9,77,11,16,10,
    1,8,5,11,24,10,1,9,1,10,6,11,63,10,1,8,6,11,85,10,2,9,77,11,16,9,1,8,4,12,1,11,25,9,1,10,6,12,63,10,1,8,1,11,5,12,85,10,
    2,9,76,12,1,11,17,9,4,12,1,11,25,9,1,10,6,12,63,10,1,8,1,11,5,12,85,10,2,9,131,12,63,10,1,8,1,11,5,12,1,11,85,10,1,9,6,12,
    41,11,5,12,19,11,60,12,63,10,1,8,6,12,1,11,85,10,1,9,5,12,1,11,41,10,5,12,1,11,17,10,1,9,1,11,59,12,63,10,1,9,6,12,1,11,86,10,
    6,12,41,10,5,12,1,11,17,10,1,9,60,12,63,10,1,9,6,12,1,11,86,10,6,12,41,10,5,12,1,11,17,10,1,9,60,12,1,11,62,10,1,9,6,12,1,11,
    86,10,6,12,41,10,5,12,1,11,17,10,1,9,6,12,47,10,1,12,6,13,1,11,62,10,1,9,1,12,5,13,1,11,86,10,5,13,1,12,41,10,5,13,1,11,17,10,
    1,9,1,12,4,13,1,12,46,11,1,10,1,12,6,13,63,11,1,9,1,12,5,13,85,11,2,10,5,13,1,12,39,11,2,10,5,13,18,11,1,9,1,12,4,13,1,12,
    46,11,1,10,1,12,6,13,63,11,1,9,6,13,1,12,85,11,1,10,5,13,1,12,40,11,1,10,5,13,18,11,1,9,1,12,4,13,1,12,46,11,1,10,1,12,6,13,
    63,11,1,9,6,13,1,12,85,11,1,10,5,13,1,12,40,11,1,10,5,13,1,12,17,11,1,9,1,12,4,13,1,12,46,11,1,10,7,13,63,11,1,9,6,13,1,12,
    85,11,1,10,5,13,1,12,41,11,5,13,1,12,17,11,1,9,5,13,1,12,46,11,1,10,7,13,63,11,1,9,6,13,1,12,85,11,1,10,6,13,41,11,5,13,1,12,
    17,11,1,10,6,13,46,11,1,10,7,13,63,11,1,9,6,13,1,12,86,11,6,13,41,11,5,13,1,12,17,11,1,10,6,13,46,11,1,10,1,13,6,14,1,12,62,11,
    1,10,1,13,5,14,1,12,86,11,5,14,1,13,41,11,5,14,1,12,17,11,1,10,1,13,4,14,1,13,46,12,1,10,1,13,6,14,63,12,1,10,1,13,5,14,85,12,
    2,11,5,14,1,13,39,12,2,11,5,14,18,12,1,10,1,13,4,14,1,13,46,12,1,10,1,13,6,14,63,12,1,10,1,13,5,14,1,13,84,12,2,11,5,14,1,13,
    39,12,2,11,5,14,18,12,1,10,1,13,4,14,1,13,46,12,1,10,1,13,6,14,63,12,1,10,6,14,1,13,84,12,2,11,5,14,1,13,39,12,2,11,5,14,18,12,
    1,10,1,13,4,14,1,13,46,12,1,11,1,13,6,14,63,12,1,10,6,14,1,13,84,12,2,11,5,14,1,13,39,12,2,11,5,14,1,13,17,12,1,10,1,13,4,14,
    1,13,46,12,1,11,7,14,63,12,1,10,6,14,1,13,85,12,1,11,6,14,41,12,5,14,1,13,17,12,1,10,5,14,1,13,46,12,1,11,7,14,63,12,1,10,6,14,
    1,13,86,12,6,14,41,12,5,14,1,13,17,11,1,10,6,14,46,12,1,11,1,14,6,15,63,12,1,10,1,14,5,15,1,13,86,12,5,15,1,14,41,12,5,15,1,14,
    18,13,1,14,4,15,1,14,46,12,1,11,1,14,6,15,1,13,62,12,1,10,1,14,5,15,1,13,86,12,5,15,1,14,41,12,29,15,1,14,46,13,1,11,1,14,6,15,
    63,13,1,11,1,14,5,15,85,13,2,12,5,15,1,14,39,13,2,12,29,15,1,14,46,13,1,11,1,14,6,15,63,13,1,11,6,15,1,14,84,13,2,12,5,15,1,14,
    39,13,2,12,29,15,1,14,46,13,1,11,1,14,6,15,63,13,1,11,6,15,1,14,84,13,2,12,5,15,1,14,39,13,2,12,5,15,1,14,18,13,5,15,1,14,46,13,
    1,12,7,15,63,13,1,11,6,15,1,14,85,13,1,12,5,15,1,14,40,13,1,12,5,15,1,14,17,13,1,11,5,15,1,14,46,13,1,12,7,15,63,13,1,11,6,15,
    1,14,85,13,1,12,6,15,41,13,5,15,1,14,17,13,1,11,6,15,46,13,1,12,1,15,6,16,63,13,1,11,1,15,5,16,1,14,86,13,5,16,1,15,41,13,5,16,
    1,14,17,13,1,11,1,15,4,16,1,15,46,13,1,12,1,15,6,16,63,13,1,11,1,15,5,16,1,14,86,13,5,16,1,15,41,13,5,16,1,14,17,13,1,11,1,15,
    4,16,1,15,46,13,1,12,1,15,6,16,1,14,62,13,1,11,1,15,5,16,1,14,86,13,5,16,1,15,41,13,5,16,1,14,17,13,1,12,1,15,4,16,1,15,46,13,
    1,12,1,15,6,16,1,14,62,12,1,11,6,16,1,14,86,13,5,16,1,15,41,13,5,16,1,14,17,13,1,12,1,15,4,16,1,15,46,14,1,12,1,15,7,16,63,15,
    6,16,1,15,84,14,2,13,5,16,1,15,39,14,2,13,5,16,18,14,1,12,1,15,4,16,1,15,46,14,1,12,77,16,1,15,84,14,2,13,6,16,39,14,2,13,5,16,
    18,14,1,12,5,16,1,15,46,14,1,13,1,16,76,17,1,15,84,14,2,13,5,17,1,16,39,14,2,13,5,17,1,15,17,14,1,12,1,16,4,17,1,16,46,14,1,13,
    1,16,76,17,1,15,85,14,1,13,5,17,1,16,40,14,1,13,5,17,1,15,17,14,1,12,1,16,4,17,1,16,46,14,1,13,1,16,76,17,1,15,85,14,1,13,5,17,
    1,16,40,14,1,13,5,17,1,15,17,14,1,12,1,16,4,17,1,16,46,14,1,13,1,16,76,17,1,15,86,14,5,17,1,16,41,14,5,17,1,15,17,14,1,12,1,16,
    4,17,1,16,46,14,1,13,1,16,4,17,67,16,5,17,1,15,86,14,5,17,1,16,41,14,5,17,1,15,17,14,1,12,1,16,4,17,1,16,46,14,1,13,1,16,4,17,
    1,16,66,14,5,17,1,16,86,14,5,17,1,16,41,14,5,17,1,15,17,14,1,13,1,16,4,17,1,16,46,15,1,13,5,17,1,16,64,15,2,14,5,17,1,16,84,15,
    2,14,5,17,1,16,39,15,2,14,5,17,18,15,1,13,5,17,1,16,46,15,1,13,1,17,4,18,1,16,64,15,2,14,5,18,1,16,84,15,2,14,5,18,1,17,39,15,
    2,14,5,18,1,16,17,15,1,13,1,17,4,18,1,17,46,15,1,13,1,17,4,18,1,16,65,15,1,14,5,18,1,16,85,15,1,14,5,18,1,17,1,15,40,14,5,18,
    1,16,17,15,1,13,1,17,4,18,1,17,46,15,1,13,1,17,4,18,1,17,65,15,1,14,5,18,1,16,85,15,1,14,5,18,1,17,1,15,39,14,1,15,5,18,1,16,
    18,13,1,17,4,18,1,17,46,15,1,14,1,17,4,18,1,17,65,15,1,14,5,18,1,16,85,15,1,14,53,18,18,17,5,18,1,17,46,15,1,14,1,17,4,18,1,17,
    65,15,1,14,5,18,1,16,85,15,1,14,76,18,1,17,46,15,1,14,1,17,4,18,1,17,65,15,1,14,5,18,1,16,86,15,76,18,1,17,46,16,1,14,5,18,1,17,
    64,16,2,15,5,18,1,17,84,16,2,15,5,18,67,17,4,18,1,17,46,16,1,14,1,18,4,19,1,17,64,16,2,15,5,19,1,17,84,16,2,15,4,19,1,18,66,16,
    1,14,4,19,1,18,46,16,1,14,1,18,4,19,1,17,64,16,2,15,5,19,1,17,84,16,2,15,4,19,1,18,66,16,1,14,4,19,1,18,46,16,1,14,1,18,4,19,
    1,17,64,16,2,15,5,19,1,17,84,16,2,15,4,19,1,18,66,16,1,14,4,19,1,18,46,16,1,14,1,18,4,19,1,18,65,16,1,15,5,19,1,17,85,16,1,15,
    4,19,1,18,66,16,1,14,4,19,1,18,46,16,1,15,1,18,4,19,1,18,65,16,1,15,5,19,1,17,85,16,1,15,4,19,1,18,66,16,1,14,4,19,1,18,1,15,
    46,14,1,18,4,19,1,18,65,16,1,15,5,19,1,17,85,16,1,15,4,19,1,18,66,16,1,14,57,19,1,18,65,16,1,15,5,19,1,18,85,16,1,15,4,19,1,18,
    66,16,1,14,4,19,53,20,1,18,65,16,1,15,5,20,1,18,86,16,4,20,1,18,66,16,1,14,57,20,1,18,64,17,2,16,5,20,1,18,84,17,2,16,4,20,1,19,
    66,17,1,15,57,20,1,18,64,17,2,16,5,20,1,18,84,17,2,16,4,20,1,19,66,17,1,15,57,20,1,19,65,17,1,16,5,20,1,18,84,17,2,16,4,20,1,19,
    66,17,1,15,4,20,1,18,45,17,1,16,6,20,1,19,65,17,1,16,5,20,1,18,84,17,2,16,4,20,1,19,66,17,1,15,4,20,1,18,45,17,1,15,1,19,5,20,
    1,19,65,17,1,16,5,20,1,18,85,17,1,16,4,20,1,19,66,17,1,15,4,20,1,18,45,17,1,15,1,20,5,21,1,19,65,17,1,16,5,21,1,18,85,17,1,16,
    4,20,1,19,66,17,1,15,4,20,1,18,45,17,1,15,1,20,5,21,1,19,65,17,1,16,5,21,1,19,85,17,1,16,4,21,1,19,66,17,1,15,4,21,46,18,1,15,
    1,20,5,21,1,19,64,18,1,17,1,16,5,21,1,19,84,18,2,17,4,21,1,20,66,18,1,15,4,21,46,18,1,15,1,20,5,21,1,19,64,18,2,17,5,21,1,19,
    84,18,2,17,4,21,1,20,66,18,1,16,4,21,1,19,45,18,1,15,1,20,5,21,1,20,64,18,2,17,5,21,1,19,84,18,2,17,4,21,1,20,66,18,1,16,4,21,
    1,19,45,18,1,15,1,20,5,21,1,20,65,18,1,17,5,21,1,19,84,18,2,17,4,21,1,20,66,18,1,16,4,21,1,19,45,18,1,16,1,20,5,21,1,20,65,18,
    1,17,5,21,1,19,85,18,1,17,4,21,1,20,66,18,1,16,4,21,1,19,45,18,1,16,1,21,5,22,1,20,65,18,1,17,5,22,1,19,85,18,1,17,4,22,1,20,
    66,18,1,16,4,22,1,19,45,18,1,16,1,21,5,22,1,20,65,18,1,17,5,22,1,20,85,18,1,17,4,22,1,20,66,18,1,16,4,22,1,19,45,18,1,16,1,21,
    5,22,1,20,65,18,1,17,5,22,1,20,85,18,1,17,4,22,1,20,66,18,1,16,4,22,1,19,45,18,1,16,1,21,5,22,1,20,65,18,1,17,5,22,1,20,85,17,
    1,18,4,22,1,21,66,18,1,16,4,22,46,19,1,16,1,21,5,22,1,20,64,19,2,18,96,22,1,21,66,19,1,16,4,22,1,20,45,19,1,16,1,21,5,22,1,21,
    64,19,2,18,96,22,1,21,66,19,1,16,4,22,1,20,45,19,1,16,1,21,5,22,1,21,64,19,2,18,96,22,1,21,66,19,1,17,4,22,1,20,45,19,1,16,1,22,
    5,23,1,21,65,19,1,18,96,22,1,21,66,19,1,17,4,22,1,20,45,19,1,17,1,22,5,23,1,21,65,19,1,18,5,23,1,20,63,19,5,23,18,21,4,23,1,21,
    66,19,1,17,4,23,1,20,45,19,1,17,1,22,5,23,1,21,65,19,1,18,5,23,1,20,62,19,1,17,5,23,17,19,1,18,4,23,1,22,66,19,1,17,4,23,1,20,
    45,19,1,17,1,22,5,23,1,21,65,19,1,18,5,23,1,20,62,19,1,17,5,23,17,19,1,17,4,23,1,22,66,19,1,17,4,23,1,20,45,19,1,17,1,22,5,23,
    1,21,65,19,1,18,5,23,1,20,62,19,1,17,5,23,17,19,1,17,4,23,1,22,66,19,1,17,4,23,1,21,45,20,1,17,1,22,5,23,1,22,64,20,1,19,1,18,
    5,23,63,20,1,17,5,23,17,20,1,17,4,23,1,22,66,20,1,17,4,23,1,21,45,20,1,17,1,22,5,23,1,22,64,20,1,19,1,18,5,23,63,20,1,18,5,23,
    17,20,1,17,4,23,1,22,66,20,1,17,4,23,1,21,45,20,1,17,1,22,5,24,1,22,64,20,2,19,5,24,63,20,1,18,5,24,17,20,1,17,4,24,1,22,66,20,
    1,18,4,24,1,21,45,20,1,17,1,23,5,24,1,22,65,20,1,19,5,24,63,20,1,18,5,24,17,20,1,18,4,24,1,22,66,20,1,18,4,24,1,21,45,20,1,17,
    1,23,5,24,1,22,65,20,1,19,5,24,1,21,62,20,1,18,5,24,17,20,1,18,4,24,1,22,66,20,1,18,4,24,1,21,45,20,1,17,1,23,5,24,1,22,65,20,
    1,19,5,24,1,21,62,20,1,18,5,24,17,20,1,18,4,24,1,23,66,20,1,18,4,24,1,21,45,20,1,18,1,23,5,24,1,22,65,20,1,19,5,24,1,21,62,20,
    1,18,5,24,17,20,1,18,4,24,1,23,66,20,1,18,4,24,1,21,45,20,1,18,1,23,5,24,1,22,65,20,1,19,5,24,1,21,62,20,1,18,5,24,17,20,1,18,
    4,24,1,23,66,20,1,18,4,24,1,22,45,21,1,18,1,23,5,24,1,23,64,21,1,20,1,19,5,24,63,21,1,18,5,24,17,21,1,18,4,24,1,23,66,21,1,18,
    4,24,1,22,45,21,1,18,1,24,5,25,1,23,64,21,1,20,1,19,5,25,63,21,1,18,5,25,17,21,1,18,4,25,1,23,66,21,1,18,4,25,1,22,45,21,1,18,
    1,24,5,25,1,23,64,21,2,20,5,25,63,21,1,19,5,25,17,21,1,18,4,25,1,23,66,21,1,18,4,25,1,22,45,21,1,18,1,24,5,25,1,23,64,21,2,20,
    5,25,63,21,1,19,5,25,17,21,1,18,4,25,1,23,66,21,1,18,4,25,1,22,45,21,1,18,1,24,5,25,1,23,65,21,1,20,5,25,1,22,62,21,1,19,5,25,
    17,21,1,18,4,25,1,24,66,21,1,18,4,25,1,22,45,21,1,18,1,24,5,25,1,23,65,21,1,20,5,25,1,22,62,21,1,19,5,25,1,21,16,20,1,18,4,25,
    1,24,66,21,1,19,4,25,1,22,45,21,1,19,1,24,5,25,1,24,65,21,1,20,5,25,1,22,62,21,1,19,5,25,1,23,17,22,4,25,1,24,66,21,1,19,4,25,
    46,22,1,19,1,24,5,26,1,24,64,22,1,21,1,20,5,26,63,22,1,19,27,26,1,24,66,22,1,19,4,26,1,23,45,22,1,19,1,24,5,26,1,24,64,22,1,21,
    1,20,5,26,63,22,1,19,27,26,1,24,66,22,1,19,4,26,1,23,45,22,1,19,1,25,5,26,1,24,64,22,1,21,1,20,5,26,63,22,1,19,27,26,1,24,66,22,
    1,19,4,26,1,23,45,22,1,19,1,25,5,26,1,24,64,22,1,21,1,20,5,26,63,22,1,19,5,26,17,22,1,21,4,26,1,24,66,22,1,19,4,26,1,23,45,22,
    1,19,1,25,5,26,1,24,64,22,2,21,5,26,63,22,1,20,5,26,17,22,1,19,4,26,1,24,66,22,1,19,4,26,1,23,45,22,1,19,1,25,5,26,1,24,65,22,
    1,21,5,26,1,23,62,22,1,20,5,26,17,22,1,19,4,26,1,25,66,22,1,19,4,26,1,23,45,22,1,19,1,25,5,26,1,24,65,22,1,21,5,26,1,23,62,22,
    1,20,5,26,17,22,1,19,4,26,1,25,66,22,1,19,4,26,1,23,45,22,1,19,1,25,5,27,1,25,65,22,1,21,5,27,1,23,62,22,1,20,5,27,17,22,1,19,
    4,27,1,25,66,22,1,20,4,27,1,24,45,22,1,19,1,25,5,27,1,25,65,22,1,21,5,27,1,23,62,22,1,20,5,27,17,22,1,20,4,27,1,25,66,22,1,20,
    4,27,1,24,45,23,1,20,1,26,5,27,1,25,65,20,1,22,5,27,63,23,1,20,5,27,17,23,1,20,4,27,1,25,66,23,1,20,4,27,1,24,46,21,1,26,77,27,
    63,23,1,20,5,27,17,23,1,20,4,27,1,25,66,23,1,20,129,27,63,23,1,20,5,27,17,23,1,20,4,27,1,26,66,23,1,20,129,27,63,23,1,20,5,27,17,23,
    1,20,4,27,1,26,66,23,1,20,129,27,1,24,62,23,1,21,5,27,17,23,1,20,4,27,1,26,66,23,1,20,4,27,28,26,1,27,7,28,1,27,28,26,6,28,1,26,
    47,25,1,27,5,28,1,24,62,23,1,21,5,28,17,23,1,20,4,28,1,26,66,23,1,21,4,28,27,23,1,22,1,25,7,28,1,25,27,23,1,21,6,28,1,26,46,23,
    1,22,1,24,5,28,1,24,62,23,1,21,5,28,17,23,1,20,4,28,1,26,66,23,1,21,4,28,27,23,1,22,1,25,7,28,1,25,27,23,1,20,6,28,1,26,46,23,
    1,22,1,25,5,28,1,24,62,23,1,21,5,28,17,23,1,21,4,28,1,26,66,23,1,21,4,28,27,23,1,22,1,25,7,28,1,25,27,23,1,20,6,28,1,26,46,23,
    1,22,1,25,5,28,1,24,62,23,1,21,5,28,17,23,1,21,4,28,1,26,66,23,1,21,4,28,27,24,1,22,1,25,7,28,1,25,26,24,1,23,1,20,6,28,1,26,
    46,24,1,22,1,25,5,28,63,24,1,21,5,28,17,24,1,21,4,28,1,26,66,24,1,21,4,28,27,24,1,22,1,25,7,28,1,26,26,24,1,23,1,20,6,28,1,26,
    46,24,1,22,1,25,5,28,63,24,1,21,5,28,17,24,1,21,4,28,1,27,1,22,66,21,4,28,27,24,1,22,1,25,7,28,1,26,27,24,1,20,6,28,1,27,46,24,
    1,22,1,25,5,28,1,25,62,24,1,21,5,28,1,23,17,20,76,28,27,24,1,22,1,25,7,29,1,26,27,24,1,21,6,29,1,27,46,24,1,22,1,25,5,29,1,25,
    62,24,1,21,99,29,27,24,1,22,1,25,7,29,1,26,27,24,1,21,6,29,1,27,46,24,1,22,1,25,5,29,1,25,62,24,1,21,99,29,27,24,1,22,1,26,7,29,
    1,26,27,24,1,21,6,29,1,27,46,24,1,22,1,25,5,29,1,25,62,24,1,22,99,29,27,24,1,22,1,26,7,29,1,26,27,24,1,21,6,29,1,27,46,24,1,22,
    1,26,5,29,1,25,62,24,1,22,5,29,1,28,89,26,1,28,3,29,27,25,1,23,1,26,7,29,1,26,26,25,1,24,1,21,6,29,1,27,46,25,1,23,1,26,5,29,
    63,25,1,22,5,29,1,28,88,25,1,22,1,27,3,29,27,25,1,23,1,26,7,29,1,27,26,25,1,24,1,21,6,29,1,27,46,25,1,23,1,26,5,29,63,25,1,22,
    5,29,1,28,88,25,1,22,1,27,3,29,27,25,1,23,1,26,7,29,1,27,26,25,1,24,1,21,6,29,1,27,46,25,1,23,1,26,5,29,63,25,1,22,5,29,1,28,
    88,25,1,22,1,27,3,29,27,25,1,23,1,26,7,30,1,27,27,25,1,21,6,30,1,28,46,25,1,23,1,26,5,30,1,26,62,25,1,22,5,30,1,29,88,25,1,22,
    1,27,3,30,27,25,1,23,1,27,7,30,1,27,27,25,1,21,6,30,1,28,46,25,1,23,1,26,5,30,1,26,62,25,1,22,5,30,1,29,88,25,1,23,1,27,3,30,
    27,25,1,23,1,27,7,30,1,27,27,25,1,22,6,30,1,28,46,25,1,23,1,26,5,30,1,26,62,25,1,22,5,30,1,29,88,25,1,23,1,27,3,30,27,25,1,23,
    1,27,7,30,1,27,27,25,1,22,6,30,1,28,46,25,1,23,1,27,5,30,1,26,62,25,1,23,5,30,1,29,88,25,1,23,1,27,3,30,27,25,1,23,1,27,7,30,
    1,27,27,25,1,22,6,30,1,28,46,25,1,23,1,27,5,30,1,26,62,25,1,23,5,30,1,29,88,25,1,23,1,28,3,30,27,26,1,24,1,27,7,30,1,27,26,26,
    1,25,1,22,6,30,1,28,46,26,1,23,1,27,5,30,63,26,1,23,5,30,1,29,88,26,1,23,1,28,3,30,27,26,1,24,1,27,7,31,1,28,26,26,1,25,1,22,
    6,31,1,28,46,26,1,24,1,27,5,31,63,26,1,23,5,31,1,30,88,26,1,23,1,28,3,31,27,26,1,24,1,27,7,31,1,28,26,26,1,25,1,22,6,31,1,29,
    46,26,1,24,1,27,5,31,63,26,1,23,5,31,1,30,88,26,1,23,1,28,3,31,27,26,1,24,1,27,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,
    5,31,1,27,62,26,1,23,5,31,1,30,88,26,1,23,1,28,3,31,27,26,1,24,1,28,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,
    62,26,1,23,5,31,1,30,88,26,1,24,1,28,3,31,27,26,1,24,1,28,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,62,26,1,23,
    5,31,1,30,88,26,1,24,1,28,3,31,27,26,1,24,1,28,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,62,26,1,23,5,31,1,30,
    88,26,1,24,1,28,3,31,27,26,1,24,1,28,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,62,26,1,23,5,31,1,30,88,26,1,24,
    1,28,3,31,27,26,1,24,1,28,7,31,1,28,27,26,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,62,26,1,23,5,31,1,30,88,26,1,24,1,28,3,31,
    1,25,26,23,1,22,1,28,7,31,1,28,27,23,1,22,6,31,1,29,46,26,1,24,1,27,5,31,1,27,62,26,1,23,5,31,1,30,88,26,1,24,1,28,74,31,1,29,
    46,26,1,24,1,27,5,31,1,27,62,26,1,23,5,31,1,30,88,26,1,24,1,28,74,31,1,29,46,26,1,24,1,27,5,31,1,27,63,24,5,31,1,30,88,26,1,24,
    1,28,74,31,1,29,46,26,1,24,1,27,74,31,1,30,88,26,1,24,1,28,74,31,1,29,46,26,1,24,1,27,74,31,1,30,88,26,1,24,1,28,3,31,67,30,4,31,
    1,29,46,26,1,24,1,27,74,31,1,30,88,26,1,24,1,28,3,31,1,28,66,26,4,31,1,29,46,26,1,24,1,27,74,31,1,30,88,26,1,24,1,28,3,31,1,28,
    64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,63,28,1,29,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,
    5,31,63,26,1,25,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,62,26,2,25,5,31,1,30,88,26,1,24,
    1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,62,26,2,25,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,
    46,26,1,24,1,27,5,31,62,26,2,25,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,62,26,2,25,5,31,
    1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,62,26,2,25,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,
    2,25,4,31,1,29,46,26,1,24,1,27,5,31,62,26,2,25,5,31,1,30,88,26,1,24,1,28,3,31,1,28,64,26,2,25,4,31,1,29,46,26,1,24,1,27,5,31,
    62,26,2,25,5,31,1,30,88,26,1,24,1,28,3,31
};
static u16 bgPx[BG_W * BG_H];

static void loadBackground(void) {
    u16 pal[32];
    for (int l = 0; l < 32; l++)
        pal[l] = COL(BG_DARK_R + (BG_LIGHT_R - BG_DARK_R) * l / 31,
                     BG_DARK_G + (BG_LIGHT_G - BG_DARK_G) * l / 31,
                     BG_DARK_B + (BG_LIGHT_B - BG_DARK_B) * l / 31);
    int k = 0;
    for (unsigned i = 0; i + 1 < sizeof(bgRle); i += 2)
        for (int n = 0; n < bgRle[i] && k < BG_W * BG_H; n++)
            bgPx[k++] = pal[bgRle[i + 1]];
}

// Copy the picture into the screen buffer, shifted left by off pixels and wrapping around.
static void drawBackground(int off) {
    for (int y = 0; y < SH; y++) {
        const u16 *src = &bgPx[y * BG_W];
        u16 *dst = &target[y * SW];
        int x = 0, sx = off;
        while (x < SW) {
            int n = BG_W - sx;
            if (n > SW - x) n = SW - x;
            memcpy(dst + x, src + sx, n * 2);
            x += n;
            sx = 0;
        }
    }
}

// ---------- icons (16x16, 2 bits per pixel) ----------
// 0 = white, 1 = black, 2 = green, 3 = cyan.  Each row is one u32 (16 pixels).
#define NUM_ICONS 25
static const u16 iconPal[4] = { COL(31, 31, 31), COL(0, 0, 0), COL(0, 31, 0), COL(0, 31, 31) };
static const u32 iconData[NUM_ICONS][16] = {
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x69555569,0x69000069,0x69000069,0x69055069,0x6907D069,0x6907D069,0x69055069,0x69000069,0x69000069,0x69555569,0x6AAAAAA9,0x6AAAAAA9,0x55555555},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x655AA559,0x67DAA7D9,0x67DAA7D9,0x655AA559,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x65555559,0x67FFFFD9,0x65555559,0x6AAAAAA9,0x6AAAAAA9,0x55555555},
    {0x55555155,0xAAAA91FF,0xAAAA91FF,0xAAAA91FF,0xAA5551FF,0xAA4555FF,0xAA47FFFF,0xAA47FFFF,0xAA47FFFF,0xAA47FFFF,0xAA4555FF,0xAA5551FF,0xAAAA91FF,0xAAAA91FF,0xAAAA91FF,0x55555155},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x69569569,0x69F69F69,0x69F69F69,0x69569569,0x6AAAAAA9,0x69555569,0x69FFFF69,0x69FFFF69,0x69555569,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x55555555},
    {0x55555555,0x6AAAAAA9,0x69569569,0x69F69F69,0x69F69F69,0x69569569,0x6AAAAAA9,0x69569569,0x69069069,0x69069069,0x55055055,0x00000000,0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x55555555},
    {0x55055055,0x7D06907D,0x7D06907D,0x55569555,0x01AAAA40,0x01AAAA40,0x55A55A55,0x6AA7DAA9,0x6AA7DAA9,0x55A55A55,0x01AAAA40,0x01AAAA40,0x55569555,0x7D06907D,0x7D06907D,0x55055055},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x6AA55AA9,0x6AA7DAA9,0x6AA7DAA9,0x6AA7DAA9,0x6AA55AA9,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x55AAAA55,0x01AAAA40,0x01AAAA40,0x01555540},
    {0x55455155,0x6A47D1A9,0x65455159,0x64000019,0x54000015,0x00000000,0x54055015,0x7407D01D,0x7407D01D,0x54055015,0x00000000,0x54000015,0x64000019,0x65455159,0x6A47D1A9,0x55455155},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x69555569,0x69FFFF69,0x69FFFF69,0x69555569,0x6AAAAAA9,0x6AAAAAA9,0x69569569,0x69069069,0x69069069,0x69069069,0x69069069,0x69069069,0x55055055},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x655AA559,0x67DAA7D9,0x67DAA7D9,0x655AA559,0x6AAAAAA9,0x69555569,0x69000069,0x69000069,0x55055055,0x00069000,0x55569555,0x6AAAAAA9,0x55555555},
    {0x05555550,0x06AAAA90,0x56AAAA95,0x6AAAAAA9,0x6AAA9569,0x69569F69,0x69F69F69,0x69569569,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x6AAAAAA9,0x55A55A55,0x01A41A40,0x01A41A40,0x01541540},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x65AAAA59,0x676AA9D9,0x67DAA7D9,0x67F69FD9,0x65569559,0x6AAAAAA9,0x6AAAAAA9,0x65955659,0x677FFDD9,0x67FD7FD9,0x65569559,0x6AAAAAA9,0x55555555},
    {0x55555555,0x6AAAAAA9,0x6AAAAAA9,0x69569569,0x69F69F69,0x69F69F69,0x69569569,0x6AAAAAA9,0x6AAAAAA9,0x55569555,0x00069000,0x00069000,0x55569555,0x6AAAAAA9,0x6AAAAAA9,0x55555555},
    {0x55541555,0x6AA41AA9,0x65641959,0x676419D9,0x65655959,0x6AAAAAA9,0x55655955,0x0067D900,0x0067D900,0x55655955,0x6AAAAAA9,0x65655959,0x676419D9,0x65641959,0x6AA41AA9,0x55541555},
    {0x55541555,0x7FF41AA9,0x7FF41AA9,0x7FF41AA9,0x7FF41AA9,0x7FF45AA9,0x555D6555,0x00069400,0x00169000,0x55597555,0x6AA51FFD,0x6AA41FFD,0x6AA41FFD,0x6AA41FFD,0x6AA41FFD,0x55541555},
    {0x55055055,0x6A4691A9,0x65969659,0x676699D9,0x19DAA764,0x06769D90,0x559D7655,0x6AA7DAA9,0x6AA7DAA9,0x559D7655,0x06769D90,0x19DAA764,0x676699D9,0x65969659,0x6A4691A9,0x55055055},
    {0x55541555,0x7DA41FFD,0x7DA41FFD,0x7DA41555,0x7DA41AA9,0x7DA41AA9,0x55555555,0x0007D000,0x0007D000,0x55555555,0x6AA41A7D,0x6AA41A7D,0x55541A7D,0x7FF41A7D,0x7FF41A7D,0x55541555},
    {0x55000055,0x7D14147D,0x7569695D,0x56AAAA95,0x06569590,0x06769D90,0x06569590,0x06AAAA90,0x05A55A50,0x01541540,0x05455150,0x06569590,0x56AAAA95,0x75A55A5D,0x7D54157D,0x55000055},
    {0x55500555,0x6A9006A9,0x6A5555A9,0x6A7D7DA9,0x65755D59,0x57F69FD5,0x075555D0,0x0567D950,0x0567D950,0x075555D0,0x57F69FD5,0x65755D59,0x6A7D7DA9,0x6A5555A9,0x6A9006A9,0x55500555},
    {0x15500554,0x5A9556A5,0x695FF569,0x65D55759,0x67DAA7D9,0x555AA555,0x1DA55A74,0x1DA7DA74,0x1DA7DA74,0x1DA55A74,0x555AA555,0x67DAA7D9,0x65D55759,0x695FF569,0x5A9556A5,0x15500554},
    {0x55414155,0x6907D069,0x6A5555A9,0x5AA96AA5,0x46A7DA91,0x06A7DA90,0x16596594,0x75F69F5D,0x75F69F5D,0x16596594,0x06A7DA90,0x46A7DA91,0x5AA96AA5,0x6A5555A9,0x6907D069,0x55414155},
    {0x55014055,0x69014069,0x69055069,0x5747D1D5,0x01955640,0x00769D00,0x05555550,0x5767D9D5,0x5767D9D5,0x05555550,0x00769D00,0x01955640,0x5747D1D5,0x69055069,0x69014069,0x55014055},
    {0x55555555,0x7DA9FDA9,0x7DA9FDA9,0x55555555,0x69FDA9FD,0x69FDA9FD,0x69FDA9FD,0x55555555,0x7DA9FDA9,0x7DA9FDA9,0x7DA9FDA9,0x55555555,0x69FDA9FD,0x69FDA9FD,0x69FDA9FD,0x55555555},
    {0x55055055,0x69069069,0x69069069,0x55555555,0x01F41F40,0x01F41F40,0x55555555,0x69069069,0x69069069,0x55555555,0x01F41F40,0x01F41F40,0x55555555,0x69069069,0x69069069,0x55055055},
    {0x55515555,0x6A46AAA5,0x6A9AAA9D,0x6AAAAA7D,0x5AAAA9FD,0x46A557FD,0x1A97D7FD,0x6A99F7FD,0x6A9A77FD,0x6A9697F4,0x6A955FD1,0x6A7FFFF5,0x69FFFFFD,0x67FFF7FD,0x5FFFD1FD,0x55554555}
};
static int selIcon = 0;                   // icon currently chosen

static void drawIcon(int x, int y, int idx, int scale, int flipY) {
    for (int row = 0; row < 16; row++) {
        u32 w = iconData[idx][flipY ? 15 - row : row];
        for (int col = 0; col < 16; col++) {
            int v = (w >> (30 - 2 * col)) & 3;
            if (v) rect(x + col * scale, y + row * scale, scale, scale, iconPal[v]);   // 0 = transparent
        }
    }
}

// ---------- rotated icon drawing ----------
static const u16 sinTab[91] = { 0,4,9,13,18,22,27,31,36,40,44,49,53,58,62,66,71,75,79,83,88,92,96,100,104,108,112,116,120,124,128,132,136,139,143,147,150,154,158,161,165,168,171,175,178,181,184,187,190,193,196,199,202,204,207,210,212,215,217,219,222,224,226,228,230,232,234,236,237,239,241,242,243,245,246,247,248,249,250,251,252,253,254,254,255,255,255,256,256,256,256 };   // sin(0..90 deg) * 256

static int sinD(int a) {
    a %= 360;
    if (a < 0) a += 360;
    if (a <= 90) return sinTab[a];
    if (a <= 180) return sinTab[180 - a];
    if (a <= 270) return -sinTab[a - 180];
    return -sinTab[360 - a];
}

// Draw icon idx rotated clockwise by deg around the centre (cx, cy) of its 16x16 box.
static void drawIconRot(int cx, int cy, int idx, int deg, int flipY, int zinv) {
    int c = sinD(deg + 90), sn = sinD(deg);
    for (int j = 0; j < 24; j++) {
        int y = cy - 12 + j;
        if (y < 0 || y >= SH) continue;
        int v = 2 * j - 23;
        for (int i = 0; i < 24; i++) {
            int x = cx - 12 + i;
            if (x < 0 || x >= SW) continue;
            int u = 2 * i - 23;
            int a = ((((u * c + v * sn) >> 8) * zinv) >> 8) + 16;
            int b = ((((v * c - u * sn) >> 8) * zinv) >> 8) + 16;
            if (a < 0 || a >= 32 || b < 0 || b >= 32) continue;
            int col = a >> 1, row = b >> 1;
            u32 w = iconData[idx][flipY ? 15 - row : row];
            int v = (w >> (30 - 2 * col)) & 3;
            if (v) target[y * SW + x] = iconPal[v];             // 0 = transparent
        }
    }
}

// Roller: a round ball with a spinning bar so you can see it rolling. (Placeholder art.)
static void drawBall(int cx, int cy, int deg, int zinv) {
    int c = sinD(deg + 90), sn = sinD(deg);
    for (int j = 0; j < 16; j++) {
        int y = cy - 8 + j;
        if (y < 0 || y >= SH) continue;
        int v = 2 * j - 15;
        for (int i = 0; i < 16; i++) {
            int x = cx - 8 + i;
            if (x < 0 || x >= SW) continue;
            int u = 2 * i - 15;
            int uu = (u * zinv) >> 8, vv = (v * zinv) >> 8;
            int r2 = uu * uu + vv * vv;
            if (r2 > 240) continue;                               // outside the circle
            u16 col;
            if (r2 > 176) col = COL(0, 0, 0);                     // outline
            else if (r2 < 20) col = COL(31, 31, 31);              // hub
            else if (((vv * c - uu * sn) >> 8) >= -3 && ((vv * c - uu * sn) >> 8) <= 3)
                col = COL(0, 31, 31);                             // spinning bar
            else col = COL(31, 20, 0);                            // body
            target[y * SW + x] = col;
        }
    }
}

// ---------- ship (your ship.png, shrunk to 24x14) ----------
#define SHIP_W 24
#define SHIP_H 14
static const u16 shipPx[SHIP_W * SHIP_H] = {      // 0 = transparent
    0x0000,0x0000,0x0000,0x0000,0x0000,0x8840,0x9080,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x0000,0x0000,0xB180,0xEF60,0x8000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x0000,0x0000,0xB9C0,0xF7A0,0x8420,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x0000,0x0000,0xB5C0,0xF7A0,0x8000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x8061,0x8000,0xB180,0xFBC0,0xB180,0xA100,0x98C0,0x9080,0x8840,0x8000,0x8000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x8249,0x82AB,0xB160,0xFFE0,0xFFE0,0xFFE0,0xFFE0,0xFFE0,0xFBC0,0xEF80,0xE720,0xDAC0,0xCE60,0xBDE0,0xB1A0,0xA940,0x9D00,0x8840,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x8000,0x8269,0x83AF,0xA900,0xEF20,0xEB20,0xEB40,0xEF20,0xEF40,0xF340,0xF360,0xF760,0xF780,0xF780,0xF7A0,0xF760,0xEF40,0xEF40,0xA500,0x8082,0x8000,0x0000,
    0x80C3,0x830C,0x8228,0x8228,0x83F0,0x8145,0x80E3,0x8061,0x8061,0x80E3,0x80E3,0x80E3,0x80E3,0x80C3,0x80E3,0x80C3,0x8020,0x80C3,0x80E3,0x80C3,0x8165,0x83CF,0x832D,0x8145,
    0x8124,0x83F1,0x832C,0x8228,0x83F0,0x83EF,0x83F1,0x81A6,0x81A6,0x83F1,0x83EF,0x83F0,0x83F0,0x83EF,0x83F0,0x83AE,0x8082,0x838E,0x83F0,0x83EF,0x83F0,0x83EF,0x83F1,0x8249,
    0x8104,0x83F0,0x82EB,0x8228,0x83F0,0x83CF,0x83F0,0x81A6,0x81A6,0x83F1,0x83EF,0x83EF,0x83EF,0x83EF,0x83EF,0x83AE,0x8082,0x838E,0x83EF,0x83EF,0x83EF,0x83EF,0x83F1,0x8249,
    0x8104,0x83F1,0x830C,0x8228,0x83F0,0x83CE,0x83F1,0x81C7,0x81A6,0x83F0,0x83EF,0x83EF,0x83EF,0x83EF,0x83EF,0x83AE,0x8082,0x838E,0x83F0,0x83F0,0x83F0,0x83EF,0x834D,0x8166,
    0x8041,0x8145,0x80C3,0x8228,0x83F1,0x83F0,0x83AF,0x8124,0x81C7,0x83F1,0x83F0,0x83F0,0x83F0,0x83F0,0x83F0,0x83EF,0x8082,0x83AE,0x838E,0x82AA,0x81A6,0x80A2,0x8000,0x8000,
    0x0000,0x0000,0x0000,0x8228,0x830C,0x8166,0x8041,0x8000,0x80A2,0x8145,0x8124,0x8145,0x8145,0x8124,0x8145,0x8124,0x8021,0x80C3,0x8020,0x8000,0x0000,0x0000,0x0000,0x0000,
    0x0000,0x0000,0x0000,0x8041,0x8000,0x8000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000
};

// The ship with the player's icon (half size, 8x8) on top of it.
#define SHIP_PAD 5                              // empty rows above and below the ship (keeps it centred when tilted/flipped)
#define SHIP_CH (SHIP_H + 2 * SHIP_PAD)
#define MINI_X 9
#define MINI_Y 0                                // the icon rests on top of the ship
static u16 shipTmp[SHIP_W * SHIP_CH];
static int shipBuiltFor = -1;                   // which icon shipTmp currently holds

static void buildShipSprite(void) {
    memset(shipTmp, 0, sizeof(shipTmp));
    memcpy(&shipTmp[SHIP_PAD * SHIP_W], shipPx, sizeof(shipPx));
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int v = 0;                                          // first solid pixel of the 2x2 block
            for (int k = 0; k < 4 && !v; k++)
                v = (iconData[selIcon][2 * y + (k >> 1)] >> (30 - 2 * (2 * x + (k & 1)))) & 3;
            int dx = MINI_X + x, dy = MINI_Y + y;
            if (v && dx < SHIP_W && dy < SHIP_CH) shipTmp[dy * SHIP_W + dx] = iconPal[v];
        }
}

// Draw a w x h sprite rotated clockwise by deg around (cx, cy). The sprite may be up to ~24 px wide/tall.
static void drawSpriteRot(const u16 *px, int w, int h, int cx, int cy, int deg, int flipY, int zinv) {
    int c = sinD(deg + 90), sn = sinD(deg);
    for (int j = 0; j < 32; j++) {
        int y = cy - 16 + j;
        if (y < 0 || y >= SH) continue;
        int v = 2 * j - 31;
        for (int i = 0; i < 32; i++) {
            int x = cx - 16 + i;
            if (x < 0 || x >= SW) continue;
            int u = 2 * i - 31;
            int a = ((((u * c + v * sn) >> 8) * zinv) >> 8) + w;
            int b = ((((v * c - u * sn) >> 8) * zinv) >> 8) + h;
            if (a < 0 || a >= 2 * w || b < 0 || b >= 2 * h) continue;
            int row = b >> 1;
            u16 p = px[(flipY ? h - 1 - row : row) * w + (a >> 1)];
            if (p) target[y * SW + x] = p;
        }
    }
}

// ---------- object art: my own designs for pads, orbs, coins and the UFO, plus your portal pictures ----------
// Sprites carry an opacity per pixel and are turned in quarter steps, so every object can face the right way.
typedef struct { u8 w, h; u16 px[256]; u8 a[256]; } Spr;      // a = 0..32 (32 = solid)
static Spr sprBlock[4], sprSlab[4], sprSpike[4], sprSSpike[4], sprPad[3][4], sprOrb[5], sprCoin;
static u16 portalPx[8][16 * 48];                               // ship, cube, flip, normal, ball, UFO, big, mini (0 = transparent)
static u16 ufoPx[24 * 10];

static const u16 slabPx[16 * 8] = {      // the half block's texture (my own design)
    0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,0xFFFA,
    0xFFFA,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xC526,0xFFFA,
    0xFFFA,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xC0E3,0xFFFA,
    0xFFFA,0xCD44,0xCD44,0xFF94,0xCD44,0xCD44,0xCD44,0xCD44,0xCD44,0xCD44,0xCD44,0xCD44,0xFF94,0xCD44,0xCD44,0xFFFA,
    0xFFFA,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xD584,0xFFFA,
    0xFFFA,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xE1E5,0xFFFA,
    0xFFFA,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xEE26,0xFFFA,
    0xFFFA,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xF2CB,0xFFFA
};
static const u16 objPal[24] = { 0, COL(0, 0, 0), COL(31, 31, 31), COL(31, 25, 0), COL(31, 31, 13), COL(22, 13, 0), COL(0, 22, 31), COL(13, 31, 31), COL(0, 11, 22), COL(3, 26, 5), COL(15, 31, 11), COL(31, 5, 4), COL(31, 18, 14), COL(31, 9, 24), COL(31, 22, 29), COL(17, 17, 22), COL(8, 8, 13), COL(0, 15, 3), COL(19, 2, 2), COL(31, 21, 0), COL(21, 3, 15), COL(25, 25, 28), COL(31, 15, 0), COL(8, 18, 31) };
static const u8 orbIdx[1280] = {
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,1,1,3,3,3,3,3,3,1,1,0,0,0,
    0,0,1,1,3,3,3,3,3,3,3,3,1,1,0,0,
    0,1,1,3,3,3,4,4,4,4,3,3,3,1,1,0,
    0,1,3,3,4,2,2,4,4,4,4,4,3,3,1,0,
    1,3,3,3,2,4,4,4,4,4,4,4,3,3,3,1,
    1,3,3,4,4,4,2,2,2,2,4,4,4,3,3,1,
    1,3,3,4,4,4,2,2,2,2,4,4,4,3,3,1,
    1,3,3,4,4,4,2,2,2,2,4,4,4,3,3,1,
    1,3,3,4,4,4,2,2,2,2,4,4,4,3,3,1,
    1,3,3,3,4,4,4,4,4,4,4,4,3,3,3,1,
    0,1,3,3,4,4,4,4,4,4,4,4,3,3,1,0,
    0,1,1,3,3,3,4,4,4,4,3,3,3,1,1,0,
    0,0,1,1,3,3,3,3,3,3,3,3,1,1,0,0,
    0,0,0,1,1,3,3,3,3,3,3,1,1,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,1,1,6,6,6,6,6,6,1,1,0,0,0,
    0,0,1,1,6,6,6,6,6,6,6,6,1,1,0,0,
    0,1,1,6,6,6,7,7,7,7,6,6,6,1,1,0,
    0,1,6,6,7,2,2,7,7,7,7,7,6,6,1,0,
    1,6,6,6,2,7,7,7,7,7,7,7,6,6,6,1,
    1,6,6,7,7,7,2,2,2,2,7,7,7,6,6,1,
    1,6,6,7,7,7,2,2,2,2,7,7,7,6,6,1,
    1,6,6,7,7,7,2,2,2,2,7,7,7,6,6,1,
    1,6,6,7,7,7,2,2,2,2,7,7,7,6,6,1,
    1,6,6,6,7,7,7,7,7,7,7,7,6,6,6,1,
    0,1,6,6,7,7,7,7,7,7,7,7,6,6,1,0,
    0,1,1,6,6,6,7,7,7,7,6,6,6,1,1,0,
    0,0,1,1,6,6,6,6,6,6,6,6,1,1,0,0,
    0,0,0,1,1,6,6,6,6,6,6,1,1,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,1,1,9,9,9,9,9,9,1,1,0,0,0,
    0,0,1,1,9,9,9,9,9,9,9,9,1,1,0,0,
    0,1,1,9,9,9,10,10,10,10,9,9,9,1,1,0,
    0,1,9,9,10,2,2,10,10,10,10,10,9,9,1,0,
    1,9,9,9,2,10,10,10,10,10,10,10,9,9,9,1,
    1,9,9,10,10,10,2,2,2,2,10,10,10,9,9,1,
    1,9,9,10,10,10,2,2,2,2,10,10,10,9,9,1,
    1,9,9,10,10,10,2,2,2,2,10,10,10,9,9,1,
    1,9,9,10,10,10,2,2,2,2,10,10,10,9,9,1,
    1,9,9,9,10,10,10,10,10,10,10,10,9,9,9,1,
    0,1,9,9,10,10,10,10,10,10,10,10,9,9,1,0,
    0,1,1,9,9,9,10,10,10,10,9,9,9,1,1,0,
    0,0,1,1,9,9,9,9,9,9,9,9,1,1,0,0,
    0,0,0,1,1,9,9,9,9,9,9,1,1,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,1,1,11,11,11,11,11,11,1,1,0,0,0,
    0,0,1,1,11,11,11,11,11,11,11,11,1,1,0,0,
    0,1,1,11,11,11,12,12,12,12,11,11,11,1,1,0,
    0,1,11,11,12,2,2,12,12,12,12,12,11,11,1,0,
    1,11,11,11,2,12,12,12,12,12,12,12,11,11,11,1,
    1,11,11,12,12,12,2,2,2,2,12,12,12,11,11,1,
    1,11,11,12,12,12,2,2,2,2,12,12,12,11,11,1,
    1,11,11,12,12,12,2,2,2,2,12,12,12,11,11,1,
    1,11,11,12,12,12,2,2,2,2,12,12,12,11,11,1,
    1,11,11,11,12,12,12,12,12,12,12,12,11,11,11,1,
    0,1,11,11,12,12,12,12,12,12,12,12,11,11,1,0,
    0,1,1,11,11,11,12,12,12,12,11,11,11,1,1,0,
    0,0,1,1,11,11,11,11,11,11,11,11,1,1,0,0,
    0,0,0,1,1,11,11,11,11,11,11,1,1,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,
    0,0,0,1,1,13,13,13,13,13,13,1,1,0,0,0,
    0,0,1,1,13,13,13,13,13,13,13,13,1,1,0,0,
    0,1,1,13,13,13,14,14,14,14,13,13,13,1,1,0,
    0,1,13,13,14,2,2,14,14,14,14,14,13,13,1,0,
    1,13,13,13,2,14,14,14,14,14,14,14,13,13,13,1,
    1,13,13,14,14,14,2,2,2,2,14,14,14,13,13,1,
    1,13,13,14,14,14,2,2,2,2,14,14,14,13,13,1,
    1,13,13,14,14,14,2,2,2,2,14,14,14,13,13,1,
    1,13,13,14,14,14,2,2,2,2,14,14,14,13,13,1,
    1,13,13,13,14,14,14,14,14,14,14,14,13,13,13,1,
    0,1,13,13,14,14,14,14,14,14,14,14,13,13,1,0,
    0,1,1,13,13,13,14,14,14,14,13,13,13,1,1,0,
    0,0,1,1,13,13,13,13,13,13,13,13,1,1,0,0,
    0,0,0,1,1,13,13,13,13,13,13,1,1,0,0,0,
    0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0
};
static const u8 coinIdx[256] = {
    0,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0,
    0,0,0,0,1,1,1,5,5,1,1,1,0,0,0,0,
    0,0,0,1,5,5,5,5,5,5,5,5,1,0,0,0,
    0,0,1,5,5,2,19,19,19,19,19,5,5,1,0,0,
    0,1,5,5,2,19,19,19,19,19,19,19,5,5,1,0,
    0,1,5,19,19,19,19,4,4,19,19,19,19,5,1,0,
    0,1,5,19,19,19,4,4,4,4,19,19,19,5,1,0,
    1,5,5,19,19,4,4,4,4,4,4,19,19,5,5,1,
    1,5,5,19,19,4,4,4,4,4,4,19,19,5,5,1,
    0,1,5,19,19,19,4,4,4,4,19,19,19,5,1,0,
    0,1,5,19,19,19,19,4,4,19,19,19,19,5,1,0,
    0,1,5,5,19,19,19,19,19,19,19,19,5,5,1,0,
    0,0,1,5,5,19,19,19,19,19,19,5,5,1,0,0,
    0,0,0,1,5,5,5,5,5,5,5,5,1,0,0,0,
    0,0,0,0,1,1,1,5,5,1,1,1,0,0,0,0,
    0,0,0,0,0,0,0,1,1,0,0,0,0,0,0,0
};
static const u8 padIdx[288] = {
    0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,
    0,1,4,4,4,4,4,5,5,4,4,4,4,4,1,0,
    1,3,3,3,3,3,5,5,5,5,3,3,3,3,3,1,
    1,3,3,3,3,5,5,3,3,5,5,3,3,3,3,1,
    1,5,5,5,5,5,5,5,5,5,5,5,5,5,5,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,
    0,1,7,7,7,7,7,8,8,7,7,7,7,7,1,0,
    1,6,6,6,6,6,8,8,8,8,6,6,6,6,6,1,
    1,6,6,6,6,8,8,6,6,8,8,6,6,6,6,1,
    1,8,8,8,8,8,8,8,8,8,8,8,8,8,8,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0,
    0,1,14,14,14,14,14,20,20,14,14,14,14,14,1,0,
    1,13,13,13,13,13,20,20,20,20,13,13,13,13,13,1,
    1,13,13,13,13,20,20,13,13,20,20,13,13,13,13,1,
    1,20,20,20,20,20,20,20,20,20,20,20,20,20,20,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
};
static const u8 ufoIdx[240] = {
    0,0,0,0,0,0,0,0,1,1,7,7,7,7,1,1,1,1,1,1,1,1,1,1,
    0,0,0,0,0,0,0,1,7,2,2,7,7,7,7,7,1,1,1,1,1,1,1,1,
    0,0,0,0,0,0,1,7,7,7,7,7,7,7,7,7,7,1,1,1,1,1,1,1,
    0,0,0,1,1,1,7,7,7,15,15,15,15,15,15,7,7,7,1,1,1,1,1,1,
    0,1,1,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,1,1,1,
    1,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,1,
    15,15,15,15,15,15,3,15,15,15,15,15,3,15,15,15,15,3,15,15,15,15,15,15,
    16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,
    1,1,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,1,1,
    1,1,1,1,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,1,1,1,1
};
static const u16 portalPal0[32] = { 0x0000, 0xFBBE, 0xEF1B, 0xFEDF, 0xDEF7, 0xFABD, 0xD695, 0xFA7E, 0xFA1E, 0xF9DE, 0xD635, 0xB9CE, 0xFD5F, 0xD555, 0xF0DC, 0xB56D, 0xA94A, 0xB4CD, 0xA529, 0xA108, 0x9CE7, 0xA0A7, 0x94A5, 0xAC4B, 0x9064, 0x8C63, 0x8842, 0x8841, 0x8421, 0x8000, 0x8000, 0x8000 };   // ship portal
static const u8 portalRle0[] = {
    8,0,1,8,1,9,14,0,1,9,1,12,14,0,1,8,1,9,25,0,1,5,2,3,1,17,1,26,1,27,1,28,1,29,1,28,1,24,6,0,
    2,7,1,3,1,10,1,24,5,31,5,0,1,5,4,3,1,21,1,18,1,22,1,11,1,22,1,11,1,27,4,0,1,3,1,9,1,13,1,7,
    1,3,1,23,1,4,1,15,1,2,1,15,1,4,1,22,4,0,1,7,1,13,1,26,1,13,1,3,1,10,1,18,4,20,1,22,3,0,1,5,
    1,7,1,6,1,22,1,10,1,7,1,3,1,24,5,31,1,24,2,0,1,3,1,13,1,31,2,29,1,9,1,3,1,21,1,22,1,26,1,22,
    1,26,1,22,1,26,2,0,1,7,1,21,1,30,1,29,1,31,1,13,1,3,1,23,1,6,1,18,1,4,1,19,1,6,1,25,2,0,1,7,
    1,1,1,18,1,11,1,2,1,11,1,3,1,17,1,10,1,15,1,10,1,6,1,2,1,22,2,0,1,7,1,6,1,22,1,15,1,6,1,19,
    1,7,1,13,2,11,1,15,1,7,1,9,1,16,1,0,1,3,1,13,4,31,1,28,2,7,1,15,1,6,1,16,1,8,1,9,1,15,1,29,
    1,3,1,15,1,31,1,30,3,31,1,9,1,3,1,21,1,22,1,27,1,10,1,7,1,22,1,28,1,3,1,10,1,19,1,26,1,16,1,20,
    1,25,1,5,1,3,1,21,2,31,1,28,1,24,1,31,1,27,1,7,1,1,1,2,1,22,1,1,1,6,1,16,1,1,1,7,1,21,1,24,
    1,27,1,24,1,28,1,25,1,28,1,7,1,15,1,25,1,28,1,22,1,25,1,27,1,13,1,3,1,21,1,6,1,20,1,4,1,20,1,6,
    1,28,1,7,1,21,1,31,1,30,3,31,1,15,1,3,1,21,1,6,1,19,1,4,1,20,1,6,1,27,1,7,1,24,1,31,1,30,1,31,
    1,29,1,31,1,17,1,3,1,21,1,6,1,19,1,4,1,20,1,6,1,27,1,8,1,2,1,11,1,20,1,2,2,16,1,2,1,7,1,23,
    1,6,1,18,1,4,1,18,1,6,1,25,1,8,1,4,1,11,1,20,1,4,1,18,1,16,1,2,1,8,1,17,1,18,1,25,1,19,1,25,
    1,20,1,26,1,9,1,26,5,31,1,23,1,8,1,17,1,29,4,31,1,28,1,9,1,28,5,31,1,23,1,8,1,17,1,29,4,31,1,29,
    1,9,1,19,1,25,1,26,1,20,2,25,1,15,1,8,1,17,1,22,1,27,1,22,1,26,1,22,1,27,1,9,1,1,1,6,1,16,1,1,
    2,11,1,1,1,12,1,23,1,6,1,19,1,4,1,19,1,6,1,25,1,9,1,15,1,22,1,25,1,16,1,22,1,24,1,13,1,9,1,21,
    1,6,1,19,1,4,1,20,1,6,1,28,1,12,1,24,5,31,1,17,1,9,1,21,1,6,1,20,1,4,1,20,1,6,1,28,1,12,1,24,
    5,31,1,17,1,9,1,21,1,4,1,19,1,2,1,19,1,6,1,29,1,12,1,10,1,11,1,24,1,6,1,15,1,22,1,9,1,12,1,21,
    1,16,1,24,1,16,1,26,1,18,1,28,1,14,1,3,1,2,1,22,1,1,1,4,1,18,1,7,1,12,1,21,2,31,1,21,1,15,1,31,
    1,27,1,12,1,17,1,27,1,28,2,25,1,29,1,13,1,12,1,21,1,28,1,27,1,9,1,7,1,19,1,28,1,12,1,17,5,31,2,14,
    1,16,1,11,1,18,2,9,1,15,1,29,1,0,1,13,1,20,1,26,1,24,1,20,1,26,1,14,1,13,3,11,1,3,1,8,1,18,2,0,
    1,9,1,1,1,15,1,11,1,1,1,15,1,14,1,17,1,10,1,15,1,6,1,11,1,4,1,22,2,0,1,14,1,19,1,24,1,25,1,20,
    1,23,1,12,1,23,1,6,1,18,1,4,1,20,1,6,1,25,2,0,1,14,1,24,3,31,1,23,1,12,1,21,1,6,1,19,1,4,1,19,
    1,6,1,29,2,0,1,12,1,13,1,11,1,24,1,16,1,14,1,12,1,22,1,28,1,30,1,28,1,30,1,28,1,25,3,0,1,9,1,2,
    1,20,1,10,1,12,1,13,1,21,1,26,1,24,1,25,1,24,1,27,4,0,1,14,1,24,1,31,1,23,1,12,1,17,1,6,1,16,1,4,
    1,16,1,6,1,22,4,0,1,12,1,14,1,17,1,14,1,12,1,19,1,20,1,15,1,4,1,16,1,6,1,29,5,0,1,12,2,14,1,13,
    1,21,1,31,4,22,6,0,1,12,1,14,1,12,1,15,1,24,4,26,28,0,2,9,14,0,1,9,1,12,14,0,1,8,1,9,6,0
};
static const u16 portalPal1[32] = { 0x0000, 0xF3DC, 0xBFEE, 0xB7EC, 0xDAF6, 0xCED3, 0xD294, 0xAFE8, 0x9FE3, 0x8FE0, 0xA7A8, 0x8FA1, 0x96A4, 0xC631, 0xBDEF, 0xB18C, 0x91E4, 0x9947, 0xA509, 0x9D07, 0x98C6, 0x94A5, 0x88C2, 0x8C83, 0x8C63, 0x8862, 0x8842, 0x8421, 0x8421, 0x8000, 0x8000, 0x8000 };   // cube portal
static const u8 portalRle1[] = {
    8,0,1,7,1,8,14,0,1,8,1,9,14,0,1,7,1,8,26,0,2,3,1,0,1,25,2,26,2,28,1,24,6,0,4,3,1,22,5,31,
    6,0,4,3,1,17,1,20,1,21,1,15,1,21,1,15,1,28,4,0,2,3,1,11,1,10,1,3,1,12,1,14,1,13,1,6,1,14,1,6,
    1,18,4,0,1,3,1,10,1,23,1,16,2,3,1,21,1,18,1,20,1,18,2,20,4,0,1,7,1,5,1,15,1,18,1,2,1,3,1,22,
    5,31,1,26,3,0,1,7,1,27,1,31,1,29,1,16,1,3,1,16,1,23,1,26,1,24,1,26,1,24,1,28,2,0,1,2,1,12,3,31,
    1,22,1,3,1,16,1,14,1,15,1,6,1,15,1,6,1,21,2,0,1,7,1,2,1,4,1,21,1,4,1,14,2,10,1,18,1,13,1,14,
    2,5,1,19,2,0,1,3,1,5,1,14,1,21,1,6,1,18,1,10,1,3,1,19,1,6,1,18,1,2,1,9,1,17,2,0,1,3,1,22,
    4,31,1,12,1,3,1,22,1,6,1,18,1,7,1,8,1,15,1,30,1,0,1,10,1,27,4,31,1,16,1,2,1,22,1,21,1,26,1,14,
    1,2,1,20,1,30,1,0,1,10,1,18,1,24,1,20,1,18,1,26,1,15,1,3,1,17,2,31,1,30,1,24,1,31,1,28,1,0,1,2,
    1,1,1,18,1,4,1,1,1,20,1,1,1,3,1,16,1,25,1,28,1,24,1,29,1,25,1,28,1,0,1,10,1,21,1,27,1,24,1,21,
    1,28,1,17,1,3,1,22,1,13,1,18,1,4,1,18,1,6,1,28,1,0,1,12,5,31,1,25,1,3,1,16,1,13,1,15,1,4,1,18,
    1,6,1,26,1,2,1,12,1,31,1,29,3,31,1,27,1,7,1,16,1,14,1,15,1,6,1,18,1,6,1,26,1,0,1,2,1,4,1,23,
    1,4,1,6,1,21,1,4,1,7,1,16,1,14,1,15,1,4,1,15,1,6,1,24,1,0,1,3,1,4,1,23,2,6,1,21,1,4,1,8,
    1,12,1,21,1,23,1,19,1,24,1,20,1,26,1,7,1,16,5,31,1,29,1,8,1,12,5,31,1,28,1,0,1,16,1,31,1,29,3,31,
    1,29,1,8,1,12,1,29,4,31,1,29,1,0,1,12,1,20,1,27,2,21,1,28,1,19,1,8,1,12,1,23,1,26,1,21,1,26,1,23,
    1,26,1,0,1,2,1,1,1,21,2,1,1,19,1,1,1,8,1,16,1,14,1,15,1,6,1,15,1,6,1,24,1,7,1,12,1,19,1,27,
    2,20,1,26,1,17,1,9,1,16,1,14,1,15,1,6,1,18,1,6,1,26,1,0,1,12,5,31,1,27,1,9,1,16,1,14,1,15,1,6,
    1,18,1,6,1,26,1,0,1,12,5,31,1,27,1,9,1,22,1,6,1,15,1,4,1,18,1,6,1,28,1,0,1,8,1,6,1,20,1,15,
    1,6,1,24,1,14,1,9,1,22,1,19,1,24,1,18,1,26,1,19,1,29,1,0,1,8,1,1,1,15,1,13,1,1,1,20,1,5,1,9,
    1,17,2,31,1,23,1,17,1,31,1,28,1,0,1,11,1,25,2,28,1,26,1,29,1,16,1,9,1,22,2,28,1,10,1,3,1,17,1,30,
    1,0,1,11,1,27,4,31,1,16,1,9,1,21,1,13,1,19,1,7,1,9,1,17,1,30,1,0,1,9,1,17,1,21,1,27,1,19,1,24,
    1,12,1,9,1,19,1,6,1,15,1,2,1,7,1,18,2,0,1,9,2,1,1,21,1,1,1,4,1,12,1,11,1,15,2,14,1,13,1,6,
    1,19,3,0,1,12,1,21,1,27,2,23,1,11,1,16,1,14,1,15,1,6,1,15,1,6,1,23,3,0,1,12,3,31,1,27,1,9,1,22,
    1,13,1,18,1,6,1,18,1,13,1,29,3,0,1,11,1,14,1,18,1,20,1,10,1,9,1,22,1,29,4,31,1,28,3,0,1,9,1,4,
    1,13,1,18,1,3,1,9,2,21,1,24,1,23,1,24,1,25,4,0,1,9,1,12,1,31,1,27,1,11,1,12,1,15,1,14,1,6,1,15,
    1,6,1,20,5,0,1,9,1,12,1,11,1,9,1,17,1,21,1,19,1,4,1,15,1,6,1,29,5,0,3,9,1,8,1,22,1,29,1,27,
    1,20,1,24,1,21,7,0,1,11,1,9,1,0,1,25,2,26,2,31,1,29,27,0,2,8,14,0,1,7,1,9,14,0,1,7,1,8,6,0
};
static const u16 portalPal2[32] = { 0x0000, 0xABFF, 0xA7FF, 0xA3FF, 0xA3FF, 0xA7FF, 0xA7DF, 0xA7DF, 0xA7BF, 0xA79F, 0xA77E, 0x9F1B, 0xA2B6, 0x9A53, 0x99D0, 0x956B, 0x9508, 0x90C6, 0x90A5, 0x8CA5, 0x8C84, 0x8C84, 0x8463, 0x8463, 0x8842, 0x8842, 0x8421, 0x8421, 0x8000, 0x8000, 0x8000, 0x8000 };   // flip portal
static const u8 portalRle2[] = {
    21,0,1,2,1,3,1,0,1,17,1,20,10,0,2,3,1,2,1,3,1,15,1,21,1,31,9,0,1,2,1,4,2,3,1,0,1,18,1,21,
    8,0,1,3,1,2,2,4,1,2,1,3,1,15,1,16,1,18,1,17,6,0,1,2,1,9,1,13,1,11,2,3,1,14,1,23,1,31,1,28,
    5,0,1,5,1,3,1,13,1,25,1,0,1,9,1,2,1,11,1,19,1,24,1,20,5,0,1,1,1,9,1,17,2,0,1,11,1,2,1,1,
    2,17,1,18,1,20,4,0,1,2,1,13,1,31,3,0,1,4,1,1,1,16,1,26,2,31,4,0,1,3,1,15,1,30,3,0,1,9,1,3,
    1,14,1,22,2,31,4,0,1,3,1,17,1,25,3,0,1,9,1,2,1,12,1,21,2,24,3,0,1,1,1,9,6,0,1,2,1,10,2,19,
    4,0,1,1,1,11,1,31,5,0,1,3,1,1,1,19,1,29,2,31,2,0,1,1,1,13,1,29,5,0,1,4,1,1,1,17,1,26,1,29,
    1,31,2,0,1,1,1,15,1,31,5,0,1,6,1,1,1,16,1,26,2,31,2,0,1,3,1,15,1,27,5,0,1,6,1,2,1,15,1,23,
    2,27,2,0,1,3,1,13,6,0,1,6,1,2,1,15,1,19,4,0,1,3,1,21,6,0,1,6,1,3,1,14,1,23,1,29,1,28,1,19,
    1,0,1,8,1,23,1,28,5,0,1,7,1,2,1,13,1,23,2,31,1,20,1,0,1,9,1,26,1,28,6,0,1,3,1,13,1,22,2,31,
    1,20,1,0,1,8,1,26,1,27,6,0,1,2,1,12,1,23,2,29,1,20,1,0,1,8,8,0,1,1,1,12,1,22,1,18,3,0,1,10,
    1,24,7,0,1,1,1,12,1,22,1,26,1,25,1,24,1,0,1,11,1,30,7,0,1,5,1,12,1,22,2,31,1,27,1,0,1,11,1,30,
    7,0,1,6,1,12,1,22,2,29,1,27,1,0,1,11,1,30,7,0,1,5,1,12,1,22,2,31,1,27,1,0,1,10,1,25,7,0,1,1,
    1,12,1,23,1,26,1,25,1,24,1,0,1,10,1,20,7,0,1,1,1,12,1,22,2,20,1,18,1,0,1,11,1,31,6,0,1,8,1,7,
    1,13,1,22,2,31,1,25,1,0,1,10,1,28,6,0,1,9,1,7,1,14,1,23,2,29,1,24,1,0,1,10,1,26,6,0,1,9,1,7,
    1,14,1,23,2,31,1,25,1,0,1,9,1,16,6,0,1,8,1,7,1,15,2,21,1,24,1,20,1,0,1,8,1,13,6,0,1,9,1,7,
    1,16,1,21,4,0,1,7,1,16,1,29,5,0,1,9,1,7,1,16,1,26,1,29,1,24,2,0,1,1,1,15,1,31,5,0,1,9,1,7,
    1,18,1,26,1,31,1,25,2,0,1,1,1,14,1,31,5,0,1,9,1,7,1,19,1,29,1,31,1,26,2,0,1,1,1,12,1,20,5,0,
    1,8,1,10,1,21,2,19,1,18,3,0,1,10,1,18,1,17,4,0,1,7,1,12,1,21,1,18,1,17,4,0,1,10,1,28,1,27,4,0,
    1,7,1,14,1,22,1,31,1,28,4,0,1,7,1,17,1,30,3,0,1,9,1,7,1,16,1,26,1,31,1,28,4,0,1,1,1,14,1,25,
    3,0,1,9,1,7,1,18,1,23,1,25,1,24,4,0,1,7,1,10,4,0,1,7,1,11,1,19,8,0,1,9,1,22,1,25,1,0,1,10,
    1,7,1,14,1,22,1,31,1,26,6,0,1,1,1,12,1,27,1,0,2,7,1,16,1,22,1,28,1,24,7,0,1,1,1,10,1,9,1,7,
    1,0,1,17,1,24,9,0,1,9,2,1,1,7,1,15,1,19,1,28,10,0,2,8,1,0,1,15,1,16,13,0,1,14,1,17,7,0
};
static const u16 portalPal3[32] = { 0x0000, 0xFBD5, 0xFFEF, 0xFFEE, 0xFFAE, 0xFFED, 0xFFCD, 0xFF8D, 0xFF89, 0xFF48, 0xFF28, 0xFF24, 0xF707, 0xFF05, 0xFF02, 0xD28E, 0xDE67, 0xFEC2, 0xE243, 0xB5A8, 0xBD84, 0xA525, 0x98C5, 0x98C3, 0x8C83, 0x9061, 0x8422, 0x8420, 0x8000, 0x8000, 0x8000, 0x8000 };   // normal portal
static const u8 portalRle3[] = {
    4,0,2,2,1,21,1,23,11,0,1,4,2,5,1,0,1,22,1,28,10,0,1,3,1,6,1,5,1,3,1,21,1,24,1,26,8,0,1,4,
    1,3,2,6,1,5,1,15,1,21,1,24,8,0,1,3,1,8,1,18,1,8,1,3,1,4,1,24,1,29,1,28,7,0,1,3,1,20,1,30,
    1,0,1,6,1,2,1,21,1,27,1,28,6,0,1,2,1,6,1,21,2,0,1,7,1,3,1,19,2,22,6,0,1,2,1,16,1,31,2,0,
    1,7,1,3,1,15,1,25,1,29,1,28,5,0,1,3,1,20,1,29,3,0,1,5,1,7,1,24,1,29,1,31,5,0,1,3,1,23,1,30,
    3,0,1,6,1,2,1,23,2,28,5,0,1,7,5,0,1,6,1,2,1,23,1,25,6,0,1,7,1,29,4,0,1,7,1,3,1,21,1,27,
    1,31,1,29,4,0,1,16,1,31,5,0,1,3,1,19,1,27,2,31,3,0,1,2,1,16,1,31,5,0,1,3,1,15,2,23,1,24,3,0,
    1,2,1,19,1,31,5,0,1,5,3,0,1,21,3,0,1,3,1,15,1,24,5,0,1,6,3,2,4,0,1,3,1,19,6,0,1,6,4,2,
    1,4,2,0,1,5,1,23,1,31,5,0,1,6,4,4,1,2,2,0,1,6,1,23,1,30,5,0,2,6,5,4,1,0,1,7,1,25,1,30,
    5,0,1,8,1,5,1,4,2,7,1,4,1,3,1,0,1,7,1,23,1,26,5,0,1,6,1,10,1,16,1,7,1,3,2,16,1,4,1,8,
    1,19,6,0,1,6,1,16,1,22,1,21,1,20,1,22,1,19,1,7,1,12,1,25,6,0,1,8,1,12,1,15,1,1,1,15,1,1,1,16,
    1,7,1,12,1,27,6,0,1,9,1,8,1,19,2,1,1,15,1,16,1,7,1,12,1,27,6,0,1,9,1,8,1,20,1,15,1,1,1,19,
    1,8,1,10,1,12,1,27,6,0,1,9,1,8,1,12,2,15,1,18,1,8,2,10,7,0,1,11,2,9,1,19,1,21,1,12,1,9,1,10,
    1,12,1,24,6,0,1,11,1,9,1,10,1,16,1,20,1,9,2,10,1,13,1,25,6,0,2,11,1,13,2,10,1,13,1,10,1,0,1,13,
    1,25,6,0,1,14,1,11,3,13,1,11,1,10,1,0,1,11,1,25,1,31,5,0,1,14,1,11,2,13,1,11,1,10,2,0,1,11,1,20,
    6,0,1,14,3,13,1,10,3,0,1,11,1,18,6,0,1,14,1,12,6,0,1,11,1,20,1,30,5,0,1,14,1,16,1,22,2,21,3,0,
    1,11,1,20,1,30,5,0,1,14,1,19,1,25,1,28,1,31,4,0,1,20,1,30,5,0,1,14,1,21,1,27,1,31,1,28,4,0,1,18,
    1,26,4,0,1,17,1,14,1,22,1,27,1,29,1,26,4,0,1,17,1,22,4,0,1,17,1,14,3,22,5,0,1,17,1,27,1,26,3,0,
    1,17,1,13,1,24,1,29,1,28,5,0,1,14,1,23,1,30,3,0,1,17,1,16,1,24,1,31,1,28,5,0,1,11,1,20,1,26,3,0,
    1,14,1,19,1,24,1,27,1,26,6,0,1,17,3,0,1,17,1,14,1,21,1,22,8,0,1,17,1,25,1,27,1,0,1,17,1,14,1,22,
    1,27,1,28,7,0,1,14,1,20,1,30,1,0,1,14,1,16,1,24,1,29,1,28,8,0,1,14,1,18,2,14,1,19,1,22,1,24,9,0,
    1,17,2,14,1,13,1,22,1,28,1,26,10,0,1,14,1,17,1,0,1,19,1,24,13,0,1,21,1,24,8,0
};
static const u16 portalPal4[32] = { 0x0000, 0xCFBF, 0xCF9F, 0xC79F, 0xC77F, 0xBF3F, 0xAEFF, 0xB6DB, 0x967F, 0x8E3F, 0x8A3F, 0x8A3F, 0x8A1F, 0xAA39, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x8A1F, 0x85FF, 0x85FF, 0x85FF, 0x99B6, 0x8025, 0x8004, 0x9002, 0x8800, 0x8000 };   // ball portal
static const u8 portalRle4[] = {
    6,0,1,21,2,20,1,21,11,0,1,20,1,10,2,22,1,10,1,20,9,0,1,16,1,9,1,22,2,8,1,22,1,9,1,16,8,0,1,14,
    1,17,1,9,2,26,1,9,1,17,1,14,7,0,1,14,1,11,1,9,1,7,2,28,1,7,1,9,1,11,1,14,6,0,1,14,1,24,1,6,
    1,4,2,0,1,4,1,6,1,24,1,14,5,0,1,14,1,10,1,22,1,4,4,0,1,4,1,22,1,10,1,14,4,0,1,14,1,15,1,8,
    1,1,4,0,1,1,1,8,1,15,1,14,4,0,1,16,1,25,1,6,1,1,1,0,2,27,1,0,1,1,1,6,1,25,1,16,4,0,1,10,
    1,24,1,5,2,0,2,27,2,0,1,5,1,24,1,10,3,0,1,14,1,10,1,21,1,4,6,0,1,4,1,21,1,10,1,14,2,0,1,14,
    1,15,1,9,1,3,6,0,1,3,1,9,1,15,1,14,2,0,1,16,1,23,1,8,1,1,6,0,1,1,1,8,1,23,1,16,2,0,1,16,
    1,24,1,6,1,2,2,0,2,27,2,0,1,2,1,6,1,24,1,16,2,0,1,11,1,25,1,6,1,2,2,0,2,27,2,0,1,2,1,6,
    1,25,1,11,1,0,1,18,1,10,1,25,1,5,1,1,6,0,1,1,1,5,1,25,1,10,1,18,1,16,1,10,1,24,1,5,8,0,1,5,
    1,24,1,10,1,16,1,20,1,11,1,23,1,5,8,0,1,5,1,23,1,11,2,20,1,12,1,23,1,4,3,0,2,27,3,0,1,4,1,23,
    1,12,2,20,1,12,1,20,1,3,3,0,2,28,3,0,1,3,1,20,1,12,2,20,1,12,1,19,1,4,2,0,4,29,2,0,1,4,1,19,
    1,12,2,20,1,17,1,9,1,3,1,0,6,29,1,0,1,3,1,9,1,17,1,20,1,16,1,17,1,9,1,3,1,0,6,30,1,0,1,3,
    1,9,1,17,1,16,1,20,1,17,1,9,1,2,1,0,6,13,1,0,1,2,1,9,1,17,2,20,1,17,1,9,1,2,1,0,6,13,1,0,
    1,2,1,9,1,17,1,20,1,16,1,17,1,9,1,3,1,0,6,30,1,0,1,3,1,9,1,17,1,16,1,20,1,17,1,9,1,3,1,0,
    6,29,1,0,1,3,1,9,1,17,2,20,1,12,1,19,1,4,2,0,4,29,2,0,1,4,1,19,1,12,2,20,1,12,1,20,1,3,3,0,
    2,28,3,0,1,3,1,20,1,12,2,20,1,12,1,23,1,4,8,0,1,4,1,23,1,12,2,20,1,11,1,23,1,5,8,0,1,5,1,23,
    1,11,1,20,1,16,1,10,1,24,1,5,8,0,1,5,1,24,1,10,1,16,1,18,1,10,1,25,1,5,1,2,2,0,2,27,2,0,1,2,
    1,5,1,25,1,10,1,18,1,0,1,11,1,25,1,6,1,2,2,0,2,27,2,0,1,2,1,6,1,25,1,11,2,0,1,16,1,24,1,6,
    1,1,6,0,1,1,1,6,1,24,1,16,2,0,1,16,1,23,1,8,1,1,6,0,1,1,1,8,1,23,1,16,2,0,1,14,1,15,1,9,
    1,3,2,0,2,27,2,0,1,3,1,9,1,15,1,14,2,0,1,14,1,10,1,21,1,4,2,0,2,27,2,0,1,4,1,21,1,10,1,14,
    3,0,1,10,1,24,1,5,6,0,1,5,1,24,1,10,4,0,1,16,1,25,1,6,1,1,4,0,1,1,1,6,1,25,1,16,4,0,1,14,
    1,15,1,8,1,1,4,0,1,1,1,8,1,15,1,14,4,0,1,14,1,10,1,22,1,3,1,0,2,28,1,0,1,3,1,22,1,10,1,14,
    5,0,1,14,1,25,1,6,1,7,2,28,1,7,1,6,1,25,1,14,6,0,1,14,2,11,1,4,2,0,1,4,2,11,1,14,7,0,1,12,
    1,23,1,8,2,1,1,8,1,23,1,12,8,0,1,16,1,9,1,23,2,9,1,23,1,9,1,16,9,0,1,20,1,10,2,17,1,10,1,20,
    11,0,1,21,2,20,1,21,6,0
};
static const u16 portalPal5[32] = { 0x0000, 0xE3FF, 0xBFBE, 0xA39F, 0xDB3B, 0xDEF7, 0x931F, 0xA2BD, 0x829F, 0x863F, 0xD6B5, 0xC254, 0x89DD, 0x9DB4, 0xADAD, 0x88F2, 0xA12B, 0xA529, 0xA108, 0x9CE7, 0x94A5, 0x8C63, 0x844F, 0x8427, 0x8842, 0x8422, 0x8421, 0x8421, 0x8000, 0x8000, 0x8000, 0x8000 };   // ufo portal
static const u8 portalRle5[] = {
    8,0,1,6,1,8,14,0,1,6,1,9,14,0,1,8,1,9,25,0,2,3,1,0,1,15,1,25,1,24,3,26,1,21,6,0,3,3,1,12,
    1,23,5,31,5,0,5,3,1,22,1,19,1,20,1,14,1,21,1,14,1,28,4,0,1,3,1,6,1,12,1,3,1,2,1,22,1,10,1,14,
    1,4,1,14,1,5,1,20,4,0,1,3,1,13,1,25,1,7,1,3,1,12,1,16,1,19,1,17,1,19,1,18,1,20,3,0,2,3,1,5,
    1,20,1,11,2,3,1,23,5,31,1,26,2,0,1,3,1,13,1,31,1,28,1,27,1,7,1,2,1,22,1,21,1,27,1,21,1,26,1,21,
    1,27,2,0,1,3,1,23,3,31,1,13,1,2,1,22,1,10,1,17,1,5,1,19,1,10,1,24,2,0,1,3,1,5,1,18,1,14,1,5,
    1,13,1,3,1,15,1,11,1,14,2,11,1,4,1,20,2,0,1,7,1,10,1,20,1,14,1,10,1,19,1,3,1,12,3,14,1,2,1,8,
    1,16,1,0,1,2,1,13,4,31,1,25,1,3,1,7,1,16,1,10,1,17,1,7,1,8,1,13,1,30,1,3,1,15,1,31,1,29,3,31,
    1,7,1,3,1,22,1,20,1,24,1,7,1,3,1,19,1,28,1,3,1,13,1,19,1,26,1,18,1,20,1,24,1,7,1,3,1,22,2,31,
    1,25,1,20,1,31,1,26,1,3,1,1,1,5,1,20,1,1,1,11,1,17,1,1,1,3,1,22,1,24,1,28,1,26,1,31,1,24,1,27,
    1,3,1,16,1,21,1,26,1,19,1,21,1,24,1,13,1,3,1,22,1,10,1,19,1,5,1,19,1,10,1,28,1,6,1,23,5,31,1,13,
    1,3,1,22,1,10,1,18,1,5,1,19,1,10,1,27,1,6,1,25,5,31,1,15,1,3,1,22,1,10,1,18,1,5,1,19,1,10,1,27,
    1,6,1,5,1,14,1,19,1,5,1,18,1,14,1,2,1,6,1,22,1,10,1,17,1,5,1,18,1,10,1,24,1,6,1,4,1,14,1,18,
    1,4,1,17,1,14,1,4,1,6,1,15,1,16,1,21,1,17,1,21,1,18,1,26,1,8,1,29,5,31,1,23,1,6,1,15,1,29,4,31,
    1,28,1,8,1,29,5,31,1,22,1,6,1,15,1,29,4,31,1,28,1,8,1,20,1,26,1,27,1,21,1,26,1,24,1,15,1,6,1,15,
    1,21,1,27,1,21,1,27,1,21,1,27,1,6,1,1,1,11,1,17,1,1,1,14,1,11,1,1,1,8,1,15,1,10,1,18,1,5,1,18,
    1,10,1,24,1,8,1,14,1,20,1,21,1,14,1,21,1,20,1,13,1,8,1,22,1,10,1,18,1,5,1,19,1,10,1,27,1,9,1,25,
    5,31,1,15,1,6,1,22,1,10,1,19,1,5,1,19,1,10,1,28,1,9,1,25,5,31,1,15,1,8,1,22,1,5,1,18,1,4,1,18,
    1,10,1,28,1,9,1,11,1,14,1,24,1,11,1,17,1,20,1,7,1,8,1,22,1,14,1,21,1,14,1,24,1,17,1,28,1,9,1,1,
    1,4,1,20,1,1,1,10,1,17,1,2,1,9,1,22,2,31,1,23,1,16,1,31,1,27,1,9,1,15,1,21,1,28,2,21,1,28,1,12,
    1,8,1,23,1,31,1,25,1,7,1,3,1,19,1,30,1,8,1,22,5,31,2,12,1,16,1,14,1,18,1,7,1,8,1,13,1,30,1,0,
    1,15,1,21,1,27,2,21,1,25,2,12,1,14,1,11,1,14,1,2,1,7,1,16,2,0,1,7,1,1,1,14,1,11,1,1,1,16,1,12,
    1,15,1,11,1,14,2,11,1,5,1,20,2,0,1,12,1,18,2,21,1,18,1,16,1,9,1,22,1,10,1,17,1,5,1,19,1,10,1,24,
    2,0,1,12,1,25,3,31,1,15,1,9,1,22,1,10,1,18,1,5,1,18,1,10,1,31,2,0,1,9,1,13,1,14,1,24,1,17,1,12,
    1,9,1,23,1,26,1,28,1,26,1,31,1,26,1,27,3,0,1,7,1,4,1,19,1,11,1,9,1,12,1,23,1,26,1,24,1,26,1,24,
    1,27,4,0,1,12,1,25,1,31,1,22,1,9,1,22,1,10,1,17,1,5,1,17,1,10,1,21,4,0,1,9,1,12,1,15,1,12,1,9,
    1,22,1,19,1,14,1,5,1,17,1,10,1,31,5,0,3,9,1,12,1,23,1,31,1,20,1,19,2,20,6,0,2,9,1,0,1,15,1,25,
    1,26,4,31,27,0,2,8,14,0,1,6,1,9,14,0,2,8,6,0
};
static const u16 portalPal6[32] = { 0x0000, 0xCBF1, 0xCB92, 0xAFCA, 0x9BE5, 0x97E3, 0x9BA5, 0x93E2, 0x8FE0, 0x8BE0, 0x83E0, 0x8FC1, 0x8760, 0xAF2B, 0x8F01, 0xB20D, 0x8600, 0xA50A, 0x9124, 0x94C6, 0x9084, 0x8842, 0x8461, 0x8421, 0x8421, 0x8421, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000 };   // big portal
static const u8 portalRle6[] = {
    1,0,1,7,1,11,1,23,1,31,1,29,1,0,1,4,1,8,1,4,1,19,1,26,1,28,4,0,1,4,1,14,1,24,1,23,1,19,1,0,
    1,3,1,5,1,4,1,19,1,26,1,21,4,0,1,1,1,5,1,14,1,20,3,0,1,3,1,5,1,3,1,15,1,20,5,0,1,5,1,11,
    1,23,4,0,2,7,1,2,1,23,1,25,1,21,3,0,1,7,1,14,1,27,4,0,2,7,1,2,1,21,1,31,1,24,3,0,1,7,1,14,
    1,27,4,0,1,5,1,7,1,2,1,20,1,31,1,23,3,0,1,7,1,14,1,28,4,0,1,5,1,8,1,2,1,19,1,31,1,23,3,0,
    1,7,1,16,1,27,4,0,1,4,1,8,1,2,1,19,1,31,1,23,2,0,1,3,1,7,1,16,1,27,4,0,1,4,1,8,1,1,1,17,
    1,31,1,23,2,0,1,5,1,7,1,16,1,27,4,0,1,4,1,8,1,1,1,17,1,28,1,21,2,0,1,3,1,7,1,16,1,17,4,0,
    1,3,1,8,1,1,1,17,1,20,1,17,1,0,1,3,1,4,1,16,1,22,4,0,1,3,1,4,1,3,1,17,1,23,3,0,1,5,1,8,
    1,23,1,27,1,26,3,0,1,5,1,9,1,2,1,19,1,31,1,26,2,0,1,5,1,11,1,22,1,29,1,30,3,0,1,4,1,9,1,1,
    1,19,1,29,1,28,2,0,1,7,1,11,1,23,1,28,1,30,3,0,1,5,1,9,1,1,1,17,1,31,1,28,2,0,1,7,1,12,1,24,
    1,28,1,30,3,0,1,5,1,10,1,1,1,17,1,31,1,28,2,0,1,8,1,12,1,24,1,28,1,29,3,0,1,4,1,10,1,1,1,17,
    1,31,1,26,2,0,1,8,1,12,1,25,1,29,1,31,3,0,1,4,1,10,1,1,1,17,1,29,1,28,2,0,1,8,1,12,1,27,1,25,
    1,21,3,0,1,4,1,10,1,1,1,17,1,31,1,23,2,0,1,3,1,6,1,16,1,20,4,0,1,3,1,4,1,3,1,15,2,20,3,0,
    1,4,1,9,1,22,5,0,1,1,1,10,1,3,1,15,1,29,1,25,1,24,1,0,1,5,1,10,1,22,6,0,1,10,1,3,1,15,1,31,
    1,26,1,25,1,0,1,5,1,10,1,22,6,0,1,10,1,3,1,15,1,31,1,28,1,26,1,0,1,5,1,10,1,22,6,0,1,10,1,3,
    1,15,1,31,1,29,1,26,1,0,1,5,1,10,1,22,6,0,1,10,1,3,1,15,1,31,1,29,1,26,1,0,1,5,1,10,1,22,6,0,
    1,10,1,3,1,15,1,31,1,28,1,26,1,0,1,5,1,10,1,22,6,0,1,10,1,3,1,15,2,31,1,28,1,0,1,7,1,10,1,20,
    6,0,1,10,1,3,1,15,1,24,2,20,1,1,1,6,1,14,1,18,5,0,1,4,1,3,1,15,2,19,2,0,1,7,1,12,1,27,1,23,
    1,20,3,0,1,4,1,10,1,1,1,17,1,31,1,21,1,20,1,0,1,9,1,12,1,25,1,28,1,31,3,0,1,5,1,10,1,1,1,17,
    1,28,2,29,1,0,1,8,1,12,1,26,1,29,1,28,3,0,1,6,1,10,1,1,1,17,1,31,1,26,1,25,1,0,1,8,1,12,1,26,
    2,29,3,0,1,6,1,10,1,1,1,17,1,31,1,28,1,26,1,0,1,11,1,12,1,25,1,28,1,29,3,0,1,6,1,10,1,2,1,17,
    1,31,1,28,1,26,1,0,1,5,1,12,1,24,2,29,3,0,1,6,1,10,1,2,1,19,1,31,1,28,1,26,1,0,1,11,1,12,1,24,
    1,27,1,25,3,0,1,11,1,10,1,2,1,19,1,31,1,25,1,24,1,0,1,6,1,11,1,22,1,24,1,17,3,0,1,6,1,11,1,2,
    1,19,1,26,1,17,3,0,1,3,1,14,1,22,5,0,1,6,1,12,1,2,1,17,4,0,1,6,1,9,1,18,1,21,4,0,1,6,1,12,
    1,1,1,17,1,24,1,21,3,0,1,11,1,18,1,29,4,0,1,6,1,12,1,2,1,19,1,31,1,29,3,0,1,11,1,16,1,29,4,0,
    1,6,1,12,1,2,1,19,1,30,1,26,3,0,1,12,1,16,1,28,4,0,1,14,1,12,1,2,1,20,1,31,1,28,3,0,1,12,1,16,
    1,27,4,0,1,14,1,12,1,2,1,21,1,30,1,26,3,0,1,12,1,16,1,27,1,20,3,0,1,14,1,12,1,2,1,23,1,30,1,26,
    3,0,1,14,1,16,1,23,4,0,1,14,1,6,1,2,1,24,2,23,2,0,1,6,1,16,1,26,1,20,3,0,2,6,1,15,1,19,1,20,
    4,0,1,14,1,16,1,27,1,24,1,20,2,0,1,12,1,6,1,19,1,31,1,21,4,0,1,14,1,16,1,27,1,31,1,23,1,0,1,14,
    1,12,1,6,1,19,1,28,1,25,3,0
};
static const u16 portalPal7[32] = { 0x0000, 0xFEDF, 0xF2BB, 0xFE3F, 0xDA55, 0xFDFF, 0xFDDF, 0xF9FE, 0xFDBF, 0xFD5F, 0xF91E, 0xED5A, 0xBD6E, 0xA928, 0xFCFF, 0xFCDF, 0xFC9F, 0xF4BB, 0xD492, 0xA088, 0x94A4, 0x8C63, 0x8842, 0x8421, 0x8822, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000 };   // mini portal
static const u8 portalRle7[] = {
    1,0,1,6,1,11,1,26,1,27,1,25,1,0,3,5,1,20,1,26,1,27,4,0,1,3,1,11,1,19,1,25,1,20,2,0,2,3,1,12,
    2,22,5,0,1,5,1,11,1,20,4,0,1,7,1,3,1,4,1,20,5,0,1,5,1,11,1,22,4,0,1,7,1,5,1,2,2,21,1,20,
    3,0,1,5,1,11,1,28,4,0,1,7,1,6,1,2,1,21,1,31,1,25,3,0,1,5,1,11,1,30,4,0,1,7,1,6,1,2,1,20,
    1,28,1,23,3,0,1,5,1,18,1,31,4,0,1,7,1,6,1,1,1,19,1,31,1,23,3,0,1,5,1,12,1,31,4,0,1,7,1,6,
    1,1,1,13,1,31,1,23,2,0,1,7,1,5,1,12,1,31,4,0,1,7,1,6,1,1,1,13,1,31,1,23,2,0,1,7,1,5,1,19,
    1,27,4,0,1,7,1,6,1,1,1,13,1,27,1,22,2,0,1,7,1,5,1,19,1,21,4,0,2,5,1,1,1,12,1,23,1,20,1,0,
    2,7,1,19,1,21,4,0,1,7,1,5,1,1,1,13,1,23,1,13,2,0,1,5,1,8,1,24,1,31,1,21,3,0,1,7,1,6,1,1,
    1,13,1,31,2,23,1,0,1,6,1,8,1,23,1,30,1,22,3,0,1,7,1,8,1,1,1,13,1,28,1,27,1,31,1,0,1,6,1,11,
    1,24,1,31,1,22,3,0,1,7,1,8,1,1,1,13,1,31,1,27,1,31,1,0,1,6,1,11,1,25,1,31,1,22,3,0,1,7,1,8,
    1,1,1,13,1,31,1,27,1,31,1,0,1,6,1,11,1,26,1,31,1,22,3,0,1,7,1,9,1,1,1,13,1,31,1,26,1,27,1,0,
    1,8,1,11,1,25,1,31,1,22,3,0,1,8,1,9,1,1,1,13,1,28,1,27,1,31,1,0,1,8,1,11,1,31,1,27,1,20,3,0,
    1,9,1,10,1,1,1,13,1,31,1,23,1,22,1,0,1,8,1,11,1,19,1,20,4,0,1,7,1,8,1,3,1,12,1,21,1,20,3,0,
    2,9,1,19,6,0,1,10,1,3,1,4,1,21,1,12,1,13,1,0,2,10,1,24,6,0,1,14,1,6,1,4,1,31,1,27,1,31,1,0,
    1,10,1,14,1,24,6,0,1,15,1,6,1,4,1,31,1,26,1,27,1,0,1,10,1,14,1,24,6,0,1,15,1,6,1,4,1,31,1,27,
    1,31,1,0,1,14,1,15,1,24,6,0,1,15,1,6,1,4,1,31,1,27,1,28,1,0,1,14,1,15,1,24,6,0,1,15,1,6,1,4,
    1,28,1,25,1,27,1,0,1,14,1,15,1,24,6,0,1,15,1,8,1,4,3,31,1,0,1,10,1,15,1,21,6,0,1,16,1,6,1,4,
    1,23,2,20,1,0,1,10,1,17,1,19,5,0,1,10,1,9,1,4,1,13,1,20,2,0,1,9,1,17,1,24,1,23,1,20,3,0,1,10,
    1,16,1,3,1,13,1,31,1,22,1,20,1,0,1,15,1,17,1,27,1,29,1,23,3,0,1,10,1,16,1,3,1,13,1,27,1,30,1,23,
    1,0,1,14,1,17,1,26,1,27,1,23,3,0,1,14,1,16,1,3,1,13,1,31,1,26,1,23,1,0,1,14,1,17,1,27,1,30,1,23,
    3,0,1,10,1,16,1,3,1,13,1,31,1,27,1,23,1,0,1,14,1,17,1,26,1,31,1,23,3,0,1,10,1,16,1,3,1,13,1,31,
    1,27,1,23,1,0,1,15,1,17,1,25,1,28,1,23,3,0,1,14,1,16,1,1,1,13,1,31,1,27,1,23,1,0,1,15,1,17,1,24,
    1,28,1,23,3,0,1,10,1,16,1,1,1,13,2,31,1,23,1,0,1,14,1,17,1,26,1,25,1,19,3,0,1,10,1,16,1,2,1,20,
    1,31,1,20,1,13,2,0,1,10,1,18,1,19,5,0,1,10,1,14,1,11,1,13,4,0,1,10,1,15,1,19,1,23,4,0,1,14,1,16,
    1,3,1,13,1,27,1,23,2,0,1,10,1,16,1,19,1,31,4,0,1,10,1,16,1,3,1,13,1,31,1,27,3,0,1,16,1,19,1,31,
    4,0,1,14,1,16,1,3,1,13,1,31,1,27,3,0,1,15,1,18,1,31,4,0,1,14,1,16,1,2,1,20,1,31,1,27,3,0,1,15,
    1,18,1,31,4,0,1,17,1,16,1,2,1,20,1,28,1,27,3,0,1,16,1,18,1,30,4,0,1,17,1,16,1,2,1,22,2,31,3,0,
    1,17,1,18,1,23,4,0,1,17,1,15,1,2,2,21,1,22,2,0,1,10,1,18,1,19,1,21,3,0,1,7,1,17,1,11,1,12,1,20,
    4,0,1,16,1,18,1,31,1,22,1,20,2,0,1,15,1,10,1,20,1,29,1,21,4,0,1,17,1,18,1,27,1,31,1,23,2,0,1,16,
    1,10,1,20,1,26,1,25,3,0
};

static void rleDecode(const u8 *rle, unsigned len, const u16 *pal, u16 *out, int n) {
    int k = 0;
    for (unsigned i = 0; i + 1 < len; i += 2)
        for (int c = 0; c < rle[i] && k < n; c++) out[k++] = pal[rle[i + 1]];
}

static void sprFromIdx(Spr *sp, const u8 *idx, int w, int h) {
    sp->w = (u8)w; sp->h = (u8)h;
    for (int i = 0; i < w * h; i++) { sp->px[i] = idx[i] ? objPal[idx[i]] : 0; sp->a[i] = idx[i] ? 32 : 0; }
}

static void sprRot90(Spr *d, const Spr *sp) {                  // clockwise quarter turn
    d->w = sp->h; d->h = sp->w;
    for (int y = 0; y < sp->h; y++)
        for (int x = 0; x < sp->w; x++) {
            int o = x * d->w + (sp->h - 1 - y);
            d->px[o] = sp->px[y * sp->w + x];
            d->a[o] = sp->a[y * sp->w + x];
        }
}

static void loadObjectArt(void) {
    sprBlock[0].w = sprBlock[0].h = 16;
    sprSpike[0].w = sprSpike[0].h = 16;
    for (int i = 0; i < 256; i++) {
        sprBlock[0].px[i] = blockPx[i]; sprBlock[0].a[i] = blockA32[i];
        sprSpike[0].px[i] = spikePx[i]; sprSpike[0].a[i] = spikePx[i] ? 32 : 0;
    }
    sprSSpike[0].w = 16; sprSSpike[0].h = 8;                    // small spike: your spike picture at half height
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 16; i++) {
            u16 p = spikePx[(2 * j) * 16 + i];
            sprSSpike[0].px[j * 16 + i] = p; sprSSpike[0].a[j * 16 + i] = p ? 32 : 0;
        }
    sprSlab[0].w = 16; sprSlab[0].h = 8;                        // half block: 16 x 8
    for (int i = 0; i < 16 * 8; i++) { sprSlab[0].px[i] = slabPx[i]; sprSlab[0].a[i] = 32; }
    for (int c = 0; c < 3; c++) sprFromIdx(&sprPad[c][0], &padIdx[c * 96], 16, 6);
    for (int k = 1; k < 4; k++) {
        sprRot90(&sprBlock[k], &sprBlock[k - 1]);
        sprRot90(&sprSlab[k], &sprSlab[k - 1]);
        sprRot90(&sprSpike[k], &sprSpike[k - 1]);
        sprRot90(&sprSSpike[k], &sprSSpike[k - 1]);
        for (int c = 0; c < 3; c++) sprRot90(&sprPad[c][k], &sprPad[c][k - 1]);
    }
    for (int c = 0; c < 5; c++) sprFromIdx(&sprOrb[c], &orbIdx[c * 256], 16, 16);
    sprFromIdx(&sprCoin, coinIdx, 16, 16);
    for (int i = 0; i < 24 * 10; i++) ufoPx[i] = ufoIdx[i] ? objPal[ufoIdx[i]] : 0;
    rleDecode(portalRle0, sizeof(portalRle0), portalPal0, portalPx[0], 16 * 48);
    rleDecode(portalRle1, sizeof(portalRle1), portalPal1, portalPx[1], 16 * 48);
    rleDecode(portalRle2, sizeof(portalRle2), portalPal2, portalPx[2], 16 * 48);
    rleDecode(portalRle3, sizeof(portalRle3), portalPal3, portalPx[3], 16 * 48);
    rleDecode(portalRle4, sizeof(portalRle4), portalPal4, portalPx[4], 16 * 48);
    rleDecode(portalRle5, sizeof(portalRle5), portalPal5, portalPx[5], 16 * 48);
    rleDecode(portalRle6, sizeof(portalRle6), portalPal6, portalPx[6], 16 * 48);
    rleDecode(portalRle7, sizeof(portalRle7), portalPal7, portalPx[7], 16 * 48);
}

static void blitSpr(const Spr *sp, int x, int y) {
    for (int j = 0; j < sp->h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= SH) continue;
        const u16 *p = &sp->px[j * sp->w];
        const u8 *al = &sp->a[j * sp->w];
        for (int i = 0; i < sp->w; i++) {
            int xx = x + i, a = al[i];
            if (xx < 0 || xx >= SW || a == 0) continue;
            u16 *dst = &target[yy * SW + xx];
            *dst = a >= 32 ? p[i] : blend555(p[i], *dst, (u32)a);
        }
    }
}

static void blitPx(const u16 *px, int w, int h, int x, int y) {
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= SH) continue;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            u16 p = px[j * w + i];
            if (xx >= 0 && xx < SW && p) target[yy * SW + xx] = p;
        }
    }
}

// The UFO with the player's icon (half size) on top of its glass dome.
#define UFO_W 24
#define UFO_H 10
#define UFO_PAD 8
#define UFO_CH (UFO_H + 2 * UFO_PAD)
static u16 ufoTmp[UFO_W * UFO_CH];
static int ufoBuiltFor = -1;

static void buildUfoSprite(void) {
    memset(ufoTmp, 0, sizeof(ufoTmp));
    memcpy(&ufoTmp[UFO_PAD * UFO_W], ufoPx, sizeof(ufoPx));
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int v = 0;
            for (int k = 0; k < 4 && !v; k++)
                v = (iconData[selIcon][2 * y + (k >> 1)] >> (30 - 2 * (2 * x + (k & 1)))) & 3;
            if (v) ufoTmp[y * UFO_W + 8 + x] = iconPal[v];
        }
}

// ---------- game state ----------
typedef struct {
    int scroll, py, vy, onGround, dead, deadTimer, thrust, rot, buffer;
    int md, gv, sm, fl;                // md = mode, gv = gravity (1 down, -1 up), sm = mini?, fl = floor height in tiles
    int used[4];                       // the last few orbs / pads touched, so each one fires once per pass
} Game;
static Game g;
#define mode (g.md)
#define gdir (g.gv)
enum { M_CUBE, M_GLIDER, M_BALL, M_UFO };
enum { STATE_MENU, STATE_PLAY, STATE_ICONS, STATE_PAUSED, STATE_LEVELS };
static int state = STATE_MENU;
static int ignoreJump = 0;
static int camY = 0;                   // how far the world is shifted down on screen (the camera follows the player up)
static u8 coinGot[8];

#define SMALL_SZ 10                    // size of the mini player (px)
#define PAD_Y_VEL 1500                 // yellow pad launch speed (8.8 fixed): ~3.4 blocks high
#define PAD_P_VEL 1050                 // pink pad
#define ORB_Y_VEL 1250                 // yellow orb
#define ORB_P_VEL 900                  // pink orb
#define ORB_R_VEL 1650                 // red orb
#define FLIP_KICK 500                  // push after a blue pad/orb or green orb flips gravity
#define UFO_KICK 1150                  // UFO hop
#define UFO_GRAV 90
#define UFO_MAX 1200

static void resetRun(void) {
    g.scroll = 0;
    g.py = (GROUND - TILE) << 8;
    g.vy = 0;
    g.onGround = 1;
    g.dead = 0;
    g.deadTimer = 0;
    g.thrust = 0;
    g.rot = 0;
    g.buffer = 0;
    g.md = M_CUBE;
    g.gv = 1;
    g.sm = 0;
    g.fl = 0;
    for (int k = 0; k < 4; k++) g.used[k] = -1;
    for (int k = 0; k < 8; k++) coinGot[k] = 0;
    camY = 0;
}

static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// Size of an object's picture / box in pixels (it is centred on cx, cy).
static void objSize(const Obj *o, int *w, int *h) {
    int t = o->type, odd = o->rot & 1;
    if (t >= O_P_SHIP) { *w = 16; *h = 48; }
    else if (t == O_SSPIKE || t == O_SLAB) { *w = odd ? 8 : 16; *h = odd ? 16 : 8; }
    else if (t >= O_PAD_Y && t <= O_PAD_P) { *w = odd ? 6 : 16; *h = odd ? 16 : 6; }
    else { *w = 16; *h = 16; }
}

// First object whose centre is at x or further right. (Every level list is sorted by cx, so the loops
// below only look at the few objects near the player or on screen.)
static int firstAtX(int x) {
    int lo = 0, hi = NUM_OBJ;
    while (lo < hi) {
        int mid = (lo + hi) >> 1;
        if (level[mid].cx < x) lo = mid + 1; else hi = mid;
    }
    return lo;
}

static int wasUsed(int idx) {
    for (int k = 0; k < 4; k++) if (g.used[k] == idx) return 1;
    return 0;
}
static void markUsed(int idx) {
    g.used[3] = g.used[2]; g.used[2] = g.used[1]; g.used[1] = g.used[0]; g.used[0] = idx;
}

// The ceiling: the old levels have a fixed one; in the big level the ship, ball and UFO get a corridor
// ten blocks high above their floor, and the cube has none.
static void bounds(int *ceilOn, int *ceilW) {
    if (levelGd) { *ceilOn = mode != M_CUBE; *ceilW = GROUND - g.fl * TILE - 10 * TILE; }
    else { *ceilOn = (mode != M_CUBE) || gdir == -1; *ceilW = CEIL; }
}

static void setMode(int m) {
    if (mode == m) return;
    mode = m;
    g.buffer = 0;
    if (m == M_BALL) g.rot = 0;
}
static void setBounds(const Obj *o) {            // the corridor's floor sits 5 blocks below the portal
    if (!levelGd) return;
    int f = o->cy / TILE - 5;
    g.fl = f < 0 ? 0 : f;
}
static void setSize(int small) {
    if (g.sm == small) return;
    int c = (g.py >> 8) + (g.sm ? SMALL_SZ : TILE) / 2;     // keep the centre where it was
    g.sm = small;
    g.py = (c - (small ? SMALL_SZ : TILE) / 2) << 8;
}
static void portalEffect(const Obj *o) {
    switch (o->type) {
        case O_P_SHIP:   setMode(M_GLIDER); setBounds(o); break;
        case O_P_UFO:    setMode(M_UFO);    setBounds(o); break;
        case O_P_BALL:   setMode(M_BALL);   setBounds(o); break;
        case O_P_CUBE:   setMode(M_CUBE); if (levelGd) g.fl = 0; break;
        case O_P_FLIP:   if (gdir != -1) { gdir = -1; g.onGround = 0; } break;
        case O_P_NORMAL: if (gdir != 1) { gdir = 1; g.onGround = 0; } break;
        case O_P_BIG:    setSize(0); break;
        case O_P_MINI:   setSize(1); break;
    }
}
static void padEffect(int ty) {
    g.onGround = 0;
    if (ty == O_PAD_Y) g.vy = -gdir * PAD_Y_VEL;
    else if (ty == O_PAD_P) g.vy = -gdir * PAD_P_VEL;
    else { gdir = -gdir; g.vy = gdir * FLIP_KICK; }             // blue pad: flips gravity
}
static void orbEffect(int ty) {
    g.onGround = 0;
    switch (ty) {
        case O_ORB_Y: g.vy = -gdir * ORB_Y_VEL; break;
        case O_ORB_P: g.vy = -gdir * ORB_P_VEL; break;
        case O_ORB_R: g.vy = -gdir * ORB_R_VEL; break;
        case O_ORB_B: gdir = -gdir; g.vy = gdir * FLIP_KICK; break;                 // blue orb: flips gravity
        case O_ORB_G: gdir = -gdir; g.vy = gdir * ORB_Y_VEL; break;                 // green orb: flips gravity and launches
    }
}

static void update(int held, int pressed) {
    if (g.dead) {
        if (++g.deadTimer > 40) resetRun();
        return;
    }
    if (pressed) g.buffer = BUF_FRAMES;

    // ---- what the player is touching right now: portals, pads, orbs and coins ----
    for (int i = firstAtX(((g.scroll >> 8) + PLAYER_X) - 24); i < NUM_OBJ; i++) {
        const Obj *o = &level[i];
        int psz = g.sm ? SMALL_SZ : TILE;
        int wx = (g.scroll >> 8) + PLAYER_X + (TILE - psz) / 2;
        int pyn = g.py >> 8;
        if (o->cx - 8 >= wx + psz) break;
        int ty = o->type;
        if (ty < O_PAD_Y) continue;
        int w, h;
        objSize(o, &w, &h);
        int l = o->cx - w / 2, t = GROUND - o->cy - h / 2;
        if (ty >= O_P_SHIP) {
            int touch = o->rot == 255 ? (l < wx + psz && wx < l + w)           // older levels: the whole column
                                       : overlap(wx, pyn, psz, psz, l, t, w, h);
            if (touch) portalEffect(o);
        } else if (ty <= O_PAD_P) {
            if (wasUsed(i) || !overlap(wx, pyn, psz, psz, l, t, w, h)) continue;
            markUsed(i);
            padEffect(ty);
        } else if (ty <= O_ORB_P) {                                             // orbs need a tap while touching
            if (g.buffer <= 0 || wasUsed(i)) continue;
            if (!overlap(wx, pyn, psz, psz, o->cx - 6, GROUND - o->cy - 6, 12, 12)) continue;
            markUsed(i);
            g.buffer = 0;
            orbEffect(ty);
        } else if (overlap(wx, pyn, psz, psz, o->cx - 6, GROUND - o->cy - 6, 12, 12)) {
            coinGot[o->rot & 7] = 1;
        }
    }

    int psz = g.sm ? SMALL_SZ : TILE;
    int oldpy = g.py >> 8;
    int prevTop = oldpy, prevBottom = oldpy + psz;

    g.thrust = 0;
    if (mode == M_CUBE) {
        if (held && g.onGround) { g.vy = -gdir * JUMP_VEL; g.onGround = 0; }
        g.vy += gdir * GRAVITY;
        if (g.vy > 1536) g.vy = 1536;
        if (g.vy < -1536) g.vy = -1536;
    } else if (mode == M_BALL) {
        if (g.buffer > 0 && g.onGround) {               // tap while touching a surface: flip gravity
            gdir = -gdir;
            g.vy = gdir * BALL_KICK;
            g.onGround = 0;
            g.buffer = 0;
        }
        g.vy += gdir * BALL_GRAV;
        if (g.vy > 1536) g.vy = 1536;
        if (g.vy < -1536) g.vy = -1536;
    } else if (mode == M_UFO) {
        if (g.buffer > 0) {                             // every tap is a hop, in mid-air too
            g.vy = -gdir * UFO_KICK;
            g.onGround = 0;
            g.buffer = 0;
        }
        g.vy += gdir * UFO_GRAV;
        if (g.vy > UFO_MAX) g.vy = UFO_MAX;
        if (g.vy < -UFO_MAX) g.vy = -UFO_MAX;
    } else {
        int a = held ? -GL_UP : GL_DOWN;
        g.thrust = held;
        g.vy += gdir * a;
        if (g.vy > GL_MAX) g.vy = GL_MAX;
        if (g.vy < -GL_MAX) g.vy = -GL_MAX;
    }

    g.scroll += SPEED;
    g.py += g.vy;
    g.onGround = 0;

    int wx = (g.scroll >> 8) + PLAYER_X + (TILE - psz) / 2;      // player's world x (the mini one stays centred)
    int py = g.py >> 8;

    // floor and ceiling
    int floorW = GROUND - g.fl * TILE;
    if (py + psz >= floorW) {
        py = floorW - psz;
        if (g.vy > 0) g.vy = 0;
        if (gdir == 1) g.onGround = 1;
    }
    int ceilOn, ceilW;
    bounds(&ceilOn, &ceilW);
    int topLim = ceilOn ? ceilW : (levelGd ? -1200 : 0);        // with no ceiling the screen edge (old levels) or the sky is the limit
    if (py <= topLim) {
        py = topLim;
        if (g.vy < 0) g.vy = 0;
        if (gdir == -1) g.onGround = 1;
    }

    // blocks and spikes
    int ins = g.sm ? 1 : 2;
    for (int i = firstAtX(wx - 8); i < NUM_OBJ; i++) {
        const Obj *o = &level[i];
        if (o->cx - 8 >= wx + psz) break;
        int ty = o->type;
        if (ty > O_SSPIKE) continue;
        int w, h;
        objSize(o, &w, &h);
        int l = o->cx - w / 2, t = GROUND - o->cy - h / 2;
        if (l + w <= wx || l >= wx + psz) continue;
        if (ty == O_BLOCK || ty == O_SLAB) {                      // solid: land on top, bump your head, die on the sides
            int bot = t + h;
            if (overlap(wx, py, psz, psz, l, t, w, h)) {
                int landed = 0;
                if (gdir == 1) {
                    if (g.vy >= 0 && prevBottom <= t + 4) {
                        py = t - psz; g.vy = 0; g.onGround = 1; landed = 1;
                    } else if (g.vy < 0 && prevTop >= bot - 4) {
                        py = bot; g.vy = 0; landed = 1;
                    }
                } else {
                    if (g.vy <= 0 && prevTop >= bot - 4) {
                        py = bot; g.vy = 0; g.onGround = 1; landed = 1;
                    } else if (g.vy > 0 && prevBottom <= t + 4) {
                        py = t - psz; g.vy = 0; landed = 1;
                    }
                }
                if (!landed) g.dead = 1;
            }
        } else {                                                  // spikes: only the narrow middle part near the base hurts
            int dir = o->rot & 3, hx, hy, hw = 6, hh = 6;
            if (ty == O_SPIKE) {
                switch (dir) {
                    case 0:  hx = l + 5; hy = t + 5; hh = 11; break;
                    case 1:  hx = l;     hy = t + 5; hw = 11; break;
                    case 2:  hx = l + 5; hy = t;     hh = 11; break;
                    default: hx = l + 5; hy = t + 5; hw = 11; break;
                }
            } else {
                switch (dir) {
                    case 0:  hx = l + 5; hy = t + 2; break;
                    case 1:  hx = l;     hy = t + 5; break;
                    case 2:  hx = l + 5; hy = t;     break;
                    default: hx = l + 2; hy = t + 5; break;
                }
            }
            if (overlap(wx + ins, py + ins, psz - 2 * ins, psz - 2 * ins, hx, hy, hw, hh)) g.dead = 1;
        }
    }
    if (py != (g.py >> 8)) g.py = py << 8;     // keep the sub-pixel position unless something moved the cube

    // cube spin: turn while airborne, snap to the nearest quarter turn on landing
    if (mode == M_CUBE) {
        if (g.onGround) g.rot = (((g.rot + 720) / 1440) % 4) * 1440;
        else g.rot = (g.rot + ROT_SPEED) % 5760;
    } else if (mode == M_BALL) {
        g.rot = (g.rot + gdir * BALL_SPIN + 5760) % 5760;   // roll (reverses on the ceiling)
    } else {
        g.rot = 0;
    }

    if (g.buffer > 0) g.buffer--;

    if ((g.scroll >> 8) + PLAYER_X > LEVEL_COLS * TILE) {      // finished: that's 100%, then loop
        bestPct[selLevel] = 100;
        resetRun();
    }
}

// ---------- camera ----------
// The big level is taller than the screen. In the ship, ball and UFO the camera locks onto the corridor;
// in the cube it follows the player up and down.
static void updateCamera(void) {
    if (!levelGd) { camY = 0; return; }
    int py = g.py >> 8, want;
    if (mode != M_CUBE) {
        want = g.fl * TILE;
    } else {
        want = camY;
        int sy = py + camY;
        if (sy < 56) want = 56 - py;
        else if (sy > 104) want = 104 - py;
    }
    if (want < 0) want = 0;
    int d = want - camY;
    if (d > 7) d = 7;
    if (d < -7) d = -7;
    camY += d;
}

// Ground (and the ceiling, upside down) use the 32x32 ground picture, scrolling with the level.
static void drawGround(int off, int groundS, int ceilS, int ceilOn) {
    int o = off & 31;
    for (int y = groundS < 0 ? 0 : groundS; y < SH; y++) {
        int row = y - groundS;
        u16 *dst = &target[y * SW];
        const u16 *src = &groundPx[(row > 31 ? 31 : row) * 32];
        for (int x = 0; x < SW; x++) dst[x] = src[(x + o) & 31];
    }
    if (ceilOn) {
        int bb = ceilS < 2 ? 2 : (ceilS > SH ? SH : ceilS);     // bottom edge of the ceiling band (at least a thin edge)
        for (int y = bb - 32 < 0 ? 0 : bb - 32; y < bb; y++) {
            u16 *dst = &target[y * SW];
            const u16 *src = &groundPx[((bb - 1 - y) & 31) * 32];   // light edge faces the play area
            for (int x = 0; x < SW; x++) dst[x] = src[(x + o) & 31];
        }
    }
}

static void drawGame(void) {
    updateCamera();
    drawBackground((g.scroll >> 10) % BG_W);              // slow parallax: 1/4 of the level speed

    int floorW = GROUND - g.fl * TILE, ceilOn, ceilW;
    bounds(&ceilOn, &ceilW);
    drawGround(g.scroll >> 8, floorW + camY, ceilW + camY, ceilOn);

    int s = g.scroll >> 8;
    for (int i = firstAtX(s - 8); i < NUM_OBJ; i++) {       // only what is on screen
        const Obj *o = &level[i];
        if (o->cx - 8 >= s + SW) break;
        int ty = o->type, w, h;
        objSize(o, &w, &h);
        int sx = o->cx - w / 2 - s;
        int sy = GROUND - o->cy - h / 2 + camY;
        if (sy >= SH || sy + h <= 0 || sx + w <= 0) continue;
        if (ty == O_BLOCK) blitSpr(&sprBlock[o->rot & 3], sx, sy);
        else if (ty == O_SLAB) blitSpr(&sprSlab[o->rot & 3], sx, sy);
        else if (ty == O_SPIKE) blitSpr(&sprSpike[o->rot & 3], sx, sy);
        else if (ty == O_SSPIKE) blitSpr(&sprSSpike[o->rot & 3], sx, sy);
        else if (ty <= O_PAD_P) blitSpr(&sprPad[ty - O_PAD_Y][o->rot & 3], sx, sy);
        else if (ty <= O_ORB_P) blitSpr(&sprOrb[ty - O_ORB_Y], sx, sy);
        else if (ty == O_COIN) { if (!coinGot[o->rot & 7]) blitSpr(&sprCoin, sx, sy); }
        else blitPx(portalPx[ty - O_P_SHIP], 16, 48, sx, sy);
    }

    int psz = g.sm ? SMALL_SZ : TILE;
    int zinv = g.sm ? 410 : 256;                            // mini = 0.62 size
    int pcx = PLAYER_X + TILE / 2;                          // the centre stays in the same place for both sizes
    int pcy = (g.py >> 8) + psz / 2 + camY;
    if (!g.dead) {
        if (mode == M_CUBE) {
            int deg = g.rot >> 4;
            if (!g.sm) rect(PLAYER_X - 10, pcy - 2, 8, 4, COL(20, 31, 8));       // little trail
            drawIconRot(pcx, pcy, selIcon, gdir == 1 ? deg : -deg, gdir == -1, zinv);
        } else if (mode == M_BALL) {
            drawBall(pcx, pcy, g.rot >> 4, zinv);
        } else if (mode == M_UFO) {
            if (ufoBuiltFor != selIcon) { buildUfoSprite(); ufoBuiltFor = selIcon; }
            drawSpriteRot(ufoTmp, UFO_W, UFO_CH, pcx, pcy, 0, gdir == -1, zinv);
        } else {
            int tilt = g.vy * 45 / GL_MAX;                  // nose points where the ship is going (+-45 deg)
            if (shipBuiltFor != selIcon) { buildShipSprite(); shipBuiltFor = selIcon; }
            drawSpriteRot(shipTmp, SHIP_W, SHIP_CH, pcx, pcy, tilt, gdir == -1, zinv);
        }
    } else if (g.deadTimer < 12) {
        int r = g.deadTimer * 2;                            // burst
        for (int i = 0; i < 8; i++) {
            int dx = (i & 1 ? r : -r) + (i & 2 ? r / 2 : 0);
            int dy = (i & 4 ? r : -r);
            rect(pcx - 2 + dx, pcy - 2 + dy, 4, 4, COL(31, 24, 0));
        }
    }
}

// ---------- main-menu button pictures (your images.png and icon_button.png) ----------
#define MB_SZ 88
#define MB_Y 36
#define MB_PLAY_X 28
#define MB_ICON_X 140
static const u16 playBtnPal[32] = { 0x0000, 0x87FF, 0x83DF, 0x83DF, 0xABF9, 0xA7D7, 0x9BD2, 0x8FBB, 0x9B92, 0x835F, 0x9773, 0xF3E9, 0xBBAD, 0x934E, 0xF7C5, 0xEB83, 0x8F4D, 0x8F2D, 0x930C, 0xAAC8, 0xDEC1, 0x8E6C, 0x91EC, 0xAE04, 0x9584, 0x9D08, 0x9123, 0x8C63, 0x8000, 0x8000, 0x8000, 0x8000 };
static const u8 playBtnRle[] = {
    118,0,28,25,59,0,1,27,1,28,27,30,1,27,57,0,1,19,1,28,1,22,1,10,1,21,4,18,1,21,1,18,18,21,1,22,1,30,1,27,
    56,0,1,12,1,28,1,21,1,4,10,5,14,8,1,6,1,21,1,30,1,27,56,0,1,12,1,28,1,22,1,5,1,8,2,5,17,8,1,10,
    2,8,1,10,1,8,1,21,1,30,1,27,56,0,1,12,1,30,1,22,6,5,18,8,1,10,1,8,1,21,1,31,1,27,57,0,1,28,1,22,
    6,5,18,8,1,10,1,8,1,21,1,30,38,0,1,27,17,25,1,27,1,25,1,28,1,22,6,5,18,8,1,10,1,8,1,21,1,30,1,27,
    19,25,17,0,1,25,19,28,2,31,1,22,5,5,19,8,1,10,1,8,1,21,1,31,8,28,9,30,2,28,1,31,1,27,16,0,1,25,1,28,
    15,11,1,15,1,11,1,23,1,29,1,31,1,22,5,5,19,8,1,10,1,8,1,21,1,30,1,29,1,24,1,15,1,20,2,15,13,20,1,27,
    1,28,16,0,1,25,1,28,17,11,1,20,1,29,1,31,1,22,5,5,21,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,
    1,25,1,28,17,11,1,20,2,31,1,22,5,5,21,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,
    1,20,1,29,1,31,1,22,5,5,21,8,1,21,1,30,1,29,1,23,1,14,16,15,2,27,16,0,1,25,1,28,17,11,1,20,1,29,1,31,
    1,22,6,5,20,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,2,31,1,22,5,5,19,8,
    1,10,1,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,2,31,1,22,7,5,17,8,1,10,
    1,8,1,21,1,30,1,29,1,23,1,14,16,15,2,27,16,0,1,25,1,28,17,11,1,20,2,31,1,22,2,5,1,10,1,26,1,27,1,26,
    1,21,1,5,18,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,2,31,1,22,1,4,1,10,
    1,28,1,22,1,21,1,22,1,28,1,26,1,10,1,5,16,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,29,16,0,1,25,1,28,
    17,11,1,20,2,31,1,22,1,4,1,24,1,25,1,4,2,1,1,5,1,27,1,28,1,18,1,5,15,8,1,21,1,30,1,29,1,23,1,14,
    16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,1,29,1,31,1,22,1,4,1,26,1,22,1,1,2,3,1,1,1,4,1,25,1,31,
    1,22,13,8,1,10,1,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,1,29,1,31,1,22,
    1,4,1,26,1,22,1,1,3,3,1,1,1,4,1,22,1,29,1,26,1,10,11,8,1,10,1,8,1,21,1,30,1,29,1,23,1,14,16,15,
    1,27,1,28,16,0,1,25,1,28,17,11,1,20,1,29,1,31,1,22,1,4,1,26,1,22,1,1,5,3,1,1,1,5,1,27,1,28,1,18,
    10,8,1,10,1,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,1,28,17,11,1,20,1,29,1,31,1,22,1,4,
    1,26,1,22,1,1,6,3,1,1,1,4,1,25,1,30,1,22,11,8,1,21,1,30,1,29,1,23,1,14,16,15,1,27,1,28,16,0,1,25,
    1,28,1,20,14,15,1,20,1,15,1,23,1,29,1,31,1,22,1,4,1,26,1,22,1,1,7,3,1,1,1,4,1,22,1,28,1,26,1,10,
    9,8,1,21,1,30,1,29,1,26,17,20,2,27,16,0,1,25,1,28,17,20,1,23,1,29,1,31,1,22,1,4,1,26,1,22,1,1,6,3,
    1,1,2,3,1,1,1,5,1,27,1,28,1,21,8,8,1,21,1,30,1,29,1,26,1,20,16,23,2,27,16,0,1,25,1,28,1,20,1,15,
    1,20,1,15,13,20,1,23,1,29,1,31,1,22,1,4,1,26,1,22,1,1,10,3,1,1,1,7,1,22,1,30,1,22,7,8,1,21,1,30,
    1,29,1,26,13,20,4,23,1,27,1,28,16,0,1,25,1,28,17,23,1,26,1,29,1,31,1,22,1,4,1,26,1,22,1,1,11,3,2,1,
    1,21,1,28,1,26,1,10,5,8,1,21,1,30,1,29,1,27,5,23,9,24,1,26,2,24,1,28,1,27,16,0,1,27,1,28,5,29,1,31,
    12,29,1,28,1,29,1,22,1,4,1,26,1,22,1,1,13,3,1,1,1,7,1,27,1,28,1,21,2,8,1,10,1,8,1,21,2,28,6,29,
    1,31,12,29,1,26,10,0,1,27,24,31,1,30,2,31,1,22,1,4,1,26,1,22,1,1,13,3,1,2,1,1,1,7,1,22,1,30,1,22,
    3,8,1,21,1,30,3,31,1,30,2,31,6,30,2,31,6,30,1,31,5,30,1,28,1,22,2,0,1,25,1,30,1,22,26,21,1,10,1,5,
    1,26,1,22,1,1,13,3,3,2,1,1,1,21,1,28,1,26,1,13,1,8,1,13,1,22,1,21,25,22,1,31,1,25,2,0,1,27,1,28,
    1,10,23,4,5,5,1,26,1,22,1,1,12,3,5,2,1,1,1,7,1,27,1,28,1,21,10,8,12,13,5,16,1,17,1,28,1,25,2,0,
    1,27,1,30,1,10,5,4,23,5,1,26,1,22,1,1,11,3,6,2,1,9,1,2,1,3,1,22,1,30,1,22,1,10,1,8,12,13,6,16,
    6,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,18,5,1,26,1,22,1,1,11,3,7,2,2,9,1,3,1,21,1,28,1,26,
    1,13,1,8,13,13,6,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,18,5,1,26,1,22,1,1,11,3,6,2,4,9,
    1,3,1,7,1,27,1,28,1,21,1,8,12,13,6,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,18,5,1,26,1,22,
    1,1,10,3,6,2,6,9,2,2,1,22,1,30,1,22,1,8,11,13,6,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,
    18,5,1,26,1,22,1,1,9,3,7,2,8,9,1,3,1,10,1,28,1,26,1,16,1,8,9,13,6,16,4,17,1,18,1,28,1,25,2,0,
    1,27,1,30,1,10,10,4,18,5,1,26,1,22,1,1,9,3,7,2,9,9,1,2,1,7,1,27,1,28,1,21,1,8,8,13,6,16,4,17,
    1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,18,5,1,26,1,22,1,1,8,3,7,2,12,9,1,3,1,22,1,30,1,24,8,13,
    6,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,10,4,18,5,1,26,1,22,1,1,8,3,6,2,14,9,1,1,1,10,1,28,
    1,26,1,18,6,13,6,16,4,17,1,18,1,28,1,25,2,0,1,26,1,30,1,10,10,4,18,5,1,26,1,22,1,1,8,3,6,2,15,9,
    1,2,1,7,2,27,1,21,3,13,8,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,9,4,19,5,1,26,1,22,1,1,6,3,
    7,2,18,9,1,10,1,28,1,26,1,18,3,13,7,16,4,17,1,18,1,28,1,25,2,0,1,27,1,30,1,10,13,4,1,5,1,4,13,5,
    1,26,1,22,1,1,6,3,7,2,17,9,1,22,1,25,1,28,1,24,1,21,5,13,7,16,1,17,1,16,1,18,1,28,1,25,2,0,1,26,
    1,30,1,13,1,5,18,6,8,8,1,6,1,26,1,22,1,1,6,3,7,2,16,9,1,22,1,25,1,28,1,27,1,24,1,22,11,18,2,21,
    1,18,1,21,1,28,1,25,2,0,1,25,1,30,1,18,18,6,9,13,1,6,1,26,1,22,1,1,5,3,7,2,16,9,1,22,1,27,1,28,
    1,27,2,24,16,21,1,28,1,25,2,0,1,25,1,30,1,13,18,6,2,8,7,13,1,6,1,26,1,22,1,1,4,3,7,2,15,9,2,22,
    1,27,1,28,1,26,2,24,1,21,1,18,15,21,1,28,1,25,2,0,1,25,1,30,1,13,19,6,1,8,7,13,1,6,1,26,1,22,1,1,
    4,3,7,2,14,9,1,22,1,25,2,28,1,26,1,24,2,21,1,18,16,21,1,28,1,25,2,0,1,25,1,30,1,13,19,6,1,8,7,13,
    1,6,1,26,1,22,1,1,3,3,8,2,13,9,1,22,1,27,1,28,1,27,2,24,1,21,2,18,17,21,1,28,1,25,2,0,1,25,1,30,
    1,13,19,6,1,8,7,13,1,6,1,26,1,22,1,1,3,3,7,2,12,9,1,10,1,22,1,27,1,28,1,26,2,24,1,21,2,18,18,21,
    1,28,1,25,2,0,1,25,1,30,1,13,19,6,1,8,7,13,1,6,1,26,1,22,1,1,2,3,7,2,12,9,1,22,1,25,2,28,2,24,
    1,21,4,18,18,21,1,28,1,25,2,0,1,25,1,30,1,13,19,6,1,8,7,13,1,6,1,26,1,22,1,1,2,3,7,2,11,9,1,22,
    1,27,1,28,1,27,1,24,1,22,1,21,6,18,17,21,1,28,1,25,2,0,1,25,1,30,1,13,19,6,1,8,7,13,1,6,1,26,1,22,
    1,1,1,3,7,2,11,9,1,22,1,27,1,28,1,26,1,24,1,22,1,21,7,18,17,21,1,28,1,25,2,0,1,27,1,30,1,13,19,6,
    1,8,7,13,1,6,1,26,1,22,1,1,1,3,7,2,9,9,1,22,1,25,2,28,1,24,1,22,1,21,9,18,17,21,1,31,1,25,2,0,
    1,27,1,30,1,18,21,6,1,8,5,13,1,6,1,26,1,22,1,1,8,2,8,9,1,22,1,27,1,28,1,27,1,24,1,22,1,21,13,18,
    14,21,1,28,1,25,2,0,1,27,1,28,1,22,25,21,1,22,1,18,1,6,1,26,1,22,1,1,7,2,8,9,1,22,1,27,1,28,1,26,
    2,22,1,18,1,21,24,24,1,26,1,24,1,26,1,31,1,25,2,0,1,27,1,28,1,24,13,22,13,24,1,21,1,6,1,26,1,22,1,1,
    6,2,7,9,2,22,2,28,1,24,1,22,1,21,1,18,1,17,1,21,27,26,1,31,1,25,2,0,1,27,1,28,1,24,1,21,24,22,1,24,
    1,21,1,6,1,26,1,22,1,1,5,2,7,9,1,22,1,25,1,28,1,27,2,22,1,21,3,18,1,21,11,24,16,26,1,31,1,25,2,0,
    1,25,1,30,1,27,26,26,1,21,1,6,1,26,1,22,1,1,5,2,6,9,1,22,1,27,1,28,1,26,1,22,1,21,1,18,1,17,2,18,
    1,17,1,21,27,27,1,31,1,25,3,0,1,27,1,30,4,28,20,30,1,29,1,31,1,22,1,6,1,26,1,22,1,1,5,2,2,9,1,2,
    1,9,2,22,2,28,1,24,1,22,1,21,1,18,1,17,3,18,1,17,1,21,1,31,3,29,8,30,3,31,7,30,5,28,1,27,1,25,4,0,
    3,12,1,23,1,12,1,25,1,28,3,29,7,31,1,29,5,31,2,29,1,28,1,30,1,22,1,6,1,26,1,22,1,1,4,2,4,9,1,22,
    1,25,1,28,1,27,2,22,1,21,2,17,4,18,1,17,1,21,1,31,1,28,19,29,1,25,1,0,2,19,2,12,11,0,1,25,1,28,1,23,
    13,20,2,23,1,20,1,23,1,29,1,30,1,22,1,6,1,26,1,22,1,1,3,2,1,9,1,2,2,9,1,22,1,27,1,28,1,26,1,22,
    1,21,1,18,1,16,6,18,1,17,1,21,1,30,1,29,1,26,17,23,2,27,16,0,1,25,1,28,17,14,1,20,1,29,1,30,1,22,1,6,
    1,26,1,22,1,1,2,2,1,9,1,2,1,9,1,10,1,22,2,28,1,24,1,22,1,21,1,18,1,17,7,18,1,17,1,21,1,30,1,29,
    1,23,1,15,16,20,1,27,1,28,16,0,1,25,1,28,1,15,14,14,1,15,1,14,1,20,1,29,1,30,1,22,1,6,1,26,1,22,1,1,
    3,2,1,9,1,22,1,25,1,29,1,27,2,22,1,21,1,16,1,17,1,18,1,17,1,18,1,17,4,18,1,17,1,21,1,30,1,29,1,24,
    17,20,2,27,16,0,1,25,1,28,1,15,16,14,1,20,1,29,1,30,1,22,1,6,1,26,1,25,1,9,1,2,2,9,1,22,1,27,1,28,
    1,26,1,22,1,21,1,18,1,16,4,17,1,18,1,17,4,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,2,27,16,0,1,25,1,28,
    17,14,1,20,1,29,1,30,1,22,1,6,1,24,1,28,4,22,2,28,1,24,1,22,1,21,2,16,5,17,1,18,1,17,4,18,1,17,1,21,
    1,30,1,29,1,24,1,15,16,20,2,27,16,0,1,25,1,28,17,14,1,20,1,29,1,30,1,22,1,6,1,18,1,28,3,27,1,28,1,27,
    2,22,1,21,1,13,1,16,1,17,1,16,4,17,1,18,1,17,4,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,2,27,16,0,1,25,
    1,28,17,14,1,20,1,29,1,30,1,22,1,6,1,13,1,18,1,24,2,27,1,24,1,22,1,21,1,18,1,13,4,16,4,17,1,18,1,17,
    4,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,2,27,16,0,1,25,1,28,17,14,1,20,1,29,1,30,1,22,1,6,4,13,1,18,
    1,21,1,18,2,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,1,27,1,28,16,0,1,25,1,28,17,14,1,20,
    1,29,1,30,1,22,1,6,9,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,1,27,1,28,16,0,1,25,1,28,
    17,14,1,20,1,29,1,30,1,22,1,6,9,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,2,27,16,0,1,25,
    1,28,17,14,1,20,1,29,1,30,1,22,1,6,9,13,5,16,4,17,1,18,1,17,4,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,
    2,27,16,0,1,25,1,28,17,14,1,20,1,29,1,30,1,22,1,6,9,13,5,16,4,17,1,18,1,17,4,18,1,17,1,21,1,30,1,29,
    1,24,1,15,16,20,2,27,16,0,1,25,1,28,1,15,14,14,1,15,1,14,1,20,1,29,1,30,1,22,1,6,9,13,5,16,4,17,1,18,
    1,17,4,18,1,17,1,21,1,30,1,29,1,24,1,15,16,20,1,27,1,28,16,0,1,25,1,28,17,14,1,20,1,29,1,30,1,22,1,6,
    9,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,23,1,15,16,20,1,27,1,28,16,0,1,25,1,28,1,20,1,15,15,20,1,23,
    1,29,1,30,1,22,1,6,9,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,26,9,20,8,23,2,27,16,0,1,25,1,31,17,23,
    1,26,1,29,1,31,1,22,1,6,9,13,5,16,5,17,5,18,1,17,1,21,1,30,1,29,1,27,3,23,9,24,4,26,1,24,2,28,16,0,
    1,25,1,30,17,23,1,24,1,29,1,31,1,22,1,6,9,13,5,16,4,17,1,18,1,17,4,18,1,17,1,21,1,31,1,29,1,27,17,23,
    2,28,16,0,1,25,1,31,17,23,1,26,1,29,1,31,1,22,1,6,9,13,5,16,4,17,1,18,1,17,4,18,1,17,1,21,1,31,1,29,
    1,27,1,23,1,24,1,23,13,24,1,26,2,28,16,0,1,25,1,29,1,30,17,31,1,29,1,30,1,22,1,6,9,13,4,16,5,17,6,18,
    1,17,1,21,1,31,1,28,17,31,1,30,1,31,1,27,17,0,20,25,1,30,1,22,1,6,7,13,5,16,5,17,7,18,1,17,1,21,1,30,
    1,27,19,25,37,0,1,12,1,28,1,22,1,6,12,13,6,16,5,17,1,18,1,17,1,21,1,30,57,0,1,19,1,28,1,26,17,21,8,22,
    1,21,1,24,1,30,1,27,56,0,1,19,1,28,1,27,22,24,3,26,1,24,1,26,1,29,1,27,56,0,1,12,1,28,1,26,6,22,20,24,
    1,26,1,29,1,27,56,0,1,19,1,28,1,27,26,26,1,27,1,29,1,27,57,0,1,27,28,28,1,27,59,0,28,25,1,19,117,0
};
static const u16 iconBtnPal[32] = { 0x0000, 0x8BDF, 0x97DC, 0xA7D7, 0x879F, 0x835F, 0x9F9A, 0x833F, 0x831F, 0x8F1D, 0x8ABC, 0x8679, 0xA7D2, 0x9B72, 0xFBE8, 0xF384, 0x972F, 0x932E, 0x96EE, 0xC6C5, 0x9668, 0x91EC, 0x954A, 0xB1A3, 0x9923, 0x90C4, 0x8883, 0x8442, 0x8000, 0x8000, 0x8000, 0x8000 };
static const u8 iconBtnRle[] = {
    117,0,1,25,1,31,2,30,24,31,1,30,1,26,58,0,1,27,1,25,1,22,25,25,2,26,58,0,1,27,1,18,18,3,4,12,1,13,1,12,
    1,13,1,3,1,21,1,28,58,0,1,27,1,18,8,3,1,12,15,13,1,16,1,3,1,21,1,28,58,0,1,27,1,18,7,3,3,12,15,13,
    1,12,1,21,1,28,58,0,1,27,1,18,8,3,2,12,15,13,1,12,1,21,1,28,57,0,1,22,1,27,1,18,8,3,3,12,14,13,1,12,
    1,21,1,30,1,22,36,0,1,22,1,28,4,31,2,29,6,31,5,29,2,26,1,28,1,13,10,3,1,12,14,13,1,12,1,21,1,31,1,25,
    1,27,2,31,15,29,1,26,1,22,16,0,1,28,1,25,17,23,1,25,1,31,1,27,1,18,10,3,1,12,14,13,1,12,1,21,2,31,1,25,
    15,23,1,24,1,23,1,27,1,22,16,0,1,31,1,23,17,14,1,23,1,31,1,27,1,18,7,3,3,12,15,13,1,12,1,21,1,31,1,29,
    1,23,1,14,16,15,1,24,1,25,16,0,1,31,1,23,17,14,1,23,1,31,1,27,1,18,7,3,3,12,15,13,1,12,1,21,2,31,1,23,
    17,15,1,24,1,25,16,0,1,31,1,23,17,14,1,23,1,31,1,27,1,18,7,3,3,12,15,13,1,12,1,21,2,31,1,23,17,15,1,24,
    1,25,16,0,1,31,1,23,17,14,1,23,1,31,1,27,1,18,7,3,3,12,15,13,1,12,1,21,2,31,1,23,17,15,1,24,1,25,16,0,
    1,31,1,23,17,14,1,23,1,31,1,27,1,18,7,3,2,12,17,13,1,21,2,31,1,23,17,15,1,24,1,25,14,0,1,19,1,0,1,31,
    1,23,17,14,1,23,1,31,1,27,1,18,5,3,2,12,1,3,1,12,17,13,1,21,2,29,1,23,17,15,1,24,1,25,14,0,1,19,1,0,
    1,31,1,23,17,14,1,23,1,29,1,28,1,18,1,3,10,12,14,13,1,12,1,21,1,29,1,28,1,23,17,15,1,24,1,25,16,0,1,31,
    1,23,17,14,1,23,1,29,1,27,1,13,8,3,9,12,9,13,1,21,2,28,1,23,1,14,16,15,1,24,1,25,16,0,1,31,1,23,9,14,
    8,23,1,26,1,29,1,28,6,22,1,24,17,25,2,26,1,25,1,26,2,29,1,27,1,25,1,26,2,25,1,24,1,26,1,23,10,15,1,24,
    1,25,16,0,1,31,1,23,8,14,1,25,1,31,1,29,4,31,1,29,1,31,3,29,2,31,1,30,18,31,2,30,5,28,1,27,3,28,5,29,
    1,27,1,23,1,19,8,15,1,24,1,25,16,0,1,31,1,23,7,14,1,19,1,30,1,26,3,13,10,6,15,3,18,6,1,22,1,31,1,24,
    1,23,1,19,7,15,1,24,1,25,16,0,1,31,1,23,7,14,1,19,1,30,1,22,1,6,31,2,2,1,5,4,6,5,1,2,1,22,1,30,
    1,24,1,23,1,19,7,15,1,24,1,25,16,0,1,31,1,23,7,14,1,19,1,31,1,25,1,6,2,1,20,4,10,5,5,7,7,8,1,7,
    1,22,1,30,1,24,1,23,1,19,7,15,1,24,1,25,16,0,1,31,1,23,7,14,1,19,1,31,1,25,1,6,12,1,15,4,4,5,1,7,
    2,5,7,7,3,8,1,9,1,22,1,30,1,24,1,23,1,19,7,15,1,24,1,25,16,0,1,31,1,24,2,19,3,15,1,19,1,15,1,19,
    1,30,1,25,1,6,13,1,8,4,1,5,2,4,5,5,7,7,8,8,1,7,1,22,1,30,1,25,1,24,8,23,1,26,1,25,16,0,1,29,
    1,24,1,19,2,15,4,19,1,23,1,31,1,25,1,6,12,1,8,4,9,5,5,7,11,8,1,22,1,30,1,25,1,24,8,23,1,26,1,25,
    16,0,1,31,1,24,7,19,1,23,1,31,1,25,1,6,10,1,11,4,6,5,8,7,10,8,1,22,1,30,1,25,1,24,8,23,1,26,1,25,
    16,0,2,27,1,25,6,24,1,26,1,31,1,25,1,6,10,1,11,4,6,5,5,7,13,8,1,22,1,30,2,27,3,26,2,25,3,26,1,28,
    1,22,11,0,5,22,1,27,1,31,8,29,1,31,1,25,1,6,6,1,14,4,7,5,5,7,13,8,1,21,1,31,1,28,3,29,1,31,5,29,
    1,31,1,26,5,22,4,0,1,22,1,31,6,28,9,27,1,31,1,25,1,6,5,1,1,4,1,1,9,4,1,5,3,4,6,5,2,7,15,8,
    1,10,1,8,1,21,1,31,3,28,7,27,3,28,1,30,3,28,1,27,1,22,2,0,1,27,1,25,14,3,1,13,1,31,1,25,1,6,5,1,
    1,4,10,11,1,9,1,4,4,5,5,7,1,8,10,21,1,10,1,8,1,10,4,8,1,21,1,31,1,25,2,21,12,18,1,17,1,18,1,27,
    1,22,2,0,1,27,1,22,14,3,1,12,1,31,1,25,1,6,6,1,1,22,7,28,1,29,1,27,1,10,1,4,4,5,5,7,1,9,1,25,
    1,29,3,28,3,29,1,28,1,27,1,10,1,7,2,8,1,10,1,8,1,9,1,21,1,31,1,25,1,21,1,20,1,17,1,16,11,17,1,18,
    1,27,1,22,2,0,1,27,1,22,14,3,1,13,1,31,1,25,1,6,5,1,1,2,1,22,1,30,2,25,4,26,2,27,1,10,1,4,4,5,
    5,7,1,9,1,25,1,28,4,25,1,26,1,25,2,27,1,10,3,8,2,10,1,9,1,21,1,31,1,25,1,21,1,20,1,17,1,16,1,17,
    2,16,9,17,1,27,1,22,2,0,1,27,1,22,14,3,1,12,1,31,1,25,1,6,6,1,1,25,1,27,2,21,2,18,1,21,1,18,1,25,
    1,27,1,10,1,4,4,5,5,7,1,9,1,25,1,27,4,21,1,20,1,18,1,25,1,28,1,10,2,8,3,10,1,9,1,21,1,31,1,25,
    1,21,1,20,1,17,1,16,12,17,1,27,1,22,2,0,1,27,1,22,14,3,1,12,1,31,1,25,1,6,4,1,1,4,1,2,1,25,1,27,
    2,21,1,13,1,3,1,12,1,3,1,22,1,27,1,10,1,4,3,5,6,7,1,9,1,25,1,27,2,21,1,16,1,12,1,13,1,12,1,22,
    1,29,1,10,1,8,1,10,1,9,2,10,1,9,1,21,1,30,1,25,1,21,1,20,1,17,5,16,7,17,1,18,1,27,1,22,2,0,1,27,
    1,25,14,3,1,12,1,31,1,25,1,6,1,1,4,4,1,1,1,25,1,27,2,21,1,13,3,3,1,21,1,27,1,6,1,4,2,5,7,7,
    1,9,1,25,1,28,2,21,1,16,2,13,1,12,1,22,1,29,1,10,1,8,4,10,1,9,1,22,1,31,1,25,1,21,1,20,1,17,1,16,
    12,17,1,27,1,22,2,0,1,27,1,25,14,3,1,12,1,31,1,25,1,6,1,1,4,4,1,1,1,25,1,27,2,21,1,13,3,3,1,21,
    1,27,1,6,1,4,2,5,7,7,1,9,1,25,1,27,2,21,1,16,2,13,1,12,1,22,1,29,1,10,1,8,4,10,1,9,1,22,1,31,
    1,25,1,21,1,20,1,17,3,16,10,17,1,27,1,22,2,0,1,27,1,25,14,3,1,12,1,31,1,25,1,6,1,1,4,4,1,1,1,25,
    1,28,2,21,1,13,3,3,1,21,1,28,1,10,1,4,7,7,2,8,1,9,1,25,1,27,1,21,1,20,1,16,2,13,1,12,1,22,1,29,
    1,10,1,8,4,10,1,9,1,22,1,31,1,25,1,21,1,20,1,17,3,16,10,17,1,27,1,22,2,0,1,27,1,25,14,3,1,12,1,31,
    1,25,1,6,1,1,4,4,1,1,1,25,1,28,2,21,1,13,3,3,1,21,1,27,1,10,1,4,4,7,5,8,1,7,1,25,1,27,2,21,
    1,18,3,13,1,22,1,28,1,10,1,8,4,10,1,9,1,22,1,31,1,25,1,21,1,20,1,17,3,16,10,17,1,27,1,22,2,0,1,27,
    1,25,14,3,1,12,1,31,1,25,1,6,1,1,4,4,1,1,1,25,1,31,1,26,1,27,1,26,3,25,1,27,1,28,1,10,1,4,4,7,
    5,8,1,9,1,25,1,30,2,27,4,26,1,27,1,28,1,11,1,8,4,10,1,9,1,22,1,31,1,25,1,21,1,20,1,17,1,16,12,17,
    1,27,1,22,2,0,1,27,1,25,14,3,1,12,1,31,1,25,1,6,5,4,1,2,1,22,5,26,1,27,3,26,1,10,1,5,4,7,5,8,
    1,9,1,21,8,25,1,22,1,10,1,9,2,10,2,11,1,10,1,22,1,30,1,25,1,21,1,20,1,17,1,16,12,17,1,27,1,22,2,0,
    1,27,1,25,14,3,1,12,1,31,1,25,1,6,6,4,1,6,9,3,1,6,4,7,6,8,1,7,2,6,2,2,5,1,1,2,1,4,3,10,
    2,11,1,10,1,22,1,30,1,25,1,21,1,20,1,17,1,16,11,17,1,18,1,27,1,22,2,0,1,26,1,25,14,3,1,12,1,31,1,26,
    1,6,6,4,1,1,9,4,1,5,3,7,8,8,1,9,1,8,1,7,8,8,2,10,3,11,1,10,1,21,1,31,1,25,1,21,1,20,1,17,
    1,16,11,17,1,18,1,27,1,22,2,0,1,26,1,25,1,12,1,3,12,12,1,13,1,31,1,26,1,6,7,4,5,5,3,7,1,8,3,7,
    15,8,8,10,2,11,1,10,1,21,1,31,1,25,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,16,1,31,1,26,1,6,
    6,4,1,5,1,4,6,5,5,7,11,8,1,10,1,8,7,10,2,11,1,10,2,11,1,10,1,21,1,31,1,26,1,22,1,24,14,20,1,28,
    1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,5,4,7,5,5,7,13,8,9,10,1,11,1,10,3,11,1,10,1,21,1,31,
    1,26,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,4,4,8,5,5,7,11,8,9,10,2,11,
    1,10,4,11,1,10,1,21,1,31,1,26,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,3,4,
    9,5,5,7,10,8,3,9,10,10,4,11,1,10,1,21,1,31,1,26,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,13,
    1,31,1,26,1,6,2,4,1,5,1,4,1,9,20,11,14,21,5,11,1,10,1,21,1,30,1,26,1,22,1,24,14,20,1,28,1,22,2,0,
    1,26,1,25,14,12,1,13,1,31,1,26,1,6,1,4,2,5,1,4,1,11,1,26,1,27,2,26,19,27,4,28,6,27,1,28,1,22,1,10,
    3,11,1,10,1,21,1,30,1,26,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,1,4,2,5,
    1,4,1,10,1,27,3,30,1,31,2,30,5,31,20,30,1,28,1,30,1,22,1,9,4,11,1,21,1,31,1,26,1,22,1,24,14,20,1,28,
    1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,1,4,2,5,1,4,1,10,2,27,8,22,19,24,2,25,1,24,1,25,1,31,
    1,22,1,9,4,11,1,21,1,31,1,26,1,22,1,24,14,20,1,28,1,22,2,0,1,26,1,25,14,12,1,13,1,31,1,26,1,6,1,4,
    2,5,1,4,1,10,1,28,1,27,3,20,13,18,14,20,1,22,1,31,1,22,1,9,4,11,1,21,1,30,1,26,1,22,1,24,14,20,1,28,
    1,22,2,0,1,26,1,25,4,12,1,13,2,12,7,13,1,18,1,31,1,26,1,6,1,4,3,5,1,10,1,28,1,27,2,21,1,18,1,12,
    6,13,10,16,10,18,1,22,1,31,1,22,1,9,4,11,1,21,1,30,1,26,1,22,1,24,13,20,1,21,1,27,1,22,2,0,2,26,14,20,
    1,22,1,31,1,26,1,6,4,5,1,10,2,27,2,25,1,20,1,13,25,18,1,20,1,25,1,31,1,21,1,9,4,11,1,21,1,30,1,27,
    1,25,1,26,13,24,1,25,1,28,1,22,2,0,1,26,1,27,6,21,2,22,1,21,1,22,1,21,4,22,1,31,1,26,1,6,1,5,2,7,
    1,4,1,10,1,28,2,30,1,28,27,27,2,28,1,30,1,22,1,9,4,11,1,21,1,30,1,27,2,26,14,25,1,28,1,22,2,0,1,27,
    1,26,14,21,1,22,1,31,1,26,1,6,1,5,1,7,2,5,1,11,1,26,31,27,1,26,1,27,1,21,1,9,4,11,1,21,1,30,1,27,
    2,25,1,24,6,25,1,24,1,25,2,24,3,25,1,28,1,22,2,0,1,25,1,31,5,26,10,25,1,31,1,26,1,6,1,5,1,7,1,5,
    1,7,1,9,32,6,1,2,1,6,1,2,1,9,4,11,1,21,1,30,1,28,2,27,9,26,5,27,1,31,1,22,2,0,1,21,1,25,5,26,
    1,28,9,30,1,31,1,26,1,6,1,5,1,7,1,5,2,7,1,4,6,5,1,4,9,5,8,7,5,9,5,10,5,11,1,21,1,30,2,28,
    9,30,1,28,1,25,4,26,1,25,10,0,1,27,9,28,1,31,1,26,1,6,1,5,3,7,14,8,8,10,19,11,1,21,1,30,2,28,1,30,
    7,28,1,31,1,25,16,0,1,29,1,24,8,19,1,28,1,26,1,6,1,5,4,7,13,8,11,10,16,11,1,21,1,30,1,27,2,24,7,23,
    1,26,1,25,16,0,1,31,1,23,7,14,1,15,1,28,1,26,1,6,1,5,3,7,13,8,8,10,20,11,1,21,1,30,1,26,2,23,3,19,
    2,15,2,19,1,24,1,25,16,0,1,29,1,23,7,14,1,15,1,28,1,27,1,6,3,7,12,8,10,10,20,11,1,21,1,30,1,26,2,23,
    7,19,1,26,1,25,16,0,1,31,1,23,7,14,1,15,1,28,1,27,1,6,1,7,1,8,1,7,11,8,8,10,23,11,1,21,1,30,1,26,
    2,23,7,19,1,24,1,25,16,0,1,29,1,23,7,14,1,15,1,28,1,27,1,6,6,7,11,8,11,10,17,11,1,21,1,30,1,26,2,23,
    7,19,2,25,16,0,1,31,1,23,7,14,1,15,1,28,1,27,1,6,1,9,6,10,29,11,6,21,1,11,2,21,1,22,1,29,1,27,2,23,
    7,19,2,25,16,0,1,31,1,23,7,14,1,15,1,28,1,27,23,25,23,26,1,27,1,30,1,25,2,23,7,19,2,25,16,0,1,31,1,23,
    8,14,1,23,1,31,2,29,3,31,1,29,1,31,29,30,1,31,6,30,1,28,1,29,1,31,1,30,1,27,3,23,7,19,2,25,16,0,1,31,
    1,23,9,14,1,19,2,24,4,25,1,26,1,27,1,28,1,29,27,26,1,27,2,29,1,26,1,25,1,24,3,25,1,24,4,23,7,19,2,25,
    16,0,1,31,1,23,11,14,1,15,5,19,1,24,1,31,1,27,1,22,26,20,1,24,1,31,1,28,1,24,1,23,1,19,6,23,9,19,2,25,
    16,0,1,29,1,23,8,14,2,15,1,14,6,15,1,24,1,29,1,28,1,20,1,16,1,18,10,16,10,18,2,17,1,18,1,17,1,22,1,31,
    1,28,1,23,9,15,8,19,2,25,16,0,1,31,1,23,11,14,2,15,1,14,3,15,1,23,1,31,1,28,1,20,2,13,12,16,5,18,1,17,
    3,18,1,17,1,18,1,16,1,22,1,31,1,29,1,23,2,15,15,19,2,25,16,0,1,31,1,23,11,14,6,15,1,23,1,31,1,28,1,20,
    1,13,12,16,4,18,7,17,1,18,1,16,1,21,2,30,1,23,7,15,10,19,2,25,16,0,1,31,1,23,13,14,1,15,3,14,1,23,1,31,
    1,28,1,20,1,13,14,16,6,17,1,18,2,17,1,18,1,17,1,21,2,31,1,23,12,15,5,19,2,25,16,0,1,31,1,24,2,15,15,19,
    1,24,1,30,1,28,1,18,1,13,13,16,3,17,5,18,2,17,1,18,1,17,1,22,2,31,1,24,5,19,12,23,1,26,1,25,16,0,1,31,
    1,24,17,23,1,26,1,29,1,28,1,18,14,16,8,17,1,18,2,17,1,16,1,21,1,31,1,28,1,25,15,23,1,24,1,23,1,27,1,25,
    16,0,1,29,1,25,17,23,1,25,1,29,1,28,1,18,2,16,1,13,11,16,8,17,1,18,2,17,1,16,1,22,1,30,1,28,1,26,17,23,
    1,27,1,25,16,0,1,31,1,25,17,23,1,26,2,28,1,20,1,13,13,16,3,17,4,18,1,17,1,18,2,17,1,16,1,22,1,31,1,28,
    1,26,17,24,1,27,1,22,16,0,1,25,1,31,2,28,11,29,1,28,3,31,3,28,1,20,14,16,3,17,6,18,3,17,1,22,1,29,1,28,
    3,30,8,31,1,30,1,31,5,30,1,29,1,22,16,0,1,19,20,22,1,28,1,18,1,13,13,16,3,17,4,18,1,17,1,18,3,17,1,22,
    1,30,20,22,38,0,1,27,1,20,1,13,12,16,11,18,1,17,1,16,1,22,1,28,58,0,1,27,1,22,26,20,1,24,1,28,58,0,1,27,
    1,24,11,22,1,24,1,22,9,24,1,25,2,24,1,22,1,26,1,28,58,0,1,27,1,24,4,21,20,22,1,24,1,22,1,26,1,28,58,0,
    1,28,27,25,1,26,1,27,58,0,1,25,2,28,3,31,2,29,19,28,1,27,1,31,1,26,67,0,2,19,1,0,12,19,3,0,1,21,84,0,
    1,19,1,14,1,19,1,14,31,0
};
static u16 playBtnPx[MB_SZ * MB_SZ], iconBtnPx[MB_SZ * MB_SZ];     // 0 = transparent

static void decodeRle(const u8 *rle, unsigned len, const u16 *pal, u16 *out, int n) {
    int k = 0;
    for (unsigned i = 0; i + 1 < len; i += 2)
        for (int c = 0; c < rle[i] && k < n; c++) out[k++] = pal[rle[i + 1]];
}

static void loadMenuImages(void) {
    decodeRle(playBtnRle, sizeof(playBtnRle), playBtnPal, playBtnPx, MB_SZ * MB_SZ);
    decodeRle(iconBtnRle, sizeof(iconBtnRle), iconBtnPal, iconBtnPx, MB_SZ * MB_SZ);
}

static void blitImg(const u16 *px, int w, int h, int x, int y) {
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= SH) continue;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            u16 p = px[j * w + i];
            if (xx >= 0 && xx < SW && p) target[yy * SW + xx] = p;
        }
    }
}

// ---------- bottom-screen background (your groundbackround.png, tinted with the background colour) ----------
static const u8 bottomRle[] = {
    103,30,40,29,15,28,22,27,2,25,37,24,21,23,16,22,102,30,41,29,15,28,22,27,1,26,1,25,37,24,19,23,18,22,5,30,4,29,92,30,41,29,17,28,21,27,1,26,
    4,25,34,24,18,23,19,22,4,30,9,29,87,30,42,29,18,28,20,27,1,26,6,25,32,24,17,23,20,22,3,30,15,29,81,30,43,29,18,28,20,27,1,26,9,25,29,24,
    15,23,22,22,2,30,20,29,77,30,42,29,20,28,19,27,1,26,12,25,26,24,14,23,23,22,2,30,25,29,71,30,43,29,21,28,18,27,1,26,14,25,24,24,12,23,25,22,
    1,30,31,29,65,30,43,29,23,28,17,27,1,26,17,25,21,24,11,23,26,22,36,29,60,30,44,29,22,28,19,27,19,25,19,24,10,23,27,22,41,29,54,30,44,29,21,28,
    21,27,1,26,21,25,16,24,8,23,29,22,46,29,48,30,45,29,18,28,24,27,1,26,24,25,13,24,7,23,30,22,47,29,4,28,9,29,34,30,45,29,16,28,26,27,1,26,
    27,25,10,24,5,23,32,22,47,29,19,28,9,29,18,30,45,29,14,28,29,27,1,26,29,25,8,24,4,23,33,22,48,29,33,28,57,29,12,28,31,27,1,26,32,25,5,24,
    3,23,21,22,13,23,48,29,44,28,2,27,5,28,38,29,10,28,34,27,1,26,35,25,2,24,1,23,8,22,11,23,15,24,2,23,49,29,43,28,9,27,4,28,32,29,8,28,
    36,27,1,26,36,25,1,24,6,23,28,24,3,23,49,29,43,28,16,27,5,28,24,29,6,28,38,27,1,26,37,25,33,24,4,23,50,29,43,28,23,27,5,28,15,29,4,28,
    41,27,1,26,37,25,32,24,5,23,50,29,43,28,30,27,4,28,9,29,2,28,44,27,38,25,30,24,6,23,50,29,43,28,37,27,6,28,46,27,1,26,37,25,29,24,7,23,
    51,29,42,28,40,27,3,26,46,27,1,26,38,25,27,24,8,23,51,29,42,28,38,27,6,26,45,27,1,26,38,25,25,24,10,23,52,29,41,28,36,27,1,26,1,25,6,26,
    45,27,1,26,39,25,23,24,11,23,52,29,41,28,34,27,11,26,44,27,1,26,40,25,21,24,12,23,53,29,41,28,31,27,13,26,44,27,1,26,40,25,20,24,13,23,53,29,
    41,28,28,27,17,26,43,27,1,26,41,25,18,24,14,23,54,29,40,28,26,27,19,26,43,27,1,26,41,25,17,24,15,23,54,29,40,28,24,27,22,26,42,27,1,26,42,25,
    15,24,16,23,52,29,1,28,1,27,2,26,1,27,37,28,22,27,25,26,41,27,1,26,42,25,14,24,17,23,47,29,1,28,2,27,4,26,1,24,2,23,1,24,1,25,1,26,
    1,27,33,28,19,27,28,26,41,27,1,26,43,25,11,24,18,23,1,24,42,29,1,28,2,27,8,26,1,25,7,23,2,24,1,26,1,27,29,28,17,27,31,26,41,27,44,25,
    9,24,16,23,2,24,2,25,36,29,2,28,2,27,13,26,1,24,11,23,2,24,1,25,1,26,1,27,24,28,15,27,33,26,41,27,1,26,43,25,8,24,13,23,2,24,6,25,
    31,29,2,28,2,27,17,26,1,25,17,23,1,24,1,25,1,26,1,27,20,28,13,27,36,26,40,27,1,26,44,25,6,24,10,23,2,24,10,25,26,29,2,28,2,27,22,26,
    1,24,21,23,1,24,1,25,1,26,1,27,17,28,10,27,39,26,39,27,1,26,44,25,5,24,7,23,2,24,14,25,22,29,1,28,2,27,27,26,1,24,25,23,1,24,1,25,
    1,26,1,27,13,28,7,27,42,26,39,27,1,26,45,25,3,24,5,23,2,24,17,25,16,29,2,28,2,27,31,26,1,25,30,23,2,24,1,25,1,26,1,27,8,28,5,27,
    45,26,36,27,2,26,47,25,1,24,2,23,2,24,21,25,11,29,1,28,1,27,1,26,2,25,35,26,1,24,35,23,1,24,1,25,1,26,1,27,4,28,3,27,47,26,33,27,
    2,26,49,25,2,24,25,25,7,29,1,28,1,27,1,26,1,25,3,24,3,25,33,26,1,25,40,23,1,24,1,25,1,26,2,27,50,26,29,27,2,26,47,25,6,24,1,23,
    1,24,24,25,3,29,1,28,1,27,1,26,8,24,5,25,31,26,1,24,43,23,2,24,50,26,27,27,1,26,45,25,11,24,2,23,1,24,23,25,1,26,1,25,11,24,7,25,
    29,26,1,25,44,23,3,24,1,25,49,26,22,27,2,26,43,25,15,24,5,23,1,24,21,25,13,24,9,25,27,26,1,24,43,23,5,24,50,26,18,27,2,26,42,25,19,24,
    6,23,1,24,20,25,12,24,11,25,26,26,1,24,43,23,6,24,1,25,48,26,16,27,1,26,43,25,21,24,7,23,1,24,19,25,12,24,13,25,23,26,1,25,44,23,7,24,
    1,25,48,26,12,27,1,26,44,25,22,24,9,23,1,24,18,25,11,24,15,25,22,26,1,24,43,23,9,24,1,25,47,26,8,27,2,26,44,25,25,24,11,23,1,24,16,25,
    11,24,17,25,19,26,1,25,44,23,10,24,1,25,47,26,4,27,2,26,45,25,27,24,12,23,1,24,15,25,10,24,19,25,18,26,1,24,43,23,12,24,1,25,47,26,1,27,
    1,26,46,25,28,24,14,23,1,24,14,25,10,24,21,25,15,26,1,25,44,23,13,24,1,25,44,26,1,25,1,24,46,25,30,24,15,23,1,24,13,25,9,24,23,25,14,26,
    1,24,44,23,14,24,1,25,40,26,1,25,1,24,2,23,3,24,41,25,33,24,17,23,1,24,11,25,9,24,25,25,12,26,1,24,43,23,16,24,1,25,36,26,1,25,1,24,
    4,23,6,24,37,25,34,24,19,23,1,24,10,25,8,24,27,25,10,26,1,25,44,23,17,24,1,25,33,26,1,25,1,24,5,23,9,24,33,25,36,24,20,23,1,24,9,25,
    8,24,29,25,8,26,1,24,43,23,19,24,1,25,29,26,1,25,1,24,8,23,11,24,29,25,38,24,21,23,1,24,8,25,8,24,30,25,6,26,1,25,44,23,20,24,1,25,
    25,26,1,25,1,24,10,23,14,24,25,25,39,24,24,23,1,24,3,25,2,24,1,23,7,24,33,25,4,26,1,24,43,23,22,24,1,25,22,26,1,25,1,24,11,23,17,24,
    20,25,42,24,27,23,4,22,7,24,34,25,2,26,1,25,44,23,23,24,1,25,18,26,1,25,1,24,13,23,20,24,16,25,44,24,23,23,8,22,6,24,37,25,45,23,24,24,
    1,25,14,26,1,25,2,24,14,23,23,24,12,25,45,24,22,23,10,22,5,24,34,25,1,24,1,22,1,21,1,20,1,21,1,22,42,23,26,24,1,25,11,26,1,25,1,24,
    17,23,25,24,8,25,47,24,20,23,12,22,5,24,30,25,1,24,1,23,1,22,6,20,2,21,1,22,40,23,27,24,1,25,7,26,1,25,1,24,19,23,28,24,4,25,49,24,
    18,23,14,22,5,24,27,25,1,24,1,22,1,21,10,20,3,21,1,22,37,23,29,24,1,25,4,26,1,25,1,24,20,23,81,24,17,23,16,22,4,24,24,25,1,24,1,23,
    1,22,1,21,13,20,5,21,1,22,35,23,31,24,1,25,1,24,22,23,28,24,4,23,50,24,15,23,18,22,4,24,21,25,1,23,1,22,19,20,6,21,1,22,32,23,29,24,
    1,23,1,22,1,20,1,22,23,23,25,24,7,23,50,24,12,23,21,22,3,24,18,25,1,24,1,23,1,21,22,20,8,21,1,22,30,23,27,24,1,22,1,21,3,20,1,21,
    1,22,21,23,23,24,11,23,48,24,11,23,23,22,3,24,15,25,1,23,1,22,1,21,26,20,9,21,1,22,28,23,24,24,1,23,1,22,6,20,2,21,20,23,22,24,13,23,
    48,24,9,23,25,22,2,24,12,25,1,24,1,22,1,21,31,20,10,21,1,22,25,23,22,24,1,23,1,22,1,21,7,20,4,21,1,22,17,23,20,24,16,23,48,24,7,23,
    27,22,2,24,8,25,1,24,1,22,1,21,35,20,12,21,1,22,23,23,20,24,1,22,1,21,10,20,5,21,16,23,18,24,20,23,46,24,6,23,29,22,1,24,6,25,1,23,
    1,22,1,21,39,20,13,21,1,22,20,23,18,24,1,23,1,22,13,20,6,21,15,23,15,24,23,23,46,24,3,23,32,22,1,24,2,25,1,23,1,22,1,21,44,20,14,21,
    1,22,18,23,15,24,1,23,1,22,1,21,15,20,6,21,1,22,13,23,14,24,25,23,46,24,2,23,34,22,1,21,48,20,16,21,1,22,15,23,14,24,1,22,1,21,18,20,
    8,21,11,23,11,24,30,23,41,24,2,23,37,22,1,18,1,19,49,20,17,21,1,22,13,23,11,24,1,23,1,21,21,20,8,21,1,22,9,23,10,24,32,23,38,24,2,23,
    40,22,3,18,49,20,18,21,1,22,10,23,9,24,1,23,1,22,1,21,22,20,10,21,1,22,7,23,8,24,36,23,34,24,2,23,43,22,4,18,1,19,47,20,20,21,1,22,
    8,23,7,24,1,22,1,21,25,20,11,21,1,22,5,23,6,24,39,23,30,24,2,23,47,22,6,18,1,19,46,20,21,21,1,22,6,23,4,24,1,23,1,21,28,20,12,21,
    1,22,4,23,3,24,42,23,26,24,2,23,51,22,8,18,1,19,43,20,1,19,3,17,2,18,3,19,2,20,13,21,1,22,3,23,2,24,1,23,1,22,31,20,13,21,3,23,
    2,24,45,23,22,24,2,23,54,22,9,18,1,19,41,20,1,19,14,16,2,17,3,18,3,19,2,20,2,21,1,22,2,23,1,21,33,20,14,21,49,23,19,24,1,23,58,22,
    11,18,1,19,38,20,1,18,28,16,1,17,1,19,34,20,14,21,1,17,3,22,46,23,14,24,2,23,61,22,13,18,1,19,35,20,1,17,28,16,1,17,3,18,32,20,14,21,
    1,16,1,15,1,19,4,21,3,22,41,23,10,24,2,23,65,22,15,18,33,20,1,17,29,16,1,17,4,18,1,19,30,20,13,21,1,18,2,15,1,16,9,21,3,22,36,23,
    7,24,1,23,68,22,1,24,16,18,1,19,30,20,1,17,29,16,1,17,6,18,1,19,29,20,12,21,1,20,4,15,1,19,13,21,3,22,32,23,2,24,2,23,70,22,1,23,
    1,24,18,18,1,19,26,20,1,19,30,16,1,17,9,18,28,20,11,21,1,20,5,15,1,17,18,21,3,22,25,23,75,22,1,23,2,24,20,18,1,19,23,20,1,18,31,16,
    11,18,1,19,26,20,11,21,7,15,1,20,22,21,4,22,2,23,8,22,8,21,1,20,1,18,1,19,4,21,69,22,1,23,1,22,1,21,22,18,21,20,1,17,31,16,1,17,
    12,18,1,19,25,20,10,21,1,17,7,15,1,17,42,21,1,20,1,17,1,16,1,18,9,21,59,22,2,21,2,20,2,19,1,20,2,21,23,18,1,19,18,20,1,17,31,16,
    1,17,15,18,23,20,10,21,1,18,9,15,1,20,39,21,1,19,1,17,2,16,1,17,14,21,50,22,2,21,2,20,6,19,4,20,25,18,1,19,14,20,1,19,32,16,1,17,
    17,18,1,19,21,20,9,21,1,19,10,15,1,16,37,21,1,19,1,17,3,16,1,17,1,20,17,21,43,22,1,21,2,20,11,19,4,20,27,18,1,19,11,20,1,19,33,16,
    1,17,18,18,1,19,20,20,8,21,1,20,12,15,1,20,34,21,1,19,1,17,5,16,1,19,21,21,35,22,2,21,2,20,14,19,5,20,29,18,9,20,1,18,33,16,1,17,
    20,18,1,19,19,20,8,21,1,16,12,15,1,18,32,21,1,19,1,17,6,16,1,18,26,21,27,22,2,21,1,20,19,19,5,20,30,18,1,19,6,20,1,17,33,16,1,17,
    23,18,18,20,7,21,1,17,14,15,30,21,1,19,1,17,7,16,1,17,31,21,17,22,3,21,2,20,22,19,6,20,32,18,1,19,2,20,1,19,1,17,33,16,1,17,25,18,
    1,19,16,20,6,21,1,18,15,15,1,18,27,21,1,18,9,16,1,17,1,20,34,21,10,22,2,21,2,20,27,19,6,20,35,18,35,16,1,17,26,18,1,19,14,20,6,21,
    1,19,17,15,25,21,1,18,11,16,1,19,38,21,3,22,1,21,2,20,31,19,7,20,31,18,1,17,1,16,2,14,1,15,33,16,1,17,29,18,13,20,5,21,1,20,18,15,
    1,18,22,21,1,18,12,16,1,18,39,21,1,20,36,19,7,20,27,18,1,17,1,16,1,15,4,14,3,15,31,16,1,17,31,18,1,19,11,20,5,21,1,16,19,15,19,21,
    1,20,1,18,13,16,1,17,1,20,36,21,1,20,1,19,2,17,1,18,1,20,33,19,8,20,24,18,1,17,1,16,8,14,5,15,29,16,33,18,1,19,10,20,4,21,1,17,
    20,15,1,17,16,21,1,20,1,17,15,16,1,20,35,21,1,19,5,17,1,19,2,20,32,19,8,20,21,18,1,17,1,16,11,14,6,15,27,16,1,17,35,18,9,20,3,21,
    1,18,22,15,14,21,1,19,1,17,16,16,1,19,33,21,1,20,1,18,7,17,1,19,3,20,30,19,9,20,18,18,1,17,1,15,13,14,9,15,24,16,1,17,37,18,1,19,
    7,20,2,21,1,20,23,15,1,18,11,21,1,20,1,17,17,16,1,18,32,21,1,19,1,18,8,17,1,18,5,20,29,19,9,20,14,18,1,17,1,16,1,15,16,14,11,15,
    21,16,1,17,39,18,1,19,5,20,3,21,1,16,24,15,9,21,1,19,1,17,18,16,1,17,30,21,1,20,1,18,11,17,1,18,6,20,28,19,9,20,11,18,1,17,1,16,
    20,14,12,15,20,16,1,17,41,18,4,20,2,21,1,16,25,15,1,18,6,21,1,19,1,17,20,16,1,20,27,21,1,20,1,18,14,17,1,19,7,20,26,19,10,20,8,18,
    1,17,1,15,23,14,14,15,17,16,1,17,43,18,3,20,1,21,1,18,26,15,1,16,4,21,1,19,1,17,21,16,1,18,26,21,1,19,1,18,16,17,9,20,25,19,10,20,
    4,18,1,17,1,16,1,15,25,14,16,15,15,16,1,17,45,18,1,19,1,20,1,18,28,15,1,18,1,20,1,18,1,17,22,16,1,18,24,21,1,20,1,18,18,17,1,18,
    10,20,23,19,11,20,1,18,1,17,1,16,29,14,18,15,13,16,48,18,1,15,26,16,5,17,22,16,1,17,22,21,2,20,1,19,20,17,1,19,11,20,22,19,11,20,32,14,
    20,15,10,16,1,17,46,18,31,17,3,18,2,17,20,16,1,19,18,21,2,20,6,19,19,17,13,20,20,19,12,20,31,14,22,15,8,16,1,17,46,18,32,17,6,18,2,17,
    16,16,1,18,16,21,2,20,10,19,17,17,1,18,14,20,19,19,12,20,31,14,24,15,5,16,1,17,46,18,32,17,9,18,3,17,12,16,1,17,13,21,2,20,15,19,1,18,
    15,17,1,19,15,20,17,19,13,20,31,14,26,15,3,16,46,18,33,17,12,18,2,17,9,16,1,17,1,20,9,21,2,20,20,19,1,18,14,17,17,20,16,19,13,20,30,14,
    28,15,1,16,1,17,45,18,33,17,15,18,2,17,7,16,1,19,6,21,2,20,25,19,1,18,12,17,1,18,18,20,14,19,14,20,30,14,27,15,2,14,1,15,1,16,1,17,
    42,18,34,17,18,18,2,17,3,16,1,17,4,21,2,20,29,19,1,18,11,17,1,19,19,20,13,19,14,20,30,14,26,15,6,14,1,15,1,16,1,17,37,18,35,17,21,18,
    3,17,3,20,35,19,10,17,21,20,11,19,15,20,29,14,25,15,11,14,1,15,1,16,1,17,33,18,35,17,28,18,36,19,8,17,1,18,22,20,10,19,15,20,29,14,23,15,
    16,14,1,15,1,16,1,17,29,18,36,17,35,18,30,19,7,17,1,19,23,20,8,19,16,20,29,14,22,15,20,14,1,15,1,16,1,17,25,18,37,17,42,18,24,19,6,17,
    1,19,24,20,7,19,16,20,28,14,21,15,25,14,1,15,1,16,1,17,21,18,37,17,50,18,18,19,1,18,3,17,1,18,26,20,5,19,17,20,28,14,19,15,30,14,1,15,
    1,16,1,17,16,18,38,17,58,18,12,19,1,18,2,17,1,18,27,20,4,19,17,20,28,14,17,15,35,14,1,15,1,16,1,17,12,18,39,17,66,18,5,19,1,18,1,17,
    1,19,28,20,2,19,18,20,27,14,17,15,39,14,1,15,1,16,1,17,8,18,39,17,105,18,1,19,17,20,27,14,15,15,44,14,1,15,1,16,1,17,4,18,40,17,72,18,
    1,17,33,16,1,17,8,18,8,19,27,14,13,15,49,14,1,15,1,16,41,17,72,18,1,17,36,16,1,17,14,18,26,14,13,15,53,14,1,15,1,16,38,17,71,18,40,16,
    1,17,12,18,26,14,11,15,57,14,2,15,1,16,34,17,70,18,1,17,43,16,1,17,10,18,26,14,9,15,63,14,1,15,1,16,31,17,69,18,47,16,1,17,8,18,1,13,
    25,14,7,15,67,14,2,15,1,16,27,17,68,18,1,17,50,16,1,17,6,18,2,12,3,13,20,14,7,15,71,14,1,15,2,16,24,17,67,18,1,17,53,16,1,17,4,18,
    5,12,4,13,16,14,5,15,76,14,1,15,2,16,20,17,67,18,1,17,56,16,1,17,2,18,10,12,2,13,13,14,3,15,81,14,1,15,1,16,18,17,65,18,1,17,60,16,
    1,17,13,12,3,13,8,14,2,15,86,14,1,15,1,16,14,17,65,18,1,17,62,16,16,12,3,13,5,14,1,15,89,14,2,15,1,16,11,17,64,18,1,17,63,16,20,12,
    3,13,94,14,1,15,2,16,7,17,63,18,1,17,65,16,29,12,10,13,81,14,2,15,1,16,4,17,62,18,1,17,66,16,47,12,7,13,69,14,1,15,1,16,1,17,62,18,
    68,16,55,12,1,13,69,14,2,15,1,16,1,17,57,18,1,17,69,16,55,12,1,13,68,14,6,15,2,16,1,17,52,18,1,17,70,16,56,12,68,14,10,15,1,16,2,17,
    46,18,1,17,72,16,56,12,1,13,65,14,16,15,1,16,1,17,41,18,2,17,73,16,56,12,1,13,65,14,20,15,1,16,1,17,22,18,4,17,4,16,4,15,4,14,1,15,
    73,16,57,12,1,13,63,14,25,15,1,16,1,17,4,18,3,17,3,16,4,15,19,14,5,15,70,16,57,12,1,13,62,14,25,15,2,14,2,13,32,14,7,15,68,16,58,12,
    1,13,60,14,23,15,2,14,6,13,31,14,9,15,66,16,58,12,1,13,60,14,19,15,2,14,12,13,28,14,12,15,64,16,59,12,1,13,58,14,17,15,2,14,17,13,26,14,
    14,15,62,16,59,12,1,13,57,14,15,15,1,14,22,13,25,14,16,15,60,16,60,12,56,14,12,15,2,14,27,13,23,14,19,15,57,16,60,12,1,13,55,14,9,15,2,14,
    32,13,20,14,22,15,55,16,61,12,54,14,6,15,2,14,37,13,19,14,24,15,53,16,3,11,58,12,1,13,52,14,4,15,2,14,42,13,17,14,26,15,51,16,4,10,3,11,
    55,12,51,14,2,15,2,14,46,13,15,14,29,15,49,16,7,10,4,11,51,12,1,13,45,14,57,13,13,14,33,15,45,16,11,10,4,11,48,12,34,14,5,13,5,12,4,11,
    2,12,54,13,11,14,26,15,2,14,3,13,4,14,2,15,41,16,15,10,3,11,45,12,1,13,21,14,6,13,5,12,14,11,4,12,54,13,10,14,22,15,2,14,6,13,8,14,
    2,15,38,16,19,10,3,11,41,12,1,13,8,14,7,13,6,12,24,11,6,12,55,13,7,14,17,15,3,14,10,13,13,14,2,15,34,16,23,10,3,11,38,12,2,13,5,12,
    37,11,8,12,55,13,6,14,13,15,2,14,14,13,18,14,2,15,30,16,26,10,3,11,28,12,4,11,3,10,44,11,9,12,56,13,4,14,8,15,2,14,18,13,23,14,2,15,
    26,16,30,10,3,11,16,12,4,11,11,10,43,11,11,12,56,13,2,14,4,15,3,14,20,13,28,14,2,15,23,16,33,10,4,11,3,12,6,11,18,10,42,11,13,12,57,13,
    2,14,24,13,33,14,2,15,19,16,37,10,1,11,26,10,41,11,15,12,81,13,38,14,2,15,15,16,37,10,2,11,25,10,40,11,17,12,79,13,43,14,2,15,11,16,37,10,
    3,11,24,10,39,11,19,12,77,13,47,14,3,15,7,16,36,10,5,11,23,10,38,11,21,12,75,13,49,14,2,13,2,14,2,15,3,16,36,10,7,11,21,10,38,11,22,12,
    72,13,50,14,7,13,2,14,1,15,1,9,35,10,8,11,20,10,37,11,24,12,70,13,50,14,11,13,1,9,35,10,9,11,19,10,36,11,26,12,68,13,50,14,12,13,1,9,
    34,10,11,11,18,10,35,11,28,12,66,13,50,14,13,13,2,9,33,10,13,11,16,10,34,11,30,12,64,13,49,14,15,13,3,9,32,10,14,11,15,10,33,11,32,12,62,13,
    49,14,16,13,3,9,31,10,16,11,14,10,32,11,34,12,60,13,49,14,17,13,4,9,30,10,17,11,13,10,31,11,36,12,57,13,50,14,18,13,4,9,29,10,19,11,12,10,
    31,11,37,12,55,13,49,14,20,13,5,9,28,10,20,11,11,10,31,11,38,12,53,13,48,14,22,13,5,9,28,10,22,11,9,10,26,11,6,10,5,11,33,12,51,13,46,14,
    3,13,1,12,21,13,6,9,27,10,23,11,8,10,23,11,2,10,4,9,5,10,13,11,24,12,49,13,45,14,2,13,4,12,21,13,8,9,24,10,25,11,7,10,20,11,2,10,
    6,9,7,10,21,11,16,12,47,13,44,14,1,13,6,12,22,13,5,9,1,8,3,9,23,10,26,11,6,10,17,11,2,10,8,9,10,10,27,11,9,12,45,13,42,14,2,13,
    8,12,22,13,4,9,1,8,5,9,21,10,29,11,4,10,13,11,3,10,10,9,13,10,37,11,14,12,26,13,42,14,2,13,10,12,22,13,3,9,2,8,7,9,19,10,29,11,
    4,10,10,11,2,10,14,9,15,10,31,11,1,10,25,11,12,12,5,13,41,14,1,13,12,12,23,13,2,9,3,8,8,9,18,10,31,11,2,10,7,11,2,10,16,9,17,10,
    27,11,4,10,41,11,1,12,3,13,35,14,2,13,14,12,23,13,1,9,3,8,11,9,16,10,32,11,1,10,4,11,2,10,19,9,19,10,23,11,6,10,45,11,1,12,3,13,
    29,14,2,13,16,12,23,13,4,8,12,9,14,10,32,11,5,10,21,9,22,10,19,11,1,10,1,11,6,10,49,11,2,12,3,13,21,14,3,13,18,12,23,13,3,8,15,9,
    12,10,28,11,3,10,26,9,25,10,15,11,10,10,54,11,2,12,2,13,15,14,2,13,20,12,24,13,3,8,16,9,11,10,23,11,3,10,31,9,26,10,12,11,11,10,59,11,
    2,12,2,13,9,14,2,13,22,12,24,13,3,8,17,9,9,10,20,11,2,10,35,9,29,10,7,11,14,10,63,11,2,12,2,13,3,14,1,13,25,12,24,13,2,8,20,9,
    7,10,14,11,4,10,38,9,32,10,3,11,16,10,68,11,28,12,24,13,2,8,21,9,6,10,9,11,3,10,43,9,52,10,68,11,27,12,25,13,1,8,24,9,3,10,6,11,
    3,10,47,9,52,10,67,11,28,12,25,13,1,8,25,9,6,10,51,9,53,10,67,11,28,12,25,13,1,8,24,9,2,8,55,9,54,10,66,11,28,12,26,13,21,9,6,8,
    55,9,53,10,67,11,28,12,26,13,17,9,11,8,53,9,54,10,67,11,28,12,26,13,12,9,16,8,52,9,55,10,66,11,29,12,26,13,8,9,21,8,51,9,55,10,65,11,
    29,12,24,13,3,12,4,9,25,8,50,9,56,10,65,11,29,12,20,13,7,12,29,8,49,9,57,10,65,11,29,12,17,13,10,12,30,8,48,9,57,10,64,11,30,12,13,13,
    14,12,30,8,47,9,58,10,64,11,29,12,10,13,18,12,30,8,46,9,58,10,64,11,30,12,6,13,22,12,31,8,45,9,58,10,64,11,30,12,3,13,25,12,31,8,44,9,
    59,10,63,11,30,12,1,11,28,12,32,8,42,9,60,10,63,11,27,12,1,11,1,10,1,9,1,11,28,12
};
static u16 bottomBg[SW * SH];

static void loadBottomBg(void) {
    u16 pal[32];
    for (int l = 0; l < 32; l++) pal[l] = shade(l, BG_HUE_R, BG_HUE_G, BG_HUE_B);
    decodeRle(bottomRle, sizeof(bottomRle), pal, bottomBg, SW * SH);
}

static void drawBottomBg(void) {
    memcpy(subbuf, bottomBg, sizeof(subbuf));
}

// ---------- menus ----------
static int hit(int tx, int ty, int x, int y, int w, int h) {
    return tx >= x && tx < x + w && ty >= y && ty < y + h;
}

// ---- touch buttons ----
// A button bounces while the finger is held on it and only registers when you let go (still on it).
// In a level, a touch that starts anywhere except the pause button is a jump, so it can never press pause.
#define LS_PLAY_X 84
#define LS_PLAY_Y 38
#define LS_ARR_Y 60
#define LS_ARR_W 40
#define LS_ARR_H 48
#define LS_L_X 14
#define LS_R_X 202

enum { B_NONE = -1, B_MENU_PLAY, B_MENU_ICONS, B_LV_PLAY, B_LV_LEFT, B_LV_RIGHT, B_BACK, B_PAUSE, B_RESUME, B_QUIT };
static int pressedBtn = -1;                 // button the finger is holding (and is still on)
static int pressStart = -1, heldBtn = -1;   // button the touch started on / is on now
static int bouncePh = 0;
static const u8 bounceTab[12] = { 0, 2, 3, 4, 4, 3, 2, 1, 0, 0, 0, 0 };

static int bounceY(int id) {
    return pressedBtn == id ? bounceTab[bouncePh % 12] : 0;
}

static int buttonAt(int tx, int ty) {
    switch (state) {
        case STATE_MENU:
            if (hit(tx, ty, MB_PLAY_X, MB_Y, MB_SZ, MB_SZ)) return B_MENU_PLAY;
            if (hit(tx, ty, MB_ICON_X, MB_Y, MB_SZ, MB_SZ)) return B_MENU_ICONS;
            break;
        case STATE_LEVELS:
            if (hit(tx, ty, LS_PLAY_X, LS_PLAY_Y, MB_SZ, MB_SZ)) return B_LV_PLAY;
            if (hit(tx, ty, LS_L_X, LS_ARR_Y, LS_ARR_W, LS_ARR_H)) return B_LV_LEFT;
            if (hit(tx, ty, LS_R_X, LS_ARR_Y, LS_ARR_W, LS_ARR_H)) return B_LV_RIGHT;
            if (hit(tx, ty, BK_X, BK_Y, BK_W, BK_H)) return B_BACK;
            break;
        case STATE_ICONS:
            if (hit(tx, ty, BK_X, BK_Y, BK_W, BK_H)) return B_BACK;
            break;
        case STATE_PAUSED:
            if (hit(tx, ty, BTN_X, RESUME_Y, BTN_W, BTN_H)) return B_RESUME;
            if (hit(tx, ty, BTN_X, QUIT_Y, BTN_W, BTN_H)) return B_QUIT;
            break;
        case STATE_PLAY:
            if (hit(tx, ty, PZ_X, PZ_Y, PZ_W, PZ_H)) return B_PAUSE;
            break;
    }
    return B_NONE;
}

// ---- fading between screens (uses the DS's hardware fade, so it costs nothing) ----
#define FADE_STEP 2                         // 16 / 2 = 8 frames to black, 8 frames back
static int fadeDir = 0;                     // 1 = fading to black, -1 = fading back in, 0 = idle
static int fadeLevel = 0;                   // 0 = normal, -16 = black
static int fadeHold = 0;
static int nextState = STATE_MENU;
static int dirty = 1;

static void goState(int s2) {
    if (fadeDir != 0) return;
    nextState = s2;
    fadeDir = 1;
}

static void bands(void) {
    for (int b = 0; b < 8; b++)
        rect(0, b * 24, SW, 24, COL(2 + b / 2, 1 + b / 3, 8 + b));
}

static void drawMenuTop(void) {
    target = buf;
    bands();
    drawLogo((SW - LOGO_W) / 2, (SH - LOGO_H) / 2);
}

static void drawButton(int y, const char *label, u16 fill, u16 fillDown, int pressed) {
    rect(BTN_X - 3, y - 3, BTN_W + 6, BTN_H + 6, COL(0, 28, 12));          // border
    rect(BTN_X, y, BTN_W, BTN_H, pressed ? fillDown : fill);
    int scale = 3;
    int x = BTN_X + (BTN_W - textWidth(label, scale)) / 2;
    int ty = y + (BTN_H - 7 * scale) / 2;
    drawText(label, x, ty, scale, COL(31, 31, 31));
}

static void drawMenuBottom(void) {
    target = subbuf;
    drawBottomBg();
    blitImg(playBtnPx, MB_SZ, MB_SZ, MB_PLAY_X, MB_Y + bounceY(B_MENU_PLAY));
    blitImg(iconBtnPx, MB_SZ, MB_SZ, MB_ICON_X, MB_Y + bounceY(B_MENU_ICONS));
    drawText("PLAY", MB_PLAY_X + (MB_SZ - textWidth("PLAY", 2)) / 2, MB_Y + MB_SZ + 10, 2, COL(31, 31, 31));
    drawText("ICONS", MB_ICON_X + (MB_SZ - textWidth("ICONS", 2)) / 2, MB_Y + MB_SZ + 10, 2, COL(31, 31, 31));
    target = buf;
}

static void drawBackButton(void) {
    int b = bounceY(B_BACK);
    int down = pressedBtn == B_BACK;
    rect(BK_X - 2, BK_Y - 2 + b, BK_W + 4, BK_H + 4, COL(0, 28, 12));
    rect(BK_X, BK_Y + b, BK_W, BK_H, down ? COL(0, 8, 16) : COL(0, 14, 6));
    drawText("BACK", BK_X + (BK_W - textWidth("BACK", 2)) / 2, BK_Y + b + (BK_H - 14) / 2, 2, COL(31, 31, 31));
}

static void drawIconsTop(void) {
    target = buf;
    bands();
    const char *title = "ICONS";
    int scale = 4;
    int x = (SW - textWidth(title, scale)) / 2;
    drawText(title, x + 2, 16, scale, COL(3, 2, 8));
    drawText(title, x, 14, scale, COL(31, 26, 2));

    int ps = 5;                                               // big preview of the chosen icon
    int px = (SW - 16 * ps) / 2, py = 78;
    rect(px - 4, py - 4, 16 * ps + 8, 16 * ps + 8, COL(31, 31, 31));
    rect(px - 2, py - 2, 16 * ps + 4, 16 * ps + 4, COL(2, 2, 6));
    drawIcon(px, py, selIcon, ps, 0);
}

static void drawIconsBottom(void) {
    target = subbuf;
    drawBottomBg();
    for (int i = 0; i < NUM_ICONS; i++) {
        int cx = IC_OX + (i % IC_COLS) * IC_CELL;
        int cy = IC_OY + (i / IC_COLS) * IC_CELL;
        rect(cx, cy, IC_CELL, IC_CELL, i == selIcon ? COL(31, 31, 31) : COL(4, 4, 10));
        drawIcon(cx + 1, cy + 1, i, 2, 0);
    }
    drawBackButton();
    target = buf;
}

// ---------- level select ----------
// Top screen: the level card. LEFT / RIGHT on the D-pad (or the arrows on the touch screen) change level.
// Bottom screen: play button, arrows and BACK.
static void drawBigArrow(int x, int cy, int dir) {            // 16 px wide, 32 px tall triangle
    for (int pass = 0; pass < 2; pass++)
        for (int c = 0; c < 16; c++) {
            int half = dir < 0 ? c + 1 : 16 - c;
            int o = pass == 0 ? 2 : 0;                        // pass 0 = drop shadow
            rect(x + c + o, cy - half + o, 1, half * 2, pass == 0 ? COL(1, 1, 4) : COL(31, 31, 31));
        }
}

static void drawLevelsTop(void) {
    target = buf;
    drawBackground(0);

    const int cx = 24, cy = 34, cw = 208, ch = 112;
    rect(cx - 3, cy - 3, cw + 6, ch + 6, COL(0, 28, 12));                // card border
    rect(cx, cy, cw, ch, COL(2, 3, 9));                                  // card

    const char *name = levels[selLevel].name;                            // your icon + the level name
    int sc = (32 + 10 + textWidth(name, 2) <= cw - 8) ? 2 : 1;           // long names get smaller text
    int tw = textWidth(name, sc);
    int rx = cx + (cw - (32 + 10 + tw)) / 2, ry = cy + 16;
    int tyy = ry + (32 - 7 * sc) / 2;
    drawIcon(rx, ry, selIcon, 2, 0);
    drawText(name, rx + 42 + sc, tyy + sc, sc, COL(3, 2, 8));
    drawText(name, rx + 42, tyy, sc, COL(31, 31, 31));

    drawText("BEST", cx + 12, cy + 60, 2, COL(31, 26, 2));               // best progress bar
    int bx = cx + 12, by = cy + 78, bw = cw - 24, bh = 18;
    int pct = bestPct[selLevel];
    rect(bx - 2, by - 2, bw + 4, bh + 4, COL(0, 28, 12));
    rect(bx, by, bw, bh, COL(4, 4, 10));
    rect(bx, by, bw * pct / 100, bh, COL(0, 24, 9));
    char t[5];
    int n = 0;
    if (pct >= 100) { t[n++] = '1'; t[n++] = '0'; t[n++] = '0'; }
    else { if (pct >= 10) t[n++] = (char)('0' + pct / 10); t[n++] = (char)('0' + pct % 10); }
    t[n++] = '%';
    t[n] = 0;
    int px = bx + (bw - textWidth(t, 2)) / 2, py = by + (bh - 14) / 2;
    drawText(t, px + 1, py + 1, 2, COL(1, 1, 4));
    drawText(t, px, py, 2, COL(31, 31, 31));

    drawBigArrow(4, cy + ch / 2, -1);                                    // arrows either side of the card
    drawBigArrow(SW - 20, cy + ch / 2, 1);

    int dx0 = (SW - (NUM_LEVELS * 12 - 6)) / 2;                          // page dots
    for (int i = 0; i < NUM_LEVELS; i++)
        rect(dx0 + i * 12, 160, 6, 6, i == selLevel ? COL(31, 31, 31) : COL(8, 8, 14));
}

static void drawLevelsBottom(void) {
    target = subbuf;
    drawBottomBg();
    blitImg(playBtnPx, MB_SZ, MB_SZ, LS_PLAY_X, LS_PLAY_Y + bounceY(B_LV_PLAY));
    drawText("PLAY", LS_PLAY_X + (MB_SZ - textWidth("PLAY", 2)) / 2, LS_PLAY_Y + MB_SZ + 8, 2, COL(31, 31, 31));

    for (int side = 0; side < 2; side++) {
        int id = side ? B_LV_RIGHT : B_LV_LEFT;
        int x = side ? LS_R_X : LS_L_X;
        int y = LS_ARR_Y + bounceY(id);
        rect(x - 2, y - 2, LS_ARR_W + 4, LS_ARR_H + 4, COL(0, 28, 12));
        rect(x, y, LS_ARR_W, LS_ARR_H, pressedBtn == id ? COL(0, 8, 16) : COL(0, 14, 26));
        int mx = x + LS_ARR_W / 2, my = y + LS_ARR_H / 2;
        for (int c = 0; c < 10; c++) {
            int half = side ? 10 - c : c + 1;
            rect(mx - 5 + c, my - half, 1, half * 2, COL(31, 31, 31));
        }
    }
    drawBackButton();
    target = buf;
}

// ---------- in-game bottom screen: progress bar + pause buttons ----------
static int botForce = 1, lastProg = -1, lastPz = 0;

static int progPx(void) {
    int p = ((g.scroll >> 8) * PB_W) / (LEVEL_COLS * TILE);
    if (p < 0) p = 0;
    if (p > PB_W) p = PB_W;
    return p;
}

static void drawPauseButton(void) {
    int b = bounceY(B_PAUSE);
    int down = pressedBtn == B_PAUSE;
    rect(PZ_X - 2, PZ_Y - 2 + b, PZ_W + 4, PZ_H + 4, COL(24, 14, 0));
    rect(PZ_X, PZ_Y + b, PZ_W, PZ_H, down ? COL(7, 7, 14) : COL(2, 2, 6));
    int ox = PZ_X + (PZ_W - PAUSE_IMG_W) / 2;
    int oy = PZ_Y + b + (PZ_H - PAUSE_IMG_H) / 2;
    for (int j = 0; j < PAUSE_IMG_H; j++)
        for (int i = 0; i < PAUSE_IMG_W; i++) {
            u16 p = pausePx[j * PAUSE_IMG_W + i];
            if (p) target[(oy + j) * SW + ox + i] = p;
        }
}

static void drawPlayBottom(int paused) {
    target = subbuf;
    drawBottomBg();

    int prog = progPx();
    rect(PB_X - 2, PB_Y - 2, PB_W + 4, PB_H + 4, COL(0, 28, 12));
    rect(PB_X, PB_Y, PB_W, PB_H, COL(4, 4, 8));
    rect(PB_X, PB_Y, prog, PB_H, COL(0, 28, 12));
    drawIcon(PB_X + prog - 8, PB_Y + PB_H / 2 - 8, selIcon, 1, 0);   // your icon rides the bar
    for (int k = 0; k < coinTotal && k < 8; k++)                      // coins collected this run
        rect(PB_X + k * 12, PB_Y - 16, 9, 9, coinGot[k] ? COL(31, 22, 0) : COL(6, 6, 10));

    if (paused) {
        drawButton(RESUME_Y + bounceY(B_RESUME), "PLAY", COL(0, 22, 9), COL(0, 14, 6), pressedBtn == B_RESUME);
        drawButton(QUIT_Y + bounceY(B_QUIT), "MENU", COL(0, 14, 26), COL(0, 8, 16), pressedBtn == B_QUIT);
    } else {
        drawPauseButton();
    }
    target = buf;
}

static void enterPause(void) {
    state = STATE_PAUSED;
    target = buf;                                    // buf still holds the last game frame
    const char *t = "PAUSE";
    int scale = 4;
    int x = (SW - textWidth(t, scale)) / 2;
    int y = 76;
    drawText(t, x + 2, y + 2, scale, COL(3, 2, 8));
    drawText(t, x, y, scale, COL(31, 26, 2));
    dmaCopy(buf, VRAM_A, sizeof(buf));
}

static void startGame(void) {
    setLevel(selLevel);
    resetRun();
    state = STATE_PLAY;
    ignoreJump = 1;                       // don't jump from a tap that was still down
    botForce = 1;                         // redraw the bottom screen
}

// Called when the screen is fully black: switch to the next screen (it fades in afterwards).
static void applyState(int s2) {
    if (s2 == STATE_PLAY) startGame();
    else state = s2;
    dirty = 1;
}

int main(void) {
    lcdMainOnTop();

    // top screen: direct framebuffer
    videoSetMode(MODE_FB0);
    vramSetBankA(VRAM_A_LCD);

    // bottom screen: 16-bit bitmap background
    videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    vramSetBankC(VRAM_C_SUB_BG);
    int bg = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    subGfx = bgGetGfxPtr(bg);

    loadLogo();
    loadBackground();
    loadTextures();
    loadObjectArt();
    loadMenuImages();
    loadBottomBg();
    setLevel(selLevel);
    resetRun();

    setBrightness(3, -16);                // start black and fade in
    fadeLevel = -16;
    fadeDir = -1;
    fadeHold = 1;

    while (1) {
        scanKeys();
        u32 down = keysDown();
        u32 held = keysHeld();
        u32 up = keysUp();

        int tx = -1, ty = -1;
        if (held & KEY_TOUCH) {
            touchPosition tp;
            touchRead(&tp);
            tx = tp.px; ty = tp.py;
        }

        // ---- fades between screens ----
        if (fadeDir == 1) {                                   // fading out: the old screen just gets darker
            fadeLevel -= FADE_STEP;
            if (fadeLevel < -16) fadeLevel = -16;
            setBrightness(3, fadeLevel);
            swiWaitForVBlank();
            if (fadeLevel <= -16) {
                applyState(nextState);
                fadeDir = -1;
                fadeHold = 1;
                pressStart = heldBtn = pressedBtn = -1;
            }
            continue;
        }
        if (fadeDir == -1) {                                  // fading in: the controls wait until it's done
            down = held = up = 0;
            tx = ty = -1;
            if (fadeHold) {
                fadeHold = 0;                                 // first frame: draw the new screen while still black
            } else {
                fadeLevel += FADE_STEP;
                if (fadeLevel >= 0) { fadeLevel = 0; fadeDir = 0; }
                setBrightness(3, fadeLevel);
            }
        }

        // ---- touch buttons: bounce while held, register on release ----
        int releasedOn = -1;
        if (down & KEY_TOUCH) { pressStart = buttonAt(tx, ty); heldBtn = pressStart; bouncePh = 0; }
        else if (held & KEY_TOUCH) heldBtn = buttonAt(tx, ty);
        if (up & KEY_TOUCH) {
            if (pressStart >= 0 && heldBtn == pressStart) releasedOn = pressStart;
            pressStart = heldBtn = -1;
        }
        pressedBtn = ((held & KEY_TOUCH) && pressStart >= 0 && heldBtn == pressStart) ? pressStart : -1;
        if (pressedBtn >= 0) bouncePh++;

        if (state == STATE_MENU) {
            if (releasedOn == B_MENU_PLAY || (down & (KEY_A | KEY_START))) goState(STATE_LEVELS);
            else if (releasedOn == B_MENU_ICONS) goState(STATE_ICONS);
            drawMenuTop();
            drawMenuBottom();
            swiWaitForVBlank();
            dmaCopy(buf, VRAM_A, sizeof(buf));
            dmaCopy(subbuf, subGfx, sizeof(subbuf));
            continue;
        }

        if (state == STATE_LEVELS) {
            int prev = selLevel;
            if (releasedOn == B_LV_LEFT || (down & KEY_LEFT))
                selLevel = (selLevel + NUM_LEVELS - 1) % NUM_LEVELS;
            if (releasedOn == B_LV_RIGHT || (down & KEY_RIGHT))
                selLevel = (selLevel + 1) % NUM_LEVELS;
            if (selLevel != prev) dirty = 1;

            if (releasedOn == B_LV_PLAY || (down & (KEY_A | KEY_START))) { goState(STATE_PLAY); continue; }
            if (releasedOn == B_BACK || (down & KEY_B)) { goState(STATE_MENU); continue; }

            int topDirty = dirty;                                        // top screen only redraws on a change
            if (dirty) { drawLevelsTop(); dirty = 0; }
            drawLevelsBottom();
            swiWaitForVBlank();
            if (topDirty) dmaCopy(buf, VRAM_A, sizeof(buf));
            dmaCopy(subbuf, subGfx, sizeof(subbuf));
            continue;
        }

        if (state == STATE_ICONS) {
            if (releasedOn == B_BACK || (down & (KEY_B | KEY_START))) { goState(STATE_MENU); continue; }
            if ((down & KEY_TOUCH) && tx >= IC_OX && ty >= IC_OY) {      // tapping an icon picks it straight away
                int col = (tx - IC_OX) / IC_CELL, row = (ty - IC_OY) / IC_CELL;
                int idx = row * IC_COLS + col;
                if (col < IC_COLS && idx < NUM_ICONS) { selIcon = idx; dirty = 1; }
            }
            int topDirty = dirty;
            if (dirty) { drawIconsTop(); dirty = 0; }
            drawIconsBottom();
            swiWaitForVBlank();
            if (topDirty) dmaCopy(buf, VRAM_A, sizeof(buf));
            dmaCopy(subbuf, subGfx, sizeof(subbuf));
            continue;
        }

        if (state == STATE_PAUSED) {
            if (releasedOn == B_RESUME || (down & (KEY_START | KEY_A))) {
                state = STATE_PLAY;
                ignoreJump = 1;               // the resume tap must not make the cube jump
                botForce = 1;
                continue;
            }
            if (releasedOn == B_QUIT || (down & KEY_SELECT)) { goState(STATE_MENU); continue; }
            drawPlayBottom(1);
            swiWaitForVBlank();
            dmaCopy(subbuf, subGfx, sizeof(subbuf));
            continue;
        }

        // ---- playing ----
        if (releasedOn == B_PAUSE || (down & KEY_START)) {
            enterPause();
            continue;
        }
        if (down & KEY_SELECT) { goState(STATE_MENU); continue; }

        // A touch that did not start on the pause button is a jump (even if the finger slides over the button).
        int touchJump = (held & KEY_TOUCH) && pressStart < 0;
        int jump = (held & (KEY_A | KEY_B | KEY_UP | KEY_X)) != 0 || touchJump;
        int jumpDown = (down & (KEY_A | KEY_B | KEY_UP | KEY_X)) != 0 ||
                       ((down & KEY_TOUCH) && pressStart < 0);
        if (ignoreJump) {
            if (!jump) ignoreJump = 0;
            jump = 0;
            jumpDown = 0;
        }

        update(jump, jumpDown);
        {
            int span = levelCols * TILE - PLAYER_X;              // distance from the start to the finish line
            int pct = ((g.scroll >> 8) * 100) / span;
            if (pct > 100) pct = 100;
            if (pct > bestPct[selLevel]) bestPct[selLevel] = pct;
        }
        target = buf;
        drawGame();

        int prog = progPx(), botDirty = 0;
        int pz = pressedBtn == B_PAUSE;
        if (botForce || prog != lastProg || pz || lastPz) {       // redraw while the pause button bounces
            drawPlayBottom(0);
            lastProg = prog;
            lastPz = pz;
            botForce = 0;
            botDirty = 1;
        }

        swiWaitForVBlank();
        dmaCopy(buf, VRAM_A, sizeof(buf));
        if (botDirty) dmaCopy(subbuf, subGfx, sizeof(subbuf));
    }
    return 0;
}
