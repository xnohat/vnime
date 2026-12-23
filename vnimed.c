/* vnimed - system-wide Vietnamese input (Telex / VNI) for the CardputerZero.
 *
 * Creates a uinput keyboard named "vnimed tca8418c" (the "tca8418" part keeps
 * apps decoding its Sym layer). While Vietnamese input is OFF the real
 * keyboard is left alone and every app reads it as usual. Turning it ON grabs
 * the real keyboard and keys come out of the virtual one instead: unchanged,
 * except that when the engine rewrites a word it sends Backspace presses and
 * then the new letters as VNK_* key sequences (see vnkeys.h), which zeroterm,
 * zerobrowser and the launcher turn back into text. Grab and release happen
 * only when no key is down, so no app is left with a key stuck.
 *
 * While ON, a red VN / VNI pill is drawn in the top-right corner of the
 * framebuffer over whatever app runs; turning it off flashes a grey EN.
 *
 *   Alt+Z  on / off        Alt+K  Telex <-> VNI (turns it on)
 *   Ctrl+Alt+Backspace     emergency exit: give the real keyboard back
 *
 * Modifiers may be held or tapped first (tap = next key, tap twice = locked),
 * like zeroterm. State is kept in /var/lib/vnimed/state and published in
 * /run/vnimed.state.
 *
 * Programs that read other keyboards themselves (zerodesk) can ask for the same
 * switches by writing 'z' (Alt+Z) or 'k' (Alt+K) to /run/vnimed.ctl.
 *
 *   vnimed [-d /dev/input/by-path/platform-3f804000.i2c-event]
 *   vnimed --stdio     test mode: input_event structs in on stdin; out on stdout
 *                      everything an app would see (real keys while released)
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <poll.h>
#include <time.h>
#include <linux/fb.h>
#include <sys/stat.h>
#include <unistd.h>
#include "vnime.h"
#include "vnkeys.h"

#define DEFAULT_DEV "/dev/input/by-path/platform-3f804000.i2c-event"
#define SAVE_DIR "/var/lib/vnimed"
#define SAVE_FILE SAVE_DIR "/state"

static int out_fd = -1, stdio_mode, src_fd = -1;
static int grabbed;             /* the real keyboard is ours (Vietnamese input on) */
static unsigned char down[KEY_MAX + 1];
static int ndown;
static struct vnime ime;
static int ime_on;
static int held[3], sticky[3], tap = -1;    /* shift ctrl alt */
static unsigned char swallow[KEY_MAX + 1];
static const char *state_file = VNK_STATE_FILE, *save_file = SAVE_FILE;
static volatile sig_atomic_t quit;

static const char letters[] = "qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";   /* from KEY_Q = 16 */

static void emit(int type, int code, int value)
{
    struct input_event ev = {0};
    ev.type = type; ev.code = code; ev.value = value;
    if (write(out_fd, &ev, sizeof ev) != sizeof ev && !stdio_mode) perror("vnimed: write");
}

static void key(int code, int value)
{
    emit(EV_KEY, code, value);
    emit(EV_SYN, SYN_REPORT, 0);
}

static void press_release(int code) { emit(EV_KEY, code, 1); emit(EV_KEY, code, 0); }

static void tap_key(int code) { press_release(code); emit(EV_SYN, SYN_REPORT, 0); }

/* the key that types an ASCII letter or digit, 0 if none */
static int ascii_key(unsigned c, int *upper)
{
    *upper = c >= 'A' && c <= 'Z';
    if (*upper) c += 32;
    if (c >= '1' && c <= '9') return KEY_1 + (int)(c - '1');
    if (c == '0') return KEY_0;
    for (int i = 0; i < (int)sizeof letters; i++) if (letters[i] && letters[i] == (char)c) return KEY_Q + i;
    return 0;
}

/* one input frame per character, as few events as possible (evdev buffers are small) */
static void send_char(unsigned cp, int shift_held)
{
    int upper, k = cp < 0x80 ? ascii_key(cp, &upper) : 0;
    if (k && upper == shift_held && !(shift_held && k <= KEY_0)) {
        tap_key(k);     /* a plain key types it with the current Shift state */
        return;
    }
    int idx = vnk_index(cp);
    if (idx < 0) return;
    press_release(VNK_MARK);
    press_release(vnk_digits[idx >> 5]);
    press_release(vnk_digits[idx & 31]);
    emit(EV_SYN, SYN_REPORT, 0);
}

/* grab the real keyboard while Vietnamese input is on, once no key is down */
static void sync_grab(void)
{
    if (grabbed == ime_on || ndown) return;
    if (!stdio_mode && ioctl(src_fd, EVIOCGRAB, ime_on ? 1 : 0) < 0) {
        perror("vnimed: EVIOCGRAB");
        return;
    }
    grabbed = ime_on;
    vn_reset(&ime);
}

/* ---- on-screen pill, drawn straight into the framebuffer ---- */
static uint16_t *fbm;
static int fbw, fbh, fbstride;
#define PW 26
#define PH 11
static uint16_t pbg[PH * PW], pfg[PH * PW];
static int pshown, pw;
static long flash_until;

static long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000;
}

static void fb_open(void)
{
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fd < 0) return;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0 && ioctl(fd, FBIOGET_FSCREENINFO, &f) == 0 &&
        v.bits_per_pixel == 16 && v.xres >= PW && v.yres >= PH) {
        void *m = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (m != MAP_FAILED) { fbm = m; fbw = v.xres; fbh = v.yres; fbstride = f.line_length / 2; }
    }
    close(fd);
}

static uint16_t *px(int x, int y) { return fbm + (size_t)y * fbstride + (fbw - pw) + x; }

static void pill_hide(void)
{
    if (!pshown) return;
    int ours = 1;           /* put the app's pixels back unless it already redrew */
    for (int y = 0; y < PH && ours; y++)
        for (int x = 0; x < pw; x++) if (*px(x, y) != pfg[y * PW + x]) { ours = 0; break; }
    if (ours) for (int y = 0; y < PH; y++) for (int x = 0; x < pw; x++) *px(x, y) = pbg[y * PW + x];
    pshown = 0;
}

static void pill_show(const char *t, uint16_t color)
{
    static const struct { char c; unsigned char r[7]; } font[] = {
        {'V', {17, 17, 17, 17, 17, 10, 4}}, {'N', {17, 25, 21, 19, 17, 17, 17}},
        {'I', {14, 4, 4, 4, 4, 4, 14}},     {'E', {31, 16, 16, 30, 16, 16, 31}},
    };
    int w = (int)strlen(t) * 6 + 3;
    if (!fbm) return;
    if (pshown && w != pw) pill_hide();
    uint16_t img[PH * PW];
    for (int i = 0; i < PH * PW; i++) img[i] = color;
    for (int i = 0; t[i]; i++)
        for (unsigned g = 0; g < sizeof font / sizeof font[0]; g++) {
            if (font[g].c != t[i]) continue;
            for (int y = 0; y < 7; y++)
                for (int x = 0; x < 5; x++)
                    if (font[g].r[y] >> (4 - x) & 1) img[(y + 2) * PW + 2 + i * 6 + x] = 0xFFFF;
        }
    int same = pshown;
    for (int y = 0; y < PH && same; y++)
        for (int x = 0; x < w; x++) if (*px(x, y) != pfg[y * PW + x]) { same = 0; break; }
    pw = w;
    if (!same)      /* first time, or the app drew over us: what is there now is the background */
        for (int y = 0; y < PH; y++) for (int x = 0; x < w; x++) pbg[y * PW + x] = *px(x, y);
    memcpy(pfg, img, sizeof img);
    for (int y = 0; y < PH; y++) for (int x = 0; x < w; x++) *px(x, y) = img[y * PW + x];
    pshown = 1;
}

static void pill_tick(void)
{
    if (ime_on) pill_show(ime.method == VN_VNI ? "VNI" : "VN", 0xC9E7);
    else if (now_ms() < flash_until) pill_show("EN", 0x632C);
    else pill_hide();
}

static void publish(void)
{
    const char *s = !ime_on ? "off" : ime.method == VN_VNI ? "vni" : "telex";
    FILE *f;
    if (!stdio_mode && (f = fopen(state_file, "w"))) { fprintf(f, "%s\n", s); fclose(f); chmod(state_file, 0644); }
    if (!stdio_mode && (f = fopen(save_file, "w"))) { fprintf(f, "%s\n", s); fclose(f); }
    tap_key(!ime_on ? VNK_OFF : ime.method == VN_VNI ? VNK_VNI : VNK_TELEX);
    flash_until = ime_on ? 0 : now_ms() + 1500;
}

static void toggle(int method)     /* 0: on/off, 1: Telex <-> VNI, turning it on */
{
    vn_reset(&ime);
    if (method) { ime.method = ime.method == VN_VNI ? VN_TELEX : VN_VNI; ime_on = 1; }
    else ime_on = !ime_on;
    publish();
}

/* requests from the group that may read keyboards anyway */
static int ctl_open(void)
{
    struct stat st;
    unlink(VNK_CTL_FILE);
    if (mkfifo(VNK_CTL_FILE, 0660) < 0) { perror(VNK_CTL_FILE); return -1; }
    if (stat("/dev/input/event0", &st) == 0 && chown(VNK_CTL_FILE, 0, st.st_gid) < 0) perror(VNK_CTL_FILE);
    chmod(VNK_CTL_FILE, 0660);
    return open(VNK_CTL_FILE, O_RDWR | O_NONBLOCK | O_CLOEXEC);
}

static void load(void)
{
    char s[16] = "";
    FILE *f = fopen(save_file, "r");
    vn_init(&ime, VN_TELEX);
    if (!f) return;
    if (fgets(s, sizeof s, f)) {
        ime_on = strncmp(s, "off", 3) != 0;
        if (!strncmp(s, "vni", 3)) ime.method = VN_VNI;
    }
    fclose(f);
}

static int modidx(int code)
{
    switch (code) {
    case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT: return 0;
    case KEY_LEFTCTRL: case KEY_RIGHTCTRL: return 1;
    case KEY_LEFTALT: case KEY_RIGHTALT: return 2;
    }
    return -1;
}

/* the character a plain key types for the engine, 0 when it is not one */
static unsigned key_char(int code, int shift)
{
    if (code == KEY_BACKSPACE) return 127;
    if (code >= KEY_Q && code <= KEY_M && letters[code - KEY_Q]) {
        char c = letters[code - KEY_Q];
        return shift ? (unsigned)(c - 32) : (unsigned)c;
    }
    if (!shift && code >= KEY_1 && code <= KEY_0) return code == KEY_0 ? '0' : '1' + (code - KEY_1);
    return 0;
}

static void on_key(int code, int value)
{
    if (value == 1 && !down[code]) { down[code] = 1; ndown++; }
    else if (value == 0 && down[code]) { down[code] = 0; ndown--; }
    if (!grabbed) {
        /* apps read the real keyboard themselves: only watch for Alt+Z / Alt+K */
        int m = modidx(code);
        if (stdio_mode) key(code, value);
        if (m >= 0) { if (value != 2) held[m] = value != 0; return; }
        if (value == 1 && held[2] && !held[1] && (code == KEY_Z || code == KEY_K)) {
            if (code == KEY_K) ime.method = ime.method == VN_VNI ? VN_TELEX : VN_VNI;
            ime_on = 1;
            publish();
        }
        return;
    }
    int m = modidx(code);
    if (m >= 0) {               /* modifiers always pass, and latch like zeroterm */
        if (value == 1) { held[m] = 1; tap = m; }
        else if (value == 0) {
            held[m] = 0;
            if (tap == m) sticky[m] = (sticky[m] + 1) % 3;
            tap = -1;
        }
        key(code, value);
        return;
    }
    if (value == 0) {
        if (swallow[code]) swallow[code] = 0;
        else key(code, 0);
        return;
    }
    tap = -1;
    int shift = held[0] || sticky[0], ctrl = held[1] || sticky[1], alt = held[2] || sticky[2];
    if (value == 1) for (int i = 0; i < 3; i++) if (sticky[i] == 1) sticky[i] = 0;

    if (ctrl && alt && code == KEY_BACKSPACE && !stdio_mode) {
        fprintf(stderr, "vnimed: Ctrl+Alt+Backspace, exiting\n");
        for (int i = 0; i < 3; i++) held[i] = 0;
        key(KEY_LEFTCTRL, 0);
        key(KEY_LEFTALT, 0);
        quit = 1;
        return;
    }
    if (alt && !ctrl && value == 1 && (code == KEY_Z || code == KEY_K)) {
        swallow[code] = 1;
        toggle(code == KEY_K);
        return;
    }
    unsigned ch = key_char(code, shift);
    if (!ime_on || ctrl || alt || !ch || value != 1) {
        vn_reset(&ime);
        key(code, value);
        return;
    }
    char out[4 * VN_MAX + 4];
    int bs;
    if (!vn_key(&ime, ch, &bs, out, sizeof out)) { key(code, value); return; }
    if (!bs && out[0] == (char)ch && !out[1]) { key(code, value); return; }   /* the key itself */
    swallow[code] = 1;
    for (int i = 0; i < bs; i++) press_release(KEY_BACKSPACE);
    if (bs) emit(EV_SYN, SYN_REPORT, 0);
    for (const unsigned char *p = (const unsigned char *)out; *p; ) {
        unsigned cp = *p;
        int n = cp >= 0xE0 ? 3 : cp >= 0xC0 ? 2 : 1;
        if (n > 1) cp &= 0x3F >> (n - 1);
        for (int i = 1; i < n && p[i]; i++) cp = cp << 6 | (p[i] & 0x3F);
        send_char(cp, held[0]);
        p += n;
    }
}

static int make_uinput(int src)
{
    unsigned long bits[KEY_MAX / (8 * sizeof(long)) + 1] = {0};
    char name[64] = "";
    int fd = open("/dev/uinput", O_WRONLY | O_CLOEXEC);
    if (fd < 0) { perror("vnimed: /dev/uinput"); return -1; }
    ioctl(src, EVIOCGBIT(EV_KEY, sizeof bits), bits);
    ioctl(src, EVIOCGNAME(sizeof name - 1), name);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ioctl(fd, UI_SET_EVBIT, EV_SYN);
    for (int k = 0; k <= KEY_MAX; k++)
        if ((bits[k / (8 * sizeof(long))] >> (k % (8 * sizeof(long)))) & 1) ioctl(fd, UI_SET_KEYBIT, k);
    for (int k = 0; k <= KEY_MAX; k++) if (vnk_code(k)) ioctl(fd, UI_SET_KEYBIT, k);
    ioctl(fd, UI_SET_KEYBIT, KEY_BACKSPACE);
    struct uinput_setup us = {0};
    us.id.bustype = BUS_VIRTUAL;
    us.id.vendor = 0x7665; us.id.product = 0x6e69;      /* "vn" "ni" */
    snprintf(us.name, sizeof us.name, VNK_DEV_NAME " %s", *name ? name : "keyboard");
    if (ioctl(fd, UI_DEV_SETUP, &us) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("vnimed: uinput setup");
        close(fd);
        return -1;
    }
    return fd;
}

static void on_signal(int s) { (void)s; quit = 1; }


int main(int argc, char **argv)
{
    const char *dev = DEFAULT_DEV;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-d") && i + 1 < argc) dev = argv[++i];
        else if (!strcmp(argv[i], "--stdio")) stdio_mode = 1;
        else if (!strcmp(argv[i], "--state") && i + 1 < argc) save_file = argv[++i];
        else { fprintf(stderr, "usage: vnimed [-d DEVICE] [--stdio] [--state FILE]\n"); return 2; }
    }
    int src = 0, ctl = -1;
    if (stdio_mode) {
        out_fd = 1;
        load();
    } else {
        src = open(dev, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
        if (src < 0) { perror(dev); return 1; }
        mkdir(SAVE_DIR, 0755);
        load();
        out_fd = make_uinput(src);
        if (out_fd < 0) return 1;
        usleep(200000);         /* let udev and apps see the new device first */
        fb_open();
        struct sigaction sa = {0};
        sa.sa_handler = on_signal;
        sigaction(SIGTERM, &sa, NULL);
        sigaction(SIGINT, &sa, NULL);
        publish();
        ctl = ctl_open();
    }
    src_fd = src;
    sync_grab();
    struct input_event ev[32];
    while (!quit) {
        if (!stdio_mode) {
            struct pollfd p[2] = {{ src, POLLIN, 0 }, { ctl, POLLIN, 0 }};
            int busy = fbm && (ime_on || pshown || flash_until > now_ms());
            pill_tick();
            if (poll(p, 2, busy ? 250 : -1) <= 0) continue;
            if (p[1].revents & POLLIN) {
                char c[16];
                ssize_t n = read(ctl, c, sizeof c);
                for (ssize_t i = 0; i < n; i++) if (c[i] == 'z' || c[i] == 'k') toggle(c[i] == 'k');
                sync_grab();
            }
            if (!p[0].revents) continue;
        }
        ssize_t r = read(src, ev, sizeof ev);
        if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (r <= 0) break;
        for (size_t i = 0; i < (size_t)r / sizeof ev[0] && !quit; i++) {
            if (ev[i].type == EV_KEY && ev[i].code <= KEY_MAX) on_key(ev[i].code, ev[i].value);
            else if (ev[i].type == EV_SYN && ev[i].code == SYN_DROPPED) {
                memset(held, 0, sizeof held);
                memset(down, 0, sizeof down);
                ndown = 0;
                tap = -1;
                vn_reset(&ime);
            }
            sync_grab();
        }
    }
    pill_hide();
    if (!stdio_mode) {
        ioctl(src, EVIOCGRAB, 0);
        ioctl(out_fd, UI_DEV_DESTROY);
        unlink(state_file);
        unlink(VNK_CTL_FILE);
    }
    return 0;
}
