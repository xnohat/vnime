# vnime — Vietnamese typing on the M5 CardputerZero

[Tiếng Việt](README.vi.md)

Type Vietnamese (Telex or VNI) everywhere on the device: the terminal, the browser, the launcher, and Claude Code running in the terminal.

---

## Install

**Easiest:** with the [optimize-cardputer-zero](https://github.com/xnohat/optimize-cardputer-zero) toolkit:

```
sudo ./cardputer-optimize.sh
```

In the menu pick:

1. **Vietnamese typing (vnimed)** → *Install or update*
2. **ZeroTerm** and **ZeroBrowser** → *Install or update* (ZeroTerm 0.1.9+, ZeroBrowser 0.1.8+ are needed)
3. **Launcher with Alt+Tab** → *Build and install* (so the launcher shows the letters)

Or from the command line:

```
sudo ./cardputer-optimize.sh install-vnimed
sudo ./cardputer-optimize.sh install-zeroterm
sudo ./cardputer-optimize.sh install-zerobrowser
sudo ./cardputer-optimize.sh install-launcher
```

**By hand:** download `vnimed_*_arm64.deb` from [Releases](https://github.com/xnohat/vnime/releases), then:

```
sudo apt install ./vnimed_0.2.0_arm64.deb
```

vnimed starts at once and at every boot. Vietnamese is **off** after a fresh install.

---

## How to use

| Key | Action |
|---|---|
| **Alt+Z** | Vietnamese on / off |
| **Alt+K** | Switch Telex ↔ VNI (also turns it on) |
| **Ctrl+Alt+Backspace** | Emergency stop: vnimed quits and the keyboard is as before |

Alt may be **held**, or **tapped first** and then the key (like in ZeroTerm).

**On or off?** Look at the top-right corner of the screen.

- Red **VN**: on, Telex.
- Red **VNI**: on, VNI.
- Nothing: off. A grey **EN** flashes for a second when you turn it off.

### Telex

| Type | Get | | Type | Get |
|---|---|---|---|---|
| `aa` | â | | `s` | sắc (á) |
| `aw` | ă | | `f` | huyền (à) |
| `ee` | ê | | `r` | hỏi (ả) |
| `oo` | ô | | `x` | ngã (ã) |
| `ow` | ơ | | `j` | nặng (ạ) |
| `uw` or `w` | ư | | `z` | remove the tone |
| `dd` | đ | | `ww` | a plain w |

Examples: `Vieejt Nam` → Việt Nam, `dduowcj` → được, `nguwowif` → người.

### VNI

| Type | Get | | Type | Get |
|---|---|---|---|---|
| `6` | circumflex (â ê ô) | | `1` | sắc |
| `7` | horn (ơ ư) | | `2` | huyền |
| `8` | breve (ă) | | `3` | hỏi |
| `9` | đ | | `4` | ngã |
| | | | `5` | nặng |
| | | | `0` | remove the tone |

Example: `Vie65t Nam` → Việt Nam, `d9u7o7c5` → được.

### Tips

- **Marks can go at the end of the word:** `hoaf` → hòa, then `n` → hoàn (the tone moves by itself).
- **A mark typed twice gives the key itself:** `ass` → as, `aaa` → aa, `ww` → w.
- **English words are kept:** `work`, `web`, `window`, `system` are not changed. A few words that happen to be valid Vietnamese still change (`test` → tét): turn it off with Alt+Z.
- **Commands, code, vim:** better with Vietnamese off (Alt+Z).

---

## Which apps?

| App | Vietnamese letters |
|---|---|
| ZeroTerm 0.1.9+ (bash, nano, vim, Claude Code…) | ✅ |
| ZeroBrowser 0.1.8+ (page fields, address bar, find bar) | ✅ |
| Alt+Tab launcher (Wi-Fi, Bluetooth, SSH fields…) | ✅ |
| Other M5 apps (Calculator, Files, IPTV…) | ❌ |

For apps without support, **turn Vietnamese off (Alt+Z) first**. While it is off vnimed does not touch the keyboard and every app works as usual.

---

## Troubleshooting

| Problem | Fix |
|---|---|
| An app gets no keys | Is the red VN tag showing? Press Alt+Z to turn it off. |
| Keyboard acts strange | Press **Ctrl+Alt+Backspace**. Start again: `sudo systemctl start vnimed` |
| Boxes instead of letters | Update ZeroTerm to 0.1.9+ |
| Remove it | `sudo ./cardputer-optimize.sh remove-vnimed` or `sudo apt remove vnimed` |

State: `systemctl status vnimed` or `cat /run/vnimed.state` (`off`, `telex`, `vni`).

---

## How it works (for developers)

There is no X11/Wayland here: every app reads key codes from `/dev/input` and turns them into characters itself. The kernel only carries key codes and there is none for "ồ", so a kernel driver could not do more than a userspace daemon.

- **Off:** vnimed only listens for Alt+Z and does not hold the keyboard. Every app reads the real keyboard.
- **On:** vnimed grabs the real keyboard (`EVIOCGRAB`) and replays keys on a virtual one, `vnimed tca8418c` (uinput). To fix up a word it sends Backspace, then the new letters:
  - ASCII as normal keys;
  - Vietnamese letters as special key code sequences (see `vnkeys.h`), 7 events per letter, because an evdev client buffer holds only 64.
- Grab and release only happen when no key is down, so no app is left with a key stuck.
- The VN/VNI tag is drawn straight into `/dev/fb0`, over whatever app runs.

| File | What |
|---|---|
| `vnime.c`, `vnime.h` | Telex/VNI engine, plain C, no dependencies. Reusable in other apps. |
| `vnimed.c` | The system-wide daemon |
| `vnkeys.h` | How letters are encoded as key codes, and the decoder apps use |
| `test.c`, `test_vnimed.py`, `zt_e2e.py` | Engine, daemon and real ZeroTerm tests |

```
make check     # engine and daemon tests
make deb       # build vnimed_*.deb
```

**Add vnimed support to your app:** include `vnkeys.h` and feed every key code to `vnk_feed()`. It returns 1 for a character and 2 for an on/off change. See ZeroTerm's `src/input.c`.
