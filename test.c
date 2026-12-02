/* Simulates a terminal line: applies vn_key edits to a buffer and checks the result.
 * In the input, '<' stands for backspace. */
#include <stdio.h>
#include <string.h>
#include "vnime.h"

static int fails;

static void run(int method, const char *keys, const char *want)
{
    struct vnime v;
    char buf[512] = "", out[64];
    int len = 0, bs;
    vn_init(&v, method);
    for (const char *k = keys; *k; k++) {
        uint32_t ch = *k == '<' ? 127 : (unsigned char)*k;
        if (vn_key(&v, ch, &bs, out, sizeof out)) {
            for (; bs > 0 && len > 0; bs--) {      /* erase one UTF-8 character */
                do len--; while (len > 0 && (buf[len] & 0xC0) == 0x80);
            }
            len += sprintf(buf + len, "%s", out);
        } else {
            vn_reset(&v);
            if (ch == 127) { if (len) do len--; while (len > 0 && (buf[len] & 0xC0) == 0x80); }
            else buf[len++] = ch;
        }
        buf[len] = 0;
    }
    if (strcmp(buf, want)) { printf("FAIL %s %-22s -> %s (want %s)\n", method == VN_TELEX ? "telex" : "vni  ", keys, buf, want); fails++; }
}

int main(void)
{
    static const char *telex[][2] = {
        {"Vieejt Nam", "Việt Nam"}, {"tieengs vieejt", "tiếng việt"}, {"dduowcj", "được"},
        {"nguwowif", "người"}, {"nguoiwf", "người"}, {"hoaf", "hòa"}, {"hoafn", "hoàn"},
        {"thuyr", "thủy"}, {"quas", "quá"}, {"gias", "giá"}, {"giuwax", "giữa"}, {"gif", "gì"},
        {"ass", "as"}, {"aa", "â"}, {"aaa", "aa"}, {"dd", "đ"}, {"ddi", "đi"}, {"DDi", "Đi"},
        {"w", "ư"}, {"tw", "tư"}, {"khoer", "khỏe"}, {"muaf", "mùa"}, {"chuyeenj", "chuyện"},
        {"xin chaof anh", "xin chào anh"}, {"hoafn<", "hòa"}, {"vieejt<<", "vị"}, {"as<", ""},
        {"tieengs<<s", "tiês"}, {"duongwf", "dường"}, {"dduwowngf", "đường"}, {"truwowcs", "trước"},
        {"VIEEJT", "VIỆT"}, {"Ddaau", "Đâu"}, {"awn", "ăn"}, {"owr", "ở"}, {"uw", "ư"},
        {"quyeenr", "quyển"}, {"nghieeng", "nghiêng"}, {"git", "git"},
        {"ls -la", "ls -la"}, {"cd ~/zeroterm", "cd ~/zeroterm"}, {"make", "make"},
        {"thuwr", "thử"}, {"cuxng", "cũng"}, {"ddeesn", "đến"}, {"bans", "bán"}, {"as1", "á1"},
        {"hello", "hello"}, {"tooi", "tôi"}, {"yeeu", "yêu"}, {"oaf", "òa"}, {"anhz", "anhz"},
        {"asz", "a"}, {"ww", "w"}, {"wwork", "work"}, {"Wwork", "Work"}, {"uww", "uw"},
        {"tww", "tw"}, {"twwo", "two"}, {"wwindow", "window"}, {"work", "work"}, {"word", "word"}, {"wow", "ươ"}, {"web", "web"},
        {"wiki", "wiki"}, {"Work", "Work"}, {"system", "system"}, {"test", "tét"}, {"ddaay", "đây"},
        {"rooif", "rồi"}, {"window", "window"}, {"show", "show"}, {"text", "tẽt"}, {"tieengs<g", "tiếng"},
    };
    static const char *vni[][2] = {
        {"Vie65t Nam", "Việt Nam"}, {"d9u7o7c5", "được"}, {"nguoi72", "người"}, {"hoa2", "hòa"},
        {"hoa2n", "hoàn"}, {"a11", "a1"}, {"Tie61ng", "Tiếng"}, {"a8n", "ăn"}, {"o73", "ở"},
        {"d9", "đ"}, {"abc123", "abc123"}, {"12", "12"}, {"u7", "ư"}, {"a10", "a"},
        {"ls 2", "ls 2"}, {"thu73", "thử"},
    };
    for (unsigned i = 0; i < sizeof telex / sizeof telex[0]; i++) run(VN_TELEX, telex[i][0], telex[i][1]);
    for (unsigned i = 0; i < sizeof vni / sizeof vni[0]; i++) run(VN_VNI, vni[i][0], vni[i][1]);
    printf("%s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
