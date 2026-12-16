// DSIjump - an original auto-runner for Nintendo DS / DSi (libnds)
// Hold or tap A / B / Up / Touch screen to jump. Dodge spikes, hop on blocks.

#include <nds.h>
#include <stdlib.h>

#define SW 256
#define SH 192
#define GROUND 160
#define TILE 16
#define PLAYER_X 48          // fixed on-screen x of the cube
#define SPEED 640            // 8.8 fixed: 2.5 px / frame
#define GRAVITY 64           // 8.8 fixed: 0.25 px / frame^2
#define JUMP_VEL (-1150)     // 8.8 fixed: ~ -4.5 px / frame

// Level legend:  .  empty    ^  spike    #  block (1 high)    =  block (2 high)
static const char level[] =
    "................"
    "....^.....^^....^....#...^..^^...=....^....#.#.#....^"
    "..=.=....^^^.....#..^....==....^.^.^....#=..^^.....#"
    "...=...^....^^..#.#.=.=.^^^......=#....^.^..^......="
    "......^^..#.....^....###....^.^....=..=..^^^.....^..."
    "................";

#define LEVEL_LEN ((int)(sizeof(level) - 1))

static u16 buf[SW * SH];

#define COL(r, g, b) (RGB15(r, g, b) | BIT(15))

static void rect(int x, int y, int w, int h, u16 c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        u16 *p = &buf[(y + j) * SW + x];
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

static void spike(int x, int y, u16 c) {          // 16x16 triangle, apex up
    for (int r = 0; r < TILE; r++) {
        int half = r / 2 + 1;
        rect(x + 8 - half, y + r, half * 2, 1, c);
    }
}

typedef struct { int scroll, py, vy, onGround, dead, deadTimer, attempts; } Game;
static Game g;

static void resetRun(void) {
    g.scroll = 0;
    g.py = (GROUND - TILE) << 8;
    g.vy = 0;
    g.onGround = 1;
    g.dead = 0;
    g.deadTimer = 0;
}

static char tileAt(int col) {
    if (col < 0 || col >= LEVEL_LEN) return '.';
    return level[col];
}

static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static void update(int held) {
    if (g.dead) {
        if (++g.deadTimer > 40) { g.attempts++; resetRun(); }
        return;
    }

    if (held && g.onGround) { g.vy = JUMP_VEL; g.onGround = 0; }

    int prevBottom = (g.py >> 8) + TILE;
    g.scroll += SPEED;
    g.vy += GRAVITY;
    if (g.vy > 1536) g.vy = 1536;
    g.py += g.vy;
    g.onGround = 0;

    int wx = (g.scroll >> 8) + PLAYER_X;      // player's world x
    int py = g.py >> 8;

    // floor
    if (py + TILE >= GROUND) { py = GROUND - TILE; g.vy = 0; g.onGround = 1; }

    // obstacles in the columns the cube overlaps
    for (int c = wx / TILE; c <= (wx + TILE - 1) / TILE; c++) {
        char t = tileAt(c);
        int bx = c * TILE;
        if (t == '^') {
            if (overlap(wx + 2, py + 2, TILE - 4, TILE - 4, bx + 5, GROUND - 11, 6, 11))
                g.dead = 1;
        } else if (t == '#' || t == '=') {
            int h = (t == '#') ? 1 : 2;
            int top = GROUND - h * TILE;
            if (overlap(wx, py, TILE, TILE, bx, top, TILE, h * TILE)) {
                if (g.vy >= 0 && prevBottom <= top + 4) {
                    py = top - TILE; g.vy = 0; g.onGround = 1;
                } else {
                    g.dead = 1;
                }
            }
        }
    }
    g.py = py << 8;

    if (wx > LEVEL_LEN * TILE) { g.attempts++; resetRun(); }   // finished: loop
}

static void draw(void) {
    // background bands
    for (int b = 0; b < 8; b++)
        rect(0, b * 20, SW, 20, COL(2 + b / 2, 1 + b / 3, 8 + b));
    int off = (g.scroll >> 9) % 64;                       // slow parallax pillars
    for (int x = -off; x < SW; x += 64)
        rect(x + 20, 60, 12, GROUND - 60, COL(4, 3, 12));

    rect(0, GROUND, SW, SH - GROUND, COL(3, 3, 5));
    rect(0, GROUND, SW, 2, COL(0, 28, 31));

    // obstacles
    int s = g.scroll >> 8;
    for (int sx = -(s % TILE); sx < SW; sx += TILE) {
        int col = (s + sx + (s % TILE)) / TILE;
        // recompute column robustly
        col = (s / TILE) + ((sx + (s % TILE)) / TILE);
        char t = tileAt(col);
        if (t == '^') spike(sx, GROUND - TILE, COL(31, 6, 10));
        else if (t == '#' || t == '=') {
            int h = (t == '#') ? 1 : 2;
            for (int k = 0; k < h; k++) {
                rect(sx, GROUND - (k + 1) * TILE, TILE, TILE, COL(6, 6, 14));
                rect(sx + 1, GROUND - (k + 1) * TILE + 1, TILE - 2, TILE - 2, COL(12, 12, 26));
            }
        }
    }

    // player cube
    int py = g.py >> 8;
    if (!g.dead) {
        rect(PLAYER_X - 10, py + 6, 8, 4, COL(20, 31, 8));       // little trail
        rect(PLAYER_X, py, TILE, TILE, COL(31, 24, 0));
        rect(PLAYER_X + 2, py + 2, TILE - 4, TILE - 4, COL(31, 29, 6));
        rect(PLAYER_X + 9, py + 5, 3, 3, COL(0, 0, 0));          // eye
    } else if (g.deadTimer < 12) {
        int r = g.deadTimer * 2;                                  // burst
        for (int i = 0; i < 8; i++) {
            int dx = (i & 1 ? r : -r) + (i & 2 ? r / 2 : 0);
            int dy = (i & 4 ? r : -r);
            rect(PLAYER_X + 6 + dx, py + 6 + dy, 4, 4, COL(31, 24, 0));
        }
    }

    // progress bar
    int prog = ((g.scroll >> 8) * (SW - 16)) / (LEVEL_LEN * TILE);
    if (prog > SW - 16) prog = SW - 16;
    rect(8, 8, SW - 16, 4, COL(4, 4, 8));
    rect(8, 8, prog, 4, COL(0, 28, 12));
}

int main(void) {
    videoSetMode(MODE_FB0);
    vramSetBankA(VRAM_A_LCD);
    videoSetModeSub(MODE_0_2D);       // bottom screen unused (blank)
    setBackdropColorSub(RGB15(2, 2, 6));

    g.attempts = 1;
    resetRun();

    while (1) {
        scanKeys();
        u32 held = keysHeld();
        int jump = (held & (KEY_A | KEY_B | KEY_UP | KEY_X | KEY_TOUCH)) != 0;

        update(jump);
        draw();

        swiWaitForVBlank();
        dmaCopy(buf, VRAM_A, sizeof(buf));
    }
    return 0;
}
