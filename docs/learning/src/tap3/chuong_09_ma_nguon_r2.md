# Chương 9: Phân tích kiến trúc mã nguồn AutoKey Lite R2

:::objectives Chương 9
Sau khi đã nắm vững toàn bộ kiến thức nền tảng (Tập 1) và nguyên lý 5 giai đoạn vòng đời Digital Key (Tập 2), chương này giúp bạn "giải phẫu" toàn bộ mã nguồn thực tế của **AutoKey Lite R2**:
1. Nắm rõ **cấu trúc thư mục `R2/`**, phân biệt tệp mã nguồn chỉnh sửa được với tệp sinh tự động (`engine.js`, `dist/app.js`) và phần dùng lại có kiểm soát từ `R1/` *(Bắt buộc hiểu)*.
2. Biết chính xác **trách nhiệm, đầu vào, đầu ra và tên hàm quan trọng** của từng module trên cả 4 thành phần: Android App, OEM Server, Access ECU và Body ECU *(Bắt buộc hiểu)*.
3. Đọc hiểu **Call Graph xuyên 4 thiết bị** (từ nút bấm UI → Java/Capacitor → BLE/NFC → C/FreeRTOS → QuickJS-NG → CAN → STM32 Bare-metal) và **máy trạng thái (State Machine)** của `CardProtocol`, `Access` và `Body` *(Bắt buộc hiểu)*.
4. Nắm vững **bản đồ lưu trữ bền (Persistence Map)** trên cả 4 thiết bị để giải thích mọi tình huống mất nguồn/reboot khi bảo vệ đồ án *(Nên hiểu)*.
:::

---

## 9.1. Bản đồ thư mục và quy trình build của AutoKey Lite R2 [BẮT BUỘC HIỂU]

Mã nguồn R2 được tổ chức gọn gàng theo 6 thư mục chức năng (mọi đường dẫn dưới đây tính từ thư mục `R2/`), áp dụng triết lý **"một nguồn sự thật cho lõi mật mã và chính sách"** (`core/` chạy đồng thời trên Node.js kiểm thử, trên Android WebView và trong máy ảo QuickJS-NG của ESP32-S3):

| Thư mục / Tệp | Ngôn ngữ / Nền tảng | Trách nhiệm chính | Tệp sinh tự động (KHÔNG sửa tay) |
|---|---|---|---|
| `core/` | JavaScript (ESM) | Lõi giao thức & mật mã dùng chung: `wire.mjs`, `workshop-pair.mjs`, `phone.mjs`, `access.mjs`, `nfc.mjs`. | *(Đóng gói vào `access/main/engine.js` và `dist/app.js`)* |
| `oem/` | Node.js + PowerShell | Dịch vụ hãng cục bộ HTTP + SQLite (`server.mjs`) và script tạo ảnh NVS 24 KiB (`prepare.ps1`). | `host/build/oem/issuer.sqlite`, `factory.bin` |
| `mobile/` | JS + HTML | Giao diện người dùng (`index.html`, `ui.mjs`) và điều khiển BLE GATT + CoC (`ble.mjs`). | `dist/app.js`, `dist/index.html` (do `build.mjs` sinh) |
| `android/` | Java + Capacitor + Gradle | 6 lớp Native Android (`Keys`, `DigitalKey`, `CocTransport`, `OwnerCard`, `CardProtocol`, `PairMailbox`), cấu hình HCE (`owner_card.xml`) và bài test `R2Instrumentation.java`. | `android/app/build/outputs/apk/debug/app-debug.apk` |
| `access/` | C (ESP-IDF 5.5.1) + JS | Firmware **Access ECU (ESP32-S3)**: `board.c`, `radio.c`, `bus.c`, `pn532.c`, `reader.c`, `engine.mjs`, `partitions.csv`, `sdkconfig.defaults`. | `access/main/engine.js`, `access/build/autokey_r2.bin` |
| `body/` | C (ARM GCC Bare-metal) | Firmware **Body ECU (Blue Pill STM32F103C8T6)**: `logic.h`, `logic.c`, `bluepill.c`, `bluepill.ld`. | `body/build/body.bin` |
| `host/` | Node.js + C + Java + PS1 | Bộ kiểm thử tự động host (`test.mjs`, `interop.mjs`, `bench.mjs`, `test_body.c`, `body_peer.c`, `reader_peer.c`, `CardPeer.java`, `vm_smoke.c`, `check.ps1`, `verify.ps1`). | `host/build/*.exe`, `*.class`, `workshop-final.log` |

:::sec Phần dùng lại có chủ đích từ thư mục `R1/` [NÊN HIỂU]
Khi xem `R2/access/main/CMakeLists.txt` (dòng 1–2) và `R2/mobile/ui.mjs` (dòng 3), bạn sẽ thấy R2 giữ nguyên thư mục `R1/` nằm cạnh để tái sử dụng đúng **4 thành phần hạ tầng ổn định**:
1. `R1/R1-host-work/main/src/protocol.c` & `include/protocol.h`: Bộ đóng/giải khung CAN (`0x100`, `0x101`, `0x180`, `0x181`) không ép kiểu struct.
2. `R1/R1-host-work/main/src/lcd_display.c` & `include/board_pins.h`: Driver LCD SPI ST7735 và hàm kiểm tra xung đột chân `board_pins_conflict()`.
3. `R1/.../src/services/qrImage.ts`: Bộ vẽ ảnh SVG mã QR cho mục chia sẻ trực tiếp.
Vì vậy trên Windows luôn giữ cấu trúc thư mục `R1/` và `R2/` đặt cạnh nhau!
:::

---

## 9.2. Giải phẫu từng module, hàm trọng yếu và Đầu vào → Đầu ra [BẮT BUỘC HIỂU]

### 9.2.1. Lõi giao thức dùng chung (`R2/core/`) [BẮT BUỘC HIỂU]

| Tệp | Hàm / Thành phần chính | Đầu vào | Xử lý & Đầu ra |
|---|---|---|---|
| `core/wire.mjs` | `OP` (1..13), `ACT` (1..19), `RC` (0..13), `packet()`, `readPacket()` | Mã lệnh + mảng byte thân gói | Đóng/mở khung lớp ứng dụng bắt đầu bằng byte ma thuật **`0xA2`**, tối đa **`180 byte`**. |
| `core/wire.mjs` | `jwsInput()`, `sign()`, `verify()`, `compact()`, `unpack()` | Khóa P-256, payload nhị phân | Bọc `eyJhbGciOiJFUzI1NiJ9.<b64>`, ký/xác minh ECDSA P-256 chữ ký thô **64 byte (`r ‖ s`)**. |
| `core/wire.mjs` | `box(key, ctx, dir, data, open)` | Bí mật 32 B, `ctx`, nhãn chiều, dữ liệu | Dẫn khóa `HKDF-SHA256` 32 B, mã hóa/giải mã **AES-256-GCM** với Nonce 12 B + AAD=`ctx` + Tag 16 B. |
| `core/wire.mjs` | `claims()`, `grantFields()`, `transaction()`, `signedData()` | Tham số grant / phiên giao dịch | Dựng & kiểm tra Grant `G2` (`108 B`), chuỗi transcript `AKL2/<ch>/...` và tách miền ký `AKL2/<kind>/...`. |
| `core/workshop-pair.mjs` | `workshopVerifier()`, `vehicleOffer()`, `vehicleFinish()`, `cmac128()`, `ceremonyKeys()` | PIN 8 số + salt 16 B; điểm `X, Y` | Thực thi **SPAKE2+ theo workshop P.76**: `scrypt(4096,8,1,80)`, scalar `mod (n−1) + 1`, xe gửi `Y` trước, xác nhận **AES-CMAC-128** (`M1`, `M2` 16 B). |
| `core/phone.mjs` | `pairOwner()`, `issueGrant()`, `command()` | Kênh `send`, `identity` (Keystore), `carPub`, `action` | Điều phối phía điện thoại cho toàn bộ Pair (`INFO→OFFER→SHARE→CONFIRM→BIND`), ký Grant Friend và gửi lệnh RKE (`PRESENT→BEGIN→PROOF→POLL`). |
| `core/access.mjs` | `Access`: `openVerifier()`, `enroll()`, `exchange()`, `policy()`, `oemEvent()`, `bodyResult()`, `tick()` | Khung đến kèm `(link, channel)` hoặc phản hồi Body | **Bộ não trung tâm của Access ECU:** quản lý trạng thái `state`, 3 lượt thử, SPAKE2+, kiểm quyền theo thứ tự, giao tiếp CAN 1 giao dịch/lúc, bảng `taps` NFC 5 phút, và chuỗi `OP.OEM_EVENT`. |
| `core/nfc.mjs` | `readerCommand(ecu, lease, s, frame)` | Lệnh nội bộ **`0xA3`** (bước 1..6) từ `reader.c` | Dựng kênh tạm **ECDH P-256** cho NFC (`AUTH0`), ký xác nhận reader (`0x74`), bọc giải mã AES-GCM cho `PRESENT`, `BEGIN`, `PROOF`, `POLL` và chuyển sang `ecu.exchange(..., 'NFC', ...)`. |

### 9.2.2. Ứng dụng Android (`R2/mobile/` và `R2/android/.../r2/`) [BẮT BUỘC HIỂU]

| Tệp | Lớp / Hàm trọng yếu | Vai trò & Liên kết hệ thống |
|---|---|---|
| `mobile/ui.mjs` | `refresh()`, `run()`, `oem()`, `trackOwner()`, `actions.*` | Điều khiển giao diện nút bấm; gọi plugin `DigitalKey`, `ble.mjs` và `CapacitorHttp.post('http://127.0.0.1:8787/v1')` (chạy qua `adb reverse`). |
| `mobile/ble.mjs` | `connect()`, `disconnect()`, `send()` | Quét UUID `9f7b0000-...`, gọi `createBond()`, đọc GATT `9f7b0001-...` kiểm `version===1`, mở `CocTransport.open(psm)` và gửi/nhận từng khung Base64URL. |
| `Keys.java` | `publicBytes()`, `protection()`, `sign()` | Quản lý cặp khóa P-256 trong `AndroidKeyStore` (`akl2.device.p256`), ưu tiên **StrongBox → TEE → software**, chuyển chữ ký DER sang 64 byte thô (`r ‖ s`). |
| `DigitalKey.java` | `approve()`, `status()`, `sign()`, `save()`, `confirmNfc()`, `nfcFrame()` | Cầu nối Capacitor; bắt buộc xác thực màn hình (`approvedUntil` 30 s, tiêu thụ 1 lần ở `sign()`); bảo vệ ghi `SharedPreferences("r2")` chống xung đột vai trò (`IDENTITY_CONFLICT`). |
| `CocTransport.java` | `open()`, `exchange()`, `stop()` | Mở `BluetoothDevice.createL2capChannel(psm)` (API ≥ 29, bắt buộc `BOND_BONDED`), đọc/ghi khung 2-byte big-endian trên luồng riêng có timeout `12 s`. |
| `OwnerCard.java` | `onCreate()`, `processCommandApdu()`, `onDeactivated()` | Dịch vụ `HostApduService` nhận mọi APDU từ chip NFC Android (AID `F0414B4C320101`). Kiểm tra khóa màn hình (`isDeviceSecure && !isDeviceLocked && isInteractive`), chuyển qua `PairMailbox` trước rồi mới tới `CardProtocol`. |
| `CardProtocol.java` | `process()`, `crypt()`, `verify()`, `armConfirmation()`, `removed()` | Máy trạng thái Standard Transaction NFC 5 giai đoạn (`stage 0..4 → -1`), chạy **ECDH**, **HKDF**, **AES-256-GCM** và xác minh chữ ký xe khớp từng byte với `core/nfc.mjs`. |
| `PairMailbox.java` | `arm()`, `confirmed()`, `submit()`, `handle()`, `reset()` | Hộp thư đảo chiều Poller/Listener cho ghép NFC 2 lần chạm (`INS 0x75` kéo gói đi, `INS 0x76` trả phản hồi về Promise JS), tự hủy sau 60 s hoặc khi nhấc máy. |

### 9.2.3. Firmware Access ECU (`R2/access/`), Body ECU (`R2/body/`) và OEM (`R2/oem/`) [BẮT BUỘC HIỂU]

| Tệp | Hàm / Task chính | Kiến trúc thực thi & Tương tác phần cứng |
|---|---|---|
| `access/engine.mjs` | `port`, `globalThis.aklEvent()` | Bao bọc đối tượng `Access` để C gọi vào QuickJS qua 1 điểm vào duy nhất `aklEvent(kind, link, hex, extra)` và chuyển ngược 9 hàm hệ thống từ `globalThis.AKL`. |
| `access/main/board.c` | `app_main()`, `worker()`, `native()` (op 0..8), `board_exchange()`, `board_queue()` | Khởi tạo 3 phân vùng NVS (`nvs`, `akl_r2`, `akl_keys`), LCD, CAN, BLE, rồi tạo tác vụ FreeRTOS **`worker`** (stack 64 KiB, QuickJS max stack 48 KiB). Vòng lặp tuần tự `10 ms`: `bus_poll()` → nhận khung BLE từ `inbox` → `reader_poll()` → `pn532_poll()` → `tick` → đọc nút `GPIO4` (3 s / 8 s). |
| `access/main/radio.c` | `radio_start()`, `on_gap()`, `discover()`, `coc()`, `radio_send()`, `radio_current()` | Chạy ngăn xếp NimBLE trên `host_task`; cấu hình Security Level 4 (`sm_sc_only=1`, `DISPLAY_ONLY`), GATT info + L2CAP CoC server `PSM 0x81`, quản lý nguyên tử `epoch/opened/tx_pending`. |
| `access/main/bus.c` | `bus_start()`, `service()` (task `can-r2`), `bus_submit()`, `poll_driver()`, `bus_poll()` | Chạy tác vụ CAN priority 5: phát heartbeat `0x181` mỗi 200 ms, kiểm chuỗi 3 heartbeat Body `0x180` (`streak>=3`), gửi lệnh `0x100` single-shot (`ss=1`), nhận `0x101` đẩy qua FreeRTOS Queue `mailbox` về `worker`. |
| `access/main/pn532.c` | `pn532_start()`, `pn532_poll()`, `command()`, `exchange()` | Driver UART1 (`GPIO15/16`, 115200) chuẩn NXP UM0701-02; dò thẻ Type 4A (`0x4A`) mỗi 180 ms, truyền APDU qua `0x40`, dò nhấc thẻ bằng `Diagnose 0x06`. |
| `access/main/reader.c` | `reader_present()`, `reader_removed()`, `reader_poll()`, `pair_step()`, `final()` | Điều phối trình tự APDU (`SELECT`, `0x70/74/71/72`, hoặc `0x75/76` cho ghép NFC), gọi `board_exchange("NFC", lease, 0xA3...)`, quản lý cờ `held/pending/commissioning/confirming`. |
| `body/logic.c` & `bluepill.c` | `body_tick()`, `body_receive()`, `main()`, `next_boot()`, `log_tx()` | Firmware bare-metal Cortex-M3 trên thạch anh 8 MHz; tăng `boot` trên trang Flash `0x0800FC00`; phát `0x180` mỗi 200 ms; nhận `0x100` kiểm `ready`/`generation`/`tx`, đóng ngắt **`LED PC13`** (`GPIOC->BSRR`) và phản hồi `0x101` + log UART `PA9`. |
| `oem/server.mjs` | `Manufacturer.account()`, `provision()`, `request()`, `serve()` | Quản lý SQLite có giao dịch nguyên tử `BEGIN IMMEDIATE`, lắng nghe `127.0.0.1:8787/v1`, xác thực `Bearer` 43 ký tự, phục vụ 13 `op`: `vehicle`, `pin`, `enrolled`, `invite`, `accept`, `inspect`, `deliver`, `collect`, `activated`, `loss`, `pending`, `ack`. |

---

## 9.3. Call Graph xuyên 4 thành phần và Máy trạng thái cốt lõi [BẮT BUỘC HIỂU]

Để dễ hình dung toàn bộ luồng gọi hàm khi giải thích trước hội đồng, hãy xem hai sơ đồ tổng hợp sau đây: **Call Graph kiến trúc xuyên 4 thiết bị** (Hình 9.1) và **Các máy trạng thái cốt lõi** (Hình 9.2).

<figure class="diagram">
<svg viewBox="0 0 760 286" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="cg-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="cg-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
    <marker id="cg-o" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#b45309"/></marker>
  </defs>

  <!-- Column 1: Android -->
  <rect x="8" y="8" width="212" height="270" rx="7" fill="#eff6ff" stroke="#3b82f6"/>
  <rect x="8" y="8" width="212" height="24" rx="7" fill="#1e3a8a"/>
  <text x="114" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">1. ANDROID APP (CAPACITOR)</text>

  <rect x="18" y="40" width="192" height="36" rx="4" fill="#fff" stroke="#2563eb"/>
  <text x="114" y="54" text-anchor="middle" fill="#0f2942" font-size="8" font-weight="700">mobile/ui.mjs (actions.*)</text>
  <text x="114" y="67" text-anchor="middle" fill="#475569" font-size="7.1">run() · trackOwner() · oem() HTTP</text>

  <rect x="18" y="88" width="192" height="34" rx="4" fill="#dbeafe" stroke="#1d4ed8"/>
  <text x="114" y="102" text-anchor="middle" fill="#1e3a8a" font-size="8" font-weight="700">core/phone.mjs + wire.mjs</text>
  <text x="114" y="114" text-anchor="middle" fill="#1d4ed8" font-size="7.1">pairOwner() · command() · issueGrant()</text>

  <rect x="18" y="136" width="92" height="44" rx="4" fill="#fff" stroke="#2563eb"/>
  <text x="64" y="151" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">ble.mjs +</text>
  <text x="64" y="162" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">CocTransport</text>
  <text x="64" y="173" text-anchor="middle" fill="#475569" font-size="6.8">open/exchange</text>

  <rect x="118" y="136" width="92" height="44" rx="4" fill="#fef3c7" stroke="#d97706"/>
  <text x="164" y="151" text-anchor="middle" fill="#92400e" font-size="7.6" font-weight="700">OwnerCard +</text>
  <text x="164" y="162" text-anchor="middle" fill="#92400e" font-size="7.6" font-weight="700">CardProtocol</text>
  <text x="164" y="173" text-anchor="middle" fill="#78350f" font-size="6.8">+ PairMailbox</text>

  <rect x="18" y="196" width="192" height="34" rx="4" fill="#fff" stroke="#0f2942"/>
  <text x="114" y="210" text-anchor="middle" fill="#0f2942" font-size="8" font-weight="700">DigitalKey.java + Keys.java</text>
  <text x="114" y="222" text-anchor="middle" fill="#dc2626" font-size="7.1">approve() · AndroidKeyStore.sign()</text>

  <rect x="18" y="240" width="192" height="30" rx="4" fill="#eef2ff" stroke="#4f46e5"/>
  <text x="114" y="253" text-anchor="middle" fill="#312e81" font-size="7.6" font-weight="700">↔ OEM PC (127.0.0.1:8787/v1)</text>
  <text x="114" y="264" text-anchor="middle" fill="#4338ca" font-size="6.8">adb reverse → oem/server.mjs (SQLite)</text>

  <line x1="114" y1="76" x2="114" y2="86" stroke="#1d4ed8" stroke-width="1.2" marker-end="url(#cg-b)"/>
  <line x1="64" y1="122" x2="64" y2="134" stroke="#1d4ed8" stroke-width="1.2" marker-end="url(#cg-b)"/>
  <line x1="164" y1="122" x2="164" y2="134" stroke="#b45309" stroke-width="1.2" marker-end="url(#cg-o)"/>
  <line x1="114" y1="180" x2="114" y2="194" stroke="#0f2942" stroke-width="1.2" marker-end="url(#cg-b)"/>

  <!-- Column 2: Access ECU -->
  <rect x="258" y="8" width="298" height="270" rx="7" fill="#f0fdfa" stroke="#0d9488"/>
  <rect x="258" y="8" width="298" height="24" rx="7" fill="#0d7377"/>
  <text x="407" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">2. ACCESS ECU (ESP32-S3 · FREERTOS + QUICKJS)</text>

  <rect x="268" y="40" width="134" height="50" rx="4" fill="#fff" stroke="#2563eb"/>
  <text x="335" y="55" text-anchor="middle" fill="#1e3a8a" font-size="7.8" font-weight="700">radio.c (host_task)</text>
  <text x="335" y="67" text-anchor="middle" fill="#475569" font-size="7">NimBLE CoC (PSM 0x81)</text>
  <text x="335" y="79" text-anchor="middle" fill="#1d4ed8" font-size="7">→ board_queue(inbox)</text>

  <rect x="412" y="40" width="134" height="50" rx="4" fill="#fffbeb" stroke="#d97706"/>
  <text x="479" y="55" text-anchor="middle" fill="#92400e" font-size="7.8" font-weight="700">pn532.c + reader.c</text>
  <text x="479" y="67" text-anchor="middle" fill="#78350f" font-size="7">UART1 HSU → APDU</text>
  <text x="479" y="79" text-anchor="middle" fill="#b45309" font-size="7">→ board_exchange("NFC")</text>

  <rect x="268" y="106" width="278" height="44" rx="4" fill="#ffffff" stroke="#0f2942" stroke-width="1.3"/>
  <text x="407" y="121" text-anchor="middle" fill="#0f2942" font-size="8.1" font-weight="700">board.c (task "worker" duy nhất · 64 KiB)</text>
  <text x="407" y="133" text-anchor="middle" fill="#334155" font-size="7.1">Cầu C↔JS: event() gọi aklEvent() · native(0..8) lộ AKL.*</text>
  <text x="407" y="144" text-anchor="middle" fill="#64748b" font-size="6.9">LCD ST7735 · Nút GPIO4 · NVS akl_r2 &amp; akl_oem</text>

  <rect x="268" y="164" width="278" height="46" rx="4" fill="#ccfbf1" stroke="#0d9488" stroke-width="1.3"/>
  <text x="407" y="179" text-anchor="middle" fill="#115e59" font-size="8.2" font-weight="700">QuickJS-NG: engine.js (access.mjs + nfc.mjs)</text>
  <text x="407" y="191" text-anchor="middle" fill="#0f766e" font-size="7.2">Access.exchange() → enroll() / policy() / oemEvent()</text>
  <text x="407" y="203" text-anchor="middle" fill="#0f766e" font-size="7.1">readerCommand(0xA3) · bodyResult() · tick()</text>

  <rect x="268" y="224" width="278" height="44" rx="4" fill="#fff" stroke="#15803d"/>
  <text x="407" y="239" text-anchor="middle" fill="#14532d" font-size="8" font-weight="700">bus.c (task "can-r2" · TWAI 500 kbit/s)</text>
  <text x="407" y="251" text-anchor="middle" fill="#166534" font-size="7.1">bus_submit() → CAN 0x100 · poll_driver() ↔ mailbox</text>
  <text x="407" y="262" text-anchor="middle" fill="#475569" font-size="6.9">Dùng R1/protocol.c codec · HB 0x181/0x180</text>

  <line x1="335" y1="90" x2="335" y2="104" stroke="#1d4ed8" stroke-width="1.2" marker-end="url(#cg-b)" marker-start="url(#cg-b)"/>
  <line x1="479" y1="90" x2="479" y2="104" stroke="#b45309" stroke-width="1.2" marker-end="url(#cg-o)" marker-start="url(#cg-o)"/>
  <line x1="407" y1="150" x2="407" y2="162" stroke="#0f766e" stroke-width="1.4" marker-end="url(#cg-g)" marker-start="url(#cg-g)"/>
  <line x1="407" y1="210" x2="407" y2="222" stroke="#0f766e" stroke-width="1.4" marker-end="url(#cg-g)" marker-start="url(#cg-g)"/>

  <!-- Wireless links between Col 1 & Col 2 -->
  <path d="M 210 154 L 238 154 L 238 64 L 266 64" fill="none" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#cg-b)" marker-start="url(#cg-b)"/>
  <text x="239" y="102" text-anchor="middle" fill="#1d4ed8" font-size="7.2" font-weight="700" transform="rotate(-90 239 102)">BLE CoC</text>

  <path d="M 210 172 L 246 172 L 246 82 L 410 82" fill="none" stroke="#b45309" stroke-width="1.3" stroke-dasharray="3,2" marker-end="url(#cg-o)" marker-start="url(#cg-o)"/>

  <!-- Column 3: Body ECU -->
  <rect x="594" y="8" width="158" height="270" rx="7" fill="#f0fdf4" stroke="#16a34a"/>
  <rect x="594" y="8" width="158" height="24" rx="7" fill="#15803d"/>
  <text x="673" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">3. BODY ECU (STM32)</text>

  <rect x="604" y="54" width="138" height="58" rx="5" fill="#fff" stroke="#15803d"/>
  <text x="673" y="71" text-anchor="middle" fill="#14532d" font-size="8" font-weight="700">body/bluepill.c</text>
  <text x="673" y="84" text-anchor="middle" fill="#334155" font-size="7.1">CAN1 PB8/PB9 · 8 MHz</text>
  <text x="673" y="96" text-anchor="middle" fill="#334155" font-size="7.1">next_boot() Flash cuối</text>
  <text x="673" y="106" text-anchor="middle" fill="#475569" font-size="6.8">UART1 PA9 log_tx()</text>

  <rect x="604" y="132" width="138" height="62" rx="5" fill="#dcfce7" stroke="#15803d" stroke-width="1.3"/>
  <text x="673" y="149" text-anchor="middle" fill="#14532d" font-size="8" font-weight="700">body/logic.c</text>
  <text x="673" y="162" text-anchor="middle" fill="#166534" font-size="7.2">body_tick() (600ms/10s)</text>
  <text x="673" y="175" text-anchor="middle" fill="#166534" font-size="7.2">body_receive(0x181/0x100)</text>
  <text x="673" y="187" text-anchor="middle" fill="#14532d" font-size="7">Idempotency + Interlock</text>

  <rect x="604" y="216" width="138" height="46" rx="5" fill="#14532d"/>
  <circle cx="624" cy="239" r="7" fill="#4ade80" stroke="#fff"/>
  <text x="684" y="236" text-anchor="middle" fill="#fff" font-size="8.4" font-weight="700">LED cửa PC13</text>
  <text x="684" y="249" text-anchor="middle" fill="#bbf7d0" font-size="7">GPIOC-&gt;BSRR (low=mở)</text>

  <line x1="673" y1="112" x2="673" y2="130" stroke="#15803d" stroke-width="1.3" marker-end="url(#cg-g)" marker-start="url(#cg-g)"/>
  <line x1="673" y1="194" x2="673" y2="214" stroke="#15803d" stroke-width="1.4" marker-end="url(#cg-g)"/>

  <!-- CAN link Col 2 <-> Col 3 -->
  <line x1="548" y1="246" x2="592" y2="246" stroke="#15803d" stroke-width="1.8" marker-end="url(#cg-g)" marker-start="url(#cg-g)"/>
  <text x="572" y="238" text-anchor="middle" fill="#14532d" font-size="7.5" font-weight="700">CAN</text>
</svg>
<figcaption>Hình 9.1: Call Graph và kiến trúc phân lớp xuyên suốt các module mã nguồn AutoKey Lite R2.</figcaption>
</figure>

<figure class="diagram">
<svg viewBox="0 0 760 198" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="sm9-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/></marker>
    <marker id="sm9-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#15803d"/></marker>
    <marker id="sm9-r" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#dc2626"/></marker>
  </defs>

  <!-- Panel A: CardProtocol.java State Machine -->
  <rect x="8" y="8" width="744" height="86" rx="7" fill="#fffbeb" stroke="#fcd34d"/>
  <text x="20" y="24" fill="#92400e" font-size="8.8" font-weight="700">A. MÁY TRẠNG THÁI NFC HCE TRONG CardProtocol.java (MỘT CHỨNG MINH DUY NHẤT MỖI LẦN CHẠM)</text>

  <rect x="18" y="38" width="84" height="36" rx="18" fill="#fff" stroke="#0f2942"/><text x="60" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#0f2942">stage = 0</text><text x="60" y="66" text-anchor="middle" font-size="6.8" fill="#475569">Chờ SELECT</text>
  <line x1="102" y1="56" x2="128" y2="56" stroke="#0f2942" stroke-width="1.3" marker-end="url(#sm9-b)"/>

  <rect x="132" y="38" width="90" height="36" rx="18" fill="#fef3c7" stroke="#d97706"/><text x="177" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#92400e">stage = 1</text><text x="177" y="66" text-anchor="middle" font-size="6.8" fill="#78350f">Chờ AUTH0 0x70</text>
  <line x1="222" y1="56" x2="252" y2="56" stroke="#0f2942" stroke-width="1.3" marker-end="url(#sm9-b)"/>

  <rect x="256" y="38" width="106" height="36" rx="18" fill="#eef2ff" stroke="#4f46e5"/><text x="309" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#312e81">stage = 2 (Friend)</text><text x="309" y="66" text-anchor="middle" font-size="6.8" fill="#4338ca">Chờ Grant 0x74</text>
  <line x1="362" y1="56" x2="390" y2="56" stroke="#0f2942" stroke-width="1.3" marker-end="url(#sm9-b)"/>
  <path d="M 192 38 Q 310 24 420 38" fill="none" stroke="#0f766e" stroke-width="1.2" stroke-dasharray="3,2" marker-end="url(#sm9-g)"/>
  <text x="310" y="33" text-anchor="middle" fill="#0f766e" font-size="6.8" font-weight="700">Owner bỏ qua stage 2</text>

  <rect x="394" y="38" width="94" height="36" rx="18" fill="#dbeafe" stroke="#2563eb"/><text x="441" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#1e3a8a">stage = 3</text><text x="441" y="66" text-anchor="middle" font-size="6.8" fill="#1d4ed8">Chờ AUTH1 0x71</text>
  <line x1="488" y1="56" x2="516" y2="56" stroke="#0f2942" stroke-width="1.3" marker-end="url(#sm9-b)"/>

  <rect x="520" y="38" width="100" height="36" rx="18" fill="#dcfce7" stroke="#16a34a"/><text x="570" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#14532d">stage = 4</text><text x="570" y="66" text-anchor="middle" font-size="6.8" fill="#166534">Chờ Result 0x72</text>
  <line x1="620" y1="56" x2="648" y2="56" stroke="#dc2626" stroke-width="1.3" marker-end="url(#sm9-r)"/>

  <rect x="652" y="38" width="90" height="36" rx="18" fill="#fee2e2" stroke="#dc2626"/><text x="697" y="54" text-anchor="middle" font-size="7.8" font-weight="700" fill="#991b1b">stage = −1</text><text x="697" y="66" text-anchor="middle" font-size="6.8" fill="#b91c1c">Khóa tới khi nhấc</text>
  <text x="380" y="86" text-anchor="middle" fill="#991b1b" font-size="7.2">Mọi lỗi giải mã / sai chữ ký / màn hình khóa → removed(), stage = −1, trả 69 85 (DENIED) · Nhấc máy gọi onDeactivated() → stage = 0</text>

  <!-- Panel B: Body ECU State Machine -->
  <rect x="8" y="104" width="744" height="86" rx="7" fill="#f0fdf4" stroke="#86efac"/>
  <text x="20" y="120" fill="#14532d" font-size="8.8" font-weight="700">B. MÁY TRẠNG THÁI BODY ECU TRONG body/logic.c (INTERLOCK &amp; HEARTBEAT 600 MS)</text>

  <rect x="20" y="134" width="128" height="40" rx="20" fill="#f1f5f9" stroke="#64748b"/><text x="84" y="151" text-anchor="middle" font-size="8" font-weight="700" fill="#334155">NOT READY</text><text x="84" y="164" text-anchor="middle" font-size="6.9" fill="#64748b">Từ chối mọi 0x100</text>
  <line x1="148" y1="150" x2="206" y2="150" stroke="#15803d" stroke-width="1.4" marker-end="url(#sm9-g)"/>
  <text x="177" y="144" text-anchor="middle" fill="#15803d" font-size="6.9" font-weight="700">0x181 ready=1</text>
  <line x1="206" y1="162" x2="150" y2="162" stroke="#dc2626" stroke-width="1.2" stroke-dasharray="3,2" marker-end="url(#sm9-r)"/>
  <text x="177" y="174" text-anchor="middle" fill="#dc2626" font-size="6.8">HB mất ≥600ms</text>

  <rect x="210" y="134" width="144" height="40" rx="20" fill="#fee2e2" stroke="#dc2626"/><text x="282" y="151" text-anchor="middle" font-size="8" font-weight="700" fill="#991b1b">LOCKED (state=0)</text><text x="282" y="164" text-anchor="middle" font-size="6.9" fill="#7f1d1d">LED PC13 TẮT · START→res=2</text>
  <line x1="354" y1="148" x2="416" y2="148" stroke="#15803d" stroke-width="1.4" marker-end="url(#sm9-g)"/>
  <text x="385" y="142" text-anchor="middle" fill="#15803d" font-size="7" font-weight="700">UNLOCK (2)</text>
  <line x1="416" y1="162" x2="356" y2="162" stroke="#dc2626" stroke-width="1.3" marker-end="url(#sm9-r)"/>
  <text x="385" y="174" text-anchor="middle" fill="#991b1b" font-size="7" font-weight="700">LOCK (1)</text>

  <rect x="420" y="134" width="136" height="40" rx="20" fill="#dcfce7" stroke="#15803d" stroke-width="1.4"/><text x="488" y="151" text-anchor="middle" font-size="8" font-weight="700" fill="#14532d">UNLOCKED (state=1)</text><text x="488" y="164" text-anchor="middle" font-size="6.9" fill="#166534">LED PC13 SÁNG</text>
  <line x1="556" y1="148" x2="604" y2="148" stroke="#15803d" stroke-width="1.4" marker-end="url(#sm9-g)"/>
  <text x="580" y="142" text-anchor="middle" fill="#15803d" font-size="7" font-weight="700">START(4)</text>
  <line x1="604" y1="162" x2="558" y2="162" stroke="#0f2942" stroke-width="1.2" stroke-dasharray="3,2" marker-end="url(#sm9-b)"/>
  <text x="581" y="174" text-anchor="middle" fill="#475569" font-size="6.7">hết 10 s</text>

  <rect x="608" y="134" width="134" height="40" rx="20" fill="#dbeafe" stroke="#1d4ed8"/><text x="675" y="151" text-anchor="middle" font-size="8" font-weight="700" fill="#1e3a8a">START_AUTH (5)</text><text x="675" y="164" text-anchor="middle" font-size="6.9" fill="#1d4ed8">LED sáng · LOCK xóa cả 2</text>
</svg>
<figcaption>Hình 9.2: Hai máy trạng thái thực thi thực tế trong <code>CardProtocol.java</code> (trên) và <code>R2/body/logic.c</code> (dưới).</figcaption>
</figure>

---

## 9.4. Bản đồ dữ liệu lưu trữ bền (Persistence Map) qua mất nguồn [NÊN HIỂU]

Khi giảng viên hỏi *"Rút điện bo ESP32-S3 / tắt ứng dụng Android / khởi động lại PC thì dữ liệu nào còn, dữ liệu nào mất?"*, bạn chỉ cần dựa vào bảng sau:

| Thiết bị | Kho lưu bền (Còn sau mất điện) | Dữ liệu chỉ trên RAM (Mất sau mất điện) |
|---|---|---|
| **Android App** | • `AndroidKeyStore`: cặp khóa P-256 `akl2.device.p256`<br>• `SharedPreferences("r2")`: `candidate`, `owner`, `friend`, `tap`<br>• `localStorage`: danh sách `issued` (chỉ để hiện menu QR) | • `approvedUntil` (30 s)<br>• Trạng thái kết nối BLE/CoC (`device`, `socket`)<br>• Trạng thái phiên `CardProtocol`, `PairMailbox` |
| **Access ECU (ESP32-S3)** | • NVS `akl_r2/access` (`state3`): `key`, `owner`, `staged`, `ticket`, `awaitTracking`, `tries`, `revoked` (≤96), `seen` (≤96), `retired` (≤16), `floor`, `sequence`, `lastEvent`<br>• NVS `akl_r2/can`: `boot` (tăng +1 mỗi lần boot)<br>• NVS `akl_oem/factory`: `ticket` (chỉ đọc)<br>• NVS `nvs`: bảng BLE Bond (≤4 máy) | • Đồng hồ thời gian thực `this.clock` (phải đặt lại `ACT.TIME` sau reboot!)<br>• Cửa sổ ghép `this.window`, phiên `this.links`, bộ đệm `this.taps` (5 phút), trạng thái `this.bus` và CAN `streak` |
| **Body ECU (Blue Pill)** | • Trang Flash cuối `0x0800FC00` (512 halfword): `body_boot_id` tăng +1 mỗi lần cấp nguồn lạnh | • `body_t`: trạng thái `LED PC13` (luôn reset về khóa = tắt khi cấp nguồn!), `ready`, `generation`, `transaction`, `START_AUTH` |
| **OEM Server (PC)** | • SQLite `host/build/oem/issuer.sqlite` (`PRAGMA synchronous=FULL`): tài khoản (hash bearer), xe, khóa riêng `issuer`, PIN chờ ghép, lời mời `invite:*`, hàng đợi `car.queue` | • Kết nối HTTP đang mở trên `127.0.0.1:8787` |

---

:::summary Kiến thức trọng tâm Chương 9
- **Kiến trúc "một lõi chung":** `R2/core/` chứa toàn bộ mật mã và chính sách truy cập, chạy thống nhất trên Node.js (test), WebView (Android) và QuickJS-NG (ESP32-S3 `worker` đơn luồng tuần tự).
- **Ranh giới sạch giữa Giao vận và Chính sách:** `radio.c`/`CocTransport.java` (BLE CoC), `pn532.c`/`reader.c`/`OwnerCard.java` (NFC), `bus.c`/`bluepill.c` (CAN) chỉ lo vận chuyển khung và tính sống của liên kết (`lease`, `streak`), còn mọi quyết định tin cậy tập trung tại `core/access.mjs`, `core/phone.mjs`, `CardProtocol.java` và `body/logic.c`.
- **Hiểu trạng thái bền vs RAM:** Khóa, thu hồi, lượt thử và `floor` sống qua reboot; riêng đồng hồ `clock` của Access và trạng thái LED của Body trở về trạng thái an toàn ban đầu khi mất nguồn.
:::

---

## 9.5. Câu hỏi tự kiểm tra Chương 9

:::qa Bộ 7 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Tại sao trong AutoKey Lite R2, tệp `R2/access/main/engine.js` có dung lượng ~110 KiB lại **không nên chỉnh sửa trực tiếp**? Muốn sửa logic kiểm quyền của Access ECU thì phải sửa tệp nào và chạy lệnh gì?
> **Đáp án:** `engine.js` là tệp đầu ra minify được sinh tự động bởi `esbuild` (`R2/build.mjs`) từ `R2/access/engine.mjs` và các tệp trong `R2/core/`. Muốn sửa logic kiểm quyền, ta phải sửa `R2/core/access.mjs` rồi chạy `npm --prefix R2 run build` (hoặc `node R2/build.mjs --ecu`) để đóng gói lại trước khi build ESP-IDF.

**Câu 2 [Bắt buộc hiểu]:** Trên firmware ESP32-S3 (`R2/access/main/board.c`), vì sao toàn bộ lõi QuickJS-NG (`Access`) được thiết kế chạy trong **đúng một tác vụ FreeRTOS duy nhất (`worker`)** thay vì gọi trực tiếp từ callback của NimBLE hay ngắt CAN?
> **Đáp án:** Vì QuickJS-NG không an toàn đa luồng (*single-threaded runtime*) và trạng thái bảo mật (pairing, danh sách thu hồi, giao dịch CAN, ghi NVS) phải được cập nhật **tuần tự, nguyên tử** để tránh lỗi tranh chấp (*race condition*). Nhờ `inbox` (từ `radio.c`) và `mailbox` (từ `bus.c`) đổ về `worker`, tại mỗi thời điểm chỉ có đúng một sự kiện tác động lên `Access`.

**Câu 3 [Nên hiểu]:** Khi nút nhấn `GPIO4` trên ESP32-S3 được nhấn giữ 3 giây trong lúc bo **đã đăng ký Owner rồi**, hàm `aklEvent("window", ...)` trong `R2/access/engine.mjs` trả về chuỗi gì và hành vi của bo khác gì lúc chưa có Owner?
> **Đáp án:** Khi `access.state.owner` đã tồn tại, `engine.mjs` (dòng 18) trả về **`"BOND"`** thay vì gọi `openVerifier()`. Điều này chỉ mở cửa sổ `60 giây` cho phép **hiển thị BLE Passkey 6 số** (phục vụ thiết bị Friend mới hoặc máy thay thế khi báo mất Owner kết nối BLE bảo mật), chứ **tuyệt đối không mở cửa sổ đăng ký Owner thứ hai**!

**Câu 4 [Nên hiểu]:** Trong `R2/body/bluepill.c`, hàm `next_boot()` dùng trang Flash cuối `0x0800FC00` để làm gì, và chuyện gì xảy ra sau 512 lần cấp nguồn lạnh mà không nạp xóa trang đó?
> **Đáp án:** Blue Pill STM32F103 không có EEPROM phần cứng, nên mỗi lần khởi động lạnh `next_boot()` tìm ô halfword `0xFFFF` đầu tiên trong trang cuối 1 KiB (512 ô) và ghi về `0x0000` để lấy số `body_boot_id` tăng đơn điệu (1..512), chống lặp lại bộ đếm heartbeat `alive`. Khi đủ 512 lần (hết trang), `next_boot()` trả `0` và `main()` cố ý đứng yên (`for(;;)__WFI();`) thay vì tự xóa trang để tránh tái sử dụng `boot_id` cũ!

**Câu 5 [Bắt buộc hiểu]:** Giải thích ngắn gọn trách nhiệm của 3 lớp Java phía NFC trong Android: `OwnerCard.java`, `PairMailbox.java` và `CardProtocol.java`.
> **Đáp án:** `OwnerCard.java` là `HostApduService` nhận APDU từ Android OS và kiểm tra điều kiện khóa màn hình; `PairMailbox.java` làm hộp thư tạm trung gian cho luồng ghép NFC 2 lần chạm (`INS 0x75/0x76` và `armConfirmation`); `CardProtocol.java` là máy trạng thái mật mã Standard Transaction (ECDH, HKDF, AES-GCM, ECDSA) cho chạm mở khóa (`0x70/74/71/72`) và xác nhận lần chạm 2.

**Câu 6 [Nên hiểu]:** Trong `R2/oem/server.mjs`, tại sao mỗi yêu cầu HTTP `POST /v1` đều được bọc trong `this.atomic(() => ...)` sử dụng `BEGIN IMMEDIATE` của SQLite?
> **Đáp án:** `BEGIN IMMEDIATE` chiếm khóa ghi ngay từ đầu giao dịch, ngăn hai yêu cầu đồng thời (ví dụ hai lần gọi `enrolled` hoặc hai lần gọi `loss` cùng lúc) đọc cùng trạng thái cũ rồi ghi đè lẫn nhau gây trùng `sequence` hoặc cấp sai trạng thái.

**Câu 7 [Nên hiểu]:** Nếu rút điện bo Blue Pill rồi cắm lại (nhưng ESP32-S3 vẫn chạy), trạng thái đèn LED `PC13` sẽ ra sao và Access ECU phát hiện sự thay đổi này ở dòng code nào?
> **Đáp án:** Khi Blue Pill khởi động lại, `body.state` về `0` (LED `PC13` tắt = khóa) và `body_boot_id` tăng lên `+1`. Trong `R2/access/main/bus.c` (dòng 81), `poll_driver()` phát hiện `body_boot != e.body_boot_id` nên lập tức đặt lại `streak = 0; ready_sent = false; pending[0] = 0;`, chờ nhận đủ 3 nhịp heartbeat hợp lệ mới từ Blue Pill trước khi cho phép gửi lệnh CAN tiếp theo.
:::
