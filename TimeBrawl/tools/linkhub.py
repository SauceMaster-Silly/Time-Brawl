#!/usr/bin/env python3
"""The simulator's air, for up to four TIME BRAWL consoles (Link.cpp's CHSIM side).

    python3 tools/linkhub.py SOCKET N

Each console connects, says which node it is, then every 5 ms of game time
sends a frame (a packet it starts sending, or nothing) and gets one back (a
packet that has finished arriving, or nothing).

The timing is the E220's, as near as is known: the packet goes from the
CHGame to its radio over the wire at 9600 baud (about 1 ms a byte), the radio
waits a moment to see it's all there, sends it at 62.5k on the air, and the
radio at the other end passes it on over its own wire at 9600 baud. So a
packet takes about twice its bytes in milliseconds, plus a little, to arrive.
Two on the air at once spoil each other for everyone, and a radio that's
sending can't hear. A console that leaves just goes quiet.
"""
import os
import socket
import struct
import sys

MOST = 96
FRAME = 1 + MOST


def recv_all(c, n):
    b = b""
    while len(b) < n:
        k = c.recv(n - len(b))
        if not k:
            return None
        b += k
    return b


def main():
    path, n = sys.argv[1], int(sys.argv[2])
    if os.path.exists(path):
        os.unlink(path)
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(path)
    srv.listen(n)
    nodes = {}
    while len(nodes) < n:
        c, _ = srv.accept()
        k = recv_all(c, 1)[0]
        nodes[k] = c
    tick = 0
    air = []            # [start, end, sender, bytes]
    lost = sent = 0
    while nodes:
        frames = {}
        for k, c in list(nodes.items()):
            f = recv_all(c, FRAME)
            if f is None:
                del nodes[k]
                continue
            frames[k] = f
        tick += 1
        for k, f in frames.items():
            if f[0]:
                n = f[0] + 3
                wire = (n * 1.04 + 3) / 5               # into the radio, then its pause (ticks)
                on = (8 + n * 0.13) / 5                 # on the air at 62.5k, with its preamble
                start = tick + wire
                # [air start, air end, sender, bytes, delivered at]
                air.append([start, start + on, k, f[1:1 + f[0]], int(start + on + n * 1.04 / 5 + 0.999)])
                sent += 1
                if os.environ.get('HUBLOG'):
                    print(f'{tick} node{k} sends {chr(f[1])} n={f[0]} air {start:.1f}-{start+on:.1f}', file=sys.stderr)
        out = {k: bytes(FRAME) for k in frames}
        done = [p for p in air if p[4] == tick]
        for p in done:
            clash = any(q is not p and q[0] < p[1] and p[0] < q[1] for q in air)
            if clash:
                lost += 1
                if os.environ.get('HUBLOG'):
                    print(f'{tick} spoiled {chr(p[3][0])} from node{p[2]}', file=sys.stderr)
                continue
            for k in frames:
                if k == p[2]:
                    continue
                if any(q[2] == k and q[0] < p[1] and p[0] < q[1] for q in air if q is not p):
                    continue            # its radio was sending: it can't hear
                out[k] = bytes([len(p[3])]) + p[3] + bytes(MOST - len(p[3]))
        air = [p for p in air if p[4] > tick - 80]
        for k, c in list(nodes.items()):
            if k in out:
                try:
                    c.sendall(out[k])
                except OSError:
                    del nodes[k]
    print(f"linkhub: {sent} packets sent, {lost} spoiled by others on the air at once", file=sys.stderr)


if __name__ == "__main__":
    main()
