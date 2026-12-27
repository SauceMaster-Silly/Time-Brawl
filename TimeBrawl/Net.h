// TIME BRAWL: multiplayer over LoRa, for up to four (Link.h has the wiring).
//
// The lobby: everyone with the same 3-digit code (000 is public) finds each
// other. The first one there becomes the host; the rest join it by waiting.
// Each picks a hero nobody else has, and the host starts when all are ready.
//
// The game: the host's console runs the enemies, waves, camera and cannons,
// and says how things are a few times a second. Each guest answers in its own
// turn (slot), so nobody talks at once, with where its hero is and the damage
// it has done. Everyone hears everyone, so the guests see each other too.
#pragma once
#include <stdint.h>

namespace net {
enum Status : uint8_t { OFF, NO_RADIO, SEARCHING, HOSTING, JOINED };
struct Member { uint16_t nonce; uint8_t pick; bool locked, here; uint16_t heard; };

extern Member roster[4];        // by slot; slot 0 is the host
extern uint8_t status, mySlot, myPick;
extern bool myLocked, radioOn;
extern uint16_t code;

bool openLobby(uint16_t code);  // the radio up and into the lobby; false: no radio
bool lobby(uint8_t held, uint8_t hit);   // each frame in the lobby; true: the game has started
void game();                    // each frame of an online game, whatever the screen
void leave();                   // goodbye, and back to playing alone
void poll();                    // keeps the radio going when nothing else is
void service();                 // listen and talk: call as often as possible (between frames too)
bool taken(uint8_t hero);       // locked in by someone else
uint8_t count();                // players in the lobby
bool ready();                   // the host could start now
bool weak();                    // a guest that hasn't heard the host for a while
int debug(char *b, int n);      // a line about the radio, for test scripts (say M)
}
