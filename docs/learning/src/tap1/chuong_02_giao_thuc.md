# Chương 2: Giao thức truyền thông — BLE, NFC, UART và CAN Bus

:::objectives Chương 2
Sau khi hoàn thành chương này, bạn sẽ hiểu tường tận con đường vật lý và logic mà một yêu cầu *"Mở đèn LED"* đi qua:
1. Giải thích được vì sao Digital Key dùng **Bluetooth Low Energy (BLE)** thay vì Bluetooth Classic, và nắm rõ vai trò của từng lớp trong **BLE Stack** (`PHY`, `Link Layer`, `HCI`, `L2CAP CoC`, `SPSM`, `ATT/GATT`, `SMP`, `GAP`) *(Bắt buộc hiểu)*.
2. Hiểu nguyên lý trường gần **NFC 13,56 MHz**, vai trò **Poller / Listener**, kiến trúc **HCE (Host Card Emulation)** trên Android, tầng vận chuyển **ISO-DEP** và cấu trúc gói lệnh/đáp **APDU** *(Bắt buộc hiểu)*.
3. Đọc hiểu được cách bo ESP32-S3 nói chuyện với đầu đọc **PN532 qua UART HSU** (khung dữ liệu, mã lệnh, kiểm tra hiện diện thẻ) *(Nên hiểu)*.
4. Nắm vững nguyên lý hoạt động của **CAN Bus** trên ô tô (dây vi sai, điện trở 120 Ω, ID 11-bit, heartbeat) và giải mã được từng byte của 4 khung CAN (`0x100`, `0x101`, `0x180`, `0x181`) điều khiển **LED `PC13`** trong AutoKey Lite R2 *(Bắt buộc hiểu)*.
:::

---

## 2.1. Tổng quan: Vì sao cần nhiều giao thức trong cùng một hệ thống? [BẮT BUỘC HIỂU]

Hãy tưởng tượng một ngôi nhà lớn có nhiều cánh cửa và phòng ban. Bạn không thể dùng cùng một cách để gọi người từ ngoài cổng (cách 20 m), quẹt thẻ vào cửa phòng bảo mật (cách 2 cm), và truyền lệnh điện tử qua tủ điều khiển công nghiệp nhiều nhiễu điện từ.

Trong hệ thống Smart Car Access của FORVIA HELLA *(HELLA PDF, tr. 26–27, 99)*, nguyên tắc chủ đạo là **"mỗi công nghệ vô tuyến đảm nhiệm đúng một việc sở trường"**:

| Công nghệ / Bus | Băng tần / Tốc độ | Phạm vi | Nhiệm vụ chính trong CCC | Vai trò trong AutoKey Lite R2 |
|---|---|---|---|---|
| **NFC** | `13,56 MHz` (`106–424 kbit/s`) | **≤ 4 cm** (chạm trực tiếp) | Ghép đôi, mở cửa & khởi động dự phòng (chạy được cả khi pin yếu nhờ SE) | Ghép Owner 2 lần chạm & chạm mở LED qua HCE (`OwnerCard.java` ↔ `pn532.c`/`reader.c`). Không hỗ trợ khi hết pin. |
| **BLE** | `2,4 GHz` (40 kênh × 2 MHz; 1M/2M/Coded) | **10–30 m** | Phát hiện từ xa, truyền lệnh RKE, cấu hình UWB, đo BTCS (Core 6.0+) | Khám phá qua GATT, bond bảo mật passkey, mở **L2CAP CoC** (`PSM 0x81`) để ghép, RKE mở/khóa/giờ/thu hồi. |
| **UWB** | Kênh 9 `7987,2 MHz` (băng thông `499,2 MHz`) | Vài chục m, đo **±10 cm** | Đo thời gian bay ToF chống Relay Attack cho PEPS | *Không triển khai trong R2 vì giới hạn chi phí & phần cứng (xem Phụ lục Tập 3).* |
| **UART HSU** | `115.200 bit/s` (8N1, dây TTL 3,3 V) | Vài chục cm trên mạch | (Bus nội bộ nối MCU với đầu đọc NFC) | Nối ESP32-S3 (`GPIO15/16`) tới đầu đọc **PN532** (`R2/access/main/pn532.c`). |
| **CAN Bus** | `500 kbit/s` (vi sai `CANH/CANL`) | Toàn thân xe (chống nhiễu) | Mạng giao tiếp tiêu chuẩn giữa các ECU trên ô tô | Nối **Access ECU** (ESP32-S3 `GPIO17/18`) tới **Body ECU** (Blue Pill `PB8/PB9`) điều khiển **LED `PC13`**. |

:::led Toàn cảnh đường đi của một lệnh trên mô hình LED
Trên mô hình của nhóm, dữ liệu đi qua **hai chặng truyền thông nối tiếp nhau**:
- **Chặng 1 (Không dây — Điện thoại ↔ Access ECU):** Đi bằng **BLE** (khi bấm nút Mở/Khóa) HOẶC bằng **NFC** (khi chạm điện thoại lên đầu đọc PN532, rồi PN532 chuyển tiếp vào ESP32-S3 qua dây **UART HSU**).
- **Chặng 2 (Có dây — Access ECU ↔ Body ECU):** Sau khi Access ECU xác thực xong chữ ký và quyền, nó đóng gói thành khung **CAN Bus** 8 byte gửi sang Blue Pill để bật/tắt **LED `PC13`** và nhận lại khung phản hồi CAN.
:::

---

## 2.2. Bluetooth Low Energy (BLE) và BLE Stack [BẮT BUỘC HIỂU]

### 2.2.1. Vì sao chìa khóa xe dùng BLE chứ không dùng Bluetooth Classic? [BẮT BUỘC HIỂU]

Cùng mang tên "Bluetooth" và cùng hoạt động trên băng tần `2,4 GHz` (dùng chung với Wi-Fi và Zigbee), nhưng **Bluetooth Classic (BR/EDR)** và **Bluetooth Low Energy (BLE)** là **hai công nghệ vô tuyến hoàn toàn khác nhau** *(HELLA PDF, tr. 30–31, 99–100)*:

- **Bluetooth Classic** ra đời năm 1999 để thay cáp âm thanh, nhảy tần trên **79 kênh hẹp 1 MHz**, truyền dữ liệu liên tục với thông lượng `1–3 Mbit/s` (nghe nhạc, đàm thoại rảnh tay), nhưng kết nối chậm và tốn pin.
- **Bluetooth Low Energy (BLE)** xuất hiện từ Bluetooth Core 4.0 (2010), chia băng tần 2,4 GHz thành **40 kênh rộng 2 MHz**, trong đó **3 kênh cố định dành riêng cho quảng bá (Advertising)** là kênh **37** (`2402 MHz`), **38** (`2426 MHz`) và **39** (`2480 MHz`) — được đặt khéo léo vào các khe ít chồng lấn nhất với 3 kênh Wi-Fi phổ biến (1, 6, 11). BLE được thiết kế để **ngủ phần lớn thời gian rồi thức dậy kết nối trong vài mili-giây**, cực kỳ phù hợp với chìa khóa số vốn chỉ gửi gói dữ liệu nhỏ nhưng phải lắng nghe suốt cả ngày bằng pin điện thoại.

Các cột mốc tiến hóa của Bluetooth Core liên quan trực tiếp đến Digital Key *(HELLA PDF, tr. 30, 99)*:
- **Core 4.0 (2010):** Ra đời BLE.
- **Core 4.2 (2014):** Bổ sung **LE Secure Connections (LE SC)** — trao đổi khóa đường cong P-256 và mã hóa đường truyền AES-CCM (bắt buộc cho cả CCC và R2).
- **Core 5.0 (2016):** Thêm `LE 2M PHY` (nhanh gấp đôi) và `LE Coded PHY` (tầm xa hơn, tốc độ 500 hoặc 125 kbit/s).
- **Core 6.0 (2024) → 6.3 (2026):** Bổ sung **Channel Sounding (CS)** đo khoảng cách bằng pha và RTT (nền tảng của khóa học HELLA).

### 2.2.2. Kiến trúc BLE Stack: Host, HCI và Controller [BẮT BUỘC HIỂU]

Để dễ hình dung, hãy ví kiến trúc BLE như một **bưu điện hai tầng** *(HELLA PDF, tr. 32, 100)*:
- **Controller (Tầng dưới — phần cứng radio):** Chịu trách nhiệm phát/thu sóng vật lý `2,4 GHz` (**PHY**), định khung gói tin, quản lý quảng bá, duy trì nhịp thời gian kết nối và mã hóa AES-CCM ở tầng thấp (**Link Layer**), cùng khối **Channel Sounding** (nếu chip hỗ trợ Core 6.0+).
- **HCI (Host Controller Interface):** Đường biên giao tiếp chuẩn hóa (lệnh, sự kiện, gói dữ liệu) nối giữa Host và Controller.
- **Host (Tầng trên — phần mềm giao thức):** Chứa 4 khối giao thức quan trọng nhất mà mọi kỹ sư Digital Key phải nắm: **GAP**, **SMP**, **ATT/GATT** và **L2CAP**. Trên cùng, nằm ngoài Bluetooth Core, là lớp **Ứng dụng (Application / Digital Key)**.

<figure class="diagram">
<svg viewBox="0 0 760 285" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="b-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/>
    </marker>
    <marker id="n-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/>
    </marker>
  </defs>

  <!-- Left: BLE Stack -->
  <rect x="8" y="8" width="328" height="269" rx="8" fill="#f8fafc" stroke="#94a3b8"/>
  <text x="172" y="26" text-anchor="middle" fill="#0f2942" font-size="9.5" font-weight="700">KIẾN TRÚC BLE STACK (HELLA TR. 32)</text>

  <!-- App -->
  <rect x="22" y="36" width="300" height="32" rx="5" fill="#0f2942"/>
  <text x="172" y="51" text-anchor="middle" fill="#ffffff" font-size="9" font-weight="700">Application · AutoKey Lite R2 / Digital Key</text>
  <text x="172" y="63" text-anchor="middle" fill="#7dd3fc" font-size="7.6">core/phone.mjs ↔ core/access.mjs (khung 0xA2, tối đa 180 B)</text>

  <!-- Host Frame -->
  <rect x="22" y="75" width="300" height="108" rx="6" fill="#eff6ff" stroke="#3b82f6" stroke-width="1.2"/>
  <text x="30" y="90" fill="#1e40af" font-size="8.2" font-weight="700">HOST (NimBLE trên ESP32-S3 · Android Bluetooth Stack)</text>

  <rect x="30" y="96" width="66" height="44" rx="4" fill="#ffffff" stroke="#2563eb"/>
  <text x="63" y="114" text-anchor="middle" fill="#1e3a8a" font-size="8.8" font-weight="700">GAP</text>
  <text x="63" y="126" text-anchor="middle" fill="#475569" font-size="7">Quảng bá,</text>
  <text x="63" y="135" text-anchor="middle" fill="#475569" font-size="7">vai trò</text>

  <rect x="102" y="96" width="102" height="44" rx="4" fill="#ffffff" stroke="#2563eb"/>
  <text x="153" y="114" text-anchor="middle" fill="#1e3a8a" font-size="8.8" font-weight="700">ATT / GATT</text>
  <text x="153" y="126" text-anchor="middle" fill="#475569" font-size="7">Công bố Service,</text>
  <text x="153" y="135" text-anchor="middle" fill="#475569" font-size="7">đọc Version + SPSM</text>

  <rect x="210" y="96" width="104" height="44" rx="4" fill="#ffffff" stroke="#dc2626"/>
  <text x="262" y="114" text-anchor="middle" fill="#991b1b" font-size="8.8" font-weight="700">SMP</text>
  <text x="262" y="126" text-anchor="middle" fill="#7f1d1d" font-size="7">LE Secure Conn.</text>
  <text x="262" y="135" text-anchor="middle" fill="#7f1d1d" font-size="7">Bonding · LTK</text>

  <rect x="30" y="146" width="284" height="30" rx="4" fill="#dbeafe" stroke="#1d4ed8" stroke-width="1.3"/>
  <text x="172" y="160" text-anchor="middle" fill="#1e3a8a" font-size="9" font-weight="700">L2CAP · LE Credit-Based CoC (SPSM = 0x81)</text>
  <text x="172" y="171" text-anchor="middle" fill="#1d4ed8" font-size="7.3">Ghép/tách SDU, kiểm soát luồng theo credit — kênh dữ liệu chính của R2</text>

  <!-- HCI -->
  <rect x="22" y="189" width="300" height="19" rx="4" fill="#fef3c7" stroke="#d97706"/>
  <text x="172" y="202" text-anchor="middle" fill="#92400e" font-size="8.2" font-weight="700">HCI (Host Controller Interface — Lệnh · Sự kiện · Dữ liệu)</text>

  <!-- Controller Frame -->
  <rect x="22" y="214" width="300" height="56" rx="6" fill="#ecfdf5" stroke="#16a34a" stroke-width="1.2"/>
  <text x="30" y="228" fill="#166534" font-size="8.2" font-weight="700">CONTROLLER (Phần cứng Radio BLE)</text>
  <rect x="30" y="233" width="180" height="30" rx="4" fill="#ffffff" stroke="#16a34a"/>
  <text x="120" y="246" text-anchor="middle" fill="#14532d" font-size="8.2" font-weight="700">Link Layer + PHY (2,4 GHz)</text>
  <text x="120" y="258" text-anchor="middle" fill="#475569" font-size="7">40 kênh · CONNECT_IND · Mã hóa AES-CCM</text>
  <rect x="216" y="233" width="98" height="30" rx="4" fill="#dcfce7" stroke="#15803d" stroke-dasharray="3,2"/>
  <text x="265" y="246" text-anchor="middle" fill="#14532d" font-size="7.8" font-weight="700">Channel Sounding</text>
  <text x="265" y="258" text-anchor="middle" fill="#166534" font-size="6.8">(Core 6.0+ · R2 chưa có)</text>

  <!-- Right: 5-step Stack Build-up -->
  <rect x="350" y="8" width="402" height="269" rx="8" fill="#ffffff" stroke="#0284c7" stroke-width="1.2"/>
  <rect x="350" y="8" width="402" height="26" rx="8" fill="#0369a1"/>
  <text x="551" y="25" text-anchor="middle" fill="#ffffff" font-size="9.5" font-weight="700">TRÌNH TỰ DỰNG KẾT NỐI BLE TRONG AUTOKEY LITE R2</text>

  <!-- Participants -->
  <rect x="366" y="42" width="136" height="24" rx="4" fill="#e0f2fe" stroke="#0284c7"/>
  <text x="434" y="58" text-anchor="middle" fill="#0c4a6e" font-size="8.5" font-weight="700">Android (Central / Client)</text>
  <rect x="598" y="42" width="140" height="24" rx="4" fill="#dcfce7" stroke="#15803d"/>
  <text x="668" y="58" text-anchor="middle" fill="#14532d" font-size="8.5" font-weight="700">ESP32-S3 (Peripheral)</text>

  <line x1="434" y1="66" x2="434" y2="266" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="668" y1="66" x2="668" y2="266" stroke="#94a3b8" stroke-dasharray="4,3"/>

  <!-- Step 1 -->
  <line x1="664" y1="88" x2="438" y2="88" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#b-arr)"/>
  <text x="551" y="83" text-anchor="middle" fill="#1e3a8a" font-size="8" font-weight="700">① GAP Quảng bá UUID 9f7b0000-... ("AutoKey R2")</text>

  <!-- Step 2 -->
  <line x1="438" y1="118" x2="664" y2="118" stroke="#0f2942" stroke-width="1.4" marker-end="url(#n-arr)"/>
  <text x="551" y="113" text-anchor="middle" fill="#0f2942" font-size="8" font-weight="700">② Link Layer CONNECT_IND (BleClient.connect)</text>

  <!-- Step 3 -->
  <line x1="438" y1="150" x2="664" y2="150" stroke="#dc2626" stroke-width="1.5" marker-end="url(#n-arr)"/>
  <line x1="664" y1="158" x2="438" y2="158" stroke="#dc2626" stroke-width="1.5" marker-end="url(#n-arr)"/>
  <text x="551" y="144" text-anchor="middle" fill="#991b1b" font-size="8" font-weight="700">③ SMP Bond (LE SC, Passkey 6 số LCD) → AES-CCM 16 B</text>

  <!-- Step 4 -->
  <line x1="438" y1="190" x2="664" y2="190" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#b-arr)"/>
  <line x1="664" y1="202" x2="438" y2="202" stroke="#15803d" stroke-width="1.4" marker-end="url(#n-arr)"/>
  <text x="551" y="185" text-anchor="middle" fill="#1e3a8a" font-size="8" font-weight="700">④ GATT Read UUID 9f7b0001-... (đòi kênh đã mã hóa)</text>
  <text x="551" y="214" text-anchor="middle" fill="#166534" font-size="7.8">Trả 3 byte: [version=1, PSM_lo=0x81, PSM_hi=0x00]</text>

  <!-- Step 5 -->
  <rect x="424" y="226" width="254" height="34" rx="5" fill="#dbeafe" stroke="#1d4ed8" stroke-width="1.3"/>
  <text x="551" y="241" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">⑤ L2CAP CoC Socket (PSM 0x81 · CocTransport.open)</text>
  <text x="551" y="253" text-anchor="middle" fill="#1d4ed8" font-size="7.6">Truyền gói [len_hi=0, len_lo, payload 2..180 B]</text>
</svg>
<figcaption>Hình 2.1: Kiến trúc ngăn xếp BLE (trái) và trình tự 5 bước thiết lập kênh BLE L2CAP CoC trong AutoKey Lite R2 (phải). Lưu ý: CCC (HELLA tr. 34) mở CoC rồi mới OOB SMP; R2 thực hiện Bond trước khi đọc GATT và mở CoC để tương thích quyền ứng dụng Android thường.</figcaption>
</figure>

### 2.2.3. Phân tích chuyên sâu 4 khối giao thức BLE trong Host [BẮT BUỘC HIỂU]

:::concept 1. GAP (Generic Access Profile) và vai trò Central / Peripheral
- **Là gì?** Lớp quy định cách thiết bị BLE "ra mắt" với thế giới xung quanh: ai phát tin quảng bá, ai quét tìm và ai khởi tạo kết nối.
- **Tại sao cần thiết?** Không có GAP, điện thoại và xe sẽ không biết cách tìm thấy nhau giữa hàng chục thiết bị Bluetooth trong bãi đỗ xe.
- **Hoạt động thế nào?** Thiết bị **Peripheral (Xe)** phát gói quảng bá (`ADV_IND`) định kỳ trên 3 kênh 37, 38, 39 (ví dụ mỗi `42,5 ms` trong PEPS của CCC, *HELLA tr. 64*). Thiết bị **Central (Điện thoại)** mở các cửa sổ quét (*scan window*) ngắn; khi một gói quảng bá rơi trúng cửa sổ quét, điện thoại gửi `CONNECT_IND` và từ đó hai vai trò cố định suốt phiên *(HELLA PDF, tr. 33–34)*.
- **Nằm ở đâu & Dùng khi nào?** Ở tầng Host của cả điện thoại và Access ECU; dùng ngay khi bắt đầu tìm kiếm và kết nối.
- **Áp dụng trong AutoKey Lite R2:** Trong `R2/access/main/radio.c`, hàm `advertise()` phát quảng bá chế độ `BLE_GAP_CONN_MODE_UND` chứa Service UUID 128-bit `9f7b0000-6b4e-4c8f-a4e8-9a1b2c3d4e5f` và tên `"AutoKey R2"` trong gói scan response; `R2/access/sdkconfig.defaults` tắt hẳn vai trò Central/Observer trên ESP32-S3 (`CONFIG_BT_NIMBLE_ROLE_CENTRAL=n`, `MAX_CONNECTIONS=1`). Phía Android, `R2/mobile/ble.mjs` gọi `BleClient.requestDevice({services:[service]})` và `BleClient.connect(...)`.
- **Nếu thiếu GAP?** Hai thiết bị không thể phát hiện và thiết lập kết nối vô tuyến với nhau.
:::

:::concept 2. GATT (Generic Attribute Profile) — "Quầy lễ tân" tìm thông số dịch vụ
- **Là gì?** Là mô hình dữ liệu dạng bảng gồm các **Service** (dịch vụ) và bên trong là các **Characteristic** (thuộc tính có thể đọc/ghi/thông báo), mỗi mục định danh bằng một mã **UUID** duy nhất *(HELLA PDF, tr. 32, 34)*.
- **Tại sao cần thiết?** Hãy hình dung GATT giống như **quầy lễ tân ở sảnh tòa nhà**: bạn đến hỏi *"Phòng Digital Key ở phiên bản nào và số phòng bao nhiêu?"*, chứ không tổ chức cả cuộc họp mật ngay tại quầy lễ tân!
- **Hoạt động thế nào?** Peripheral (xe) đóng vai **GATT Server** công bố Digital Key Service; Central (điện thoại) đóng vai **GATT Client** gửi lệnh đọc qua giao thức ATT để lấy **phiên bản giao thức** và mã **SPSM** của kênh L2CAP.
- **Nằm ở đâu & Dùng khi nào?** Nằm trên L2CAP ở tầng Host; chỉ dùng ngay sau khi kết nối BLE (và đã bond trong R2) để khám phá thông số kết nối kênh dữ liệu chính.
- **Áp dụng trong AutoKey Lite R2:** `radio.c` định nghĩa duy nhất 1 Service (`9f7b0000-...`) với 1 Characteristic đọc-chỉ (`9f7b0001-...`, gắn cờ `BLE_GATT_CHR_F_READ | READ_ENC | READ_AUTHEN`). Khi Android gọi `BleClient.read(id, service, info)` trong `mobile/ble.mjs`, hàm `discover()` ở `radio.c` kiểm tra `secure(h)` rồi trả đúng 3 byte `{1, 0x81, 0x00}` (phiên bản lab `1`, `WORKSHOP_PSM = 0x81` định dạng little-endian 16-bit).
- **Nếu thiếu GATT?** Điện thoại không thể nhận diện đúng thiết bị AutoKey Lite R2 trong danh sách quét BLE và không biết phiên bản/số hiệu SPSM để mở kênh L2CAP.
:::

:::concept 3. L2CAP CoC (LE Credit-Based Connection-Oriented Channel) và SPSM
- **Là gì?**
  - **L2CAP (Logical Link Control and Adaptation Protocol):** Lớp ghép kênh (multiplexing) và phân mảnh/tái hợp gói dữ liệu (segmentation & reassembly) nằm ngay trên HCI.
  - **SPSM (Simplified Protocol/Service Multiplexer):** Số nguyên xác định dịch vụ L2CAP trên thiết bị (giống khái niệm số cổng *TCP port* trong mạng Internet).
  - **CoC (Connection-Oriented Channel — Credit-Based):** Một ống truyền dữ liệu hai chiều dạng luồng gói (**SDU**) có cơ chế **tín dụng (credit)**: bên nhận cấp trước số mảnh tối đa nó đủ bộ nhớ tiếp nhận, ngăn tràn bộ đệm ở vi điều khiển nhúng có RAM nhỏ *(docs/KIEM_CHUNG_R2.md)*.
- **Tại sao Digital Key dùng L2CAP CoC thay vì GATT Write/Indicate?** GATT vốn được thiết kế cho dữ liệu cảm biến nhỏ (như nhịp tim, nhiệt độ) và bị giới hạn bởi kích thước MTU mỗi gói, đòi hỏi cắt ghép thủ công phức tạp ở tầng ứng dụng. Trong khi đó, thông điệp Digital Key (chứng chỉ, khóa P-256 65 byte, grant 172 byte, APDU đóng gói) cần một **kênh gói có kiểm soát luồng chuẩn hóa** — đó chính là lý do CCC quy định mọi thông điệp chìa khóa chạy trên một kênh L2CAP CoC *(HELLA PDF, tr. 30, 32, 34)*.
- **Hoạt động thế nào?** Sau khi đọc `SPSM` từ GATT, điện thoại gửi yêu cầu mở kênh CoC tới đúng SPSM đó; xe chấp nhận và gán một Channel ID; hai bên trao đổi SDU có đóng khung độ dài qua luồng socket.
- **Nằm ở đâu & Dùng khi nào?** Ở tầng Host của cả Android (`CocTransport.java`) và ESP32-S3 (`radio.c`); được mở ngay sau bước đọc GATT và mang **toàn bộ gói tin `OP.*`** trong suốt phiên làm việc.
- **Áp dụng trong AutoKey Lite R2:**
  - Phía ESP32-S3 (`R2/access/main/radio.c`): `sync_host()` gọi `ble_l2cap_create_server(0x81, 182, coc, NULL)`. Trong callback `coc()`, khi nhận `BLE_L2CAP_EVENT_COC_ACCEPT`, xe kiểm tra `secure(conn_handle)` và `peer_sdu_size >= 182` rồi mới cấp bộ đệm nhận qua `arm()`. Khi có `BLE_L2CAP_EVENT_COC_DATA_RECEIVED`, xe đọc tiêu đề độ dài 2 byte (`frame[0]==0`, `frame[1]==len-2`, payload 2..180 byte) và đẩy vào hàng đợi `board_queue(lease, ...)`.
  - Phía Android (`R2/android/.../CocTransport.java`): `open()` kiểm tra Android ≥ 10 (`API 29`), `psm` trong `[128..255]`, `BOND_BONDED`, rồi gọi `peer.createL2capChannel(psm)` và `socket.connect()`. Hàm `exchange()` ghi 2 byte độ dài + payload và đọc đủ độ dài bằng `DataInputStream.readUnsignedShort()` + `readFully(data)` (vì stream TCP/L2CAP có thể trả từng mảnh), có đồng hồ cắt timeout 12 giây.
- **Nếu thiếu L2CAP CoC (hoặc sai framing độ dài)?** Không có đường truyền sạch cho các gói mật mã lên tới 180 byte, dễ gặp lỗi phân mảnh không đồng bộ hoặc tràn bộ đệm trên ESP32-S3.
:::

---

## 2.3. NFC, HCE, ISO-DEP và APDU [BẮT BUỘC HIỂU]

:::def Giải thích thuật ngữ về NFC
- **NFC (Near Field Communication):** Giao tiếp trường gần ở tần số sóng mang `13,56 MHz`, tầm hoạt động tối đa khoảng `≤ 4 cm` (chỉ khi chạm sát) *(HELLA PDF, tr. 28–29)*.
- **Poller (Reader — Đầu đọc trên xe):** Thiết bị chủ động phát ra từ trường `13,56 MHz` và gửi lệnh hỏi. Xe **luôn là Poller**.
- **Listener (Card / Tag — Điện thoại):** Thiết bị lắng nghe từ trường và trả lời bằng cách thay đổi tải đặt lên cuộn dây (**điều chế tải — load modulation** trên sóng mang phụ `847,5 kHz`, biên độ chỉ vài milivôn trên sóng mang vài vôn). Điện thoại **luôn là Listener**.
- **ISO-DEP (ISO/IEC 14443-4 Data Exchange Protocol):** Giao thức vận chuyển dạng khối (block transport) chạy trên nền NFC-A Type 4A — **đường truyền duy nhất chuẩn CCC bắt buộc ở cả hai phía** *(HELLA PDF, tr. 28)* — có khả năng chia/ghép gói, phát hiện lỗi CRC và truyền lại khi nhiễu RF.
- **HCE (Host Card Emulation):** Cơ chế trên hệ điều hành Android cho phép một ứng dụng phần mềm chạy trên CPU chính giả lập thành thẻ thông minh ISO-DEP (thông qua lớp `HostApduService`) mà không cần nạp applet vào chip Secure Element vật lý.
- **APDU (Application Protocol Data Unit — ISO/IEC 7816-4):** Định dạng gói lệnh (Command APDU) và gói đáp (Response APDU) chuẩn hóa cho mọi thẻ thông minh (thẻ ngân hàng, căn cước gắn chip, CCC Digital Key).
- **AID (Application Identifier):** Mã định danh ứng dụng thẻ (5–16 byte) để đầu đọc chọn đúng dịch vụ/applet trên điện thoại khi chạm (lệnh `SELECT AID`).
:::

### 2.3.1. Nguyên lý vật lý NFC và ngăn xếp 4 lớp [BẮT BUỘC HIỂU]

Khác hoàn toàn với BLE (phát sóng điện từ truyền đi xa hàng chục mét), NFC hoạt động nhờ **cảm ứng từ trường gần** — hai cuộn dây ăng-ten trên đầu đọc xe và mặt lưng điện thoại ghép với nhau như **một máy biến áp không lõi sắt** *(HELLA PDF, tr. 28, 99)*. Từ trường `13,56 MHz` do xe phát ra làm hai việc cùng lúc: mang dữ liệu từ xe sang điện thoại và **cấp năng lượng** cho chip NFC của thẻ/điện thoại (ở chế độ pin dự trữ của xe thương mại có Secure Element).

Theo tài liệu FORVIA HELLA *(HELLA PDF, tr. 28–29, 99)*, một cú chạm NFC trọn vẹn trải qua **4 lớp xếp chồng từ dưới lên trên** (gồm khoảng 12 khung cơ bản):
1. **Lớp Analog:** Xe bật từ trường `13,56 MHz` (`FIELD ON`).
2. **Lớp Activity (Phát hiện & chống va chạm — ISO 14443-3A):** Xe phát `SENS_REQ (0x26)` / `ALL_REQ (0x52)` → điện thoại đáp `SENS_RES`; chống va chạm `SDD_REQ/SDD_RES` lấy `NFCID1`; chọn thiết bị `SEL_REQ/SEL_RES (SAK)`. *(Lưu ý trong `pn532.c`, bit `0x20` của byte SAK xác nhận thiết bị hỗ trợ ISO-DEP Type 4A!)*
3. **Lớp Digital (Dựng kênh ISO-DEP — ISO 14443-4):** Xe gửi `RATS (0xE0)` thỏa thuận cỡ khung và tốc độ (cơ bản `106 kbit/s`, mở rộng `212/424 kbit/s`), điện thoại trả `ATS` → kênh ISO-DEP sẵn sàng.
4. **Lớp Ứng dụng (CCC Digital Key / AutoKey Lite R2 — APDU):** Xe gửi `SELECT AID (00 A4 04 00 ...)` chọn đúng ứng dụng, chạy chuỗi xác thực `AUTH0 / AUTH1 / EXCHANGE` rồi kết thúc bằng `S(DESELECT)`.

### 2.3.2. Cấu trúc gói APDU và cách HCE đảo chiều giao tiếp trong R2 [BẮT BUỘC HIỂU]

:::concept HCE, ISO-DEP và APDU trong AutoKey Lite R2
- **Là gì?** Là bộ ba cơ chế giúp điện thoại Android đóng vai "chiếc thẻ thông minh có CPU" giao tiếp với đầu đọc PN532 trên ESP32-S3 theo từng cặp **Hỏi (Command APDU) – Đáp (Response APDU)**.
- **Tại sao cần thiết?** Khi điện thoại tắt Bluetooth (hoặc muốn chạm trực tiếp để ghép/mở khóa cự ly gần), HCE + ISO-DEP cho phép điện thoại thực hiện giao thức mật mã hai chiều phức tạp (ECDH, AES-GCM, ECDSA) thay vì chỉ đọc một mã UID tĩnh dễ sao chép như thẻ từ RFID rẻ tiền.
- **Hoạt động thế nào?**
  - **Cấu trúc Command APDU (Xe gửi → Điện thoại):**
    `[CLA (1 B)] [INS (1 B)] [P1 (1 B)] [P2 (1 B)] [Lc (1 B)] [Data (Lc byte)] [Le (1 B)]`
    Ví dụ lệnh chọn ứng dụng `SELECT AID` trong `R2/access/main/reader.c` (dòng 11) và `CardProtocol.java` (dòng 24):
    `00 A4 04 00 07 F0 41 4B 4C 32 01 01 00`
    Trong đó: `00 A4 04 00` là lệnh SELECT theo tên (`ISO 7816-4`), `07` là độ dài 7 byte, `F0 41 4B 4C 32 01 01` là AID riêng của R2 (`F0` = dải AID riêng không đăng ký quốc tế + mã ASCII `"AKL2"` + phiên bản `01 01`), `00` là `Le`.
  - **Cấu trúc Response APDU (Điện thoại trả → Xe):**
    `[Data (0..N byte)] [SW1 (1 B)] [SW2 (1 B)]`
    Hai byte cuối gọi là **Status Word (SW)**: `90 00` = Thành công (`OK`); `69 85` = Điều kiện sử dụng không thỏa mãn (`DENIED`, ví dụ màn hình đang khóa, sai thứ tự bước, hoặc sai chữ ký).
  - **Điểm cực kỳ quan trọng về chiều chủ động (Poll vs. Push):** Khác với BLE (nơi app chủ động gửi lệnh khi bấm nút), trong NFC **đầu đọc (Access ECU) luôn là bên hỏi trước, điện thoại HCE chỉ được trả lời**. Vì vậy, khi ghép Owner qua NFC (ứng dụng cần chạy `pairOwner` chủ động gọi `OP.INFO/OFFER/SHARE/...`), R2 thiết kế lớp trung gian **`PairMailbox.java`**: ứng dụng đặt gói tin cần gửi vào hộp thư, đầu đọc `reader.c` định kỳ hỏi (`INS 0x75`) để lấy gói đi xử lý rồi trả kết quả về qua `INS 0x76`!
- **Nằm ở đâu & Dùng khi nào?** Phía Android khai báo service `OwnerCard` (`HostApduService`) trong `AndroidManifest.xml` với quyền `BIND_NFC_SERVICE` và tệp định tuyến `res/xml/owner_card.xml` (`android:requireDeviceUnlock="true"`, AID `F0414B4C320101`). Dùng mỗi khi chạm điện thoại vào đầu đọc PN532 để ghép 2 lần chạm hoặc chạm mở cửa (kể cả khi tắt Bluetooth).
- **Bảng toàn bộ mã lệnh APDU thực tế trong AutoKey Lite R2 (`CLA = 0x80` cho lệnh riêng):**
  - `00 A4 04 00` (`SELECT AID`): Chọn ứng dụng R2; điện thoại trả 1 byte mã chế độ + `90 00`: `80 ('P')` = ghép lần 1/tracking (`PairMailbox`), `83 ('S')` = xác nhận chạm lần 2 (`confirmOwner`), `68 ('D')` = chạm mở cửa thông thường.
  - `80 70 00 00` (`AUTH0`): Đầu đọc gửi mục đích (`1`=UNLOCK hoặc `7`=CHECK_OWNER) + khóa tạm P-256 (65 B) + nonce (16 B); thẻ trả khóa tạm P-256 (65 B) + `begin` (33 B).
  - `80 74 00 00` (Lấy Grant Friend): Đầu đọc gửi chữ ký xác minh reader (64 B); thẻ Friend kiểm tra đúng xe rồi trả grant đã mã hóa AES-GCM (200 B).
  - `80 71 00 00` (`AUTH1`): Đầu đọc gửi thử thách đã ký từ xe (mã hóa AES-GCM); thẻ xác minh xe rồi trả chữ ký chứng minh của điện thoại (mã hóa AES-GCM).
  - `80 72 00 00` (`EXCHANGE` kết quả): Đầu đọc gửi biên nhận kết quả Body đã ký (mã hóa AES-GCM); thẻ kiểm tra chữ ký và lưu kết quả lần chạm.
  - `80 75 00 00` / `80 76 00 00` (Kênh `PairMailbox`): Hỏi lấy gói ghép/tracking từ app (`0x75`) và chuyển trả phản hồi Access ECU về app (`0x76`).
- **Nếu thiếu ISO-DEP / HCE (ví dụ dùng thẻ RFID UID hoặc đầu đọc MFRC522)?** Không thể gửi APDU hai chiều hay chạy mật mã thử thách–phản hồi; kẻ xấu chỉ cần đọc UID 4–7 byte và chép sang thẻ trắng 5.000 đồng là mở được mô hình LED!
:::

---

## 2.4. UART HSU giữa Access ECU và đầu đọc NFC PN532 [NÊN HIỂU]

:::def Giải thích thuật ngữ UART và PN532
- **UART (Universal Asynchronous Receiver-Transmitter):** Giao tiếp nối tiếp bất đồng bộ dùng 2 dây dữ liệu bắt chéo (`TX` bên này nối `RX` bên kia) và dây mass chung `GND`. Không có dây xung nhịp (clock), nên hai bên phải cấu hình trùng tốc độ truyền (**baud rate**, ở R2 là `115.200 bit/s`, khung **8N1**: 8 bit dữ liệu, không bit chẵn lẻ, 1 bit dừng).
- **PN532 (NXP):** IC thu phát NFC 13,56 MHz hỗ trợ đầy đủ **ISO 14443-4 (ISO-DEP)** và chuyển tiếp APDU qua lệnh `InDataExchange`. Chế độ **HSU (High Speed UART)** là một trong 3 giao diện phần cứng của PN532 (cùng với SPI và I²C), được chọn bằng công tắc gạt trên module.
:::

Trong AutoKey Lite R2, tệp `R2/access/main/pn532.c` triển khai trực tiếp bộ driver khung chuẩn **NXP UM0701-02** trên `UART_NUM_1` (`GPIO15 TX`, `GPIO16 RX`, `115200 8N1`):

1. **Cấu trúc một khung thông tin chuẩn (Normal Information Frame) trong `pn532.c` (hàm `command()`, dòng 23–39):**
   ```text
   [00] [00 FF] [LEN] [LCS] [TFI] [CMD] [DATA ...] [DCS] [00]
   Preamble  Start   Độ dài  -LEN  0xD4/D5 Lệnh     Dữ liệu  Checksum Postamble
   ```
   - `LCS = (uint8_t)(-LEN)` (kiểm tra `LEN + LCS == 0 mod 256`).
   - `TFI = 0xD4` (ESP32-S3 → PN532) và `0xD5` (PN532 → ESP32-S3, mã phản hồi là `CMD + 1`).
   - `DCS` đảm bảo tổng `(TFI + CMD + DATA + DCS) mod 256 == 0`.
   - Trước khi gửi khung đáp, PN532 phải trả khung xác nhận **ACK 6 byte**: `00 00 FF 00 FF 00`. Nếu lỗi khung hay timeout, `pn532.c` chủ động gửi ACK để hủy giao dịch cũ và xả bộ đệm UART.
2. **Trình tự khởi tạo trong `pn532_start()` (dòng 46–58):**
   - Kiểm tra xung đột chân với CAN/LCD qua `board_pins_conflict()`.
   - Gửi byte đánh thức `0x55`, chờ 20 ms, rồi lần lượt gọi 3 lệnh:
     1. `0x14` (`SAMConfiguration`, tham số `{1, 0x14, 0}`): đặt chế độ Normal, timeout ~1 s.
     2. `0x02` (`GetFirmwareVersion`): xác nhận byte đầu phản hồi `r[0] == 0x32` (đúng chip PN532).
     3. `0x32` (`RFConfiguration`, tham số `{5, 0xFF, 0x01, 0x00}`): cấu hình giới hạn số lần thử lại RF.
   - Ghi log `PN532 HSU ready` hoặc `absent` (lưu ý: module PN532 phải cấp nguồn sẵn trước khi ESP32-S3 khởi động).
3. **Vòng lặp dò thẻ `pn532_poll()` (mỗi 180 ms, dòng 59–69):**
   - Khi chưa có thẻ (`!present`): gửi `0x4A` (`InListPassiveTarget`, `{1, 0}` = tìm 1 thẻ Type A 106 kbit/s). Nếu tìm thấy thẻ và bit ISO-DEP `(out[4] & 0x20)` bật → đánh dấu `present = true` và gọi `reader_present(exchange)` trong `reader.c`! Hàm `exchange()` bọc từng APDU vào lệnh `0x40` (`InDataExchange`, timeout `900 ms`).
   - Khi đang giữ điện thoại trên đầu đọc (`present == true`): mỗi 180 ms, ESP32-S3 gửi lệnh `0x00` với tham số `0x06` (`Diagnose · Attention Request Test`) để kiểm tra điện thoại còn nằm trong từ trường hay đã nhấc lên. Nếu không còn phản hồi → gọi `reader_removed()` để hủy phiên (`lease`) và xóa khóa tạm!

<figure class="diagram">
<svg viewBox="0 0 760 232" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="g-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#b45309"/>
    </marker>
    <marker id="t2-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/>
    </marker>
  </defs>

  <!-- Top: End-to-end NFC Data Flow -->
  <rect x="8" y="8" width="744" height="104" rx="8" fill="#fffbeb" stroke="#fcd34d"/>
  <text x="20" y="25" fill="#92400e" font-size="9.2" font-weight="700">LUỒNG DỮ LIỆU NFC TỪ LÕI ACCESS ĐẾN ANDROID HCE TRONG AUTOKEY LITE R2</text>

  <rect x="20" y="38" width="150" height="62" rx="6" fill="#ffffff" stroke="#0d9488" stroke-width="1.3"/>
  <text x="95" y="55" text-anchor="middle" fill="#0f766e" font-size="8.8" font-weight="700">core/nfc.mjs + access.mjs</text>
  <text x="95" y="69" text-anchor="middle" fill="#334155" font-size="7.7">Lệnh nội bộ 0xA3 (bước 1..6)</text>
  <text x="95" y="82" text-anchor="middle" fill="#334155" font-size="7.7">ECDH · HKDF · AES-GCM</text>
  <text x="95" y="94" text-anchor="middle" fill="#64748b" font-size="7.3">QuickJS-NG trên ESP32-S3</text>

  <line x1="172" y1="69" x2="200" y2="69" stroke="#0f766e" stroke-width="1.4" marker-end="url(#t2-arr)" marker-start="url(#t2-arr)"/>

  <rect x="204" y="38" width="138" height="62" rx="6" fill="#ffffff" stroke="#0f2942" stroke-width="1.3"/>
  <text x="273" y="55" text-anchor="middle" fill="#0f2942" font-size="8.8" font-weight="700">reader.c + pn532.c</text>
  <text x="273" y="69" text-anchor="middle" fill="#334155" font-size="7.7">Tạo APDU (SELECT, 0x70..76)</text>
  <text x="273" y="82" text-anchor="middle" fill="#334155" font-size="7.7">Bọc khung HSU 0xD4/0x40</text>
  <text x="273" y="94" text-anchor="middle" fill="#64748b" font-size="7.3">UART1: GPIO15/16 · 115200</text>

  <line x1="344" y1="69" x2="386" y2="69" stroke="#b45309" stroke-width="1.6" marker-end="url(#g-arr)" marker-start="url(#g-arr)"/>
  <text x="365" y="61" text-anchor="middle" fill="#92400e" font-size="7.4" font-weight="700">UART</text>

  <rect x="390" y="38" width="124" height="62" rx="6" fill="#fef3c7" stroke="#d97706" stroke-width="1.4"/>
  <text x="452" y="55" text-anchor="middle" fill="#92400e" font-size="8.8" font-weight="700">Đầu đọc PN532</text>
  <text x="452" y="69" text-anchor="middle" fill="#78350f" font-size="7.7">Poller · 13,56 MHz</text>
  <text x="452" y="82" text-anchor="middle" fill="#78350f" font-size="7.7">NFC-A + ISO-DEP</text>
  <text x="452" y="94" text-anchor="middle" fill="#92400e" font-size="7.3">Chế độ HSU 3,3 V</text>

  <line x1="516" y1="69" x2="564" y2="69" stroke="#b45309" stroke-width="1.8" stroke-dasharray="4,2" marker-end="url(#g-arr)" marker-start="url(#g-arr)"/>
  <text x="540" y="59" text-anchor="middle" fill="#b45309" font-size="7.4" font-weight="700">RF ≤ 4 cm</text>
  <text x="540" y="83" text-anchor="middle" fill="#92400e" font-size="7">ISO-DEP</text>

  <rect x="568" y="38" width="172" height="62" rx="6" fill="#ffffff" stroke="#1d4ed8" stroke-width="1.4"/>
  <text x="654" y="55" text-anchor="middle" fill="#1e3a8a" font-size="8.8" font-weight="700">Android HCE (OwnerCard)</text>
  <text x="654" y="69" text-anchor="middle" fill="#334155" font-size="7.7">AID F0414B4C320101</text>
  <text x="654" y="82" text-anchor="middle" fill="#334155" font-size="7.7">CardProtocol.java / PairMailbox</text>
  <text x="654" y="94" text-anchor="middle" fill="#dc2626" font-size="7.3" font-weight="600">Đòi màn hình đang mở khóa</text>

  <!-- Bottom: APDU Structure -->
  <rect x="8" y="122" width="744" height="102" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="139" fill="#0f2942" font-size="9.2" font-weight="700">CẤU TRÚC KHUNG APDU CHUẨN ISO 7816-4 TRÊN ĐƯỜNG TRUYỀN ISO-DEP</text>

  <!-- Command APDU -->
  <text x="20" y="162" fill="#1e3a8a" font-size="8.2" font-weight="700">Command APDU (Poller → Listener):</text>
  <rect x="195" y="149" width="52" height="24" fill="#dbeafe" stroke="#2563eb"/><text x="221" y="164" text-anchor="middle" font-size="8" font-weight="700" fill="#1e3a8a">CLA 1B</text>
  <rect x="247" y="149" width="52" height="24" fill="#bfdbfe" stroke="#2563eb"/><text x="273" y="164" text-anchor="middle" font-size="8" font-weight="700" fill="#1e3a8a">INS 1B</text>
  <rect x="299" y="149" width="44" height="24" fill="#eff6ff" stroke="#2563eb"/><text x="321" y="164" text-anchor="middle" font-size="8" fill="#1e3a8a">P1=00</text>
  <rect x="343" y="149" width="44" height="24" fill="#eff6ff" stroke="#2563eb"/><text x="365" y="164" text-anchor="middle" font-size="8" fill="#1e3a8a">P2=00</text>
  <rect x="387" y="149" width="46" height="24" fill="#fef3c7" stroke="#d97706"/><text x="410" y="164" text-anchor="middle" font-size="8" font-weight="700" fill="#92400e">Lc 1B</text>
  <rect x="433" y="149" width="254" height="24" fill="#ffffff" stroke="#0f2942"/><text x="560" y="164" text-anchor="middle" font-size="8" fill="#0f2942">Command Data (Lc byte, tối đa 255 B)</text>
  <rect x="687" y="149" width="52" height="24" fill="#fef3c7" stroke="#d97706"/><text x="713" y="164" text-anchor="middle" font-size="8" font-weight="700" fill="#92400e">Le=00</text>

  <!-- Response APDU -->
  <text x="20" y="198" fill="#065f46" font-size="8.2" font-weight="700">Response APDU (Listener → Poller):</text>
  <rect x="195" y="185" width="430" height="24" fill="#ecfdf5" stroke="#059669"/><text x="410" y="200" text-anchor="middle" font-size="8" fill="#065f46">Response Data (0..N byte: khóa tạm, chữ ký mã hóa AES-GCM, v.v.)</text>
  <rect x="625" y="185" width="57" height="24" fill="#dcfce7" stroke="#15803d"/><text x="653" y="200" text-anchor="middle" font-size="8" font-weight="700" fill="#14532d">SW1</text>
  <rect x="682" y="185" width="57" height="24" fill="#dcfce7" stroke="#15803d"/><text x="710" y="200" text-anchor="middle" font-size="8" font-weight="700" fill="#14532d">SW2</text>
  <text x="682" y="219" text-anchor="middle" font-size="7.4" fill="#475569">90 00 = OK · 69 85 = DENIED</text>
</svg>
<figcaption>Hình 2.2: Toàn tuyến truyền thông NFC trong AutoKey Lite R2 (trên) và cấu trúc khung Command/Response APDU (dưới).</figcaption>
</figure>

---

## 2.5. CAN Bus — Mạng thần kinh nội bộ giữa Access ECU và Body ECU [BẮT BUỘC HIỂU]

:::def Giải thích thuật ngữ về CAN Bus
- **CAN (Controller Area Network — ISO 11898):** Giao thức mạng truyền tin nối tiếp phát triển bởi Bosch cho ngành ô tô, cho phép hàng chục ECU nối chung trên chỉ **hai sợi dây đồng xoắn** (`CANH` và `CANL`) thay vì hàng trăm dây riêng lẻ.
- **Tín hiệu vi sai (Differential Signaling):** Dữ liệu không đo bằng điện áp so với đất (dễ nhiễu động cơ), mà đo bằng hiệu điện thế giữa hai dây `V_diff = V(CANH) − V(CANL)`: mức **Recessive (bit 1)** khi `CANH ≈ CANL ≈ 2,5 V` (`V_diff ≈ 0 V`), mức **Dominant (bit 0)** khi `CANH ≈ 3,5 V, CANL ≈ 1,5 V` (`V_diff ≈ 2 V`). Nhiễu điện từ tác động đều lên cả hai dây nên bị triệt tiêu!
- **CAN Transceiver (ví dụ `SN65HVD230` 3,3 V):** IC chuyển đổi giữa mức logic đơn cực `TXD/RXD` của vi điều khiển và tín hiệu vi sai `CANH/CANL` trên bus.
- **Điện trở kết thúc (Termination Resistor `120 Ω`):** Đặt ở **hai đầu mút** của đường bus để chống phản xạ sóng điện cao tần ở tốc độ `500 kbit/s`. Khi tắt nguồn và đo bằng đồng hồ vạn năng giữa `CANH` và `CANL`, hai điện trở `120 Ω` mắc song song phải cho trị số xấp xỉ **`60 Ω`**.
- **TWAI (Two-Wire Automotive Interface):** Tên bộ điều khiển CAN 2.0B tích hợp sẵn trong chip ESP32-S3 của Espressif.
- **Standard ID (11-bit) & DLC:** Mã định danh tin nhắn (ID nhỏ có mức ưu tiên cao hơn khi phân xử xung đột — *bit 0 thắng bit 1*), và **DLC** (*Data Length Code*, 0–8 byte payload cho CAN cổ điển).
:::

:::concept CAN Bus và Hợp đồng giao tiếp Access ↔ Body trong AutoKey Lite R2
- **Là gì?** Là tuyến truyền tin công nghiệp giữa hai bo vi điều khiển trên mô hình: **Access ECU (ESP32-S3)** gửi lệnh và **Body ECU (Blue Pill STM32F103)** điều khiển đèn LED `PC13` rồi phản hồi trạng thái.
- **Tại sao cần tách 2 bo qua CAN Bus thay vì để ESP32-S3 tự bật LED?** Trên ô tô thật, ECU giao tiếp không dây (Access/BLE/NFC) nằm ở vùng tiếp xúc bên ngoài, còn ECU chấp hành cửa/động cơ (Body/BCM) nằm trong mạng nội bộ. Tách riêng 2 bo trên mô hình giúp bạn thực hành đúng kiến trúc ô tô thực tế: **kiểm soát sức khỏe liên kết (heartbeat), chống lệnh cũ/trùng lặp sau reboot, và tách bạch hai dạng lỗi khác nhau là `CAN_NOT_READY` (chưa gửi được) với `UNKNOWN` (đã gửi nhưng mất phản hồi)**.
- **Hoạt động thế nào trong AutoKey Lite R2?**
  - **Cấu hình vật lý:** Tốc độ **`500 kbit/s`**, khung chuẩn 11-bit (`extended=0`, `rtr=0`, `fd=0`), **`DLC = 8 byte`**. Trên Blue Pill (`bluepill.c`), thạch anh ngoài `8 MHz`, bộ chia `prescaler=1`, `1 + 13 + 2 = 16 time quanta` → `8 MHz / 16 = 500 kbit/s`.
  - **Tắt cơ chế tự phát lại vô hạn (Single-Shot):** ESP32-S3 đặt `m.ss = 1` (`bus.c` dòng 31) và Blue Pill bật `CAN_MCR_NART` (*No Automatic Retransmission*, `bluepill.c` dòng 47). Vì sao? Nếu rút dây bus đột ngột, mạch không bị treo gửi lặp mãi một lệnh cũ rồi bất ngờ mở đèn LED nhiều phút sau khi cắm lại dây!
  - **Cơ chế Heartbeat hai chiều (chu kỳ 200 ms, hết hạn 600 ms):**
    - Body phát `0x180` mỗi `200 ms` mang `(body.state, fault=0, alive, body_boot_id)`. Access đếm chuỗi **`streak`** cần đủ **3 nhịp liên tiếp (`streak >= 3`)** mới coi Body đã sẵn sàng, rồi mới bật cờ `ready=1` trong heartbeat `0x181` gửi lại cho Body.
    - Ngược lại, Body (`logic.c`) chỉ cho phép nhận lệnh `0x100` khi `b->ready == true`, `heartbeat` chưa quá `600 ms`, và `access_boot_id` khớp với `generation` hiện hành.
  - **Cơ chế chống trùng lặp & mất điện:** Mỗi lần khởi động lạnh (*cold boot*), Access tăng `boot` trong NVS `akl_r2/can` (`bus.c` hàm `generation()`); Body tăng `boot` bằng cách ghi một halfword `0x0000` mới vào trang Flash cuối `0x0800FC00` (`bluepill.c` hàm `next_boot()`). Mỗi lệnh mở/khóa/start có bộ đếm `transaction_id` (`seq`) tăng từ 1. Nếu nhận lại đúng cặp `(gen, tx)` và nội dung 8 byte giống hệt giao dịch gần nhất, Body **trả lại phản hồi đã lưu mà không đổi trạng thái lần hai** (*idempotency*, `logic.c` dòng 21)!
- **Nằm ở đâu & Dùng khi nào?** Ở `R1/R1-host-work/main/src/protocol.c` (codec đóng/giải khung dùng chung), `R2/access/main/bus.c` (tác vụ `can-r2`), và `R2/body/logic.c` + `bluepill.c`. Hoạt động liên tục từ lúc cấp nguồn (heartbeat) và mỗi khi có lệnh `UNLOCK`, `LOCK`, `START` hợp lệ.
- **Nếu thiếu CAN heartbeat hoặc cơ chế `boot_id/tx`?** Nếu mất nguồn Body mà Access không kiểm tra heartbeat, Access vẫn báo giả rằng đã gửi lệnh (không phân biệt được `CAN_NOT_READY`). Nếu không có `boot_id`, sau khi Access khởi động lại và `seq` quay về 1, Body có thể nhầm lẫn với giao dịch cũ. Nếu thiếu điện trở `120 Ω` hoặc chung `GND`, khung CAN sẽ bị lỗi bit dẫn đến trạng thái `TWAI_ALERT_BUS_OFF`.
:::

<figure class="diagram">
<svg viewBox="0 0 760 262" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <!-- Top: Physical CAN Bus -->
  <rect x="8" y="8" width="744" height="82" rx="8" fill="#f0fdfa" stroke="#5eead4"/>
  <text x="20" y="24" fill="#0f766e" font-size="9.2" font-weight="700">1. KẾT NỐI VẬT LÝ CAN BUS 500 KBIT/S TRÊN BÀN THỬ MÔ HÌNH LED</text>

  <rect x="20" y="34" width="136" height="46" rx="5" fill="#0f2942"/>
  <text x="88" y="53" text-anchor="middle" fill="#ffffff" font-size="8.8" font-weight="700">Access ESP32-S3</text>
  <text x="88" y="68" text-anchor="middle" fill="#7dd3fc" font-size="7.6">TWAI: GPIO17 TX / 18 RX</text>

  <rect x="174" y="38" width="84" height="38" rx="4" fill="#ffffff" stroke="#0f766e" stroke-width="1.2"/>
  <text x="216" y="54" text-anchor="middle" fill="#0f766e" font-size="7.8" font-weight="700">Transceiver</text>
  <text x="216" y="67" text-anchor="middle" fill="#475569" font-size="7.2">SN65HVD230</text>
  <line x1="156" y1="50" x2="174" y2="50" stroke="#0f2942" stroke-width="1.4"/>
  <line x1="156" y1="64" x2="174" y2="64" stroke="#0f2942" stroke-width="1.4"/>

  <!-- Bus wires -->
  <line x1="258" y1="48" x2="502" y2="48" stroke="#dc2626" stroke-width="2"/>
  <line x1="258" y1="66" x2="502" y2="66" stroke="#2563eb" stroke-width="2"/>
  <text x="380" y="43" text-anchor="middle" fill="#b91c1c" font-size="8" font-weight="700">CANH (Đỏ)</text>
  <text x="380" y="79" text-anchor="middle" fill="#1d4ed8" font-size="8" font-weight="700">CANL (Xanh) · + Dây GND chung hai bo</text>

  <!-- 120 Ohm terminators -->
  <rect x="278" y="51" width="38" height="12" rx="2" fill="#fef3c7" stroke="#d97706"/>
  <text x="297" y="60" text-anchor="middle" fill="#92400e" font-size="7" font-weight="700">120 Ω</text>
  <rect x="444" y="51" width="38" height="12" rx="2" fill="#fef3c7" stroke="#d97706"/>
  <text x="463" y="60" text-anchor="middle" fill="#92400e" font-size="7" font-weight="700">120 Ω</text>
  <text x="380" y="60" text-anchor="middle" fill="#0f766e" font-size="7.4" font-weight="700">Đo tĩnh H↔L ≈ 60 Ω</text>

  <rect x="502" y="38" width="84" height="38" rx="4" fill="#ffffff" stroke="#15803d" stroke-width="1.2"/>
  <text x="544" y="54" text-anchor="middle" fill="#15803d" font-size="7.8" font-weight="700">Transceiver</text>
  <text x="544" y="67" text-anchor="middle" fill="#475569" font-size="7.2">SN65HVD230</text>

  <rect x="604" y="34" width="136" height="46" rx="5" fill="#15803d"/>
  <text x="672" y="53" text-anchor="middle" fill="#ffffff" font-size="8.8" font-weight="700">Body Blue Pill</text>
  <text x="672" y="68" text-anchor="middle" fill="#bbf7d0" font-size="7.6">PB9 TX / PB8 RX · LED PC13</text>
  <line x1="586" y1="50" x2="604" y2="50" stroke="#15803d" stroke-width="1.4"/>
  <line x1="586" y1="64" x2="604" y2="64" stroke="#15803d" stroke-width="1.4"/>

  <!-- Bottom: 4 CAN Frames Byte Map -->
  <rect x="8" y="98" width="744" height="156" rx="8" fill="#ffffff" stroke="#cbd5e1"/>
  <text x="20" y="115" fill="#0f2942" font-size="9.2" font-weight="700">2. BẢN ĐỒ 8 BYTE CỦA 4 KHUNG CAN CHUẨN 11-BIT (LITTLE-ENDIAN · protocol.c &amp; body/logic.c)</text>

  <!-- Header row for Byte indices -->
  <text x="150" y="132" text-anchor="middle" fill="#64748b" font-size="7.5" font-weight="700">Byte 0</text>
  <text x="236" y="132" text-anchor="middle" fill="#64748b" font-size="7.5" font-weight="700">Byte 1</text>
  <text x="366" y="132" text-anchor="middle" fill="#64748b" font-size="7.5" font-weight="700">Byte 2 .. Byte 3 (uint16 LE)</text>
  <text x="596" y="132" text-anchor="middle" fill="#64748b" font-size="7.5" font-weight="700">Byte 4 .. Byte 7 (uint32 LE)</text>

  <!-- 0x100 -->
  <rect x="18" y="138" width="88" height="24" rx="4" fill="#1d4ed8"/><text x="62" y="153" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">0x100 · Lệnh</text>
  <rect x="108" y="138" width="84" height="24" fill="#dbeafe" stroke="#2563eb"/><text x="150" y="153" text-anchor="middle" font-size="7.5" fill="#1e3a8a">opcode (1/2/4)</text>
  <rect x="192" y="138" width="88" height="24" fill="#eff6ff" stroke="#2563eb"/><text x="236" y="153" text-anchor="middle" font-size="7.5" fill="#1e3a8a">role (1=Own,2=Fr)</text>
  <rect x="280" y="138" width="172" height="24" fill="#ffffff" stroke="#2563eb"/><text x="366" y="153" text-anchor="middle" font-size="7.5" fill="#0f2942">transaction_id (seq, 1..65535)</text>
  <rect x="452" y="138" width="288" height="24" fill="#f8fafc" stroke="#2563eb"/><text x="596" y="153" text-anchor="middle" font-size="7.5" fill="#0f2942">access_boot_id (NVS akl_r2/can/boot)</text>

  <!-- 0x101 -->
  <rect x="18" y="167" width="88" height="24" rx="4" fill="#15803d"/><text x="62" y="182" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">0x101 · Đáp</text>
  <rect x="108" y="167" width="84" height="24" fill="#dcfce7" stroke="#16a34a"/><text x="150" y="182" text-anchor="middle" font-size="7.5" fill="#14532d">result (0/1/2/5)</text>
  <rect x="192" y="167" width="88" height="24" fill="#ecfdf5" stroke="#16a34a"/><text x="236" y="182" text-anchor="middle" font-size="7.5" fill="#14532d">state (bit0=LED)</text>
  <rect x="280" y="167" width="172" height="24" fill="#ffffff" stroke="#16a34a"/><text x="366" y="182" text-anchor="middle" font-size="7.5" fill="#0f2942">transaction_id (khớp lệnh 0x100)</text>
  <rect x="452" y="167" width="288" height="24" fill="#f8fafc" stroke="#16a34a"/><text x="596" y="182" text-anchor="middle" font-size="7.5" fill="#0f2942">access_boot_id (khớp lệnh 0x100)</text>

  <!-- 0x180 -->
  <rect x="18" y="196" width="88" height="24" rx="4" fill="#0d9488"/><text x="62" y="211" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">0x180 · Body HB</text>
  <rect x="108" y="196" width="84" height="24" fill="#ccfbf1" stroke="#0d9488"/><text x="150" y="211" text-anchor="middle" font-size="7.5" fill="#115e59">body.state</text>
  <rect x="192" y="196" width="88" height="24" fill="#f0fdfa" stroke="#0d9488"/><text x="236" y="211" text-anchor="middle" font-size="7.5" fill="#115e59">fault (0)</text>
  <rect x="280" y="196" width="172" height="24" fill="#ffffff" stroke="#0d9488"/><text x="366" y="211" text-anchor="middle" font-size="7.5" fill="#0f2942">alive (tăng 1 mỗi 200 ms)</text>
  <rect x="452" y="196" width="288" height="24" fill="#f8fafc" stroke="#0d9488"/><text x="596" y="211" text-anchor="middle" font-size="7.5" fill="#0f2942">body_boot_id (trang Flash 0x0800FC00)</text>

  <!-- 0x181 -->
  <rect x="18" y="225" width="88" height="24" rx="4" fill="#4f46e5"/><text x="62" y="240" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">0x181 · Acc HB</text>
  <rect x="108" y="225" width="84" height="24" fill="#e0e7ff" stroke="#4f46e5"/><text x="150" y="240" text-anchor="middle" font-size="7.5" fill="#312e81">ready (0/1)</text>
  <rect x="192" y="225" width="88" height="24" fill="#eef2ff" stroke="#4f46e5"/><text x="236" y="240" text-anchor="middle" font-size="7.5" fill="#312e81">0 (dự phòng)</text>
  <rect x="280" y="225" width="172" height="24" fill="#ffffff" stroke="#4f46e5"/><text x="366" y="240" text-anchor="middle" font-size="7.5" fill="#0f2942">alive (tăng 1 mỗi 200 ms)</text>
  <rect x="452" y="225" width="288" height="24" fill="#f8fafc" stroke="#4f46e5"/><text x="596" y="240" text-anchor="middle" font-size="7.5" fill="#0f2942">access_boot_id (generation hiện hành)</text>
</svg>
<figcaption>Hình 2.3: Sơ đồ vật lý bus CAN 500 kbit/s (trên) và bản đồ 8 byte của 4 khung CAN thực tế trong AutoKey Lite R2 (dưới).</figcaption>
</figure>

:::led Giải mã một khung CAN thực tế bật sáng đèn LED PC13
Giả sử Access ECU vừa khởi động lần thứ 7 (`access_boot_id = 7`), đã nhận đủ 3 heartbeat liên tiếp từ Body (`streak = 3`, `ready_sent = true`), và nhận được lệnh `UNLOCK` (`opcode = 2`) hợp lệ từ điện thoại Owner (`role = 1`) với mã giao dịch `tx = 1`.

1. **Access ECU gửi khung `0x100` (8 byte):** `02 01 01 00 07 00 00 00`
   - `02` = `ACT.UNLOCK`; `01` = Owner; `01 00` = `tx = 1` (little-endian); `07 00 00 00` = `boot = 7`.
2. **Body ECU (`body/logic.c` + `bluepill.c`) xử lý:**
   - Kiểm tra `b->ready == true`, `tx (1) > b->transaction (0)`, `gen (7) == b->generation`.
   - Đèn đang tắt (`!(b->state & UNLOCKED)`) → đặt `result = 0` (`RC.OK`), cập nhật `b->state |= 1` (`UNLOCKED`).
   - Ghi thanh ghi `GPIOC->BSRR = 1u << 29` (reset chân `PC13` xuống mức thấp) → **Đèn LED trên Blue Pill sáng lên!**
   - Xuất log UART trên chân `PA9`: `B 00000007/0001 1`.
3. **Body ECU gửi khung `0x101` (8 byte):** `00 01 01 00 07 00 00 00`
   - `00` = `OK`; `01` = trạng thái LED mở; `01 00` = `tx = 1`; `07 00 00 00` = `boot = 7`.
4. **Access ECU (`bus.c`) kiểm tra khớp `e.transaction_id == seq && e.access_boot_id == boot` trong thời hạn `300 ms`**, ánh xạ mã kết quả (lưu ý: `result = 2` của Body — tức thử `START` khi cửa đang khóa — được `bus.c` dòng 86 ánh xạ thành `RC.CONDITIONS = 13`!) và báo về lõi `Access.bodyResult()`.
:::

---

:::summary Kiến thức trọng tâm Chương 2
- **BLE Stack:** Xe (Peripheral/GATT Server) quảng bá trên kênh 37/38/39; điện thoại (Central/GATT Client) kết nối, bond bảo mật LE SC (AES-CCM 16 byte), đọc GATT lấy phiên bản (`1`) và `SPSM (0x81)`, rồi mở kênh **L2CAP CoC** mang toàn bộ khung giao thức R2 (2 byte độ dài + tối đa 180 byte payload).
- **NFC / HCE / ISO-DEP / APDU:** Giao tiếp từ trường `13,56 MHz` ≤ 4 cm; Xe luôn là **Poller**, Điện thoại luôn là **Listener**. Android dùng HCE (`OwnerCard.java`, AID `F0414B4C320101`) trả lời từng Command APDU (`SELECT`, `0x70/71/72/74/75/76`) kèm Status Word (`90 00` / `69 85`).
- **UART HSU (PN532):** `UART1` (`GPIO15/16`, 115200 8N1) bọc APDU trong lệnh `InDataExchange (0x40)` và kiểm tra nhấc máy định kỳ bằng `Diagnose 0x06`.
- **CAN Bus:** `500 kbit/s`, dây vi sai `CANH/CANL` có hai điện trở `120 Ω` (~60 Ω đo tĩnh), 4 khung 8 byte (`0x100`, `0x101`, `0x180`, `0x181`), single-shot (`ss=1`/`NART`), yêu cầu 3 heartbeat liên tiếp (`streak >= 3`) và chống trùng lặp theo `(boot_id, transaction_id)`.
:::

---

## 2.6. Câu hỏi tự kiểm tra Chương 2

:::qa Bộ 8 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Tại sao trong AutoKey Lite R2 (và chuẩn CCC), các gói dữ liệu Digital Key không được gửi thẳng qua GATT Write/Indicate mà lại dùng GATT để đọc `SPSM` rồi mở kênh **L2CAP CoC**?
> **Đáp án:** GATT chỉ làm vai trò "quầy lễ tân" để công bố dịch vụ, phiên bản (`1`) và số hiệu kênh `SPSM (0x81)`. L2CAP CoC cung cấp một kênh hướng kết nối mang các gói SDU lên tới 182 byte kèm cơ chế kiểm soát luồng theo tín dụng (*credit-based flow control*), tránh tràn bộ nhớ ở vi điều khiển và tránh phải tự cắt ghép thủ công trên GATT MTU *(HELLA PDF, tr. 34; `radio.c`, `CocTransport.java`)*.

**Câu 2 [Bắt buộc hiểu]:** Trong giao tiếp NFC của mô hình R2, sự khác biệt lớn nhất về **chiều chủ động truyền tin** giữa BLE và NFC là gì? R2 đã xử lý điều này thế nào khi ghép Owner qua NFC?
> **Đáp án:** Với BLE, ứng dụng có thể chủ động gọi `send()` đẩy yêu cầu tới Access ECU bất kỳ lúc nào. Với NFC, đầu đọc (Access ECU) luôn là **Poller** chủ động hỏi, còn điện thoại HCE là **Listener** chỉ được trả lời APDU. Do đó khi ghép Owner qua NFC, R2 dùng lớp `PairMailbox.java`: app gửi khung vào hộp thư nội bộ, còn `reader.c` định kỳ gửi APDU `INS 0x75` để "rút" khung đó đi xử lý và gửi lại phản hồi qua `INS 0x76`.

**Câu 3 [Bắt buộc hiểu]:** Vì sao mô hình AutoKey Lite R2 chọn đầu đọc **PN532 (chế độ HSU)** mà không dùng module **MFRC522** vốn rất rẻ và phổ biến ở các bài tập Arduino?
> **Đáp án:** MFRC522 chỉ chuyên đọc UID/khối nhớ của thẻ MIFARE Classic (ISO 14443-3A) và không hỗ trợ hoàn chỉnh tầng giao vận **ISO-DEP (ISO 14443-4)** để trao đổi APDU với điện thoại Android HCE. Trong khi đó, PN532 hỗ trợ trực tiếp `InListPassiveTarget` kiểm tra bit ISO-DEP (`0x20`), `InDataExchange (0x40)` gửi/nhận APDU, và `Diagnose 0x06` kiểm tra nhấc máy *(docs/KIEM_CHUNG_R2.md; `R2/access/main/pn532.c`)*.

**Câu 4 [Bắt buộc hiểu]:** Nếu trên đường dây CAN nối giữa Access ECU và Body ECU bị thiếu điện trở kết thúc `120 Ω` hoặc quên nối dây `GND` chung, hiện tượng gì sẽ xảy ra trên mô hình LED?
> **Đáp án:** Thiếu điện trở `120 Ω` ở hai đầu bus gây phản xạ tín hiệu ở tốc độ `500 kbit/s`; thiếu `GND` chung làm lệch điện áp common-mode của transceiver `SN65HVD230`. Kết quả là lỗi khung CAN tăng vọt dẫn đến `TWAI_ALERT_TX_FAILED` hoặc `TWAI_ALERT_BUS_OFF` trong `bus.c`, `streak` bị đặt về `0`, và khi bấm mở khóa app sẽ báo lỗi `CAN_NOT_READY` (đèn LED không sáng).

**Câu 5 [Nên hiểu]:** Giải thích ý nghĩa của giá trị Status Word `90 00` và `69 85` ở cuối Response APDU trong `CardProtocol.java` và `reader.c`.
> **Đáp án:** Theo chuẩn ISO 7816-4, hai byte cuối của mọi Response APDU là Status Word (`SW1 SW2`). `90 00` nghĩa là lệnh APDU thực thi thành công (`CardProtocol.OK`); `69 85` nghĩa là điều kiện không thỏa mãn (`CardProtocol.DENIED`), ví dụ điện thoại đang khóa màn hình, sai thứ tự bước, hoặc sai chữ ký xe. Trong `reader.c`, hàm `apdu()` kiểm tra bắt buộc `out[n-2]==0x90 && out[n-1]==0x00`, nếu khác thì hủy giao dịch ngay.

**Câu 6 [Nên hiểu]:** Vì sao cả Access ECU (`m.ss = 1` trong `bus.c`) và Body ECU (`CAN_MCR_NART` trong `bluepill.c`) đều **tắt chế độ tự động phát lại khung CAN**?
> **Đáp án:** CAN mặc định sẽ tự phát lại mãi một khung chưa có ACK cho đến khi gửi được. Với lệnh mở cửa xe (hay bật LED), nếu dây bus bị lỏng đúng lúc bấm nút rồi 10 phút sau mới nối lại, việc tự phát lại khung cũ sẽ khiến cửa tự bật mở ngoài ý muốn vào thời điểm không mong đợi. Tắt auto-retransmit đảm bảo mỗi lệnh chỉ phát đúng một lần trong cửa sổ `300 ms`.

**Câu 7 [Nên hiểu]:** Trong `R2/body/logic.c`, chuyện gì xảy ra nếu Body ECU nhận lại đúng khung CAN `0x100` có `transaction_id` bằng đúng giao dịch ngay trước đó?
> **Đáp án:** Hàm `body_receive()` (dòng 20–22) kiểm tra nếu `tx == b->transaction` và cả 8 byte giống hệt `b->previous`, Body sẽ sao chép nguyên khung `b->response` đã lưu để trả lại mà **không thực thi đổi trạng thái lần hai**; ngược lại nếu cùng `tx` mà nội dung khác (hoặc `tx < b->transaction`), Body âm thầm loại bỏ khung để chống phát lại/giả mạo.

**Câu 8 [Kiến thức mở rộng]:** Trong bài giảng FORVIA HELLA *(tr. 29, 99)*, tại sao điện thoại theo chuẩn CCC có thể chạm NFC mở xe ngay cả khi pin đã cạn không bật được màn hình, còn AutoKey Lite R2 lại không làm được điều này?
> **Đáp án:** Trên điện thoại thương mại đạt chuẩn CCC, khóa số chạy trong chip **Secure Element (eSE)** độc lập có đường nối trực tiếp với bộ điều khiển NFC và được cấp nguồn từ vùng pin dự trữ (*Power Reserve*) hoặc từ trường `13,56 MHz` mà không cần khởi động CPU/màn hình Android. Ngược lại, AutoKey Lite R2 dùng **HCE** (chạy bằng phần mềm trong hệ điều hành Android) và chủ động yêu cầu màn hình mở khóa (`android:requireDeviceUnlock="true"`, `isInteractive()` trong `OwnerCard.java`), nên khi hết pin hoặc tắt màn hình thì HCE không thể phản hồi.
:::
