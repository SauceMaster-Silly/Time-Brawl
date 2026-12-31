#!/usr/bin/env python3
"""Run 2-4 TIME BRAWL consoles in the simulator at once, joined by tools/linkhub.py.

    python3 tools/mprun.py OUTDIR SCRIPT0 SCRIPT1 [SCRIPT2 SCRIPT3]

Each script drives one console (as `chgame run` does); console k's pictures
go in OUTDIR/k. Needs the CHGame repository's tools on the path ($CHGAME_REPO,
default ../sdk next to this game).
"""
import os
import subprocess
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REPO = os.environ.get("CHGAME_REPO", os.path.join(ROOT, "..", "sdk"))
sys.path.insert(0, os.path.join(REPO, "tools", "chsim"))


def main():
    out, scripts = sys.argv[1], sys.argv[2:]
    from chsim import build
    exe = build(ROOT, [])
    sock = os.path.join(tempfile.mkdtemp(), "air")
    hub = subprocess.Popen([sys.executable, os.path.join(HERE, "linkhub.py"), sock, str(len(scripts))])
    procs = []
    for k, sc in enumerate(scripts):
        env = dict(os.environ, TB_LINK=sock, TB_NODE=str(k))
        code = ("import sys; sys.path.insert(0, %r)\n"
                "from chdrivelib import Driver, SimTransport\n"
                "t = SimTransport(%r); d = Driver(t, '')\n"
                "try:\n    d.run(%r, %r)\nfinally:\n    t.close()\n"
                "print('ok node %d')\n") % (os.path.join(REPO, "tools", "chsim"), str(exe), sc, os.path.join(out, str(k)), k)
        procs.append(subprocess.Popen([sys.executable, "-c", code], env=env))
    rc = max(p.wait() for p in procs)
    try:
        hub.wait(timeout=30)
    except subprocess.TimeoutExpired:
        hub.kill()
    sys.exit(rc)


if __name__ == "__main__":
    main()
