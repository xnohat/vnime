# vnime — Gõ tiếng Việt trên M5 CardputerZero

[English](README.md)

Gõ tiếng Việt (Telex hoặc VNI) ở khắp máy: terminal, trình duyệt, launcher, và cả Claude Code chạy trong terminal.

---

## Cài đặt

**Cách dễ nhất:** dùng toolkit [optimize-cardputer-zero](https://github.com/xnohat/optimize-cardputer-zero):

```
sudo ./cardputer-optimize.sh
```

Trong menu, chọn:

1. **Gõ tiếng Việt (vnimed)** → *Cài hoặc cập nhật*
2. **ZeroTerm** và **ZeroBrowser** → *Cài hoặc cập nhật* (cần ZeroTerm 0.1.9+, ZeroBrowser 0.1.8+)
3. **Launcher có Alt+Tab** → *Build và cài* (để launcher hiện được chữ Việt)

Hoặc gõ lệnh:

```
sudo ./cardputer-optimize.sh install-vnimed
sudo ./cardputer-optimize.sh install-zeroterm
sudo ./cardputer-optimize.sh install-zerobrowser
sudo ./cardputer-optimize.sh install-launcher
```

**Cài bằng tay:** tải file `vnimed_*_arm64.deb` ở mục [Releases](https://github.com/xnohat/vnime/releases) rồi:

```
sudo apt install ./vnimed_0.2.0_arm64.deb
```

vnimed tự chạy ngay và tự bật lại mỗi lần khởi động máy. Lúc mới cài, tiếng Việt đang **tắt**.

---

## Dùng thế nào

| Phím | Tác dụng |
|---|---|
| **Alt+Z** | Bật / tắt tiếng Việt |
| **Alt+K** | Đổi Telex ↔ VNI (đồng thời bật luôn) |
| **Ctrl+Alt+Backspace** | Dừng khẩn cấp: tắt vnimed, bàn phím trở lại như cũ |

Alt có thể **bấm giữ**, hoặc **chạm một cái rồi bấm phím sau** (giống ZeroTerm).

**Biết đang bật hay tắt:** nhìn góc trên bên phải màn hình.

- Ô đỏ **VN**: đang bật, kiểu Telex.
- Ô đỏ **VNI**: đang bật, kiểu VNI.
- Không có ô nào: đang tắt. Lúc vừa tắt sẽ nháy ô xám **EN** khoảng 1 giây.

### Telex

| Gõ | Ra | | Gõ | Ra |
|---|---|---|---|---|
| `aa` | â | | `s` | sắc (á) |
| `aw` | ă | | `f` | huyền (à) |
| `ee` | ê | | `r` | hỏi (ả) |
| `oo` | ô | | `x` | ngã (ã) |
| `ow` | ơ | | `j` | nặng (ạ) |
| `uw` hoặc `w` | ư | | `z` | xoá dấu |
| `dd` | đ | | `ww` | chữ w thường |

Ví dụ: `Vieejt Nam` → Việt Nam, `dduowcj` → được, `nguwowif` → người.

### VNI

| Gõ | Ra | | Gõ | Ra |
|---|---|---|---|---|
| `6` | mũ (â ê ô) | | `1` | sắc |
| `7` | móc (ơ ư) | | `2` | huyền |
| `8` | trăng (ă) | | `3` | hỏi |
| `9` | đ | | `4` | ngã |
| | | | `5` | nặng |
| | | | `0` | xoá dấu |

Ví dụ: `Vie65t Nam` → Việt Nam, `d9u7o7c5` → được.

### Mẹo gõ

- **Dấu đặt ở cuối từ cũng được:** `hoaf` → hòa, gõ thêm `n` → hoàn (dấu tự nhảy đúng chỗ).
- **Bấm dấu 2 lần ra chữ gốc:** `ass` → as, `aaa` → aa, `ww` → w.
- **Từ tiếng Anh tự giữ nguyên:** `work`, `web`, `window`, `system` không bị đổi.
  Vài từ vô tình là âm tiết Việt hợp lệ vẫn bị đổi (`test` → tét). Gặp thì tắt bằng Alt+Z.
- **Gõ lệnh, code, dùng vim:** nên tắt tiếng Việt (Alt+Z).

---

## App nào gõ được?

| App | Chữ Việt |
|---|---|
| ZeroTerm 0.1.9+ (bash, nano, vim, Claude Code…) | ✅ |
| ZeroBrowser 0.1.8+ (ô nhập trên web, thanh địa chỉ, ô tìm) | ✅ |
| Launcher Alt+Tab (ô Wi-Fi, Bluetooth, SSH…) | ✅ |
| App M5 khác (Calculator, Files, IPTV…) | ❌ |

Với app không hỗ trợ: **tắt tiếng Việt (Alt+Z) trước khi dùng**. Khi tắt, vnimed không đụng gì tới bàn phím, mọi app chạy như bình thường.

---

## Gặp trục trặc

| Hiện tượng | Cách xử lý |
|---|---|
| App không nhận phím | Có ô đỏ VN không? Có thì bấm Alt+Z để tắt. |
| Bàn phím lạ, mất phím | Bấm **Ctrl+Alt+Backspace**. Bật lại: `sudo systemctl start vnimed` |
| Gõ ra ô vuông | Cập nhật ZeroTerm lên 0.1.9+ |
| Không muốn dùng nữa | `sudo ./cardputer-optimize.sh remove-vnimed` hoặc `sudo apt remove vnimed` |

Xem trạng thái: `systemctl status vnimed` hoặc `cat /run/vnimed.state` (`off`, `telex`, `vni`).

---

## Cách hoạt động (cho dev)

Máy không có X11/Wayland: mỗi app tự đọc mã phím từ `/dev/input` và tự đổi ra chữ. Kernel chỉ chuyển được mã phím, không có mã nào nghĩa là "ồ", nên viết driver hay module kernel cũng không giải quyết được gì hơn.

- **Khi tắt:** vnimed chỉ ngồi nghe Alt+Z, không giữ bàn phím. Mọi app đọc bàn phím thật như bình thường.
- **Khi bật:** vnimed giữ độc quyền bàn phím thật (`EVIOCGRAB`) và phát lại phím qua bàn phím ảo `vnimed tca8418c` (uinput). Khi cần sửa một từ, nó gửi Backspace rồi gửi chữ mới:
  - chữ ASCII: gửi bằng phím thường;
  - chữ Việt: gửi bằng dãy mã phím đặc biệt (xem `vnkeys.h`), mỗi chữ chỉ 7 sự kiện vì bộ đệm của evdev chỉ có 64.
- Chỉ đổi giữ/nhả bàn phím khi không còn phím nào đang bấm, nên không app nào bị kẹt phím.
- Nhãn VN/VNI được vẽ thẳng lên `/dev/fb0`, nên app nào đang chạy cũng thấy.

| File | Nội dung |
|---|---|
| `vnime.c`, `vnime.h` | Bộ gõ Telex/VNI, C thuần, không phụ thuộc gì. Dùng lại được trong app khác. |
| `vnimed.c` | Daemon gõ tiếng Việt cho cả máy |
| `vnkeys.h` | Cách mã hoá chữ thành mã phím, kèm bộ giải mã cho app |
| `test.c`, `test_vnimed.py`, `zt_e2e.py` | Test bộ gõ, daemon, và test với ZeroTerm thật |

```
make check     # chạy test bộ gõ và daemon
make deb       # đóng gói vnimed_*.deb
```

**Thêm hỗ trợ vnimed cho app của bạn:** include `vnkeys.h`, khi đọc sự kiện phím thì đưa mã phím vào `vnk_feed()`. Hàm trả 1 là có một chữ, trả 2 là trạng thái bật/tắt vừa đổi. Xem cách làm trong `src/input.c` của ZeroTerm.
