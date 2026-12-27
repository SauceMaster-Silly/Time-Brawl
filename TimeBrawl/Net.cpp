// TIME BRAWL: multiplayer over LoRa. See Net.h for how it works.
//
// Every packet starts with its type. Lobby:
//   R  roster (host, 5 a second): version, code, host's number, started (the
//      game's run, or 0), then per slot: number, hero | locked << 3 | here << 4
//   J  joining (the rest, each in its turn): version, code, my number, my
//      host's number (0: none yet), hero | locked << 3
// Game (the session byte is from the host's number and the code):
//   S  state (host): session, run, stage | screen << 2 | outro << 5, camera,
//      wave | locked << 3 | "GO" << 4, outro clock / 2, boss | cannon << 3,
//      cannon x / 4, y, time left / 2, damage dealt to each player (4),
//      their knockdowns (2 bits each), who's here | who's out << 4, score / 10,
//      the host's hero (10), live enemies and their generations, each live
//      enemy (8), then the thrown things (count, 3 each)
//   G  guest: session, slot, my hero (10), the generations I know, the damage
//      I've done to each enemy slot ever (6), my knockdowns of each (2 bits)
//   X  goodbye: session, slot
// Damage goes as running totals, so a lost packet loses nothing: the next
// one carries the same total, and the difference is what's new.
#include <CHGame.h>
#include "config.h"
#include "Game.h"
#include "Net.h"
#include "Link.h"
#include "Render.h"
#include <string.h>
#include <stdio.h>

using namespace tb;

namespace net {

static const uint8_t VERSION = 1;
static const uint8_t NONE = 7;          // no hero picked
Member roster[4];
uint8_t status, mySlot, myPick;
bool myLocked, radioOn;
uint16_t code;

static uint16_t nonce, hostNonce, electAt, heardHost, sentAt, wait;
static bool inLobby;
static int32_t replyAt = -1;
static uint8_t session, started;
static uint8_t netHp[MAXE];                             // guest: each enemy's health in the last state
static uint16_t predictTo[MAXE];                        // guest: my own hit shows until then
static uint8_t lastDealt[MAXP][MAXE], lastKd[MAXP][MAXE], lastEcho[MAXP];   // host: what each guest has said
static uint16_t mateHeard[MAXP];
static int32_t tx[MAXP + MAXE], ty[MAXP + MAXE], tz[MAXP + MAXE];         // where things are heading (smoothing)
static int16_t vx[MAXP + MAXE], vy[MAXP + MAXE];                           // and how fast, guessed from the last two
static uint32_t tAt[MAXP + MAXE];                                          // the frame each was heard
static int32_t camTo; static int16_t camV; static uint32_t camAt;           // the host's camera, the same way
static uint8_t myHarm, myKd, seenDealt[MAXE];
static bool fresh;                                      // guest: the next state sets the damage baseline
static uint16_t nSent, nHeard;                          // for test scripts

static uint16_t ms() { return (uint16_t)millis(); }

// How long the E220 takes, as near as is known: the bytes go into the radio
// over the wire at 9600 baud (about 1 ms each, and a pause to see they've
// all come), out on the air at 62.5k, and out of the radio at the far end
// over its wire at 9600 again. Everything waits for that: no two consoles
// may be on the air at once, and a radio that's sending can't hear.
static uint16_t wireMs(int n) { return (uint16_t)((n + 3) * 104 / 100 + 3); }
static uint16_t airMs(int n) { return (uint16_t)(8 + (n + 3) * 13 / 100); }
static uint16_t arriveMs(int n) { return (uint16_t)(wireMs(n) + airMs(n) + (n + 3) * 104 / 100); }
static const int GUEST_LEN = 22;                        // a guest's packet, bytes
static const uint16_t TURN = 40;                        // ms between guests' answers (each is ~11 ms on the air)
static const uint16_t LOST = 12000;                     // quiet this long: gone
static int32_t iabsl(int32_t v) { return v < 0 ? -v : v; }
static uint16_t since(uint16_t t) { return (uint16_t)(ms() - t); }
static uint8_t sessionOf(uint16_t host) { return (uint8_t)(host ^ host >> 8 ^ code ^ code >> 8); }
static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | b[1] << 8); }
static void wr16(uint8_t *b, uint16_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }

bool taken(uint8_t hero) {
    for (int k = 0; k < MAXP; k++)
        if (k != mySlot && roster[k].here && roster[k].locked && roster[k].pick == hero) return true;
    return false;
}
uint8_t count() {
    uint8_t n = 0;
    for (int k = 0; k < MAXP; k++) n += roster[k].here;
    return n;
}
bool ready() {
    if (status != HOSTING || count() < 2) return false;
    for (int k = 0; k < MAXP; k++) if (roster[k].here && !roster[k].locked) return false;
    return true;
}

void poll() {
    if (!radioOn) return;
    uint8_t b[lora::MOST];
    while (lora::recv(b)) {}
}

// ---------------------------------------------------------------------------
// The lobby.

static void search() {
    status = SEARCHING;
    hostNonce = 0;
    electAt = ms();
    wait = (uint16_t)(1500 + nonce % 1500);         // nobody heard by then: become the host
    memset(roster, 0, sizeof roster);
    mySlot = 0xFF;
    replyAt = -1;
}

bool openLobby(uint16_t c) {
    code = c;
    if (!radioOn) {
        if (!lora::begin()) { status = NO_RADIO; return false; }
        radioOn = true;
        nonce = (uint16_t)(lora::entropy() | 1);
    }
    myPick = 0; myLocked = false; started = 0;
    inLobby = true;
    search();
    return true;
}

static void sendRoster() {
    uint8_t b[24] = { 'R', VERSION };
    wr16(b + 2, code); wr16(b + 4, nonce); b[6] = started;
    for (int k = 0; k < MAXP; k++) {
        const Member &m = roster[k];
        wr16(b + 7 + k * 3, m.nonce);
        b[9 + k * 3] = (uint8_t)((m.here ? m.pick : NONE) | m.locked << 3 | m.here << 4);
    }
    lora::send(b, 19);
}

static void sendJoin() {
    uint8_t b[9] = { 'J', VERSION };
    wr16(b + 2, code); wr16(b + 4, nonce); wr16(b + 6, hostNonce);
    b[8] = (uint8_t)(myPick | myLocked << 3);
    lora::send(b, 9);
}

static void startGame();
void service();

static void hearLobby(const uint8_t *b, int n) {
    if (n < 9 || b[1] != VERSION || rd16(b + 2) != code) return;
    uint16_t from = rd16(b + 4);
    if (b[0] == 'R' && n >= 19) {
        if (status == SEARCHING || (status == HOSTING && from > nonce)) {
            // A host: join it (two hosts: the bigger number keeps hosting).
            memset(roster, 0, sizeof roster);
            status = JOINED; hostNonce = from; mySlot = 0xFF;
        }
        if (status != JOINED || from != hostNonce) return;
        heardHost = ms();
        mySlot = 0xFF;
        for (int k = 0; k < MAXP; k++) {
            Member &m = roster[k];
            m.nonce = rd16(b + 7 + k * 3);
            uint8_t f = b[9 + k * 3];
            m.pick = f & 7; m.locked = f >> 3 & 1; m.here = f >> 4 & 1;
            if (m.here && m.nonce == nonce) mySlot = (uint8_t)k;
        }
        if (mySlot != 0xFF && myLocked && !roster[mySlot].locked && taken(myPick)) myLocked = false;    // someone got there first
        if (b[6] && mySlot != 0xFF) { started = b[6]; startGame(); return; }
        // Answer in my turn: slot 1 first, then 2, then 3, then anyone not in yet
        // (now and then, so two of them don't keep answering together). A
        // turn is 30 ms; the next roster comes 177 ms after this one ends.
        if (mySlot != 0xFF) replyAt = (int32_t)(uint16_t)(ms() + 2 + TURN * (mySlot - 1));
        else {
            static uint16_t coin;
            coin = (uint16_t)(coin * 25173u + 13849u + nonce);      // its own random numbers (not the clock: that repeats)
            if (coin & 0x100) replyAt = (int32_t)(uint16_t)(ms() + 2 + TURN * 3 + (coin >> 11 & 15));
        }
        return;
    }
    if (b[0] == 'J' && status == HOSTING) {
        uint16_t to = rd16(b + 6);
        if (to && to != nonce) return;
        int k = 1;
        while (k < MAXP && !(roster[k].here && roster[k].nonce == from)) k++;
        if (k == MAXP) { k = 1; while (k < MAXP && roster[k].here) k++; }
        if (k == MAXP) return;                              // full
        Member &m = roster[k];
        m.nonce = from; m.here = true; m.heard = ms();
        m.pick = b[8] & 7;
        bool want = b[8] >> 3 & 1, clash = false;
        for (int j = 0; j < MAXP; j++) if (j != k && roster[j].here && roster[j].locked && roster[j].pick == m.pick) clash = true;
        m.locked = want && !clash && m.pick < CH_COUNT;
    }
}

bool lobby(uint8_t held, uint8_t hit) {
    (void)held;
    // Picking a hero nobody else has.
    if (!myLocked) {
        int step = (hit & RIGHT_BUTTON) ? 1 : (hit & LEFT_BUTTON) ? -1 : 0;
        if (step) for (int i = 0; i < CH_COUNT; i++) {
            myPick = (uint8_t)((myPick + step + CH_COUNT) % CH_COUNT);
            if (!taken(myPick)) break;
        }
        if ((hit & A_BUTTON) && !taken(myPick) && status != SEARCHING) myLocked = true;
    } else if (hit & B_BUTTON) myLocked = false;
    else if ((hit & (A_BUTTON | START_BUTTON)) && ready()) {
        started = (uint8_t)(S.run + 1);
        if (!started) started = 1;
        startGame();
        return true;
    }
    if (status == HOSTING) {
        roster[0] = { nonce, myPick, myLocked, true, ms() };
        mySlot = 0;
        for (int k = 1; k < MAXP; k++) if (roster[k].here && since(roster[k].heard) > 3000) roster[k].here = false;
    }

    service();
    if (S.online) return true;                              // a roster said go

    if (status == SEARCHING && since(electAt) > wait) {
        status = HOSTING; hostNonce = nonce; mySlot = 0;
        memset(roster, 0, sizeof roster);
    }
    if (status == JOINED && since(heardHost) > 3000) search();          // the host has gone: look again
    return false;
}

// Into the game, the same on every console (the host says when).
static void startGame() {
    inLobby = false;
    S.online = true;
    S.host = status == HOSTING;
    S.me = mySlot;
    S.nPlayers = count();
    session = sessionOf(hostNonce ? hostNonce : nonce);
    S.run = started;
    for (int k = 0; k < MAXP; k++) {
        Fighter &m = S.mate[k];
        memset(&m, 0, sizeof m);
        S.matePresent[k] = k != mySlot && roster[k].here;
        S.mateOut[k] = false;
        S.mateLives[k] = 3;
        m.alive = true; m.kind = roster[k].pick < CH_COUNT ? roster[k].pick : 0; m.face = 1; m.grab = -1;
        m.x = (24 + k * 12) * 16; m.y = (86 + k * 10) * 16;
        tx[k] = m.x; ty[k] = m.y; tz[k] = 0;
        mateHeard[k] = ms();
        memset(lastDealt[k], 0, sizeof lastDealt[k]); memset(lastKd[k], 0, sizeof lastKd[k]); lastEcho[k] = 0;
    }
    memset(netHp, 0, sizeof netHp); memset(seenDealt, 0, sizeof seenDealt); memset(predictTo, 0, sizeof predictTo);
    myHarm = myKd = 0; fresh = true;
    memset(tAt, 0, sizeof tAt); camAt = 0; camV = 0;
    S.lives = 3;
    newGame(myPick);
    eraPalette(0);
    heardHost = sentAt = ms();
    replyAt = -1;
}

// ---------------------------------------------------------------------------
// The game.

// A hero in 10 bytes.
static void packHero(uint8_t *b, const Fighter &f, bool out, uint8_t lives) {
    int32_t x = f.x >> 4, z = f.z >> 4;
    wr16(b, (uint16_t)(x < 0 ? 0 : x));
    b[2] = (uint8_t)(f.y >> 4);
    b[3] = (uint8_t)(z < 0 ? 0 : z > 255 ? 255 : z);
    b[4] = (uint8_t)((f.act & 15) | (f.face < 0) << 4 | (f.flash > 0) << 5 | (f.invuln > 0) << 6 | out << 7);
    b[5] = f.t;
    b[6] = (uint8_t)f.angle;
    b[7] = (uint8_t)((f.kind & 3) | (f.combo & 3) << 2);
    b[8] = (uint8_t)(f.hp < 0 ? 0 : f.hp > 255 ? 255 : f.hp);
    b[9] = lives;
}
// Where something is now heading: from where it was last heard, guess its
// speed, so that between messages it keeps moving instead of stopping and
// jumping (dead reckoning).
static void heading(int i, int32_t x, int32_t y, int32_t z) {
    if (tAt[i] && S.frame > tAt[i] && S.frame - tAt[i] < 40) {
        int32_t f = (int32_t)(S.frame - tAt[i]);
        int32_t ax = (x - tx[i]) / f, ay = (y - ty[i]) / f;
        vx[i] = (int16_t)(ax > 64 ? 64 : ax < -64 ? -64 : ax);
        vy[i] = (int16_t)(ay > 48 ? 48 : ay < -48 ? -48 : ay);
    } else vx[i] = vy[i] = 0;
    tx[i] = x; ty[i] = y; tz[i] = z; tAt[i] = S.frame;
}

static void hearHero(const uint8_t *b, int k) {
    Fighter &m = S.mate[k];
    int32_t nx = (int32_t)rd16(b) * 16, ny = (int32_t)b[2] * 16;
    if (!tAt[k] || iabsl(nx - m.x) > 48 * 16) { m.x = nx; m.y = ny; tAt[k] = 0; }    // first, or far off: jump
    heading(k, nx, ny, (int32_t)b[3] * 16);
    uint8_t act = b[4] & 15;
    if (act != m.act) { m.lastAngle = (int16_t)(int8_t)b[6]; }
    m.act = act;
    m.face = (b[4] >> 4 & 1) ? -1 : 1;
    if (b[4] >> 5 & 1) m.flash = 2;
    m.invuln = (b[4] >> 6 & 1) ? 3 : 0;
    S.mateOut[k] = b[4] >> 7 & 1;
    m.t = b[5];
    m.lastAngle = m.angle;
    m.angle = (int16_t)b[6];
    m.kind = b[7] & 3; m.combo = b[7] >> 2 & 3;
    m.hp = b[8];
    S.mateLives[k] = b[9];
    m.alive = true; m.grab = -1;
    mateHeard[k] = ms();
}

static uint8_t sendState() {
    uint8_t b[lora::MOST];
    int n = 0;
    b[n++] = 'S'; b[n++] = session; b[n++] = S.run;
    uint8_t scr = S.screen == PAUSE ? PLAY : S.screen;
    b[n++] = (uint8_t)((S.stage & 3) | (scr & 7) << 2 | (S.outro & 3) << 5);
    wr16(b + n, (uint16_t)S.camX); n += 2;
    b[n++] = (uint8_t)((S.wave & 7) | S.locked << 3 | (S.goTimer > 0) << 4);
    b[n++] = (uint8_t)(S.timer / 2 > 255 ? 255 : S.timer / 2);
    const Cannon &c = S.cannon;
    b[n++] = (uint8_t)((S.bossIdx == 0xFF ? 7 : S.bossIdx) | (c.state & 3) << 3);
    b[n++] = (uint8_t)(c.x >> 6);
    b[n++] = (uint8_t)(c.y >> 4);
    uint16_t left = c.state == CN_WARN ? (uint16_t)(c.warn - c.t) : c.state == CN_FALL ? (uint16_t)(c.z >> 4) : c.t;
    b[n++] = (uint8_t)(left / 2 > 255 ? 255 : left / 2);
    for (int k = 0; k < MAXP; k++) b[n++] = S.harm[k];
    b[n++] = (uint8_t)((S.kdc[0] & 3) | (S.kdc[1] & 3) << 2 | (S.kdc[2] & 3) << 4 | (S.kdc[3] & 3) << 6);
    uint8_t here = 1, out = S.out;
    for (int k = 1; k < MAXP; k++) { here |= (uint8_t)(S.matePresent[k] << k); out |= (uint8_t)(S.mateOut[k] << k); }
    b[n++] = (uint8_t)(here | out << 4);
    wr16(b + n, (uint16_t)(S.score / 10)); n += 2;
    packHero(b + n, S.p, S.out, S.lives); n += 10;
    uint8_t live = 0;
    for (int i = 0; i < MAXE; i++) live |= (uint8_t)(S.e[i].alive << i);
    b[n++] = live; b[n++] = S.gens;
    for (int i = 0; i < MAXE; i++) {
        const Fighter &e = S.e[i];
        if (!e.alive) continue;
        int32_t x = e.x >> 4, y = (e.y >> 4) - 74, z = e.z >> 4;
        if (x < 0) x = 0;
        if (x > 1023) x = 1023;
        if (y < 0) y = 0;
        if (y > 63) y = 63;
        wr16(b + n, (uint16_t)(x | y << 10)); n += 2;
        b[n++] = (uint8_t)(z < 0 ? 0 : z > 255 ? 255 : z);
        b[n++] = (uint8_t)((e.act & 15) | (e.face < 0) << 4 | (e.flash > 0) << 5 | e.inView << 6);
        uint8_t hp = (uint8_t)(e.hp <= 0 ? 0 : (e.hp * 15 + e.hpMax - 1) / e.hpMax);     // in fifteenths
        b[n++] = (uint8_t)((e.kind & 15) | hp << 4);
        b[n++] = e.t;
    }
    int at = n++, shots = 0;
    for (int i = 0; i < MAXS; i++) {
        const Shot &s = S.s[i];
        if (!s.alive) continue;
        int sx = (int)(s.x >> 4) - S.camX + 16;
        b[n++] = (uint8_t)(sx < 0 ? 0 : sx > 255 ? 255 : sx);
        b[n++] = (uint8_t)(s.y >> 4);
        b[n++] = (uint8_t)((s.vx < 0) | s.rock << 1);
        shots++;
    }
    b[at] = (uint8_t)shots;
    lora::send(b, n);
    return (uint8_t)n;
}

static void hearState(const uint8_t *b, int n) {
    if (n < 32) return;
    heardHost = ms();
    int at = 2;
    uint8_t run = b[at++], st = b[at] & 3, scr = b[at] >> 2 & 7, outro = b[at] >> 5 & 3; at++;
    // Follow the host from stage to stage.
    if (run != S.run) { S.run = run; startStageMp(st, true); fresh = true; }
    else if (st != S.stage) startStageMp(st, false);
    if (scr == OVER && S.screen != OVER) { S.screen = OVER; S.timer = 0; }
    if (scr == ENDING && S.screen != ENDING) { S.screen = ENDING; S.timer = 0; }
    if (scr == PLAY && S.screen == CARD) { eraPalette(S.stage); S.screen = PLAY; S.timer = 0; }
    int32_t cam = rd16(b + at); at += 2;
    // The camera: guess how fast it's going, and glide (game() moves it each frame).
    if (camAt && S.frame > camAt) {
        int32_t v = (cam - camTo) * 16 / (int32_t)(S.frame - camAt);
        camV = (int16_t)(v > 64 ? 64 : v < -64 ? -64 : v);
    } else camV = 0;
    if (!camAt || iabsl(cam - S.camX) > 48) S.camX = (int16_t)cam;      // a new stage, or far off: jump
    camTo = cam; camAt = S.frame;
    S.wave = b[at] & 7; S.locked = b[at] >> 3 & 1;
    if ((b[at] >> 4 & 1) && !S.goTimer) S.goTimer = 60;
    at++;
    uint8_t tm = b[at++];
    if (outro && !S.outro) { portalX = S.camX + 100; portalY = (74 + 122) / 2; }
    S.outro = outro;
    if (outro) S.timer = (uint16_t)(tm * 2);
    uint8_t boss = b[at] & 7;
    S.bossIdx = boss == 7 ? 0xFF : boss;
    Cannon &c = S.cannon;
    c.state = b[at] >> 3 & 3; at++;
    c.x = (int32_t)b[at++] << 6; c.y = (int32_t)b[at++] << 4;
    uint16_t left = (uint16_t)(b[at++] * 2);
    if (c.state == CN_WARN) { c.warn = 150; c.t = (uint16_t)(left < 150 ? 150 - left : 0); }
    else if (c.state == CN_FALL) c.z = (int32_t)left << 4;
    else c.t = left;
    // The damage I've taken since the last one.
    uint8_t harm = b[at + S.me];
    uint8_t kd = (uint8_t)(b[at + 4] >> (S.me * 2) & 3);
    at += 5;
    if (fresh) { myHarm = harm; myKd = kd; fresh = false; }
    uint8_t dmg = (uint8_t)(harm - myHarm), kds = (uint8_t)((kd - myKd) & 3);
    myHarm = harm; myKd = kd;
    if ((dmg || kds) && !S.out && S.screen == PLAY) {
        int32_t from = S.p.x - S.p.face * 16 * 16;
        for (int i = 0; i < MAXE; i++)
            if (S.e[i].alive && iabsl(S.e[i].x - S.p.x) < iabsl(from - S.p.x)) from = S.e[i].x;
        hurtBy(from, S.p, dmg ? dmg : 1, kds ? 1 : 0);
    }
    uint8_t here = b[at] & 15, out = b[at] >> 4; at++;
    for (int k = 0; k < MAXP; k++) if (k != S.me) { S.matePresent[k] = here >> k & 1; S.mateOut[k] = out >> k & 1; }
    S.score = (uint32_t)rd16(b + at) * 10; at += 2;
    hearHero(b + at, 0); at += 10;
    // The enemies.
    uint8_t live = b[at++], gens = b[at++];
    for (int i = 0; i < MAXE; i++) {
        Fighter &e = S.e[i];
        if (!(live >> i & 1)) { e.alive = false; continue; }
        if (at + 6 > n) break;
        uint16_t xy = rd16(b + at);
        int32_t x = (int32_t)(xy & 1023) * 16, y = (int32_t)(74 + (xy >> 10)) * 16, z = (int32_t)b[at + 2] * 16;
        uint8_t kind = b[at + 4] & 15;
        bool born = !e.alive || ((gens ^ S.gens) >> i & 1) || e.kind != kind;
        if (born) {
            memset(&e, 0, sizeof e);
            e.alive = true; e.kind = kind; e.grab = -1;
            e.x = x; e.y = y; e.z = z;
            e.hp = e.hpMax = (int16_t)hpFor(kind);
            netHp[i] = 15;
            tAt[MAXP + i] = 0;
            predictTo[i] = ms();
        }
        heading(MAXP + i, x, y, z);
        uint8_t f = b[at + 3];
        bool mine = (int16_t)(predictTo[i] - ms()) > 0;     // my own hit is still showing
        if (!mine) {
            e.act = f & 15;
            e.face = (f >> 4 & 1) ? -1 : 1;
            e.t = b[at + 5];
        }
        if (f >> 5 & 1) e.flash = 2;
        e.inView = f >> 6 & 1;
        uint8_t hp = b[at + 4] >> 4;
        if (hp < netHp[i] && !born && !mine) { e.flash = 3; S.snd |= SND_HIT; }
        netHp[i] = hp;
        if (!mine) e.hp = (int16_t)(hp ? (hp * e.hpMax + 14) / 15 : 0);
        at += 6;
    }
    S.gens = gens;
    // Thrown things.
    if (at < n) {
        int k = b[at++];
        for (int i = 0; i < MAXS; i++) {
            Shot &s = S.s[i];
            if (i < k && at + 3 <= n) {
                s.alive = true;
                s.x = (int32_t)(S.camX + b[at] - 16) * 16; s.y = (int32_t)b[at + 1] * 16; s.z = 14 * 16;
                s.vx = (b[at + 2] & 1) ? -40 : 40; s.rock = b[at + 2] >> 1 & 1;
                at += 3;
            } else s.alive = false;
        }
    }
    // My turn to answer: the guests in slot order, a turn each.
    int rank = 0;
    for (int k = 1; k < S.me; k++) rank += S.matePresent[k];
    replyAt = (int32_t)(uint16_t)(ms() + 2 + TURN * rank);
}

static void sendGuest() {
    uint8_t b[24];
    int n = 0;
    b[n++] = 'G'; b[n++] = session; b[n++] = S.me;
    packHero(b + n, S.p, S.out, S.lives); n += 10;
    b[n++] = S.gens;
    for (int i = 0; i < MAXE; i++) b[n++] = S.dealt[i];
    uint16_t kd = 0;
    for (int i = 0; i < MAXE; i++) kd |= (uint16_t)((S.kdn[i] & 3) << (i * 2));
    wr16(b + n, kd); n += 2;
    lora::send(b, n);
}

static void hearGuest(const uint8_t *b, int n) {
    if (n < 22) return;
    int k = b[2];
    if (k < 1 || k >= MAXP || k == S.me) return;
    if (!S.matePresent[k] && S.host) S.matePresent[k] = true;
    hearHero(b + 3, k);
    if (!S.host) return;
    // The damage that guest has done.
    uint8_t echo = b[13];
    uint16_t kdAll = rd16(b + 20);
    for (int i = 0; i < MAXE; i++) {
        uint8_t d = b[14 + i], kd = (uint8_t)(kdAll >> (i * 2) & 3), bit = (uint8_t)(1 << i);
        if ((echo ^ lastEcho[k]) & bit) {           // it has heard of a new enemy there: start counting again
            lastEcho[k] ^= bit; lastDealt[k][i] = d; lastKd[k][i] = kd;
            continue;
        }
        uint8_t more = (uint8_t)(d - lastDealt[k][i]), kds = (uint8_t)((kd - lastKd[k][i]) & 3);
        lastDealt[k][i] = d; lastKd[k][i] = kd;
        if ((more || kds) && !((echo ^ S.gens) & bit)) applyHit(S.mate[k], (uint8_t)i, more, kds ? 1 : 0);
    }
}

static uint8_t lastLen = 60;                            // the host's last packet, bytes

static void hearGame(const uint8_t *b, int n) {
    if (n < 3 || b[1] != session) return;
    if (b[0] == 'S' && !S.host) hearState(b, n);
    else if (b[0] == 'G') hearGuest(b, n);
    else if (b[0] == 'X') {
        int k = b[2];
        if (k == 0 && !S.host) { leave(); return; }         // the host has gone
        if (k > 0 && k < MAXP) S.matePresent[k] = false;
    }
}

// Listening and talking, as often as the sketch can call it (between frames
// too), so the turns keep to the millisecond.
void service() {
    if (!radioOn) return;
    uint8_t b[lora::MOST];
    for (int n; (n = lora::recv(b));) {
        nHeard++;
        if (inLobby && status == JOINED && mySlot != 0xFF && n >= 32 && b[0] == 'S' && b[1] == sessionOf(hostNonce)
            && (b[17] >> mySlot & 1)) {
            started = b[2]; startGame();               // the host has begun, with me in it
        }
        if (inLobby) hearLobby(b, n);
        else if (S.online) hearGame(b, n);
    }
    bool due = replyAt >= 0 && (int16_t)(ms() - (uint16_t)replyAt) >= 0;
    if (inLobby) {
        if (status == HOSTING && since(sentAt) >= 260) { sendRoster(); sentAt = ms(); }
        if (status == JOINED && due) { sendJoin(); replyAt = -1; }
    } else if (S.online) {
        if (S.host) {
            uint8_t guests = 0;
            for (int k = 1; k < MAXP; k++) guests += S.matePresent[k];
            // Long enough for this packet to arrive, every guest to answer in
            // turn, and the last answer to clear the air, with a little spare.
            uint16_t period = guests ? (uint16_t)(arriveMs(lastLen) + TURN * (guests - 1) + wireMs(GUEST_LEN) + airMs(GUEST_LEN) + 15) : 200;
            if (since(sentAt) >= period) { lastLen = sendState(); sentAt = ms(); nSent++; }
        } else if (due) { sendGuest(); replyAt = -1; nSent++; }
    }
}

// Move a thing along its guessed path, easing onto where it was heard to be.
static void glide(Fighter &f, int i) {
    uint32_t age = S.frame - tAt[i];
    if (age < 12) { tx[i] += vx[i]; ty[i] += vy[i]; }    // don't guess too far ahead
    f.x += (tx[i] - f.x) / 3; f.y += (ty[i] - f.y) / 3; f.z += (tz[i] - f.z) / 2;
}

bool weak() { return S.online && (S.host ? false : since(heardHost) > 1500); }

void game() {
    if (!radioOn || !S.online) { poll(); return; }
    service();
    // A guest's own hits show at once and stay a moment, until the host has heard.
    for (int i = 0; i < MAXE; i++)
        if (S.dealt[i] != seenDealt[i]) { seenDealt[i] = S.dealt[i]; predictTo[i] = (uint16_t)(ms() + 400); }
    // Smooth the others along to where they were last heard to be.
    for (int k = 0; k < MAXP; k++) {
        if (k == S.me || !S.matePresent[k]) continue;
        Fighter &m = S.mate[k];
        glide(m, k);
        m.t++;
        if (m.flash) m.flash--;
        if (S.host && since(mateHeard[k]) > LOST) S.matePresent[k] = false;   // gone for good
    }
    if (!S.host) {
        for (int i = 0; i < MAXE; i++) {
            Fighter &e = S.e[i];
            if (!e.alive || (int16_t)(predictTo[i] - ms()) > 0) continue;
            glide(e, MAXP + i);
            e.t++;
            if (e.flash) e.flash--;
            enemyLook(e);
        }
        // The camera glides along at the host's pace.
        if (camAt) {
            int32_t want = camTo + (S.frame - camAt < 12 ? (int32_t)camV * (int32_t)(S.frame - camAt) / 16 : 0);
            int32_t d = want - S.camX;
            S.camX = (int16_t)(S.camX + (d > 4 ? 4 : d < -4 ? -4 : d));
        }
        if (since(heardHost) > LOST) { leave(); return; }   // the host has gone for good: carry on alone
    }
}

void leave() {
    if (radioOn && (S.online || status == HOSTING || status == JOINED)) {
        uint8_t b[3] = { 'X', session, S.me };
        for (int i = 0; i < 3; i++) { delay(60); lora::send(b, 3); }
    }
    bool wasGuest = S.online && !S.host;
    S.online = false; S.host = true;
    status = OFF; started = 0; inLobby = false;
    for (int k = 0; k < MAXP; k++) S.matePresent[k] = false;
    if (wasGuest) {
        // Carry on alone: this console runs the enemies from here.
        S.nPlayers = 1;
        S.me = 0;
    }
}

int debug(char *b, int n) {
    return snprintf(b, (size_t)n, "nonce=%u host=%u st=%d slot=%d sent=%u heard=%u quiet=%u", nonce, hostNonce, status, mySlot, nSent, nHeard, since(heardHost));
}

}  // namespace net
