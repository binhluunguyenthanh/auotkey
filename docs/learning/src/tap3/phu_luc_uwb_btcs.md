# Phụ lục: Nguyên lý UWB, BLE Channel Sounding và Khả năng mở rộng dự án

:::objectives Phụ lục [KIẾN THỨC MỞ RỘNG]
> **Lưu ý phạm vi dự án:** **UWB và BLE Channel Sounding KHÔNG thuộc phạm vi triển khai phần cứng của AutoKey Lite R2** do giới hạn chi phí linh kiện và phần cứng sẵn có (ESP32-S3, Redmi 12). Tuy nhiên, đây là phần kiến thức cực kỳ giá trị trong bài giảng FORVIA HELLA *(PDF tr. 35–40, 67–76; HTML P.43–59)* và thường xuyên được hội đồng bảo vệ hỏi ở phần *"Chống tấn công Relay & Hướng phát triển tương lai"*.

Sau khi đọc phụ lục này, bạn sẽ giải thích rõ được:
1. Nguyên lý đo khoảng cách bằng **Ultra-Wideband (UWB)** — xung 2 ns, công thức **DS-TWR**, bắt **First Path**, lưới thời gian One-to-Many và **5 lớp bảo mật chống Relay** *(Nên hiểu)*.
2. Nguyên lý **Bluetooth Channel Sounding (BTCS — Bluetooth Core 6.0/6.3, CCC v4.1.0 §19.9)** — cách kết hợp **RTT (Mode-1)** và **đo pha PBR (Mode-2)** trên 72 kênh, điểm phát hiện tấn công **NADM**, cải tiến **Inline PCT** và so sánh trung thực với UWB *(Kiến thức mở rộng)*.
3. Nguyên lý **UWB Radar + Machine Learning** (Phát hiện trẻ em bỏ quên CPD, Đá chân mở cốp) và lộ trình mở rộng khả thi cho dự án AutoKey Lite *(Kiến thức mở rộng)*.
:::

---

## PL.1. Tại sao RSSI thất bại và cần đo khoảng cách bảo mật (Secure Ranging)? [BẮT BUỘC HIỂU]

Để mở cửa thụ động (**PEPS** — điện thoại để yên trong túi quần, đi tới cạnh cửa là xe tự mở), xe cần trả lời chính xác câu hỏi: *"Điện thoại thật sự đang ở trong cabin, ngay ngoài cửa (≤ 2 m), hay đang ở cách 20 m trong quán cà phê?"*

Đo khoảng cách bằng cường độ tín hiệu **RSSI** (công thức suy hao `RSSI = P_1m − 10·n·log10(d) + N(0, σ²)` trong bài lab HELLA *PDF tr. 84*) **hoàn toàn không dùng được để bảo mật** vì hai lý do:
1. **Dễ bị tấn công Relay làm giả:** Kẻ tấn công chỉ cần đặt bộ khuếch đại/chuyển tiếp sóng để khiến tín hiệu ở xe "mạnh" dù chủ xe ở rất xa *(HELLA PDF tr. 15, HTML P.45)*.
2. **Nhiễu vật lý rất lớn:** Bàn tay che anten, túi quần, cơ thể người hay thân vỏ kim loại xe làm RSSI nhảy hàng chục dB trong khi khoảng cách không hề thay đổi *(docs/KIEM_CHUNG_R2.md)*.

Vì tốc độ truyền sóng điện từ trong không khí là hằng số vật lý **`c ≈ 3 × 10⁸ m/s ≈ 30 cm mỗi nano-giây (ns)`**, mọi mạch relay chỉ có thể làm tín hiệu **đến muộn hơn (xa hơn)** chứ không bao giờ làm sóng đi nhanh hơn tốc độ ánh sáng! Đó là nền tảng vật lý của cả **UWB** lẫn **BLE Channel Sounding**.

---

## PL.2. Nguyên lý Ultra-Wideband (UWB) trong CCC Digital Key [NÊN HIỂU]

:::concept Ultra-Wideband (UWB) và DS-TWR trong CCC Digital Key (HELLA PDF tr. 35–40, 100–101)
- **Là gì?** Công nghệ vô tuyến xung cực ngắn sử dụng băng thông cực rộng (**`499,2 MHz`**, tức ≥ 500 MHz) trên **kênh 9 (`7987,2 MHz`, bắt buộc trong CCC)** và kênh 5 (`6489,6 MHz`, tùy chọn), với công suất phát siêu nhỏ **`−41,3 dBm/MHz`** nằm dưới ngưỡng nhiễu nền.
- **Tại sao băng thông rộng lại giúp đo khoảng cách chính xác tới `±10 cm`?** UWB không dùng 500 MHz để truyền phim nhanh hơn, mà để **nén mỗi xung vô tuyến xuống siêu hẹp chỉ khoảng `2 ns`**. Sườn xung cực dốc chỉ cắt ngưỡng thu đúng một thời điểm duy nhất, cho phép đo thời gian bay (*Time of Flight — ToF*) chính xác cỡ phần ba nano-giây (~10 cm) và tách rõ tia đi thẳng (**First Path**) khỏi các tia phản xạ dội tường/thân xe (**Echo / Multipath**) *(HELLA PDF tr. 35, 69)*.
- **Vì sao CCC chọn DS-TWR (Double-Sided Two-Way Ranging) thay vì SS-TWR, TDoA hay AoA?** *(HELLA PDF tr. 36–37, 101)*
  - *SS-TWR (2 khung Poll–Response):* Lệch tần số thạch anh đồng hồ giữa điện thoại và xe (dù chỉ `±20 ppm`) nhân với thời gian chờ trả lời gây sai số thẳng tới **vài mét**.
  - *TDoA:* Đòi mọi anchor trên xe đồng bộ chung đồng hồ chính xác cỡ nano-giây (quá phức tạp trên ô tô).
  - *AoA / PDoA:* Đo lệch pha giữa 2 anten chỉ cho **góc/hướng**, không cho **khoảng cách**.
  - **DS-TWR (3 khung Poll → Response → Final — chuẩn CCC):** Mỗi bên tự đo một vòng khứ hồi (`Round A`, `Round B`) và một khoảng chờ (`Reply A`, `Reply B`) bằng chính đồng hồ riêng của mình; sai số lệch đồng hồ **tự triệt tiêu ở bậc nhất**!
:::

:::formula Công thức đo Thời gian bay DS-TWR (HELLA PDF tr. 37)
<math display="block">
  <mrow>
    <msub><mi>T</mi><mtext>of</mtext></msub>
    <mo>=</mo>
    <mfrac>
      <mrow>
        <msub><mi>R</mi><mi>A</mi></msub><mo>·</mo><msub><mi>R</mi><mi>B</mi></msub>
        <mo>−</mo>
        <msub><mi>D</mi><mi>A</mi></msub><mo>·</mo><msub><mi>D</mi><mi>B</mi></msub>
      </mrow>
      <mrow>
        <msub><mi>R</mi><mi>A</mi></msub><mo>+</mo><msub><mi>R</mi><mi>B</mi></msub>
        <mo>+</mo>
        <msub><mi>D</mi><mi>A</mi></msub><mo>+</mo><msub><mi>D</mi><mi>B</mi></msub>
      </mrow>
    </mfrac>
    <mspace width="1.2em"/>
    <mo>⇒</mo>
    <mspace width="1.2em"/>
    <mi>d</mi><mo>=</mo><msub><mi>T</mi><mtext>of</mtext></msub><mo>·</mo><mi>c</mi>
  </mrow>
</math>
<div style="font-size:8.2pt;color:#475569;margin-top:4pt;">
Trong đó: <em>R<sub>A</sub>, R<sub>B</sub></em> là thời gian khứ hồi đo ở điện thoại và anchor xe; <em>D<sub>A</sub>, D<sub>B</sub></em> là thời gian chờ đáp (Reply A, Reply B); <em>c ≈ 29,98 cm/ns</em>.
</div>
:::

- **Lưới thời gian One-to-Many Ranging (HELLA PDF tr. 38–39):** Điện thoại là *Initiator/Controller*, xe là *Responder-device* gồm tối đa **10 UWB anchor** quanh thân xe (thường 6 anchor để định vị đa điểm *trilateration* phân biệt 4 vùng: *Out of range → In range → Outside cửa lái → In cabin*). Thời gian chia lưới `Session → Block (≥ 96 ms) → Round → Slot → Chap (1/3 ms = 400 RSTU)`. Trong một Round, điện thoại phát `Pre-POLL (SP0)` → broadcast 1 `POLL (SP3)` duy nhất → các anchor `R1..R6` lần lượt đáp ở slot riêng không va chạm → điện thoại gửi `Final (SP3)` và `Final_Data (SP0, mã hóa)` mang timestamp.
- **Năm lớp bảo mật UWB chống làm giả khoảng cách (HELLA PDF tr. 40, 101):**
  1. **Khóa nằm trong phần cứng:** Khóa ranging `URSK` dẫn xuất trong Secure Element từ Standard Transaction, chuyển qua kênh bảo mật riêng tới chip UWB (app không thấy).
  2. **Làm mới khóa liên tục:** Đổi khóa dẫn xuất (`dURSK`, `dUDSK`) sau từng block và mẫu mới cho từng khung.
  3. **Xung không đoán trước (`STS — Scrambled Timestamp Sequence`):** Mỗi khung `SP3` mang chuỗi **4096 bit bí mật** mà chỉ hai bên tự tính được → kẻ tấn công không thể phát xung đến sớm giả (*early-commit*).
  4. **Chỉ số STS không bao giờ lặp:** `STS index` khởi đầu ngẫu nhiên và chỉ tăng; chạm `2³¹ − 1` là hủy phiên sinh khóa mới.
  5. **Mã hóa khung dữ liệu:** `Pre-POLL` và timestamp trong `Final_Data` được bảo vệ bằng **AES-CCM\***.

---

## PL.3. Nguyên lý Bluetooth Channel Sounding (BTCS) và So sánh với UWB [KIẾN THỨC MỞ RỘNG]

UWB rất sắc nét nhưng đắt đỏ vì đòi thêm cả chip lẫn 6–10 anten UWB trên xe và chip UWB trên điện thoại. Từ **Bluetooth Core 6.0 (2024)** đến **Core 6.3 (2026)**, Bluetooth SIG đưa ra **Channel Sounding (CS)** — được CCC v4.1.0 đưa vào mục `§19.9` dưới tên **BTCS** — nhằm tận dụng **chính radio BLE đã có sẵn** để đo khoảng cách *(HELLA HTML P.45–58)*.

### PL.3.1. Cơ chế đo kép RTT + PBR và 4 chế độ bước (Mode 0–3)

Channel Sounding hoạt động ngay trên **kết nối ACL BLE đã mã hóa sẵn của Digital Key** (không mở thêm kết nối mới!): **điện thoại luôn là Initiator**, nhiều module BLE quanh xe đóng vai **Reflector**. Phép đo chạy trọn vẹn trong **phần cứng Controller của chip BLE** (Digital Key Framework chỉ cấu hình và nhận kết quả qua *BTCS Ranging Service*), đi qua 4 bước thủ tục (`LL_CS_CAPABILITIES → LL_CS_SEC → LL_CS_CONFIG → LL_CS_REQ/IND`) rồi nhảy ngẫu nhiên qua **72 kênh cách nhau 1 MHz** (`2404–2478 MHz`, bỏ 3 kênh quảng bá 37/38/39 và kênh kề) với tối đa **4 đường anten** (`Max_Ant_Path = 4`):

- **Mode-0 (bắt buộc):** Hiệu chỉnh sai lệch tần số dao động giữa hai radio (cửa sổ `T_FM = 80 µs`), luôn mở đầu mỗi *subevent*.
- **Mode-1 (bắt buộc — `RTT` Round-Trip Time):** Đếm thời gian khứ hồi của gói `CS_SYNC` mang **chuỗi bit ngẫu nhiên**. Chuẩn đòi `2σ + B < 10 ns` (tương đương sai số thô **~1,5 m**), không đủ mịn để phân biệt trong/ngoài cửa kính nhưng **chặn đứng relay và gỡ hiện tượng lặp pha 150 m**.
- **Mode-2 (bắt buộc — `PBR` Phase-Based Ranging):** Phát sóng đơn sắc (*tone*) đổi qua tối đa 4 đường anten và đo độ lệch pha `φ` trên 72 tần số khác nhau. Càng xa, đồ thị pha theo tần số càng dốc:

:::formula Công thức đo khoảng cách theo độ dốc pha PBR (Bluetooth Core v6.3 · HELLA HTML P.47–48)
<math display="block">
  <mrow>
    <mi>φ</mi><mo>(</mo><mi>f</mi><mo>)</mo><mo>=</mo><mo>−</mo><mfrac><mrow><mn>4</mn><mi>π</mi><mo>·</mo><mi>f</mi><mo>·</mo><mi>x</mi></mrow><mi>c</mi></mfrac>
    <mspace width="1.2em"/>
    <mo>⇒</mo>
    <mspace width="1.2em"/>
    <mi>x</mi><mo>=</mo><mo>−</mo><mfrac><mrow><mi>d</mi><mi>φ</mi></mrow><mrow><mi>d</mi><mi>f</mi></mrow></mfrac><mo>·</mo><mfrac><mi>c</mi><mrow><mn>4</mn><mi>π</mi></mrow></mfrac>
  </mrow>
</math>
<div style="font-size:8.2pt;color:#475569;margin-top:4pt;">
Với bước nhảy tần 1 MHz, pha lặp lại sau mỗi <strong>150 m</strong> (không rõ "vòng thứ mấy") nên cần <strong>Mode-1 (RTT)</strong> chốt vùng và chống giả mạo pha!
</div>
:::

- **Mode-3 (tùy chọn):** Ghép cả RTT và đo pha PBR trong cùng một bước (chiều về đảo thứ tự `tone → SYNC`).
- **Ba lớp bảo mật của BTCS (HELLA HTML P.53):** (1) Vật lý RTT (relay chỉ thêm trễ); (2) Bộ sinh số ngẫu nhiên **CS DRBG** chọn ngẫu nhiên thứ tự kênh, access address, vị trí marker và thứ tự anten; (3) Điểm phát hiện tấn công **NADM** (*Normalized Attack Detector Metric*, chấm từ `0x00` rất khó tấn công đến `0x06` gần như chắc chắn tấn công).
- **Cải tiến Inline PCT ở BLE 6.3 (HELLA HTML P.57):** Ở BLE 6.0, xe phải gửi ~1,15 KiB dữ liệu pha (PCT) qua GATT sau mỗi lần đo (mô hình tốn ~200 ms/anchor). Ở BLE 6.3, chip xe (reflector) tự xoay bù lệch pha dao động nội ngay trong khe `T_IP2` lúc phát tone → bỏ hẳn bước truyền PCT qua GATT, giảm mô hình độ trễ xuống ~82 ms/anchor!

<figure class="diagram">
<svg viewBox="0 0 760 220" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <!-- Left: UWB DS-TWR -->
  <rect x="8" y="8" width="364" height="204" rx="8" fill="#f0fdf4" stroke="#16a34a" stroke-width="1.2"/>
  <rect x="8" y="8" width="364" height="25" rx="8" fill="#15803d"/>
  <text x="190" y="24" text-anchor="middle" fill="#fff" font-size="8.8" font-weight="700">1. UWB DS-TWR (KÊNH 9 · 499,2 MHz · ±10 CM)</text>

  <rect x="24" y="42" width="110" height="24" rx="4" fill="#0f2942"/><text x="79" y="57" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">Phone (Initiator)</text>
  <rect x="244" y="42" width="112" height="24" rx="4" fill="#166534"/><text x="300" y="57" text-anchor="middle" fill="#fff" font-size="7.8" font-weight="700">Anchor Xe (≤10)</text>
  <line x1="79" y1="66" x2="79" y2="146" stroke="#64748b" stroke-dasharray="3,2"/>
  <line x1="300" y1="66" x2="300" y2="146" stroke="#64748b" stroke-dasharray="3,2"/>

  <line x1="79" y1="78" x2="296" y2="90" stroke="#15803d" stroke-width="1.6"/>
  <text x="190" y="79" text-anchor="middle" fill="#14532d" font-size="7.5" font-weight="700">① POLL (SP3 · STS 4096-bit)</text>
  <line x1="300" y1="104" x2="83" y2="116" stroke="#0d9488" stroke-width="1.6"/>
  <text x="190" y="106" text-anchor="middle" fill="#0f766e" font-size="7.5" font-weight="700">② RESPONSE (SP3 · slot riêng)</text>
  <line x1="79" y1="130" x2="296" y2="142" stroke="#15803d" stroke-width="1.6"/>
  <text x="190" y="131" text-anchor="middle" fill="#14532d" font-size="7.5" font-weight="700">③ FINAL + Final_Data (timestamp AES-CCM*)</text>

  <text x="48" y="102" text-anchor="middle" fill="#1e3a8a" font-size="7.2" font-weight="700">Round A</text>
  <text x="334" y="100" text-anchor="middle" fill="#b45309" font-size="7.2" font-weight="700">Reply B</text>
  <text x="48" y="128" text-anchor="middle" fill="#b45309" font-size="7.2" font-weight="700">Reply A</text>
  <text x="334" y="128" text-anchor="middle" fill="#1e3a8a" font-size="7.2" font-weight="700">Round B</text>

  <rect x="20" y="156" width="340" height="46" rx="5" fill="#ffffff" stroke="#86efac"/>
  <text x="30" y="172" fill="#14532d" font-size="7.6" font-weight="700">Ưu thế vật lý của UWB (băng thông 499,2 MHz):</text>
  <text x="30" y="185" fill="#334155" font-size="7.3">• Độ phân giải đa đường c/(2B) ≈ <tspan font-weight="700">0,30 m</tspan> → dễ tách First Path khỏi Echo.</text>
  <text x="30" y="196" fill="#334155" font-size="7.3">• Chuẩn CCC v4.1.0 chọn UWB làm cơ chế secure ranging chính thức.</text>

  <!-- Right: BLE Channel Sounding -->
  <rect x="386" y="8" width="366" height="204" rx="8" fill="#eff6ff" stroke="#2563eb" stroke-width="1.2"/>
  <rect x="386" y="8" width="366" height="25" rx="8" fill="#1d4ed8"/>
  <text x="569" y="24" text-anchor="middle" fill="#fff" font-size="8.8" font-weight="700">2. BLE CHANNEL SOUNDING (72 KÊNH · ~74 MHz)</text>

  <!-- Phase slope plot -->
  <rect x="404" y="42" width="332" height="104" rx="5" fill="#ffffff" stroke="#93c5fd"/>
  <line x1="436" y1="54" x2="436" y2="132" stroke="#475569" stroke-width="1.1"/>
  <line x1="436" y1="54" x2="720" y2="54" stroke="#475569" stroke-width="1.1"/>
  <text x="578" y="49" text-anchor="middle" fill="#475569" font-size="7">Tần số nhảy kênh CS: 2404 → 2478 MHz (72 kênh × 1 MHz)</text>
  <text x="419" y="96" text-anchor="middle" fill="#475569" font-size="7" transform="rotate(-90 419 96)">Pha φ (rad)</text>
  <!-- 1.5m line (gentler slope) -->
  <line x1="440" y1="56" x2="714" y2="82" stroke="#0d9488" stroke-width="2"/>
  <text x="655" y="72" fill="#0f766e" font-size="7.4" font-weight="700">d = 1,5 m (Δφ ≈ −4,7 rad)</text>
  <!-- 4m line (steeper slope) -->
  <line x1="440" y1="56" x2="714" y2="124" stroke="#dc2626" stroke-width="2"/>
  <text x="615" y="128" fill="#b91c1c" font-size="7.4" font-weight="700">d = 4,0 m (Δφ ≈ −12,4 rad)</text>

  <rect x="404" y="156" width="332" height="46" rx="5" fill="#ffffff" stroke="#93c5fd"/>
  <text x="414" y="172" fill="#1e3a8a" font-size="7.6" font-weight="700">Thách thức &amp; Vị thế của BTCS trong CCC v4.1.0:</text>
  <text x="414" y="185" fill="#334155" font-size="7.3">• Băng thông hẹp hơn ~7× → c/(2B) ≈ <tspan font-weight="700">2,03 m</tspan> (nhạy đa đường hơn).</text>
  <text x="414" y="196" fill="#334155" font-size="7.3">• Kết hợp Mode-1 RTT + CS DRBG + NADM; CCC xếp là <tspan font-weight="700">tùy chọn (MAY)</tspan>.</text>
</svg>
<figcaption>Hình PL.1: Đối chiếu trực quan nguyên lý UWB DS-TWR (trái) và BLE Channel Sounding PBR/RTT (phải) theo bài giảng FORVIA HELLA.</figcaption>
</figure>

### PL.3.2. Bảng so sánh tóm tắt BLE Channel Sounding vs. UWB *(HELLA HTML P.55–58)*

| Tiêu chí | BLE Channel Sounding (BTCS) | UWB (CCC Digital Key) |
|---|---|---|
| **Băng tần & Băng thông đo** | `2,4 GHz`, ghép ~`74 MHz` qua nhảy 72 kênh 1 MHz | Kênh 9 (`7987,2 MHz`), **`499,2 MHz`** trong một xung |
| **Độ phân giải đa đường (`c/2B`)** | **~2,03 m** (phụ thuộc nhiều vào thuật toán & nhiều reflector) | **~0,30 m** (xung 2 ns dễ tách First Path khỏi đường dội) |
| **Chi phí phần cứng** | Thấp hơn — tái sử dụng radio BLE (bắt buộc chip **Core 6.0+**) | Cao hơn — thêm chip + anten UWB ở cả xe và điện thoại |
| **Cơ chế chống giả mạo** | RTT (Mode-1) + chuỗi ngẫu nhiên CS DRBG + điểm **NADM** | **STS** 4096-bit mã hóa + chỉ số không lặp + **AES-CCM\*** |
| **Vị trí trong CCC v4.1.0** | **Tùy chọn (`MAY support`)** — hỗ trợ cải thiện hệ thống | **Cơ chế secure ranging chính thức** được đặc tả đầy đủ |

---

## PL.4. Mở rộng SDV: UWB Radar & Machine Learning và Lộ trình phát triển AutoKey Lite [KIẾN THỨC MỞ RỘNG]

### PL.4.1. Một chip UWB, hai nhiệm vụ: CPD và Đá chân mở cốp *(HELLA PDF tr. 70–76, 107–109)*

Trên xe định nghĩa bằng phần mềm (*Software-Defined Vehicle — SDV*), giữa các phiên Digital Key ranging, chính chip UWB đó chuyển sang **chế độ Radar phản xạ (*reflective mode*)** — phát khung rút gọn chỉ có SYNC và tự lắng nghe tiếng vọng (*echo / CIR*) từ môi trường để đo khoảng cách (~30 cm), vận tốc Doppler (nhịp thở) và góc (với 2 anten):
- **Phát hiện trẻ em bị bỏ quên (Child Presence Detection — CPD):** Euro NCAP từ 2025 chấm `0 điểm` cho cảm biến gián tiếp (cửa/ghế) và yêu cầu cảm nhận trực tiếp dấu hiệu sống xuyên chăn/ghế trẻ em trong tối đa `15 s` sau khi khóa xe, phát hiện được nhịp thở chậm nhất của trẻ 6 tuổi (`18 lần/phút` = 1 hơi mỗi `3,3 s` → dùng cửa sổ đo `256 frame = 12,8 s`). Vì **bỏ sót trẻ nhỏ là thảm họa**, mô hình ML phải được tối ưu tuyệt đối theo **Recall** (*không chắc thì cảnh báo*).
- **Đá chân mở cốp (Kick Sensor):** Chỉ bật radar khi UWB ranging xác nhận có Digital Key hợp lệ ngay sau xe; lọc bằng ngưỡng rẻ trước rồi kiểm quỹ đạo đi ra–rút về trên cùng hướng (loại người đi ngang, mèo, bóng lăn). Vì cốp nặng tự mở nhầm nguy hiểm hơn việc đá thêm 1 lần, mô hình tối ưu theo **Precision** (*không chắc thì không mở*).
- **Nguyên tắc an toàn sắt đá của ML trên ô tô *(HELLA PDF tr. 72–73)*:** *"ML chỉ đưa bằng chứng, quy tắc cố định mới quyết định!"* Mô hình định vị ML chỉ được phép **loại bỏ kết quả nhiễu hoặc nới rộng độ bất định**, **TUYỆT ĐỐI KHÔNG BAO GIỜ được rút ngắn khoảng cách đo hay bỏ qua lỗi mật mã** (vì sẽ mở cửa cho tấn công Relay quay lại!).

### PL.4.2. Khả năng mở rộng thực tế cho dự án AutoKey Lite sau phiên bản R2

Đánh giá trung thực phần cứng hiện có của nhóm *(docs/KIEM_CHUNG_R2.md)*:
- **ESP32-S3** chỉ tích hợp Bluetooth LE thế hệ 5 — bộ điều khiển phần cứng **không hỗ trợ Bluetooth Channel Sounding**.
- **Redmi 12** bản toàn cầu công bố Bluetooth 5.3 (NFC tùy thị trường) — cũng **không có bộ điều khiển BTCS 6.0 hay chip UWB**. Vì phép đo nằm trọn trong Controller phần cứng, việc nâng cấp Android hay chạy được L2CAP CoC **không thể tạo ra BTCS/UWB bằng phần mềm**.

Do đó, lộ trình phát triển hợp lý cho các đồ án kế thừa AutoKey Lite gồm 4 nấc rõ ràng:
1. **Giai đoạn 1 (Nghiệm thu trọn vẹn R2 trên bàn thật):** Bổ sung module **PN532 HSU**, đo thời gian trao đổi APDU thực, kiểm chứng tắt Bluetooth thực trên Redmi 12, đọc mức bảo vệ Keystore thật (`TEE`/`StrongBox`), và kiểm chứng toàn bộ 6 bước demo LED `PC13`.
2. **Giai đoạn 2 (Mở rộng giao thức trên phần cứng R2 sẵn có):** Bổ sung **Fast Transaction** (dùng bí mật chung từ Standard Transaction cho lần chạm thứ hai nhanh hơn), **Check Presence**, và mô phỏng chính sách **Grace Period** cho trạng thái `In termination` trên OEM Server.
3. **Giai đoạn 3 (Bổ sung định vị chi phí thấp bằng BLE Channel Sounding):** Thay bộ điều khiển BLE bằng SoC hỗ trợ **Bluetooth Core 6.0+ Channel Sounding** (ví dụ dòng Nordic nRF54L / TI CC27xx) kết hợp smartphone hỗ trợ BTCS và **Android Ranging API**, đo thực nghiệm độ lệch khoảng cách trong các tư thế cầm/che máy trước khi bật tính năng mở khóa theo vùng.
4. **Giai đoạn 4 (Tiến gần công nghiệp bằng UWB & Secure Element rời):** Bổ sung module UWB (ví dụ Qorvo DW3000 / NXP SR150) thực nghiệm DS-TWR, và gắn chip Secure Element ô tô (như **ST STSAFE-VJ100-CCC** được nhắc trong tài liệu HELLA *PDF tr. 82*) vào Access ECU để đưa toàn bộ khóa riêng xe ra khỏi Flash NVS vào phần cứng chống can thiệp chuyên dụng.

---

## PL.5. Câu hỏi tự kiểm tra Phụ lục

:::qa Bộ 5 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Tại sao trong AutoKey Lite R2, nhóm không sử dụng cường độ tín hiệu BLE (**RSSI**) để làm tính năng "đi lại gần tự động mở khóa LED (PEPS)"?
> **Đáp án:** Vì RSSI vừa kém ổn định (bàn tay che, hướng anten hay kim loại làm đổi mạnh chỉ số dù đứng yên), vừa hoàn toàn bị đánh lừa bởi **tấn công Relay** (kẻ tấn công chỉ cần khuếch đại và chuyển tiếp sóng để làm giả khoảng cách gần). Thiếu UWB hoặc BTCS, R2 chủ động chọn RKE bấm nút kèm xác thực màn hình và chạm NFC vật lý để đảm bảo trung thực về mặt an ninh *(HELLA PDF tr. 15, 33; docs/KIEM_CHUNG_R2.md)*.

**Câu 2 [Nên hiểu]:** Vì sao UWB chọn **DS-TWR (3 khung)** thay vì **SS-TWR (2 khung)**, và việc bắt đúng **First Path** quan trọng thế nào?
> **Đáp án:** Trong SS-TWR, sai lệch tần số thạch anh (±20 ppm) giữa hai đồng hồ rơi thẳng vào khoảng cách gây sai tới vài mét; DS-TWR thêm khung thứ 3 để triệt tiêu sai số đồng hồ ở bậc nhất. Bắt đúng **First Path** (đỉnh đến đầu tiên thay vì đỉnh phản xạ mạnh nhất khi bị cơ thể che) là ranh giới giữa sai số `±10 cm` và `±1 m`, đồng thời kết hợp STS 4096-bit để chặn giả mạo thời điểm đến sớm *(HELLA PDF tr. 36–37, 69)*.

**Câu 3 [Kiến thức mở rộng]:** Trong BLE Channel Sounding, tại sao phải kết hợp cả **Mode-1 (RTT)** lẫn **Mode-2 (PBR)** mà không dùng mỗi PBR vốn cho độ phân giải mịn hơn?
> **Đáp án:** Với bước tần số 1 MHz, pha PBR bị lặp lại sau mỗi `150 m` nên chỉ biết "phần lẻ của vòng" mà không biết đang ở vòng nào; hơn nữa chuẩn đã chỉ ra các tấn công pha mẫu (*early-commit*, biên độ/DFT). Mode-1 (RTT mang chuỗi ngẫu nhiên) kết hợp điểm phát hiện tấn công **NADM** giúp chốt vùng khoảng cách và chặn tấn công relay *(HELLA HTML P.47, 53)*.

**Câu 4 [Bắt buộc hiểu]:** Có thể nâng cấp firmware trên **ESP32-S3** hiện tại của nhóm để chạy **Bluetooth Channel Sounding** không? Tại sao?
> **Đáp án:** Không thể. Phép đo pha và thời gian nano-giây của Channel Sounding nằm hoàn toàn trong **phần cứng Controller của chip BLE (yêu cầu Bluetooth Core 6.0+)**. ESP32-S3 chỉ có bộ điều khiển Bluetooth LE 5 không hỗ trợ Channel Sounding, nên phần mềm ở lớp Host không thể bù được *(HELLA HTML P.50; docs/KIEM_CHUNG_R2.md)*.

**Câu 5 [Kiến thức mở rộng]:** Giải thích vì sao trên cùng một phần cứng UWB Radar, tính năng **Phát hiện trẻ em (CPD)** được tối ưu theo **Recall**, còn **Đá chân mở cốp** lại tối ưu theo **Precision**?
> **Đáp án:** Với CPD, cái giá của việc **bỏ sót** là sinh mạng trẻ em bị bỏ lại trong xe nóng → ưu tiên tuyệt đối **Recall** (không chắc thì cảnh báo). Ngược lại, với đá chân mở cốp, cái giá của **báo nhầm** là cốp nặng tự bật mở vào người qua đường, trong khi bỏ sót chỉ khiến chủ xe đá thêm 1 lần → ưu tiên **Precision** (không chắc thì không mở) *(HELLA PDF tr. 72)*.
:::
