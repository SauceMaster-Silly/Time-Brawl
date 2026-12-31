// See Link.h. Taken from Gunn Co. (github.com/bitb4nger/GunnCo), whose radio
// code was tested on the real E220s; only the packet size is bigger here.
// What the bench tests for Vector Zone taught is kept: M1 (PC3)
// goes through the WCH library, the settings are written in one saved command,
// with 50 ms of quiet between commands, and the first packet after leaving
// config mode is lost, so one is thrown away.
#pragma GCC optimize("Os")
#include "Link.h"
#if !defined(CHSIM) && !defined(ARDUINO_CHGAME_REV1)
#include <Arduino.h>
#include <string.h>

static const uint8_t RING = 128;                            // (a power of two, more than a packet)
static volatile uint8_t ring[RING], head, tail;
static volatile uint8_t txAt, txN;
static uint8_t tx[lora::MOST + 3];

extern "C" void USART2_IRQHandler(void) __attribute__((interrupt));
extern "C" void USART2_IRQHandler(void) {
    uint32_t s = USART2->STATR;
    if (s & (USART_FLAG_RXNE | USART_FLAG_ORE)) {           // reading both clears an overrun too
        uint8_t c = (uint8_t)USART2->DATAR, n = (head + 1) & (RING - 1);
        if ((s & USART_FLAG_RXNE) && n != tail) { ring[head] = c; head = n; }
    }
    if ((USART2->CTLR1 & USART_CTLR1_TXEIE) && (s & USART_FLAG_TXE)) {
        if (txAt < txN) USART2->DATAR = tx[txAt++];
        else USART2->CTLR1 &= (uint16_t)~USART_CTLR1_TXEIE;
    }
}

namespace lora {

static int rx() {
    if (head == tail) return -1;
    uint8_t c = ring[tail];
    tail = (tail + 1) & (RING - 1);
    return c;
}
static void push(int n) { txAt = 0; txN = (uint8_t)n; USART2->CTLR1 |= USART_CTLR1_TXEIE; }
static void idle() { for (int i = 0; i < 1000 && digitalRead(PA0) == LOW; i++) delay(1); }
static void mode(bool config) {
    idle();
    GPIO_WriteBit(GPIOC, GPIO_Pin_3, config ? Bit_SET : Bit_RESET);
    digitalWrite(PC0, config ? HIGH : LOW);
    delay(15);
    idle();
}
// Sends tx's first n bytes; the answer (as long as want) goes in tx too.
static bool command(int n, int want) {
    idle();
    delay(50);
    tail = head;
    push(n);
    delay(n + 5);                                           // (a byte takes 1.04 ms)
    int got = 0;
    for (int i = 0; i < 300 && got < want; i++) {
        for (int c; got < want && (c = rx()) >= 0;) tx[got++] = (uint8_t)c;
        delay(1);
    }
    return got == want && tx[0] == 0xC1;
}

bool begin() {
    // 9600 baud, 62.5k on the air; 10 dBm; channel 65: 915.125 MHz; transparent.
    static const uint8_t WANT[8] = { 0, 0, 0x67, 0x03, 65, 0x03, 0, 0 };
    pinMode(PC0, OUTPUT); digitalWrite(PC0, LOW);
    pinMode(PA0, INPUT_PULLUP);
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC;
    RCC->APB1PCENR |= RCC_APB1Periph_USART2;
    GPIO_InitTypeDef g;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin = GPIO_Pin_3; g.GPIO_Mode = GPIO_Mode_Out_PP; GPIO_Init(GPIOC, &g);
    g.GPIO_Mode = GPIO_Mode_IPU; GPIO_Init(GPIOA, &g);
    g.GPIO_Pin = GPIO_Pin_2; g.GPIO_Mode = GPIO_Mode_AF_PP; GPIO_Init(GPIOA, &g);
    NVIC_DisableIRQ(USART2_IRQn);
    head = tail = txAt = txN = 0;
    USART2->CTLR2 = 0; USART2->CTLR3 = 0;                   // 8N1, no flow control
    USART2->BRR = 48000000 / 9600;
    USART2->CTLR1 = USART_CTLR1_UE | USART_CTLR1_TE | USART_CTLR1_RE | USART_CTLR1_RXNEIE;
    NVIC_EnableIRQ(USART2_IRQn);
    delay(100);

    mode(true);
    tx[0] = 0xC1; tx[1] = 0; tx[2] = 6;
    bool ok = command(3, 9);
    if (ok && memcmp(tx + 3, WANT, 6)) {
        tx[0] = 0xC0; tx[1] = 0; tx[2] = 8; memcpy(tx + 3, WANT, 8);
        ok = command(11, 11) && !memcmp(tx + 3, WANT, 6);
    }
    mode(false);
    if (!ok) return false;
    delay(1000);
    idle();
    memset(tx, 0, 3); push(3);
    delay(100);
    tail = head;
    return true;
}

static uint8_t crc8(uint8_t c, uint8_t b) {
    c ^= b;
    for (int i = 0; i < 8; i++) c = (uint8_t)(c << 1 ^ (c & 128 ? 7 : 0));
    return c;
}
bool send(const uint8_t *p, int n) {
    if (txAt < txN) return false;
    tx[0] = 0xB6; tx[1] = (uint8_t)n; memcpy(tx + 2, p, (size_t)n);
    uint8_t c = 0;
    for (int i = 1; i < n + 2; i++) c = crc8(c, tx[i]);
    tx[n + 2] = c;
    push(n + 3);
    return true;
}
int recv(uint8_t *out) {                                    // a packet can come in pieces
    static uint8_t in[MOST], n, at, crc;                    // at: 0 hunting, 1 the length, then the bytes and the CRC
    for (int c; (c = rx()) >= 0;) {
        if (!at) { at = c == 0xB6; continue; }
        if (at == 1) { if (c < 1 || c > MOST) { at = 0; continue; } n = (uint8_t)c; crc = crc8(0, n); at = 2; continue; }
        if (at < n + 2) { in[at++ - 2] = (uint8_t)c; crc = crc8(crc, (uint8_t)c); continue; }
        at = 0;
        if (c == crc) { memcpy(out, in, n); return n; }
    }
    return 0;
}
uint32_t entropy() {
    const volatile uint32_t *id = (const volatile uint32_t *)0x1FFFF7E8;       // the chip's own number
    return (id[0] ^ id[1] * 2654435761u ^ id[2] * 40503u) + micros() * 7919u;
}
}
#elif !defined(CHSIM)
// Rev1 boards: the radio's pins on Rev0 (PC0, PC3) are Rev1's left and right
// buttons, and Rev1 has no GPIO header, so no radio here: online play says
// there's no radio, and everything else plays as usual.
#include <Arduino.h>
namespace lora {
bool begin() { return false; }
bool send(const uint8_t *, int) { return false; }
int recv(uint8_t *) { return 0; }
uint32_t entropy() { return micros(); }
}
#else
// The simulator: up to four of them, joined through tools/linkhub.py (the
// socket in $TB_LINK; $TB_NODE is 0-3), kept in step 5 ms of game time at a
// time. The hub plays the air: a packet takes as long as its bytes take at
// 9600 baud, and two at once spoil each other, as they do on the radio.
#include <Arduino.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
namespace lora {
struct Frame { uint8_t n, b[MOST]; };
static int fd = -1;
static bool gone;
static uint32_t ticks, base, busyTo;
static Frame out, inq[8];
static int nq;
static bool has;
static uint32_t now() { return (uint32_t)(micros() - base) / 5000; }
static void all(void *p, size_t n, bool wr) {
    uint8_t *b = (uint8_t *)p;
    while (n && !gone) {
        ssize_t k = wr ? ::send(fd, b, n, MSG_NOSIGNAL) : ::recv(fd, b, n, 0);
        if (k <= 0) { gone = true; return; }
        b += k; n -= (size_t)k;
    }
}
static void sync() {
    if (fd < 0) return;
    while (ticks < now() && !gone) {
        ticks++;
        Frame f;
        if (!has) out.n = 0;
        has = false;
        all(&out, sizeof out, true);
        all(&f, sizeof f, false);
        if (f.n && nq < 8) inq[nq++] = f;
    }
}
bool begin() {
    const char *p = getenv("TB_LINK");
    if (!p) return false;
    if (fd >= 0) return true;
    sockaddr_un a; memset(&a, 0, sizeof a); a.sun_family = AF_UNIX; strncpy(a.sun_path, p, sizeof a.sun_path - 1);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    for (int i = 0; i < 600 && connect(fd, (sockaddr *)&a, sizeof a); i++) usleep(50000);
    uint8_t node = (uint8_t)atoi(getenv("TB_NODE") ? getenv("TB_NODE") : "0");
    all(&node, 1, true);
    base = micros(); ticks = busyTo = 0; nq = 0;
    return true;
}
bool send(const uint8_t *p, int n) {
    sync();
    if (has || ticks < busyTo) return false;
    has = true; out.n = (uint8_t)n; memcpy(out.b, p, (size_t)n);
    busyTo = ticks + ((uint32_t)(n + 3) * 104 + 499) / 500;       // its bytes at 9600 baud
    return true;
}
int recv(uint8_t *o) {
    sync();
    if (!nq) return 0;
    int n = inq[0].n; memcpy(o, inq[0].b, (size_t)n);
    nq--; memmove(inq, inq + 1, sizeof(Frame) * (size_t)nq);
    return n;
}
uint32_t entropy() { return 7777u + 31337u * (uint32_t)atoi(getenv("TB_NODE") ? getenv("TB_NODE") : "0"); }
}
#endif
