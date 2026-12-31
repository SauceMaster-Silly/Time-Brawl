// TIME BRAWL: the rules. Players, enemies, attacks, waves, the camera.
// No drawing here (that's Render.cpp).
//
// Units: positions are in 1/16 px. x runs along the street, y is depth
// (the row on screen where your feet touch the ground), z is height off it.
#pragma once
#include <stdint.h>

namespace tb {

enum Screen : uint8_t { TITLE, CHARSEL, CARD, PLAY, PAUSE, OVER, ENDING, CODE, LOBBY };

// What a fighter is doing.
enum Act : uint8_t { IDLE, WALK, JUMP, ATTACK, AIRATK, SPECIAL, HURT, DOWN, GETUP, DEAD,
                     STUN,      // dizzy: stars round the head
                     THROWN,    // flying through the air, thrown by the brawler
                     HELD };    // grabbed, held over the brawler's head

// The playable characters. Stats are 1-3, like the design sheet.
enum : uint8_t { CH_SWORD, CH_CANE, CH_FISTS, CH_YOYO, CH_COUNT };
struct CharDef {
    const char *name;
    uint8_t hp, dmg, range, spd;    // 1..3
    uint8_t colour;                 // palette slot of the outfit
    uint8_t accent;                 // headband, hat band, shoes
    uint8_t hair;
};
extern const CharDef CHARS[CH_COUNT];

// Enemy types.
enum : uint8_t { E_GOON, E_THROWER, E_CAVE, E_ROCKER, E_BOSS1, E_BOSS2, E_PTERO, E_PIRATE, E_BOSS3,
                 E_KNIGHT, E_AXE, E_BOSS4, E_VILLAIN, E_TYPES };

// The weapon drawn in a fighter's hand.
enum : uint8_t { W_NONE, W_SWORD, W_CANE, W_CLUB, W_FIST, W_GLOVE, W_CUTLASS, W_YOYO, W_AXE, W_SCEPTER, W_RAPIER };

// One swing: wind-up, the frames it can hit, recovery; the arm's angle
// sweeps a0 -> a1 over the active frames (256 = a full turn; 0 is forward,
// 64 down, 192 up).
enum : uint8_t { SW_BOTH = 1, SW_KD = 2, SW_THRUST = 4, SW_BIG = 8,
                 SW_OTHER = 16,     // thrown with the other hand
                 SW_LAUNCH = 32,    // knocks them up high (the uppercut)
                 SW_HOLD = 64 };    // the yo-yo stays out: hits whatever's there, again and again
struct Swing { uint8_t wind, active, recover; int16_t a0, a1; uint8_t flags; uint8_t pct; };

struct Fighter {
    int32_t x, y, z;
    int16_t vx, vz;
    int16_t hp, hpMax;
    uint8_t act, t;         // action, frames in it
    int8_t  face;           // +1 right, -1 left
    uint8_t kind;           // CH_* for players, E_* for enemies
    uint8_t combo;          // 0-2: the step of the three-hit combo
    bool    queued;         // attack pressed during a swing: chain the next
    uint8_t comboWait;      // frames left to continue the combo
    uint8_t flash;          // frames of white hit flash
    uint8_t invuln;         // frames of no damage
    uint8_t hitMask;        // enemies this swing has already hit
    uint8_t cool;           // frames until it may attack again (enemies); lying-down time
    uint8_t meter;          // players: the special bar, 0-100
    int8_t  grab;           // the brawler: the enemy being held, or -1
    int16_t vy;             // a thrown enemy's sideways speed
    bool    airUsed;        // one air attack per jump
    bool    alive;
    bool    inView;         // an enemy that has walked on screen (stays on it)
    bool    engaged;        // an enemy holding one of the two attack slots
    int8_t  side;           // which side of the player an enemy aims for
    int16_t angle;          // the arm's angle while attacking
    int16_t lastAngle;      // last frame's, for the swing trail
};

static const uint8_t MAXE = 6;      // enemies on screen
static const uint8_t MAXS = 4;      // thrown things
static const uint8_t MAXFX = 6;     // hit sparks
static const uint8_t MAXP = 4;      // players (over the radio)

struct Shot { int32_t x, y, z; int16_t vx; uint8_t t; bool alive; bool rock; };
struct Spark { int16_t x, y; uint8_t t; uint8_t big; };

// The pirate ship's cannons (stage 3's boss fight): one ball at a time.
enum : uint8_t { CN_WAIT, CN_WARN, CN_FALL, CN_BOOM };
struct Cannon { uint8_t state; uint16_t t, warn; int32_t x, y, z; };

// A wave: when the camera reaches lockX it stops until these are beaten.
// Letters: g goon, t wrench thrower, c caveman, r rock thrower, B / K bosses.
struct Wave { uint16_t lockX; const char *who; };
struct Stage {
    const char *title;      // "STAGE 1"
    const char *era;        // "2026 A.D."
    const char *place;      // "THE CITY"
    uint8_t scene;          // which background to draw
    uint16_t length;        // px of street
    uint8_t nWaves;
    const Wave *waves;
    const uint16_t *pal;    // slots 1-7
    uint8_t crystal;        // what ends it: 0 the time portal, 1 a red diamond, 2 a yellow orb,
                            // 3 the cloaked figure (the castle's ending)
};
extern const Stage STAGES[];
extern const uint8_t STAGE_COUNT;

// Sound requests from a tick (bits), played by the sketch.
enum : uint16_t { SND_SWING = 1, SND_HIT = 2, SND_HURT = 4, SND_KO = 8, SND_JUMP = 16,
                  SND_SPECIAL = 32, SND_CLEAR = 64, SND_THROW = 128, SND_BOSS = 256,
                  SND_PORTAL = 512, SND_LAND = 1024, SND_SCREECH = 2048, SND_GRAB = 4096,
                  SND_ALARM = 8192, SND_BOOM = 16384 };

struct State {
    uint8_t screen;
    uint8_t stage;
    uint8_t pick;               // the character chosen
    Fighter p;                  // player 1 (co-op will add a second)
    uint8_t lives;
    uint32_t score;
    Fighter e[MAXE];
    Shot s[MAXS];
    Spark fx[MAXFX];
    int16_t camX;               // px
    uint8_t wave;               // the next wave to trigger
    bool    locked;             // a wave is on: the camera holds
    const char *spawnLeft;      // the wave's enemies still to come in
    uint8_t goTimer;            // "GO ->" after a wave
    uint8_t shake;
    uint8_t outro;              // after the boss: clear, the portal, the jump
    uint16_t timer;             // frames on this screen
    uint8_t bossIdx;            // 0xFF: no boss on
    Cannon  cannon;
    uint16_t snd;
    uint32_t frame;

    // Multiplayer (Net.cpp). Solo is the same with online false and host true.
    // The host's console runs the enemies, the waves and the camera; every
    // console runs its own hero, and hears everyone else's.
    bool    online, host;
    uint8_t me;                 // my slot, 0-3 (the host is 0)
    uint8_t nPlayers;           // at the start of the game: sets the difficulty
    uint16_t diff;              // percent: 100, 125, 150, 200 for 1-4 players
    uint8_t run;                // which game (a continue is a new one)
    bool    out;                // out of lives (multiplayer): back next stage
    Fighter mate[MAXP];         // the other players, by slot (mate[me] unused)
    bool    matePresent[MAXP], mateOut[MAXP];
    uint8_t mateLives[MAXP];
    uint8_t harm[MAXP], kdc[MAXP];      // host: damage done to each player, ever (and knockdowns)
    uint8_t dealt[MAXE], kdn[MAXE];     // guest: damage I've done to each enemy slot, ever (and knockdowns)
    uint8_t gens;                       // a bit per enemy slot, flipped at each spawn
    const char *extraFrom;              // the wave's start, for its extra enemies
    uint8_t extra;                      // extra enemies still to come (more players)
    int8_t  tapDir;                     // running: the last left/right tap,
    uint8_t tapT;                       //   frames since it,
    bool    running;                    //   and whether a double tap set you running
};
extern State S;

void newGame(uint8_t pick);
void startStage(uint8_t st);
void tick(uint8_t held, uint8_t hit);
int  reachOf(const Fighter &f);
uint8_t weaponOf(const Fighter &f);
const Swing *swingOf(const Fighter &f);
bool isPlayer(const Fighter &f);
bool isMate(const Fighter &f);
int  mateSlot(const Fighter &f);
void hurtBy(int32_t fromX, Fighter &t, int dmg, uint8_t kd);   // damage the host said I took
void applyHit(Fighter &a, uint8_t idx, int dmg, uint8_t kd);    // host: a guest's hit on enemy idx
void startStageMp(uint8_t st, bool freshRun);
uint16_t hpFor(uint8_t kind);
void enemyLook(Fighter &e);
void poseSwing(Fighter &f);     // the arm's angle from a swing's clock
// The castle's ending, in frames of S.timer while S.outro is 3.
enum : uint16_t { CS_PORTAL = 40, CS_WALK = 70, CS_STRIKE = 104, CS_TURN = 115, CS_HIT = 125, CS_TALK = 140,
                  CS_LEAVE = 260, CS_FOLLOW = 300, CS_GONE = 330, CS_END = 360 };     // a guest: an enemy's arm angle, worked out from its swing and clock
int16_t sin256(int16_t a);      // -64..64
int16_t cos256(int16_t a);

// Portal for the outro, in world px (for drawing).
extern int16_t portalX, portalY;

// The special bar: what the special and the brawler's throw cost.
static const uint8_t METER_FULL = 100, METER_THROW = 75;

}  // namespace tb
