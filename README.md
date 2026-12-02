# vnime / vnimed — Vietnamese input for the M5 CardputerZero

- `vnime.c`, `vnime.h`: the engine (Telex + VNI), plain C, no dependencies. `test.c` has 80+ cases.
- `vnimed.c`: system-wide daemon. `vnkeys.h`: how it hands text to applications.

## Why a daemon and not a kernel driver

There is no X11/Wayland here: every app (APPLaunch, zeroterm, zerobrowser, M5 apps) reads key
codes from `/dev/input` and turns them into characters itself. The kernel can only carry key
codes, and there is no key code for "ồ", so an in-kernel input filter could do no more than a
userspace uinput daemon, with more risk. The text has to be understood by the apps either way.

## How it works

`vnimed` grabs the built-in keyboard (`EVIOCGRAB`) and re-creates it with uinput as
`vnimed tca8418c`. Keys pass through unchanged. With Vietnamese input on, when the engine
rewrites a word it sends Backspace presses, then the new letters: ASCII as ordinary keys, other
characters as `VNK_MARK` + two base-32 digit keys (see `vnkeys.h`, one input frame of 7
events per character; evdev client buffers hold only 64 events).

Apps that understand it: zeroterm ≥ 0.1.9, zerobrowser ≥ 0.1.8, APPLaunch built with
`cp0_lvgl/src/cp0/cp0_lvgl_keyboard.c` from this work (it switches to the virtual keyboard
when vnimed appears and back when it goes). Their own built-in input methods step aside
while vnimed runs. Other apps get the ASCII keys and Backspace but not the Vietnamese letters,
so keep Vietnamese input off in those.

| Key | Action |
|---|---|
| Alt+Z | Vietnamese on / off (state in `/run/vnimed.state`, kept in `/var/lib/vnimed/state`) |
| Alt+K | Telex ↔ VNI (turns it on) |
| Ctrl+Alt+Backspace | emergency exit: vnimed stops and the real keyboard is free again |

Alt may be held or tapped first, like in zeroterm.

## Build, test, install

```
make check        # engine tests + vnimed --stdio tests
make deb          # vnimed_0.1.0_arm64.deb: /usr/sbin/vnimed + vnimed.service
```

`vnimed --stdio` reads `struct input_event` on stdin and writes the result on stdout, for
tests without root or a keyboard. `zt_e2e.py` runs zeroterm headless with the built-in IME.
