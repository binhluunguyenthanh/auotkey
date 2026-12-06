# Chương 6: Use — RKE, PEPS, Giao dịch NFC và Phản hồi từ Body ECU

:::objectives Chương 6
Sau khi hoàn thành chương này, bạn sẽ nắm vững toàn bộ cơ chế hoạt động hằng ngày của Digital Key (chạy **hoàn toàn ngoại tuyến**, không cần OEM Server):
1. Phân biệt rõ **RKE (Remote Keyless Entry)**, **PEPS (Passive Entry Passive Start)**, thao tác rảnh tay (**Hands-free**), chính sách xác thực người dùng (**Explicit / Implicit**) và dự đoán tiếp cận (**Device Ranging Intent**) theo bài giảng FORVIA HELLA *(PDF tr. 59–66)* *(Bắt buộc hiểu)*.
2. Phân biệt 3 loại giao dịch chuẩn CCC: **Standard Transaction**, **Fast Transaction** và **Check Presence**, cùng ý nghĩa các bước `AUTH0`, `AUTH1`, `EXCHANGE` và bảng `Purpose Code` *(Bắt buộc hiểu)*.
3. Lần theo chính xác từng thông điệp của một lệnh **BLE RKE (`BEGIN → PROOF → CAN → POLL`)** và một cú chạm **NFC Standard Transaction (`SELECT → AUTH0 → [0x74] → AUTH1 → CAN → EXCHANGE`)** trong AutoKey Lite R2 *(Bắt buộc hiểu)*.
4. Hiểu thứ tự kiểm quyền trong `Access.policy()`, cơ chế liên động trên `Body ECU` (`logic.c`), tra cứu biên nhận chạm `ACT.TAP_RESULT`, và tách bạch hai mã lỗi `CAN_NOT_READY` với `UNKNOWN` trên mô hình LED *(Bắt buộc hiểu)*.
:::

---

## 6.1. RKE, PEPS và Chính sách xác thực người dùng theo FORVIA HELLA [BẮT BUỘC HIỂU]

Khi chìa khóa số đã được ghép đôi và kích hoạt, người lái sử dụng xe mỗi ngày qua **ba phương thức tương tác** *(HELLA PDF tr. 59–66, 105–107)*:

| Tiêu chí | RKE (Từ xa chủ động) | PEPS (Thụ động rảnh tay) | Hands-free (Cử chỉ tại xe) |
|---|---|---|---|
| **Người lái làm gì?** | Mở app và **chạm nút** (Khóa, Mở, Khởi động từ xa) | **Không làm gì:** để điện thoại trong túi, đi tới kéo tay nắm / bấm nút Start | Thực hiện cử chỉ tại xe (ví dụ **đá chân mở cốp**) |
| **Phạm vi** | Bất kỳ đâu trong tầm **BLE (10–30 m)** | Ngay cạnh cửa hoặc bên trong cabin xe | Ngay vùng cản sau xe |
| **Điều kiện quyết định** | Người dùng xác thực (khuôn mặt/PIN) + **ký challenge** của xe | **UWB secure ranging** xác nhận điện thoại ở đúng vùng (ngoài cửa / trong cabin) | **UWB** xác định điện thoại tại đuôi xe + radar xác nhận cú đá |
| **Triển khai trong R2** | **Có** (nút Mở khóa / Khóa lại / Thử START qua BLE CoC) | **Không** (không có phần cứng UWB) | **Không** (chỉ giới thiệu nguyên lý ở Phụ lục) |

### 6.1.1. Ba kiểu thao tác RKE và Chính sách xác thực trên điện thoại [NÊN HIỂU]

Theo slide HELLA *(PDF tr. 61–62, 106)*:
- **Ba kiểu thao tác RKE:** (1) **One tap** (khóa, mở khóa, còi báo động — một request có chữ ký là xong); (2) **Held** (đóng/mở kính, cửa sổ trời, cốp — điện thoại liên tục gửi xác nhận khi người dùng còn giữ ngón tay, thả tay hoặc mất sóng là xe **tự dừng ngay** để chống kẹt); (3) **Hands-free** (cùng khung lệnh nhưng bỏ lời nhắc xác thực vì UWB đã xác minh chủ ở ngay đó).
- **Xác thực người dùng (do điện thoại thực thi, KHÔNG phải xe):**
  - **Explicit (tường minh — mặc định cho RKE):** Người lái chọn đúng hành động trước (ví dụ bấm *Mở khóa*), sau đó điện thoại mới đòi khuôn mặt/vân tay/PIN rồi mới ký challenge.
  - **Implicit (ngầm định — comfort):** Một lần mở khóa màn hình điện thoại có hiệu lực cho nhiều thao tác trong tối đa 5 phút, nhưng **tuyệt đối không áp dụng** cho thao tác nhạy cảm như chia sẻ chìa khóa.
  - **Năm mức chính sách trên điện thoại:** `Off` (mặc định chìa mới) → `Access` → `Access + Lock` → `Engine` → `Always` (an toàn nhất, nhưng khi pin quá yếu không hiện hộp thoại thì chìa có thể không dùng được). Mỗi người tự chọn cho máy mình; chủ xe không thể ép chính sách máy bạn bè.
- **Cách áp dụng trong AutoKey Lite R2 (`DigitalKey.java` + `OwnerCard.java`):**
  - Với **BLE RKE:** R2 áp dụng cơ chế **Explicit chặt chẽ** — mọi thao tác nhạy cảm (`unlock`, `lock`, `start`, `clock`, `pair`, `invite`, `deliver`, `revoke`, `syncLoss`) đều gọi `DigitalKey.approve(reason)` hiển thị màn hình xác thực thiết bị Android (`createConfirmDeviceCredentialIntent`). Khi thành công, cờ `approvedUntil` có hiệu lực trong `30 giây` nhưng bị **xóa ngay về `0` sau đúng 1 lần gọi `DigitalKey.sign()`** (`DigitalKey.java` dòng 50) — không thể dùng 1 lần xác thực để ký lén nhiều lệnh!
  - Với **NFC chạm mở:** R2 áp dụng kiểm tra khóa màn hình bắt buộc (`android:requireDeviceUnlock="true"` trong `owner_card.xml` + `isDeviceSecure() && !isDeviceLocked() && isInteractive()` trong `OwnerCard.java`).

### 6.1.2. Nguyên lý PEPS, Dự đoán tiếp cận và Khởi động động cơ trong chuẩn CCC [KIẾN THỨC MỞ RỘNG]

Trong xe thương mại đạt chuẩn CCC Release 3/4 *(HELLA PDF tr. 63–66, 106–107)*:
1. **Chuỗi PEPS 6 bước:** Xe quảng bá BLE mỗi `42,5 ms` → Điện thoại trong túi tự kết nối lại (`Reconnect`) → Đồng bộ đồng hồ UWB qua BLE (`Clock sync`) → Dẫn xuất khóa ranging `URSK` từ Standard Transaction (`Ranging key`) → Chạy **UWB ranging vài lần mỗi giây** xác định vùng → Nếu ở cửa lái thì mở khóa; nếu vào trong cabin mới cho phép bấm Start.
2. **Dự đoán tiếp cận (`Device Ranging Intent`):** Vì bật UWB liên tục sẽ cạn ắc-quy xe đang đỗ, điện thoại tự dự đoán chủ sắp đi tới trước **2 đến 20 giây** rồi gửi mức tin cậy (`Thấp >90% phát hiện`, `Trung bình <75% báo nhầm`, `Cao <50% báo nhầm`). Thiết kế cố tình "dễ dãi" (*permissive on purpose*) vì **intent không bao giờ tự mở khóa** — nó chỉ đánh thức UWB đo khoảng cách thật!
3. **Khởi động động cơ (`Engine Start: Two proofs, short window`):** Yêu cầu đồng thời **2 bằng chứng**: (a) một **Standard Transaction** hoàn chỉnh mang *immobiliser token*, **VÀ** (b) **UWB ranging** xác nhận điện thoại đang nằm **bên trong cabin**. Quyền khởi động chỉ mở trong một **cửa sổ thời gian ngắn** (hãng có thể dùng ranging key riêng ~30 giây).

---

## 6.2. Standard Transaction, Fast Transaction và Check Presence [BẮT BUỘC HIỂU]

:::concept Ba loại Transaction trong CCC Digital Key (HELLA PDF tr. 60, 105)
- **Là gì?** Đằng sau mỗi lần mở khóa, khóa cửa hay khởi động là một phiên giao dịch mật mã giữa xe và điện thoại gồm 3 dạng:
  1. **Standard Transaction (Giao dịch đầy đủ — thao tác đầu tiên của phiên):** Thực hiện **xác thực hai chiều đầy đủ** bằng cặp khóa tạm ECDH mới mỗi lần (`AUTH0`), chữ ký hai phía chứng minh cả xe lẫn chìa khóa (`AUTH1`), và trao đổi dữ liệu bảo mật (`EXCHANGE`). Để lại một bí mật chung cho phiên. Không thể phát lại và chống theo dõi danh tính.
  2. **Fast Transaction (Giao dịch nhanh — các thao tác nối tiếp ngay sau đó):** Tái sử dụng bí mật chung vừa tạo từ Standard Transaction để gửi một **cryptogram ngắn** (MAC/mã đối xứng), bỏ qua phép ký bất đối xứng chậm chạp để phản hồi tức thì. Bắt buộc hỗ trợ trên điện thoại CCC.
  3. **Check Presence (Kiểm tra hiện diện):** Cùng khung cơ bản nhưng chỉ hỏi *"Có chìa khóa hợp lệ ở gần không?"* — không cần chữ ký thiết bị và không đòi xác thực người dùng.
- **Purpose Code trong `AUTH0` (chuẩn CCC — HELLA tr. 60):** `01` = mở khóa, `02` = khóa, `03` = khởi động động cơ, `10` = thiết lập ranging key, `11` = lần tiếp cận đầu tiên (*first new key transaction*).
- **Tại sao cần `AUTH0 → AUTH1 → EXCHANGE` tách 3 bước?**
  - `AUTH0`: Thỏa thuận mục đích và sinh **khóa phiên tạm ECDH** trước để mã hóa mọi thông tin nhạy cảm ở hai bước sau.
  - `AUTH1`: Xác thực lẫn nhau **trong kênh đã mã hóa** — **xe ký trước để điện thoại tin đúng xe thật**, rồi điện thoại mới gửi chữ ký danh tính (và grant Friend nếu có) để tránh lộ danh tính cho đầu đọc giả mạo!
  - `EXCHANGE`: Truyền dữ liệu ứng dụng (immobiliser token ở xe thật; **biên nhận kết quả Body đã ký** ở AutoKey Lite R2) qua kênh đã bảo vệ.
- **Áp dụng trong AutoKey Lite R2:** R2 triển khai hoàn chỉnh **mô hình Standard Transaction** (profile lab, dùng `INS 0x70/0x71/0x72/0x74` trên NFC và tương đương `BEGIN/PROOF/POLL` trên kênh BLE CoC đã mã hóa AES-CCM). **R2 chưa triển khai `Fast Transaction` và `Check Presence`.**
- **Nếu bỏ qua chữ ký của xe trước khi điện thoại ký (`AUTH1` một chiều)?** Một đầu đọc giả mạo có thể chạm lén vào điện thoại để ép điện thoại tiết lộ danh tính hoặc thu thập bằng chứng ký mà người dùng không hề ở cạnh xe thật.
:::

---

## 6.3. Luồng Use qua BLE (RKE) và phản hồi từ Body ECU trong R2 [BẮT BUỘC HIỂU]

Hãy lần theo chính xác **một lần bấm nút "Mở khóa"** trên ứng dụng Android AutoKey Lite R2 (`actions.unlock` → `run(ACT.UNLOCK)` trong `R2/mobile/ui.mjs` → `command()` trong `R2/core/phone.mjs`):

1. **Bước 0 — Xác thực chủ máy (`DigitalKey.approve`):** Android hiện hộp thoại khóa màn hình *"Mở khóa LED"*. Chỉ khi người dùng xác nhận, `approvedUntil` mới mở quyền ký duy nhất 1 lần.
2. **Bước 1 — Trình giấy quyền nếu là Friend (`OP.PRESENT = 5`):** Nếu là Friend (có `grant`), điện thoại tự kiểm khớp `g.key === identity.pub && g.car === id(car)` rồi gửi `172 byte` (`payload 108 B || sig_owner 64 B`) lên Access. Access xác minh chữ ký của `state.owner` và kiểm `grant.car === id(car)` rồi tạm giữ `s.grant` trên phiên hiện tại. *(Nếu là Owner thì bỏ qua bước này, `grantId = 16 byte 0x00`.)*
3. **Bước 2 — Khởi tạo giao dịch và nhận thử thách từ xe (`OP.BEGIN = 6`):**
   - Điện thoại tạo gói `begin = hello(ACT.UNLOCK, grantId)` dài `33 byte`: `[action=2 (1 B)] || [grantId (16 B)] || [phoneNonce (16 B ngẫu nhiên)]`.
   - Access ECU sinh `carNonce = random(16)`, tạo **bản ghi giao dịch duy nhất** (`wire.mjs` dòng 78):
     `tx = "AKL2/BLE/" || id(car) (16 B) || begin (33 B) || carNonce (16 B)`
   - Đặt hạn trả lời thử thách `s.deadline = now + 15000 ms`, rồi ký **`sig_car = sign(ecuKey, signedData('car', tx))`**. Trả `80 byte` (`carNonce || sig_car`).
4. **Bước 3 — Xác minh xe và ký hành động (`OP.PROOF = 7`):**
   - Điện thoại tự dựng lại đúng chuỗi `tx`, gọi `verify(carPub, signedData('car', tx), sig_car)` kiểm tra đúng xe đã ghim! Nếu sai → báo **`WRONG_CAR`** và dừng ngay.
   - Đúng xe → gọi `AndroidKeyStore` ký **`proof = sign(deviceKey, signedData('phone', tx))`** (64 byte). Lưu ý: vì `action` nằm trong `begin` nằm trong `tx`, nếu kẻ tấn công đổi `UNLOCK` thành `START` thì chữ ký sẽ sai ngay!
5. **Bước 4 — Access kiểm chữ ký, kiểm quyền và gửi CAN (`access.mjs` dòng 176–228):**
   - Đánh dấu `s.used = true` ngay lập tức (mỗi challenge chỉ được dùng đúng **1 lần**, chống gửi lại `PROOF` → `STALE_REQUEST`).
   - Kiểm `verify(s.public, signedData('phone', s.tx), proof)` — sai → lập tức `disconnect(link)` và ném `INVALID_PROOF`.
   - Kiểm `active(link)`, hạn `15 s`, và `!state.awaitTracking`.
   - Chạy **`Access.policy(s.authority, action)`** (kiểm thu hồi → đồng hồ → chưa tới hạn → hết hạn → phạm vi bitmask `mask & action`).
   - Nếu `RC.OK`: nếu là Friend lần đầu xác thực, ghi bền `grant.id` vào `state.seen` (để sau này chứng minh First Use). Kiểm tra `this.bus` đang rảnh (nếu đang bận giao dịch khác → trả `RC.BUSY = 9`), sau đó gọi **`bus_submit(token, action, role)`** (`bus.c`) với hạn chờ **`300 ms`**.
   - Nếu `bus_submit()` trả `false` (CAN chưa có 3 heartbeat liên tiếp hoặc bus lỗi) → kết thúc ngay với **`RC.CAN_NOT_READY (6)`** (khẳng định **chưa có khung CAN nào được gửi**!). Ngược lại trả **`RC.PENDING (8)`** đã ký.
6. **Bước 5 — Body ECU đổi LED `PC13` và Access trả biên nhận (`OP.POLL = 8`):**
   - Body ECU (`body/logic.c`, `bluepill.c`) nhận khung `0x100`, kiểm tra `ready`, `generation`, `tx > previous`, bật đèn LED `PC13` (`state = 1`) và trả khung `0x101` (`result = 0 [OK]` hoặc `1 [ALREADY]`, `state = 1`).
   - `bus.c` nhận `0x101`, gọi `Access.bodyResult(token, code, state)` trong hạn `300 ms` lưu vào `s.result`.
   - Điện thoại hỏi `OP.POLL(nonce)` (tối đa 12 lần, cách nhau 80 ms) nhận gói `66 byte`: `[code, state] || sign(ecuKey, signedData('result', tx, [code, state]))`. Điện thoại kiểm chữ ký xe: khớp `OK` → hiển thị **`OK · <request> · LED mở`**!
   - **Nếu phản hồi CAN bị mất giữa đường sau khi đã gửi `0x100`:** Sau `300 ms`, `Access.tick()` gọi `completeBus(RC.UNKNOWN, 0)` ký trả **`UNKNOWN (7)`** (hoặc nếu rớt sóng BLE trong vòng `try/catch` của `phone.mjs` dòng 66 cũng trả `RC.UNKNOWN`) — báo trung thực cho người dùng rằng **đèn LED có thể đã đổi trạng thái nhưng điện thoại chưa nhận được xác nhận cuối cùng!**

<figure class="diagram">
<svg viewBox="0 0 760 306" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="u6-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="u6-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
    <marker id="u6-t" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#15803d"/></marker>
  </defs>

  <!-- Actors -->
  <rect x="18" y="8" width="186" height="34" rx="5" fill="#0f2942"/>
  <text x="111" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Điện thoại (Owner/Friend)</text>
  <text x="111" y="35" text-anchor="middle" fill="#7dd3fc" font-size="7.3">phone.mjs · AndroidKeyStore</text>

  <rect x="286" y="8" width="194" height="34" rx="5" fill="#0d7377"/>
  <text x="383" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Access ECU (ESP32-S3)</text>
  <text x="383" y="35" text-anchor="middle" fill="#a7f3d0" font-size="7.3">access.mjs · bus.c (TWAI)</text>

  <rect x="562" y="8" width="180" height="34" rx="5" fill="#15803d"/>
  <text x="652" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Body ECU (Blue Pill)</text>
  <text x="652" y="35" text-anchor="middle" fill="#bbf7d0" font-size="7.3">logic.c · LED PC13</text>

  <line x1="111" y1="42" x2="111" y2="296" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="383" y1="42" x2="383" y2="296" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="652" y1="42" x2="652" y2="296" stroke="#94a3b8" stroke-dasharray="4,3"/>

  <!-- Step 0 -->
  <rect x="24" y="49" width="174" height="20" rx="4" fill="#fef3c7" stroke="#d97706"/>
  <text x="111" y="62" text-anchor="middle" fill="#92400e" font-size="7.5" font-weight="700">① approve(): xác thực khuôn mặt/PIN</text>

  <!-- Optional PRESENT -->
  <line x1="115" y1="84" x2="379" y2="84" stroke="#64748b" stroke-width="1.2" stroke-dasharray="4,2" marker-end="url(#u6-b)"/>
  <text x="247" y="80" text-anchor="middle" fill="#475569" font-size="7.4">[Nếu Friend] OP.PRESENT(grant 108 B + sig_owner 64 B)</text>

  <!-- BEGIN -->
  <line x1="115" y1="106" x2="379" y2="106" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#u6-b)"/>
  <text x="247" y="102" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">② OP.BEGIN(action=UNLOCK, grantId, phoneNonce)</text>

  <line x1="379" y1="126" x2="115" y2="126" stroke="#0f766e" stroke-width="1.4" marker-end="url(#u6-g)"/>
  <text x="247" y="122" text-anchor="middle" fill="#0f766e" font-size="7.6" font-weight="700">③ Trả carNonce(16 B) + sig_car(tx) → App kiểm đúng xe</text>

  <!-- PROOF -->
  <line x1="115" y1="150" x2="379" y2="150" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#u6-b)"/>
  <text x="247" y="146" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">④ OP.PROOF: Keystore ký sig_phone(tx) [chứa đúng UNLOCK]</text>

  <rect x="288" y="158" width="190" height="26" rx="4" fill="#ecfdf5" stroke="#059669"/>
  <text x="383" y="169" text-anchor="middle" fill="#065f46" font-size="7.3" font-weight="700">Kiểm sig_phone + Access.policy()</text>
  <text x="383" y="180" text-anchor="middle" fill="#047857" font-size="7.1">Nếu CAN chưa sẵn sàng → trả CAN_NOT_READY</text>

  <!-- CAN 0x100 -->
  <line x1="387" y1="199" x2="648" y2="199" stroke="#15803d" stroke-width="1.6" marker-end="url(#u6-t)"/>
  <text x="517" y="195" text-anchor="middle" fill="#14532d" font-size="7.7" font-weight="700">⑤ CAN 0x100 (opcode=2, role, tx, boot)</text>

  <rect x="564" y="207" width="176" height="24" rx="4" fill="#dcfce7" stroke="#16a34a"/>
  <text x="652" y="218" text-anchor="middle" fill="#14532d" font-size="7.4" font-weight="700">Kiểm ready &amp; seq → BẬT LED PC13</text>
  <text x="652" y="228" text-anchor="middle" fill="#166534" font-size="7">Log UART PA9: B &lt;boot&gt;/&lt;tx&gt; 1</text>

  <!-- CAN 0x101 -->
  <line x1="648" y1="245" x2="387" y2="245" stroke="#15803d" stroke-width="1.6" marker-end="url(#u6-t)"/>
  <text x="517" y="241" text-anchor="middle" fill="#14532d" font-size="7.7" font-weight="700">⑥ CAN 0x101 (result=OK/ALREADY, state=1, tx, boot)</text>

  <!-- Signed Result -->
  <line x1="379" y1="268" x2="115" y2="268" stroke="#0f766e" stroke-width="1.5" marker-end="url(#u6-g)"/>
  <text x="247" y="264" text-anchor="middle" fill="#065f46" font-size="7.6" font-weight="700">⑦ OP.PROOF / OP.POLL trả [code, state] + sig_car('result', tx)</text>

  <rect x="20" y="276" width="720" height="22" rx="4" fill="#fef2f2" stroke="#fca5a5"/>
  <text x="380" y="290" text-anchor="middle" fill="#991b1b" font-size="7.5" font-weight="700">Nếu mất bước ⑥ quá 300 ms: LED có thể ĐÃ SÁNG nhưng Access ký trả UNKNOWN (7) — tách bạch hoàn toàn với CAN_NOT_READY (6)!</text>
</svg>
<figcaption>Hình 6.1: Luồng BLE RKE mở khóa LED từ điện thoại qua Access ECU tới Body ECU và trả biên nhận có chữ ký trong R2.</figcaption>
</figure>

---

## 6.4. Luồng Use qua NFC (`AUTH0`, `AUTH1`, `EXCHANGE`) trong R2 [BẮT BUỘC HIỂU]

Khi người dùng (Owner **hoặc** Friend) **tắt hoàn toàn Bluetooth**, giữ màn hình mở khóa và chạm lưng điện thoại vào đầu đọc PN532, toàn bộ giao dịch Standard Transaction diễn ra theo 6 bước chặt chẽ giữa `reader.c` ↔ `core/nfc.mjs` (`readerCommand`) ↔ `CardProtocol.java` (`process`):

1. **`SELECT AID` (`00 A4 04 00 07 F0414B4C320101 00`):** `OwnerCard.java` kiểm tra màn hình đang mở khóa & sáng (`unlocked()`). `CardProtocol` nạp khóa công khai xe đã ghim (`owner` hoặc `friend.car`), nạp `grant` (nếu là Friend) và trả byte **`68 ('D') + 90 00`**.
2. **`AUTH0` (`INS 0x70`) — Thỏa thuận khóa tạm ECDH:**
   - `reader.c` gọi `engine(1)` → `nfc.mjs` sinh khóa tạm P-256 `eph`, trả `offer = [purpose=1 (1 B)] || [E_car (65 B)] || [rfNonce (16 B)]` (`82 byte`).
   - `CardProtocol` nhận `0x70`: tự sinh khóa tạm P-256 `ep`, tính bí mật chung **ECDH 32 byte** `secret = ECDH(ep_priv, E_car)`. Dựng gói `begin = [ACT.UNLOCK=2 (1 B)] || [grantId (16 B)] || [salt (16 B)]` (`33 byte`). Trả `answer = E_phone (65 B) || begin (33 B)` (`98 byte`).
   - Cả hai phía lưu chung ngữ cảnh phiên **`ctx = offer || answer` (`180 byte`)**. Access ECU tính `secret` tương ứng, lập tức **`wipe(eph)`** và lưu **`s.rfHash = sha256(ctx)`** để trói buộc toàn bộ phiên RF vào giao dịch lớp ứng dụng `tx` (`access.mjs` dòng 165)!
3. **[Chỉ dành cho Friend] Lấy Grant được mã hóa (`INS 0x74`):**
   - Vì điện thoại Friend không muốn lộ giấy quyền (chứa danh tính) cho đầu đọc lạ, `nfc.mjs` bước 2 trả thêm **chữ ký xác minh của xe `sign(ecuKey, signedData('reader', ctx))` (64 B)**.
   - `CardProtocol` (dòng 94–95) **kiểm chữ ký của xe trước**, chỉ khi đúng xe mới mã hóa AES-256-GCM 172 byte grant (`phase = 'grant'`, AAD = `ctx`) thành `200 byte` (`12 + 172 + 16`) gửi về Access ECU để gọi `OP.PRESENT`!
4. **`AUTH1` (`INS 0x71`) — Xác thực hai chiều trong đường hầm AES-GCM:**
   - `nfc.mjs` bước 4 gọi `OP.BEGIN` nội bộ lấy `challenge` (`80 byte` gồm `carNonce || sig_car(tx)`), mã hóa AES-GCM (`phase = 'car'`) gửi xuống thẻ qua `INS 0x71`.
   - `CardProtocol` (dòng 97–105) giải mã AES-GCM, tái dựng đúng chuỗi `tx = "AKL2/NFC/" || id(car) || begin || carNonce || sha256(ctx)`, kiểm chữ ký của xe, rồi dùng `AndroidKeyStore` ký **`proof = sign(deviceKey, signedData('phone', tx))`**, mã hóa AES-GCM (`phase = 'phone'`) trả lại cho reader!
   - **Chi tiết chống mất dấu cực tinh tế (`CardProtocol.java` dòng 104):** Ngay trước khi trả `proof`, điện thoại ghi sẵn kết quả tạm **`"UNKNOWN/<nonce>"`** vào `SharedPreferences("r2", "tap")`. Nếu người dùng nhấc máy lên ngay sau khi gửi proof mà chưa kịp nhận `EXCHANGE`, ứng dụng không bao giờ hiển thị nhầm kết quả cũ!
5. **Đẩy lệnh CAN và Chờ Body ECU:** `nfc.mjs` bước 5 giải mã `proof`, gọi `OP.PROOF` đẩy lệnh CAN `0x100` xuống Blue Pill. Nếu Body đang xử lý (`RC.PENDING`), `reader.c` chờ mỗi `30 ms` rồi gọi `engine(6)` (`OP.POLL`).
6. **`EXCHANGE` (`INS 0x72`) — Nhận kết quả Body đã ký và khóa chống lặp:**
   - Ngay khi Body trả `0x101`, `nfc.mjs` mã hóa AES-GCM (`phase = 'result'`) biên nhận `66 byte` gửi xuống `CardProtocol` qua `INS 0x72` rồi xóa ngay `wipe(secret)`.
   - `CardProtocol` giải mã, kiểm chữ ký `'result'` của xe, ghi kết quả chính thức `"<code>/<state>/<nonce>"` vào `tap`, **chuyển `stage = -1` (từ chối mọi lệnh tiếp theo cho tới khi nhấc máy ra khỏi từ trường)** → đảm bảo **giữ điện thoại trên đầu đọc chỉ phát đúng 1 lệnh mở LED duy nhất**!

:::led Kịch bản nhấc máy sớm khi chạm NFC & Tra cứu qua BLE (`ACT.TAP_RESULT`)
- **Nhấc máy trước khi xong `AUTH1`:** Access chưa nhận `proof` hợp lệ → **KHÔNG gửi khung CAN nào**, đèn LED không sáng.
- **Nhấc máy ngay sau `AUTH1` (trước khi kịp nhận `INS 0x72`):** Lệnh CAN đã đi tới Blue Pill và đèn LED có thể đã sáng, nhưng trên màn hình Android vẫn ghi `UNKNOWN/<token>`. Trong `access.mjs` (dòng 278–281), mỗi giao dịch CAN bắt nguồn từ kênh `'NFC'` tự động được Access lưu đệm biên nhận vào bộ nhớ RAM `this.taps` trong **`5 phút (300.000 ms)`** (tối đa 8 lần gần nhất). Chủ xe chỉ cần bấm *"Tra lần chạm qua BLE"* (`actions.lookup` → `ACT.TAP_RESULT`) để xác thực và đọc lại chính xác mã kết quả + trạng thái LED của cú chạm vừa rồi! *(Lưu ý: `this.taps` nằm trên RAM nên sẽ mất khi ESP32-S3 reboot.)*
:::

<figure class="diagram">
<svg viewBox="0 0 760 278" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="n6-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#b45309"/></marker>
    <marker id="n6-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="n6-t" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
  </defs>

  <rect x="20" y="8" width="215" height="34" rx="5" fill="#0d7377"/>
  <text x="127" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Access ECU + PN532 (Poller)</text>
  <text x="127" y="35" text-anchor="middle" fill="#a7f3d0" font-size="7.3">reader.c · core/nfc.mjs · access.mjs</text>

  <rect x="515" y="8" width="225" height="34" rx="5" fill="#0f2942"/>
  <text x="627" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Android HCE · Bluetooth TẮT (Listener)</text>
  <text x="627" y="35" text-anchor="middle" fill="#7dd3fc" font-size="7.3">OwnerCard.java · CardProtocol.java</text>

  <line x1="127" y1="42" x2="127" y2="270" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="627" y1="42" x2="627" y2="270" stroke="#94a3b8" stroke-dasharray="4,3"/>

  <!-- SELECT -->
  <line x1="131" y1="62" x2="623" y2="62" stroke="#b45309" stroke-width="1.4" marker-end="url(#n6-g)"/>
  <text x="377" y="58" text-anchor="middle" fill="#92400e" font-size="7.7" font-weight="700">① SELECT AID (F0414B4C320101) → kiểm unlocked() → trả 0x44 ('D') + 90 00</text>

  <!-- AUTH0 -->
  <line x1="131" y1="90" x2="623" y2="90" stroke="#b45309" stroke-width="1.4" marker-end="url(#n6-g)"/>
  <text x="377" y="86" text-anchor="middle" fill="#92400e" font-size="7.7" font-weight="700">② AUTH0 (INS 0x70): purpose=1, E_car(65 B), rfNonce(16 B)</text>
  <line x1="623" y1="108" x2="131" y2="108" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#n6-b)"/>
  <text x="377" y="104" text-anchor="middle" fill="#1e3a8a" font-size="7.6">Trả E_phone(65 B) + begin(33 B) → Hai bên tính ECDH secret + ctx + rfHash</text>

  <!-- Optional 0x74 -->
  <rect x="115" y="116" width="524" height="32" rx="4" fill="#eef2ff" stroke="#a5b4fc"/>
  <text x="377" y="129" text-anchor="middle" fill="#312e81" font-size="7.5" font-weight="700">③ [Chỉ Friend] INS 0x74: Access gửi sig_reader(ctx) → Friend kiểm đúng xe → trả AES-GCM(grant 172 B)</text>
  <text x="377" y="141" text-anchor="middle" fill="#4338ca" font-size="7.2">(Mã hóa bằng khóa con HKDF 'rf-grant', AAD = ctx → Access chạy OP.PRESENT)</text>

  <!-- AUTH1 -->
  <line x1="131" y1="168" x2="623" y2="168" stroke="#b45309" stroke-width="1.5" marker-end="url(#n6-g)"/>
  <text x="377" y="164" text-anchor="middle" fill="#92400e" font-size="7.7" font-weight="700">④ AUTH1 (INS 0x71): AES-GCM('rf-car', carNonce + sig_car(tx))</text>
  <line x1="623" y1="190" x2="131" y2="190" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#n6-b)"/>
  <text x="377" y="186" text-anchor="middle" fill="#1e3a8a" font-size="7.7" font-weight="700">Kiểm xe → lưu tạm UNKNOWN/token → trả AES-GCM('rf-phone', sig_phone(tx))</text>

  <!-- CAN dispatch -->
  <rect x="24" y="198" width="210" height="24" rx="4" fill="#dcfce7" stroke="#16a34a"/>
  <text x="129" y="213" text-anchor="middle" fill="#14532d" font-size="7.6" font-weight="700">⑤ Access → CAN 0x100 → Body bật LED → 0x101</text>

  <!-- EXCHANGE -->
  <line x1="131" y1="242" x2="623" y2="242" stroke="#0f766e" stroke-width="1.6" marker-end="url(#n6-t)"/>
  <text x="377" y="238" text-anchor="middle" fill="#065f46" font-size="7.8" font-weight="700">⑥ EXCHANGE (INS 0x72): AES-GCM('rf-result', [code, state] + sig_car('result', tx))</text>

  <rect x="498" y="248" width="244" height="20" rx="4" fill="#ecfdf5" stroke="#059669"/>
  <text x="620" y="261" text-anchor="middle" fill="#065f46" font-size="7.4" font-weight="700">Kiểm sig_car → ghi tap=0/1/token · stage=-1 (khóa lặp)</text>
</svg>
<figcaption>Hình 6.2: Trình tự chi tiết giao dịch NFC Standard Transaction trong AutoKey Lite R2 (kể cả khi tắt hoàn toàn Bluetooth).</figcaption>
</figure>

---

## 6.5. Thứ tự kiểm quyền `Access.policy()` và Bảng mã kết quả `RC` [BẮT BUỘC HIỂU]

Khi `OP.PROOF` đã xác minh đúng chữ ký người dùng, `Access.policy(grant, action)` (`R2/core/access.mjs`, dòng 101–109) quyết định quyền theo **thứ tự ưu tiên rất rõ ràng** (thứ tự này là câu hỏi thực hành trong *docs/KIEM_CHUNG_R2.md*!):
1. Nếu `!grant` (tức **Owner**): trả ngay **`RC.OK (0)`**.
2. Kiểm tra danh sách thu hồi trước nhất (`state.revoked.includes(grant.id)`) → nếu có trả **`RC.REVOKED (5)`** *(nhờ vậy, chìa đã bị thu hồi sẽ LUÔN báo `REVOKED`, kể cả sau khi reboot chưa đặt lại đồng hồ hay đã hết hạn!)*.
3. Kiểm tra đồng hồ (`this.unix() === null`, ví dụ vừa reboot) → trả **`RC.CLOCK (4)`**.
4. Kiểm tra đầu hạn (`now < grant.start`) → trả **`RC.EARLY (10)`**.
5. Kiểm tra cuối hạn (`now >= grant.end`) → trả **`RC.EXPIRED (3)`**.
6. Kiểm tra bitmask lệnh (`[UNLOCK, LOCK, START].includes(action) && (grant.mask & action)`) → nếu sai phạm vi (ví dụ Friend chỉ có `UNLOCK=2` mà bấm `START=4`) → trả **`RC.DENIED (2)`** và **không phát bất kỳ khung CAN nào**!

Còn khi lệnh đã đi tới **Body ECU (`R2/body/logic.c`)**, Body áp dụng thêm **quy tắc liên động an toàn (interlock)**:
- `UNLOCK (2)`: nếu đang tắt LED → bật LED `PC13`, trả `OK (0)`; nếu đã sáng sẵn → trả `ALREADY (1)`.
- `LOCK (1)`: tắt LED `PC13` **đồng thời xóa cờ `START_AUTH`**, trả `OK (0)` (hoặc `ALREADY (1)`).
- `START (4)`: nếu cửa đang khóa (`!(state & UNLOCKED)`) → **từ chối trả `result=2`** (`bus.c` ánh xạ thành **`RC.CONDITIONS (13)`** — không cho khởi động khi xe còn khóa!); nếu đang mở → bật cờ `START_AUTH (bit 2)` với **cửa sổ tự hết hạn sau `10 giây`** (`body_tick`: `now - start_at >= 10000`)!

---

:::summary Kiến thức trọng tâm Chương 6
- **RKE vs PEPS:** RKE bấm nút trên app trong tầm BLE (đòi xác thực tường minh); PEPS tự mở/khởi động rảnh tay đòi UWB đo khoảng cách chống Relay. AutoKey Lite R2 triển khai **RKE qua BLE** và **chạm mở qua NFC**.
- **Standard Transaction:** Thỏa thuận khóa tạm ECDH (`AUTH0`) → xác thực hai chiều trong kênh AES-GCM (`AUTH1`) → truyền biên nhận kết quả (`EXCHANGE`).
- **Tách bạch kết quả:** `OK/ALREADY` (Body đã xác nhận), `CAN_NOT_READY` (chưa gửi CAN), `UNKNOWN` (đã gửi CAN nhưng mất phản hồi), `CONDITIONS` (thử `START` khi LED đang khóa), `DENIED/REVOKED/CLOCK/EARLY/EXPIRED` (bị chặn ngay tại `Access.policy`).
- **Tính bền của cú chạm NFC:** Chạy khi tắt Bluetooth, 1 lần mở cho 1 lần giữ máy, có thể tra cứu lại kết quả qua BLE (`ACT.TAP_RESULT`) trong 5 phút nếu nhấc máy sớm.
:::

---

## 6.6. Câu hỏi tự kiểm tra Chương 6

:::qa Bộ 7 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Trên mô hình LED AutoKey Lite R2, nếu Body ECU đã bật sáng đèn LED `PC13` nhưng app trên điện thoại lại hiển thị `UNKNOWN`, hãy giải thích chuyện gì đã xảy ra và cách đối chiếu hai log để chứng minh.
> **Đáp án:** Access ECU đã kiểm tra xong chữ ký/quyền và gửi khung CAN `0x100` (`Access request=<tok> CAN=0x100 boot=7 tx=3`). Body ECU nhận được, bật LED và gửi khung `0x101` (`Body CAN=0x101 boot=7 tx=3 LED=OPEN`), nhưng khung `0x101` bị mất trên bus (hoặc trễ quá `300 ms`), hoặc sóng BLE ngắt trước khi app nhận phản hồi. Access ký trả `RC.UNKNOWN (7)` để cảnh báo trạng thái chưa xác định thay vì báo lỗi giả là "chưa mở" *(xem `R2/host/build/workshop-final.log` dòng 33–35)*.

**Câu 2 [Bắt buộc hiểu]:** Tại sao trong `Access.policy()` (`R2/core/access.mjs` dòng 101–109), điều kiện kiểm tra `revoked` lại được đặt **trước** điều kiện kiểm tra `clock`, `start`, `end` và `mask`?
> **Đáp án:** Vì trạng thái thu hồi có độ ưu tiên an ninh cao nhất và được lưu bền trong NVS. Nếu kiểm tra đồng hồ trước, sau khi Access reboot chưa đặt lại giờ thì một chìa đã bị thu hồi vĩnh viễn sẽ hiển thị nhầm lỗi `CLOCK` thay vì `REVOKED`. Đặt `revoked` lên đầu đảm bảo chìa đã hủy luôn bị từ chối rõ ràng bằng `RC.REVOKED` trong mọi trạng thái đồng hồ.

**Câu 3 [Bắt buộc hiểu]:** Trong phiên chạm NFC (`CardProtocol.java` & `core/nfc.mjs`), tại sao điện thoại Friend chỉ gửi giấy quyền (`INS 0x74`) **sau khi** xác minh chữ ký `'reader'` của Access ECU?
> **Đáp án:** Để bảo vệ quyền riêng tư và chống đầu đọc giả mạo. Nếu Friend đưa grant ra ngay khi thấy từ trường NFC, kẻ xấu chỉ cần đưa đầu đọc giả lại gần điện thoại là đọc trộm được khóa công khai Owner/Friend và thời hạn quyền. Kiểm chữ ký xe trước rồi mới mã hóa grant bằng AES-GCM đảm bảo chỉ đúng chiếc xe đã ghim mới nhận được grant.

**Câu 4 [Nên hiểu]:** Khi giữ điện thoại trên đầu đọc PN532 lâu (ví dụ 5 giây), tại sao Access ECU không gửi liên tục nhiều lệnh mở khóa xuống Body ECU?
> **Đáp án:** Ở cả hai phía đều có chốt khóa: phía `pn532.c` khi `present == true` chỉ chạy `Diagnose 0x06` kiểm tra hiện diện chứ không gọi lại `reader_present()`; còn phía `CardProtocol.java` sau khi hoàn tất `INS 0x72` lập tức đặt `stage = -1` từ chối mọi APDU tiếp theo cho tới khi nhấc máy gọi `onDeactivated() → removed()`.

**Câu 5 [Nên hiểu]:** Trong `R2/core/phone.mjs`, tại sao khi điện thoại bấm nút `UNLOCK`, kẻ tấn công đứng giữa không thể sửa gói tin để biến thành lệnh `START`?
> **Đáp án:** Mã hành động (`ACT.UNLOCK = 2`) nằm ngay ở byte đầu của `begin`, và `begin` nằm trong chuỗi `tx = "AKL2/BLE/" || id(car) || begin || nonce` được điện thoại ký bằng khóa riêng ECDSA (`OP.PROOF`). Sửa 1 bit từ `2` sang `4` làm sai mã băm `SHA-256(tx)`, khiến bước `verify()` tại Access lập tức thất bại và ngắt kết nối (`INVALID_PROOF`).

**Câu 6 [Bắt buộc hiểu]:** Nếu Owner bấm nút *"Thử quyền START"* khi đèn LED `PC13` đang tắt (cửa đang khóa), hệ thống trả mã lỗi gì và thành phần nào ra quyết định từ chối đó?
> **Đáp án:** Vì Owner có toàn quyền nên `Access.policy()` trả `RC.OK` và gửi lệnh `0x100 (opcode=4)` sang **Body ECU**. Chính **Body ECU (`R2/body/logic.c` dòng 29)** kiểm tra liên động thấy `!(b->state & UNLOCKED)` nên từ chối trả `result = 2`, được `bus.c` ánh xạ thành **`RC.CONDITIONS (13)`** — khác hẳn với Friend bấm `START` (bị chặn ngay tại Access bằng **`RC.DENIED (2)`** mà không gửi CAN!).

**Câu 7 [Kiến thức mở rộng]:** Trong PEPS của chuẩn CCC *(HELLA PDF tr. 65)*, tại sao tỷ lệ báo nhầm (*false positive*) của bộ dự đoán tiếp cận (`Device Ranging Intent`) ở mức tin cậy thấp có thể chấp nhận cao mà không gây mất an toàn?
> **Đáp án:** Vì `Device Ranging Intent` **không bao giờ có quyền mở khóa xe**; nó chỉ có nhiệm vụ đánh thức hệ thống UWB trên xe sớm 2–20 giây để tiết kiệm ắc-quy. Nếu dự đoán sai thì chỉ tốn thêm một chút điện năng cho vài vòng ranging, còn quyết định mở cửa hoàn toàn phụ thuộc vào kết quả đo khoảng cách bảo mật UWB sau đó.
:::
