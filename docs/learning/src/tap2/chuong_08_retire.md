# Chương 8: Retire — Thu hồi, Chấm dứt quyền và Đồng bộ với ECU

:::objectives Chương 8
Sau khi hoàn thành chương này, bạn sẽ hoàn thiện trọn vẹn 5 giai đoạn vòng đời Digital Key và giải đáp được bài toán hóc búa nhất khi xe hoạt động ngoại tuyến:
1. Trình bày **4 hướng chấm dứt chìa khóa**, **3 quy tắc an toàn** và khái niệm **Grace Period (`In termination`)** theo tài liệu FORVIA HELLA *(PDF tr. 58, 105)* *(Bắt buộc hiểu)*.
2. Giải thích rõ **bài toán xe ngoại tuyến** qua 3 mốc thời gian **`T0` (yêu cầu tại OEM) → `T1` (đồng bộ tới ECU) → `T2` (OEM nhận ACK từ ECU)** và vì sao chỉ có dòng *"đã xếp lệnh"* chưa đủ để tuyên bố *"đã thu hồi trên xe"* *(Bắt buộc hiểu)*.
3. Phân tích hai cơ chế thu hồi thực tế trong AutoKey Lite R2: **thu hồi Friend trực tiếp (`ACT.REVOKE`)** và **hàng đợi sự kiện OEM có chữ ký (`OP.OEM_EVENT` cho cả `kind=1` mất Friend và `kind=2` mất chính điện thoại Owner)** *(Bắt buộc hiểu)*.
4. Hiểu cơ chế chống nhảy cóc (`sequence`), xử lý mất biên nhận ACK (tính lũy đẳng — *idempotency*), cấm dùng lại khóa Owner đã mất (`state.retired`) và giới hạn kích thước bảng lưu trên NVS *(Nên hiểu)*.
:::

---

## 8.1. Nguyên lý chấm dứt chìa khóa theo FORVIA HELLA & Bài toán xe ngoại tuyến [BẮT BUỘC HIỂU]

Một nguyên tắc nền tảng trong an ninh truy cập được nhấn mạnh ở tài liệu FORVIA HELLA *(PDF tr. 58, 105)* là: **"Chia sẻ chỉ thực sự an toàn khi chìa khóa lấy lại được."**

Trong hệ sinh thái CCC Digital Key thương mại, một chìa khóa số có thể bị chấm dứt từ **4 hướng độc lập**:
1. **Từ trong xe (*The car*):** Chủ xe xóa trực tiếp chìa trong menu màn hình xe hoặc thực hiện *Owner Unpair* (xóa toàn bộ chìa).
2. **Từ điện thoại (*The phone*):** Người dùng xóa chìa trong app/Ví hoặc gỡ liên kết xe.
3. **Từ máy chủ hãng xe (*Carmaker server*):** Qua cổng web, tổng đài hotline khi xe bị trộm, khi hợp đồng thuê xe hết hạn, hoặc yêu cầu xóa dữ liệu.
4. **Từ máy chủ hãng điện thoại (*Phone maker server*):** Khi điện thoại bị mất/trộm và chủ máy kích hoạt lệnh xóa từ xa (*Remote Wipe*).

CCC đặt ra **3 quy tắc an toàn** cho quá trình chấm dứt *(HELLA tr. 58)*: (1) *Mọi phía (hãng xe và hãng điện thoại) đều phải cung cấp lối thoát để chấm dứt cả chìa chủ lẫn chìa bạn*; (2) *Chỉ chấm dứt có chủ đích* — hãng điện thoại không được tự ý xóa chìa đang hoạt động nếu người dùng chưa xác nhận (trừ khi xe đã xóa); (3) *Xóa từ xa* chỉ được thực hiện sau khi xác thực đúng người dùng. Ngoài ra, trên xe thương mại, chìa đi qua trạng thái trung gian **`In termination`** có thể gắn **Grace Period** (thời gian ân hạn) để một người bạn đang lái xe trên cao tốc không bị khóa cứng đột ngột giữa đường.

:::concept Bài toán "Xe ngoại tuyến biết gì?" (Mốc T0 → T1 → T2)
- **Là gì?** Vì xe được thiết kế **hoạt động ngoại tuyến (Offline by design)** — và trên mô hình LED AutoKey Lite R2, Access ECU hoàn toàn không có Wi-Fi/4G kết nối tự động tới PC — nên có một **khoảng trễ vật lý** giữa lúc bạn bấm báo mất trên máy chủ OEM (`T0`) và lúc bản tin thu hồi thực sự chạm tới bộ nhớ NVS của Access ECU (`T1`).
- **Tại sao phải hiểu cực rõ 3 mốc `T0, T1, T2`?** Rất nhiều sinh viên khi bảo vệ tưởng rằng bấm *"Báo mất Friend"* trên server PC là ngay lập tức điện thoại Friend hết mở được đèn LED! Thực tế hoàn toàn khác:
  - **Mốc `T0` — Yêu cầu tại dịch vụ OEM (`op: 'loss'`):** Server PC sinh sự kiện có số thứ tự `sequence`, ký bằng khóa riêng hãng `car.issuer` và đặt vào hàng đợi `car.queue` với cờ `applied: false`. **Access ECU ở trên bàn thử hoàn toàn CHƯA biết gì!** Nếu điện thoại Friend bị mất vẫn còn hạn dùng và xe đang có đồng hồ hợp lệ, Friend **vẫn mở được LED** *(đã chứng minh rõ trong `R2/host/interop.mjs` dòng 119–120)*.
  - **Mốc `T1` — Đồng bộ xuống Access ECU (`OP.OEM_EVENT`):** Một điện thoại đăng nhập tài khoản Owner kết nối BLE tới Access ECU, chuyển sự kiện `101 byte` từ OEM xuống xe. Access kiểm tra chữ ký hãng (`factory.issuer`), kiểm đúng xe và đúng `sequence`, **ghi bền thay đổi vào NVS `akl_r2`**, cắt mọi phiên đang mở, rồi dùng khóa riêng xe ký biên nhận **`ACK` (64 byte)**. Kể từ thời khắc ghi NVS xong này, mọi lần xác thực tiếp theo của chìa bị thu hồi (kể cả sau khi **rút điện reboot**) đều lập tức nhận **`RC.REVOKED (5)`**! *(Lưu ý: nếu đúng tích tắc `T1` có một khung CAN vừa lỡ gửi trước đó thì khung CAN ấy vẫn có thể hoàn thành; thu hồi chặn toàn bộ các lần xác thực kế tiếp.)*
  - **Mốc `T2` — OEM nhận và xác minh `ACK` (`op: 'ack'`):** Điện thoại gửi chữ ký `ACK` của Access ECU về OEM Server. Server kiểm tra chữ ký khớp đúng khóa công khai của ECU (`car.ecu`), lúc đó mới đánh dấu **`e.applied = true`**. Chỉ từ mốc `T2`, cả phía hãng lẫn hội đồng bảo vệ mới có **bằng chứng mật mã không thể chối cãi** rằng chiếc xe thật sự đã thực thi thu hồi!
- **Áp dụng & Giới hạn trên mô hình R2:** R2 hiện thực đầy đủ chuỗi `T0 → T1 → T2` cho cả mất Friend lẫn mất Owner, không có kết nối mạng tự động lên xe và **không có Grace Period** như xe thương mại.
- **Nếu thiếu chữ ký OEM hoặc thiếu số thứ tự `sequence`?** Thiếu chữ ký OEM: kẻ lạ có thể gửi lệnh `OP.OEM_EVENT` xóa sạch chủ xe (tấn công từ chối dịch vụ DoS). Thiếu `sequence` tăng liên tiếp: kẻ tấn công có thể chặn bỏ hoặc phát lại sự kiện thu hồi cũ.
:::

---

## 8.2. Hai cơ chế thu hồi thực tế trong AutoKey Lite R2 [BẮT BUỘC HIỂU]

### 8.2.1. Cách 1: Thu hồi Friend trực tiếp khi Owner ở cạnh xe (`ACT.REVOKE = 17`) [BẮT BUỘC HIỂU]

Khi Owner (An) vẫn đang cầm điện thoại của mình và đứng cạnh mô hình `LED01`, An không cần dùng tới OEM Server để thu hồi một chìa Friend đã cấp qua QR:
1. Trong mục *Chia chìa Friend*, An chọn chìa trong danh sách `issued` và bấm *"Thu hồi trên Access"* (`actions.revoke` trong `R2/mobile/ui.mjs` dòng 116).
2. Android đòi xác thực màn hình (`approve`), sau đó chạy lệnh BLE RKE chuẩn `command(..., ACT.REVOKE, { arg: grantId })` (ký `grantId` 16 byte bằng khóa riêng Owner).
3. Access ECU (`R2/core/access.mjs` dòng 196–203) xác minh đúng Owner, kiểm `grantId ≠ OWNER`, kiểm bảng chưa đầy (`state.revoked.length < 96`), rồi **ghi bền `grantId` vào `state.revoked` trong NVS `akl_r2`** và ký trả `RC.OK`.

### 8.2.2. Cách 2: Hàng đợi sự kiện OEM có chữ ký (`OP.OEM_EVENT = 9`) — Xử lý cả mất Friend lẫn mất chính điện thoại Owner! [BẮT BUỘC HIỂU]

Đây là cơ chế mạnh nhất của R2 (`R2/oem/server.mjs` dòng 86–104; `R2/core/access.mjs` dòng 58–80; `R2/mobile/ui.mjs` dòng 69–74) vì nó xử lý được tình huống khó nhất: **điện thoại Owner bị mất/hỏng, không còn khóa riêng Owner cũ nữa!**

- **Cấu trúc gói sự kiện `OP.OEM_EVENT` dài đúng `101 byte`:**
  - `message (37 byte)` = `id(ecu) (16 B)` || `sequence (4 B u32 BE, bắt đầu từ 1)` || `kind (1 B: 1 = Friend, 2 = Owner)` || `target (16 B: grantId nếu kind=1, hoặc id(ownerPub) nếu kind=2)`.
  - `sig_issuer (64 byte)` = `sign(car.issuer_priv, signedData('oem', message))`.
- **Trường hợp 1 — Mất máy Friend (`kind = 1`):**
  1. An bấm `lossFriend` (`op: 'loss', kind: 'friend'`) → OEM xếp sự kiện `kind=1, target=grantId` vào `car.queue`.
  2. An bấm `syncLoss`: vòng lặp gọi `oem('pending')` lấy từng sự kiện chưa `applied`, gửi xuống Access qua `rpc(ble.send, OP.OEM_EVENT, raw)`, nhận biên nhận 64 B `ack = sign(ecuKey, signedData('applied', message))`, rồi báo về `oem('ack', { event, receipt: ack })`.
  3. Tại Access ECU (`access.mjs` dòng 67–70): thêm `target` vào `state.revoked`, lưu `sequence` & `lastEvent = sha256(message)` vào NVS, **xóa sạch toàn bộ `this.links`** (ngắt mọi phiên đang hoạt động) và `cancelPair(true)`.
- **Trường hợp 2 — Mất chính điện thoại Owner (`kind = 2`):**
  1. An dùng **điện thoại thay thế** (cài mới ứng dụng, có cặp khóa Keystore **mới hoàn toàn**), đăng nhập đúng tài khoản OEM `an`, bấm `lossOwner` (`op: 'loss', kind: 'owner'`). Server tạo sự kiện `kind = 2, target = id(ownerPub_cũ)`.
  2. An nhấn giữ nút vật lý `GPIO4` trên ESP32-S3 để mở cửa sổ **BLE Bond** cho máy thay thế (lưu ý: khi xe đã có Owner, nhấn nút `GPIO4` trả `"BOND"` trong `access/engine.mjs` dòng 18 — chỉ mở cửa sổ hiển thị passkey 6 số để kết nối BLE bảo mật, **không mở cửa sổ đăng ký Owner thứ hai**!).
  3. An bấm `syncLoss` chuyển sự kiện `kind = 2` xuống Access. Access (`access.mjs` dòng 71–75) thực hiện **4 hành động nguyên tử** trong 1 lần `commit()` NVS:
     - Xác minh `target === id(state.owner)`;
     - Thêm `state.owner` cũ vào danh sách cấm vĩnh viễn **`state.retired`** (tối đa **16 mục**, ngăn chiếc máy cũ bị đánh cắp được ghép lại về sau với lỗi `RETIRED_KEY` tại dòng 263!);
     - **Xóa sạch quyền hiện tại:** `owner = null; staged = null; revoked = []; seen = []; awaitTracking = false;` — toàn bộ Friend grant cũ tự động vô hiệu vì không còn `state.owner` để xác minh chữ ký;
     - Cắt toàn bộ phiên và ký trả **`ACK`** về OEM Server.
  4. Khi OEM nhận `ACK` hợp lệ (`server.mjs` dòng 102): server đánh dấu `car.retired = true; car.pin = null; car.device = null;`. Từ đây, quản trị mới chạy `prepare.ps1` cấp đời `ticket` mới và nạp `factory.bin` mới vào `0x530000` để An ghép đôi chiếc điện thoại thay thế!

<figure class="diagram">
<svg viewBox="0 0 760 272" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="r8-r" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#dc2626"/></marker>
    <marker id="r8-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
    <marker id="r8-p" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#4f46e5"/></marker>
  </defs>

  <!-- Top: 3 Timeline Milestones T0 -> T1 -> T2 -->
  <rect x="8" y="8" width="744" height="142" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="25" fill="#0f2942" font-size="9.2" font-weight="700">1. DÒNG THỜI GIAN THU HỒI NGOẠI TUYẾN: T0 (XẾP LỆNH) → T1 (ECU ÁP DỤNG) → T2 (OEM NHẬN ACK)</text>

  <!-- T0 -->
  <rect x="20" y="38" width="218" height="100" rx="6" fill="#fef3c7" stroke="#d97706" stroke-width="1.3"/>
  <text x="129" y="54" text-anchor="middle" fill="#92400e" font-size="8.8" font-weight="700">T0 · Báo mất tại OEM (op='loss')</text>
  <text x="28" y="70" fill="#334155" font-size="7.5">• OEM tạo sự kiện seq=k, kind=1/2</text>
  <text x="28" y="83" fill="#334155" font-size="7.5">• Ký bằng <tspan font-weight="700">car.issuer</tspan> (applied=false)</text>
  <rect x="28" y="94" width="202" height="36" rx="4" fill="#fee2e2" stroke="#dc2626"/>
  <text x="129" y="108" text-anchor="middle" fill="#991b1b" font-size="7.4" font-weight="700">Cửa sổ ngoại tuyến (Offline Window)</text>
  <text x="129" y="121" text-anchor="middle" fill="#7f1d1d" font-size="7.1">Xe chưa nhận → Friend còn hạn vẫn mở được!</text>

  <line x1="240" y1="88" x2="266" y2="88" stroke="#4f46e5" stroke-width="1.6" marker-end="url(#r8-p)"/>

  <!-- T1 -->
  <rect x="270" y="38" width="222" height="100" rx="6" fill="#ecfdf5" stroke="#059669" stroke-width="1.3"/>
  <text x="381" y="54" text-anchor="middle" fill="#065f46" font-size="8.8" font-weight="700">T1 · Đồng bộ xuống xe (OP.OEM_EVENT)</text>
  <text x="278" y="70" fill="#334155" font-size="7.5">• Kiểm <tspan font-weight="700">factory.issuer</tspan>, id(car), seq=last+1</text>
  <text x="278" y="83" fill="#334155" font-size="7.5">• kind=1: ghi <tspan font-weight="700">revoked</tspan> · kind=2: xóa Owner</text>
  <text x="278" y="96" fill="#334155" font-size="7.5">  + thêm vào <tspan font-weight="700">retired</tspan> + cắt mọi phiên</text>
  <rect x="278" y="104" width="206" height="26" rx="4" fill="#dcfce7" stroke="#15803d"/>
  <text x="381" y="120" text-anchor="middle" fill="#14532d" font-size="7.4" font-weight="700">Ký ACK ('applied') · Bền qua reboot ✓</text>

  <line x1="494" y1="88" x2="520" y2="88" stroke="#0f766e" stroke-width="1.6" marker-end="url(#r8-g)"/>

  <!-- T2 -->
  <rect x="524" y="38" width="216" height="100" rx="6" fill="#eef2ff" stroke="#4f46e5" stroke-width="1.3"/>
  <text x="632" y="54" text-anchor="middle" fill="#312e81" font-size="8.8" font-weight="700">T2 · OEM xác nhận (op='ack')</text>
  <text x="532" y="70" fill="#334155" font-size="7.5">• OEM kiểm chữ ký ACK bằng <tspan font-weight="700">car.ecu</tspan></text>
  <text x="532" y="83" fill="#334155" font-size="7.5">• Đánh dấu <tspan font-weight="700">e.applied = true</tspan></text>
  <text x="532" y="96" fill="#334155" font-size="7.5">• Nếu mất ACK giữa T1–T2: gửi lại</text>
  <text x="538" y="108" fill="#4338ca" font-size="7.3">cùng seq → ECU trả lại đúng ACK!</text>
  <text x="532" y="124" fill="#312e81" font-size="7.4" font-weight="700">→ Đủ bằng chứng chứng minh đã hủy!</text>

  <!-- Bottom: 101-byte OEM_EVENT layout -->
  <rect x="8" y="160" width="744" height="104" rx="8" fill="#ffffff" stroke="#dc2626" stroke-width="1.2"/>
  <text x="20" y="177" fill="#991b1b" font-size="9" font-weight="700">2. CẤU TRÚC GÓI SỰ KIỆN THU HỒI OP.OEM_EVENT (101 BYTE: 37 B MESSAGE + 64 B CHỮ KÝ HÃNG)</text>

  <rect x="20" y="188" width="144" height="34" fill="#dbeafe" stroke="#2563eb"/><text x="92" y="203" text-anchor="middle" font-size="7.8" font-weight="700" fill="#1e3a8a">id(ecu)</text><text x="92" y="215" text-anchor="middle" font-size="7" fill="#1d4ed8">16 B (SHA256)</text>
  <rect x="164" y="188" width="96" height="34" fill="#fef3c7" stroke="#d97706"/><text x="212" y="203" text-anchor="middle" font-size="7.8" font-weight="700" fill="#92400e">sequence</text><text x="212" y="215" text-anchor="middle" font-size="7" fill="#b45309">4 B u32 BE (1..)</text>
  <rect x="260" y="188" width="84" height="34" fill="#fae8ff" stroke="#9333ea"/><text x="302" y="203" text-anchor="middle" font-size="7.8" font-weight="700" fill="#6b21a8">kind</text><text x="302" y="215" text-anchor="middle" font-size="7" fill="#7e22ce">1 B (1=Fr, 2=Own)</text>
  <rect x="344" y="188" width="166" height="34" fill="#ecfdf5" stroke="#059669"/><text x="427" y="203" text-anchor="middle" font-size="7.8" font-weight="700" fill="#065f46">target (16 B)</text><text x="427" y="215" text-anchor="middle" font-size="7" fill="#047857">grantId hoặc id(ownerPub)</text>
  <rect x="510" y="188" width="230" height="34" fill="#fee2e2" stroke="#dc2626" stroke-width="1.3"/><text x="625" y="203" text-anchor="middle" font-size="7.8" font-weight="700" fill="#991b1b">ES256 Sig (car.issuer — OEM PC)</text><text x="625" y="215" text-anchor="middle" font-size="7" fill="#b91c1c">64 B · signedData('oem', msg 37 B)</text>

  <text x="20" y="242" fill="#334155" font-size="7.6">• <tspan font-weight="700">Chống gửi lại sau khi mất ACK (Idempotency):</tspan> Access lưu <tspan font-weight="700">state.sequence</tspan> và <tspan font-weight="700">state.lastEvent = sha256(msg)</tspan>.</text>
  <text x="20" y="255" fill="#334155" font-size="7.6">• <tspan font-weight="700">Giới hạn bộ nhớ NVS:</tspan> <tspan font-weight="700">revoked</tspan> tối đa 96 mục, <tspan font-weight="700">seen</tspan> tối đa 96 mục, <tspan font-weight="700">retired</tspan> tối đa 16 khóa Owner cũ.</text>
</svg>
<figcaption>Hình 8.1: Chu trình thu hồi ngoại tuyến T0–T1–T2 (trên) và cấu trúc gói sự kiện 101 byte của <code>OP.OEM_EVENT</code> (dưới).</figcaption>
</figure>

---

:::summary Kiến thức trọng tâm Chương 8
- **Bốn hướng chấm dứt trong CCC:** Xe, Điện thoại, Máy chủ hãng xe, Máy chủ hãng điện thoại; hỗ trợ *Grace Period* ở xe thương mại (không có trên mô hình LED R2).
- **Ba mốc thu hồi ngoại tuyến:** `T0` (OEM xếp lệnh) → `T1` (Access kiểm chữ ký `factory.issuer`, lưu NVS, ngắt phiên, ký `ACK`) → `T2` (OEM xác minh chữ ký `ACK` của ECU). Trước `T1`, xe ngoại tuyến chưa biết lệnh hủy.
- **Thu hồi khi mất máy Owner (`kind = 2`):** Không cần khóa riêng cũ; dùng máy thay thế đăng nhập tài khoản OEM + nhấn nút `GPIO4` mở cửa sổ BLE Bond để chuyển `OP.OEM_EVENT`; khóa cũ bị đưa vào `state.retired`, mọi Friend grant cũ lập tức vô hiệu.
- **Khả năng gửi lại an toàn:** Mất `ACK` giữa `T1–T2` có thể gửi lại đúng sự kiện `sequence === last` để nhận lại `ACK` mà không gây lỗi trạng thái.
:::

---

## 8.3. Câu hỏi tự kiểm tra Chương 8

:::qa Bộ 6 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Khi bảo vệ đồ án, để khẳng định *"chìa khóa của bạn Bình đã thực sự bị thu hồi trên xe"*, bạn cần bằng chứng chữ ký của ai? Tại sao chỉ có dòng *"Đã xếp lệnh"* ở OEM Server vẫn chưa đủ?
> **Đáp án:** Cần chữ ký **`ACK` (`signedData('applied', message)`) do chính Access ECU ký bằng khóa riêng xe** và đã được OEM xác minh ở `op: 'ack'` (mốc `T2`). Dòng *"Đã xếp lệnh"* mới là mốc `T0` trên máy tính PC — Access ECU đang ngoại tuyến chưa hề nhận sự kiện nên chìa Bình còn hạn vẫn có thể mở LED được *(docs/KIEM_CHUNG_R2.md)*.

**Câu 2 [Bắt buộc hiểu]:** Nếu chủ xe (An) làm mất hoàn toàn chiếc điện thoại Owner, làm sao An thu hồi được quyền của chiếc điện thoại đó mà không có khóa riêng Owner cũ trong tay?
> **Đáp án:** An đăng nhập tài khoản OEM `an` trên một chiếc điện thoại thay thế và gọi `lossOwner` (`kind = 2`). Sự kiện `OP.OEM_EVENT` được ký bằng **khóa riêng của hãng (`car.issuer`)** mà Access ECU tin cậy thông qua `factory.issuer` trong phân vùng `akl_oem`, nên không hề cần khóa riêng Owner cũ. An chỉ cần nhấn giữ nút `GPIO4` trên bo để mở cửa sổ BLE Bond (chế độ `BOND`), kết nối BLE từ máy thay thế và bấm `syncLoss`.

**Câu 3 [Bắt buộc hiểu]:** Sau khi sự kiện báo mất Owner (`kind = 2`) được Access ECU áp dụng thành công, các chìa khóa Friend mà Owner cũ từng cấp trước đó có còn mở được đèn LED không?
> **Đáp án:** Không còn mở được. Khi áp dụng `kind = 2` (`access.mjs` dòng 74), Access xóa sạch `state.owner = null`. Mọi lần thử của Friend ở bước `OP.PRESENT` hoặc `OP.BEGIN` đều bị chặn ngay từ dòng 149 (`NO_OWNER`) vì không còn khóa công khai Owner để tin cậy chữ ký trên Grant.

**Câu 4 [Nên hiểu]:** Điều gì xảy ra nếu kẻ nhặt được chiếc điện thoại Owner cũ (đã bị báo mất `kind = 2`) bằng cách nào đó lấy được mã ghép mới rồi cố ghép lại bằng chính cặp khóa Keystore cũ đó?
> **Đáp án:** Khi áp dụng `kind = 2`, Access lưu khóa công khai Owner cũ vào mảng bền `state.retired`. Ở bước `OP.BIND` (`access.mjs` dòng 263), ECU kiểm tra `!(this.state.retired ?? []).includes(key)` nên sẽ từ chối thẳng bằng lỗi **`RETIRED_KEY`** — buộc thiết bị thay thế phải dùng cặp khóa hoàn toàn mới!

**Câu 5 [Nên hiểu]:** Giả sử điện thoại Owner vừa gửi `OP.OEM_EVENT` (`sequence = 1`) xuống Access ECU; ECU đã ghi thu hồi vào NVS xong nhưng đúng lúc đó mất sóng BLE nên app không nhận được biên nhận `ACK`. Khi kết nối lại và gửi lại đúng gói `sequence = 1`, Access có báo lỗi trùng không?
> **Đáp án:** Không báo lỗi! Trong `access.mjs` (dòng 62–63), khi `sequence === last`, ECU kiểm tra `this.state.lastEvent === b64.encode(sha256(message))`. Vì khớp hoàn toàn cùng sự kiện cũ, ECU bỏ qua bước ghi lại NVS mà lập tức ký và trả lại chính xác biên nhận `ACK` (`applied`) để hoàn tất mốc `T2` *(đã kiểm thử trong `R2/host/interop.mjs` dòng 124–126)*.

**Câu 6 [Kiến thức mở rộng]:** Khái niệm **Grace Period** ở trạng thái `In termination` trong chuẩn CCC *(HELLA PDF tr. 58)* dùng để làm gì, và mô hình AutoKey Lite R2 xử lý điểm này ra sao?
> **Đáp án:** Trên xe thương mại, Grace Period cho phép chìa đang trong quá trình chấm dứt hoàn thành nốt chuyến đi hiện tại để người lái không bị khóa kẹt giữa đường cao tốc. Mô hình học tập AutoKey Lite R2 chỉ điều khiển LED mô phỏng nên **không triển khai Grace Period**: ngay sau mốc `T1` (và sau khi hoàn thành khung CAN đang dở nếu có), mọi lần xác thực tiếp theo lập tức bị từ chối `REVOKED`.
:::
