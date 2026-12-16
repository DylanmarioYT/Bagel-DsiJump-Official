// DSIjump - an original auto-runner for Nintendo DS / DSi (libnds)
// Menu: tap PLAY on the touchscreen (or press A / START).
// Game: hold or tap A / B / X / Up / touchscreen to jump. SELECT = back to menu.

#include <nds.h>
#include <string.h>

#define SW 256
#define SH 192
#define GROUND 160
#define TILE 16
#define PLAYER_X 48          // fixed on-screen x of the cube
#define SPEED 640            // 8.8 fixed: 2.5 px / frame
#define GRAVITY 64           // 8.8 fixed: 0.25 px / frame^2
#define JUMP_VEL (-1150)     // 8.8 fixed: ~ -4.5 px / frame

// Button rectangle on the bottom screen
#define BTN_X 68
#define BTN_Y 66
#define BTN_W 120
#define BTN_H 56

// Level legend:  .  empty    ^  spike    #  block (1 high)    =  block (2 high)
static const char level[] =
    "................"
    "....^.....^^....^....#...^..^^...=....^....#.#.#....^"
    "..=.=....^^^.....#..^....==....^.^.^....#=..^^.....#"
    "...=...^....^^..#.#.=.=.^^^......=#....^.^..^......="
    "......^^..#.....^....###....^.^....=..=..^^^.....^..."
    "................";

#define LEVEL_LEN ((int)(sizeof(level) - 1))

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

static void spike(int x, int y, u16 c) {          // 16x16 triangle, apex up
    for (int r = 0; r < TILE; r++) {
        int half = r / 2 + 1;
        rect(x + 8 - half, y + r, half * 2, 1, c);
    }
}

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

// ---------- game state ----------
typedef struct { int scroll, py, vy, onGround, dead, deadTimer; } Game;
static Game g;
enum { STATE_MENU, STATE_PLAY };
static int state = STATE_MENU;
static int ignoreJump = 0;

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
        if (++g.deadTimer > 40) resetRun();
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

    if (py + TILE >= GROUND) { py = GROUND - TILE; g.vy = 0; g.onGround = 1; }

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

    if (wx > LEVEL_LEN * TILE) resetRun();    // finished: loop
}

static void drawGame(void) {
    for (int b = 0; b < 8; b++)
        rect(0, b * 20, SW, 20, COL(2 + b / 2, 1 + b / 3, 8 + b));
    int off = (g.scroll >> 9) % 64;                       // slow parallax pillars
    for (int x = -off; x < SW; x += 64)
        rect(x + 20, 60, 12, GROUND - 60, COL(4, 3, 12));

    rect(0, GROUND, SW, SH - GROUND, COL(3, 3, 5));
    rect(0, GROUND, SW, 2, COL(0, 28, 31));

    int s = g.scroll >> 8;
    int first = s / TILE, shift = s % TILE;
    for (int i = 0; i <= SW / TILE + 1; i++) {
        int sx = i * TILE - shift;
        char t = tileAt(first + i);
        if (t == '^') spike(sx, GROUND - TILE, COL(31, 6, 10));
        else if (t == '#' || t == '=') {
            int h = (t == '#') ? 1 : 2;
            for (int k = 0; k < h; k++) {
                rect(sx, GROUND - (k + 1) * TILE, TILE, TILE, COL(6, 6, 14));
                rect(sx + 1, GROUND - (k + 1) * TILE + 1, TILE - 2, TILE - 2, COL(12, 12, 26));
            }
        }
    }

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

    int prog = ((g.scroll >> 8) * (SW - 16)) / (LEVEL_LEN * TILE);
    if (prog > SW - 16) prog = SW - 16;
    rect(8, 8, SW - 16, 4, COL(4, 4, 8));
    rect(8, 8, prog, 4, COL(0, 28, 12));
}

// ---------- menu ----------
static void drawMenuTop(void) {
    target = buf;
    for (int b = 0; b < 8; b++)
        rect(0, b * 24, SW, 24, COL(2 + b / 2, 1 + b / 3, 8 + b));
    const char *title = "DSIjump";
    int scale = 5;
    int x = (SW - textWidth(title, scale)) / 2;
    int y = 62;
    drawText(title, x + 3, y + 3, scale, COL(3, 2, 8));      // shadow
    drawText(title, x, y, scale, COL(31, 26, 2));
}

static void drawMenuBottom(int pressed) {
    target = subbuf;
    rect(0, 0, SW, SH, COL(2, 2, 6));
    rect(BTN_X - 3, BTN_Y - 3, BTN_W + 6, BTN_H + 6, COL(0, 28, 12));          // border
    rect(BTN_X, BTN_Y, BTN_W, BTN_H, pressed ? COL(0, 14, 6) : COL(0, 22, 9));  // fill
    const char *label = "PLAY";
    int scale = 3;
    int x = BTN_X + (BTN_W - textWidth(label, scale)) / 2;
    int y = BTN_Y + (BTN_H - 7 * scale) / 2;
    drawText(label, x, y, scale, COL(31, 31, 31));
    target = buf;
}

static void startGame(void) {
    resetRun();
    state = STATE_PLAY;
    ignoreJump = 1;                       // don't jump from the tap that pressed PLAY
    target = subbuf;
    rect(0, 0, SW, SH, COL(2, 2, 6));     // blank the bottom screen once
    target = buf;
    dmaCopy(subbuf, subGfx, sizeof(subbuf));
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

    resetRun();

    while (1) {
        scanKeys();
        u32 down = keysDown();
        u32 held = keysHeld();

        if (state == STATE_MENU) {
            touchPosition tp = {0};
            int inside = 0;
            if (held & KEY_TOUCH) {
                touchRead(&tp);
                inside = tp.px >= BTN_X && tp.px < BTN_X + BTN_W &&
                         tp.py >= BTN_Y && tp.py < BTN_Y + BTN_H;
            }

            if (((down & KEY_TOUCH) && inside) || (down & (KEY_A | KEY_START))) {
                startGame();
            } else {
                drawMenuTop();
                drawMenuBottom(inside);
                swiWaitForVBlank();
                dmaCopy(buf, VRAM_A, sizeof(buf));
                dmaCopy(subbuf, subGfx, sizeof(subbuf));
                continue;
            }
        }

        // ---- playing ----
        if (down & KEY_SELECT) {
            state = STATE_MENU;
            continue;
        }

        int jump = (held & (KEY_A | KEY_B | KEY_UP | KEY_X | KEY_TOUCH)) != 0;
        if (ignoreJump) {
            if (!jump) ignoreJump = 0;
            jump = 0;
        }

        update(jump);
        target = buf;
        drawGame();

        swiWaitForVBlank();
        dmaCopy(buf, VRAM_A, sizeof(buf));
    }
    return 0;
}
