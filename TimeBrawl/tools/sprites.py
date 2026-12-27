#!/usr/bin/env python3
"""The sprites as text art. Run it to regenerate Sprites.h and docs/sprites.png.

Each character in the art is a role, which the game colours per actor:
  .  clear        o  outline       M  main colour    d  shade
  s  skin         w  white         a  accent         h  hair / hat
Bodies face right, from the shoulders down; heads sit on top of them.
The front arm and the weapon are drawn by the code, so one body serves
every attack.
"""
import os

ROLES = {'.': 0, 'o': 1, 'M': 2, 'd': 3, 's': 4, 'w': 5, 'a': 6, 'h': 7}

BODY = {
 "STAND": [
  "...oooooo...",
  "..oMMMMMMo..",
  ".oMMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMo..",
  "..oaaaaaao..",
  "..odMMMMMo..",
  "..odMMoMMo..",
  "..odMo.oMo..",
  "..odMo.oMo..",
  "..odMo.oMo..",
  "..odMo.oMo..",
  "..oaao.oaao.",
  "..oaaao.oaaao",
  "...ooo...ooo",
 ],
 "WALK1": [
  "...oooooo...",
  "..oMMMMMMo..",
  ".oMMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMo..",
  "..oaaaaaao..",
  "..odMMMMMo..",
  "..odMooMMo..",
  ".odMo..oMo..",
  ".odMo...oMo.",
  "odMo....oMo.",
  "odMo.....oMo",
  "oaao.....oao",
  "oaaao....oaao",
  ".ooo......ooo",
 ],
 "WALK2": [
  "...oooooo...",
  "..oMMMMMMo..",
  ".oMMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMo..",
  "..oaaaaaao..",
  "..odMMMMMo..",
  "..odMMMMo...",
  "...odMMo....",
  "...odMMo....",
  "...odMo.....",
  "...odMo.....",
  "...oaao.....",
  "...oaaao....",
  "....ooo.....",
 ],
 "JUMP": [
  "...oooooo...",
  "..oMMMMMMo..",
  ".oMMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMMo.",
  ".odMMMMMMo..",
  "..oaaaaaao..",
  "..odMMMMMMo.",
  "..odMMooMMMo",
  "..odMo.ooMMo",
  "..oaao..oaao",
  "..oaaao.oaaao",
  "...ooo...ooo",
 ],
 "DOWN": [
  ".....oooooooooooo.....",
  "..ooo.oMMMMMMaMMMMooo.",
  ".ohhhooMMMMMMaMMMMMaao",
  "ohhhhsoMMMMMMaMMMMMaao",
  "ohhssssoddddddddddoooo",
  ".ossso.oooooooooo.....",
  "..ooo.................",
 ],
}

HEAD = {
 # The swordsman: spiky hair and a headband (the accent colour).
 "SWORD": [
  "..h.h.h..",
  ".hhhhhhh.",
  "hhhhhhhhh",
  "haaaaaaaa",
  "hhssssos.",
  "ohsssssso",
  ".ossssso.",
  "..oooss..",
 ],
 # The gentleman: a top hat with a band, and a monocle.
 "CANE": [
  "..ooooo..",
  "..ohhho..",
  "..ohhho..",
  "..oaaao..",
  "ohhhhhhho",
  ".osssows.",
  ".ossssss.",
  "..oooso..",
 ],
 # The brawler: short hair and an eyepatch (its strap round the head).
 "FISTS": [
  "..hhhhh..",
  ".hhhhhhh.",
  "hhhhhhhhh",
  "hhssooooo",
  "ohsssoos.",
  ".osssssso",
  ".osssss..",
  "..oooo...",
 ],
 # The yo-yo kid: a propeller cap (the blades are drawn by the code, so
 # they spin) and glasses.
 "YOYO": [
  "...ooo....",
  "..ohaho...",
  ".ohhhhho..",
  "ohhhhhhhhh",
  "ohowwowwo.",
  ".ossssss..",
  ".osssss...",
  "..oooo....",
 ],
 # Pirates: a bandana (the accent colour) and a beard.
 "PIRATE": [
  "..aaaaa..",
  ".aaaaaaa.",
  "aaaaaaaaa",
  "ahsssos..",
  "ohssssss.",
  ".hhhhhhh.",
  "..hhhhh..",
 ],
 # The pirate captain: a big hat with gold trim, and a beard.
 "CAPTAIN": [
  "...ooo....",
  ".ohhhhho..",
  "ohhhhhhhho",
  "aaaaaaaaaa",
  ".ohsssos..",
  ".osssssso.",
  ".hhhhhhh..",
  "..hhhhh...",
 ],
 # Knights (stage 4): a helmet with a visor slit, and a plume (the accent).
 "KNIGHT": [
  "...aaa...",
  "..ooooo..",
  ".oMMMMMo.",
  "oMMMMMMMo",
  "oMMoooooo",
  "oMMMMMMMo",
  ".oMMMMMo.",
  "..ooooo..",
 ],
 # Axe barbarians: a horned helmet and a beard.
 "AXE": [
  "w.......w",
  "wo.ooo.ow",
  ".owwwwwo.",
  "owwwwwwwo",
  "osssssoso",
  "ossssssso",
  ".ohhhhho.",
  "..hhhhh..",
 ],
 # The king: a crown with jewels, white hair and beard.
 "KING": [
  ".a.a.a.a.",
  ".aaaaaaa.",
  ".awaaawa.",
  "ohsssssh.",
  "ohssssos.",
  ".ohsssss.",
  ".hhhhhhh.",
  "..hhhhh..",
 ],
 # The cloaked figure: a hood, a dark face, glowing yellow eyes.
 "HOOD": [
  "...ooo...",
  "..oMMMo..",
  ".oMMMMMo.",
  ".oMoooMo.",
  ".oMoaoao.",
  ".oMoooooo",
  "..oMMMMo.",
 ],
 # Time goons: a helmet and goggles.
 "GOON": [
  "..ooooo..",
  ".oMMMMMo.",
  "oMMMMMMMo",
  "oMMwwowwo",
  "oMsssssso",
  ".osssss..",
  "..oooo...",
 ],
 # Cavemen: wild hair and a beard.
 "CAVE": [
  ".hh.hhh..",
  "hhhhhhhhh",
  "hhhhhhhhh",
  "hhsssosh.",
  "hhssssss.",
  ".hhhhhhh.",
  "..hhhhh..",
 ],
}

MISC = {
 # Pterodactyls (stage 2): wings up, wings down, and folded for the dive.
 "PTERO_UP": [
  "o.................o..",
  "Mo...............oM..",
  "oMo.............oMo..",
  ".oMMo...ooo...oMMo...",
  "..oMMMooMMdoooMMo....",
  "...ooMMMMMMMMMMoMaa..",
  ".....oodMMMMMoMwMaaaa",
  ".......ooo.oooooo....",
 ],
 "PTERO_DOWN": [
  ".....................",
  "........ooo.....aa...",
  ".......oMMdo..oMaaa..",
  "....oooMMMMMMoMwMaaaa",
  "..ooMMMMMMMMMMMoooo..",
  ".oMMMoodMMMMoooMMo...",
  "oMMo...oooo....oMMo..",
  "Mo...............oMo.",
  "o..................oo",
 ],
 "PTERO_DIVE": [
  "..........aa.",
  "........oMaaa",
  "..ooooooMwMaaaa",
  ".oMMMMMMMoo..",
  "oMMddddMMMo..",
  ".ooMMMMMo....",
  "...ooooo.....",
 ],
}

PAL = {0: None, 1: (0, 0, 0), 2: (60, 100, 230), 3: (30, 40, 70), 4: (240, 180, 120),
       5: (255, 255, 255), 6: (220, 40, 40), 7: (40, 30, 30)}


def pack(rows):
    w = max(len(r) for r in rows)
    h = len(rows)
    out = [w, h]
    for r in rows:
        r = r.ljust(w, '.')
        for c in range(0, w, 2):
            lo = ROLES[r[c]]
            hi = ROLES[r[c + 1]] if c + 1 < w else 0
            out.append(lo | hi << 4)
    return out


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    lines = ["// Generated by tools/sprites.py: don't edit by hand.",
             "// w, h, then two pixels a byte (low nibble first), each a role 0-7.",
             "#pragma once", "#include <stdint.h>", ""]
    sheet = []
    for group, d in (("BODY", BODY), ("HEAD", HEAD), ("SPR", MISC)):
        for name, rows in d.items():
            data = pack(rows)
            lines.append(f"static const uint8_t {group}_{name}[] = {{ " + ", ".join(str(b) for b in data) + " };")
            sheet.append(rows)
    with open(os.path.join(root, "Sprites.h"), "w") as f:
        f.write("\n".join(lines) + "\n")
    try:
        from PIL import Image
    except ImportError:
        return
    s = 6
    W = sum(max(len(r) for r in rows) + 2 for rows in sheet)
    H = max(len(rows) for rows in sheet)
    img = Image.new("RGB", (W * s, H * s), (120, 120, 140))
    x0 = 0
    for rows in sheet:
        for y, r in enumerate(rows):
            for x, ch in enumerate(r):
                c = PAL[ROLES[ch]]
                if c:
                    for dy in range(s):
                        for dx in range(s):
                            img.putpixel(((x0 + x) * s + dx, y * s + dy), c)
        x0 += max(len(r) for r in rows) + 2
    img.save(os.path.join(root, "docs", "sprites.png"))


if __name__ == "__main__":
    main()
