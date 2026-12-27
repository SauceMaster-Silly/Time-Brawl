// TIME BRAWL: drawing.
#pragma once
#include <stdint.h>

extern const uint16_t PALETTE[16];
void eraPalette(uint8_t stage);
void renderTitle(uint32_t f);
void renderCharSel(uint8_t sel, uint32_t f);
void renderCard(uint16_t t);
void renderPlay(uint32_t f);
void renderPause();
void renderOver(uint16_t t);
void renderEnding(uint16_t t);
void renderCode(const uint8_t *digits, uint8_t cursor, bool noRadio, uint32_t f);
void renderLobby(uint32_t f);
