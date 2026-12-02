#!/usr/bin/env python3
"""Feeds key presses to `vnimed --stdio` and replays its output like an app would
(US letters, Backspace, VNK sequences), checking the resulting text."""
import struct, subprocess, sys, os
EV = "llHHi"; SZ = struct.calcsize(EV)
K = dict(BS=14, SPACE=57, SHIFT=42, ALT=56, CTRL=29, ENTER=28)
ROWS = {16: "qwertyuiop", 30: "asdfghjkl", 44: "zxcvbnm", 2: "1234567890"}
CODE = {c: b + i for b, s in ROWS.items() for i, c in enumerate(s)}
CHAR = {v: k for k, v in CODE.items()}
DIG = [0x237, 0x238, 0x239, 0x23a, 0x23b, 0x23c, 0x23d, 0x23e, 0x23f, 0x254, 0x255, 0x256, 0x257, 0x258, 0x259,
       0x25a, 0x25b, 0x25c, 0x25d, 0x25e, 0x25f, 0x28a, 0x28b, 0x28c, 0x28d, 0x28e, 0x28f, 0x2ae, 0x2af, 0x2b6,
       0x2b7, 0x2be]

def run(script, state="/tmp/vnimed-test-state"):
    evs = []
    def k(code, v): evs.append(struct.pack(EV, 0, 0, 1, code, v)); evs.append(struct.pack(EV, 0, 0, 0, 0, 0))
    for item in script:
        if isinstance(item, tuple):             # (modifier, key)
            k(K[item[0]], 1); k(CODE[item[1]], 1); k(CODE[item[1]], 0); k(K[item[0]], 0)
            continue
        for c in item:
            if c == "<": k(K["BS"], 1); k(K["BS"], 0)
            elif c == " ": k(K["SPACE"], 1); k(K["SPACE"], 0)
            elif c.isupper(): k(K["SHIFT"], 1); k(CODE[c.lower()], 1); k(CODE[c.lower()], 0); k(K["SHIFT"], 0)
            else: k(CODE[c], 1); k(CODE[c], 0)
    out = subprocess.run([os.path.join(os.path.dirname(os.path.abspath(__file__)), "vnimed"), "--stdio", "--state", state],
                         input=b"".join(evs), capture_output=True).stdout
    text, shift, seq, state_ev, down, ctl = "", 0, None, [], set(), False
    for i in range(0, len(out), SZ):
        _, _, t, code, v = struct.unpack(EV, out[i:i + SZ])
        if t != 1: continue
        if code == 42: shift = v != 0; continue
        if code in (29, 56): ctl = v != 0; continue
        if v == 0:
            down.discard(code); continue
        down.add(code)
        nib = DIG.index(code) if code in DIG else -1
        if code == 0x233: seq = []; continue
        if nib >= 0 and seq is not None:
            seq.append(nib)
            if len(seq) == 2:
                i = seq[0] * 32 + seq[1]; text += chr(i if i < 0x200 else i - 0x200 + 0x1E00); seq = None
            continue
        if 0x234 <= code <= 0x236: state_ev.append(code); continue
        if code == 14: text = text[:-1]
        elif code == 57: text += " "
        elif code in CHAR and not ctl: text += CHAR[code].upper() if shift else CHAR[code]
    return text, state_ev

fails = 0
def check(script, want):
    global fails
    got, _ = run(script)
    ok = got == want; fails += not ok
    print("ok  " if ok else "FAIL", repr(got), "" if ok else "want %r" % want)

if os.path.exists("/tmp/vnimed-test-state"): os.remove("/tmp/vnimed-test-state")
check(["tieengs"], "tieengs")                                           # off by default
open("/tmp/vnimed-test-state", "w").write("telex\n")
check(["Tieengs Vieejt rooif wwork hoafn<"], "Tiếng Việt rồi work hòa")
check(["dduowcj nguwowif"], "được người")
check([("ALT", "z"), "tieengs"], "tieengs")                             # Alt+Z off
check([("CTRL", "a"), "ab"], "ab")
open("/tmp/vnimed-test-state", "w").write("vni\n")
check(["Vie65t Nam d9u7o7c5"], "Việt Nam được")
open("/tmp/vnimed-test-state", "w").write("off\n")
check([("ALT", "k"), "Vie65t"], "Việt")                                 # Alt+K turns VNI on
open("/tmp/vnimed-test-state", "w").write("telex\n")
check(["Wwork WWORK tww"], "Work WORK tw")                               # restores keep case
sys.exit(fails)
