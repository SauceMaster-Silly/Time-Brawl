// TIME BRAWL: drawing. Scenery first, then the fighters sorted by depth
// (whoever is lower on the screen is nearer, so drawn later), then the HUD.
#include <CHGame.h>
#include "config.h"
#include "Game.h"
#include "Render.h"
#include "Sprites.h"
#include "Net.h"
#include <stdio.h>
#include <string.h>

using namespace tb;

const uint16_t PALETTE[16] = {
    0x000,                                              // black
    0x325, 0x436, 0x547, 0xFD6, 0x889, 0x445, 0xAAB,    // the city (changed per era)
    0x223, 0xFB8, 0xFFF, 0xE23, 0xFC3, 0x37E, 0x5B4, 0xA3C,
};

void eraPalette(uint8_t stage) {
    const uint16_t *p = STAGES[stage].pal;
    for (uint8_t i = 0; i < 7; i++) pal::setFx(C_SKY + i, p[i]);
}

static int camX, shakeX, shakeY;
static inline int iabs(int v) { return v < 0 ? -v : v; }
// Small stand-ins for library drawing calls used only now and then (flash
// is nearly full, and these share code the game already has).
static void panel(int x, int y, int w, int h, uint8_t fill, uint8_t edge) {   // a box with a border
    gfx_fillRect(x, y, w, h, edge);
    gfx_fillRect(x + 1, y + 1, w - 2, h - 2, fill);
}
static void ring(int x, int y, int r, uint8_t c, uint8_t in) {                  // a filled circle with a rim
    gfx_fillCircle(x, y, r, c);
    if (r > 1) gfx_fillCircle(x, y, r - 1, in);
}
static void bigText(int x, int y, const char *s, uint8_t c, uint8_t shadow) {        // big letters with a shadow
    text35x2(x + 1, y + 1, s, shadow);
    text35x2(x, y, s, c);
}
static void centered(int y, const char *s, uint8_t c, bool big = false);

// ---------------------------------------------------------------------------
// Sprites: text-art roles (tools/sprites.py) coloured through a remap.
// (ox, oy): where the art's column 0, row 0 lands when facing right; a
// left-facing sprite is mirrored about column `mid`.

static void sprite(const uint8_t *spr, int x, int top, int mid, int8_t face, const uint8_t *remap,
                   bool flash, int sc) {
    int w = spr[0], h = spr[1], stride = (w + 1) >> 1;
    const uint8_t *row = spr + 2;
    for (int r = 0; r < h; r++, row += stride) {
        int py = top + r * sc;
        for (int c = 0; c < w; c++) {
            uint8_t role = (row[c >> 1] >> ((c & 1) * 4)) & 15;
            if (!role) continue;
            int px = face > 0 ? x + (c - mid) * sc : x + (mid - c) * sc - (sc - 1);
            uint8_t col = flash ? C_WHITE : remap[role];
            if (sc == 1) gfx_pixel(px, py, col);
            else gfx_fillRect(px, py, sc, sc, col);
        }
    }
}

// ---------------------------------------------------------------------------
// Fighters.

struct Look { const uint8_t *head; uint8_t main, accent, hair; uint8_t scale; };

static Look lookOf(const Fighter &f) {
    if (isPlayer(f)) {
        const CharDef &c = CHARS[f.kind];
        static const uint8_t *const HEADS[CH_COUNT] = { HEAD_SWORD, HEAD_CANE, HEAD_FISTS, HEAD_YOYO };
        return { HEADS[f.kind],
                 c.colour, c.accent, c.hair, 1 };
    }
    // Each enemy's look, by kind (E_GOON ... E_VILLAIN; the pterodactyl draws its own).
    static const Look LOOKS[E_TYPES] = {
        { HEAD_GOON, C_ENEMY, C_DARK, C_DARK, 1 },     // goon
        { HEAD_GOON, C_ENEMY, C_GOLD, C_DARK, 1 },     // wrench thrower
        { HEAD_CAVE, C_GOLD, C_DARK, C_DARK, 1 },      // caveman
        { HEAD_CAVE, C_GOLD, C_RED, C_DARK, 1 },       // rock thrower
        { HEAD_GOON, C_ENEMY, C_RED, C_DARK, 2 },      // stage 1 boss
        { HEAD_CAVE, C_GOLD, C_RED, C_WHITE, 2 },      // stage 2 boss
        { HEAD_GOON, C_ENEMY, C_DARK, C_DARK, 1 },     // (pterodactyl)
        { HEAD_PIRATE, C_WHITE, C_RED, C_DARK, 1 },    // pirate
        { HEAD_CAPTAIN, C_RED, C_GOLD, C_DARK, 2 },    // the captain
        { HEAD_KNIGHT, C_TRIM, C_RED, C_DARK, 1 },     // knight
        { HEAD_AXE, C_SKIN, C_RED, C_RED, 1 },         // axe man
        { HEAD_KING, C_ENEMY, C_GOLD, C_WHITE, 2 },    // the king
        { HEAD_HOOD, C_DARK, C_GOLD, C_DARK, 2 },      // the cloaked figure
    };
    return LOOKS[f.kind];
}

// A line `th` px thick.
static void thick(int x0, int y0, int x1, int y1, uint8_t c, int th) {
    for (int i = 0; i < th; i++) for (int j = 0; j < th; j++) gfx_line(x0 + i, y0 + j, x1 + i, y1 + j, c);
}

// The front arm and whatever is in its hand.
static bool hideWeapon;            // draw the arm without what's in its hand

static void armAndWeapon(const Fighter &f, int sx, int sy, const Look &L, int angle, bool attacking,
                         int lastAngle, bool flash) {
    int sc = L.scale;
    int face = f.face;
    int w = weaponOf(f);
    const Swing *sw = attacking ? swingOf(f) : nullptr;
    int armLen = 6;
    if (sw && (sw->flags & SW_THRUST) && f.t >= sw->wind) armLen = 8;
    if ((f.act == SPECIAL && isPlayer(f) && f.kind == CH_SWORD) || (f.act == SPECIAL && !isPlayer(f))) armLen = 8;
    int cx = cos256(angle) * face, cy = sin256(angle);
    int hx = sx + cx * armLen * sc / 64, hy = sy + cy * armLen * sc / 64;
    uint8_t arm = flash ? C_WHITE : L.main;
    thick(sx - 1, sy - 1, hx - 1, hy - 1, C_BLACK, 2 * sc + 2 - sc);
    thick(sx, sy, hx, hy, arm, 2 * sc - (sc > 1));

    int len = reachOf(f) - 11;                     // the weapon's own length
    if (sc > 1) len = len / 2;
    int tx = hx + cx * len * sc / 64, ty = hy + cy * len * sc / 64;
    switch (hideWeapon ? W_NONE : w) {
    case W_AXE:
        thick(hx, hy, tx, ty, C_DARK, sc + 1);
        ring(tx, ty, 3 * sc, C_BLACK, C_WHITE);
        gfx_line(tx, ty - 2 * sc, tx, ty + 2 * sc, C_TRIM);
        break;
    case W_SCEPTER:
        thick(hx, hy, tx, ty, C_GOLD, sc);
        ring(tx, ty, 2 * sc + 1, C_BLACK, C_GOLD);
        gfx_pixel(tx - 1, ty - 1, C_WHITE);
        break;
    case W_RAPIER:
    case W_SWORD:
        gfx_line(hx, hy + 1, tx, ty + 1, C_BLACK);
        gfx_line(hx, hy, tx, ty, C_WHITE);
        gfx_line(hx - cy * 2 / 64, hy + cx * face * 2 / 64, hx + cy * 2 / 64, hy - cx * face * 2 / 64, C_GOLD);
        break;
    case W_CANE:
        thick(hx, hy, tx, ty, C_BLACK, 2);
        gfx_pixel(tx, ty, C_GOLD);
        gfx_fillCircle(hx, hy, 2, C_GOLD);
        gfx_pixel(hx - 1, hy - 1, C_WHITE);
        break;
    case W_CLUB: {
        thick(hx - sc, hy - sc, tx - sc, ty - sc, C_BLACK, 2 + 2 * sc);
        thick(hx, hy, tx, ty, C_TRIM, 2 * sc);
        ring(tx, ty, 2 * sc + 1, C_BLACK, C_TRIM);
        break;
    }
    case W_CUTLASS: {
        // A curved blade: straight most of the way, bending back at the tip.
        int bx = hx + cx * len * sc * 3 / 4 / 64, by = hy + cy * len * sc * 3 / 4 / 64;
        int ux = -cy * face, uy = cx;                     // across the blade
        int qx = tx - ux * 2 * sc / 64, qy = ty - uy * 2 * sc / 64;
        thick(hx, hy + 1, bx, by + 1, C_BLACK, sc);
        thick(hx, hy, bx, by, C_WHITE, sc);
        thick(bx, by, qx, qy, C_WHITE, sc);
        gfx_line(hx - cy * 2 * sc / 64, hy + cx * face * 2 * sc / 64, hx + cy * 2 * sc / 64, hy - cx * face * 2 * sc / 64, C_GOLD);
        break;
    }
    case W_YOYO: {
        // The string, then the yo-yo; held out and spinning, it shows spokes.
        gfx_line(hx, hy, tx, ty, C_WHITE);
        ring(tx, ty, 3, C_BLACK, C_RED);
        bool holding = f.act == ATTACK && sw && (sw->flags & SW_HOLD) && f.t >= sw->wind;
        int a = (int)(f.t * 48);
        if (holding || f.act == AIRATK || f.act == SPECIAL) {
            gfx_line(tx - cos256(a) * 2 / 64, ty - sin256(a) * 2 / 64, tx + cos256(a) * 2 / 64, ty + sin256(a) * 2 / 64, C_WHITE);
            if (holding) for (int k = 0; k < 8; k++)
                gfx_pixel(tx + cos256((int16_t)(k * 32 + a)) * 5 / 64, ty + sin256((int16_t)(k * 32 + a)) * 5 / 64, (k & 1) ? C_WHITE : C_GOLD);
        } else gfx_pixel(tx, ty, C_WHITE);
        break;
    }
    default: break;
    }
    // The hand.
    gfx_fillRect(hx - sc, hy - sc, 2 * sc + 1, 2 * sc + 1, C_BLACK);
    gfx_fillRect(hx - sc + 1, hy - sc + 1, 2 * sc - 1, 2 * sc - 1, flash ? C_WHITE : (w == W_FIST && !isPlayer(f)) ? L.accent : C_SKIN);

    // The swing's trail: an arc of dots between last frame's angle and this one's.
    if (sw && f.t > sw->wind && f.t <= sw->wind + sw->active && angle != lastAngle && w != W_FIST && w != W_NONE) {
        int r = armLen + len;
        for (int k = 0; k <= 6; k++) {
            int a = lastAngle + (angle - lastAngle) * k / 6;
            int px = sx + cos256(a) * face * r * sc / 64, py = sy + sin256(a) * r * sc / 64;
            int qx = sx + cos256(a) * face * (r - 3) * sc / 64, qy = sy + sin256(a) * (r - 3) * sc / 64;
            gfx_line(qx, qy, px, py, k & 1 ? C_GOLD : C_WHITE);
        }
    }
}

static void drawPtero(const Fighter &f, uint32_t frame, int x, int gy, int z) {
    // The shadow shrinks the higher it flies: a warning of where it is.
    int sh = 6 - z / 12;
    if (sh < 2) sh = 2;
    gfx_fillEllipse(x, gy, sh, 1 + (sh > 4), C_DARK);
    if (f.act == DEAD && (frame & 2)) return;
    const uint8_t remap[8] = { 0, C_BLACK, C_NEAR, C_DARK, C_SKIN, C_WHITE, C_GOLD, C_DARK };
    const uint8_t *spr;
    if (f.act == DOWN || f.act == DEAD || f.act == GETUP) spr = SPR_PTERO_DOWN;
    else if (f.act == ATTACK && f.t >= 12 && f.t < 28) spr = SPR_PTERO_DIVE;
    else if (f.act == ATTACK && f.t >= 28 && f.t < 43) spr = SPR_PTERO_DIVE;    // sat on the ground, wings folded
    else spr = ((frame / 4) & 1) ? SPR_PTERO_UP : SPR_PTERO_DOWN;
    int w = spr[0], h = spr[1];
    sprite(spr, x, gy - z - h + 1, w / 2, f.face, remap, f.flash > 0, 1);
}

// Dizzy stars round the head.
static void stars(int x, int y, uint32_t frame) {
    for (int k = 0; k < 3; k++) {
        int a = (int)(frame * 12) + k * 85;
        int sx = x + cos256(a) * 7 / 64, sy = y + sin256(a) * 2 / 64;
        gfx_pixel(sx, sy, k ? C_GOLD : C_WHITE);
        gfx_pixel(sx - 1, sy, C_GOLD); gfx_pixel(sx + 1, sy, C_GOLD);
        gfx_pixel(sx, sy - 1, C_GOLD); gfx_pixel(sx, sy + 1, C_GOLD);
    }
}

// The brawler's arms: a boxing glove on each.
static void gloveArm(int sx, int sy, int face, int angle, int len, uint8_t main, bool flash) {
    int hx = sx + cos256(angle) * face * len / 64, hy = sy + sin256(angle) * len / 64;
    thick(sx - 1, sy - 1, hx - 1, hy - 1, C_BLACK, 3);
    thick(sx, sy, hx, hy, flash ? C_WHITE : main, 1);
    gfx_line(sx, sy + 1, hx, hy + 1, flash ? C_WHITE : C_SKIN);
    gfx_fillRect(hx - 2, hy - 2, 5, 5, C_BLACK);
    gfx_fillRect(hx - 1, hy - 1, 3, 3, C_WHITE);
    gfx_pixel(hx + face, hy - 1, C_RED);
}

static void drawFighter(const Fighter &f, uint32_t frame) {
    Look L = lookOf(f);
    int sc = L.scale;
    int x = (int)(f.x >> 4) - camX + shakeX;
    int gy = (int)(f.y >> 4) + shakeY;
    int z = (int)(f.z >> 4);
    if (!isPlayer(f) && f.kind == E_PTERO) { drawPtero(f, frame, x, gy, z); return; }
    // Shadow on the ground (smaller when up in the air).
    gfx_fillEllipse(x, gy, (z > 16 ? 4 : 6) * sc, 2 * sc, C_DARK);
    if (f.act == DEAD && (frame & 2)) return;
    if (isPlayer(f) && f.invuln && f.act != SPECIAL && f.act != DOWN && (frame & 2)) return;
    const uint8_t remap[8] = { 0, C_BLACK, L.main, C_DARK, C_SKIN, C_WHITE, L.accent, L.hair };
    bool flash = f.flash > 0;

    // Lying down, held overhead, or flying through the air: on its back.
    if (f.act == DOWN || f.act == DEAD || (!isPlayer(f) && (f.act == HELD || f.act == THROWN))) {
        sprite(BODY_DOWN, x, gy - (7 * sc) + 1 - z, 11, -f.face, remap, flash, sc);
        return;
    }
    const uint8_t *body = BODY_STAND;
    bool attacking = f.act == ATTACK || (f.act == AIRATK && isPlayer(f) && f.kind == CH_CANE);
    const Swing *sw = attacking ? swingOf(f) : nullptr;
    switch (f.act) {
    case WALK:    body = ((f.t / 5) & 1) ? BODY_WALK2 : BODY_WALK1; break;
    case JUMP:
    case AIRATK:
    case GETUP:   body = BODY_JUMP; break;
    case SPECIAL:
        if (isPlayer(f) && f.kind == CH_CANE) body = f.t < 14 ? BODY_STAND : BODY_WALK1;
        else if (isPlayer(f) && f.kind == CH_FISTS) body = f.z > 0 ? BODY_JUMP : BODY_WALK1;
        else body = BODY_WALK1;
        break;
    case ATTACK:  if (sw && (sw->flags & SW_THRUST) && f.t >= sw->wind) body = BODY_WALK1; break;
    default: break;
    }
    int bh = body[1];
    int top = gy - bh * sc + 1 - z;
    int lean = f.act == HURT ? -f.face : 0;
    int fsx = x + lean + f.face * 2 * sc, sy = top + 3 * sc;        // front shoulder
    int bsx = x + lean - f.face * 2 * sc;                           // back shoulder
    uint8_t w = weaponOf(f);

    // The brawler: work out both arms first (the back one goes behind the body).
    int fa = -28, fl = 5, ba = -44, bl = 4;
    if (w == W_GLOVE) {
        int ext = 6 + reachOf(f) - 11;
        if (f.act == ATTACK && sw) {
            bool on = f.t >= sw->wind && f.t <= sw->wind + sw->active + 1;
            if (f.combo == 2) { fa = f.angle; fl = 7; }
            else if (sw->flags & SW_OTHER) { ba = 0; bl = on ? ext : 6; }
            else { fa = 0; fl = on ? ext : 6; }
        } else if (f.act == AIRATK) { fa = 0; fl = ext; }
        else if (f.act == HELD) { fa = ba = -64; fl = bl = 6; }
        else if (f.act == SPECIAL) {
            if (f.t > 5 && f.t <= 25 && (f.t & 1)) { ba = f.angle; bl = ext; fa = -28; fl = 4; }
            else { fa = f.angle; fl = (f.t <= 25) ? ext : 7; }
        } else if (f.act == HURT) { fa = ba = 200; }
        if (bl <= 5) gloveArm(bsx, sy, f.face, ba, bl, L.main, flash);
    }

    sprite(body, x + lean, top, 6, f.face, remap, flash, sc);
    const uint8_t *head = L.head;
    int hh = head[1];
    sprite(head, x + lean + f.face * sc, top - (hh - 1) * sc, 4, f.face, remap, flash, sc);
    if (f.act == STUN) stars(x + lean + f.face * sc, top - (hh - 1) * sc - 2, frame);
    if (isPlayer(f) && f.kind == CH_YOYO) {
        // The propeller: faster in the air.
        int px = x + lean + f.face * sc, py = top - (hh - 1) * sc - 1;
        int spin = (f.z > 0 || f.act == SPECIAL) ? 64 : 12;
        int half = 1 + iabs(cos256((int16_t)(frame * spin))) * 4 / 64;
        gfx_pixel(px, py, C_BLACK);
        gfx_hline(px - half, py - 1, half * 2 + 1, C_RED);
    }

    if (w == W_GLOVE) {
        if (bl > 5) gloveArm(bsx, sy, f.face, ba, bl, L.main, flash);
        gloveArm(fsx, sy, f.face, fa, fl, L.main, flash);
        return;
    }

    // The cane's special: toss it up, catch it in the other hand, spin.
    if (f.act == SPECIAL && isPlayer(f) && f.kind == CH_CANE) {
        hideWeapon = true;
        if (f.t < 14) {
            armAndWeapon(f, fsx, sy, L, -40, false, -40, flash);
            hideWeapon = false;
            int u = f.t * 128 / 14;                              // 0..128: half a turn of sine
            int cx = fsx + f.face * (4 - 10 * f.t / 14), cy = sy - 4 - sin256((int16_t)u) * 24 / 64;
            int a = f.t * 40;
            int dx = cos256(a) * 6 / 64, dy = sin256(a) * 6 / 64;
            thick(cx - dx, cy - dy, cx + dx, cy + dy, C_BLACK, 2);
            gfx_fillCircle(cx - dx, cy - dy, 2, C_GOLD);
            return;
        }
        armAndWeapon(f, fsx, sy, L, 70, false, 70, flash);
        hideWeapon = false;
        // The other hand has it now; a ring of swing marks while it spins.
        armAndWeapon(f, bsx, sy, L, f.angle, false, f.lastAngle, flash);
        if (f.t < 46) {
            int r = reachOf(f) - 2;
            for (int k = 0; k < 8; k++) {
                int a = f.angle + k * 32;
                gfx_pixel(x + cos256(a) * r / 64, sy + sin256(a) * r / 3 / 64, (k + f.t) & 1 ? C_WHITE : C_GOLD);
            }
        }
        return;
    }

    // The arm: hanging when idle; a cane leans on the ground, a sword points ahead.
    int angle = 70, last = 70;
    if (w == W_SWORD) angle = last = 30;
    if (w == W_CANE) angle = last = 56;
    if (w == W_RAPIER) angle = last = -16;          // en garde
    if (attacking || (f.act == SPECIAL) || (f.act == AIRATK)) { angle = f.angle; last = f.lastAngle; }
    if (f.act == HURT || f.act == STUN) angle = last = 200;
    if (f.act == JUMP && w == W_SWORD) angle = last = 220;
    armAndWeapon(f, fsx, sy, L, angle, attacking, last, flash);
}

// ---------------------------------------------------------------------------
// Scenery. Everything scrolls with camX; far layers slower.

static uint16_t hash(int v) { uint32_t h = (uint32_t)v * 2654435761u; return (uint16_t)(h >> 16); }

static void cityScene(uint32_t f) {
    gfx_fillRect(0, 12, 128, 60, C_SKY);
    // A dusk band near the horizon.
    gfx_dither(0, 40, 128, 26, C_FAR, 0);
    // The far skyline (1/4 speed).
    int off = camX / 4;
    for (int i = off / 14 - 1; i <= off / 14 + 10; i++) {
        uint16_t h = hash(i);
        int bx = i * 14 - off, bh = 18 + (h & 15), bw = 12 + ((h >> 4) & 3);
        gfx_fillRect(bx, 66 - bh, bw, bh, C_FAR);
        if (h & 0x100) gfx_pixel(bx + 3, 66 - bh + 4, C_GLOW);
        if (h & 0x200) gfx_pixel(bx + 7, 66 - bh + 8, C_GLOW);
    }
    // Near buildings with windows (1/2 speed).
    off = camX / 2;
    for (int i = off / 40 - 1; i <= off / 40 + 4; i++) {
        uint16_t h = hash(i + 99);
        int bx = i * 40 - off, bh = 30 + (h & 7) * 2, bw = 34;
        gfx_fillRect(bx, 66 - bh, bw, bh, C_NEAR);
        gfx_hline(bx, 66 - bh, bw, C_FAR);
        for (int wy = 66 - bh + 4; wy < 60; wy += 7)
            for (int wx = bx + 3; wx < bx + bw - 3; wx += 6) {
                bool lit = hash(wx + off + wy * 7 + i) & 3;
                gfx_fillRect(wx, wy, 3, 4, lit ? C_GLOW : C_FAR);
            }
    }
    // Cars on the street behind, one each way.
    for (int k = 0; k < 2; k++) {
        int cx = (int)((k ? 4000 - f : f * 2) + k * 90 - camX / 2 + 4000) % 200 - 36;
        uint8_t c = k ? C_P1 : C_RED;
        gfx_fillRect(cx, 59, 20, 5, c);
        gfx_fillRect(cx + 5, 55, 10, 4, c);
        gfx_hline(cx + 3, 64, 14, C_BLACK);
    }
    // Sidewalk, curb and street (full speed).
    gfx_fillRect(0, 66, 128, 15, C_FLOOR);
    for (int sx = -(camX % 16); sx < 128; sx += 16) gfx_vline(sx, 66, 15, C_TRIM);
    gfx_hline(0, 66, 128, C_TRIM);
    gfx_fillRect(0, 81, 128, 2, C_TRIM);
    gfx_fillRect(0, 83, 128, 45, C_FLOOR2);
    for (int sx = -(camX % 24); sx < 128; sx += 24) gfx_fillRect(sx, 103, 12, 2, C_GLOW);
}

// A filled trapezoid, centred on x: w0 wide-ish at the top, w1 at the bottom (half widths).
static void trap(int x, int y, int h, int w0, int w1, uint8_t c) {
    for (int k = 0; k < h; k++) {
        int w = w0 + (w1 - w0) * k / h;
        gfx_hline(x - w, y + k, 2 * w + 1, c);
    }
}

static void jungleScene(uint32_t f) {
    gfx_fillRect(0, 12, 128, 60, C_SKY);
    gfx_dither(0, 12, 128, 14, C_GLOW, 0);
    // Volcanoes (1/4 speed), puffing.
    int off = camX / 4;
    for (int i = off / 70 - 1; i <= off / 70 + 2; i++) {
        int vx = i * 70 - off + 30, peak = 26 + (hash(i) & 7);
        trap(vx, peak, 66 - peak, 6, 34, C_FAR);
        gfx_fillRect(vx - 5, peak, 11, 2, C_GLOW);
        int puff = (int)((f / 6 + i * 3) % 12);
        gfx_fillCircle(vx + puff / 3, peak - 3 - puff, 2 + puff / 4, C_DARK);
    }
    // Jungle trees (1/2 speed).
    off = camX / 2;
    // Palm trees (1/2 speed), spaced so the volcanoes show between them.
    for (int i = off / 44 - 1; i <= off / 44 + 4; i++) {
        uint16_t h = hash(i + 7);
        int tx = i * 44 - off + (h & 7), th = 14 + (h & 7);
        gfx_fillRect(tx + 3, 66 - th, 2, th, C_TRIM);
        gfx_line(tx + 4, 66 - th, tx - 5, 66 - th + 4, C_NEAR);
        gfx_line(tx + 4, 66 - th, tx + 13, 66 - th + 4, C_NEAR);
        gfx_line(tx + 4, 66 - th + 1, tx - 4, 66 - th + 5, C_NEAR);
        gfx_line(tx + 4, 66 - th + 1, tx + 12, 66 - th + 5, C_NEAR);
        gfx_fillCircle(tx + 4, 66 - th, 3, C_NEAR);
        // Ferns along the ground.
        gfx_fillEllipse(tx + 22, 64, 8, 3, C_NEAR);
    }
    // The ground (full speed).
    gfx_fillRect(0, 66, 128, 62, C_FLOOR);
    gfx_hline(0, 66, 128, C_NEAR);
    gfx_dither(0, 67, 128, 4, C_NEAR, 0);
    for (int i = camX / 30 - 1; i <= camX / 30 + 5; i++) {
        uint16_t h = hash(i + 31);
        int rx = i * 30 - camX + (h & 15), ry = 76 + ((h >> 4) & 31) % 48;
        gfx_fillEllipse(rx, ry, 5 + (h >> 13), 2, C_FLOOR2);
        if (h & 0x400) { gfx_fillEllipse(rx + 6, ry + 1, 3, 2, C_TRIM); gfx_pixel(rx + 5, ry, C_FLOOR); }
    }
}

// The pirate ship: sky, the sea, sails and masts, the rail, the deck.
static void shipScene(uint32_t f) {
    gfx_fillRect(0, 12, 128, 34, C_SKY);
    // Clouds (1/8 speed).
    int off = camX / 8;
    for (int i = off / 50 - 1; i <= off / 50 + 3; i++) {
        int cx = i * 50 - off + (hash(i) & 15), cy = 18 + (hash(i) >> 12);
        gfx_fillEllipse(cx, cy, 9, 3, C_NEAR);
        gfx_fillEllipse(cx + 6, cy - 2, 5, 3, C_NEAR);
    }
    // The sea (1/4 speed), with glints that drift.
    gfx_fillRect(0, 46, 128, 22, C_FAR);              // down behind the rail's posts too
    off = camX / 4;
    for (int i = 0; i < 12; i++) {
        int wx = (int)((hash(i + 50) & 127) - off + (int)(f / 4)) & 127;
        gfx_hline(wx, 48 + (i * 5) % 11, 4, (i & 1) ? C_GLOW : C_WHITE);
    }
    // Now and then a dolphin leaps out of the sea.
    int dp = (int)(f % 150);
    if (dp < 36) {
        int dx = (int)(hash(f / 150) & 63) + 24 + dp, dy = 54 - dp * (36 - dp) / 22;
        gfx_fillEllipse(dx, dy, 5, 2, C_DARK);
        gfx_vline(dx - 1, dy - 4, 2, C_DARK);               // the fin
        gfx_fillRect(dx + (dp < 18 ? -7 : 5), dy + (dp < 18 ? 1 : -2), 3, 2, C_DARK);   // the tail
        gfx_pixel(dx + (dp < 18 ? 3 : -3), dy - 1, C_WHITE);
    }
    // Masts and sails, standing on the deck (full speed).
    for (int i = camX / 112 - 1; i <= camX / 112 + 2; i++) {
        int mx = i * 112 - camX + 70;
        gfx_fillRect(mx - 2, 12, 4, 58, C_TRIM);
        gfx_fillRect(mx - 22, 16, 44, 3, C_TRIM);           // the yard
        gfx_fillRect(mx - 20, 19, 40, 22, C_NEAR);          // the sail
        gfx_fillRect(mx - 20, 38, 40, 3, C_FLOOR2);
        gfx_vline(mx - 20, 19, 22, C_FLOOR2); gfx_vline(mx + 19, 19, 22, C_FLOOR2);
        // A skull and crossbones, drawn plainly.
        gfx_fillCircle(mx, 27, 3, C_BLACK);
        gfx_line(mx - 5, 31, mx + 5, 36, C_BLACK); gfx_line(mx + 5, 31, mx - 5, 36, C_BLACK);
        gfx_pixel(mx - 1, 27, C_NEAR); gfx_pixel(mx + 1, 27, C_NEAR);
    }
    // The rail, with cannons along it.
    gfx_fillRect(0, 58, 128, 3, C_TRIM);
    for (int sx = -(camX % 12); sx < 128; sx += 12) gfx_fillRect(sx, 61, 2, 6, C_TRIM);
    gfx_fillRect(0, 66, 128, 2, C_TRIM);
    for (int i = camX / 64 - 1; i <= camX / 64 + 2; i++) {
        int cx = i * 64 - camX + 30;
        gfx_fillRect(cx - 5, 60, 10, 5, C_BLACK);
        gfx_fillRect(cx + 5, 61, 3, 3, C_BLACK);
        gfx_fillCircle(cx - 3, 66, 2, C_FLOOR2);
        gfx_fillCircle(cx + 3, 66, 2, C_FLOOR2);
    }
    // The deck: planks, their seams staggered.
    gfx_fillRect(0, 68, 128, 60, C_FLOOR);
    for (int y = 68, row = 0; y < 128; y += 8, row++) {
        gfx_hline(0, y, 128, C_FLOOR2);
        int stag = (row & 1) * 20;
        for (int sx = -((camX + stag) % 40); sx < 128; sx += 40) gfx_vline(sx, y, 8, C_FLOOR2);
    }
}

// The cannon: a marker blinking on the deck (faster near the end), then
// the ball dropping, then the smoke.
static void portalAt(int x, int y, int grow, bool dark, uint32_t f);
static void drawCannon(uint32_t f) {
    const Cannon &c = S.cannon;
    if (c.state == CN_WAIT) return;
    int x = (int)(c.x >> 4) - camX + shakeX, y = (int)(c.y >> 4) + shakeY;
    if (c.state == CN_WARN) {
        int left = c.warn - c.t;
        int period = left > 60 ? 8 : left > 30 ? 4 : 2;
        bool on = (c.t / period) & 1;
        if (STAGES[S.stage].scene == 3) portalAt(x, y - 40, 8, true, f);     // the figure's portal, over you
        gfx_fillEllipse(x, y, 14, 5, on ? C_RED : C_BLACK);
        gfx_fillEllipse(x, y, 12, 4, C_FLOOR);
        gfx_fillEllipse(x, y, 7, 2, on ? C_BLACK : C_RED);
        if (on) text35(x - 1, y - 14, "!", C_RED);
    } else if (c.state == CN_FALL) {
        int z = (int)(c.z >> 4);
        gfx_fillEllipse(x, y, 4 + (90 - z) / 12, 2, C_DARK);
        gfx_fillCircle(x, y - z, 4, STAGES[S.stage].scene == 3 ? C_TRIM : C_BLACK);   // a ball, or the figure's rock
        gfx_pixel(x - 1, y - z - 2, C_WHITE);
    } else {
        int r = 6 + c.t;
        gfx_fillEllipse(x, y - 4, r, r / 2, c.t < 4 ? C_WHITE : c.t < 8 ? C_GLOW : C_DARK);
    }
}

// The castle: stone walls, tall windows on the night, banners and torches,
// a chequered floor with the red carpet down it.
static void castleScene(uint32_t f) {
    gfx_fillRect(0, 12, 128, 56, C_FAR);
    for (int y = 16; y < 66; y += 6) {
        gfx_hline(0, y, 128, C_SKY);
        for (int x = ((y / 6) & 1) * 8 - (camX / 2) % 16; x < 128; x += 16) gfx_vline(x, y, 6, C_SKY);
    }
    int off = camX / 2;
    for (int i = off / 64 - 1; i <= off / 64 + 2; i++) {
        int wx = i * 64 - off + 20;
        // A window, its arch, and stars.
        panel(wx, 20, 14, 34, C_SKY, C_BLACK);
        gfx_pixel(wx + 4, 22, C_WHITE); gfx_pixel(wx + 9, 30, C_WHITE); gfx_pixel(wx + 6, 40, C_GLOW);
        gfx_vline(wx + 7, 18, 35, C_BLACK);
        // A banner, then a torch.
        int bx = wx + 32;
        gfx_fillRect(bx, 18, 12, 28, C_NEAR);
        gfx_fillRect(bx + 4, 46, 4, 3, C_NEAR);
        gfx_fillRect(bx + 4, 26, 4, 4, C_GLOW);
        int tx = wx + 52;
        gfx_fillRect(tx, 40, 3, 8, C_BLACK);
        gfx_fillCircle(tx + 1, 37 - (int)((f / 3 + i) & 1), 2, C_GLOW);
        gfx_pixel(tx + 1, 35, C_WHITE);
    }
    // The floor: chequered stone, the carpet down the middle.
    gfx_fillRect(0, 66, 128, 62, C_FLOOR);
    for (int y = 66, row = 0; y < 128; y += 8, row++)
        for (int x = -(camX % 32) + (row & 1) * 16; x < 128; x += 32) gfx_fillRect(x, y, 16, 8, C_FLOOR2);
    gfx_fillRect(0, 90, 128, 14, C_NEAR);
    gfx_hline(0, 90, 128, C_GLOW); gfx_hline(0, 103, 128, C_GLOW);
    gfx_fillRect(0, 64, 128, 3, C_TRIM);
}

// The black and yellow portal (the castle's ending), or the time portal.
static void portalAt(int x, int y, int grow, bool dark, uint32_t f) {
    static const uint8_t TIME[4] = { C_WHITE, C_P1, C_ENEMY, C_P2 }, DARK[4] = { C_BLACK, C_GOLD, C_DARK, C_GOLD };
    const uint8_t *ring = dark ? DARK : TIME;
    for (int k = 5; k >= 0; k--) {
        int rx = (k + 1) * grow / 6 + 2, ry = rx * 3 / 2;
        gfx_fillEllipse(x, y, rx, ry, ring[(k + f / 3) & 3]);
    }
}

// Wrap a line at 29 letters, on a space.
static void say(int x, int y, const char *s, uint8_t c) {
    char line[32];
    while (*s) {
        int n = (int)strlen(s);
        if (n > 29) { n = 29; while (n > 0 && s[n] != ' ') n--; }
        memcpy(line, s, (size_t)n); line[n] = 0;
        text35(x, y, line, c);
        y += 7; s += n;
        while (*s == ' ') s++;
    }
}

// The castle's ending, drawn from the clock (the same on every console).
static void drawEnding(uint32_t f, int t) {
    const int KX = 84, KY = 96, PX = 108, PY = 80;
    // The portal.
    int grow = t < CS_PORTAL ? 0 : t < CS_PORTAL + 20 ? t - CS_PORTAL : t < CS_GONE ? 20 : 20 - (t - CS_GONE);
    if (grow > 0) portalAt(PX + shakeX, PY + shakeY, grow, true, f);
    // The king: en garde, until he's struck down.
    Fighter k = {};
    k.alive = true; k.kind = E_BOSS4; k.face = -1; k.grab = -1;
    k.x = (int32_t)(camX + KX) * 16; k.y = KY * 16;
    if (t >= CS_STRIKE + 3) { k.act = DOWN; k.face = 1; }
    if (t >= CS_STRIKE && t < CS_STRIKE + 3) k.flash = 2;
    drawFighter(k, f);
    // The cloaked figure.
    int vx = -1, face = -1, walking = 0;
    if (t >= CS_WALK && t < CS_STRIKE - 6) { vx = PX - (PX - KX - 16) * (t - CS_WALK) / (CS_STRIKE - 6 - CS_WALK); walking = 1; }
    else if (t >= CS_STRIKE - 6 && t < CS_TURN) vx = KX + 16;
    else if (t >= CS_TURN && t < CS_HIT) vx = KX + 16 - (KX + 16 - 52) * (t - CS_TURN) / (CS_HIT - CS_TURN);
    else if (t >= CS_HIT && t < CS_LEAVE) vx = 52;
    else if (t >= CS_LEAVE && t < CS_FOLLOW) { vx = 52 + (PX - 52) * (t - CS_LEAVE) / (CS_FOLLOW - CS_LEAVE); face = 1; walking = 1; }
    if (vx >= 0) {
        Fighter v = {};
        v.alive = true; v.kind = E_VILLAIN; v.face = (int8_t)face; v.grab = -1;
        v.x = (int32_t)(camX + vx) * 16; v.y = KY * 16;
        v.act = walking ? WALK : IDLE; v.t = (uint8_t)t;
        drawFighter(v, f);
        // Its strikes: a dark slash, gold-edged.
        int hit = (t >= CS_STRIKE - 2 && t < CS_STRIKE + 4) ? KX : (t >= CS_HIT - 2 && t < CS_HIT + 4) ? 40 : -1;
        if (hit >= 0) thick(hit - 8, KY - 30, hit + 8, KY - 10, C_GOLD, 2);
    }
    // Your hero has words for it.
    if (t >= CS_TALK && t < CS_LEAVE) {
        static const char *const LINES[CH_COUNT] = {
            "HEY! LET'S HAVE A REAL FIGHT ONE ON ONE!",
            "HUH? REVEAL YOURSELF!",
            "YOU WOULDN'T WIN IN A FAIR FIGHT, COWARD!",
            "WHAT ARE YOU DOING HERE PUNK?",
        };
        panel(2, 104, 124, 22, C_BLACK, CHARS[S.p.kind].colour);
        say(6, 108, LINES[S.p.kind], C_WHITE);
    }
}

// ---------------------------------------------------------------------------
// The HUD.

static void num(char *b, uint32_t v, int digits) {
    b[digits] = 0;
    for (int i = digits - 1; i >= 0; i--) { b[i] = '0' + v % 10; v /= 10; }
}

static void hud(uint32_t f) {
    gfx_fillRect(0, 0, 128, 12, C_BLACK);
    const Fighter &p = S.p;
    const CharDef &c = CHARS[p.kind];
    char tag[3] = { (char)('1' + S.me), 'P', 0 };
    text35(2, 1, tag, C_GOLD);
    text35(11, 1, c.name, c.colour);
    // Health: a bar of the character's colour over red.
    int w = p.hpMax * 2;
    gfx_fillRect(2, 7, w + 2, 4, C_DARK);
    gfx_fillRect(3, 8, w, 2, C_BLACK);
    gfx_fillRect(3, 8, p.hp * 2, 2, p.hp * 4 <= p.hpMax && (f & 4) ? C_WHITE : C_RED);
    // Lives.
    char b[12];
    b[0] = 'x'; b[1] = '0' + S.lives; b[2] = 0;
    text35(70, 1, b, C_WHITE);   // lives
    // The special bar: flashing gold when full. The brawler's throw needs
    // 3/4 of it (the tick mark).
    text35(44, 1, "SP", p.meter >= METER_FULL && (f & 8) ? C_GOLD : C_WHITE);
    gfx_fillRect(44, 7, 22, 4, C_DARK);
    gfx_fillRect(45, 8, p.meter * 20 / METER_FULL, 2, p.meter >= METER_FULL ? ((f & 4) ? C_GOLD : C_WHITE) :
                 (p.kind == CH_FISTS && p.meter >= METER_THROW) ? C_GOLD : C_P1);
    if (p.kind == CH_FISTS) gfx_vline(45 + 15, 6, 6, C_WHITE);
    // Score.
    num(b, S.score, 6);
    text35(126 - text35Width(b), 1, b, C_WHITE);
    text35(126 - text35Width(STAGES[S.stage].title), 7, STAGES[S.stage].title, C_FLOOR);
    // The boss's health, at the bottom.
    if (S.bossIdx != 0xFF) {
        const Fighter &e = S.e[S.bossIdx];
        gfx_fillRect(0, 121, 128, 7, C_BLACK);
        text35(2, 122, "BOSS", C_RED);
        int bw = 100 * (e.hp > 0 ? e.hp : 0) / e.hpMax;
        gfx_fillRect(20, 123, 102, 3, C_DARK);
        gfx_fillRect(21, 123, bw, 3, C_RED);
    }
}

// ---------------------------------------------------------------------------
// Play.

static void drawShot(const Shot &s, uint32_t f) {
    int x = (int)(s.x >> 4) - camX + shakeX, gy = (int)(s.y >> 4) + shakeY, y = gy - (int)(s.z >> 4);
    gfx_fillEllipse(x, gy, 3, 1, C_DARK);
    if (s.rock) {
        gfx_fillCircle(x, y, 3, C_BLACK);
        gfx_fillCircle(x, y, 2, C_TRIM);
        gfx_pixel(x - 1, y - 1, C_FLOOR);
    } else {
        // A spinning wrench.
        int a = (int)(f * 40 + s.t * 0);
        int dx = cos256(a) * 4 / 64, dy = sin256(a) * 4 / 64;
        thick(x - dx, y - dy, x + dx, y + dy, C_WHITE, 2);
        gfx_pixel(x + dx, y + dy, C_BLACK);
    }
}

static void drawSpark(const Spark &s) {
    int x = s.x - camX + shakeX, y = s.y + shakeY;
    int r = (9 - s.t) + (s.big ? 3 : 1);
    uint8_t c = s.t & 2 ? C_WHITE : C_GOLD;
    gfx_line(x - r, y, x + r, y, c);
    gfx_line(x, y - r, x, y + r, c);
    if (s.t > 5) gfx_fillRect(x - 1, y - 1, 3, 3, C_WHITE);
}

// The crystals that end the later stages: a red diamond, a yellow orb.
static void drawCrystal(int x, int y, uint8_t kind, uint32_t f) {
    if (kind == 1) {
        trap(x, y - 7, 7, 0, 5, C_RED);
        trap(x, y, 8, 5, 0, C_RED);
        gfx_line(x - 2, y - 2, x, y - 5, C_WHITE);              // the shine
        gfx_hline(x - 3, y, 7, C_DARK);
    } else {
        ring(x, y, 6, C_BLACK, C_GOLD);
        gfx_fillCircle(x - 2, y - 2, 1, C_WHITE);
        gfx_pixel(x + 2, y + 2, C_SKIN);
    }
    // Twinkles round it.
    int a = (int)(f * 9);
    int sx = x + cos256((int16_t)a) * 9 / 64, sy = y + sin256((int16_t)a) * 6 / 64;
    if (f & 4) { gfx_hline(sx - 1, sy, 3, C_GOLD); gfx_vline(sx, sy - 1, 3, C_GOLD); }
    gfx_pixel(sx, sy, C_WHITE);
}

static void drawPortal(uint32_t f) {
    if (!S.outro || S.timer < 50) return;
    uint8_t kind = STAGES[S.stage].crystal;
    if (kind == 3) return;                                   // (the castle's ending draws its own)
    if (kind) {
        if (S.outro != 1) return;                            // the hero has it now
        int drop = S.timer < 66 ? (66 - S.timer) * 4 : 0;   // it falls in from above
        int bob = sin256((int16_t)(f * 8)) * 2 / 64;
        int x = portalX - camX + shakeX, y = portalY - 16 + shakeY - drop + bob;
        gfx_fillEllipse(portalX - camX, portalY, 5, 2, C_DARK);
        drawCrystal(x, y, kind, f);
        return;
    }
    int grow = S.timer - 50;
    if (grow > 20) grow = 20;
    portalAt(portalX - camX + shakeX, portalY - 14 + shakeY, grow, false, f);
}

static void playfield(uint32_t f) {
    camX = S.camX;
    shakeX = S.shake ? ((S.shake & 1) ? 2 : -2) : 0;
    shakeY = S.shake ? ((S.shake & 2) ? 1 : -1) : 0;
    switch (STAGES[S.stage].scene) {
    case 0:  cityScene(f); break;
    case 1:  jungleScene(f); break;
    case 2:  shipScene(f); break;
    default: castleScene(f); break;
    }
    drawPortal(f);
    if (S.cannon.state == CN_WARN) drawCannon(f);
    // Everyone, back to front.
    const Fighter *order[MAXE + 1 + MAXP];
    uint8_t n = 0;
    if (!S.out) order[n++] = &S.p;
    for (uint8_t k = 0; k < MAXP; k++)
        if (k != S.me && S.matePresent[k] && !S.mateOut[k] && S.mate[k].alive) order[n++] = &S.mate[k];
    for (uint8_t i = 0; i < MAXE; i++) if (S.e[i].alive) order[n++] = &S.e[i];
    for (uint8_t i = 1; i < n; i++)
        for (uint8_t j = i; j > 0 && order[j]->y + (order[j]->act == HELD ? 8 : 0) < order[j - 1]->y + (order[j - 1]->act == HELD ? 8 : 0); j--) {
            const Fighter *t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    uint8_t kind = STAGES[S.stage].crystal;
    bool gone = (S.outro == 2 && (!kind || S.timer >= 244))    // into the portal, or warped out
             || (S.outro == 3 && S.timer >= CS_GONE);          // after the cloaked figure
    if (S.outro == 3) drawEnding(f, S.timer);
    else if (S.bossIdx != 0xFF && S.e[S.bossIdx].kind == E_VILLAIN) drawEnding(f, CS_GONE - 1);   // the fight: the king down, the portal open
    for (uint8_t i = 0; i < n; i++) {
        if (gone && isPlayer(*order[i])) continue;
        drawFighter(*order[i], f);
        if (isMate(*order[i])) {
            // Whose hero: 2P, 3P, 4P over the head, in the hero's colour.
            const Fighter &m = *order[i];
            char tag[3] = { (char)('1' + mateSlot(m)), 'P', 0 };
            int mx = (int)(m.x >> 4) - camX + shakeX, my = (int)(m.y >> 4) - (int)(m.z >> 4) - 34 + shakeY;
            text35(mx - 3, my, tag, CHARS[m.kind].colour);
        }
    }
    if (kind && kind < 3 && S.outro == 2) {
        // Holding the crystal up, then the warp: a beam of light.
        int x = (int)(S.p.x >> 4) - camX, gy = (int)(S.p.y >> 4);
        if (S.timer < 244) drawCrystal(x, gy - 36 - (S.timer < 206 ? 206 - S.timer : 0), kind, f);
        if (S.timer >= 228) {
            int w = S.timer < 240 ? (S.timer - 228) / 2 + 1 : 8 - (S.timer - 240) / 3;
            if (w > 0) {
                gfx_fillRect(x - w, 12, w * 2 + 1, gy - 12, (f & 2) ? C_WHITE : (kind == 1 ? C_RED : C_GOLD));
                gfx_fillRect(x - w / 2, 12, w + 1, gy - 12, C_WHITE);
            }
        }
    }
    for (uint8_t i = 0; i < MAXS; i++) if (S.s[i].alive) drawShot(S.s[i], f);
    if (S.cannon.state == CN_FALL || S.cannon.state == CN_BOOM) drawCannon(f);
    for (uint8_t i = 0; i < MAXFX; i++) if (S.fx[i].t) drawSpark(S.fx[i]);
}

void renderPlay(uint32_t f) {
    playfield(f);
    hud(f);
    if (net::weak() && (f & 16)) {
        panel(24, 14, 80, 9, C_BLACK, C_BLACK);
        centered(16, "SIGNAL WEAK...", C_RED);
    }
    if (S.out) {
        panel(14, 50, 100, 20, C_BLACK, C_BLACK);
        centered(54, "OUT OF LIVES!", C_RED);
        centered(62, "BACK NEXT STAGE", C_WHITE);
    }
    if (S.goTimer && (S.goTimer / 8) & 1) {
        bigText(88, 34, "GO>", C_GOLD, C_BLACK);
    }
    if (S.screen == PLAY && S.timer < 40 && !S.outro) {
        int w = text35x2Width("FIGHT!");
        bigText(64 - w / 2, 40, "FIGHT!", C_GOLD, C_BLACK);
    }
    if (S.outro && S.outro < 3 && S.timer < 200) {
        int w = text35x2Width("STAGE CLEAR!");
        if (S.timer > 4) bigText(64 - w / 2, 30, "STAGE CLEAR!", (f & 4) ? C_GOLD : C_WHITE, C_BLACK);
    }
    if (S.outro == 2 && S.timer > (STAGES[S.stage].crystal ? 250 : 212)) gfx_clear(C_WHITE);
}

void renderPause() {
    panel(34, 52, 60, 22, C_BLACK, C_GOLD);
    centered(56, "PAUSED", C_WHITE, true);
    text35(39, 68, "B: QUIT", C_FLOOR);
}

// ---------------------------------------------------------------------------
// Screens.

static void centered(int y, const char *s, uint8_t c, bool big) {
    if (big) bigText(64 - text35x2Width(s) / 2, y, s, c, C_BLACK);
    else text35(64 - text35Width(s) / 2, y, s, c);
}

void renderTitle(uint32_t f) {
    camX = (int)(f / 2) % 2000;
    shakeX = shakeY = 0;
    cityScene(f);
    gfx_fillRect(0, 0, 128, 12, C_BLACK);
    // The heroes run across.
    static const uint8_t ROW[CH_COUNT] = { 110, 100, 118, 106 };
    for (uint8_t k = 0; k < CH_COUNT; k++) {
        Fighter &a = S.p;
        memset(&a, 0, sizeof a);
        a.alive = true; a.act = WALK; a.t = (uint8_t)f; a.face = 1; a.kind = k; a.y = ROW[k] * 16;
        a.x = (int32_t)(camX + ((f / 2) % 200) - 20 - k * 18) * 16;
        drawFighter(a, f);
    }
    // The title.
    panel(10, 17, 108, 42, C_BLACK, C_GOLD);
    bigText(64 - text35x2Width("TIME") / 2, 22, "TIME", C_GOLD, C_RED);
    bigText(64 - text35x2Width("BRAWL") / 2, 35, "BRAWL", C_WHITE, C_P1);
    if ((f / 15) & 1) centered(1, "A: SOLO   B: MULTIPLAYER", C_WHITE);
    text35(2, 122, "v" TB_VERSION, C_WHITE);
}

void renderCharSel(uint8_t sel, uint32_t f) {
    gfx_clear(C_BLACK);
    centered(3, "CHOOSE YOUR HERO", C_GOLD);
    static const char *const STAT[4] = { "HP", "DM", "RG", "SP" };
    for (uint8_t i = 0; i < CH_COUNT; i++) {
        const CharDef &c = CHARS[i];
        int px = 1 + i * 32;
        bool on = i == sel;
        panel(px, 12, 30, 104, on ? C_DARK : C_BLACK, on ? C_GOLD : C_DARK);
        // The hero, showing off the combo when chosen.
        Fighter &a = S.p;
        memset(&a, 0, sizeof a);
        a.alive = true; a.kind = i; a.face = 1; a.grab = -1;
        a.x = (int32_t)(px + 14) * 16; a.y = 64 * 16;
        if (on && f % 30 < 14) { a.act = ATTACK; a.t = (uint8_t)(f % 30); a.combo = (uint8_t)((f / 30) % 3); poseSwing(a); }
        camX = 0; shakeX = shakeY = 0;
        drawFighter(a, f);
        text35(px + 15 - text35Width(c.name) / 2, 70, c.name, on ? C_WHITE : C_FLOOR);
        const uint8_t st[4] = { c.hp, c.dmg, c.range, c.spd };
        for (uint8_t k = 0; k < 4; k++) {
            int y = 80 + k * 8;
            text35(px + 2, y, STAT[k], C_FLOOR);
            for (uint8_t d = 0; d < 3; d++)
                gfx_fillRect(px + 11 + d * 6, y, 5, 5, d < st[k] ? (on ? c.colour : C_FLOOR2) : C_BLACK);
        }
    }
    centered(120, "<> PICK   A: GO", C_WHITE);
}

void renderCard(uint16_t t) {
    gfx_clear(C_BLACK);
    // Time-warp streaks.
    for (int i = 0; i < 14; i++) {
        int y = i < 7 ? 4 + i * 4 : 98 + (i - 7) * 4;     // above and below the words
        int x = (int)((hash(i) & 127) + t * (3 + (i & 3))) % 160 - 16;
        gfx_hline(x, y, 10 + (i & 7), (i & 1) ? C_P1 : C_ENEMY);
    }
    const Stage &st = STAGES[S.stage];
    centered(36, st.title, C_GOLD, true);
    centered(58, "TIME JUMP TO...", C_WHITE);
    centered(68, st.era, C_WHITE, true);
    centered(86, st.place, C_P2);
}

void renderOver(uint16_t t) {
    gfx_clear(C_BLACK);
    centered(40, "GAME OVER", C_RED, true);
    char b[8];
    num(b, S.score, 6);
    centered(62, b, C_WHITE);
    if (S.online && !S.host) centered(84, "WAITING FOR 1P...", C_GOLD);
    else if ((t / 15) & 1) centered(84, "A: CONTINUE", C_GOLD);
    centered(94, S.online ? "B: LEAVE" : "B: TITLE", C_FLOOR);
}

void renderEnding(uint16_t t) {
    gfx_clear(C_BLACK);
    centered(20, "WHO WAS THAT?", C_GOLD);
    centered(30, "AND WHERE DOES", C_WHITE);
    centered(38, "THAT PORTAL GO?", C_WHITE);
    if (t > 60) centered(52, "AFTER THEM!", C_GOLD);
    if (t > 120) centered(72, "TO BE", C_WHITE, true);
    if (t > 120) centered(86, "CONTINUED...", C_WHITE, true);
    char b[8];
    num(b, S.score, 6);
    text35(2, 120, "SCORE", C_FLOOR);
    text35(26, 120, b, C_WHITE);
}

// ---------------------------------------------------------------------------
// Multiplayer screens.

void renderCode(const uint8_t *d, uint8_t cur, bool noRadio, uint32_t f) {
    gfx_clear(C_BLACK);
    centered(6, "MULTIPLAYER", C_GOLD, true);
    centered(26, "PICK A CODE", C_WHITE);
    centered(34, "000 = PUBLIC GAME", C_FLOOR);
    centered(42, "OR YOUR OWN FOR A PRIVATE ONE", C_FLOOR);
    for (int i = 0; i < 3; i++) {
        int x = 34 + i * 22;
        bool on = i == cur;
        panel(x, 54, 18, 22, on ? C_DARK : C_BLACK, on ? C_GOLD : C_FLOOR2);
        char s[2] = { (char)('0' + d[i]), 0 };
        text35x2(x + 6, 59, s, C_WHITE);
        if (on && (f & 8)) { gfx_fillRect(x + 6, 50, 7, 2, C_GOLD); gfx_fillRect(x + 6, 78, 7, 2, C_GOLD); }
    }
    bool pub = !d[0] && !d[1] && !d[2];
    centered(86, pub ? "ANYONE CAN JOIN" : "ONLY THIS CODE CAN JOIN", pub ? C_P2 : C_GOLD);
    if (noRadio) centered(98, "NO RADIO FOUND!", C_RED);
    centered(112, "A: GO   B: BACK", C_WHITE);
}

void renderLobby(uint32_t f) {
    gfx_clear(C_BLACK);
    char c[12] = "CODE 000";
    c[5] = (char)('0' + net::code / 100); c[6] = (char)('0' + net::code / 10 % 10); c[7] = (char)('0' + net::code % 10);
    text35(2, 2, net::code ? c : "PUBLIC", C_FLOOR);
    const char *st = net::status == net::SEARCHING ? "LOOKING..." : net::status == net::HOSTING ? "HOSTING" : "JOINED";
    text35(126 - text35Width(st), 2, st, net::status == net::SEARCHING ? ((f & 8) ? C_WHITE : C_FLOOR) : C_P2);
    centered(12, "LOBBY", C_GOLD, true);
    // The four slots.
    for (int k = 0; k < MAXP; k++) {
        const net::Member &m = net::roster[k];
        int y = 30 + k * 14;
        bool me = k == net::mySlot;
        panel(4, y, 120, 12, me ? C_DARK : C_BLACK, me ? C_GOLD : C_FLOOR2);
        char tag[3] = { (char)('1' + k), 'P', 0 };
        text35(8, y + 4, tag, k == 0 ? C_GOLD : C_WHITE);
        if (!m.here && !(net::status == net::SEARCHING && k == 0)) { text35(24, y + 4, (f / 20) % 2 ? "WAITING..." : "", C_FLOOR2); continue; }
        uint8_t pick = me ? net::myPick : m.pick;
        bool locked = me ? net::myLocked : m.locked;
        if (pick < CH_COUNT) text35(24, y + 4, CHARS[pick].name, CHARS[pick].colour);
        text35(64, y + 4, me ? "(YOU)" : "", C_WHITE);
        text35(96, y + 4, locked ? "READY" : "...", locked ? C_P2 : C_FLOOR);
    }
    // Your hero.
    if (net::status != net::SEARCHING) {
        Fighter a = {};
        a.alive = true; a.kind = net::myPick; a.face = 1; a.grab = -1;
        a.x = 20 * 16; a.y = 112 * 16;
        camX = 0; shakeX = shakeY = 0;
        Fighter keep = S.p;
        S.p = a; drawFighter(S.p, f); S.p = keep;
        bool taken = net::taken(net::myPick);
        if (!net::myLocked) {
            text35(34, 92, "<> HERO   A: READY", C_WHITE);
            if (taken) text35(34, 100, "TAKEN!", C_RED);
        } else if (net::ready()) text35(34, 92, (f & 8) ? "A: START!" : "", C_GOLD);
        else text35(34, 92, net::status == net::HOSTING ? "WAITING FOR ALL READY" : "WAITING FOR 1P...", C_FLOOR);
        char n[24] = "PLAYERS: 0  (X1.00)";
        uint8_t cnt = net::count();
        static const char MUL[] = "1.001.001.251.502.00";
        n[9] = (char)('0' + cnt);
        memcpy(n + 14, MUL + 4 * (cnt > 4 ? 4 : cnt), 4);
        text35(34, 104, n, C_FLOOR);
        text35(34, 114, net::myLocked ? "B: CHANGE HERO" : "B: LEAVE", C_FLOOR2);
    } else centered(100, "B: LEAVE", C_FLOOR2);
}
