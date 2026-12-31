// TIME BRAWL: the rules. See Game.h for the units.
#include "Game.h"
#include "config.h"
#include <CHGame.h>
#include <string.h>

namespace tb {

State S;
int16_t portalX, portalY;

// ---------------------------------------------------------------------------
// The design sheet. Stats are 1-3; these tables turn them into numbers.

const CharDef CHARS[CH_COUNT] = {
    // name      hp dmg rng spd  outfit  accent  hair
    { "RIVEN",    2, 2,  2,  2,  C_P1,   C_RED,  C_DARK },
    { "VANCE",    3, 2,  2,  1,  C_P2,   C_GOLD, C_DARK },
    { "PATCH",    1, 3,  1,  3,  C_RED,  C_GOLD, C_DARK },
    { "PIP",      2, 1,  3,  2,  C_GOLD, C_RED,  C_P1 },
};
static const int8_t  HP_OF[4]    = { 0, 10, 14, 18 };   // health
static const int8_t  DMG_OF[4]   = { 0, 2, 3, 4 };      // per hit (a goon has 9)
static const int8_t  LEN_OF[4]   = { 0, 8, 11, 14 };    // weapon length, px
static const int8_t  SPD_OF[4]   = { 0, 20, 26, 32 };   // walk, 1/16 px a frame
static const int8_t  GLOVE_OF[4] = { 0, 3, 6, 9 };      // a glove's reach past the hand, px
static const int8_t  YOYO_OF[4]  = { 0, 10, 14, 18 };   // the yo-yo's string, px
static const int16_t FLOAT_PCT   = 75;                  // the yo-yo's air spin: gravity at 75%

// The three-hit combos.
static const Swing SWORD_COMBO[3] = {
    { 2, 3, 5, -56, 44, 0, 100 },                       // slash down
    { 2, 3, 5, 44, -56, 0, 100 },                       // slash up
    { 3, 3, 9, 0, 0, SW_THRUST | SW_KD, 150 },          // stab
};
static const Swing CANE_COMBO[3] = {
    { 2, 3, 5, -56, 44, 0, 100 },                       // swipe down
    { 2, 3, 5, 44, -56, 0, 100 },                       // swipe up
    { 3, 8, 9, 0, 384, SW_BOTH | SW_KD, 150 },          // spin it around (both sides)
};
static const Swing FISTS_COMBO[3] = {
    { 1, 2, 4, 0, 0, SW_THRUST, 100 },                  // punch
    { 1, 2, 4, 0, 0, SW_THRUST | SW_OTHER, 100 },       // punch with the other hand
    { 2, 3, 8, 50, -70, SW_KD | SW_LAUNCH, 130 },       // uppercut
};
static const Swing YOYO_COMBO[3] = {
    { 2, 3, 5, 44, -56, 0, 100 },                       // swipe up
    { 2, 3, 5, -56, 44, 0, 100 },                       // swipe down
    { 3, 45, 6, 0, 0, SW_HOLD, 100 },                   // keep it spinning out there (1.5 s)
};
static const Swing CUTLASS    = { 6, 3, 12, -56, 44, 0, 100 };
static const Swing BIG_CUTLASS = { 10, 4, 14, -64, 44, SW_KD | SW_BIG, 100 };
static const Swing PUNCH      = { 10, 3, 14, 0, 0, SW_THRUST, 100 };
static const Swing CLUB       = { 12, 3, 14, -64, 40, 0, 100 };
static const Swing BIG_PUNCH  = { 14, 4, 18, -20, 20, SW_THRUST | SW_KD | SW_BIG, 100 };
static const Swing BIG_CLUB   = { 16, 4, 18, -64, 40, SW_KD | SW_BIG, 100 };
static const Swing THROW      = { 14, 1, 12, -40, 10, 0, 100 };

// Enemies.
enum : uint8_t { EF_THROW = 1, EF_BOSS = 2, EF_FLY = 4, EF_DASH = 8, EF_SPIN = 16 };
struct EnemyDef { uint8_t hp, spd, dmg, weapon, flags; uint16_t score; };
static const EnemyDef ENEMIES[E_TYPES] = {
    {  9, 13, 2, W_FIST, 0,        100 },   // goon
    {  7, 14, 2, W_NONE, EF_THROW, 150 },   // wrench thrower
    { 11, 12, 3, W_CLUB, 0,        120 },   // caveman
    {  8, 13, 2, W_NONE, EF_THROW, 150 },   // rock thrower
    { 60, 15, 4, W_FIST, EF_BOSS,  1000 },  // stage 1 boss
    { 72, 14, 4, W_CLUB, EF_BOSS,  1500 },  // stage 2 boss
    {  5, 22, 2, W_NONE, EF_FLY,   200 },   // pterodactyl
    { 10, 15, 3, W_CUTLASS, EF_DASH, 150 }, // cutlass pirate: flashes, then dashes at you
    { 80, 20, 4, W_CUTLASS, EF_BOSS | EF_DASH, 2000 },  // stage 3 boss: the captain
    { 14, 12, 3, W_SWORD, 0, 150 },          // knight
    { 12, 13, 3, W_AXE, EF_SPIN, 175 },      // axe barbarian: spins round the place
    { 90, 12, 4, W_SCEPTER, EF_BOSS, 2500 }, // stage 4 boss: the king, who calls his knights
    { 130, 14, 3, W_SWORD, EF_BOSS | EF_DASH, 5000 },  // the cloaked figure: every move in the game
};

// ---------------------------------------------------------------------------
// The stages. Each era recolours slots 1-7 (config.h).

static const Wave WAVES1[] = { { 96, "ggg" }, { 256, "gtgg" }, { 416, "ggtgt" }, { 640, "B" } };
static const Wave WAVES2[] = { { 96, "ccp" }, { 256, "crpcg" }, { 416, "cpcrp" }, { 640, "Kpp" } };
static const uint16_t PAL_CITY[7] = { 0x325, 0x436, 0x547, 0xFD6, 0x889, 0x445, 0xAAB };
static const uint16_t PAL_JUNGLE[7] = { 0xE84, 0xA53, 0x274, 0xF62, 0xB95, 0x973, 0x652 };
static const Wave WAVES3[] = { { 96, "gxx" }, { 256, "xtxg" }, { 416, "xxgxt" }, { 640, "C" } };
static const uint16_t PAL_SHIP[7] = { 0x8CE, 0x259, 0xEDB, 0xFE8, 0xA74, 0x853, 0x532 };
static const Wave WAVES4[] = { { 96, "kkk" }, { 256, "kaka" }, { 416, "akkak" }, { 640, "Q" } };
static const uint16_t PAL_CASTLE[7] = { 0x224, 0x667, 0xA22, 0xFB4, 0x889, 0x556, 0xAAB };
const Stage STAGES[] = {
    { "STAGE 1", "2026 A.D.", "THE CITY", 0, 768, 4, WAVES1, PAL_CITY, 0 },
    { "STAGE 2", "65,000,000 B.C.", "PREHISTORIC", 1, 768, 4, WAVES2, PAL_JUNGLE, 1 },
    { "STAGE 3", "1720 A.D.", "THE HIGH SEAS", 2, 768, 4, WAVES3, PAL_SHIP, 2 },
    { "STAGE 4", "1350 A.D.", "THE CASTLE", 3, 768, 4, WAVES4, PAL_CASTLE, 3 },
};
const uint8_t STAGE_COUNT = sizeof(STAGES) / sizeof(STAGES[0]);

// ---------------------------------------------------------------------------
// Little maths.

static const int8_t SIN16[17] = { 0, 6, 12, 19, 24, 30, 36, 41, 45, 49, 53, 56, 59, 61, 63, 64, 64 };
static int quarterSin(int r) {          // r 0..64
    int i = r >> 2, f = r & 3;
    if (i >= 16) return SIN16[16];
    return SIN16[i] + ((SIN16[i + 1] - SIN16[i]) * f >> 2);
}
int16_t sin256(int16_t a) {
    a &= 255;
    int q = a >> 6, r = a & 63;
    int v = (q & 1) ? quarterSin(64 - r) : quarterSin(r);
    return (int16_t)(q >= 2 ? -v : v);
}
int16_t cos256(int16_t a) { return sin256(a + 64); }

static uint32_t rs = 0x2545F491;
static uint16_t rnd(uint16_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (uint16_t)(rs % n); }
static inline int iabs(int v) { return v < 0 ? -v : v; }

static const int32_t GMIN = 74 * 16, GMAX = 122 * 16;   // the street's depth on screen
static const int16_t GRAV = 7;
static const int16_t JUMP_V = 76;

bool isMate(const Fighter &f) { return &f >= S.mate && &f < S.mate + MAXP; }
int mateSlot(const Fighter &f) { return (int)(&f - S.mate); }
bool isPlayer(const Fighter &f) { return &f == &S.p || isMate(f); }
static bool mateActive(int k) { return S.online && S.host && k != S.me && S.matePresent[k] && !S.mateOut[k]; }

// The player an enemy goes for: the nearest one still in the fight.
static Fighter &target(const Fighter &e) {
    Fighter *best = &S.p;
    int bd = S.out ? 0x7FFF : iabs((int)((S.p.x - e.x) >> 4)) + iabs((int)((S.p.y - e.y) >> 4)) * 2;
    for (int k = 0; k < MAXP; k++) {
        if (!mateActive(k)) continue;
        const Fighter &m = S.mate[k];
        int d = iabs((int)((m.x - e.x) >> 4)) + iabs((int)((m.y - e.y) >> 4)) * 2;
        if (m.act == DOWN) d += 200;             // leave the ones on the floor alone
        if (d < bd) { bd = d; best = &S.mate[k]; }
    }
    return *best;
}
static bool isBoss(const Fighter &f) { return !isPlayer(f) && (ENEMIES[f.kind].flags & EF_BOSS); }
static bool isFlyer(const Fighter &f) { return !isPlayer(f) && (ENEMIES[f.kind].flags & EF_FLY); }

uint8_t weaponOf(const Fighter &f) {
    if (isPlayer(f)) {
        static const uint8_t W[CH_COUNT] = { W_SWORD, W_CANE, W_GLOVE, W_YOYO };
        return W[f.kind];
    }
    if (f.kind == E_BOSS4 && S.outro == 3) return W_RAPIER;      // the castle's ending: en garde
    return ENEMIES[f.kind].weapon;
}

const Swing *swingOf(const Fighter &f) {
    static const Swing *const COMBOS[CH_COUNT] = { SWORD_COMBO, CANE_COMBO, FISTS_COMBO, YOYO_COMBO };
    if (isPlayer(f)) {
        if (f.act == AIRATK) return nullptr;
        return COMBOS[f.kind] + f.combo;
    }
    if (f.kind == E_VILLAIN) return COMBOS[f.combo >> 2 & 3] + (f.combo & 3);   // any hero's swing
    static const Swing *const SW[E_TYPES] = {
        &PUNCH, &THROW, &CLUB, &THROW, &BIG_PUNCH, &BIG_CLUB, &THROW,      // goon ... pterodactyl
        &CUTLASS, &BIG_CUTLASS, &CUTLASS, &CLUB, &BIG_CLUB, &THROW,        // pirate ... the figure
    };
    return SW[f.kind];
}

// How far in front a swing reaches, px from the body's middle.
int reachOf(const Fighter &f) {
    int w = weaponOf(f);
    // An enemy's weapon length by weapon: none, sword, -, club, fist, -, cutlass, -, axe, sceptre, rapier.
    static const uint8_t ELEN[11] = { 2, 10, 0, 9, 2, 0, 10, 0, 11, 9, 14 };
    int len = isPlayer(f) ? (w == W_GLOVE ? GLOVE_OF : w == W_YOYO ? YOYO_OF : LEN_OF)[CHARS[f.kind].range] : ELEN[w];
    int r = 5 + 6 + len;
    return isBoss(f) ? r * 2 : r;
}

static int dmgOf(const Fighter &f, int pct) {
    int d = isPlayer(f) ? DMG_OF[CHARS[f.kind].dmg] : ENEMIES[f.kind].dmg;
    return (d * pct + 50) / 100;
}

static void spark(int32_t x, int32_t y, uint8_t big) {
    for (uint8_t i = 0; i < MAXFX; i++)
        if (!S.fx[i].t) { S.fx[i] = { (int16_t)(x >> 4), (int16_t)(y >> 4), 8, big }; return; }
}

// ---------------------------------------------------------------------------
// Getting hit.

static void knockdown(Fighter &t, int8_t dir, int16_t vz = 56, int16_t vx = 30) {
    t.act = DOWN; t.t = 0; t.cool = 0;
    t.vz = vz; t.vx = dir * vx;
    t.engaged = false;
}

// Dizzy for 1 to 1.5 seconds.
static void stun(Fighter &t) {
    if (isBoss(t) || isFlyer(t) || t.act == DOWN || t.act == DEAD) return;
    t.act = STUN; t.t = 0; t.cool = 30 + rnd(16); t.engaged = false;
}

// kd: 0 a normal hit, 1 knocked down, 2 launched high (the uppercut).
static void hurt(Fighter &a, Fighter &t, int dmg, uint8_t kd) {
    if (t.invuln || t.act == DEAD || (t.act == DOWN && !isPlayer(t))) return;
    if (t.act == HELD || t.act == THROWN) return;
    if (isMate(t)) {
        // Another console's hero: the host keeps count, and that console
        // takes the damage when it hears (Net.cpp).
        if (t.act == DOWN) return;
        int k = mateSlot(t);
        S.harm[k] = (uint8_t)(S.harm[k] + dmg);
        if (kd) S.kdc[k]++;
        t.flash = 3;
        t.invuln = 30;
        S.snd |= SND_HIT;
        spark((a.x + t.x) / 2, t.y - t.z - 14 * 16, kd);
        return;
    }
    if (&a == &S.p && S.online && !S.host && !isPlayer(t) && &t >= S.e && &t < S.e + MAXE) {
        // A guest's hit: done here at once, and told to the host.
        int i = (int)(&t - S.e);
        S.dealt[i] = (uint8_t)(S.dealt[i] + dmg);
        if (kd) S.kdn[i] = (uint8_t)((S.kdn[i] + 1) & 3);
    }
    if (isPlayer(a) && a.meter < METER_FULL) a.meter = a.meter + 3 > METER_FULL ? METER_FULL : a.meter + 3;
    t.hp -= dmg;
    t.flash = 3;
    S.snd |= SND_HIT;
    int8_t dir = a.x < t.x ? 1 : -1;
    spark((a.x + t.x) / 2, t.y - t.z - 14 * 16, kd);
    if (kd) S.shake = 4;
    if (isPlayer(t)) {
        S.snd |= SND_HURT;
        t.invuln = 30;
        if (t.grab >= 0) {           // drop whoever you were holding
            Fighter &g = S.e[t.grab];
            if (g.alive && g.act == HELD) { g.z = 0; knockdown(g, -dir); }
            t.grab = -1;
        }
        if (t.hp <= 0 || kd) { if (t.hp < 0) t.hp = 0; knockdown(t, dir); }
        else { t.act = HURT; t.t = 0; t.vx = dir * 20; }
        t.combo = 0; t.queued = false;
        return;
    }
    if (isBoss(t)) {                 // bosses shrug off all but the last blow
        if (t.hp <= 0) { knockdown(t, dir); S.shake = 10; }
        return;
    }
    if (isFlyer(t)) { knockdown(t, dir, 10, 20); return; }    // knocked out of the sky
    if (kd == 2) knockdown(t, dir, 84, 8);
    else if (t.hp <= 0 || kd) knockdown(t, dir);
    else { t.act = HURT; t.t = 0; t.vx = dir * 16; t.engaged = false; }
}

// A blast at (x, y): every enemy close by is knocked down.
static void blast(Fighter &a, int32_t x, int32_t y, int dmg) {
    for (uint8_t k = 0; k < MAXE; k++) {
        Fighter &e = S.e[k];
        if (e.alive && !isFlyer(e) && iabs((int)((e.x - x) >> 4)) < 18 && iabs((int)((e.y - y) >> 4)) < 10) hurt(a, e, dmg, 1);
    }
}

// A swing (or anything) that hits: who's in reach?
// fwd, back: px in front and behind; depth: px either way.
static void strike(Fighter &a, int fwd, int back, int depth, int dmg, uint8_t kd) {
    if (isPlayer(a)) {
        for (uint8_t i = 0; i < MAXE; i++) {
            Fighter &e = S.e[i];
            if (!e.alive || (a.hitMask & (1 << i))) continue;
            if (e.act == DOWN || e.act == DEAD || e.act == GETUP || e.act == HELD || e.act == THROWN) continue;
            int dx = (int)((e.x - a.x) >> 4) * a.face;
            int dy = iabs((int)((e.y - a.y) >> 4));
            int dz = iabs((int)((e.z - a.z) >> 4));
            int ew = isBoss(e) ? 6 : 0;          // bosses are wider
            int tall = isFlyer(e) ? 24 : 18;
            if (dx < -back - ew || dx > fwd + ew || dy > depth + ew / 2 || dz > tall) continue;
            a.hitMask |= 1 << i;
            hurt(a, e, dmg, kd);
        }
    } else {
        // An enemy's swing: every player in reach (me, and on the host the others).
        for (int k = -1; k < MAXP; k++) {
            if (k < 0 ? S.out : !mateActive(k)) continue;
            Fighter &p = k < 0 ? S.p : S.mate[k];
            uint8_t bit = (uint8_t)(1 << (k + 1));
            if ((a.hitMask & bit) || p.act == DEAD) continue;
            int dx = (int)((p.x - a.x) >> 4) * a.face;
            int dy = iabs((int)((p.y - a.y) >> 4));
            int dz = iabs((int)((p.z - a.z) >> 4));
            if (dx < -back || dx > fwd || dy > depth || dz > 16) continue;
            a.hitMask |= bit;
            hurt(a, p, dmg, kd);
        }
    }
}

// ---------------------------------------------------------------------------
// Swings: wind-up, active, recovery.

// Returns true while the swing is still going.
static bool swingTick(Fighter &f, const Swing &w) {
    uint8_t t = f.t;
    f.lastAngle = f.angle;
    if (t < w.wind) f.angle = w.a0 - (w.a1 > w.a0 ? 16 : w.a1 < w.a0 ? -16 : 0);
    else if ((w.flags & SW_HOLD) && t < w.wind + w.active) {
        // The yo-yo held out in front, spinning: whatever's at the yo-yo
        // gets hit every 8 frames, and stays put.
        int k = t - w.wind;
        f.angle = (int16_t)(sin256((int16_t)(k * 24)) / 8);
        if ((k & 7) == 0) {
            f.hitMask = 0;
            int r = reachOf(f);
            strike(f, r + 6, -(r - 10), 8, dmgOf(f, w.pct), 0);
            for (uint8_t i = 0; i < MAXE; i++) if ((f.hitMask & (1 << i)) && S.e[i].act == HURT) S.e[i].vx = 0;
            S.snd |= SND_SWING;
        }
    } else if (t < w.wind + w.active) {
        int k = t - w.wind + 1;
        f.angle = (int16_t)(w.a0 + (w.a1 - w.a0) * k / w.active);
        if (t == w.wind) S.snd |= SND_SWING;
        int r = reachOf(f) + ((w.flags & SW_THRUST) ? 3 : 0);
        int depth = (w.flags & SW_BIG) ? 12 : 7;
        strike(f, r, (w.flags & SW_BOTH) ? r : 4, depth, dmgOf(f, w.pct),
               (w.flags & SW_LAUNCH) ? 2 : (w.flags & SW_KD) ? 1 : 0);
    } else f.angle = w.a1;
    if (t == 0) f.lastAngle = f.angle;
    f.t++;
    return f.t < w.wind + w.active + w.recover;
}

// ---------------------------------------------------------------------------
// Movement and gravity.

static void clampY(Fighter &f) {
    if (f.y < GMIN) f.y = GMIN;
    if (f.y > GMAX) f.y = GMAX;
}

// Fall; returns true on the frame it lands.
// grav10: gravity in tenths (70 = the usual 7); fractions are spread over frames.
static bool fall(Fighter &f, int grav10 = GRAV * 10) {
    if (f.z <= 0 && f.vz <= 0) { f.z = 0; f.vz = 0; return false; }
    f.z += f.vz;
    f.vz -= grav10 / 10 + ((int)(S.frame % 10) < grav10 % 10 ? 1 : 0);
    if (f.z <= 0) { f.z = 0; f.vz = 0; return true; }
    return false;
}

static void friction(Fighter &f) {
    f.x += f.vx;
    if (f.vx > 0) f.vx -= f.vx > 3 ? 3 : f.vx;
    else if (f.vx < 0) f.vx += f.vx < -3 ? 3 : -f.vx;
}

// Lying down after a knockdown, then up again. Returns true when up.
static bool downTick(Fighter &f) {
    if (f.z > 0 || f.vz > 0) {
        f.x += f.vx;
        if (fall(f)) { f.vx = 0; f.cool = isPlayer(f) ? 20 : 26; S.snd |= SND_LAND; }
        return false;
    }
    if (f.cool) { f.cool--; return false; }
    return true;
}

// ---------------------------------------------------------------------------
// The player.

static void startAttack(Fighter &p) {
    if (p.comboWait && p.combo < 2) p.combo++;
    else p.combo = 0;
    p.act = ATTACK; p.t = 0; p.hitMask = 0; p.queued = false; p.comboWait = 0;
}

// The nearest enemy the brawler could throw someone at (not `skip`):
// in front first, then behind.
static int throwTarget(const Fighter &p, uint8_t skip) {
    int best = -1, bestD = 0x7FFF;
    for (uint8_t i = 0; i < MAXE; i++) {
        const Fighter &e = S.e[i];
        if (i == skip || !e.alive || isFlyer(e)) continue;
        if (e.act == DOWN || e.act == DEAD || e.act == HELD || e.act == THROWN) continue;
        int d = (int)((e.x - p.x) >> 4) * p.face;
        int score = d >= 0 ? d : 200 - d;
        if (score < bestD) { bestD = score; best = i; }
    }
    return best;
}

// The brawler's jump attack: lunge at an enemy. With 3/4 of the special
// bar, grab them (the bar pays for it); without, just punch.
static void fistsLunge(Fighter &p) {
    p.x += p.vx;
    bool grab = p.queued;                     // decided when the lunge started
    for (uint8_t i = 0; i < MAXE && p.act == AIRATK; i++) {
        Fighter &e = S.e[i];
        if (!e.alive || (p.hitMask & (1 << i))) continue;
        if (e.act == DOWN || e.act == DEAD || e.act == GETUP || e.act == HELD || e.act == THROWN) continue;
        int dx = (int)((e.x - p.x) >> 4) * p.face;
        int dy = iabs((int)((e.y - p.y) >> 4));
        int dz = iabs((int)((e.z - p.z) >> 4));
        if (dx < -6 || dx > 16 || dy > 7 || dz > (isFlyer(e) ? 28 : 26)) continue;
        if (grab && S.online && !S.host && !isBoss(e) && !isFlyer(e) && p.meter >= METER_THROW) {
            // Over the radio, a guest's grab is a throw that knocks them flying
            // (the host's console runs the enemies, so it can't be held here).
            p.meter -= METER_THROW;
            p.hitMask |= 1 << i;
            hurt(p, e, dmgOf(p, 150), 2);
            S.snd |= SND_GRAB;
            continue;
        }
        if (grab && !isBoss(e) && !isFlyer(e) && p.meter >= METER_THROW) {
            p.meter -= METER_THROW;
            p.grab = i;
            e.act = HELD; e.t = 0; e.engaged = false; e.flash = 2;
            p.act = HELD; p.t = 0; p.z = 0; p.vz = 0; p.vx = 0;
            S.snd |= SND_GRAB;
            return;
        }
        p.hitMask |= 1 << i;
        hurt(p, e, dmgOf(p, 100), 0);
    }
}

// Holding an enemy overhead, then the throw.
static void fistsHold(Fighter &p) {
    Fighter &e = S.e[p.grab >= 0 ? p.grab : 0];
    if (p.grab < 0 || !e.alive || e.act != HELD) { p.grab = -1; if (++p.t >= 16) { p.act = IDLE; p.t = 0; } return; }
    e.x = p.x; e.y = p.y + 1; e.z = 22 * 16; e.face = p.face;
    p.angle = p.lastAngle = -64;
    if (++p.t < 10) return;
    // Throw at whoever's nearest, aiming along their row.
    int tgt = throwTarget(p, (uint8_t)p.grab);
    e.vy = 0;
    if (tgt >= 0) {
        Fighter &o = S.e[tgt];
        p.face = o.x < p.x ? -1 : 1;
        int32_t frames = iabs((int)(o.x - p.x)) / 80 + 1;
        int32_t vy = (o.y - p.y) / frames;
        e.vy = (int16_t)(vy > 40 ? 40 : vy < -40 ? -40 : vy);
    }
    e.face = p.face;
    e.act = THROWN; e.t = 0;
    e.vx = p.face * 80; e.vz = 10; e.z = 18 * 16;
    e.hitMask = 0;
    p.grab = -1;
    p.t = 0;
    p.act = GETUP;                            // a short recovery after the throw
    S.snd |= SND_THROW;
}

static void playerTick(uint8_t held, uint8_t hit) {
    Fighter &p = S.p;
    const CharDef &c = CHARS[p.kind];
    int spd = SPD_OF[c.spd];
    int dx = ((held & RIGHT_BUTTON) ? 1 : 0) - ((held & LEFT_BUTTON) ? 1 : 0);
    int dy = ((held & DOWN_BUTTON) ? 1 : 0) - ((held & UP_BUTTON) ? 1 : 0);
    bool special = ((hit & A_BUTTON) && (held & B_BUTTON)) || ((hit & B_BUTTON) && (held & A_BUTTON));
    if (p.invuln) p.invuln--;
    if (p.flash) p.flash--;
    // The special bar fills on its own (about 3 s) and a little faster with each hit.
    if (p.act != SPECIAL && p.meter < METER_FULL) p.meter += (S.frame & 1) + ((S.frame % 3) == 0 && p.meter + 1 < METER_FULL);
    if (p.comboWait && --p.comboWait == 0) p.combo = 0;
    if (S.outro) { dx = dy = 0; hit = 0; special = false; }

    switch (p.act) {
    case IDLE:
    case WALK:
        // Two quick taps the same way, and you run (twice the speed) while it's held.
        if (S.tapT < 255) S.tapT++;
        if (hit & (LEFT_BUTTON | RIGHT_BUTTON)) {
            int8_t d = (hit & RIGHT_BUTTON) ? 1 : -1;
            if (d == S.tapDir && S.tapT < 15) S.running = true;   // (a quarter second)
            S.tapDir = d; S.tapT = 0;
        }
        if (dx != S.tapDir) S.running = false;
        if (S.running) spd *= 2;
        if (special && p.meter >= METER_FULL) {
            p.act = SPECIAL; p.t = 0; p.hitMask = 0; p.meter = 0;
            p.side = p.face;                  // the cane's spin turns you round: face this way after
            S.snd |= SND_SPECIAL;
            break;
        }
        if (hit & A_BUTTON) {
            p.act = JUMP; p.t = 0; p.vz = JUMP_V; p.vx = dx * spd; p.airUsed = false;
            S.snd |= SND_JUMP;
            break;
        }
        if (hit & B_BUTTON) { if (dx) p.face = dx; startAttack(p); break; }
        p.x += dx * spd;
        p.y += dy * spd * 2 / 3;
        if (dx) p.face = dx;
        if (dx || dy) { if (p.act != WALK) p.t = 0; p.act = WALK; p.t += S.running ? 2 : 1; }
        else p.act = IDLE;
        break;
    case JUMP:
        if (S.running) spd *= 2;                // a running jump goes further
        p.x += p.vx; p.y += dy * spd / 3;
        if (dx) p.vx += dx * 2, p.face = dx;
        if (p.vx > spd) p.vx = spd;
        if (p.vx < -spd) p.vx = -spd;
        if ((hit & B_BUTTON) && !p.airUsed && p.z > 6 * 16) {
            p.airUsed = true; p.act = AIRATK; p.t = 0; p.hitMask = 0;
            if (p.kind == CH_SWORD) { p.vz = -100; p.vx = p.face * 12; p.angle = p.lastAngle = 64; }
            if (p.kind == CH_YOYO) p.angle = p.lastAngle = 0;
            if (p.kind == CH_CANE) { p.vz = -72; p.angle = p.lastAngle = 72; }   // the cane points down
            if (p.kind == CH_FISTS) {
                p.queued = p.meter >= METER_THROW;      // a grab, or just a punch
                p.vz = -64; p.vx = p.face * 56;         // a steep dive at them
                p.angle = p.lastAngle = 0;
            }
            S.snd |= SND_SWING;
        }
        if (fall(p)) { p.act = IDLE; p.t = 0; }
        break;
    case AIRATK:
        if (p.kind == CH_SWORD) {
            // The ground stab: straight down, hits what it lands on.
            p.x += p.vx;
            p.t++;
            strike(p, 12, 4, 8, dmgOf(p, 150), 1);
            if (fall(p)) {
                S.shake = 3; S.snd |= SND_LAND;
                spark(p.x + p.face * 8 * 16, p.y, 0);
                p.act = IDLE; p.t = 0;
            }
        } else if (p.kind == CH_YOYO) {
            // The air spin: the yo-yo whirls round, hitting both sides, and
            // you float down (gravity at FLOAT_PCT).
            p.x += p.vx; p.y += dy * spd / 3;
            if (dx) { p.vx += dx * 2; if (p.vx > spd) p.vx = spd; if (p.vx < -spd) p.vx = -spd; }
            p.lastAngle = p.angle;
            p.angle = (int16_t)(p.angle + 40 * p.face);
            if ((p.t & 7) == 0) { p.hitMask = 0; S.snd |= SND_SWING; }
            p.t++;
            int r = reachOf(p);
            strike(p, r, r, 8, dmgOf(p, 100), 0);
            if (fall(p, GRAV * FLOAT_PCT / 10)) { p.act = IDLE; p.t = 0; }
        } else if (p.kind == CH_FISTS) {
            p.t++;
            fistsLunge(p);
            if (p.act == AIRATK && fall(p)) { p.act = IDLE; p.t = 0; p.queued = false; }
        } else {
            // The dive: fly down at the nearest enemy, and land with a small blast.
            int i = throwTarget(p, 0xFF);
            if (i >= 0) {
                const Fighter &e = S.e[i];
                int dx = (int)((e.x - p.x) >> 4), dy = (int)((e.y - p.y) >> 4);
                p.vx = (int16_t)(dx > 1 ? 64 : dx < -1 ? -64 : 0);
                p.face = dx < 0 ? -1 : 1;
                p.y += dy > 0 ? 16 : dy < 0 ? -16 : 0;
            }
            p.x += p.vx;
            if (fall(p)) {
                S.shake = 4; S.snd |= SND_LAND;
                spark(p.x + p.face * 6 * 16, p.y, 1);
                blast(p, p.x, p.y, dmgOf(p, 150));
                p.act = IDLE; p.t = 0;
            }
        }
        break;
    case HELD:
        fistsHold(p);
        break;
    case ATTACK: {
        if (hit & B_BUTTON) p.queued = true;
        const Swing &w = *swingOf(p);
        if ((w.flags & SW_THRUST) && p.t >= w.wind && p.t < w.wind + w.active) p.x += p.face * 16;
        if (!swingTick(p, w)) {
            if (p.queued && p.combo < 2) {
                if (dx) p.face = dx;
                p.comboWait = 1; startAttack(p);
            } else {
                p.act = IDLE; p.t = 0;
                p.comboWait = p.combo < 2 ? 10 : 0;
                if (p.combo >= 2) p.combo = 0;
            }
        }
        break;
    }
    case SPECIAL:
        p.invuln = 2;
        p.lastAngle = p.angle;
        if (p.kind == CH_SWORD) {
            // The lunge: a dash through everything in front.
            p.angle = 0;
            if (p.t >= 4 && p.t < 18) {
                p.x += p.face * 80;
                strike(p, reachOf(p) + 2, 6, 8, dmgOf(p, 200), 1);
            }
            if (++p.t >= 26) { p.act = IDLE; p.t = 0; }
        } else if (p.kind == CH_CANE) {
            // Toss the cane up, catch it in the other hand, then spin with
            // it: hits both sides, again and again; the last spin knocks down.
            p.t++;
            if (p.t == 14) S.snd |= SND_SWING;
            if (p.t >= 14 && p.t < 46) {
                p.angle = (int16_t)((p.t - 14) * 28);
                if (((p.t - 14) & 3) == 0) p.face = -p.face;          // turning round and round
                if (((p.t - 14) & 7) == 0) { p.hitMask = 0; S.snd |= SND_SWING; }
                p.x += dx * spd / 2; p.y += dy * spd / 3;
                int r = reachOf(p);
                strike(p, r, r, 8, dmgOf(p, 60), p.t >= 38 ? 1 : 0);
            }
            if (p.t >= 52) { p.act = IDLE; p.t = 0; p.face = p.side; }
        } else if (p.kind == CH_YOYO) {
            // The propeller hat lifts you up and the yo-yo
            // circles round you in a big ring; the last lap knocks down.
            p.t++;
            int r = reachOf(p) + 4;
            if (p.t < 10) { p.z += 40; p.vz = 0; }
            else if (p.t < 52) {
                p.z = 26 * 16 + sin256((int16_t)(p.t * 16)) * 2;
                p.x += dx * spd / 2; p.y += dy * spd / 3;
                p.angle = (int16_t)(p.angle + 36);
                if ((p.t % 6) == 0) { p.hitMask = 0; S.snd |= SND_SWING; }
                p.z -= 20 * 16;                        // hit at ground level
                strike(p, r, r, 10, dmgOf(p, 100), p.t >= 46 ? 1 : 0);
                p.z += 20 * 16;
            } else if (fall(p) || (p.z == 0 && p.t > 52)) { p.act = IDLE; p.t = 0; }
        } else {
            // One punch, a flurry, an uppercut, then punch them back down.
            p.t++;
            int r = reachOf(p) + 2;
            if (p.t <= 5) { p.angle = 0; p.x += p.face * 8; if (p.t == 3) strike(p, r, 4, 8, dmgOf(p, 100), 0); }
            else if (p.t <= 25) {
                p.angle = (int16_t)(((p.t * 37) & 31) - 16);           // a blur of punches
                p.x += p.face * 12;
                if ((p.t & 3) == 0) {
                    p.hitMask = 0; strike(p, r, 4, 8, dmgOf(p, 40), 0); S.snd |= SND_HIT;
                    // Keep them in front of the fists: hardly any knockback.
                    for (uint8_t i = 0; i < MAXE; i++)
                        if ((p.hitMask & (1 << i)) && S.e[i].act == HURT) S.e[i].vx = p.face * 4;
                }
            } else if (p.t <= 33) {
                p.angle = (int16_t)(50 - (p.t - 26) * 16);              // the uppercut
                if (p.t == 28) { p.hitMask = 0; strike(p, r + 6, 4, 9, dmgOf(p, 100), 2); }
            } else {
                if (p.t == 34) { p.vz = 52; S.snd |= SND_JUMP; }
                p.angle = (int16_t)(-64 + (p.t - 34) * 12);             // and down they go
                if (p.angle > 64) p.angle = 64;
                // Punch whoever's up in the air back into the ground.
                if (p.t >= 38 && p.t <= 46)
                    for (uint8_t i = 0; i < MAXE; i++) {
                        Fighter &e = S.e[i];
                        if (!e.alive || e.act != DOWN || e.z <= 0 || e.vz < -60) continue;
                        int ddx = (int)((e.x - p.x) >> 4) * p.face;
                        int ddy = iabs((int)((e.y - p.y) >> 4));
                        if (ddx < -6 || ddx > r + 10 || ddy > 9) continue;
                        e.vz = -120; e.vx = 0;
                        e.hp -= dmgOf(p, 150);
                        if (S.online && !S.host) S.dealt[i] = (uint8_t)(S.dealt[i] + dmgOf(p, 150));
                        e.flash = 3;
                        spark(e.x, e.y - e.z - 8 * 16, 1);
                        S.shake = 6; S.snd |= SND_HIT;
                    }
                bool landed = fall(p);
                if (p.t > 36 && (landed || p.z == 0) && p.t >= 56) { p.act = IDLE; p.t = 0; }
            }
        }
        break;
    case HURT:
        friction(p);
        fall(p);                                     // hit in the air: drop to the ground
        if (++p.t >= 9 && !p.z) { p.act = IDLE; p.t = 0; }
        break;
    case DOWN:
        if (downTick(p)) {
            if (p.hp <= 0) {
                if (S.lives > 1) {
                    S.lives--;
                    p.hp = p.hpMax;
                    p.act = JUMP; p.z = 70 * 16; p.vz = 0; p.vx = 0; p.airUsed = true;
                    p.invuln = 70;
                    for (uint8_t i = 0; i < MAXE; i++) S.e[i].engaged = false;
                } else if (S.online) {
                    S.lives = 0; S.out = true; p.act = DEAD;     // waiting for the next stage
                } else { S.lives = 0; S.screen = OVER; S.timer = 0; }
            } else { p.act = GETUP; p.t = 0; p.invuln = 30; }
        }
        break;
    case GETUP:
        if (++p.t >= 8) { p.act = IDLE; p.t = 0; }
        break;
    }
    if (p.act != DOWN) clampY(p);
    int32_t lo = (S.camX + 6) * 16, hi = (S.camX + 122) * 16;
    if (p.x < lo) p.x = lo;
    if (p.x > hi) p.x = hi;
}

// ---------------------------------------------------------------------------
// Enemies.

static uint8_t engagedCount() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAXE; i++) if (S.e[i].alive && S.e[i].engaged) n++;
    return n;
}

static void throwShot(Fighter &e) {
    for (uint8_t i = 0; i < MAXS; i++) {
        Shot &s = S.s[i];
        if (s.alive) continue;
        s.alive = true; s.t = 0;
        s.x = e.x + e.face * 8 * 16; s.y = e.y; s.z = 14 * 16;
        s.vx = e.face * 40;
        s.rock = e.kind == E_ROCKER;
        S.snd |= SND_THROW;
        return;
    }
}

static void moveToward(Fighter &e, int32_t tx, int32_t ty, int spd) {
    int32_t ddx = tx - e.x, ddy = ty - e.y;
    if (ddx > spd) e.x += spd; else if (ddx < -spd) e.x -= spd; else e.x = tx;
    int sy = spd * 2 / 3;
    if (ddy > sy) e.y += sy; else if (ddy < -sy) e.y -= sy; else e.y = ty;
    e.act = (iabs(ddx) > 16 || iabs(ddy) > 16) ? WALK : IDLE;
    if (e.act == WALK) e.t++;
}

// A thrown enemy flies until it hits someone (who goes dizzy), the edge of
// the screen, or the ground; then it crashes down.
static void thrownTick(uint8_t idx) {
    Fighter &e = S.e[idx];
    e.x += e.vx; e.y += e.vy; e.z += e.vz; e.vz -= 2;
    e.t++;
    clampY(e);
    bool crash = e.z <= 0 || e.t > 45;
    for (uint8_t j = 0; j < MAXE; j++) {
        Fighter &o = S.e[j];
        if (j == idx || !o.alive || isFlyer(o)) continue;
        if (o.act == DOWN || o.act == DEAD || o.act == HELD || o.act == THROWN) continue;
        int dx = iabs((int)((o.x - e.x) >> 4)), dy = iabs((int)((o.y - e.y) >> 4));
        if (dx > 10 + (isBoss(o) ? 6 : 0) || dy > 7) continue;
        o.hp -= dmgOf(S.p, 100);
        o.flash = 3;
        spark((o.x + e.x) / 2, o.y - 14 * 16, 1);
        S.shake = 5; S.snd |= SND_HIT;
        if (o.hp <= 0) knockdown(o, e.vx > 0 ? 1 : -1);
        else stun(o);
        crash = true;
    }
    int32_t lo = (S.camX + 2) * 16, hi = (S.camX + 126) * 16;
    if (e.x < lo || e.x > hi) { e.x = e.x < lo ? lo : hi; crash = true; }
    if (crash) {
        e.hp -= dmgOf(S.p, 150);
        if (e.z < 0) e.z = 0;
        knockdown(e, e.vx > 0 ? -1 : 1, 40, 12);
        S.snd |= SND_LAND;
    }
}

// Pterodactyls circle high above, screech, then swoop at you and climb
// away. Low in the swoop they can be hit; from a jump they can be hit
// any time they're in reach.
static void pteroTick(uint8_t idx) {
    Fighter &e = S.e[idx];
    Fighter &p = target(e);
    const EnemyDef &d = ENEMIES[e.kind];
    int32_t lo = (S.camX + 8) * 16, hi = (S.camX + 120) * 16;
    const int32_t SKY_Z = 46 * 16;
    const uint8_t PERCH = 15;                 // frames sat on the ground after a swoop (0.5 s)
    if (e.act == ATTACK) {
        e.t++;
        if (e.t < 12) {                       // the screech: hover and flash
            if ((e.t & 3) == 0) e.flash = 2;
            if (e.t == 1) S.snd |= SND_SCREECH;
            e.face = p.x < e.x ? -1 : 1;
        } else if (e.t == 12) {
            // Lock onto where you are now: that's where it dives.
            e.vx = (int16_t)((p.x - e.x) / 16);
            e.vy = (int16_t)((p.y - e.y) / 16);
            e.face = e.vx < 0 ? -1 : 1;
        } else if (e.t < 28) {                // the swoop, down to the ground
            e.x += e.vx; e.y += e.vy;
            e.z -= e.z / (28 - e.t) + 1;
            if (e.z < 0) e.z = 0;
            if (e.z < 18 * 16) strike(e, 10, 10, 6, d.dmg, 0);
        } else if (e.t < 28 + PERCH) {        // perched on the ground: an easy target
            e.z = 0;
            if (e.t == 28) S.snd |= SND_LAND;
        } else if (e.t < 48 + PERCH) {        // climb away
            e.x += e.face * 36;
            e.z += (SKY_Z - e.z) / 8 + 4;
        } else { e.act = IDLE; e.t = 0; e.cool = 50 + rnd(60); e.hitMask = 0; }
        clampY(e);
        if (e.inView) { if (e.x < lo) e.x = lo; if (e.x > hi) e.x = hi; }
        else if (e.x >= lo && e.x <= hi) e.inView = true;
        return;
    }
    // Circling: drift over a spot to one side of you, bobbing up and down.
    e.act = WALK; e.t++;
    if (e.cool) e.cool--;
    if (!e.side) e.side = e.x < p.x ? -1 : 1;
    int32_t tx = p.x + e.side * (24 + (sin256((int16_t)(S.frame * 3 + idx * 40)) * 16 / 64)) * 16;
    if (tx < lo) { tx = lo; e.side = 1; }
    if (tx > hi) { tx = hi; e.side = -1; }
    int32_t ty = p.y - 10 * 16;
    int32_t tz = SKY_Z + sin256((int16_t)(S.frame * 6)) * 3;
    int spd = d.spd;
    if (tx > e.x + spd) { e.x += spd; e.face = 1; } else if (tx < e.x - spd) { e.x -= spd; e.face = -1; }
    if (ty > e.y + 8) e.y += 8; else if (ty < e.y - 8) e.y -= 8;
    e.z += (tz - e.z) / 6;
    clampY(e);
    if (e.x >= lo && e.x <= hi) e.inView = true;
    if (!e.cool && e.inView && !(p.act == DOWN || S.outro)) { e.act = ATTACK; e.t = 0; e.hitMask = 0; }
}

static uint8_t helpers(); static uint8_t aliveCount();
static void spawn(char who);

static void enemyTick(uint8_t idx) {
    Fighter &e = S.e[idx];
    Fighter &p = target(e);
    const EnemyDef &d = ENEMIES[e.kind];
    if (e.flash) e.flash--;
    if (e.invuln) e.invuln--;
    if ((e.kind == E_BOSS4 || e.kind == E_VILLAIN) && e.hp <= 0) {
        // The king beaten (however it happened): everyone else goes, and the
        // ending begins. The cloaked figure beaten: back into its portal.
        S.score += d.score;
        for (uint8_t i = 0; i < MAXE; i++) S.e[i].alive = false;
        S.bossIdx = 0xFF; S.spawnLeft = ""; S.extra = 0; S.locked = false;
        S.outro = 3; S.timer = e.kind == E_VILLAIN ? CS_LEAVE + 1 : 0; S.shake = 10;
        S.snd |= SND_BOSS;
        return;
    }
    bool pDown = p.act == DOWN || S.outro;

    if ((d.flags & EF_FLY) && e.act != DOWN && e.act != DEAD && e.act != GETUP) { pteroTick(idx); return; }

    switch (e.act) {
    case STUN:
        if (++e.t >= e.cool) { e.act = IDLE; e.t = 0; e.cool = 10; }
        break;
    case HELD:
        if (S.p.grab != idx) { e.z = 0; knockdown(e, S.p.face); }   // dropped
        return;
    case THROWN:
        thrownTick(idx);
        return;
    case IDLE:
    case WALK: {
        if (e.cool) e.cool--;
        e.face = p.x < e.x ? -1 : 1;
        int32_t dxp = e.x - p.x;
        // Which side of the player to stand on: the side it's on, unless far.
        if (iabs(dxp) > 40 * 16 || !e.side) e.side = dxp < 0 ? -1 : 1;
        bool boss = d.flags & EF_BOSS;
        // Stay on screen: if the chosen side has no room, take the other.
        int32_t lo = (S.camX + 10) * 16, hi = (S.camX + 118) * 16;
        int want = (d.flags & EF_THROW) ? 54 : 30;
        if (p.x + e.side * want * 16 < lo || p.x + e.side * want * 16 > hi) e.side = -e.side;
        if (d.flags & EF_THROW) {
            int32_t tx = p.x + e.side * 54 * 16;
            if (tx < lo) tx = lo;
            if (tx > hi) tx = hi;
            moveToward(e, tx, p.y, d.spd);
            if (!e.cool && !pDown && iabs((int)(e.y - p.y)) < 3 * 16 && iabs((int)(e.x - tx)) < 12 * 16) {
                e.act = ATTACK; e.t = 0; e.hitMask = 0;
            }
            break;
        }
        if (!e.engaged && !boss && engagedCount() < 2 && !e.cool) e.engaged = true;
        if (boss) e.engaged = true;
        int gap = reachOf(e) - 2;          // close enough to land the hit
        int32_t tx, ty;
        if (e.engaged && !pDown) { tx = p.x + e.side * gap * 16; ty = p.y; }
        else {
            tx = p.x + e.side * 46 * 16;
            ty = p.y + ((idx & 1) ? 14 : -14) * 16;
            if (ty < GMIN) ty += 28 * 16;
            if (ty > GMAX) ty -= 28 * 16;
        }
        if (tx < lo) tx = lo;
        if (tx > hi) tx = hi;
        moveToward(e, tx, ty, d.spd);
        bool lined = iabs((int)(e.y - p.y)) < 4 * 16;
        if (e.kind == E_VILLAIN && !e.cool && !pDown && rnd(3) == 0) {
            e.combo = (uint8_t)rnd(3);                  // 0 the spin, 1 the dash, 2 calling help
            e.act = SPECIAL; e.t = 0; e.hitMask = 0;
            break;
        }
        if (!e.cool && !pDown && (
                (e.kind == E_BOSS4 && helpers() < 2) ||                                   // the king calls for help
                ((d.flags & EF_SPIN) && e.engaged && iabs((int)dxp) < 60 * 16 && rnd(3) == 0))) {   // the axes spin
            e.act = SPECIAL; e.t = 0; e.hitMask = 0;
            break;
        }
        if ((d.flags & EF_DASH) && e.engaged && !pDown && !e.cool && lined &&
            iabs((int)dxp) > 24 * 16 && iabs((int)dxp) < 70 * 16 && (boss ? rnd(2) == 0 : rnd(4) == 0)) {
            e.act = SPECIAL; e.t = 0; e.hitMask = 0;            // flash, then the dash
        } else if (e.engaged && !pDown && !e.cool && iabs((int)(e.x - tx)) < 4 * 16 && iabs((int)(e.y - p.y)) < 3 * 16) {
            if (boss && e.kind != E_BOSS4 && rnd(e.kind == E_BOSS3 ? 2 : 3) == 0) {
                e.act = SPECIAL; e.t = 0; e.hitMask = 0;        // the charge
            } else { e.act = ATTACK; e.t = 0; e.hitMask = 0; }
        } else if (boss && e.kind != E_BOSS4 && !e.cool && iabs((int)dxp) > 50 * 16 && iabs((int)(e.y - p.y)) < 4 * 16) {
            e.act = SPECIAL; e.t = 0; e.hitMask = 0;
        }
        break;
    }
    case ATTACK: {
        if (e.kind == E_VILLAIN && !e.t) e.combo = (uint8_t)(rnd(4) << 2 | rnd(3));   // whose swing
        const Swing &w = *swingOf(e);
        if ((d.flags & EF_THROW) && e.t == w.wind) throwShot(e);
        bool going = (d.flags & EF_THROW) ? (e.t++, e.t < w.wind + w.active + w.recover) : swingTick(e, w);
        if (d.flags & EF_THROW) { e.lastAngle = e.angle; e.angle = e.t < w.wind ? -40 : 10; }
        if (!going) {
            e.act = IDLE; e.t = 0;
            e.cool = (d.flags & EF_THROW) ? 60 + rnd(40) : (d.flags & EF_BOSS) ? 20 + rnd(20) : 30 + rnd(40);
            if (!(d.flags & EF_BOSS)) e.engaged = false;   // give someone else a turn
        }
        break;
    }
    case SPECIAL: {
        bool vil = e.kind == E_VILLAIN;
        if (e.kind == E_BOSS4 || (vil && e.combo == 2)) {
            // The king raises his sceptre and calls a knight (two, with
            // three or more players).
            e.t++;
            e.angle = -64;
            if ((e.t & 3) == 0) e.flash = 2;
            if (e.t == 20) {
                // The figure calls anyone, from any time.
                if (vil) { if (aliveCount() < 4) spawn("gtcrxka"[rnd(7)]); }
                else { spawn('k'); if (S.nPlayers > 2) spawn('k'); }
                S.snd |= SND_ALARM;
            }
            if (e.t >= 34) { e.act = IDLE; e.t = 0; e.cool = vil ? 60 : 150; }
            break;
        }
        if ((d.flags & EF_SPIN) || (vil && !e.combo)) {
            // The axe spin: a moment's wind-up, then round and round with
            // the axe out, wandering after you and hitting both sides, then
            // dizzy for a moment (a chance to hit back).
            e.t++;
            if (e.t < 10) { if ((e.t & 3) == 0) e.flash = 2; }
            else if (e.t < 70) {
                e.lastAngle = e.angle;
                e.angle = (int16_t)(e.t * 40);
                if ((e.t & 3) == 0) e.face = -e.face;
                if ((e.t & 7) == 0) { e.hitMask = 0; S.snd |= SND_SWING; }
                int32_t wob = (int32_t)sin256((int16_t)(e.t * 9)) * 3 / 4;
                e.x += p.x > e.x ? d.spd / 2 + 4 : -(d.spd / 2 + 4);
                e.y += (p.y > e.y ? 6 : -6) + wob / 8;
                int r = reachOf(e);
                strike(e, r, r, 8, d.dmg, 0);
            } else if (e.t == 70) { e.act = STUN; e.t = 0; e.cool = 30; }
            break;
        }
        // A dash: flash as a warning, then run along the lane, hitting
        // whoever's in the way. Pirates flash for a second; the captain
        // hardly warns at all and dashes again soon after.
        bool pirate = e.kind == E_PIRATE, captain = e.kind == E_BOSS3;
        uint8_t warn = pirate ? 30 : captain ? 12 : 20;
        uint8_t run = pirate ? 14 : captain ? 24 : 30;
        e.t++;
        if (e.t < warn) { if ((e.t & 3) == 0) e.flash = 2; e.face = p.x < e.x ? -1 : 1; }
        else if (e.t < warn + run) {
            if (e.t == warn) S.snd |= SND_SWING;
            e.x += e.face * 72;
            e.lastAngle = e.angle;
            e.angle = (d.flags & EF_DASH) ? (int16_t)(-56 + 100 * (e.t - warn) / run) : 0;
            strike(e, reachOf(e) - ((d.flags & EF_BOSS) ? 6 : 0), 6, 10, d.dmg, pirate ? 0 : 1);
            int32_t lo = (S.camX - 4) * 16, hi = (S.camX + 132) * 16;
            if (e.x < lo || e.x > hi) e.t = warn + run;
        } else if (e.t >= warn + run + (pirate ? 16 : 14)) {
            e.act = IDLE; e.t = 0;
            e.cool = pirate ? 40 + rnd(40) : captain ? 10 + rnd(15) : 30;
            if (pirate) e.engaged = false; else e.face = -e.face;
        }
        if (e.x < (S.camX + 4) * 16) e.x = (S.camX + 4) * 16;
        if (e.x > (S.camX + 124) * 16) e.x = (S.camX + 124) * 16;
        break;
    }
    case HURT:
        friction(e);
        fall(e);
        if (++e.t >= 10 && !e.z) { e.act = IDLE; e.t = 0; e.cool = 8; }
        break;
    case DOWN:
        if (downTick(e)) {
            if (e.hp <= 0) { e.act = DEAD; e.t = 0; S.snd |= SND_KO; S.score += d.score; }
            else { e.act = GETUP; e.t = 0; e.invuln = 16; }
        }
        break;
    case GETUP:
        if (++e.t >= 10) { e.act = IDLE; e.t = 0; e.cool = 10; }
        break;
    case DEAD:
        if (++e.t >= 24) { e.alive = false; if (S.bossIdx == idx) S.bossIdx = 0xFF; }
        break;
    }
    if (e.act != DOWN) clampY(e);
    // Once on screen, enemies stay on it (knockbacks included).
    int32_t lo = (S.camX + 4) * 16, hi = (S.camX + 124) * 16;
    if (e.x >= lo && e.x <= hi) e.inView = true;
    else if (e.inView) e.x = e.x < lo ? lo : hi;
}

// Keep enemies from standing inside each other.
static void separate() {
    for (uint8_t i = 0; i < MAXE; i++) for (uint8_t j = i + 1; j < MAXE; j++) {
        Fighter &a = S.e[i], &b = S.e[j];
        if (!a.alive || !b.alive || isFlyer(a) || isFlyer(b)) continue;
        if (a.act == THROWN || b.act == THROWN || a.act == HELD || b.act == HELD) continue;
        int dx = (int)((a.x - b.x) >> 4), dy = (int)((a.y - b.y) >> 4);
        if (iabs(dx) < 8 && iabs(dy) < 4) {
            int push = dy >= 0 ? 8 : -8;
            a.y += push; b.y -= push;
            clampY(a); clampY(b);
        }
    }
}

static void spawn(char who) {
    for (uint8_t i = 0; i < MAXE; i++) {
        Fighter &e = S.e[i];
        if (e.alive) continue;
        memset(&e, 0, sizeof e);
        e.alive = true;
        e.kind = who == 't' ? E_THROWER : who == 'c' ? E_CAVE : who == 'r' ? E_ROCKER : who == 'p' ? E_PTERO :
                 who == 'x' ? E_PIRATE : who == 'C' ? E_BOSS3 : who == 'k' ? E_KNIGHT : who == 'a' ? E_AXE :
                 who == 'Q' ? E_BOSS4 : who == 'V' ? E_VILLAIN :
                 who == 'B' ? E_BOSS1 : who == 'K' ? E_BOSS2 : E_GOON;
        const EnemyDef &d = ENEMIES[e.kind];
        e.hp = e.hpMax = (int16_t)hpFor(e.kind);
        S.gens ^= (uint8_t)(1 << i);
        bool right = (d.flags & EF_BOSS) || rnd(2);
        e.x = (int32_t)(right ? S.camX + 140 : S.camX - 12) * 16;
        e.y = GMIN + rnd((GMAX - GMIN) >> 4) * 16;
        e.face = right ? -1 : 1;
        e.side = right ? 1 : -1;
        e.cool = 20 + rnd(30);
        e.grab = -1;
        if (d.flags & EF_FLY) { e.z = 56 * 16; e.y = GMIN + rnd(24) * 16; e.cool = 40 + rnd(40); }
        if (d.flags & EF_BOSS) { S.bossIdx = i; S.snd |= SND_BOSS; e.y = (GMIN + GMAX) / 2; }
        return;
    }
}

// The king's knights still standing.
static uint8_t helpers() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAXE; i++) if (S.e[i].alive && S.e[i].kind == E_KNIGHT && S.e[i].act != DEAD) n++;
    return n;
}

uint16_t hpFor(uint8_t kind) { return (uint16_t)((ENEMIES[kind].hp * S.diff + 50) / 100); }

static uint8_t aliveCount() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAXE; i++) if (S.e[i].alive) n++;
    return n;
}

// ---------------------------------------------------------------------------
// Waves, the camera and the end of a stage.

static void waves() {
    const Stage &st = STAGES[S.stage];
    if (!S.locked && S.wave < st.nWaves && S.camX >= (int)st.waves[S.wave].lockX) {
        S.camX = st.waves[S.wave].lockX;
        S.locked = true;
        S.spawnLeft = st.waves[S.wave].who;
        S.goTimer = 0;
        // More players, more enemies: the wave's ordinary ones again, in part.
        uint8_t n = 0;
        for (const char *c = S.spawnLeft; *c; c++) if (*c >= 'a') n++;
        S.extra = (uint8_t)(n * (S.diff - 100) / 100);
        S.extraFrom = S.spawnLeft;
    }
    if (!S.locked) return;
    uint8_t cap = (uint8_t)(2 + S.nPlayers);              // on screen at once
    if (cap > MAXE) cap = MAXE;
    if ((S.frame % 20) == 0 && aliveCount() < cap) {
        if (*S.spawnLeft) spawn(*S.spawnLeft++);
        else if (S.extra) {
            while (*S.extraFrom && *S.extraFrom < 'a') S.extraFrom++;    // (no second boss)
            if (!*S.extraFrom) S.extra = 0;
            else { spawn(*S.extraFrom++); S.extra--; }
        }
    }
    if (!*S.spawnLeft && !S.extra && !aliveCount()) {
        S.locked = false;
        S.wave++;
        if (S.wave >= st.nWaves) { S.outro = 1; S.timer = 0; S.snd |= SND_CLEAR; }
        else S.goTimer = 90;
    }
}

static void camera() {
    const Stage &st = STAGES[S.stage];
    // Follow the hero furthest ahead, without leaving anyone off the left edge.
    int hiX = S.out ? -999 : (int)(S.p.x >> 4), loX = S.out ? 9999 : hiX;
    for (int k = 0; k < MAXP; k++) if (mateActive(k)) {
        int mx = (int)(S.mate[k].x >> 4);
        if (mx > hiX) hiX = mx;
        if (mx < loX) loX = mx;
    }
    if (hiX < -900) return;
    int target = hiX - 52;
    if (target > loX - 6) target = loX - 6;
    int maxX = S.locked ? st.waves[S.wave].lockX : st.length - 128;
    if (S.wave < st.nWaves && !S.locked && maxX > (int)st.waves[S.wave].lockX) maxX = st.waves[S.wave].lockX;
    if (target > maxX) target = maxX;
    if (target > S.camX) S.camX += (target - S.camX > 3) ? 3 : target - S.camX;
}

// After the boss: STAGE CLEAR, then a portal opens and the hero jumps in
// (stage 1), or a crystal appears: the hero grabs it, holds it up, and
// warps out in a beam of light (the stages after).
// The castle's ending (S.outro 3): the king readies his rapier, a black and
// yellow portal opens, a cloaked figure walks out, strikes the king down,
// knocks you back, and you have words (Render.cpp draws all that from the
// clock, the same on every console). Then it leaves through the portal,
// and you follow.
static void endingTick() {
    Fighter &p = S.p;
    uint16_t t = S.timer;
    int spd = SPD_OF[CHARS[p.kind].spd];
    fall(p);                                    // (still dropping in after a lost life)
    if (t == CS_PORTAL || t == CS_LEAVE) S.snd |= SND_PORTAL;
    if (t == CS_STRIKE || t == CS_HIT) { S.snd |= SND_HIT; S.shake = 6; }
    if (t < CS_PORTAL) {                        // into place, facing the king
        moveToward(p, (int32_t)(S.camX + 34 + S.me * 6) * 16, (int32_t)(94 + S.me * 6) * 16, spd);
        p.face = 1;
    } else if (t == CS_HIT && !S.out) {         // knocked back (no damage)
        p.act = HURT; p.t = 0; p.vx = -40; p.flash = 4;
    } else if (t >= CS_FOLLOW && p.act != HURT) {   // after it, into the portal
        moveToward(p, (int32_t)(S.camX + 104) * 16, 94 * 16, spd);
        p.face = 1;
    } else if (p.act != HURT) { p.act = IDLE; p.face = 1; }
    if (t >= CS_TALK && t < CS_LEAVE) {         // ready for the last fight: full health, 5 lives,
        p.hp = p.hpMax; S.lives = 5; S.out = false;   // and anyone who was out is back in
    }
    if (S.host && t == CS_LEAVE) {
        // After the hero's words: the fight. Beaten, the figure goes back
        // into its portal at CS_LEAVE + 1 (enemyTick).
        spawn('V');
        Fighter &v = S.e[S.bossIdx];
        v.x = (int32_t)(S.camX + 52) * 16; v.y = 96 * 16; v.cool = 30;
        S.outro = 0; S.locked = true;
    }
    if (S.host && t >= CS_END) { S.screen = ENDING; S.timer = 0; }
}

static void outroTick() {
    Fighter &p = S.p;
    if (S.outro == 3) { endingTick(); return; }
    if (S.timer == 50) {
        portalX = S.camX + 100; portalY = (GMIN + GMAX) / 32;
        S.snd |= SND_PORTAL;
    }
    if (S.timer > 70 && p.act != DOWN && p.act != JUMP) {
        int32_t tx = (int32_t)portalX * 16, ty = (int32_t)portalY * 16;
        int spd = SPD_OF[CHARS[p.kind].spd];
        p.face = tx < p.x ? -1 : 1;
        moveToward(p, tx, ty, spd);
        if (p.act == IDLE && S.outro == 1 && S.host) {
            S.outro = 2; S.timer = 200;
            if (STAGES[S.stage].crystal) S.snd |= SND_GRAB;
        }
    }
    bool crystal = STAGES[S.stage].crystal;
    if (crystal && S.outro == 2) { p.act = IDLE; p.face = 1; if (S.timer == 230) S.snd |= SND_PORTAL; }
    if (!S.host) return;                       // the host's console moves everyone on
    if (S.outro == 2 && S.timer >= (crystal ? 262 : 230)) {
        if (S.stage + 1 < STAGE_COUNT) startStage(S.stage + 1);
        else { S.screen = ENDING; S.timer = 0; }
    }
}

// The pirate ship's cannons, during the captain's fight: one ball at a
// time. A marker blinks on the deck for 3-5 seconds (random), then the
// ball comes down there and blows up: it hurts anyone in the blast,
// the captain and his crew too.
static void cannonTick() {
    Cannon &c = S.cannon;
    bool vil = STAGES[S.stage].scene == 3;       // the castle: the figure's portal rocks
    bool on = S.bossIdx != 0xFF && (STAGES[S.stage].scene == 2 || S.e[S.bossIdx].kind == E_VILLAIN) && S.e[S.bossIdx].inView && !S.outro;
    if (!on && c.state != CN_BOOM && c.state != CN_FALL) { c.state = CN_WAIT; c.t = 0; return; }
    c.t++;
    switch (c.state) {
    case CN_WAIT:
        if (c.t >= c.warn) {
            Fighter &p = target(S.e[S.bossIdx]);
            int32_t x = p.x, y = p.y;                // the figure aims right at you
            if (!vil) { x += ((int32_t)rnd(61) - 30) * 16; y += ((int32_t)rnd(21) - 10) * 16; }
            int32_t lo = (S.camX + 12) * 16, hi = (S.camX + 116) * 16;
            c.x = x < lo ? lo : x > hi ? hi : x;
            c.y = y < GMIN ? GMIN : y > GMAX ? GMAX : y;
            c.state = CN_WARN; c.t = 0;
            c.warn = vil ? 40 + rnd(25) : 90 + rnd(61);     // 1.3-2 s, or 3-5 s
            S.snd |= SND_ALARM;
        }
        break;
    case CN_WARN:
        if (c.t >= c.warn) { c.state = CN_FALL; c.t = 0; c.z = 90 * 16; }
        else if (c.warn - c.t == 30) S.snd |= SND_ALARM;
        break;
    case CN_FALL:
        c.z -= 7 * 16;
        if (c.z <= 0) {
            c.z = 0; c.state = CN_BOOM; c.t = 0;
            S.shake = 10; S.snd |= SND_BOOM;
            spark(c.x, c.y - 6 * 16, 1); spark(c.x - 10 * 16, c.y, 1); spark(c.x + 10 * 16, c.y, 1);
            Fighter ball = {};
            ball.x = c.x; ball.kind = E_GOON; ball.grab = -1;
            for (int k = -1; k < MAXP; k++) {
                if (k < 0 ? S.out : !mateActive(k)) continue;
                Fighter &p = k < 0 ? S.p : S.mate[k];
                if (iabs((int)((p.x - c.x) >> 4)) < 16 && iabs((int)((p.y - c.y) >> 4)) < 9 && p.z < 16 * 16)
                    hurt(ball, p, 3, 1);
            }
            blast(ball, c.x, c.y, 7);
        }
        break;
    case CN_BOOM:
        if (c.t >= 12) { c.state = CN_WAIT; c.t = 0; c.warn = 20 + rnd(40); }
        break;
    }
}

// ---------------------------------------------------------------------------

void newGame(uint8_t pick) {
    static const uint16_t DIFF[MAXP + 1] = { 100, 100, 125, 150, 200 };
    if (!S.online) { S.nPlayers = 1; S.me = 0; S.host = true; }
    S.diff = DIFF[S.nPlayers];
    S.out = false;
    memset(S.harm, 0, sizeof S.harm); memset(S.kdc, 0, sizeof S.kdc);
    memset(S.dealt, 0, sizeof S.dealt); memset(S.kdn, 0, sizeof S.kdn);
    S.gens = 0;
    S.pick = pick;
    S.lives = 3;
    S.score = 0;
    startStage(0);
}

void startStage(uint8_t st) {
    if (S.out) { S.out = false; S.lives = 3; S.p.hp = 0; }       // back in for the new stage
    for (int k = 0; k < MAXP; k++) S.mateOut[k] = false;
    S.stage = st;
    S.screen = CARD;
    S.timer = 0;
    S.camX = 0;
    S.wave = 0;
    S.locked = false;
    S.goTimer = 0;
    S.shake = 0;
    S.outro = 0;
    S.bossIdx = 0xFF;
    memset(&S.cannon, 0, sizeof S.cannon);
    S.cannon.warn = 45;
    memset(S.e, 0, sizeof S.e);
    memset(S.s, 0, sizeof S.s);
    memset(S.fx, 0, sizeof S.fx);
    Fighter &p = S.p;
    uint8_t keepHp = st ? p.hp : 0;
    memset(&p, 0, sizeof p);
    p.alive = true;
    p.kind = S.pick;
    p.hpMax = HP_OF[CHARS[p.kind].hp];
    p.hp = keepHp ? (keepHp + p.hpMax) / 2 + 1 : p.hpMax;      // a little health back between stages
    if (p.hp > p.hpMax) p.hp = p.hpMax;
    p.x = (24 + S.me * 12) * 16; p.y = (86 + S.me * 10) * 16;   // side by side in multiplayer
    p.grab = -1;
    p.meter = METER_FULL;
    p.face = 1;
}

void tick(uint8_t held, uint8_t hit) {
    S.frame++;
    S.snd = 0;
    if (S.shake) S.shake--;
    if (S.goTimer) S.goTimer--;
    if (!S.out) playerTick(held, hit);
    if (S.screen != PLAY) return;
    for (uint8_t i = 0; i < MAXFX; i++) if (S.fx[i].t) S.fx[i].t--;
    if (!S.host) {
        // A guest: the host's console moves the enemies (Net.cpp fills them
        // in); thrown things just keep flying between its messages.
        for (uint8_t i = 0; i < MAXS; i++) if (S.s[i].alive) S.s[i].x += S.s[i].vx;
        if (S.outro) outroTick();
        return;
    }
    for (uint8_t i = 0; i < MAXE; i++) if (S.e[i].alive) enemyTick(i);
    separate();
    for (uint8_t i = 0; i < MAXS; i++) {
        Shot &s = S.s[i];
        if (!s.alive) continue;
        s.x += s.vx; s.t++;
        for (int k = -1; k < MAXP && s.alive; k++) {
            if (k < 0 ? S.out : !mateActive(k)) continue;
            Fighter &p = k < 0 ? S.p : S.mate[k];
            int dx = iabs((int)((s.x - p.x) >> 4)), dy = iabs((int)((s.y - p.y) >> 4));
            if (dx < 6 && dy < 5 && p.z < 12 * 16 && !p.invuln && p.act != DOWN) {
                s.alive = false;
                Fighter thrower = {};
                thrower.x = s.x - s.vx; thrower.kind = E_THROWER;
                hurt(thrower, p, 2, false);
            }
        }
        int sx = (int)(s.x >> 4) - S.camX;
        if (sx < -16 || sx > 144) s.alive = false;
    }
    cannonTick();
    if (S.outro) outroTick();
    else { waves(); camera(); }
    // Everyone out of lives: game over (solo does this in playerTick).
    if (S.online && S.out) {
        bool all = true;
        for (int k = 0; k < MAXP; k++) if (k != S.me && S.matePresent[k] && !S.mateOut[k]) all = false;
        if (all) { S.screen = OVER; S.timer = 0; }
    }
}

// ---------------------------------------------------------------------------
// Multiplayer helpers (Net.cpp calls these).

// The damage the host's console says this one took (from an enemy at fromX).
void hurtBy(int32_t fromX, Fighter &t, int dmg, uint8_t kd) {
    Fighter a = {};
    a.x = fromX; a.kind = E_GOON; a.grab = -1;
    bool was = t.invuln;
    t.invuln = 0;                               // the host has already decided it lands
    hurt(a, t, dmg, kd);
    if (was && !t.invuln) t.invuln = 30;
}

// The host, told a guest hit enemy idx.
void applyHit(Fighter &a, uint8_t idx, int dmg, uint8_t kd) {
    Fighter &e = S.e[idx];
    if (!e.alive || e.act == DEAD) return;
    if (e.act == DOWN || e.act == GETUP || e.invuln) {
        e.hp -= dmg;                            // knocked down here already: the damage still counts
        e.flash = 3;
        return;
    }
    hurt(a, e, dmg, kd);
}

// Where a swing has the arm, from its clock (for drawing what isn't run here).
void poseSwing(Fighter &f) {
    const Swing &w = *swingOf(f);
    int t = f.t;
    f.angle = t < w.wind ? w.a0 : t < w.wind + w.active ? (int16_t)(w.a0 + (w.a1 - w.a0) * (t - w.wind + 1) / w.active) : w.a1;
    f.lastAngle = f.angle;
}

// A guest works out an enemy's swing from what it's doing and its clock,
// as the host's console did, rather than being told (smaller packets).
void enemyLook(Fighter &e) {
    e.lastAngle = e.angle;
    const EnemyDef &d = ENEMIES[e.kind];
    if (e.act == ATTACK) {
        if (d.flags & EF_THROW) e.angle = e.t < swingOf(e)->wind ? -40 : 10;
        else poseSwing(e);
    } else if (e.act == SPECIAL && (d.flags & EF_DASH)) {
        bool pirate = e.kind == E_PIRATE;
        int warn = pirate ? 30 : 12, run = pirate ? 14 : 24, t = e.t;
        e.angle = t < warn ? 0 : t < warn + run ? (int16_t)(-56 + 100 * (t - warn) / run) : 44;
    } else e.angle = 0;
}

// Guests follow the host's console from stage to stage.
void startStageMp(uint8_t st, bool freshRun) {
    if (freshRun) { S.lives = 3; S.out = false; S.p.hp = 0; S.score = 0; }
    startStage(st);
}

}  // namespace tb
