# Chương 4: Pair — Quy trình đăng ký Owner qua BLE và NFC

:::objectives Chương 4
Sau khi hoàn thành chương này, bạn sẽ nắm chắc giai đoạn đầu tiên và quan trọng nhất của vòng đời Digital Key:
1. Hiểu vì sao **Owner Pairing** là *"nền tảng của mọi sự tin cậy"* — biến xe chưa có chủ (`Un-owned`) thành xe cá nhân (`Private`) và cho phép mọi hoạt động ngoại tuyến cũng như chia sẻ Friend về sau *(Bắt buộc hiểu)*.
2. Trình bày trọn vẹn **5 giai đoạn Owner Pairing** theo FORVIA HELLA *(PDF tr. 50–54)* và giải thích rõ vai trò tách biệt giữa **OEM Server**, **mã ghép 8 chữ số**, **verifier `(w0, L)`** và **passkey BLE 6 chữ số** *(Bắt buộc hiểu)*.
3. Lần theo chính xác từng thông điệp của quy trình **Pair qua BLE** (`INFO → OFFER → SHARE → CONFIRM → BIND → STATUS/enrolled/ACTIVATE`) và **Pair qua NFC hai lần chạm** (`staged` → nhấc máy → `CHECK_OWNER` → `tracking`) trong mã nguồn AutoKey Lite R2 *(Bắt buộc hiểu)*.
4. Giải thích được cơ chế **chống đoán mã bền qua mất điện** (3 lượt thử, `REISSUE_VERIFIER`), **khôi phục khi mất biên nhận giữa đường** (`candidate`, `CHECK_OWNER`), và ranh giới giữa chuẩn CCC với profile lab R2 *(Nên hiểu)*.
:::

---

## 4.1. Tại sao phải có Owner Pairing? [BẮT BUỘC HIỂU]

Hãy hình dung khoảnh khắc bạn vừa nhận mô hình `LED01` từ phòng thí nghiệm (hoặc nhận một chiếc ô tô mới tại đại lý). Lúc này:
- **Access ECU** đã tự sinh cặp khóa P-256 của riêng mình trong NVS `akl_r2`, nhưng hoàn toàn **chưa biết ai là chủ xe** (`state.owner === null`).
- **Điện thoại Android của bạn** đã tự sinh cặp khóa P-256 trong `AndroidKeyStore`, nhưng hoàn toàn **chưa biết khóa công khai của xe** (`owner === ""`).

Hai thiết bị hoàn toàn xa lạ! Nếu điện thoại chỉ kết nối BLE rồi gửi thẳng *"Này xe, hãy nhận tôi làm chủ nhé!"*, thì bất kỳ ai đi ngang bàn thử cũng có thể chiếm quyền chủ mô hình `LED01`.

:::concept Owner Pairing (Ghép đôi chủ xe)
- **Là gì?** Là nghi thức trao đổi khóa công khai được bảo vệ mật mã **diễn ra đúng một lần** khi gắn chiếc xe với điện thoại đầu tiên của chủ xe (hoặc khi đổi điện thoại mới / sau khi hủy ghép đôi toàn bộ) *(HELLA PDF tr. 50, 103)*.
- **Tại sao nó cần thiết?** Giải quyết đồng thời 4 bài toán gốc: (1) Chứng minh đúng người mua xe (chủ tài khoản hãng mới lấy được mã 8 chữ số); (2) Giới thiệu khóa công khai hai bên cho nhau trong kênh chống nghe lén/giả mạo; (3) Thiết lập gốc tin cậy để mọi thao tác mở khóa sau đó chạy **hoàn toàn ngoại tuyến**; (4) Thiết lập `Owner Key` làm gốc ký mọi chìa khóa Friend về sau *(HELLA PDF tr. 50)*.
- **Hoạt động thế nào?** Trải qua **5 giai đoạn chuẩn** *(HELLA PDF tr. 52–53, 104)*:
  1. **Prepare (Chuẩn bị):** Hãng xe gắn tài khoản chủ xe với chiếc xe, sinh mật khẩu 8 chữ số + `salt` + `check value` (verifier `w0, L`). Xe nhận verifier (qua telematics ở xe thật; qua nạp `factory.bin` ở R2); chủ xe nhận mật khẩu 8 số qua app đăng nhập tài khoản hãng.
  2. **Start (Bắt đầu):** Bật chế độ pairing trên xe (nhấn giữ nút vật lý trên Access ECU trong R2) và nhập mã 8 số trên điện thoại. *(Quy tắc CCC: tắt NFC trong lúc đang gõ mật khẩu để tránh chạm nhầm.)*
  3. **First Session (Phiên thứ nhất — SPAKE2+ & Tạo/Ghi khóa):** Hai bên chạy SPAKE2+ dựng kênh bảo mật từ mật khẩu 8 số (không bao giờ truyền mật khẩu đi), trao đổi và ghi nhận khóa công khai của nhau.
  4. **Second Session (Phiên thứ hai — Xác nhận giữ khóa & Yêu cầu Tracking):** Điện thoại chứng minh sở hữu khóa vừa đăng ký qua giao dịch đầu tiên (`AUTH0/AUTH1`), sau đó gửi chứng từ lên **Key Tracking Server** của hãng.
  5. **Finish (Hoàn tất kích hoạt):** Hãng ký trả **Key Tracking Receipt**; điện thoại chuyển biên nhận đó xuống xe để xe kích hoạt quyền sử dụng hoàn chỉnh (kích hoạt *immobiliser token* ở xe thật; gỡ cờ `awaitTracking` ở R2).
- **Nằm ở đâu & Dùng khi nào?** Phối hợp cả 3 thành phần: `R2/oem/server.mjs` (`provision`, `pin`, `enrolled`), `R2/mobile/ui.mjs` + `R2/core/phone.mjs` (`pairOwner`, `trackOwner`), và `R2/core/access.mjs` (`openVerifier`, `enroll`, `OP.STATUS`, `OP.ACTIVATE`). Chỉ chạy khi nhận xe mới, thay máy mới sau khi báo mất Owner, hoặc reset xưởng.
- **Nếu thiếu bước OEM gắn tài khoản hoặc thiếu bước Tracking?**
  - *Thiếu OEM gắn tài khoản:* Nếu bo Access tự in mã lên màn hình LCD cho bất kỳ ai nhìn thấy, khái niệm "tài khoản chủ xe" trở nên vô nghĩa *(docs/KIEM_CHUNG_R2.md)*.
  - *Thiếu bước Tracking (`awaitTracking`):* Hãng sẽ không biết khóa công khai nào đang thực sự làm Owner trên xe — dẫn đến không thể kiểm tra chữ ký Owner khi Owner mời Friend hay phát lệnh thu hồi sau này!
:::

---

## 4.2. Chuẩn bị từ phía OEM và phân biệt hai loại mã số [BẮT BUỘC HIỂU]

Trong AutoKey Lite R2, người quản trị xưởng thực hiện bước **Prepare** trên máy tính trước khi giao mô hình `LED01` cho sinh viên An *(R2/oem/server.mjs, R2/oem/prepare.ps1)*:

1. **Tạo tài khoản và cấp phát phiếu (`Manufacturer.account` & `Manufacturer.provision`):**
   - Lệnh `node oem/server.mjs account an` tạo tài khoản `an`, sinh bearer token ngẫu nhiên 32 byte (Base64URL 43 ký tự), nhưng trong `issuer.sqlite` **chỉ lưu mã băm `SHA-256(bearer)`** (`login:<hash>`).
   - Kỹ thuật viên đọc khóa công khai thực tế của ESP32-S3 từ UART boot log (`ECU public key ...`, dài 87 ký tự Base64URL cho 65 byte P-256), rồi chạy `prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu`.
   - Hàm `provision()` trong `R2/oem/server.mjs` (dòng 28–44) kiểm tra ECU chưa bị gán cho xe khác (`ecu:<pub>`), sinh (hoặc giữ lại) cặp khóa ký của hãng `issuer`, sinh PIN ngẫu nhiên 8 chữ số (`00000000`–`99999999`), sinh `salt` 16 byte, chạy `workshopVerifier(pin, salt)` tính `(w0, w1)` bằng `scrypt(N=4096, r=8, p=1, dkLen=80)`, rồi xuất phiếu JSON:
     `{ profile: 1, car: ecuPub, issuer: issuerPub, ticket: 1, salt, w0, L: w1·P }`
   - Sau đó `wipe(w0, w1)` xóa sạch bộ nhớ tạm và `nvs_partition_gen.py` đóng gói thành ảnh NVS **`factory.bin` (24 KiB)** nạp vào phân vùng chỉ đọc `akl_oem` tại địa chỉ **`0x530000`** trên ESP32-S3!
2. **Chủ xe xin mã 8 số (`op: 'pin'`):** Khi An đăng nhập app bằng token của mình và bấm *"Nhận mã Owner"*, `oem/server.mjs` kiểm tra `car.owner === actor && car.pin && !car.retired` rồi trả mã 8 chữ số. Nếu tài khoản của Bình xin mã cho `LED01`, server lập tức từ chối **`NO_ACCESS`** *(đã kiểm trong `R2/host/interop.mjs` dòng 42)*.

:::sec Đừng bao giờ nhầm lẫn hai con số hiển thị trên bàn thử! [BẮT BUỘC HIỂU]
- **Số 6 chữ số trên LCD ESP32-S3 (`BLE: xxxxxx`):** Là **BLE Passkey** của lớp bảo mật Bluetooth (`SMP` trong `radio.c`) dùng để Android tạo liên kết mã hóa **Bond** ở tầng vô tuyến. Có Bond Bluetooth **KHÔNG** có nghĩa là bạn có quyền Owner!
- **Số 8 chữ số lấy từ tài khoản OEM trên app:** Là **mật khẩu Owner Pairing** của lớp ứng dụng (**SPAKE2+** trong `workshop-pair.mjs`), dùng để chứng minh quyền chủ xe và ghi `state.owner` vào Access ECU.
:::

---

## 4.3. Luồng Pair qua BLE (1 phiên liên tục + Tracking) [BẮT BUỘC HIỂU]

Trên bàn thử, An nhấn giữ **nút vật lý `GPIO4`** trên ESP32-S3 trong **3 giây** (`board.c` dòng 177; nếu phát hiện dữ liệu R1 cũ thì giữ **8 giây** để xác nhận di trú `LOCAL_MIGRATION_REQUIRED`). Hàm `openVerifier()` (`access.mjs` dòng 46–57) kiểm tra:
- Chưa có Owner (`!state.owner`);
- Phiếu `factory` có `profile === 1`, khớp đúng khóa công khai của chính bo mạch (`f.car === b64.encode(this.car)`), đời phiếu `f.ticket` mới hơn đời đã dùng;
- Số lượt thử đã dùng trên đời phiếu này **`attempts < 3`** (nếu không → ném `REISSUE_VERIFIER`).
- Mở cửa sổ hợp lệ **`60 giây`** (`deadline = now + 60000`), LCD hiển thị `OWNER: OEM`.

Khi An bấm *"Ghép Owner"* (`actions.pair` trong `mobile/ui.mjs` dòng 93–95), Android hiện màn hình xác thực sinh trắc/PIN thiết bị (`DigitalKey.approve`), rồi gọi `pairOwner(..., 'BLE', true)` và `trackOwner(ble.send)` đi qua **7 gói tin nối tiếp trên kênh L2CAP CoC**:

| Bước | Lệnh (`OP`) | Chiều truyền | Nội dung & Kiểm tra mật mã thực tế trong R2 |
|---|---|---|---|
| **1** | `OP.INFO (1)` | Phone → Access | Access trả `82 byte`: `carPub (65 B) || mode (1 B = 3 workshop) || salt (16 B)`. App kiểm `mode === 3` và xác thực điểm `carPub` trên P-256. |
| **2** | `OP.OFFER (13)` | Phone → Access | **Trước khi phát**, Access **ghi bền `tries.used++` vào NVS** (`access.mjs` dòng 234)! Rồi chọn `y` ngẫu nhiên, tính `Y = y·P + w0·N`, trả `71 byte`: `parameters (6 B: N=4096, r=8, p=1) || Y (65 B)`. |
| **3** | `OP.SHARE (2)` | Phone → Access | Điện thoại chạy `scrypt(pin, salt)` tính `w0, w1`; chọn `x`, gửi `X = x·P + w0·M (65 B)`. Access tính `Z, V`, dẫn khóa `ceremonyKeys()`, trả **`M1 = CMAC(K1, X) (16 B)`**. |
| **4** | `OP.CONFIRM (3)` | Phone → Access | Điện thoại tự tính `Z, V`, dẫn `M1', M2, K_shared`. **Kiểm `M1 === M1'` trước!** Sai mã → dừng ngay (`WRONG_CODE`), không gửi `M2`. Đúng → gửi **`M2 = CMAC(K2, Y) (16 B)`**. Xe kiểm khớp, đặt `p.confirmed = true`. |
| **5** | `OP.BIND (4)` | Phone → Access | **Quan trọng:** App gọi `save('candidate', carPub)` **trước khi gửi `OP.BIND`**! Sau đó mã hóa `identity.pub` (65 B) bằng `box(K_shared, ctx, 'bind')` thành `93 B` gửi lên xe. Xe giải mã, kiểm tra khóa chưa bị `retired`, ghi NVS `{ owner, ticket, awaitTracking: true }`, đóng cửa sổ ghép, trả biên nhận mã hóa `box(..., 'receipt', sha256(ownerPub))`. App giải mã kiểm khớp rồi nâng `candidate → owner`. |
| **6** | `OP.STATUS (10)` + OEM `enrolled` | Phone ↔ Access ↔ OEM | `trackOwner()` xin xe ký chứng từ đăng ký (`generation(4) || ownerPub(65) || sig_car(64) = 133 B`). App gửi lên OEM `op: 'enrolled'`. OEM kiểm chữ ký của đúng xe, lưu `car.device = ownerPub`, **xóa sạch `car.pin = null`** để mã 8 số không dùng lại được nữa, và ký trả **`activation` (64 B)** bằng khóa riêng hãng `car.issuer`. |
| **7** | `OP.ACTIVATE (11)` | Phone → Access | App gửi `activation` (64 B) xuống Access. Access xác minh chữ ký bằng `factory.issuer` trong phân vùng chỉ đọc `akl_oem`, ghi NVS **`awaitTracking: false`**! Từ khoảnh khắc này, chủ xe mới được mở khóa LED! |

<figure class="diagram">
<svg viewBox="0 0 760 326" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="p4-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="p4-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/></marker>
    <marker id="p4-p" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto"><path d="M 0 1 L 10 5 L 0 9 z" fill="#4f46e5"/></marker>
  </defs>

  <!-- Actors -->
  <rect x="20" y="8" width="180" height="34" rx="5" fill="#4f46e5"/>
  <text x="110" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">OEM Server (PC)</text>
  <text x="110" y="35" text-anchor="middle" fill="#c7d2fe" font-size="7.3">R2/oem/server.mjs</text>

  <rect x="290" y="8" width="180" height="34" rx="5" fill="#0f2942"/>
  <text x="380" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Điện thoại Owner</text>
  <text x="380" y="35" text-anchor="middle" fill="#7dd3fc" font-size="7.3">ui.mjs + phone.mjs</text>

  <rect x="560" y="8" width="180" height="34" rx="5" fill="#0d7377"/>
  <text x="650" y="23" text-anchor="middle" fill="#fff" font-size="9" font-weight="700">Access ECU (ESP32-S3)</text>
  <text x="650" y="35" text-anchor="middle" fill="#a7f3d0" font-size="7.3">core/access.mjs + NVS</text>

  <!-- Lifelines -->
  <line x1="110" y1="42" x2="110" y2="318" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="380" y1="42" x2="380" y2="318" stroke="#94a3b8" stroke-dasharray="4,3"/>
  <line x1="650" y1="42" x2="650" y2="318" stroke="#94a3b8" stroke-dasharray="4,3"/>

  <!-- Phase 1: Prepare -->
  <rect x="12" y="48" width="736" height="44" rx="4" fill="#eef2ff" fill-opacity="0.55" stroke="#c7d2fe"/>
  <text x="18" y="61" fill="#312e81" font-size="7.6" font-weight="700">GIAI ĐOẠN 1 · PREPARE</text>
  <line x1="114" y1="68" x2="646" y2="68" stroke="#4f46e5" stroke-width="1.3" stroke-dasharray="4,2" marker-end="url(#p4-p)"/>
  <text x="380" y="64" text-anchor="middle" fill="#3730a3" font-size="7.7">provision() → nạp factory.bin (issuerPub, ticket, salt, w0, L) vào akl_oem</text>
  <line x1="376" y1="84" x2="114" y2="84" stroke="#4f46e5" stroke-width="1.3" marker-end="url(#p4-p)"/>
  <line x1="114" y1="88" x2="376" y2="88" stroke="#4f46e5" stroke-width="1.3" marker-end="url(#p4-p)"/>
  <text x="245" y="81" text-anchor="middle" fill="#3730a3" font-size="7.6">Bearer token (op='pin') ↔ nhận mã PIN 8 chữ số</text>

  <!-- Phase 2-3: Start + SPAKE2+ + BIND -->
  <rect x="12" y="98" width="736" height="132" rx="4" fill="#f0f9ff" fill-opacity="0.6" stroke="#bae6fd"/>
  <text x="18" y="111" fill="#0369a1" font-size="7.6" font-weight="700">GIAI ĐOẠN 2–3 · START, SPAKE2+ &amp; BIND (TRÊN KÊNH BLE L2CAP CoC)</text>
  <text x="650" y="111" text-anchor="middle" fill="#92400e" font-size="7.4" font-weight="700">Giữ nút GPIO4 3s → openVerifier() (60s)</text>

  <line x1="384" y1="126" x2="646" y2="126" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#p4-b)"/>
  <text x="515" y="122" text-anchor="middle" fill="#1e3a8a" font-size="7.7">① OP.INFO → trả carPub (65 B), mode=3, salt (16 B)</text>

  <line x1="384" y1="145" x2="646" y2="145" stroke="#0f766e" stroke-width="1.3" marker-end="url(#p4-g)"/>
  <text x="515" y="141" text-anchor="middle" fill="#0f766e" font-size="7.7">② OP.OFFER → NVS tries.used++ (&lt;3), trả scrypt params + Y</text>

  <line x1="384" y1="164" x2="646" y2="164" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#p4-b)"/>
  <text x="515" y="160" text-anchor="middle" fill="#1e3a8a" font-size="7.7">③ OP.SHARE(X) → Access tính Z, V → trả M1 = CMAC(K1, X)</text>

  <line x1="384" y1="183" x2="646" y2="183" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#p4-b)"/>
  <text x="515" y="179" text-anchor="middle" fill="#1e3a8a" font-size="7.7">④ Phone kiểm M1 đúng → gửi OP.CONFIRM(M2 = CMAC(K2, Y))</text>

  <rect x="280" y="191" width="200" height="15" rx="3" fill="#fef3c7" stroke="#d97706"/>
  <text x="380" y="201" text-anchor="middle" fill="#92400e" font-size="7.3" font-weight="700">App lưu candidate = carPub trước khi BIND</text>

  <line x1="384" y1="219" x2="646" y2="219" stroke="#0f766e" stroke-width="1.4" marker-end="url(#p4-g)"/>
  <text x="515" y="215" text-anchor="middle" fill="#065f46" font-size="7.7" font-weight="700">⑤ OP.BIND(box(ownerPub)) → NVS owner + awaitTracking=true → receipt</text>

  <!-- Phase 4-5: Track & Activate -->
  <rect x="12" y="236" width="736" height="80" rx="4" fill="#ecfdf5" fill-opacity="0.65" stroke="#a7f3d0"/>
  <text x="18" y="249" fill="#065f46" font-size="7.6" font-weight="700">GIAI ĐOẠN 4–5 · TRACK KEY &amp; ACTIVATE (BẮT BUỘC TRƯỚC KHI MỞ ĐÈN LED)</text>

  <line x1="384" y1="264" x2="646" y2="264" stroke="#0f766e" stroke-width="1.3" marker-end="url(#p4-g)"/>
  <text x="515" y="260" text-anchor="middle" fill="#065f46" font-size="7.7">⑥ OP.STATUS → Access ký chứng từ enrolled (133 B)</text>

  <line x1="376" y1="283" x2="114" y2="283" stroke="#4f46e5" stroke-width="1.4" marker-end="url(#p4-p)"/>
  <text x="245" y="279" text-anchor="middle" fill="#312e81" font-size="7.6" font-weight="700">op='enrolled'(receipt) → OEM lưu device, xóa PIN, ký activation (64 B)</text>

  <line x1="384" y1="305" x2="646" y2="305" stroke="#0f766e" stroke-width="1.5" marker-end="url(#p4-g)"/>
  <text x="515" y="301" text-anchor="middle" fill="#065f46" font-size="7.8" font-weight="700">⑦ OP.ACTIVATE(activation) → kiểm factory.issuer → awaitTracking = false ✓</text>
</svg>
<figcaption>Hình 4.1: Trình tự đầy đủ 5 giai đoạn Owner Pairing qua BLE trong AutoKey Lite R2 (tham chiếu HELLA PDF tr. 52–54).</figcaption>
</figure>

---

## 4.4. Luồng Pair qua NFC bằng hai lần chạm độc lập [BẮT BUỘC HIỂU]

Theo bài giảng FORVIA HELLA *(HELLA PDF tr. 52–53, 104)*, ghép Owner qua NFC diễn ra trong **hai phiên vật lý tách biệt có một lần nhấc điện thoại ở giữa**: phiên 1 làm việc với *Digital Key Framework* để chạy SPAKE2+ và tạo/ghi khóa; phiên 2 làm việc với *Digital Key Applet* để chạy giao dịch xác thực đầu tiên (`AUTH0/AUTH1`) rồi lấy tracking receipt.

AutoKey Lite R2 tái hiện trung thực mô hình hai lần chạm này qua 3 tệp: `PairMailbox.java`, `OwnerCard.java` / `CardProtocol.java`, và `R2/access/main/reader.c`:

1. **Chạm lần một (`actions.pairTap` trong `ui.mjs`):**
   - Người dùng lấy mã 8 số, mở cửa sổ trên Access ECU, bấm *"Ghép NFC · chạm lần một"* và đặt điện thoại lên đầu đọc PN532.
   - `reader.c` gửi `SELECT AID`. Vì `PairMailbox` đang có gói chờ (`pending != null`), `PairMailbox.handle()` trả về byte **`80 ('P') + 90 00`**, báo hiệu phiên commissioning.
   - `reader.c` bật cờ `commissioning = true` và chạy vòng lặp `pair_step()` (mỗi `25 ms`): gửi APDU `INS 0x75` để lấy từng khung từ `pairOwner(nfcSend, ..., 'NFC', true)` (`INFO → OFFER → SHARE → CONFIRM → BIND`), đẩy vào `board_exchange("NFC", lease, ...)`, rồi gửi phản hồi lại app qua `INS 0x76`.
   - **Khác biệt then chốt tại `OP.BIND` trên kênh `'NFC'` (`access.mjs` dòng 264–266):** Thay vì ghi thẳng `state.owner`, Access ghi **`state.staged = { key, ticket }`** vào NVS và đánh dấu `link.staging = true`! Vì sao? Vì trong cùng một lần chạm đó, **không cho phép tự xác nhận chính mình** (`access.mjs` dòng 149: `!s.staging`) — bắt buộc phải có **lần chạm vật lý thứ hai**!
2. **Nhấc điện thoại lên:**
   - PN532 `Diagnose 0x06` báo mất thẻ → `reader_removed()` ngắt `lease`; Android gọi `OwnerCard.onDeactivated()` → `PairMailbox.reset()`.
   - Cả **`candidate`** trên Android lẫn **`staged`** trên ESP32-S3 đều **sống sót qua mất nguồn / reboot** *(kiểm chứng trong `test.mjs` dòng 126–139 và `interop.mjs` dòng 144–147)*.
3. **Chạm lần hai (`actions.confirmTap` trong `ui.mjs`):**
   - Người dùng bấm *"Xác nhận NFC · chạm lần hai"* → `DigitalKey.confirmNfc()` gọi `PairMailbox.arm()` chuẩn bị xác nhận.
   - Khi chạm máy lại, `PairMailbox.handle()` gọi `card.armConfirmation()`, `CardProtocol.process()` trả byte **`83 ('S') + 90 00`** cho lệnh `SELECT AID`.
   - `reader.c` đặt `confirming = true`, gửi `AUTH0` với **`purpose = 7`** (`ACT.CHECK_OWNER`), rồi `AUTH1` yêu cầu điện thoại chứng minh sở hữu khóa riêng ứng với khóa công khai `staged.key`.
   - Nếu hợp lệ, `access.mjs` (dòng 206–209) chuyển **`state.owner = staged.key; staged = null; awaitTracking = true`**, trả kết quả qua `INS 0x72`.
   - Ngay khi `INS 0x72` hoàn tất (`reader.c` dòng 37), `reader.c` **tự động chuyển tiếp ngay trên cùng lần chạm đó sang chế độ `commissioning = true`** (`PairMailbox` lúc này đã mở `selected = true` sau `confirmed()`) để `confirmTap` chạy nốt `trackOwner(nfcSend)` (`OP.STATUS → OEM enrolled → OP.ACTIVATE`) — hoàn tất kích hoạt chỉ trong đúng **2 lần chạm**! (Nếu rớt mạng PC lúc cuối, người dùng vẫn có thể bấm lại `confirmTap` hoặc `track` qua BLE để tiếp tục bước tracking.)

<figure class="diagram">
<svg viewBox="0 0 760 228" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <!-- Tap 1 -->
  <rect x="10" y="10" width="234" height="208" rx="7" fill="#fffbeb" stroke="#d97706" stroke-width="1.3"/>
  <rect x="10" y="10" width="234" height="26" rx="7" fill="#b45309"/>
  <text x="127" y="27" text-anchor="middle" fill="#fff" font-size="8.8" font-weight="700">LẦN CHẠM 1 · SPAKE2+ &amp; STAGED</text>
  <text x="20" y="52" fill="#1e293b" font-size="7.8">1. App bấm <tspan font-weight="700">pairTap</tspan> (nhập PIN 8 số)</text>
  <text x="20" y="68" fill="#1e293b" font-size="7.8">2. Reader SELECT → HCE trả <tspan font-weight="700">0x50 ('P')</tspan></text>
  <text x="20" y="84" fill="#1e293b" font-size="7.8">3. <tspan font-weight="700">PairMailbox</tspan> kéo/đẩy khung qua</text>
  <text x="30" y="96" fill="#334155" font-size="7.6">INS 0x75 (lấy lệnh) / INS 0x76 (trả đáp)</text>
  <text x="20" y="113" fill="#1e293b" font-size="7.8">4. Chạy INFO→OFFER→SHARE→CONFIRM</text>
  <text x="20" y="129" fill="#1e293b" font-size="7.8">5. App lưu bền <tspan font-weight="700">candidate = carPub</tspan></text>
  <text x="20" y="145" fill="#1e293b" font-size="7.8">6. OP.BIND: Access lưu bền <tspan font-weight="700">state.staged</tspan></text>
  <text x="30" y="158" fill="#92400e" font-size="7.5">(Chưa ghi state.owner; chặn CHECK_OWNER</text>
  <text x="30" y="170" fill="#92400e" font-size="7.5">trên cùng lease nhờ cờ link.staging=true)</text>
  <rect x="20" y="182" width="214" height="26" rx="4" fill="#fef3c7" stroke="#d97706"/>
  <text x="127" y="198" text-anchor="middle" fill="#92400e" font-size="7.8" font-weight="700">App báo: "Đã lưu khóa chờ. Hãy nhấc máy!"</text>

  <!-- Lift / Reboot gap -->
  <rect x="260" y="54" width="112" height="118" rx="7" fill="#f1f5f9" stroke="#64748b" stroke-dasharray="4,3"/>
  <text x="316" y="76" text-anchor="middle" fill="#0f2942" font-size="8.5" font-weight="700">NHẤC MÁY</text>
  <text x="316" y="92" text-anchor="middle" fill="#475569" font-size="7.4">Diagnose 0x06</text>
  <text x="316" y="105" text-anchor="middle" fill="#475569" font-size="7.4">→ reader_removed()</text>
  <text x="316" y="118" text-anchor="middle" fill="#475569" font-size="7.4">→ ngắt lease cũ</text>
  <line x1="274" y1="130" x2="358" y2="130" stroke="#cbd5e1"/>
  <text x="316" y="145" text-anchor="middle" fill="#065f46" font-size="7.4" font-weight="700">Bền qua mất nguồn:</text>
  <text x="316" y="159" text-anchor="middle" fill="#065f46" font-size="7.3">candidate &amp; staged</text>

  <!-- Tap 2 -->
  <rect x="388" y="10" width="362" height="208" rx="7" fill="#ecfdf5" stroke="#059669" stroke-width="1.3"/>
  <rect x="388" y="10" width="362" height="26" rx="7" fill="#065f46"/>
  <text x="569" y="27" text-anchor="middle" fill="#fff" font-size="8.8" font-weight="700">LẦN CHẠM 2 · CHỨNG MINH SỞ HỮU &amp; TRACKING</text>
  <text x="400" y="52" fill="#1e293b" font-size="7.8">1. App bấm <tspan font-weight="700">confirmTap</tspan> → <tspan font-weight="700">PairMailbox.arm()</tspan>, đặt máy lên PN532</text>
  <text x="400" y="68" fill="#1e293b" font-size="7.8">2. Reader SELECT → <tspan font-weight="700">CardProtocol</tspan> trả <tspan font-weight="700">0x53 ('S')</tspan> (chế độ xác nhận)</text>
  <text x="400" y="84" fill="#1e293b" font-size="7.8">3. <tspan font-weight="700">AUTH0 (0x70, purpose=7)</tspan>: trao đổi khóa tạm ECDH P-256</text>
  <text x="400" y="100" fill="#1e293b" font-size="7.8">4. <tspan font-weight="700">AUTH1 (0x71)</tspan>: điện thoại ký thử thách <tspan font-weight="700">ACT.CHECK_OWNER</tspan> bằng khóa riêng</text>
  <text x="400" y="116" fill="#1e293b" font-size="7.8">5. Access kiểm khớp <tspan font-weight="700">staged.key</tspan> → nâng lên <tspan font-weight="700">state.owner</tspan> (awaitTracking=true)</text>
  <text x="400" y="132" fill="#1e293b" font-size="7.8">6. <tspan font-weight="700">EXCHANGE (0x72)</tspan>: trả kết quả đã ký; app lưu <tspan font-weight="700">owner = candidate</tspan></text>
  <text x="400" y="148" fill="#1e293b" font-size="7.8">7. <tspan font-weight="700">Tự nối tiếp trên cùng lần chạm:</tspan> reader bật lại <tspan font-weight="700">0x75/0x76</tspan> chạy</text>
  <text x="410" y="161" fill="#065f46" font-size="7.7" font-weight="700">OP.STATUS → OEM enrolled → OP.ACTIVATE → awaitTracking = false ✓</text>
  <rect x="400" y="176" width="338" height="32" rx="4" fill="#dcfce7" stroke="#15803d"/>
  <text x="569" y="190" text-anchor="middle" fill="#14532d" font-size="7.8" font-weight="700">Hoàn tất kích hoạt Owner qua NFC! Đã sẵn sàng chạm mở LED</text>
  <text x="569" y="202" text-anchor="middle" fill="#166534" font-size="7.2">(Từ lần chạm thứ 3 trở đi có thể tắt hoàn toàn Bluetooth và server OEM)</text>
</svg>
<figcaption>Hình 4.2: Quy trình ghép đôi Owner qua NFC bằng hai lần chạm độc lập trong AutoKey Lite R2 (tham chiếu HELLA PDF tr. 53).</figcaption>
</figure>

---

## 4.5. Chống đoán mã, Khôi phục sau lỗi và Ranh giới với chuẩn CCC [NÊN HIỂU]

### 4.5.1. Xử lý các tình huống lỗi thực tế trong bước Pair [BẮT BUỘC HIỂU]

Một hệ thống nhúng tốt không chỉ chạy đúng lúc thuận lợi (*happy path*), mà phải giữ nguyên tính toàn vẹn khi bị rút nguồn hay rớt sóng giữa chừng *(docs/KIEM_CHUNG_R2.md; R2/host/test.mjs)*:

| Tình huống sự cố | Dữ liệu còn lại ở hai phía | Cách R2 xử lý an toàn |
|---|---|---|
| **Nhập sai mã 8 số (1–2 lần)** | Điện thoại dừng trước `CONFIRM`; Access đã ghi `tries.used` vào NVS trước khi gửi `OFFER`. | Không lộ chữ số nào đúng; không ghi khóa dài hạn. Có thể thử lại nếu còn lượt (`< 3`). |
| **Quá 3 lượt thử chưa xong** | `state.tries.used === 3` lưu bền trong NVS `akl_r2`. | Kể cả khi **reboot hoặc mở lại cửa sổ**, `openVerifier()` vẫn từ chối `REISSUE_VERIFIER`. Quản trị phải chạy `prepare.ps1 -Rotate` tạo đời `ticket` mới và mã 8 số mới. |
| **Mất biên nhận ngay sau `OP.BIND`** | Access **đã ghi** `state.owner` vào NVS; App **đã kịp lưu** `candidate = carPub` trước khi gửi `BIND`, nhưng chưa kịp lưu `owner`. | Không bao giờ cho đăng ký Owner thứ hai! Chủ xe bấm *"Kiểm tra đăng ký sau mất kết nối"* (`actions.recover`): chạy `ACT.CHECK_OWNER` chứng minh giữ đúng khóa riêng → nâng `candidate → owner` rồi chạy `trackOwner()`. |
| **Mất kết nối / Lỗi ghi NVS lúc `BIND`** | Nếu rớt trước commit, `state.owner` vẫn `null`. Nếu NVS ghi lỗi (`save()` throw), `storageUncertain = true`. | Không bao giờ để sót "chủ mồ côi" (*orphan registration*). Nếu `storageUncertain = true`, ECU từ chối mọi giao dịch với lỗi `RECOVERY_REQUIRED` buộc kiểm tra lại. |

:::ccc Đối chiếu 5 quy tắc an toàn Owner Pairing (HELLA PDF tr. 54) với AutoKey Lite R2
1. **Không gửi mật khẩu đi:** Đạt đầy đủ qua SPAKE2+ (`workshop-pair.mjs`).
2. **Đóng kênh khi gặp bất kỳ lỗi nào:** Trong `board.c` (dòng 169), bất kỳ ngoại lệ nào từ `access.exchange` (`n < 0`) lập tức gọi `board_disconnect()` + `radio_close()`, đồng thời `cancelPair()` xóa sạch khóa tạm khỏi RAM.
3. **Giới hạn thời gian:** Cửa sổ ghép trên Access tự đóng sau `60 s`; phiên kết nối hết hạn sau `30 s` (`tick()`). *(CCC Bảng 6-5 khuyến nghị tối thiểu ~30 s toàn bộ, 20 s giai đoạn 4.)*
4. **Không hạ cấp & Tắt NFC lúc nhập mật khẩu:** R2 chưa triển khai cơ chế kiểm phiên bản framework chống hạ cấp đa đời của CCC và chưa tắt phần cứng NFC khi đang nhập ô text, nhưng `PairMailbox` chỉ mở nhận khung ghép sau khi người dùng đã nhập mã xong và xác thực sinh trắc/PIN (`approve`).
5. **Phần ngoài phạm vi R2:** Chuỗi chứng chỉ OEM/Device, lệnh `WRITE DATA`/`GET DATA` theo đúng byte TLV của CCC v4.1.0, thiết lập UWB ranging và ghép Head-Unit Bluetooth Classic.
:::

---

:::summary Kiến thức trọng tâm Chương 4
- **5 giai đoạn Pair:** *Prepare* (OEM gắn xe & tạo verifier) → *Start* (nút GPIO4 3s + nhập PIN 8 số) → *First Session* (SPAKE2+ & ghi khóa) → *Second Session* (xác nhận sở hữu & gửi OEM tracking) → *Finish* (xe kiểm tracking receipt & kích hoạt).
- **Xe không giữ PIN:** Phân vùng `akl_oem` chỉ lưu `(issuer, ticket, salt, w0, L)`; đếm cứng tối đa **3 lượt** bền qua reboot.
- **BLE vs NFC Pair:** BLE chạy 1 phiên liên tục (`BIND` ghi `owner`); NFC tách 2 lần chạm (`BIND` ghi `staged`, nhấc máy, lần 2 chạy `CHECK_OWNER` + `tracking`).
- **Khôi phục an toàn:** Lưu `candidate` trước `BIND` cho phép dùng `ACT.CHECK_OWNER` hoàn tất nếu mất biên nhận mà không bao giờ cấp Owner thứ hai.
:::

---

## 4.6. Câu hỏi tự kiểm tra Chương 4

:::qa Bộ 7 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Tại sao trong R2, Access ECU phải tăng và lưu `state.tries.used` vào NVS **trước khi gửi `OP.OFFER`**, chứ không đợi đến lúc điện thoại gửi sai `OP.CONFIRM` mới đếm?
> **Đáp án:** Nếu chỉ đếm khi nhận `OP.CONFIRM` sai, kẻ tấn công chỉ cần lấy `M1` từ phản hồi `OP.SHARE`, tự kiểm xem PIN đoán có khớp không rồi **rút nguồn hoặc ngắt kết nối BLE trước khi gửi `OP.CONFIRM`** — nhờ vậy chúng sẽ đoán vô hạn lần mà bộ đếm luôn bằng 0! Ghi bền `tries.used++` vào NVS ngay tại `OP.OFFER` (`access.mjs` dòng 234) khóa chặt lỗ hổng này *(test trong `test.mjs` dòng 155–167)*.

**Câu 2 [Bắt buộc hiểu]:** Nếu Access ECU đã ghi `state.owner` xong tại `OP.BIND`, nhưng điện thoại bị mất sóng đúng lúc chưa nhận được biên nhận `receipt`, dữ liệu nào cho phép chủ xe khôi phục đăng ký mà vẫn chặn máy lạ chiếm quyền?
> **Đáp án:** Trước khi gửi `OP.BIND`, ứng dụng đã lưu bền khóa công khai xe vào trường **`candidate`** (`phone.mjs` dòng 32), và khóa riêng của chủ xe đã tồn tại trong `AndroidKeyStore`. Chủ xe chỉ cần bấm *Khôi phục* (`actions.recover`) gửi lệnh `ACT.CHECK_OWNER` ký bằng chính khóa riêng đó. Access kiểm chữ ký khớp `state.owner` trả `RC.OK`, còn bất kỳ điện thoại lạ nào đều không có khóa riêng tương ứng nên bị từ chối.

**Câu 3 [Bắt buộc hiểu]:** Tại sao trong quy trình Pair xong (`OP.BIND`), nếu chưa chạy bước **Track Key (`OP.STATUS → enrolled → OP.ACTIVATE`)**, chủ xe vẫn chưa mở được đèn LED?
> **Đáp án:** Vì sau `OP.BIND` với phiếu OEM, Access đặt cờ `state.awaitTracking = true`. Khi xử lý bất kỳ lệnh nào trong `access.mjs` (dòng 182), nếu `awaitTracking` còn bật thì ECU chỉ cho phép `ACT.CHECK_OWNER` và từ chối mọi lệnh điều khiển với lỗi **`TRACKING_REQUIRED`**. Phải gửi đúng chữ ký `activation` do khóa riêng OEM ký (`OP.ACTIVATE`) để xác nhận hãng đã ghi nhận thiết bị Owner và xóa PIN cũ, lúc đó `awaitTracking` mới về `false`.

**Câu 4 [Nên hiểu]:** Khi ghép Owner qua NFC, vì sao R2 không cho hoàn tất cả `OP.BIND` lẫn `ACT.CHECK_OWNER` trong cùng một lần giữ điện thoại lên đầu đọc PN532?
> **Đáp án:** Theo quy trình NFC 2 phiên của workshop HELLA *(PDF tr. 53)*, lần chạm 1 chỉ ghi khóa vào trạng thái chờ (`state.staged`) và gắn cờ `link.staging = true` trên phiên hiện tại; dòng 149 `access.mjs` kiểm tra `!s.staging` nên chặn mọi lệnh xác nhận trên cùng lần chạm. Người dùng buộc phải nhấc máy (kết thúc `lease` vật lý) rồi chạm lần 2 để chứng minh khóa vẫn tồn tại và có thể dùng độc lập trong một phiên RF mới.

**Câu 5 [Bắt buộc hiểu]:** Khi nào thì cần chạy lệnh `prepare.ps1 -Rotate` trên PC? Có cần xóa toàn bộ bộ nhớ Flash (`erase-flash`) của ESP32-S3 không?
> **Đáp án:** Cần chạy `prepare.ps1 -Rotate` khi hết 3 lượt ghép thử (`REISSUE_VERIFIER`) hoặc khi cần cấp mã ghép mới cho điện thoại Owner thay thế sau khi thu hồi Owner cũ. **Tuyệt đối tránh `erase-flash`** vì sẽ xóa mất khóa xe và lịch sử thu hồi trong `akl_r2`; chỉ cần nạp riêng ảnh `factory.bin` mới vào đúng phân vùng `akl_oem` tại địa chỉ `0x530000` *(docs/KIEM_CHUNG_R2.md)*.

**Câu 6 [Nên hiểu]:** Vì sao sau khi `enrolled` thành công trên `oem/server.mjs`, server phải lập tức gán `car.pin = null`?
> **Đáp án:** Để mã ghép 8 chữ số chỉ dùng đúng một lần cho đời phiếu hiện tại. Sau khi xe đã có Owner và được tracking, mã PIN cũ không còn giá trị và không thể bị lấy lại từ API `op: 'pin'` nữa (`server.mjs` dòng 58).

**Câu 7 [Bắt buộc hiểu]:** Phân biệt nhanh mục đích của mã 6 số hiện trên LCD ESP32-S3 (`BLE: xxxxxx`) và mã 8 số lấy trong mục *Tài khoản hãng* trên app Android.
> **Đáp án:** Mã **6 số** là BLE Passkey phục vụ tầng Bluetooth (`SMP`) tạo liên kết **Bond** có mã hóa AES-CCM chống nghe lén/MITM ở tầng vô tuyến. Mã **8 số** là mật khẩu Owner Pairing phục vụ giao thức **SPAKE2+** ở tầng ứng dụng để chứng minh quyền chủ xe được OEM ủy quyền và đăng ký `state.owner`.
:::
