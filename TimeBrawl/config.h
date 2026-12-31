// TIME BRAWL: build switches and the palette slots.
#pragma once
#include <chgame/Config.h>

#define TB_VERSION "1.0.1"
#define TB_FPS     30           // logic and drawing rate

// Sixteen colours. Slots 1-7 are the scenery and change with each era;
// the rest belong to the characters and stay put.
enum : uint8_t {
    C_BLACK = 0,
    C_SKY,          // scenery: sky
    C_FAR,          //          far layer (skyline, mountains)
    C_NEAR,         //          near layer (buildings, jungle)
    C_GLOW,         //          windows, road lines, lava
    C_FLOOR,        //          sidewalk, dirt
    C_FLOOR2,       //          street, darker ground
    C_TRIM,         //          curb, rocks
    C_DARK,         // shading, hair, the top hat
    C_SKIN,
    C_WHITE,
    C_RED,
    C_GOLD,
    C_P1,           // the swordsman
    C_P2,           // the gentleman
    C_ENEMY,        // time goons
};
