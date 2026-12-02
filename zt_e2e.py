#!/usr/bin/env python3
"""End-to-end: run zeroterm headless, type Vietnamese into bash with Telex and VNI,
let bash write the line to a file and compare the real bytes."""
import importlib.util, os, sys, time

spec = importlib.util.spec_from_file_location("zt", os.path.expanduser("~/zeroterm/tools/zt-test.py"))
zt = importlib.util.module_from_spec(spec); spec.loader.exec_module(zt)

out = "/tmp/vnime_out.txt"
if os.path.exists(out): os.remove(out)
t = zt.ZT()
fails = 0

def check(want, label):
    global fails
    time.sleep(0.5)
    got = open(out, encoding="utf-8").read().rstrip("\n") if os.path.exists(out) else "<no file>"
    ok = got == want
    fails += not ok
    print(("ok  " if ok else "FAIL") + f" {label}: {got!r}" + ("" if ok else f" want {want!r}"))

t.key(zt.CODE["z"], ("ALT",)); time.sleep(0.3)          # Vietnamese on (Telex)
t.shot("/tmp/vnime_on.png")
t.type("echo Vieejt Nam tieengs dduowcj nguwowif hoafn")
t.key("BS"); time.sleep(0.2)                             # hoàn -> hòa
t.type(" > /tmp/vnime_out.txt\n")
check("Việt Nam tiếng được người hòa", "telex + backspace")
t.shot("/tmp/vnime_telex.png")

t.key(zt.CODE["k"], ("ALT",)); time.sleep(0.3)          # switch to VNI
t.type("echo Vie65t Nam d9u7o7c5 nguoi72 > /tmp/vnime_out.txt\n")
check("Việt Nam được người", "vni")

t.key(zt.CODE["z"], ("ALT",)); time.sleep(0.3)          # off: plain English again
t.type("echo tieengs > /tmp/vnime_out.txt\n")
check("tieengs", "off")

t.key("HELP"); time.sleep(0.4)
t.shot("/tmp/vnime_menu.png")
t.close()
print("cfg:", open(t.dir + "/cfg/zeroterm/config").read().replace("\n", " "))
sys.exit(1 if fails else 0)
