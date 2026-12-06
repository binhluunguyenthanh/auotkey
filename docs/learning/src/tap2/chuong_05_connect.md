# Chương 5: Connect — Khám phá, Kết nối BLE, L2CAP CoC và Quản lý phiên

:::objectives Chương 5
Sau khi hoàn thành chương này, bạn sẽ hiểu tường tận cách điện thoại và Access ECU tìm thấy nhau, dựng đường hầm truyền tin bảo mật và duy trì phiên làm việc ổn định:
1. Giải thích đầy đủ vòng đời một kết nối BLE từ **khám phá (Advertising/Scan)** → **kết nối vật lý** → **bảo mật đường truyền (SMP Bond, LE SC)** → **đọc GATT lấy phiên bản & SPSM** → **mở kênh L2CAP CoC** *(Bắt buộc hiểu)*.
2. Phân biệt rõ hai kịch bản: **kết nối lần đầu** (cần mở cửa sổ nhấn nút để hiển thị Passkey 6 số) và **kết nối lại của máy đã Bond** (tự động bật mã hóa lại không cần nhập Passkey) *(Bắt buộc hiểu)*.
3. Hiểu sâu cơ chế **quản lý phiên bằng `lease` / `epoch`**, kiểm tra **`radio_current()`**, timeout `30 s / 15 s` và đóng khung độ dài 2 byte trên kênh L2CAP CoC trong `radio.c`, `CocTransport.java`, `ble.mjs` và `access.mjs` *(Nên hiểu)*.
4. Trình bày chính xác sự khác biệt giữa **BLE Pairing OOB trong chuẩn CCC** và **Passkey hiển thị trên LCD trong AutoKey Lite R2** *(Bắt buộc hiểu)*.
:::

---

## 5.1. Tại sao kết nối BLE của Digital Key có nhiều tầng lớp đến vậy? [BẮT BUỘC HIỂU]

Nếu bạn từng làm bài tập ESP32 bật tắt đèn qua app BLE thông thường, bạn chỉ cần quét tên thiết bị, bấm kết nối rồi ghi byte `0x01` vào một GATT Characteristic là đèn sáng. Nhưng trong Smart Car Access (HELLA PDF tr. 34, 54) và AutoKey Lite R2, quá trình **Connect** gồm tới **5 lớp bảo vệ lồng nhau**. Tại sao lại cần nhiều bước như vậy?

:::led Ẩn dụ "Tòa nhà bảo mật 5 cửa" cho bước Connect trên mô hình LED
1. **Cửa 1 — Biển hiệu (GAP Advertising):** Bo ESP32-S3 liên tục phát tín hiệu quảng bá Service UUID `9f7b0000-...` để điện thoại nhận ra đúng mô hình `AutoKey R2` giữa hàng chục thiết bị Bluetooth trong phòng bảo vệ.
2. **Cửa 2 — Bắt tay vào cổng (Link Layer `CONNECT_IND`):** Hai thiết bị chốt vai trò cố định (Android = Central, ESP32-S3 = Peripheral). Lúc này kênh vẫn **chưa mã hóa**!
3. **Cửa 3 — Đóng dấu thẻ ra vào (SMP LE Secure Connections Bond):** Trước khi cho đọc bất kỳ thông tin dịch vụ nào, ESP32-S3 bắt buộc đường truyền phải được **mã hóa AES-CCM 16 byte**, **xác thực chống xen giữa (MITM)** và **đã lưu khóa dài hạn (Bonded)**.
4. **Cửa 4 — Hỏi số phòng ở quầy lễ tân (GATT Read):** Khi kênh đã mã hóa, Android mới được phép đọc Characteristic `9f7b0001-...` để nhận 3 byte: phiên bản lab (`1`) và số hiệu kênh **`SPSM = 0x81`**.
5. **Cửa 5 — Mở đường ống riêng có kiểm soát luồng (L2CAP CoC):** Android mở socket `createL2capChannel(0x81)`. Mọi khung dữ liệu Digital Key (`OP.*`, tối đa 180 byte) chỉ đi qua duy nhất đường ống này, gắn với một mã phiên **`lease`** tăng mới sau mỗi lần kết nối!
:::

---

## 5.2. Phân tích từng bước của giai đoạn Connect [BẮT BUỘC HIỂU]

### 5.2.1. Khám phá và thiết lập liên kết BLE (GAP & Link Layer) [BẮT BUỘC HIỂU]

- **Phía Access ECU (`R2/access/main/radio.c`):**
  - Ngay khi ngăn xếp NimBLE đồng bộ xong (`sync_host()`, dòng 143), ESP32-S3 tạo trước máy chủ L2CAP tại `WORKSHOP_PSM = 0x81` (`FRAME_MAX = 182`) rồi gọi `advertise()`.
  - Gói quảng bá chính (`adv_fields`) chứa cờ `DISC_GEN | BREDR_UNSUP` (chỉ hỗ trợ BLE, không hỗ trợ Bluetooth Classic) và **Service UUID 128-bit `9f7b0000-6b4e-4c8f-a4e8-9a1b2c3d4e5f`** (khác biệt có chủ đích so với R1 để không nhận nhầm firmware cũ). Gói `scan_rsp` mang tên hiển thị `"AutoKey R2"`.
  - Giới hạn phần cứng (`R2/access/sdkconfig.defaults`): tối đa **1 kết nối đồng thời** (`MAX_CONNECTIONS=1`) và tối đa **4 thiết bị đã bond** (`MAX_BONDS=4`, lưu bền trong NVS của NimBLE nhờ `CONFIG_BT_NIMBLE_NVS_PERSIST=y`).
- **Phía Android (`R2/mobile/ble.mjs`):**
  - Hàm `connect()` gọi `BleClient.initialize({ androidNeverForLocation: true })` (tận dụng quyền `BLUETOOTH_SCAN` với cờ `neverForLocation` trên Android 12+ để không phải xin quyền vị trí GPS).
  - Gọi `BleClient.requestDevice({ services: [service] })` lọc đúng thiết bị phát Service UUID của R2, rồi gọi `BleClient.connect(id, () => lost(id), { timeout: 25000 })`.

### 5.2.2. Bảo mật đường truyền BLE (SMP — LE Secure Connections & Bonding) [BẮT BUỘC HIỂU]

:::concept Bảo mật tầng liên kết BLE (SMP, LE Secure Connections Only & Bonding)
- **Là gì?** Là lớp mật mã do ngăn xếp Bluetooth tự chạy (nằm bên dưới lớp ứng dụng AutoKey Lite), giúp mã hóa toàn bộ gói tin vô tuyến giữa chip Bluetooth của điện thoại và chip Bluetooth của ESP32-S3 bằng **AES-128-CCM**.
- **Tại sao cần bảo mật tầng BLE dù tầng ứng dụng đã có ECDSA / SPAKE2+?**
  1. **Chống nghe lén siêu dữ liệu (Metadata & Privacy):** Không có mã hóa BLE, kẻ nghe lén thấy rõ mọi mã lệnh (`OP.BEGIN`, `OP.PROOF`, `ACT.UNLOCK`, `grant`, `OP.OEM_EVENT`), biết lúc nào bạn mở hay khóa đèn LED.
  2. **Chống phá rối/tiêm gói tầm thấp:** Bắt buộc kết nối phải được xác thực MITM (`authenticated`) và sử dụng **LE Secure Connections (ECDH P-256)** thay vì LE Legacy Pairing (vốn dễ bị giải mã thụ động!).
- **Hoạt động thế nào trong `R2/access/main/radio.c`?**
  - Trong `radio_start()` (dòng 150–152) và `sdkconfig.defaults` (dòng 13–17), R2 bật mức bảo mật BLE nghiêm ngặt nhất (**Security Mode 1 Level 4**):
    - `sm_sc = 1`, `sm_sc_only = 1` (chỉ chấp nhận LE Secure Connections, tắt hẳn `SM_LEGACY` và tắt debug keys);
    - `sm_mitm = 1` (bắt buộc chống kẻ xen giữa);
    - `sm_bonding = 1` (lưu khóa dài hạn **LTK** 16 byte và khóa định danh **IRK** vào NVS);
    - `sm_io_cap = BLE_HS_IO_DISPLAY_ONLY` (bo mạch có màn hình LCD hiển thị Passkey, không có bàn phím).
  - **Hai kịch bản khi nhận sự kiện `BLE_GAP_EVENT_CONNECT` (`radio.c` dòng 117–138):**
    - *Kịch bản A — Điện thoại mới (chưa Bond):* Android gọi `BleClient.createBond(id, { timeout: 60000 })` (`mobile/ble.mjs` dòng 18). NimBLE phát sự kiện `BLE_GAP_EVENT_PASSKEY_ACTION`. Lúc này `radio.c` **kiểm tra `radio_pairing_open()`** (cửa sổ 60 s do nhấn giữ nút `GPIO4` mở ra)! Nếu người dùng chưa nhấn nút trên bo, ESP32-S3 **lập tức ngắt kết nối** — chặn hoàn toàn việc kẻ lạ đứng từ xa yêu cầu bond! Nếu cửa sổ đang mở, ESP32-S3 sinh số ngẫu nhiên 6 chữ số không thiên lệch (`n < 4294000000u`), hiển thị `BLE: xxxxxx` lên LCD ST7735 qua `board_show_ble()`, chờ người dùng nhập vào hộp thoại Android. Khi xong (`BLE_GAP_EVENT_ENC_CHANGE`), xóa ngay số trên LCD (`board_clear_ble()`).
    - *Kịch bản B — Điện thoại đã Bond (ví dụ lần thứ hai bạn tới mở đèn LED):* Hàm `known_peer()` kiểm tra `ble_store_util_bonded_peers()` thấy địa chỉ định danh trùng khớp → ESP32-S3 **chủ động gọi `ble_gap_security_initiate()`** dựng lại phiên mã hóa AES-CCM từ khóa LTK đã lưu, **không cần nhấn nút và không cần nhập Passkey nữa!**
  - **Chặn hạ cấp/ghi đè Bond lén (`BLE_GAP_EVENT_REPEAT_PAIRING`):** Dòng 138 `radio.c` trả `BLE_GAP_REPEAT_PAIRING_IGNORE`, không cho một thiết bị tự ý ghi đè khóa bond cũ mà không xóa chủ đích.
- **Điều kiện cứng `secure(h)` (`radio.c` dòng 38–42):** Mọi thao tác đọc GATT, chấp nhận CoC và truyền nhận dữ liệu đều bắt buộc đồng thời cả 4 cờ:
  `encrypted == true && authenticated == true && bonded == true && key_size == 16`!
:::

:::ccc Khác biệt giữa BLE Pairing OOB trong CCC và Passkey 6 số trong R2
Trong bài giảng FORVIA HELLA *(PDF tr. 34, 54)*, chuẩn CCC Digital Key dùng **LE Secure Connections Out-of-Band (OOB)** — khóa ghép BLE được dẫn xuất ngầm và nạp qua hệ điều hành nên người dùng không phải gõ Passkey. Tuy nhiên, trên Android thực tế, phương thức `BluetoothDevice.createBondOutOfBand()` bị giới hạn bởi quyền hệ thống **`BLUETOOTH_PRIVILEGED`** mà ứng dụng APK thường không thể xin được *(docs/KIEM_CHUNG_R2.md)*. Vì vậy, AutoKey Lite R2 chọn phương án trung thực và đạt đúng **Security Level 4 (SC + MITM)**: dùng **Passkey 6 số hiển thị trên màn hình LCD** được bảo vệ bởi cửa sổ nút nhấn vật lý 60 giây.
:::

### 5.2.3. Đọc GATT và mở kênh L2CAP CoC (`CocTransport` ↔ `radio.c`) [BẮT BUỘC HIỂU]

Ngay sau khi `isBonded()` / `createBond()` hoàn tất, `mobile/ble.mjs` (dòng 19–21) thực hiện hai bước cuối của Connect:
1. **Đọc Characteristic `9f7b0001-...`:** Hàm `discover()` ở `radio.c` xác nhận `secure(h)` rồi trả 3 byte `{ 0x01, 0x81, 0x00 }`. `ble.mjs` kiểm tra đúng 3 byte và `record.getUint8(0) === 1` (khác → ném `COC_VERSION`), rồi đọc `psm = record.getUint16(1, true)` (= `0x81` = 129).
2. **Mở kênh L2CAP CoC (`CocTransport.open`):**
   - `CocTransport.java` (dòng 22–35) kiểm tra Android ≥ 10 (`Build.VERSION.SDK_INT >= 29`), `128 <= psm <= 255`, `peer.getBondState() == BOND_BONDED`, rồi gọi `peer.createL2capChannel(psm)` (API bảo mật có mã hóa) và `socket.connect()` trên luồng nền `io` với bộ hẹn giờ timeout **12 giây**.
   - Phía ESP32-S3, callback `coc()` nhận `BLE_L2CAP_EVENT_COC_ACCEPT`: kiểm tra chưa có kênh mở (`!channel`), `secure(conn_handle)`, và `peer_sdu_size >= 182`, rồi cấp `os_mbuf` bằng `arm()`.
   - Khi nhận `BLE_L2CAP_EVENT_COC_CONNECTED` thành công: ESP32-S3 lưu `channel`, **tăng `epoch` lên 1** và bật **`opened = true`**.
3. **Đóng khung gói dữ liệu (Framing) trên kênh CoC:**
   - Vì L2CAP CoC phía Java lộ ra dưới dạng `InputStream`/`OutputStream` (stream có thể trả một phần byte trong một lần đọc), cả hai đầu dùng chung quy ước đóng khung **2 byte độ dài big-endian + payload (2..180 byte)**:
     `[0x00] [len (2..180)] [payload (len byte, bắt đầu bằng 0xA2)]`
   - Tổng kích thước khung tối đa là `2 + 180 = 182 byte` (`FRAME_MAX = 182`).
   - Phía Android, `CocTransport.exchange()` ghi khung, xả `flush()`, rồi gọi `DataInputStream.readUnsignedShort()` đọc 2 byte độ dài và **`readFully(data)`** đảm bảo gom đủ toàn bộ byte trước khi trả về JS.

<figure class="diagram">
<svg viewBox="0 0 760 278" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="c5-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="c5-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
    <marker id="c5-r" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#dc2626"/></marker>
  </defs>

  <!-- Left panel: First connect vs Reconnect -->
  <rect x="8" y="8" width="440" height="262" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <rect x="8" y="8" width="440" height="25" rx="8" fill="#0f2942"/>
  <text x="228" y="24" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">KẾT NỐI LẦN ĐẦU (NEW BOND) VS. KẾT NỐI LẠI (KNOWN PEER)</text>

  <rect x="24" y="42" width="128" height="22" rx="4" fill="#dbeafe" stroke="#2563eb"/>
  <text x="88" y="56" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">Android (ble.mjs)</text>
  <rect x="304" y="42" width="130" height="22" rx="4" fill="#dcfce7" stroke="#15803d"/>
  <text x="369" y="56" text-anchor="middle" fill="#14532d" font-size="8.2" font-weight="700">ESP32-S3 (radio.c)</text>

  <line x1="88" y1="64" x2="88" y2="260" stroke="#94a3b8" stroke-dasharray="3,3"/>
  <line x1="369" y1="64" x2="369" y2="260" stroke="#94a3b8" stroke-dasharray="3,3"/>

  <!-- Connect -->
  <line x1="92" y1="78" x2="365" y2="78" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#c5-b)"/>
  <text x="228" y="74" text-anchor="middle" fill="#1e3a8a" font-size="7.6">BleClient.connect() → BLE_GAP_EVENT_CONNECT (epoch++)</text>

  <!-- Branch A: New Peer -->
  <rect x="18" y="86" width="420" height="58" rx="4" fill="#fef2f2" stroke="#fca5a5"/>
  <text x="26" y="99" fill="#991b1b" font-size="7.5" font-weight="700">TH A · Máy mới (chưa Bond): phải giữ nút GPIO4 mở cửa sổ 60 s trước!</text>
  <line x1="92" y1="112" x2="365" y2="112" stroke="#dc2626" stroke-width="1.3" marker-end="url(#c5-r)"/>
  <text x="228" y="108" text-anchor="middle" fill="#991b1b" font-size="7.4">createBond() → PASSKEY_ACTION: kiểm radio_pairing_open()</text>
  <line x1="365" y1="132" x2="92" y2="132" stroke="#dc2626" stroke-width="1.3" marker-end="url(#c5-r)"/>
  <text x="228" y="128" text-anchor="middle" fill="#991b1b" font-size="7.4">LCD hiện BLE: 6 số → nhập trên Android → lưu LTK vào NVS</text>

  <!-- Branch B: Known Peer -->
  <rect x="18" y="150" width="420" height="34" rx="4" fill="#ecfdf5" stroke="#6ee7b7"/>
  <text x="26" y="163" fill="#065f46" font-size="7.5" font-weight="700">TH B · Máy đã Bond (known_peer == true): tự động, không cần nút!</text>
  <line x1="365" y1="176" x2="92" y2="176" stroke="#0f766e" stroke-width="1.3" marker-end="url(#c5-g)"/>
  <text x="228" y="172" text-anchor="middle" fill="#065f46" font-size="7.4">ble_gap_security_initiate() → bật lại AES-CCM 16 B bằng LTK cũ</text>

  <!-- GATT + CoC -->
  <line x1="92" y1="202" x2="365" y2="202" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#c5-b)"/>
  <text x="228" y="198" text-anchor="middle" fill="#1e3a8a" font-size="7.6">GATT Read (9f7b0001) → kiểm secure(h) → trả {1, 0x81, 0x00}</text>

  <line x1="92" y1="224" x2="365" y2="224" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#c5-b)"/>
  <text x="228" y="220" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">CocTransport.open(PSM=0x81) → COC_CONNECTED (epoch++, opened=true)</text>

  <rect x="78" y="236" width="300" height="24" rx="4" fill="#dbeafe" stroke="#1d4ed8"/>
  <text x="228" y="251" text-anchor="middle" fill="#1e3a8a" font-size="7.8" font-weight="700">Kênh CoC sẵn sàng! Lease hiện tại = epoch mới nhất</text>

  <!-- Right panel: Lease / Epoch & Framing -->
  <rect x="460" y="8" width="292" height="262" rx="8" fill="#ffffff" stroke="#0d9488" stroke-width="1.2"/>
  <rect x="460" y="8" width="292" height="25" rx="8" fill="#0d7377"/>
  <text x="606" y="24" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">QUẢN LÝ PHIÊN (LEASE) &amp; ĐÓNG KHUNG</text>

  <!-- Framing visual -->
  <text x="472" y="50" fill="#0f2942" font-size="8.2" font-weight="700">1. Định dạng SDU trên L2CAP CoC (≤ 182 B):</text>
  <rect x="472" y="58" width="44" height="24" fill="#fef3c7" stroke="#d97706"/><text x="494" y="73" text-anchor="middle" font-size="7.5" font-weight="700" fill="#92400e">0x00</text>
  <rect x="516" y="58" width="54" height="24" fill="#fde68a" stroke="#d97706"/><text x="543" y="73" text-anchor="middle" font-size="7.5" font-weight="700" fill="#92400e">Len (1 B)</text>
  <rect x="570" y="58" width="44" height="24" fill="#dbeafe" stroke="#2563eb"/><text x="592" y="73" text-anchor="middle" font-size="7.5" font-weight="700" fill="#1e3a8a">0xA2</text>
  <rect x="614" y="58" width="38" height="24" fill="#bfdbfe" stroke="#2563eb"/><text x="633" y="73" text-anchor="middle" font-size="7.5" font-weight="700" fill="#1e3a8a">OP</text>
  <rect x="652" y="58" width="88" height="24" fill="#eff6ff" stroke="#2563eb"/><text x="696" y="73" text-anchor="middle" font-size="7.4" fill="#1e3a8a">Body (≤ 178 B)</text>

  <!-- Lease mechanism -->
  <text x="472" y="102" fill="#0f2942" font-size="8.2" font-weight="700">2. Cơ chế chống gói tin "ma" (Lease / Epoch):</text>
  <rect x="472" y="110" width="268" height="82" rx="5" fill="#f8fafc" stroke="#94a3b8"/>
  <text x="480" y="125" fill="#334155" font-size="7.6">• NimBLE tăng biến nguyên tử <tspan font-weight="700">epoch</tspan> mỗi lần:</text>
  <text x="488" y="138" fill="#475569" font-size="7.4">CONNECT, COC_CONNECTED, COC_DISCONNECTED, reset.</text>
  <text x="480" y="153" fill="#334155" font-size="7.6">• Mỗi gói đẩy vào hàng đợi <tspan font-weight="700">inbox</tspan> mang tem <tspan font-weight="700">lease</tspan>.</text>
  <text x="480" y="168" fill="#334155" font-size="7.6">• Trước khi xử lý, <tspan font-weight="700">access.mjs</tspan> gọi <tspan font-weight="700">active(lease)</tspan>:</text>
  <text x="488" y="182" fill="#b91c1c" font-size="7.4" font-weight="700">lease ≠ epoch hiện tại → loại bỏ (STALE_LINK)!</text>

  <!-- Timeouts -->
  <text x="472" y="210" fill="#0f2942" font-size="8.2" font-weight="700">3. Các mốc Timeout bảo vệ phiên:</text>
  <text x="476" y="225" fill="#334155" font-size="7.6">• <tspan font-weight="700">30 s:</tspan> phiên nhàn rỗi tối đa trong <tspan font-weight="700">access.links</tspan></text>
  <text x="476" y="239" fill="#334155" font-size="7.6">• <tspan font-weight="700">15 s:</tspan> hạn trả lời thử thách sau <tspan font-weight="700">OP.BEGIN</tspan></text>
  <text x="476" y="253" fill="#334155" font-size="7.6">• <tspan font-weight="700">12 s:</tspan> timeout socket Java (<tspan font-weight="700">CocTransport</tspan>)</text>
  <text x="476" y="266" fill="#334155" font-size="7.6">• <tspan font-weight="700">25 s / 60 s:</tspan> connect / createBond trên Android</text>
</svg>
<figcaption>Hình 5.1: Hai kịch bản bảo mật BLE (trái), định dạng SDU L2CAP CoC và cơ chế quản lý phiên bằng <code>lease/epoch</code> trong R2 (phải).</figcaption>
</figure>

---

## 5.3. Quản lý phiên, `lease` và tính nguyên tử khi rớt sóng [NÊN HIỂU]

:::concept Quản lý phiên bằng `lease` / `epoch` giữa hai luồng trên ESP32-S3
- **Là gì?** Trên ESP32-S3, ngăn xếp **NimBLE chạy ở luồng riêng (`host_task`)** còn lõi xử lý **QuickJS-NG chạy ở luồng `worker` (`board.c`)**, giao tiếp qua hàng đợi FreeRTOS `inbox` (4 phần tử). **`lease`** là một số nguyên 32-bit đại diện cho *đúng một lần kết nối vật lý đang sống* (từ `epoch` tăng dần của `radio.c` cho BLE; hoặc bộ đếm `lease | 0x80000000u` của `reader.c` cho NFC — bit cao nhất phân tách tuyệt đối không gian số BLE và NFC!).
- **Tại sao cơ chế này cực kỳ quan trọng?** Hãy tưởng tượng tình huống:
  1. Gói `OP.PROOF` của phiên BLE số `5` vừa rơi vào hàng đợi `inbox`.
  2. Đúng 1 mili-giây sau (khi `worker` chưa kịp xử lý xong), sóng BLE bị ngắt đột ngột và phiên số `6` kết nối vào!
  3. Nếu không có tem `lease`, luồng `worker` có thể xử lý gói của phiên cũ trên trạng thái phiên mới, hoặc gửi phản hồi của phiên `5` sang nhầm kênh phiên `6`!
- **Hoạt động thế nào?**
  - `radio.c` dùng biến nguyên tử `atomic_uint epoch`, `atomic_uint conn`, `atomic_bool opened`. Hàm `radio_current(lease)` kiểm tra cùng lúc: còn kết nối, `lease === epoch`, CoC đang mở và `secure(conn)` vẫn hợp lệ.
  - Ở `board.c` (dòng 161–171), `worker` kiểm tra `radio_current(f.lease)` **trước khi gọi `board_exchange`** VÀ **một lần nữa trước khi gọi `radio_send`**. Đồng thời chính lõi `Access.exchange()` (`access.mjs` dòng 113, 181, 261) gọi `this.current(link, channel)` trước khi chấp nhận gói, trước khi thực thi `PROOF`, và trước khi ghi NVS `BIND`.
  - Khi một phiên bị ngắt (`Access.disconnect(link)`): xóa toàn bộ trạng thái tạm (`links.delete`, `cancelPair()`), nhưng **nếu lệnh CAN đã lỡ gửi ra bus**, `this.bus.abandoned = true` giữ trạng thái bận cho đến khi Body trả lời hoặc hết hạn `300 ms` để tránh gửi chồng hai lệnh CAN cùng lúc!
- **Nếu thiếu cơ chế `lease` / `STALE_LINK`?** Gói tin trễ của phiên đã đóng vẫn có thể đi xuống bus CAN bật đèn LED khi điện thoại đã ngắt kết nối, hoặc làm rò rỉ biên nhận giữa hai phiên liên tiếp.
:::

---

:::summary Kiến thức trọng tâm Chương 5
- **Thứ tự dựng kết nối BLE trên R2:** GAP Quảng bá (`9f7b0000-...`) → `CONNECT_IND` → SMP Bond LE SC Level 4 (Passkey 6 số trên LCD lần đầu; `known_peer` tự mã hóa lại lần sau) → GATT Read (`9f7b0001-...` lấy `{version=1, PSM=0x81}`) → mở socket **L2CAP CoC** (`CocTransport.open` ↔ `ble_l2cap_create_server`).
- **Ràng buộc an toàn BLE:** Bắt buộc `encrypted && authenticated && bonded && key_size == 16`; cửa sổ nút nhấn vật lý bảo vệ bước hiển thị Passkey; từ chối ghi đè bond tự động (`REPEAT_PAIRING_IGNORE`).
- **Đóng khung & Phiên:** 2 byte độ dài big-endian + payload 2..180 byte (`FRAME_MAX=182`). Mỗi kết nối có `lease/epoch` duy nhất để loại bỏ mọi gói cũ (`STALE_LINK`) và giới hạn thời gian `30 s` phiên / `15 s` thử thách.
:::

---

## 5.4. Câu hỏi tự kiểm tra Chương 5

:::qa Bộ 6 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Nếu một người lạ đứng gần mô hình AutoKey Lite R2 mở điện thoại ra quét thấy thiết bị `"AutoKey R2"` và bấm kết nối rồi yêu cầu ghép đôi (Bond), điều gì sẽ xảy ra trên ESP32-S3?
> **Đáp án:** Trong `radio.c` (dòng 128), khi nhận `BLE_GAP_EVENT_PASSKEY_ACTION`, ESP32-S3 kiểm tra `radio_pairing_open()`. Vì không có ai nhấn giữ nút vật lý `GPIO4` trên bo mạch để mở cửa sổ 60 giây, ESP32-S3 lập tức gọi `radio_close()` cắt kết nối, không hiển thị passkey và không cho phép bond.

**Câu 2 [Bắt buộc hiểu]:** Ở lần kết nối thứ hai của điện thoại Owner đã bond trước đó, chủ xe có cần nhấn giữ nút `GPIO4` trên bo Access ECU nữa không? Vì sao?
> **Đáp án:** Không cần. Khi điện thoại kết nối lại, `on_gap()` trong `radio.c` (dòng 122) gọi `known_peer()` kiểm tra bảng bond lưu bền trong NVS. Thấy thiết bị quen, ESP32-S3 tự gọi `ble_gap_security_initiate()` tái lập mã hóa AES-CCM 16 byte bằng khóa LTK đã lưu từ lần bond đầu.

**Câu 3 [Bắt buộc hiểu]:** Tại sao trong AutoKey Lite R2, `mobile/ble.mjs` phải gọi `createBond()` **trước** khi gọi `BleClient.read(id, service, info)` và `socket.open()`, hơi khác thứ tự vẽ ở slide HELLA tr. 34?
> **Đáp án:** Thứ nhất, trên `radio.c`, cả Characteristic `info` (`BLE_GATT_CHR_F_READ_ENC | READ_AUTHEN`) lẫn `BLE_L2CAP_EVENT_COC_ACCEPT` đều yêu cầu kênh đã `secure(h)` (đã bond + mã hóa + xác thực). Thứ hai, phía Android, `CocTransport.java` dùng `createL2capChannel(psm)` (kênh L2CAP bảo mật đòi `BOND_BONDED`), và do APK thường không có quyền `BLUETOOTH_PRIVILEGED` để làm OOB pairing sau khi mở CoC như CCC, nên R2 hoàn tất Bond trước khi đọc GATT và mở CoC.

**Câu 4 [Nên hiểu]:** Vì sao `CocTransport.java` phải tự gắn thêm 2 byte độ dài ở đầu khung và dùng `DataInputStream.readUnsignedShort()` kết hợp `readFully()` thay vì đọc 1 lần `InputStream.read()`?
> **Đáp án:** Giao diện `BluetoothSocket` trên Android cung cấp dữ liệu dạng **luồng byte (stream)** — một lệnh `read()` đơn lẻ có thể chỉ trả về một phần của gói 180 byte nếu gói bị tách qua nhiều sự kiện vô tuyến. Đóng khung `[0x00, len]` + `readFully(data)` đảm bảo lớp lõi `phone.mjs` luôn nhận trọn vẹn đúng một thông điệp nguyên vẹn.

**Câu 5 [Nên hiểu]:** Giải thích vai trò của biến nguyên tử `epoch` (`lease`) trong `radio.c` và `board.c`. Điều gì xảy ra nếu một gói tin đến từ `lease` cũ?
> **Đáp án:** `epoch` tăng mỗi khi có kết nối mới hoặc kênh CoC mở/đóng, tạo định danh phiên duy nhất `lease`. Cả `board.c` (`radio_current`) và `access.mjs` (`this.current`) đều kiểm tra `lease` khớp `epoch` hiện hành; bất kỳ gói nào của phiên đã đóng bị kẹt trong hàng đợi đều bị loại bỏ với lỗi `STALE_LINK`, ngăn thực thi nhầm lệnh hoặc rò rỉ phản hồi giữa các phiên.

**Câu 6 [Kiến thức mở rộng]:** Đọc `R2/access/sdkconfig.defaults`, cho biết R2 đã tắt những tính năng BLE nào để thu hẹp bề mặt tấn công (*attack surface*)?
> **Đáp án:** R2 tắt vai trò Central, Observer và GATT Client (`ROLE_CENTRAL=n`, `ROLE_OBSERVER=n`, `GATT_CLIENT=n`), tắt hoàn toàn LE Legacy Pairing và Debug Keys (`SM_LEGACY=n`, `SM_SC_DEBUG_KEYS=n`), bắt buộc `SM_SC_ONLY=1` và `SM_LVL=4`, giới hạn `MAX_CONNECTIONS=1`, `L2CAP_COC_MAX_NUM=1`, và trong `CMakeLists.txt` tắt cả `QUEUED_WRITE=0` và `WRITE_NO_RSP=0`.
:::
