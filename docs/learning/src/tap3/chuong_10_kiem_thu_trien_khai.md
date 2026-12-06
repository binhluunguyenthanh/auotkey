# Chương 10: Kiểm thử, Đọc Log, Xử lý lỗi và Triển khai Demo mô hình LED

:::objectives Chương 10
Chương này trang bị cho bạn kỹ năng thực chiến của kỹ sư kiểm thử và triển khai hệ thống nhúng trước ngày nghiệm thu & bảo vệ đồ án:
1. Phân biệt rõ ràng phạm vi **kiểm thử trên máy tính (Host / Emulator)** với **nghiệm thu vật lý trên bàn thử mô hình LED** — biết chính xác bài test nào đã đạt ở đâu và điều gì chỉ có thể kết luận khi có phần cứng thật *(Bắt buộc hiểu)*.
2. Hiểu bản chất kỹ thuật của **6 tầng kiểm thử tự động trong R2** (`test.mjs`, `test_body.c`, `bench.mjs`, `interop.mjs`, `vm_smoke.c`, `R2Instrumentation.java`) *(Bắt buộc hiểu)*.
3. Biết cách **đọc và đối chiếu chéo log** giữa Android App, Access ECU, Body ECU và OEM Server qua mã `request`, `boot`, `tx` và trạng thái LED *(Bắt buộc hiểu)*.
4. Sử dụng thành thạo **bảng chẩn đoán xử lý lỗi theo tầng** và thực hiện trơn tru **kịch bản dựng bàn & 6 bước demo mô hình LED** *(Bắt buộc hiểu)*.
:::

---

## 10.1. Phân biệt Kiểm thử Host và Nghiệm thu Phần cứng thực [BẮT BUỘC HIỂU]

Một nguyên tắc đạo đức kỹ thuật cực kỳ quan trọng trong ngành ô tô (ASPICE) và được nhấn mạnh xuyên suốt `README.md` cùng `docs/KIEM_CHUNG_R2.md` là: **tuyệt đối không gán nhầm một kết quả "PASS trên máy tính" thành kết quả "đã chạy ổn định trên sóng BLE/NFC và phần cứng thật"!**

Hãy hiểu rõ ranh giới giữa hai môi trường kiểm chứng này:

| Khía cạnh | Kiểm thử trên Host PC & Emulator (`check.ps1` / `verify.ps1`) | Nghiệm thu Phần cứng thực (Bàn thử mô hình LED) |
|---|---|---|
| **Mục tiêu kỹ thuật** | Xác minh **tính đúng đắn logic, mật mã học, hợp đồng byte và xử lý ngoại lệ xác định** (ví dụ cố tình đánh rơi phản hồi CAN hay sửa 1 bit APDU) nhanh trong vài giây. | Xác minh **tầng vật lý, sóng RF, thời gian thực, cấp nguồn, đấu dây, hành vi hệ điều hành trên máy thật (Redmi 12)** và ánh sáng thật của LED `PC13`. |
| **Mã nguồn thật chạy trong bài test** | Chạy **mã nguồn thật** của `core/*.mjs`, `oem/server.mjs` (HTTP + SQLite thật), `body/logic.c`, `R1/protocol.c`, `access/main/reader.c`, `CardProtocol.java`, `engine.js` trên QuickJS-NG, và `Keys.java` trên Android Emulator API 37. | Chạy **firmware thật** nạp vào Flash ESP32-S3 (`autokey_r2.bin`, `factory.bin`), Blue Pill (`body.bin`) và APK cài lên điện thoại Android 10+ thật (Redmi 12). |
| **Phần được mô phỏng / giả lập** | Sóng BLE CoC, trường từ NFC PN532, bộ đếm thời gian (`ms`), mất nguồn NVS (tạo lại đối tượng `new Access(port)`), mức bảo vệ Keystore trên AVD là `software`. | **Không mô phỏng:** dùng sóng BLE 2,4 GHz thật, từ trường NFC 13,56 MHz thật (khi có module PN532), bus CAN 500 kbit/s với 2 transceiver & điện trở 120 Ω thật, ngắt nguồn vật lý thật. |
| **Trạng thái hiện tại trong repo** | **Toàn bộ 6 tầng host/build/emulator đã chạy đạt** (lưu chứng cứ đầy đủ tại `R2/host/build/workshop-final.log`). | **Chờ phần cứng đầy đủ để nghiệm thu bàn thử** (đầu đọc PN532 chưa mua; cần đo BLE CoC trên sóng, RF timing, tắt Bluetooth thực, mức Keystore trên Redmi 12 và LED `PC13`). |

---

## 10.2. Giải phẫu 6 tầng kiểm thử hiện có trong AutoKey Lite R2 [BẮT BUỘC HIỂU]

Thay vì học thuộc số lượng bài test, bạn hãy hiểu **từng tầng kiểm thử chứng minh được điều gì** khi chạy `powershell -ExecutionPolicy Bypass -File R2/host/check.ps1` và `verify.ps1`:

1. **Tầng 1 — 12 bài kiểm thử lõi mật mã & chính sách (`R2/host/test.mjs`):**
   - *Kiểm chứng chuẩn mật mã độc lập:* So khớp từng byte `L, shareP, shareV, Z, V, K_main, K_shared, confirmP/V` với vector chuẩn **RFC 9383 Appendix C** (`host/rfc9383.json`); kiểm tra `workshopVerifier()` đối chiếu độc lập với `crypto.scryptSync` của Node.js; kiểm tra `cmac128()` với vector chuẩn **RFC 4493** (`070a16b46b4d4144f79bdd9dd04a287c`).
   - *Kiểm chứng cơ chế bảo vệ & phục hồi:* Cổng di trú dữ liệu cũ (`MIGRATION`); giới hạn **3 lượt thử bền qua reboot** và phục hồi khi cấp ticket mới (`-Rotate`); khôi phục sau mất biên nhận `OP.BIND` bằng `ACT.CHECK_OWNER`; không tạo Owner mồ côi khi rớt sóng hay lỗi ghi NVS (`storageUncertain → RECOVERY_REQUIRED`); tách bạch `CAN_NOT_READY`, `OK`, `UNKNOWN`; đầy đủ vòng đời quyền Friend (`CLOCK → EARLY → OK → DENIED → EXPIRED → REVOKED`); ràng buộc chữ ký theo kênh (ký cho BLE không dùng được trên NFC); và NFC 2 lần chạm riêng biệt qua reboot.
2. **Tầng 2 — Kiểm thử đơn vị Body ECU bằng C (`R2/host/test_body.c` + `R2/body/logic.c`):**
   - Biên dịch bằng `gcc -std=c11 -Wall -Wextra -Werror -Wpedantic`. Chứng minh: từ chối lệnh khi chưa có heartbeat (`!ready`), cập nhật LED khi `UNLOCK`/`LOCK`, **trả lại phản hồi đã lưu khi trùng giao dịch** (*idempotency*), từ chối lệnh khác cùng số `tx`, chặn `START` khi cửa đang khóa (`result=2`), hết hạn `ready` sau `600 ms` mất heartbeat, từ chối `generation` cũ, và tự tắt cờ `START_AUTH` sau `10 s`.
3. **Tầng 3 — Kiểm thử nối ống Access ↔ CAN Codec ↔ Body C (`R2/host/bench.mjs` + `body_peer.c`):**
   - Cho lõi `Access` gửi lệnh thực qua `R1/protocol.c` sang tiến trình C `body_peer.exe` (chạy đúng `body_receive()` của Blue Pill) và in cạnh nhau 4 kịch bản cốt lõi: `UNLOCK OK`, `LOCK OK`, `CAN_NOT_READY` (0 lệnh gửi ra bus) và `UNKNOWN [reply dropped]` (Body đã đổi LED=OPEN nhưng cố tình đánh rơi phản hồi).
4. **Tầng 4 — Kiểm thử liên thông toàn vòng đời đa tiến trình (`R2/host/interop.mjs`):**
   - Đây là bài kiểm thử giá trị nhất trên host: khởi chạy song song **HTTP OEM Server + SQLite thật**, **2 tiến trình Java thật (`CardPeer.java` bọc `CardProtocol.java`)** đóng vai Owner và Friend với 2 cặp khóa độc lập, **tiến trình C thật (`reader_peer.exe` biên dịch `access/main/reader.c`)**, và **tiến trình C thật (`body_peer.exe`)**!
   - Đặc biệt chú ý biến cờ **`bluetooth = false`** trong `interop.mjs` (dòng 56 và 113): khi kiểm thử chạm mở NFC của Owner và Friend, nếu bất kỳ đoạn mã nào vô tình gọi hàm `ble()` thì `assert.ok(bluetooth)` lập tức làm bài test thất bại — chứng minh đường NFC vận hành độc lập hoàn toàn với BLE! Bài test cũng thử cố tình **sửa 1 bit gói `AUTH1` mã hóa (`damage = '8071'`)**, khóa màn hình (`LOCK`), nhấc máy sớm (`failAt = 2`), tra cứu biên nhận qua BLE và hết hạn sau 5 phút, cửa sổ ngoại tuyến trước `T1`, mất ACK thu hồi gửi lặp, báo mất Owner và ghép lại bằng NFC 2 lần chạm!
5. **Tầng 5 — Kiểm thử khói máy ảo nhúng (`R2/host/vm_smoke.c` + `QuickJS-NG`):**
   - Nạp chính tệp `access/main/engine.js` đã đóng gói vào QuickJS-NG với đúng giới hạn **stack 48 KiB** của ESP32-S3, xác minh khởi động lạnh sinh khóa công khai 87 ký tự, từ chối mở cửa sổ ghép khi thiếu `factory` verifier và trả đúng gói `OP.INFO` (`a28104...`).
6. **Tầng 6 — Kiểm thử trên Android Emulator (`R2Instrumentation.java` qua `verify.ps1 -EmulatorSerial`):**
   - Chạy trên hệ điều hành Android thật (API 37): kiểm tra đăng ký `HostApduService` (`OwnerCard` + quyền `BIND_NFC_SERVICE`), xác minh khóa riêng `AndroidKeyStore` **không xuất được (`getEncoded() == null`)**, ký ES256 hợp lệ và từ chối thông điệp bị sửa 1 bit (`data[0] ^= 1`), đồng thời in ra mức bảo vệ thực tế (`software` trên AVD).

<figure class="diagram">
<svg viewBox="0 0 760 194" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="t10-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/></marker>
  </defs>

  <!-- Left: Host Interop Harness -->
  <rect x="8" y="8" width="466" height="178" rx="8" fill="#f8fafc" stroke="#3b82f6" stroke-width="1.2"/>
  <rect x="8" y="8" width="466" height="24" rx="8" fill="#1e3a8a"/>
  <text x="241" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">KIẾN TRÚC KIỂM THỬ LIÊN THÔNG HOST (R2/host/interop.mjs)</text>

  <rect x="20" y="42" width="128" height="38" rx="5" fill="#eef2ff" stroke="#4f46e5"/>
  <text x="84" y="57" text-anchor="middle" fill="#312e81" font-size="7.8" font-weight="700">OEM Server (HTTP)</text>
  <text x="84" y="70" text-anchor="middle" fill="#4338ca" font-size="7">127.0.0.1 + SQLite</text>

  <rect x="184" y="42" width="122" height="128" rx="5" fill="#dbeafe" stroke="#1d4ed8" stroke-width="1.3"/>
  <text x="245" y="60" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">Node.js Driver</text>
  <text x="245" y="74" text-anchor="middle" fill="#1d4ed8" font-size="7.2">core/phone.mjs</text>
  <text x="245" y="87" text-anchor="middle" fill="#1d4ed8" font-size="7.2">core/access.mjs</text>
  <text x="245" y="100" text-anchor="middle" fill="#1d4ed8" font-size="7.2">core/nfc.mjs</text>
  <rect x="192" y="112" width="106" height="48" rx="4" fill="#fff" stroke="#93c5fd"/>
  <text x="245" y="126" text-anchor="middle" fill="#991b1b" font-size="7.1" font-weight="700">Fixture tiêm lỗi:</text>
  <text x="245" y="138" text-anchor="middle" fill="#475569" font-size="6.8">bluetooth=false</text>
  <text x="245" y="149" text-anchor="middle" fill="#475569" font-size="6.8">damage='8071', failAt</text>

  <rect x="336" y="42" width="126" height="36" rx="5" fill="#fef3c7" stroke="#d97706"/>
  <text x="399" y="57" text-anchor="middle" fill="#92400e" font-size="7.6" font-weight="700">2× Java CardPeer</text>
  <text x="399" y="69" text-anchor="middle" fill="#78350f" font-size="6.9">CardProtocol.java thật</text>

  <rect x="336" y="88" width="126" height="36" rx="5" fill="#ecfdf5" stroke="#0d9488"/>
  <text x="399" y="103" text-anchor="middle" fill="#065f46" font-size="7.6" font-weight="700">C reader_peer.exe</text>
  <text x="399" y="115" text-anchor="middle" fill="#047857" font-size="6.9">access/main/reader.c thật</text>

  <rect x="336" y="134" width="126" height="36" rx="5" fill="#dcfce7" stroke="#15803d"/>
  <text x="399" y="149" text-anchor="middle" fill="#14532d" font-size="7.6" font-weight="700">C body_peer.exe</text>
  <text x="399" y="161" text-anchor="middle" fill="#166534" font-size="6.9">logic.c + protocol.c thật</text>

  <rect x="20" y="96" width="128" height="74" rx="5" fill="#f1f5f9" stroke="#64748b"/>
  <text x="84" y="112" text-anchor="middle" fill="#0f2942" font-size="7.5" font-weight="700">Kiểm chứng thêm:</text>
  <text x="26" y="126" fill="#334155" font-size="6.9">• 12 test logic (test.mjs)</text>
  <text x="26" y="138" fill="#334155" font-size="6.9">• test_body.c &amp; bench.mjs</text>
  <text x="26" y="150" fill="#334155" font-size="6.9">• vm_smoke.c (QuickJS)</text>
  <text x="26" y="162" fill="#334155" font-size="6.9">• AVD R2Instrumentation</text>

  <line x1="150" y1="61" x2="182" y2="61" stroke="#0f2942" stroke-width="1.2" marker-end="url(#t10-b)" marker-start="url(#t10-b)"/>
  <line x1="308" y1="60" x2="334" y2="60" stroke="#0f2942" stroke-width="1.2" marker-end="url(#t10-b)" marker-start="url(#t10-b)"/>
  <line x1="308" y1="106" x2="334" y2="106" stroke="#0f2942" stroke-width="1.2" marker-end="url(#t10-b)" marker-start="url(#t10-b)"/>
  <line x1="308" y1="152" x2="334" y2="152" stroke="#0f2942" stroke-width="1.2" marker-end="url(#t10-b)" marker-start="url(#t10-b)"/>

  <!-- Right: Physical Bench Boundary -->
  <rect x="488" y="8" width="264" height="178" rx="8" fill="#fef2f2" stroke="#dc2626" stroke-width="1.2"/>
  <rect x="488" y="8" width="264" height="24" rx="8" fill="#991b1b"/>
  <text x="620" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">PHẦN CHỈ NGHIỆM THU ĐƯỢC TRÊN BÀN THỬ</text>
  <text x="498" y="49" fill="#7f1d1d" font-size="7.7" font-weight="700">Host KHÔNG thay thế được 6 hạng mục sau:</text>
  <text x="498" y="67" fill="#1e293b" font-size="7.5">1. Kênh BLE L2CAP CoC thực tế trên sóng 2,4 GHz</text>
  <text x="498" y="83" fill="#1e293b" font-size="7.5">   &amp; nhập Passkey 6 số hiển thị trên LCD ST7735.</text>
  <text x="498" y="100" fill="#1e293b" font-size="7.5">2. Mức bảo vệ Keystore thật trên Redmi 12.</text>
  <text x="498" y="117" fill="#1e293b" font-size="7.5">3. Đầu đọc PN532 HSU + tốc độ APDU RF thật</text>
  <text x="498" y="131" fill="#1e293b" font-size="7.5">   khi tắt hẳn Bluetooth trong cài đặt Android.</text>
  <text x="498" y="148" fill="#1e293b" font-size="7.5">4. Sóng CAN 500 kbit/s + điện trở 120 Ω hai đầu.</text>
  <text x="498" y="165" fill="#1e293b" font-size="7.5">5. Mất nguồn vật lý thật &amp; ánh sáng LED PC13.</text>
  <text x="498" y="180" fill="#991b1b" font-size="7.3" font-weight="700">→ Ghi rõ ranh giới này trong biên bản bảo vệ!</text>
</svg>
<figcaption>Hình 10.1: Sơ đồ hệ thống kiểm thử liên thông đa tiến trình trên Host (trái) và ranh giới hạng mục cần nghiệm thu vật lý (phải).</figcaption>
</figure>

---

## 10.3. Đọc Log thực tế và Chẩn đoán xử lý lỗi theo tầng [BẮT BUỘC HIỂU]

### 10.3.1. Cách đọc và đối chiếu chéo log thực tế (`workshop-final.log`) [BẮT BUỘC HIỂU]

Hãy quan sát trực tiếp 10 dòng log thật trích từ `R2/host/build/workshop-final.log` (dòng 26–35) khi chạy 4 thao tác liên tiếp trên mô hình mô phỏng LED:

```text
Access request=z89U_DfkfRxofosiz1vMJw CAN=0x100 boot=7 tx=1
Body   CAN=0x101 boot=7 tx=1 LED=OPEN
Phone  request=z89U_DfkfRxofosiz1vMJw OK
Access request=2K4Jvs00emKAYqLZZIGXwQ CAN=0x100 boot=7 tx=2
Body   CAN=0x101 boot=7 tx=2 LED=LOCKED
Phone  request=2K4Jvs00emKAYqLZZIGXwQ OK
Phone  request=lytk5_XOQm4QqdGxur15qg CAN_NOT_READY
Access request=Na_JGdqS1fDiU8vhmqzs-A CAN=0x100 boot=7 tx=3
Body   CAN=0x101 boot=7 tx=3 LED=OPEN [reply dropped]
Phone  request=Na_JGdqS1fDiU8vhmqzs-A UNKNOWN
```

**Bốn quy tắc vàng để đọc log như kỹ sư trưởng:**
1. **Lần theo `request` (Base64URL của `carNonce` 16 byte):** Mỗi giao dịch BLE/NFC có một mã `request` duy nhất xuất hiện ở cả log Access (`CAN queued request=...` trong `bus.c`) lẫn màn hình Android (`OK · <request> · LED mở`).
2. **Lần theo cặp `(boot, tx)` trên CAN:** Trên UART `PA9` của Blue Pill thật (`bluepill.c` dòng 21–26), dòng log có dạng `B 00000007/0001 1` (nghĩa là `boot=0x7`, `tx=0x1`, `state=1` tức LED mở). Khớp `boot` và `tx` giữa hai UART chứng minh khung CAN đã tới đúng Body!
3. **Nhìn ca 3 (`CAN_NOT_READY`):** Chỉ có dòng `Phone ... CAN_NOT_READY`, **KHÔNG** có dòng `Access CAN=0x100` và **KHÔNG** có dòng `Body CAN=0x101` → khẳng định 100% lệnh chưa từng ra bus, LED không đổi!
4. **Nhìn ca 4 (`UNKNOWN`):** Có cả `Access CAN=0x100 boot=7 tx=3` lẫn `Body CAN=0x101 ... LED=OPEN [reply dropped]`, nhưng Phone nhận `UNKNOWN` → chứng minh LED có thể đã bật nhưng thiếu phản hồi cuối; cần quan sát mắt thường LED `PC13` trước khi quyết định bấm lại!

### 10.3.2. Ma trận chẩn đoán và xử lý lỗi nhanh [BẮT BUỘC HIỂU]

| Triệu chứng / Mã lỗi | Tầng phát sinh | Nguyên nhân gốc rễ trong mã nguồn R2 | Cách kiểm tra & khắc phục |
|---|---|---|---|
| `OEM_UNREACHABLE` / `LOGIN_REQUIRED` | OEM HTTP / USB | Chưa chạy `node oem/server.mjs serve`, chưa chạy `adb reverse tcp:8787 tcp:8787`, hoặc dán sai token. | Kiểm tra terminal PC, chạy lại `adb -s <serial> reverse tcp:8787 tcp:8787`, kiểm tra đúng token tài khoản. |
| `NO_ACCESS` khi lấy PIN | OEM Server | Đăng nhập nhầm tài khoản Friend thay vì chủ xe `an`, hoặc xe đã hoàn tất `enrolled` (PIN đã bị xóa). | Đăng nhập đúng tài khoản Owner; nếu cần ghép lại sau khi mất Owner phải chạy `prepare.ps1`. |
| Android không hiện hộp thoại Passkey / bị cắt kết nối khi Bond | BLE SMP (`radio.c`) | Chưa nhấn giữ nút `GPIO4` trên ESP32-S3 để mở cửa sổ 60 s (`radio_pairing_open() == false`). | Nhấn giữ nút `GPIO4` 3 s (8 s nếu có R1 cũ) cho tới khi LCD cập nhật rồi bấm Kết nối BLE. |
| `REISSUE_VERIFIER` | Pair (`access.mjs`) | Đã tiêu hết 3 lượt ghép thử cho đời `ticket` hiện hành (lưu bền trong NVS `tries.used`). | Chạy `prepare.ps1 -Rotate`, nạp `factory.bin` mới vào `0x530000`, lấy lại mã 8 số mới. |
| `TRACKING_REQUIRED` | Use (`access.mjs`) | Đã `BIND` xong Owner nhưng chưa chạy bước `OP.STATUS → enrolled → OP.ACTIVATE`. | Giữ `adb reverse`, bấm nút *"Báo khóa Owner đã kích hoạt"* (`track`) trên app. |
| `CLOCK` (4) trên máy Friend | Policy (`access.mjs`) | Access ECU vừa khởi động lại nên `this.clock == null`. | Dùng điện thoại **Owner** kết nối BLE và bấm *"Đặt giờ cho Access"* (`ACT.TIME`). |
| `DENIED` (2) vs `CONDITIONS` (13) | Policy vs Body | `DENIED`: Friend bấm `START` (vượt `mask = UNLOCK`). `CONDITIONS`: Owner bấm `START` khi LED đang tắt (khóa). | Với `CONDITIONS`, bấm `Mở khóa` trước rồi mới thử `START` trong vòng `10 s`. |
| `CAN_NOT_READY` (6) | CAN Bus (`bus.c`) | Body ECU tắt nguồn, đứt dây `CANH/CANL`, thiếu `GND` chung, thiếu điện trở `120 Ω` (`streak < 3`). | Đo tĩnh `CANH↔CANL ≈ 60 Ω`, cấp nguồn Blue Pill, kiểm log UART hai đầu. |
| `PN532 HSU absent` hoặc chạm NFC không phản hồi | UART / HCE | Chưa gạt công tắc PN532 sang HSU, dây TX/RX chưa đấu chéo `GPIO15/16`, cấp nguồn PN532 sau ESP, hoặc điện thoại đang khóa màn hình / tắt NFC. | Gạt công tắc HSU, bật nguồn PN532 trước ESP32-S3, bật NFC & mở khóa màn hình Android. |

<figure class="diagram">
<svg viewBox="0 0 760 180" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="d10-a" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/></marker>
  </defs>
  <rect x="8" y="8" width="744" height="164" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="25" fill="#0f2942" font-size="9" font-weight="700">LƯU ĐỒ CHẨN ĐOÁN NHANH: BẤM "MỞ KHÓA" NHƯNG ĐÈN LED PC13 KHÔNG SÁNG</text>

  <rect x="18" y="42" width="114" height="44" rx="6" fill="#0f2942"/><text x="75" y="61" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">App báo lỗi ở</text><text x="75" y="74" text-anchor="middle" fill="#7dd3fc" font-size="7.8" font-weight="700">bước nào?</text>

  <line x1="132" y1="64" x2="158" y2="64" stroke="#0f2942" stroke-width="1.3" marker-end="url(#d10-a)"/>

  <rect x="162" y="38" width="134" height="52" rx="5" fill="#eff6ff" stroke="#2563eb"/>
  <text x="229" y="53" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">1. Tầng Kênh (BLE/NFC)</text>
  <text x="229" y="66" text-anchor="middle" fill="#334155" font-size="7">COC_CONNECT / DENIED</text>
  <text x="229" y="79" text-anchor="middle" fill="#1d4ed8" font-size="6.9">→ Kiểm Bond, nút GPIO4,</text>
  <text x="229" y="88" text-anchor="middle" fill="#1d4ed8" font-size="6.9">màn hình mở, PN532</text>

  <line x1="296" y1="64" x2="322" y2="64" stroke="#0f2942" stroke-width="1.3" marker-end="url(#d10-a)"/>

  <rect x="326" y="38" width="144" height="52" rx="5" fill="#fef3c7" stroke="#d97706"/>
  <text x="398" y="53" text-anchor="middle" fill="#92400e" font-size="7.6" font-weight="700">2. Tầng Access Policy</text>
  <text x="398" y="66" text-anchor="middle" fill="#334155" font-size="7">TRACKING / CLOCK / REVOKED</text>
  <text x="398" y="79" text-anchor="middle" fill="#b45309" font-size="6.9">→ Chạy track, đặt ACT.TIME,</text>
  <text x="398" y="88" text-anchor="middle" fill="#b45309" font-size="6.9">kiểm hạn &amp; mask grant</text>

  <line x1="470" y1="64" x2="496" y2="64" stroke="#0f2942" stroke-width="1.3" marker-end="url(#d10-a)"/>

  <rect x="500" y="38" width="118" height="52" rx="5" fill="#fee2e2" stroke="#dc2626"/>
  <text x="559" y="53" text-anchor="middle" fill="#991b1b" font-size="7.6" font-weight="700">3. Tầng Bus CAN</text>
  <text x="559" y="66" text-anchor="middle" fill="#334155" font-size="7">CAN_NOT_READY</text>
  <text x="559" y="79" text-anchor="middle" fill="#b91c1c" font-size="6.9">→ Kiểm nguồn Body,</text>
  <text x="559" y="88" text-anchor="middle" fill="#b91c1c" font-size="6.9">60 Ω, CANH/L, GND</text>

  <line x1="618" y1="64" x2="642" y2="64" stroke="#0f2942" stroke-width="1.3" marker-end="url(#d10-a)"/>

  <rect x="646" y="38" width="98" height="52" rx="5" fill="#dcfce7" stroke="#15803d"/>
  <text x="695" y="53" text-anchor="middle" fill="#14532d" font-size="7.6" font-weight="700">4. Tầng Body</text>
  <text x="695" y="66" text-anchor="middle" fill="#334155" font-size="7">UNKNOWN / OK</text>
  <text x="695" y="79" text-anchor="middle" fill="#166534" font-size="6.9">→ So log PA9 và</text>
  <text x="695" y="88" text-anchor="middle" fill="#166534" font-size="6.9">nhìn LED PC13!</text>

  <rect x="18" y="106" width="726" height="54" rx="5" fill="#ffffff" stroke="#94a3b8"/>
  <text x="28" y="122" fill="#0f2942" font-size="8" font-weight="700">Mẹo khoanh vùng nhanh trong 15 giây khi đang đứng trước hội đồng bảo vệ:</text>
  <text x="28" y="136" fill="#334155" font-size="7.4">• <tspan font-weight="700">Nhìn màn hình ESP32-S3 monitor:</tspan> có in dòng <tspan font-weight="700">CAN queued request=... tx=...</tspan> không? Nếu KHÔNG → lỗi nằm ở tầng 1–3 (chưa gửi CAN).</text>
  <text x="28" y="150" fill="#334155" font-size="7.4">• <tspan font-weight="700">Nhìn màn hình UART PA9 Blue Pill:</tspan> có in dòng <tspan font-weight="700">B &lt;boot&gt;/&lt;tx&gt; 1</tspan> không? Nếu CÓ mà LED không sáng → kiểm tra chân PC13/nguồn bo Blue Pill.</text>
</svg>
<figcaption>Hình 10.2: Lưu đồ khoanh vùng lỗi theo 4 tầng khi thử nghiệm trên bàn mô hình LED.</figcaption>
</figure>

---

## 10.4. Kịch bản dựng bàn thử và 6 bước Demo mô hình LED trước hội đồng [BẮT BUỘC HIỂU]

Khi đã có đủ phần cứng (ESP32-S3 N16R8, Blue Pill STM32F103C8T6, 2 transceiver CAN `SN65HVD230`, 2 điện trở `120 Ω`, module `PN532` chế độ HSU, và 1–2 điện thoại Android 10+ có BLE/HCE), thực hiện đúng trình tự chuẩn *(docs/KIEM_CHUNG_R2.md)*:

### 10.4.1. Chuẩn bị phần cứng và dịch vụ OEM trước giờ demo

1. **Kiểm tra đấu dây tĩnh (khi tắt nguồn):** Đo đồng hồ vạn năng giữa `CANH` và `CANL` đạt `~60 Ω`; kiểm tra dây `GND` chung giữa ESP32-S3, Blue Pill và PN532; đối chiếu đúng chân `GPIO17/18` ↔ `PB9/PB8`, `GPIO15/16` ↔ `RX/TX PN532`, LCD SPI `GPIO8–12`, nút `GPIO4`.
2. **Nạp firmware hai bo:**
   - Blue Pill: dùng ST-LINK/SWD nạp `R2/body/build/body.bin` tại địa chỉ `0x08000000` (không xóa trang cuối `0x0800FC00`).
   - ESP32-S3: trong ESP-IDF 5.5.1 chạy `idf.py -p <COM> flash monitor`, đọc dòng `ECU public key <Base64URL>`.
3. **Dựng OEM Server & nạp `factory.bin`:**
   ```powershell
   Set-Location R2
   $ownerToken  = node oem/server.mjs account an
   $friendToken = node oem/server.mjs account binh
   powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu
   python -m esptool --chip esp32s3 -p $port write_flash 0x530000 host/build/oem/factory.bin
   node oem/server.mjs serve
   ```
4. **Cài APK và mở đường USB tới OEM cho từng điện thoại:**
   ```powershell
   adb -s <serial> reverse tcp:8787 tcp:8787
   adb -s <serial> install -r R2/android/app/build/outputs/apk/debug/app-debug.apk
   ```

### 10.4.2. Kịch bản 6 bước Demo trực tiếp (kèm bằng chứng cần chỉ cho hội đồng)

| Bước demo | Thao tác thực hiện trên mô hình LED | Bằng chứng trực quan cần chỉ cho hội đồng |
|---|---|---|
| **Bước 1 · Pair & Connect** | Mở app Owner (kiểm *Có BLE, Có HCE*, đọc mức Keystore thật), nhập tài khoản `an`, lấy mã 8 số. Nhấn giữ nút `GPIO4` 3 s → LCD hiện `OWNER: OEM`. Kết nối BLE, nhập passkey 6 số khi Android hỏi → bấm *Ghép Owner*. | GATT trả info, mở CoC, SPAKE2+ thành công, OEM xóa PIN và trả `activation`, Access kích hoạt Owner. *(Có thể thử nhập sai 1 mã trên ECU chưa đăng ký để thấy từ chối.)* |
| **Bước 2 · Use BLE (RKE)** | Bấm *Mở khóa*, xác nhận vân tay/PIN Android → quan sát LED `PC13` bật sáng. Sau đó bấm *Khóa lại* → LED tắt. | Khung CAN `0x100`/`0x101` trùng `(boot, tx)`, app hiện `OK · <request> · LED mở/khóa`, khớp mắt thường LED `PC13`. |
| **Bước 3 · Use NFC (Tắt BLE)** | **Tắt hẳn Bluetooth** trong Cài đặt Android (cho hội đồng thấy biểu tượng BLE tắt), giữ NFC bật và màn hình mở khóa. Chạm lưng điện thoại vào PN532 đến khi app báo xong rồi nhấc. | Chỉ phát **1 lệnh CAN duy nhất** dù giữ máy, LED `PC13` sáng, trạng thái lần chạm trên app khớp log UART `PA9`. |
| **Bước 4 · Share Friend** | Bật lại BLE, Owner đặt giờ `ACT.TIME`. Mời tài khoản `binh` → Bình gửi khóa (`join`) → An đặt hạn 15 phút & ký (`deliver`) → Bình nhận (`collect`). Dùng máy Bình bấm `UNLOCK`, rồi thử bấm `START`. | Bình mở LED `OK`; bấm `START` bị từ chối **`DENIED`** và **không có khung CAN nào phát đi**! An bấm *"Đọc bằng chứng lần dùng đầu"* xác nhận `active=true`. |
| **Bước 5 · Retire (Ngoại tuyến + Reboot)** | An bấm *Báo mất chìa Friend* (`T0`), **chưa đồng bộ** → thử máy Bình (vẫn mở được!). Sau đó An bấm *Chuyển lệnh thu hồi sang xe* (`T1/T2`). Thử lại máy Bình, rồi **rút điện cắm lại ESP32-S3** thử tiếp. | Trước `T1`: mở được. Sau `T1` và **kể cả sau reboot**: luôn báo **`REVOKED`**! (Nhớ lưu ý: sau reboot, nếu có Friend còn hạn khác phải đặt lại giờ.) |
| **Bước 6 · NFC 2 lần chạm & Tách lỗi CAN** | *(Tùy thời gian)* Ngắt nguồn Blue Pill, đợi > 600 ms bấm Mở khóa để chỉ ra **`CAN_NOT_READY`** (0 lệnh gửi). Nếu có xe thử thứ hai hoặc sau khi báo mất Owner + cấp ticket mới, chạy ghép NFC lần 1 → rút nguồn/nhấc máy → xác nhận lần 2. | Phân biệt rạch ròi `CAN_NOT_READY` trên bàn thật với `UNKNOWN` (trình chiếu log `bench.mjs` / `workshop-final.log`); chứng minh `staged` sống qua reboot. |

---

:::summary Kiến thức trọng tâm Chương 10
- **Trung thực về môi trường kiểm thử:** Host PC (`check.ps1`) + Emulator (`verify.ps1`) đã chứng minh trọn vẹn mật mã, giao thức, liên thông C/Java/JS/HTTP và không xuất được khóa Keystore; nhưng sóng vô tuyến BLE/NFC thật, mức Keystore trên Redmi 12 và LED `PC13` vật lý phải nghiệm thu trên bàn thử.
- **Đọc log 3 đầu:** Đối chiếu `request` (Access ↔ App), `(boot, tx)` (Access ↔ Body `PA9`) và trạng thái mắt thường của LED `PC13`.
- **6 bước Demo mạch lạc:** Pair/Connect → Use BLE → Use NFC (tắt BLE) → Share (chặn `START`, chứng minh First Use) → Retire (chứng minh cửa sổ ngoại tuyến `T0–T1` và bền qua reboot) → Tách lỗi CAN.
:::

---

## 10.5. Câu hỏi tự kiểm tra Chương 10

:::qa Bộ 7 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Khi chưa mua được đầu đọc PN532 vật lý, trong biên bản nghiệm thu dự án, hạng mục NFC nào bạn được phép ghi *"Đạt trên host"*, và hạng mục nào bắt buộc phải ghi *"Chờ phần cứng thực"*?
> **Đáp án:** Được phép ghi *"Đạt trên host"* cho: logic giao dịch `SELECT → AUTH0 → [0x74] → AUTH1 → EXCHANGE`, mã hóa AES-GCM, từ chối gói `AUTH1` bị sửa, từ chối khi màn hình khóa, chặn gửi lặp trên cùng lần giữ, và ghép NFC 2 lần chạm (chạy giữa `reader.c` C thật, `CardProtocol.java` Java thật, `core/nfc.mjs` và `body/logic.c` trong `interop.mjs`). Phải ghi *"Chờ phần cứng thực"* cho: giao tiếp UART HSU với PN532 thật, sóng RF 13,56 MHz, thời gian trao đổi APDU và tắt Bluetooth thật trên Redmi 12 *(docs/KIEM_CHUNG_R2.md)*.

**Câu 2 [Bắt buộc hiểu]:** Trong bài kiểm thử `R2/host/interop.mjs`, dòng lệnh `bluetooth = false` đóng vai trò kiểm chứng điều gì?
> **Đáp án:** Nó đặt một chốt chặn trong hàm gửi BLE `ble(raw)` (`assert.ok(bluetooth)`). Trong toàn bộ kịch bản chạm NFC mở khóa của Owner và Friend, nếu mã nguồn vô tình phát sinh bất kỳ lời gọi BLE nào, bài test sẽ thất bại ngay lập tức — chứng minh đường NFC chạy hoàn toàn độc lập với BLE.

**Câu 3 [Bắt buộc hiểu]:** Trên bàn thử thật, nếu bạn rút dây CAN nối từ Access sang Body trong khi đèn LED đang tắt rồi bấm Mở khóa ngay lập tức (khi chưa quá 600 ms), bạn có được vội kết luận đó là trường hợp `UNKNOWN` do Body đã đổi LED nhưng mất phản hồi không?
> **Đáp án:** **Không!** Rút dây trước khi gửi khiến khung `0x100` thậm chí không truyền thành công tới Body (hoặc gặp `TWAI_ALERT_TX_FAILED`). Chỉ được kết luận `UNKNOWN` do mất phản hồi khi trace/log hai đầu chứng minh khung `0x100` **đã tới Body và Body đã đổi LED**, còn khung `0x101` bị mất trên chiều về (như ca mô phỏng xác định trong `bench.mjs`) *(docs/KIEM_CHUNG_R2.md)*.

**Câu 4 [Nên hiểu]:** Khi chạy lệnh `R2/host/check.ps1`, tại sao không thể so sánh nguyên văn từng ký tự của toàn bộ file log mới với file `workshop-final.log` cũ? Ta phải kiểm tra những gì?
> **Đáp án:** Vì mỗi lần chạy sinh các số ngẫu nhiên mật mã (`carNonce`, `phoneNonce`, `request` token, khóa tạm ECDH, `salt`) hoàn toàn mới. Ta phải đối chiếu **mã kết quả (`OK`, `CAN_NOT_READY`, `UNKNOWN`), thứ tự cặp `(boot, tx)`, trạng thái LED (`OPEN`/`LOCKED`), các dòng `PASS` và mã thoát `exit code == 0`** *(docs/KIEM_CHUNG_R2.md)*.

**Câu 5 [Nên hiểu]:** Vì sao trong `R2/host/vm_smoke.c`, chương trình đặt `JS_SetMaxStackSize(rt, 48 * 1024)` khi chạy thử `engine.js` trên PC?
> **Đáp án:** Để tái hiện chính xác giới hạn ngăn xếp `48 KiB` mà `board.c` (dòng 145) cấp cho QuickJS-NG trên vi điều khiển ESP32-S3, đảm bảo mã JavaScript sau khi đóng gói không bị tràn stack khi chạy trên phần cứng thật.

**Câu 6 [Bắt buộc hiểu]:** Nếu trên bàn thử, ứng dụng Android hiển thị `OK · <request> · LED mở` nhưng mắt thường thấy đèn LED `PC13` trên Blue Pill vẫn tắt, hai khả năng kỹ thuật nào cần kiểm tra đầu tiên?
> **Đáp án:** (1) Đọc UART `PA9` của Blue Pill xem có dòng `B <boot>/<tx> 1` hay không — nếu có nghĩa là phần mềm đã ghi thanh ghi `GPIOC->BSRR` thành công, cần kiểm tra phần cứng đèn LED/chân `PC13` (một số bo Blue Pill clone dùng LED mức cao hoặc hàn khác chân, hoặc LED cháy); (2) Kiểm tra xem `body_peer` hay bo thật có đúng nạp bản `body.bin` mới nhất hay không.

**Câu 7 [Nên hiểu]:** Lệnh `adb -s <serial> reverse tcp:8787 tcp:8787` có tác dụng gì trong quá trình dựng bàn thử, và khi demo bước "Mở khóa BLE/NFC hằng ngày" có bắt buộc phải giữ dây USB đó không?
> **Đáp án:** `oem/server.mjs` chỉ lắng nghe trên loopback `127.0.0.1:8787` của máy tính để giữ an toàn. `adb reverse` chuyển tiếp cổng `127.0.0.1:8787` trên điện thoại qua cáp USB về PC để app gọi OEM khi Pair, Tracking, Share và Retire. Sau khi đã kích hoạt xong, **có thể rút hẳn cáp USB và tắt OEM Server** mà vẫn mở/khóa LED qua BLE và NFC bình thường!
:::
