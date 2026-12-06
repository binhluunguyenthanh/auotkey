# Chương 7: Share — Quy trình chia sẻ Friend Key, Grant và Tracking

:::objectives Chương 7
Sau khi hoàn thành chương này, bạn sẽ hiểu rõ cơ chế chia sẻ chìa khóa an toàn giữa nhiều thiết bị mà vẫn giữ trọn nguyên tắc hoạt động ngoại tuyến của xe:
1. Giải thích tư tưởng cốt lõi của CCC Key Sharing: **"Chủ xe ký, xe kiểm tra"** — tại sao không bao giờ gửi khóa riêng của chủ xe cho người bạn *(Bắt buộc hiểu)*.
2. Trình bày 6 giai đoạn chia sẻ chìa khóa theo FORVIA HELLA *(PDF tr. 55–57)*, vai trò của **Relay Server**, **5 tùy chọn yếu tố thứ hai (Second Factor)**, và mở rộng **Fleet / Chia sẻ lại nhiều cấp (Release 4)** *(Nên hiểu)*.
3. Phân tích từng bước quy trình chia sẻ **Friend Key qua OEM Relay** (`invite → accept → inspect → deliver → collect → first-use`) và đường **QR trực tiếp** trong AutoKey Lite R2 *(Bắt buộc hiểu)*.
4. Đọc hiểu cấu trúc **108 byte của Grant `G2`**, cơ chế **chống chỉnh lùi đồng hồ (`ACT.TIME` / `state.floor`)** và chứng minh vì sao sao chép QR/grant sang điện thoại thứ ba vẫn không thể mở được đèn LED *(Bắt buộc hiểu)*.
:::

---

## 7.1. Nguyên lý cốt lõi: "Chủ xe ký, xe kiểm tra" [BẮT BUỘC HIỂU]

Giả sử sinh viên An là chủ mô hình `LED01`, muốn cho bạn Bình mượn mô hình để bật thử đèn LED trong **15 phút**, và **chỉ được mở cửa (`UNLOCK`), không được thử lệnh `START`**.

Một cách làm sai lầm phổ biến ở các dự án sinh viên là *"chép chìa khóa bí mật của An gửi qua Zalo cho Bình"*. Cách đó phá vỡ hoàn toàn bảo mật: một khi đã đưa khóa riêng của mình, An không thể giới hạn thời gian hay quyền hạn của Bình, và khi muốn thu hồi thì An buộc phải hủy luôn chìa khóa của chính mình!

:::concept Chia sẻ chìa khóa số (Friend Key Sharing)
- **Là gì?** Là cơ chế cấp phát cho người thứ hai một **danh tính mật mã hoàn toàn độc lập** kèm theo một **Giấy ủy quyền có chữ ký số của chủ xe (Attestation / Grant)** quy định rõ phạm vi lệnh và thời hạn sử dụng *(HELLA PDF tr. 55–56)*.
- **Tại sao nó cần thiết?** Cho phép mượn xe tạm thời (24 giờ, 15 phút), giới hạn quyền (chỉ mở cốp/mở cửa, không cho khởi động), thu hồi riêng từng người bạn mà không ảnh hưởng chủ xe, và đặc biệt là **xe hoàn toàn không cần Internet khi người bạn tới mở cửa lần đầu!**
- **Hoạt động thế nào trong chuẩn CCC (6 bước — HELLA PDF tr. 56, 105)?**
  1. **Invite:** Chủ xe chọn người bạn, chọn quyền và thời hạn → gửi lời mời (link) qua ứng dụng nhắn tin bất kỳ / Relay Server (mã hóa đầu cuối).
  2. **Sign request:** Điện thoại người bạn **tự sinh cặp khóa mới trong Secure Element của chính nó**, rồi gửi **khóa công khai** (+ chứng chỉ) quay lại chủ xe.
  3. **Import:** Điện thoại chủ xe dùng **Owner Private Key ký vào khóa công khai và quyền của bạn** (tạo *Attestation*) rồi chuyển qua Relay về máy bạn để nhập vào ví.
  4. **Track:** Máy người bạn đăng ký chìa khóa mới với máy chủ hãng xe (`trackKey`) nhận `slot ID` và yêu cầu yếu tố thứ hai (nếu có).
  5. **2nd Factor (Yếu tố thứ hai — HELLA tr. 57):** Vì đường link mời có thể bị chuyển tiếp nhầm người, hãng xe áp dụng thêm 1 trong 5 tùy chọn: *Mật khẩu chia sẻ* (hãng kiểm), *Có fob vật lý trong xe* (xe kiểm), *Online Sharing PIN* (mới từ v4.1, hãng kiểm), *Device PIN* (điện thoại người bạn tự so sánh, hãng không thấy — bắt buộc mọi hãng điện thoại hỗ trợ), hoặc *Kênh phê duyệt trước*.
  6. **First use (Lần dùng đầu tiên):** Khi bạn đến gần xe, điện thoại bạn xuất trình **Attestation có chữ ký Owner** cùng bằng chứng chứng minh mình đang giữ đúng khóa riêng tương ứng. Xe kiểm chữ ký bằng `Owner Public Key` đã lưu từ bước Pair, ghi nhận chìa bạn và cho phép mở cửa!
- **Mở rộng trong CCC Release 4 (v4.1.0 — HELLA tr. 55):** Bổ sung **Fleet / Service Keys** (máy chủ đội xe/thuê xe giữ khóa thay cho điện thoại chủ) và **Chia sẻ lại theo chuỗi (Re-sharing)** với hai bất biến cứng: hãng xe giới hạn độ sâu chuỗi, và *một chìa khóa con không bao giờ được cấp nhiều quyền hơn chìa khóa đã sinh ra nó*.
- **Áp dụng như thế nào trong AutoKey Lite R2?** R2 triển khai trọn vẹn luồng 6 bước thu gọn cho Friend Key qua dịch vụ OEM cục bộ (`R2/oem/server.mjs`), đồng thời giữ lại đường trao đổi QR trực tiếp hai máy đứng cạnh nhau (`mobile/ui.mjs`), với hai danh tính Keystore độc lập, bằng chứng sở hữu khóa (*Proof-of-Possession*), Grant `G2` ký ES256, đồng hồ chống chỉnh lùi và tracking lần dùng đầu tiên `OP.FIRST_USE`!
- **Nếu thiếu chữ ký của Owner hoặc thiếu bước Proof-of-Possession?** Thiếu chữ ký Owner: kẻ tấn công tự bịa giấy quyền cho mình. Thiếu Proof-of-Possession ở bước nhận lời mời: một kẻ đánh cắp mã mời có thể gửi khóa công khai của người khác hoặc gian lận danh tính trước khi Owner ký.
:::

---

## 7.2. Quy trình chia sẻ Friend Key trong AutoKey Lite R2 [BẮT BUỘC HIỂU]

### 7.2.1. Con đường chuẩn theo workshop: Qua OEM Relay (`R2/oem/server.mjs`) [BẮT BUỘC HIỂU]

Trong R2, cả An (tài khoản `an`) và Bình (tài khoản `binh`) đều cài ứng dụng trên hai điện thoại riêng (hoặc hai tiến trình `CardPeer.java` độc lập trên bộ test host `interop.mjs`). Mỗi máy đã tự sinh cặp khóa P-256 riêng trong `AndroidKeyStore` (`owner.pub !== friend.pub`). Quá trình chia sẻ gồm **6 bước chặt chẽ**:

1. **Bước 1 — Owner tạo lời mời đích danh (`actions.invite` → OEM `op: 'invite'`):**
   - An xác thực màn hình (`approve`), nhập tên tài khoản nhận (`binh`).
   - `oem/server.mjs` (dòng 60–64) kiểm tra: An đúng là chủ xe, xe đã có `car.device` (đã kích hoạt tracking), chưa bị `retired`, `friend !== owner` và tài khoản `binh` có tồn tại.
   - Server sinh mã mời ngẫu nhiên `invite` (32 byte Base64URL) và gắn cứng `{ car: 'LED01', friend: 'binh', device: car.device }`. An chuyển chuỗi `invite` này cho Bình qua kênh riêng.
2. **Bước 2 — Friend chứng minh sở hữu khóa (`actions.join` → OEM `op: 'accept'`):**
   - Bình nhập mã `invite`, xác thực màn hình trên máy Bình.
   - App Bình gọi `oem('vehicle')` lấy khóa công khai xe `ecu`, sau đó dùng **khóa riêng trong Keystore của Bình** ký vào thông điệp:
     `sig = sign(friendKey, signedData('accept', ecu || invite))`
   - Gửi `(public: friendPub, signature: sig)` lên OEM `op: 'accept'`.
   - `oem/server.mjs` (dòng 68–72) kiểm tra **đúng tài khoản `binh`**, kiểm chữ ký `verify(friendPub, ...)` khớp 100% (chứng minh Bình thật sự nắm khóa riêng ứng với `friendPub`), rồi khóa cứng `i.public = friendPub` (không cho đổi sang khóa khác: `KEY_CHANGED`)!
3. **Bước 3 — Owner kiểm tra khóa Friend, đặt thời hạn và ký Grant (`actions.deliver` → OEM `op: 'deliver'`):**
   - App An gọi `oem('inspect')` tải `friendPub` đã được OEM xác minh; hiển thị vân tay 8 byte của Bình ngay trong hộp thoại xác thực màn hình: `"Cho phép mở cửa trong 15 phút · <fingerprint>"`.
   - Hàm `issueGrant()` (`R2/core/phone.mjs`, dòng 40–43) dựng cấu trúc nhị phân `G2` dài **108 byte** với `grantId = random(16)`, **`mask = ACT.UNLOCK (2)`**, `start = nowUnix`, `end = start + 60 * minutes`, rồi gọi Keystore của An ký ES256 (`64 byte`) đóng gói thành chuỗi JWS Compact `eyJhbGciOiJFUzI1NiJ9.<108B>.<64B>`.
   - Gửi lên OEM `op: 'deliver'`. `oem/server.mjs` (dòng 78–83) **tự kiểm tra chữ ký của An khớp với `car.device`**, kiểm `g.key === i.public` và `g.car === id(ecu)`, rồi lưu `i.grant` và `i.grantId` (chống cấp đè `ALREADY_DELIVERED`).
4. **Bước 4 — Friend nhận giấy quyền (`actions.collect` → OEM `op: 'collect'`):**
   - Bình bấm *"Friend nhận chìa"*. App tải `{ car, grant }`, tự kiểm tra `grantFields`: đúng khóa công khai của máy mình (`p.key === identity.pub`) và đúng xe (`p.car === id(car)`), xác thực màn hình rồi lưu vào `SharedPreferences("r2", "friend")`. *(Lưu ý: `DigitalKey.save()` cấm tuyệt đối một máy vừa là Owner vừa là Friend — `IDENTITY_CONFLICT`!)*
5. **Bước 5 — Đặt đồng hồ xe và Lần dùng đầu tiên (`ACT.TIME` + `OP.PRESENT/BEGIN/PROOF`):**
   - Để Access ECU kiểm tra được thời hạn `[start, end]`, Owner phải gửi lệnh đặt giờ **`ACT.TIME`** (4 byte Unix timestamp, được ký bằng khóa Owner).
   - Khi Bình tới gần mô hình (qua BLE hoặc chạm NFC), máy Bình xuất trình Grant 172 byte (`OP.PRESENT` hoặc `INS 0x74`), sau đó chứng minh giữ khóa riêng của Bình (`OP.PROOF`). Access kiểm chữ ký Owner trên Grant, kiểm chữ ký Bình trên `tx`, kiểm `Access.policy()` → **bật LED `PC13`** và **ghi bền `grant.id` vào mảng `state.seen`** trong NVS `akl_r2` (tối đa 96 mục, `access.mjs` dòng 186–189)!
6. **Bước 6 — Báo bằng chứng lần dùng đầu cho OEM (`actions.trackFriend` → `OP.FIRST_USE` → OEM `op: 'activated'`):**
   - Sau khi xe đã gặp Bình ít nhất 1 lần, Owner (hoặc Friend) gọi `OP.FIRST_USE(grantId)` tới Access ECU.
   - Access kiểm tra `grantId` có trong `state.seen`, rồi dùng **khóa riêng của xe** ký biên nhận `sign(ecuKey, signedData('first-use', carPub || grantId))` (64 byte).
   - App gửi biên nhận lên OEM `op: 'activated'`; OEM kiểm chữ ký của đúng ECU và đánh dấu `i.active = true` *(docs/KIEM_CHUNG_R2.md)*!

<figure class="diagram">
<svg viewBox="0 0 760 302" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="s7-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="s7-p" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#4f46e5"/></marker>
    <marker id="s7-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
  </defs>

  <!-- 4 Actors -->
  <rect x="14" y="8" width="144" height="32" rx="5" fill="#0f2942"/>
  <text x="86" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">Owner (An)</text>
  <text x="86" y="34" text-anchor="middle" fill="#7dd3fc" font-size="7">Keystore Owner</text>

  <rect x="206" y="8" width="154" height="32" rx="5" fill="#4f46e5"/>
  <text x="283" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">OEM Relay (PC)</text>
  <text x="283" y="34" text-anchor="middle" fill="#c7d2fe" font-size="7">oem/server.mjs</text>

  <rect x="408" y="8" width="148" height="32" rx="5" fill="#0369a1"/>
  <text x="482" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">Friend (Bình)</text>
  <text x="482" y="34" text-anchor="middle" fill="#bae6fd" font-size="7">Keystore Friend riêng</text>

  <rect x="600" y="8" width="146" height="32" rx="5" fill="#0d7377"/>
  <text x="673" y="23" text-anchor="middle" fill="#fff" font-size="8.6" font-weight="700">Access ECU</text>
  <text x="673" y="34" text-anchor="middle" fill="#a7f3d0" font-size="7">Offline · state.seen</text>

  <line x1="86" y1="40" x2="86" y2="294" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="283" y1="40" x2="283" y2="294" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="482" y1="40" x2="482" y2="294" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="673" y1="40" x2="673" y2="294" stroke="#94a3b8" stroke-dasharray="4,3"/>

  <!-- Step 1 -->
  <line x1="90" y1="62" x2="279" y2="62" stroke="#4f46e5" stroke-width="1.3" marker-end="url(#s7-p)"/>
  <text x="184" y="58" text-anchor="middle" fill="#312e81" font-size="7.4" font-weight="700">① op='invite'(friend='binh') → mã invite</text>

  <line x1="90" y1="84" x2="478" y2="84" stroke="#64748b" stroke-width="1.2" stroke-dasharray="4,2" marker-end="url(#s7-b)"/>
  <text x="284" y="80" text-anchor="middle" fill="#475569" font-size="7.3">An gửi riêng mã invite cho Bình</text>

  <!-- Step 2 -->
  <line x1="478" y1="108" x2="287" y2="108" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#s7-b)"/>
  <text x="382" y="104" text-anchor="middle" fill="#1e3a8a" font-size="7.4" font-weight="700">② op='accept'(friendPub, sig_friend)</text>
  <text x="382" y="118" text-anchor="middle" fill="#4338ca" font-size="7">OEM kiểm đúng acc 'binh' &amp; chứng minh giữ khóa</text>

  <!-- Step 3 -->
  <line x1="90" y1="142" x2="279" y2="142" stroke="#4f46e5" stroke-width="1.4" marker-end="url(#s7-p)"/>
  <text x="184" y="138" text-anchor="middle" fill="#312e81" font-size="7.4" font-weight="700">③ op='inspect' → An ký Grant G2 (UNLOCK)</text>
  <line x1="90" y1="160" x2="279" y2="160" stroke="#4f46e5" stroke-width="1.4" marker-end="url(#s7-p)"/>
  <text x="184" y="156" text-anchor="middle" fill="#312e81" font-size="7.4">op='deliver'(grant JWS) → OEM kiểm sig_owner</text>

  <!-- Step 4 -->
  <line x1="287" y1="182" x2="478" y2="182" stroke="#1d4ed8" stroke-width="1.4" marker-end="url(#s7-b)"/>
  <text x="382" y="178" text-anchor="middle" fill="#1e3a8a" font-size="7.4" font-weight="700">④ op='collect' → Bình kiểm khớp máy &amp; lưu 'friend'</text>

  <!-- Step 5: Set Time & First Use -->
  <line x1="90" y1="208" x2="669" y2="208" stroke="#0f766e" stroke-width="1.3" stroke-dasharray="3,2" marker-end="url(#s7-g)"/>
  <text x="380" y="204" text-anchor="middle" fill="#065f46" font-size="7.4">An đặt giờ cho xe: ACT.TIME (lưu bền sàn state.floor chống chỉnh lùi)</text>

  <line x1="486" y1="234" x2="669" y2="234" stroke="#0f766e" stroke-width="1.6" marker-end="url(#s7-g)"/>
  <text x="577" y="230" text-anchor="middle" fill="#065f46" font-size="7.5" font-weight="700">⑤ Lần dùng đầu (BLE / NFC)</text>
  <text x="577" y="245" text-anchor="middle" fill="#047857" font-size="7">Xe kiểm sig_owner + sig_friend + hạn → bật LED + lưu seen</text>

  <!-- Step 6: First Use Tracking -->
  <line x1="669" y1="270" x2="90" y2="270" stroke="#0f766e" stroke-width="1.4" marker-end="url(#s7-g)"/>
  <text x="380" y="266" text-anchor="middle" fill="#065f46" font-size="7.4" font-weight="700">⑥ OP.FIRST_USE(grantId) → Access ký biên nhận 'first-use' (64 B)</text>
  <line x1="90" y1="288" x2="279" y2="288" stroke="#4f46e5" stroke-width="1.4" marker-end="url(#s7-p)"/>
  <text x="184" y="284" text-anchor="middle" fill="#312e81" font-size="7.4" font-weight="700">op='activated'(receipt) → OEM đánh dấu active=true ✓</text>
</svg>
<figcaption>Hình 7.1: Sơ đồ tuần tự 6 bước chia sẻ Friend Key qua OEM Relay tới lần dùng đầu tiên và Tracking trong AutoKey Lite R2.</figcaption>
</figure>

### 7.2.2. Cấu trúc 108 byte của Grant `G2` và Đồng hồ chống chỉnh lùi [BẮT BUỘC HIỂU]

Giấy ủy quyền `G2` (`R2/core/wire.mjs` dòng 60–68) là một cấu trúc nhị phân cố định **108 byte** được ký bằng khóa riêng của Owner thành chữ ký ES256 **64 byte** (tổng **172 byte** khi truyền xuống Access ECU):

<figure class="diagram">
<svg viewBox="0 0 760 116" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <rect x="8" y="8" width="744" height="100" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="25" fill="#0f2942" font-size="9" font-weight="700">CẤU TRÚC NHỊ PHÂN GRANT G2 (108 BYTE PAYLOAD + 64 BYTE CHỮ KÝ ES256 CỦA OWNER = 172 BYTE)</text>

  <rect x="18" y="36" width="48" height="34" fill="#e2e8f0" stroke="#475569"/><text x="42" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#0f172a">"G2"</text><text x="42" y="63" text-anchor="middle" font-size="6.8" fill="#475569">2 B</text>
  <rect x="66" y="36" width="90" height="34" fill="#dbeafe" stroke="#2563eb"/><text x="111" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#1e3a8a">id(car)</text><text x="111" y="63" text-anchor="middle" font-size="6.8" fill="#1d4ed8">16 B (SHA256)</text>
  <rect x="156" y="36" width="92" height="34" fill="#fef3c7" stroke="#d97706"/><text x="202" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#92400e">grantId</text><text x="202" y="63" text-anchor="middle" font-size="6.8" fill="#b45309">16 B (≠ 0x00)</text>
  <rect x="248" y="36" width="150" height="34" fill="#ecfdf5" stroke="#059669"/><text x="323" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#065f46">friendPubKey (P-256)</text><text x="323" y="63" text-anchor="middle" font-size="6.8" fill="#047857">65 B (04 ‖ x ‖ y)</text>
  <rect x="398" y="36" width="54" height="34" fill="#fae8ff" stroke="#9333ea"/><text x="425" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#6b21a8">mask</text><text x="425" y="63" text-anchor="middle" font-size="6.8" fill="#7e22ce">1 B (1..7)</text>
  <rect x="452" y="36" width="70" height="34" fill="#fff7ed" stroke="#ea580c"/><text x="487" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#9a3412">start</text><text x="487" y="63" text-anchor="middle" font-size="6.8" fill="#c2410c">4 B u32 BE</text>
  <rect x="522" y="36" width="70" height="34" fill="#fff7ed" stroke="#ea580c"/><text x="557" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#9a3412">end</text><text x="557" y="63" text-anchor="middle" font-size="6.8" fill="#c2410c">4 B (&gt;start)</text>
  <rect x="592" y="36" width="150" height="34" fill="#fee2e2" stroke="#dc2626" stroke-width="1.3"/><text x="667" y="51" text-anchor="middle" font-size="7.6" font-weight="700" fill="#991b1b">ES256 Sig (Owner)</text><text x="667" y="63" text-anchor="middle" font-size="6.8" fill="#b91c1c">64 B (r ‖ s)</text>

  <text x="20" y="88" fill="#334155" font-size="7.6">• <tspan font-weight="700">Chống sửa hạn/quyền:</tspan> Sửa 1 bit của <tspan font-weight="700">mask/start/end</tspan> → chữ ký 64 B của Owner sai ngay (<tspan font-weight="700">INVALID_GRANT</tspan>).</text>
  <text x="20" y="100" fill="#334155" font-size="7.6">• <tspan font-weight="700">Chống chuyển tay QR:</tspan> Chép sang máy thứ 3 → máy thứ 3 không có khóa riêng ứng với <tspan font-weight="700">friendPubKey</tspan> → không ký được <tspan font-weight="700">OP.PROOF</tspan>!</text>
</svg>
<figcaption>Hình 7.2: Chi tiết 172 byte của một Grant Friend có chữ ký ES256 trong <code>R2/core/wire.mjs</code>.</figcaption>
</figure>

**Cơ chế đồng hồ chống chỉnh lùi (`ACT.TIME` & `state.floor` — `access.mjs` dòng 100, 192–195):**
Vì bo ESP32-S3 không có mạch đồng hồ thời gian thực (RTC) chạy pin cúc áo riêng, mỗi khi mất điện khởi động lại, `this.clock` bằng `null`.
- Khi Owner gửi `ACT.TIME` mang `unix` (4 byte giây kể từ 1970), Access kiểm tra **`unix >= Math.max(this.state.floor, this.unix() ?? 0)`** — nếu thấp hơn sàn lưu bền `state.floor` sẽ từ chối **`CLOCK_ROLLBACK`** (chống chỉnh lùi giờ để hồi sinh chìa đã hết hạn!).
- Nếu hợp lệ, Access lưu bền `state.floor = unix` vào NVS và đặt đồng hồ chạy trên RAM `this.clock = { unix, at: now }`. Sau reboot, Owner cần bấm *"Đặt giờ cho Access"* trước khi một Friend còn hạn tiếp tục sử dụng được (nếu chưa đặt giờ, Friend nhận mã `RC.CLOCK = 4`).

*(Ghi chú thêm: AutoKey Lite R2 cũng giữ lại đường **chia sẻ QR trực tiếp** ở mục "Chia chìa Friend" trong `mobile/ui.mjs` khi hai người đứng cạnh nhau: Friend bấm `myqr` hiện QR khóa công khai → Owner quét `scan` và **bắt buộc bấm `inspect` đối chiếu vân tay 8 byte** trước khi `issue` sinh QR grant cho Friend quét `accept`.)*

---

:::summary Kiến thức trọng tâm Chương 7
- **Nguyên tắc vàng:** *"Chủ xe ký, xe kiểm tra"* — Friend luôn tự sinh cặp khóa riêng trong Keystore máy mình; Owner không bao giờ chia sẻ khóa riêng Owner.
- **6 bước Share trong R2:** `invite` (gắn tài khoản đích) → `accept` (Friend ký chứng minh giữ khóa) → `inspect`/`deliver` (Owner ký Grant `G2` 108 B bằng ES256) → `collect` → `ACT.TIME` + lần dùng đầu (lưu `state.seen`) → `OP.FIRST_USE` + `activated`.
- **An toàn của Grant `G2`:** Ràng buộc cứng `id(car)`, `grantId`, `friendPubKey`, `mask` (`UNLOCK=2`), `[start, end]`, bảo vệ bằng chữ ký Owner và sàn thời gian chống chỉnh lùi `state.floor`.
:::

---

## 7.3. Câu hỏi tự kiểm tra Chương 7

:::qa Bộ 6 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Nếu Friend (Bình) chụp màn hình mã QR chứa Grant hoặc chép chuỗi JWS của Grant rồi gửi cho người thứ ba (Cường), Cường có mở được đèn LED không? Vì sao?
> **Đáp án:** Không mở được. Chuỗi Grant `G2` chứa khóa công khai của Bình (`friendPubKey`) đã được An ký cố định. Khi sử dụng, Access ECU dùng chính `friendPubKey` trong Grant để kiểm tra chữ ký thử thách `OP.PROOF` (dòng 166 `access.mjs`). Máy của Cường không chứa khóa riêng tương ứng của Bình (vốn bị khóa chặt trong `AndroidKeyStore` của máy Bình), nên máy Cường bị app tự chặn (`WRONG_GRANT`) và kể cả giả lập gói tin cũng không tạo nổi chữ ký hợp lệ.

**Câu 2 [Bắt buộc hiểu]:** Nếu Bình tự giải mã Base64URL của chuỗi Grant `G2`, sửa 4 byte trường `end` để gia hạn thêm 10 ngày hoặc đổi `mask` từ `2 (UNLOCK)` thành `7 (UNLOCK+LOCK+START)` rồi gửi lên Access ECU, điều gì xảy ra?
> **Đáp án:** Tại bước `OP.PRESENT` (`access.mjs` dòng 153), Access ECU gọi `verify(state.owner, payload, sig)` kiểm tra chữ ký 64 byte của Owner trên đúng 108 byte payload. Sửa dù chỉ 1 bit làm chữ ký Owner sai hoàn toàn và ECU lập tức từ chối **`INVALID_GRANT`**.

**Câu 3 [Bắt buộc hiểu]:** Giải thích vai trò của sàn thời gian `state.floor` trong `R2/core/access.mjs`. Vì sao sau khi Access ECU mất điện khởi động lại, Friend có grant còn hạn lại nhận mã lỗi `RC.CLOCK (4)`?
> **Đáp án:** ESP32-S3 không có pin RTC duy trì thời gian thực khi mất nguồn nên sau reboot `this.clock === null`. Để ngăn việc kiểm tra sai hạn dùng `[start, end]`, `Access.policy()` từ chối bằng `RC.CLOCK` cho đến khi Owner gửi lệnh `ACT.TIME` đã ký. Sàn `state.floor` lưu bền trong NVS đảm bảo thời gian đặt mới không bao giờ nhỏ hơn mốc đã từng thấy (`CLOCK_ROLLBACK`), ngăn hồi sinh grant hết hạn.

**Câu 4 [Nên hiểu]:** Trong luồng chia sẻ qua OEM Relay (`R2/oem/server.mjs`), bước `op: 'accept'` yêu cầu Friend ký `signedData('accept', ecu || invite)` nhằm mục đích gì?
> **Đáp án:** Đó là bước **chứng minh sở hữu khóa (Proof-of-Possession)**. Nó đảm bảo chính tài khoản `friend` được mời thật sự đang nắm giữ khóa riêng tương ứng với khóa công khai họ nộp lên, gắn chặt lời mời đó với đúng mã `invite` và đúng xe `ecu`, tránh việc nộp hộ khóa công khai của người khác.

**Câu 5 [Nên hiểu]:** Khi OEM báo `i.active = true` nhờ biên nhận `OP.FIRST_USE`, điều đó chứng minh được chính xác điều gì và CHƯA chứng minh được điều gì?
> **Đáp án:** Biên nhận `first-use` do Access ECU ký chứng minh rằng chìa khóa Friend mang đúng `grantId` đó đã **xuất trình và xác thực hợp lệ ít nhất một lần tại Access ECU**. Tuy nhiên, như `docs/KIEM_CHUNG_R2.md` lưu ý, muốn khẳng định đèn LED đã thực sự đổi trạng thái thì vẫn phải đối chiếu phản hồi từ Body ECU (`0x101`) và quan sát LED `PC13`.

**Câu 6 [Kiến thức mở rộng]:** Trong chuẩn CCC *(HELLA PDF tr. 57)*, tại sao cần yếu tố thứ hai (*Second Factor*) khi chia sẻ chìa khóa, và giữa *Online Sharing PIN* với *Device PIN* có điểm khác nhau cốt lõi nào?
> **Đáp án:** Vì link lời mời có thể gửi qua ứng dụng chat thông thường và bị chuyển tiếp nhầm cho người lạ; yếu tố thứ hai xác nhận đúng người bạn được mời. Khác biệt: với *Online Sharing PIN* (v4.1), máy chủ hãng xe là bên kiểm tra PIN; còn với *Device PIN* (mọi hãng điện thoại đều phải hỗ trợ), PIN được mã hóa gửi thẳng tới điện thoại người bạn tự so sánh nên **hãng xe không bao giờ nhìn thấy mã PIN**.
:::
