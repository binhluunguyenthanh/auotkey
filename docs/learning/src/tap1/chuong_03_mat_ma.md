# Chương 3: Mật mã học và Quản lý khóa trong Digital Key

:::objectives Chương 3
Sau khi hoàn thành chương này, dù bạn chưa từng học môn Mật mã học trước đây, bạn vẫn sẽ giải thích mạch lạc được:
1. Sự khác biệt bản chất giữa **mã hóa đối xứng**, **mật mã bất đối xứng**, **hàm băm (Hash)**, **mã xác thực thông điệp (MAC)** và **chữ ký số (Digital Signature)** *(Bắt buộc hiểu)*.
2. Nguyên lý đường cong elliptic **NIST P-256**, cách thỏa thuận khóa phiên **ECDH** và ký/xác minh **ECDSA (ES256)** trong AutoKey Lite R2 *(Bắt buộc hiểu)*.
3. Tại sao băm mã PIN đơn giản bị bẻ trong chưa đầy 1 giây, và cách **SPAKE2+ kết hợp scrypt & AES-CMAC** biến mã PIN 8 chữ số thành khóa chung mạnh mà không bao giờ gửi PIN đi *(Bắt buộc hiểu)*.
4. Vai trò của **HKDF** (tách khóa theo chiều), **AES-GCM** (mã hóa kèm xác thực toàn vẹn), **Nonce** và **AAD** *(Bắt buộc hiểu)*.
5. Sự khác nhau giữa **Secure Element (SE)**, **TEE**, **StrongBox** và **Android Keystore**, cũng như trả lời rành mạch câu hỏi *"Ai giữ bí mật nào?"* trên mô hình LED AutoKey Lite R2 *(Bắt buộc hiểu)*.
:::

---

## 3.1. Bức tranh toàn cảnh: Mật mã giải quyết những bài toán nào? [BẮT BUỘC HIỂU]

Khi điện thoại gửi lệnh bật đèn LED qua sóng BLE hay NFC, sóng vô tuyến phát tán trong không khí — **bất kỳ ai ngồi cạnh bàn thử cũng có thể thu lại toàn bộ các byte truyền đi**. Do đó, một hệ thống chìa khóa số phải bảo vệ được **4 tính chất an ninh độc lập**:

| Tính chất an ninh | Câu hỏi thực tế trên mô hình LED | Công cụ mật mã giải quyết trong R2 |
|---|---|---|
| **1. Tính bí mật (Confidentiality)** | Kẻ nghe lén sóng BLE/NFC có đọc được khóa công khai, grant Friend hay kết quả mở cửa không? | **AES-128-CCM** (Link Layer BLE) và **AES-256-GCM** (`box()` trong `wire.mjs`, `crypt()` trong `CardProtocol.java`) |
| **2. Tính toàn vẹn (Integrity)** | Nếu kẻ tấn công sửa 1 bit biến lệnh `UNLOCK` thành `START`, xe có phát hiện ra không? | **SHA-256**, **AES-GCM Tag (128-bit)**, **AES-CMAC**, và **chữ ký ECDSA** |
| **3. Tính xác thực (Authentication)** | Access ECU làm sao biết đúng điện thoại Owner ký lệnh; điện thoại làm sao biết đúng xe mình đang trả lời? | **ECDSA P-256 (ES256)** hai chiều (`sign`/`verify`) và **SPAKE2+** lúc ghép đôi |
| **4. Tính tươi mới (Freshness)** | Kẻ xấu ghi lại gói mở khóa hôm qua rồi phát lại hôm nay thì sao? | **Nonce ngẫu nhiên 16 byte** hai chiều + khóa tạm **ECDH** dùng một lần + bộ đếm tăng đơn điệu |

:::def Bảng giải thích nhanh 5 khái niệm nền tảng trước khi đi sâu
- **Khóa đối xứng (Symmetric Key):** Hai bên dùng **cùng một chìa khóa bí mật `K`** để vừa khóa (mã hóa) vừa mở (giải mã) — giống hai người có hai bản sao giống hệt nhau của cùng một chìa khóa két sắt. Ưu điểm: **rất nhanh** (phù hợp mã hóa dữ liệu thực tế như AES). Nhược điểm: *làm sao hai bên chưa từng gặp nhau có thể trao đổi được chìa khóa `K` ban đầu trên kênh không an toàn?*
- **Khóa bất đối xứng (Asymmetric / Public-Key Cryptography):** Mỗi thiết bị tự sinh **một cặp hai khóa gắn kết toán học**: **Khóa riêng (Private Key)** giữ kín tuyệt đối trong thiết bị, và **Khóa công khai (Public Key)** có thể phát rộng rãi cho mọi người. Khóa riêng dùng để **tạo chữ ký số** (hoặc góp phần tạo khóa chung); khóa công khai dùng để **kiểm tra chữ ký đó**.
- **Hàm băm (Cryptographic Hash — `SHA-256`):** Giống "máy xay dấu vân tay kỹ thuật số": đưa bất kỳ dữ liệu dài ngắn nào vào, luôn ra một chuỗi cố định **32 byte (256 bit)**. Có 3 tính chất: (1) *một chiều* (không tính ngược lại đầu vào), (2) *hiệu ứng thác lũ* (sửa 1 bit đầu vào → đầu ra đổi hoàn toàn), (3) *kháng đụng độ* (bất khả thi tìm hai đầu vào khác nhau ra cùng một mã băm). **Lưu ý:** Hàm băm **không có khóa bí mật**!
- **MAC (Message Authentication Code — `HMAC-SHA256`, `AES-CMAC`):** Là "dấu niêm phong có mật khẩu": giống hàm băm nhưng trộn thêm **một khóa bí mật đối xứng `K`**. Chỉ người giữ `K` mới tạo và kiểm được thẻ MAC.
- **Chữ ký số (Digital Signature — `ECDSA`):** Giống "con dấu riêng không thể làm giả": chỉ người giữ **Khóa riêng** mới ký được, nhưng **bất kỳ ai có Khóa công khai** đều kiểm tra được chữ ký có khớp văn bản hay không *(docs/KIEM_CHUNG_R2.md)*.
:::

---

## 3.2. Hàm băm (SHA-256), MAC (HMAC / AES-CMAC) và phân biệt với Chữ ký số [BẮT BUỘC HIỂU]

:::concept Hàm băm (Hash) và Mã xác thực thông điệp (MAC)
- **Là gì?**
  - **SHA-256** là hàm băm chuẩn FIPS 180-4 xuất 32 byte dùng để tạo "vân tay định danh" cho dữ liệu và nén bản ghi (*transcript*) trước khi ký.
  - **MAC** là thẻ xác thực kích thước ngắn (16 byte với **AES-CMAC-128** theo **RFC 4493**, hoặc 32 byte với **HMAC-SHA256**) chứng minh thông điệp không bị sửa và đến từ bên cùng giữ khóa bí mật `K`.
- **Tại sao cần phân biệt Hash, MAC và Chữ ký số?**
  - Nếu chỉ đính kèm `SHA-256(msg)`, kẻ tấn công sửa `msg` thành `msg'` rồi tự tính lại `SHA-256(msg')` là đánh lừa được bên nhận — vì ai cũng tính được SHA-256!
  - Nếu dùng `MAC(K, msg)`, kẻ tấn công không có `K` nên không giả mạo được. Tuy nhiên, vì *cả hai bên đều giữ cùng khóa `K`*, MAC **không dùng được cho kịch bản chia sẻ chìa khóa Friend** (nếu xe và Friend dùng chung khóa MAC thì Friend có thể tự tạo grant giả; còn với chữ ký số, chỉ Owner có khóa riêng ký grant, xe chỉ giữ khóa công khai Owner để kiểm chứng!).
- **Hoạt động như thế nào?**
  - `HMAC-SHA256(K, data)` băm lồng hai lớp khóa `K` với hằng số đệm `ipad/opad` và dữ liệu.
  - `AES-CMAC(K_16B, data)` (RFC 4493) chạy thuật toán mã khối AES-128 theo chuỗi CBC-MAC có khóa con đặc biệt `K1, K2` ở khối cuối, xuất ra thẻ 16 byte — đây là hàm xác nhận **bắt buộc trong SPAKE2+ của CCC Digital Key v4.1.0 §18.1** *(HELLA HTML P.75–76)*.
- **Nằm ở đâu & Dùng khi nào trong AutoKey Lite R2?**
  - `sha256` (`R2/core/wire.mjs`): tạo định danh xe 16 byte `id(key) = sha256(key).slice(0, 16)`, tính salt cho HKDF (`sha256(ctx)`), nén transcript `signedData(kind, transcript, data)` trước khi ký, và băm bearer token đăng nhập trên OEM server (`R2/oem/server.mjs`, dòng 10).
  - `cmac128(key, input)` (`R2/core/workshop-pair.mjs`, dòng 30–33, dùng `@stablelib/cmac` + `@stablelib/aes`): tạo và kiểm hai biên nhận xác nhận `M1` và `M2` dài 16 byte trong bước ghép đôi SPAKE2+ workshop; được kiểm chứng trực tiếp bằng vector chuẩn **RFC 4493** trong `R2/host/test.mjs` (dòng 149–150).
- **Nếu thiếu MAC trong SPAKE2+ hoặc dùng sai hàm băm?** Hai bên sẽ không phát hiện ra nhập sai mã PIN trước khi ghi khóa dài hạn vào NVS; kẻ giả mạo xe có thể đánh lừa điện thoại gửi khóa công khai hoặc ghi sai trạng thái.
:::

---

## 3.3. Đường cong Elliptic (ECC), P-256, ECDH và ECDSA (ES256) [BẮT BUỘC HIỂU]

Nhiều sinh viên ngại mật mã học vì nghe thấy chữ *"đường cong elliptic"*. Hãy theo đúng cách giảng cực kỳ dễ hiểu của tài liệu FORVIA HELLA *(HELLA HTML P.68–69)*: bạn **không cần chứng minh đại số trừu tượng**, chỉ cần nắm đúng **một "luật chơi bàn cờ"**.

### 3.3.1. "Bàn cờ" NIST P-256 và bài toán một chiều ECDLP [BẮT BUỘC HIỂU]

Đường cong **NIST P-256** (còn gọi là **`secp256r1`** hay `prime256v1`) là tập hợp các điểm `(x, y)` rời rạc thỏa mãn phương trình:

:::formula Phương trình đường cong NIST P-256 (FIPS 186-4 · HELLA HTML P.69)
<math display="block">
  <mrow>
    <msup><mi>y</mi><mn>2</mn></msup>
    <mo>≡</mo>
    <msup><mi>x</mi><mn>3</mn></msup>
    <mo>−</mo>
    <mn>3</mn><mi>x</mi>
    <mo>+</mo>
    <mi>b</mi>
    <mspace width="0.6em"/>
    <mo>(</mo><mtext>mod</mtext><mspace width="0.3em"/><mi>p</mi><mo>)</mo>
  </mrow>
</math>
<div style="font-size:8.4pt;color:#475569;margin-top:4pt;">
Trong đó: p = 2²⁵⁶ − 2²²⁴ + 2¹⁹² + 2⁹⁶ − 1 (số nguyên tố 256 bit); bậc nhóm n = <code>0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551</code>; cofactor h = 1; điểm sinh công khai <strong>G</strong> (ký hiệu <strong>P</strong> trong SPAKE2+).
</div>
:::

Trên "bàn cờ" P-256 có quy tắc cộng hai điểm và nhân một số nguyên `k` với một điểm (`k · G` = cộng `G` với chính nó `k` lần), tuân theo tính chất quen thuộc `a·G + b·G = (a + b)·G` và `a·(b·G) = (a·b)·G`. Toàn bộ an ninh của ECC, ECDH, ECDSA và SPAKE2+ chỉ dựa trên **một sự bất đối xứng toán học duy nhất**:
- **Chiều xuôi (rất dễ):** Biết khóa riêng là số nguyên ngẫu nhiên 32 byte `k` (`1 ≤ k < n`), tính khóa công khai là điểm `Q = k · G` chỉ mất vài mili-giây trên vi điều khiển ESP32-S3 hay điện thoại.
- **Chiều ngược (bất khả thi — ECDLP):** Nhìn vào điểm công khai `Q = (x_Q, y_Q)`, việc tìm ngược lại số bí mật `k` (*Elliptic Curve Discrete Logarithm Problem*) đòi hỏi khoảng `2¹²⁸` phép tính — bất khả thi với mọi siêu máy tính hiện nay.

Trong AutoKey Lite R2 (cũng như chuẩn CCC và SEC1), **mọi điểm công khai trên P-256 đều được biểu diễn ở dạng không nén dài đúng `65 byte`**:
`[0x04 (1 byte)] || [tọa độ x (32 byte big-endian)] || [tọa độ y (32 byte big-endian)]`
Đó là lý do trong `R2/core/wire.mjs` (dòng 27), hàm `validKey(key)` luôn kiểm tra `fixed(key, 65)`, `key[0] === 4` và gọi `assertValidity()` để chắc chắn điểm nhận được thật sự nằm trên đường cong P-256 (chống tấn công điểm ngoài đường cong — *invalid-curve attack*).

### 3.3.2. ECDH — Hai người xa lạ tạo cùng một bí mật chung trên sóng mở [BẮT BUỘC HIỂU]

:::concept ECDH (Elliptic Curve Diffie-Hellman)
- **Là gì?** Giao thức cho phép hai thiết bị (ví dụ Access ECU và điện thoại HCE) gửi cho nhau các điểm công khai trên đường truyền bị nghe lén, nhưng tự tính ra được **cùng một bí mật chung 32 byte** mà kẻ nghe lén không thể tính nổi.
- **Tại sao cần thiết?** Trong một lần chạm NFC mở khóa (`Standard Transaction`), đường truyền RF 13,56 MHz không được mã hóa ở tầng vật lý. Nếu truyền thẳng chữ ký, grant của Friend hay kết quả mở khóa dưới dạng rõ, kẻ đứng cạnh có thể nghe lén và theo dõi danh tính người dùng. ECDH lập tức dựng lên một **khóa phiên tươi mới chỉ sống vài trăm mili-giây** cho đúng cú chạm đó!
- **Hoạt động như thế nào?**
  1. Access ECU sinh khóa tạm ngẫu nhiên `e_car`, tính điểm công khai `E_car = e_car · G` (65 byte) rồi gửi cho điện thoại trong lệnh `AUTH0`.
  2. Điện thoại sinh khóa tạm ngẫu nhiên `e_phone`, tính `E_phone = e_phone · G` (65 byte) rồi gửi trả Access ECU.
  3. Access tính `S = e_car · E_phone = e_car · e_phone · G`; điện thoại tính `S = e_phone · E_car = e_phone · e_car · G`.
  4. Cả hai lấy tọa độ `x` (32 byte) của điểm `S` làm bí mật chung (`secret`), rồi **xóa ngay khóa riêng tạm `e_car`, `e_phone` khỏi RAM** → đảm bảo tính **bí mật chuyển tiếp (Forward Secrecy)**: dù sau này khóa dài hạn bị lộ, các phiên chạm cũ đã ghi âm vẫn không thể giải mã được!
- **Nằm ở đâu & Dùng khi nào trong AutoKey Lite R2?**
  - Phía Access ECU: `R2/core/nfc.mjs` (dòng 12 và 19): `eph = privateKey()`, `p256.getSharedSecret(r.eph, peer, true).slice(1)` (bỏ byte đầu `0x02/0x03` nén để lấy đúng 32 byte tọa độ `x`), rồi gọi ngay `wipe(r.eph)`.
  - Phía Android HCE: `R2/android/.../CardProtocol.java` (dòng 84–88): `KeyPairGenerator.getInstance("EC")` sinh `ep`, `KeyAgreement.getInstance("ECDH")` tính `secret = agree.generateSecret()` (32 byte).
  - Dùng trong **mọi phiên chạm NFC** (cả chạm mở cửa thông thường `purpose=1` và chạm lần 2 xác nhận Owner `purpose=7`).
- **Nếu thiếu ECDH trong phiên NFC?** Không có khóa phiên bí mật để mã hóa AES-GCM cho grant Friend, thử thách, chữ ký điện thoại và kết quả Body; mọi dữ liệu trên sóng RF đều bị phơi bày rõ.
:::

### 3.3.3. ECDSA (ES256) và cách R2 ký/xác minh chữ ký số [BẮT BUỘC HIỂU]

:::concept ECDSA trên P-256 với SHA-256 (thuật toán ES256)
- **Là gì?** Thuật toán chữ ký số dựa trên đường cong elliptic P-256 kết hợp hàm băm SHA-256. Khi đóng gói theo định dạng **JWS Compact Serialization** (RFC 7515), thuật toán này có tên định danh là **`ES256`**.
- **Tại sao cần thiết?** Để chứng minh *không thể chối cãi* rằng đúng chiếc điện thoại (giữ khóa riêng trong Android Keystore), đúng Access ECU (giữ `state.key`), hay đúng OEM Server (giữ `car.issuer`) đã phê duyệt chính xác một nội dung cụ thể (ví dụ lệnh `UNLOCK` cho đúng xe `LED01`, đúng kênh `BLE`, đúng `nonce`).
- **Hoạt động như thế nào trong AutoKey Lite R2?**
  - **Đầu vào trước khi ký (`jwsInput`):** Để đồng nhất giữa JavaScript (`R2/core/wire.mjs` dòng 34) và Java (`CardProtocol.java` dòng 42), mọi payload nhị phân `payload` đều được bọc theo chuẩn tiêu đề JWS cố định:
    `input = ASCII("eyJhbGciOiJFUzI1NiJ9." + Base64URL_no_pad(payload))`
    (Trong đó `eyJhbGciOiJFUzI1NiJ9` chính là chuỗi JSON `{"alg":"ES256"}` mã hóa Base64URL).
  - **Ký và định dạng chữ ký 64 byte (`r || s`):** Thuật toán tính `h = SHA-256(input)` rồi dùng khóa riêng tạo ra cặp hai số nguyên 32 byte `(r, s)` ghép thành mảng **64 byte thô (raw IEEE P1363 format)**.
    *Lưu ý kỹ thuật rất hay khi đọc mã nguồn:* API chuẩn `SHA256withECDSA` trên Android `AndroidKeyStore` trả về chữ ký định dạng **ASN.1 DER** (độ dài thay đổi 70–72 byte), nên `R2/android/.../Keys.java` (dòng 61–64) tự bóc tách `(r, s)` về đúng 64 byte thô; ngược lại khi Java xác minh chữ ký 64 byte từ ESP32-S3 gửi sang, `CardProtocol.verify()` (dòng 53–55) bọc `(r, s)` lại thành DER!
  - **Tách miền ký (Domain Separation — `signedData`):** Mọi chữ ký trong R2 đều gắn nhãn mục đích rõ ràng qua hàm `signedData(kind, transcript, data) = "AKL2/" + kind + "/" || SHA-256(transcript) || data` (`wire.mjs` dòng 80): `'car'`, `'phone'`, `'result'`, `'reader'`, `'enrolled'`, `'track'`, `'accept'`, `'first-use'`, `'oem'`, `'applied'`. Nhờ vậy chữ ký của mục đích này (ví dụ chứng minh xe `'car'`) **tuyệt đối không thể bị đánh tráo** dùng làm chữ ký cho mục đích khác (ví dụ biên nhận kết quả `'result'`).
- **Nằm ở đâu & Dùng khi nào?** Ở mọi thao tác bảo mật trong R2: `OP.BEGIN` (xe ký thử thách), `OP.PROOF` (điện thoại ký bằng chứng), `OP.POLL`/kết quả (xe ký kết quả Body), cấp `grant` Friend (`issueGrant`), `OP.STATUS`/`OP.ACTIVATE` (tracking), `OP.OEM_EVENT` (thu hồi từ hãng và ACK từ xe).
- **Nếu thiếu ECDSA hoặc bỏ qua kiểm tra `verify()`?** Bất kỳ ai cũng có thể giả mạo lệnh `UNLOCK`, sửa hạn sử dụng trong QR Friend, giả làm hãng gửi lệnh thu hồi bừa bãi, hoặc giả làm xe gửi phản hồi `OK` lừa người dùng rằng đèn LED đã khóa.
:::

---

## 3.4. SPAKE2+ và scrypt — Từ mã PIN 8 chữ số đến khóa mạnh [BẮT BUỘC HIỂU]

Đây là **trọng tâm mật mã lớn nhất trong buổi 2 của FORVIA HELLA** *(HELLA PDF tr. 82–95; HTML P.61–76)* và là trái tim của bước **Pair (Chương 4)**. Hãy hiểu thật cặn kẽ tại sao bài toán này khó và SPAKE2+ giải quyết nó tuyệt đẹp đến thế nào!

### 3.4.1. Tại sao băm PIN `SHA-256(PIN || nonce)` thất bại hoàn toàn? [BẮT BUỘC HIỂU]

Giả sử trong bước ghép đôi lần đầu, điện thoại và xe chưa hề có khóa công khai của nhau — thứ duy nhất cả hai cùng biết là một **mã PIN ngắn** (6 chữ số trong bài lab python, 8 chữ số trong CCC & R2, tức chỉ `10⁶` đến `10⁸` tổ hợp).

Một thiết kế ngây thơ ("chế độ Legacy" trong bài lab HELLA, *HTML P.64*) làm như sau:
1. Xe gửi số ngẫu nhiên `c` (nonce) cho điện thoại.
2. Điện thoại không gửi PIN rõ mà trả về `r = SHA-256(PIN || c)`.

Cách này **chết ngay lập tức trước tấn công từ điển ngoại tuyến (Offline Dictionary Attack)**: kẻ nghe lén chỉ cần bắt đúng một cặp `(c, r)` trên sóng, mang về máy tính cá nhân rồi chạy vòng lặp `for g in 000000..999999: if SHA-256(g || c) == r → TÌM THẤY PIN!`. Với 6 chữ số, bài lab HELLA đo thực tế chỉ mất **0,03 giây** *(HELLA PDF, tr. 87)*; ngay cả với 8 chữ số (`10⁸` phép SHA-256), một GPU bình thường tìm ra trong **chưa đầy một giây** — mà **xe không hề hay biết để khóa tạm!** Thêm nữa, xe còn phải lưu trực tiếp PIN dạng rõ.

### 3.4.2. Nguyên lý hoạt động của SPAKE2+ (Augmented PAKE) và scrypt [BẮT BUỘC HIỂU]

:::concept SPAKE2+ (RFC 9383 · CCC v4.1.0 §18.1) và hàm dẫn xuất scrypt
- **Là gì?**
  - **PAKE (Password-Authenticated Key Exchange):** Lớp giao thức cho phép hai bên chỉ dùng chung một mật khẩu ngắn (yếu) để cùng thỏa thuận ra một khóa phiên mật mã mạnh **mà không gửi mật khẩu đi và không cho kẻ nghe lén bất kỳ dữ liệu nào để đoán thử ngoại tuyến**.
  - **SPAKE2+** là phiên bản **Augmented PAKE** (dấu **`+`** nghĩa là bất đối xứng về lưu trữ): phía **Prover (Điện thoại)** nhập PIN, còn phía **Verifier (Xe)** **không bao giờ lưu PIN** mà chỉ lưu cặp giá trị xác minh `(w0, L)` do hãng xe tính sẵn từ PIN!
  - **scrypt:** Hàm dẫn xuất khóa từ mật khẩu (*Password-Based KDF*) được thiết kế **cố tình chạy chậm và tiêu tốn nhiều bộ nhớ RAM** (nhờ tham số `N, r, p`).
- **Tại sao cần kết hợp cả SPAKE2+ lẫn scrypt?**
  - **SPAKE2+** chặn kẻ nghe lén trên sóng: bắt trọn mọi gói tin công khai vẫn không thử đoán PIN ngoại tuyến được.
  - **scrypt** là lớp phòng thủ thứ hai bảo vệ trường hợp xấu nhất: *nếu kẻ tấn công tháo chip flash đánh cắp được bản ghi `(salt, w0, L)` của xe*, chúng sẽ phải chạy `scrypt` cho từng phỏng đoán PIN — chi phí tính toán và bộ nhớ cực đắt làm chậm tấn công ngoại tuyến xuống hàng nghìn lần *(HELLA PDF tr. 94; HTML P.68)*.
- **Hoạt động 4 bước trực quan ("Che – Gửi – Gỡ che – Đối chiếu biên nhận")** *(HELLA HTML P.67–71, P.75–76)*:
  1. **Bước 1 — Đăng ký một lần tại OEM Server (`provision`):**
     Từ PIN 8 chữ số và `salt` ngẫu nhiên 16 byte, OEM chạy **`scrypt(N=4096, r=8, p=1, dkLen=80)`** sinh 80 byte, cắt đôi thành hai nửa 40 byte `z0, z1`, ánh xạ thành hai số nguyên trên bậc `n` của P-256 theo quy tắc CCC v4.1.0 (FIPS 186-4 B.5.1):
     - `w0 = (z0 mod (n − 1)) + 1` và `w1 = (z1 mod (n − 1)) + 1` (bắt buộc `w0 ≠ w1`).
     - Tính điểm xác minh `L = w1 · P`.
     - OEM chỉ nạp `(salt, w0, L)` vào xe (`factory.bin`). Xe **không hề có PIN và cũng không có `w1`**!
  2. **Bước 2 — Che bằng "mặt nạ PIN" và gửi (thứ tự CCC: Xe gửi trước, Điện thoại gửi sau):**
     Hai hằng số điểm công khai cố định **`M`** và **`N`** từ RFC 9383 / CCC §18.1.5 có đặc tính *"không ai biết mối quan hệ logarit với điểm gốc `P`"*.
     - **Xe (Access ECU):** Chọn số bí mật ngẫu nhiên `y`, tính **`Y = y · P + w0 · N`**, gửi `(tham số scrypt, Y)` cho điện thoại (`OP.OFFER`).
     - **Điện thoại (Owner):** Nhập PIN 8 số, tự chạy `scrypt` tính lại `w0, w1`; chọn số bí mật ngẫu nhiên `x`, tính **`X = x · P + w0 · M`**, gửi `X` cho xe (`OP.SHARE`).
     *(Hình dung: `w0 · M` và `w0 · N` chính là "tấm mặt nạ PIN" che phủ giá trị Diffie-Hellman `x · P` và `y · P`!)*
  3. **Bước 3 — Gỡ mặt nạ và tự tính bí mật chung `(Z, V)` (không truyền qua mạng):**
     - **Xe tính:** `Z = y · (X − w0 · M) = y · (x · P) = x·y · P` và `V = y · L = y · w1 · P`.
     - **Điện thoại tính:** `Z = x · (Y − w0 · N) = x · (y · P) = x·y · P` và `V = w1 · (Y − w0 · N) = y · w1 · P`.
     - Ý nghĩa tuyệt đẹp: **`Z` khớp** chứng minh hai bên cùng biết `w0`; **`V` khớp** chứng minh điện thoại biết đúng `w1` (ứng với `L = w1·P` trên xe) dù xe không hề lưu `w1`!
  4. **Bước 4 — Lịch biểu khóa & Đối chiếu biên nhận hai chiều:**
     - Hai bên gom toàn bộ phiên vào bản ghi có tiền tố độ dài `TT = len-prefixed(Context, idP, idV, M, N, X, Y, Z, V, w0)` → `K_main = SHA-256(TT)` → dùng HKDF dẫn xuất `K_confirmV, K_confirmP` và khóa phiên **`K_shared`**.
     - Theo workshop CCC P.76, hai bên dùng **AES-CMAC-128**:
       - Xe gửi trước **`M1 = CMAC(K1, X)`** (trả lời `OP.SHARE`). Điện thoại kiểm tra `M1` trước! Nếu PIN sai (hoặc xe giả), `Z, V` lệch → `M1` sai → điện thoại dừng ngay (`WRONG_CODE`), không gửi `M2`.
       - Nếu `M1` khớp, điện thoại gửi **`M2 = CMAC(K2, Y)`** (`OP.CONFIRM`). Xe kiểm tra `M2` xong mới cho phép chuyển sang `OP.BIND` mã hóa khóa dài hạn bằng `K_shared`.
- **Vì sao kẻ nghe lén đoán trúng cả PIN cũng không biết mình đúng?** *(HELLA HTML P.73)*
  Với mọi phỏng đoán `w0'`, điểm `X − w0'·M` luôn là một điểm hợp lệ trên đường cong P-256 ứng với một số `x'` ẩn nào đó. Để kiểm tra `M1` hay `M2`, kẻ nghe lén bắt buộc phải tính được `Z = xy·P`, mà `x` và `y` **chưa từng rời khỏi điện thoại và xe**! Vì vậy, cách duy nhất để thử 1 mã PIN là **nói chuyện trực tiếp với chiếc xe thật**, nơi xe đếm cứng số lượt thử (`attempts < 3`, ghi vào NVS trước khi gửi `Y` trong `R2/core/access.mjs` dòng 234).
- **Áp dụng trong AutoKey Lite R2:** Toàn bộ logic nằm gọn trong `R2/core/workshop-pair.mjs` (`workshopVerifier`, `vehicleOffer`, `vehicleFinish`, `cmac128`, `ceremonyContext`, `ceremonyKeys`), gọi bởi `R2/oem/server.mjs` (`provision`), `R2/core/phone.mjs` (`pairOwner`) và `R2/core/access.mjs` (`enroll`). Lưu ý: ESP32-S3 **không bao giờ chạy `scrypt`** (tránh tốn RAM/CPU), mà nhận sẵn `w0, L` từ `factory.bin`!
- **Nếu thiếu SPAKE2+ (hoặc bỏ giới hạn 3 lượt thử)?** Hoặc PIN 8 chữ số bị bẻ khóa ngoại tuyến từ gói tin nghe lén (như chế độ Legacy), hoặc kẻ tấn công thử đoán trực tuyến liên tục cho tới khi trúng.
:::

<figure class="diagram">
<svg viewBox="0 0 760 288" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="sp-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/>
    </marker>
    <marker id="sp-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f766e"/>
    </marker>
  </defs>

  <!-- Header boxes -->
  <rect x="20" y="10" width="210" height="42" rx="6" fill="#0f2942"/>
  <text x="125" y="28" text-anchor="middle" fill="#ffffff" font-size="9.5" font-weight="700">Điện thoại Owner (Prover)</text>
  <text x="125" y="42" text-anchor="middle" fill="#7dd3fc" font-size="7.8">Biết PIN 8 số (từ OEM) → tính w0, w1</text>

  <rect x="275" y="10" width="210" height="42" rx="6" fill="#fef2f2" stroke="#fca5a5" stroke-dasharray="4,2"/>
  <text x="380" y="27" text-anchor="middle" fill="#991b1b" font-size="8.6" font-weight="700">Kênh truyền công khai (BLE/NFC)</text>
  <text x="380" y="42" text-anchor="middle" fill="#b91c1c" font-size="7.5">Kẻ nghe lén thấy Y, X, M1, M2 → Z = ???</text>

  <rect x="530" y="10" width="210" height="42" rx="6" fill="#0d7377"/>
  <text x="635" y="28" text-anchor="middle" fill="#ffffff" font-size="9.5" font-weight="700">Access ECU (Verifier)</text>
  <text x="635" y="42" text-anchor="middle" fill="#a7f3d0" font-size="7.8">Lưu sẵn (salt, w0, L = w1·P) · Không có PIN</text>

  <!-- Lifelines -->
  <line x1="125" y1="52" x2="125" y2="278" stroke="#94a3b8" stroke-width="1.2" stroke-dasharray="4,3"/>
  <line x1="635" y1="52" x2="635" y2="278" stroke="#94a3b8" stroke-width="1.2" stroke-dasharray="4,3"/>

  <!-- Step 0: INFO -->
  <line x1="129" y1="72" x2="631" y2="72" stroke="#1d4ed8" stroke-width="1.3" marker-end="url(#sp-b)"/>
  <text x="380" y="67" text-anchor="middle" fill="#1e3a8a" font-size="8" font-weight="700">OP.INFO → nhận carPub (65 B), mode=3 (workshop), salt (16 B)</text>

  <!-- Step 1: OFFER (Vehicle first!) -->
  <rect x="526" y="84" width="222" height="32" rx="4" fill="#ecfdf5" stroke="#0d9488"/>
  <text x="637" y="97" text-anchor="middle" fill="#065f46" font-size="7.7" font-weight="700">Ghi NVS tries.used++ (&lt; 3) trước khi phát</text>
  <text x="637" y="109" text-anchor="middle" fill="#0f766e" font-size="7.6">Chọn y ngẫu nhiên · Y = y·P + w0·N</text>

  <line x1="631" y1="126" x2="129" y2="126" stroke="#0f766e" stroke-width="1.5" marker-end="url(#sp-g)"/>
  <text x="380" y="121" text-anchor="middle" fill="#0f766e" font-size="8.2" font-weight="700">① OP.OFFER trả: tham số scrypt (4096, 8, 1) + Y (65 B)</text>

  <!-- Step 2: Phone scrypt + SHARE -->
  <rect x="12" y="135" width="228" height="36" rx="4" fill="#eff6ff" stroke="#2563eb"/>
  <text x="126" y="149" text-anchor="middle" fill="#1e3a8a" font-size="7.6" font-weight="700">scrypt(PIN, salt) → w0, w1 (mod n−1 + 1)</text>
  <text x="126" y="162" text-anchor="middle" fill="#1d4ed8" font-size="7.6">Chọn x ngẫu nhiên · X = x·P + w0·M</text>

  <line x1="129" y1="181" x2="631" y2="181" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#sp-b)"/>
  <text x="380" y="176" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">② OP.SHARE gửi: X (65 B)</text>

  <!-- Step 3: Both compute Z, V, keys -->
  <rect x="520" y="189" width="230" height="36" rx="4" fill="#ecfdf5" stroke="#0d9488"/>
  <text x="635" y="203" text-anchor="middle" fill="#065f46" font-size="7.6" font-weight="700">Z = y·(X − w0·M) = xy·P · V = y·L = yw1·P</text>
  <text x="635" y="216" text-anchor="middle" fill="#0f766e" font-size="7.6">TT → K_shared, K1, K2 · M1 = CMAC(K1, X)</text>

  <line x1="631" y1="234" x2="129" y2="234" stroke="#0f766e" stroke-width="1.5" marker-end="url(#sp-g)"/>
  <text x="380" y="229" text-anchor="middle" fill="#0f766e" font-size="8.2" font-weight="700">③ Trả M1 (16 B) — Điện thoại tính Z, V, kiểm M1 TRƯỚC</text>

  <!-- Step 4: CONFIRM -->
  <line x1="129" y1="258" x2="631" y2="258" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#sp-b)"/>
  <text x="380" y="253" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">④ OP.CONFIRM gửi: M2 = CMAC(K2, Y) (16 B) → Xe kiểm khớp → Mở OP.BIND</text>
</svg>
<figcaption>Hình 3.2: Luồng SPAKE2+ theo workshop CCC P.76 triển khai thực tế trong <code>R2/core/workshop-pair.mjs</code>, <code>phone.mjs</code> và <code>access.mjs</code>.</figcaption>
</figure>

---

## 3.5. HKDF, AES-GCM, Nonce và AAD — Đóng gói kênh bảo mật [BẮT BUỘC HIỂU]

Sau khi ECDH (trong NFC) hoặc SPAKE2+ (trong Pair) tạo ra một bí mật chung ban đầu (`secret` hoặc `K_shared`), tại sao ta **không dùng thẳng bí mật đó để mã hóa AES cho mọi gói tin**? Câu trả lời nằm ở cặp đôi **HKDF** và **AES-GCM**!

:::concept HKDF (HMAC-based Key Derivation Function — RFC 5869)
- **Là gì?** Hàm dẫn xuất khóa chuẩn hóa gồm hai bước: **Extract** (rút trích entropy từ bí mật đầu vào + `salt` thành khóa giả ngẫu nhiên `PRK`) và **Expand** (kéo dài `PRK` gắn với chuỗi nhãn ngữ cảnh `info` thành một hoặc nhiều khóa con độc lập).
- **Tại sao cần thiết?** (1) Tọa độ `x` của ECDH có cấu trúc toán học chưa phân bố đều hoàn toàn như chuỗi bit ngẫu nhiên thuần; bước *Extract* làm đều phân bố đó. (2) Nếu cả hai chiều gửi và nhận dùng chung một khóa AES, kẻ tấn công có thể lấy gói tin bên A gửi đi rồi dội ngược lại cho chính bên A (*reflection attack*). Dùng `info` riêng biệt sinh ra **một khóa riêng cho từng chiều và từng mục đích**.
- **Áp dụng trong AutoKey Lite R2:** Hàm `box(key, ctx, direction, data, open)` trong `R2/core/wire.mjs` (dòng 54–59) và hàm `crypt(phase, data, decrypt)` trong `CardProtocol.java` (dòng 61–71) cùng tính:
  `derived_32B = HKDF-SHA256(ikm = key, salt = SHA-256(ctx), info = "AKL2/" + direction, len = 32)`
  Các nhãn `direction` tách bạch tuyệt đối:
  - Trong Pair: `'bind'` (điện thoại mã hóa khóa công khai gửi xe) và `'receipt'` (xe mã hóa biên nhận trả điện thoại).
  - Trong NFC: `'rf-grant'` (Friend gửi grant), `'rf-car'` (xe gửi thử thách), `'rf-phone'` (điện thoại gửi chữ ký), `'rf-result'` (xe gửi kết quả Body).
  Sau khi mã hóa/giải mã xong, khối `finally` lập tức xóa sạch `derived` khỏi RAM (`wipe(derived)` / `Arrays.fill(key, 0)`).
- **Nếu thiếu HKDF?** Dùng trực tiếp bí mật ECDH thô dễ lộ cấu trúc, không ràng buộc khóa vào transcript phiên `ctx`, và có nguy cơ tấn công phản chiếu giữa hai chiều giao tiếp.
:::

:::concept AES-GCM (AEAD), Nonce và AAD
- **Là gì?** **AES-GCM** (*Advanced Encryption Standard – Galois/Counter Mode*) là thuật toán **AEAD** (*Authenticated Encryption with Associated Data*): chỉ trong **một thao tác duy nhất**, nó vừa **mã hóa** dữ liệu để giữ bí mật (chế độ Counter) vừa sinh **thẻ xác thực 16 byte / 128 bit** (GHASH) bảo vệ tính toàn vẹn của cả bản mã lẫn dữ liệu đính kèm công khai (**AAD**).
- **Vai trò của Nonce (12 byte / 96 bit):** Là giá trị *Number Used Once* ngẫu nhiên mới hoàn toàn cho mỗi lần gọi `encrypt()`. Trong `wire.mjs` và `CardProtocol.java`, gói xuất ra có cấu trúc: `[Nonce (12 B)] || [Ciphertext (N B)] || [Auth Tag (16 B)]` (do đó mã hóa khóa công khai 65 B ở `OP.BIND` cho ra đúng `12 + 65 + 16 = 93 byte` — xem `fixed(body, 93)` ở `access.mjs` dòng 259!).
- **Cảnh báo bảo mật sinh tử với Nonce trong AES-GCM:** **TUYỆT ĐỐI KHÔNG BAO GIỜ tái sử dụng cùng một cặp `(Key, Nonce)` cho hai thông điệp khác nhau!** Nếu trùng Nonce với cùng khóa, phép XOR dòng khóa bị triệt tiêu làm lộ bản rõ VÀ làm lộ khóa xác thực GHASH cho phép kẻ tấn công tự giả mạo thẻ Tag! R2 tránh triệt để điều này bằng cách vừa dẫn xuất khóa con riêng cho từng bước/phiên (mỗi bước chỉ mã hóa đúng 1 gói), vừa sinh Nonce ngẫu nhiên 12 byte từ CSPRNG (`esp_fill_random` / `SecureRandom`).
- **Vai trò của AAD (`ctx`):** Chuỗi ngữ cảnh `ctx` (ví dụ trong NFC là toàn bộ bản ghi `offer || answer` gồm hai khóa tạm, mục đích và yêu cầu) được truyền vào làm AAD (`gcm(derived, nonce, ctx)` và `aes.updateAAD(ctx)`). AAD không bị mã hóa lại nhưng gắn chặt vào thẻ Tag 16 byte — chỉ cần kẻ tấn công sửa 1 bit của gói `AUTH0` trước đó hoặc cắt gói mã hóa từ phiên này dán sang phiên khác, bước giải mã AES-GCM lập tức ném lỗi và từ chối trước khi lệnh tới CAN Bus *(đã có test `altered encrypted AUTH1 rejected before CAN` trong `R2/host/interop.mjs` dòng 101–103)*!
:::

<figure class="diagram">
<svg viewBox="0 0 760 198" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="c-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/>
    </marker>
  </defs>

  <rect x="8" y="8" width="744" height="182" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="25" fill="#0f2942" font-size="9.2" font-weight="700">LUỒNG PHỐI HỢP 6 KHỐI MẬT MÃ TRONG MỘT GIAO DỊCH NFC / PAIR CỦA AUTOKEY LITE R2</text>

  <!-- Stage 1: Secret Agreement -->
  <rect x="20" y="42" width="142" height="62" rx="6" fill="#eff6ff" stroke="#2563eb" stroke-width="1.3"/>
  <text x="91" y="59" text-anchor="middle" fill="#1e3a8a" font-size="8.6" font-weight="700">1. Thỏa thuận bí mật</text>
  <text x="91" y="73" text-anchor="middle" fill="#1d4ed8" font-size="7.6">ECDH P-256 (NFC)</text>
  <text x="91" y="85" text-anchor="middle" fill="#1d4ed8" font-size="7.6">hoặc SPAKE2+ (Pair)</text>
  <text x="91" y="97" text-anchor="middle" fill="#64748b" font-size="7.2">→ secret / K_shared (32 B)</text>

  <line x1="162" y1="73" x2="196" y2="73" stroke="#0f2942" stroke-width="1.4" marker-end="url(#c-arr)"/>

  <!-- Stage 2: HKDF -->
  <rect x="200" y="42" width="150" height="62" rx="6" fill="#fef3c7" stroke="#d97706" stroke-width="1.3"/>
  <text x="275" y="59" text-anchor="middle" fill="#92400e" font-size="8.6" font-weight="700">2. Dẫn xuất khóa HKDF</text>
  <text x="275" y="73" text-anchor="middle" fill="#78350f" font-size="7.5">Salt = SHA-256(ctx)</text>
  <text x="275" y="85" text-anchor="middle" fill="#78350f" font-size="7.5">Info = "AKL2/" + direction</text>
  <text x="275" y="97" text-anchor="middle" fill="#92400e" font-size="7.2">→ Khóa con AES-256 (32 B)</text>

  <line x1="350" y1="73" x2="384" y2="73" stroke="#0f2942" stroke-width="1.4" marker-end="url(#c-arr)"/>

  <!-- Stage 3: AES-GCM -->
  <rect x="388" y="42" width="166" height="62" rx="6" fill="#ecfdf5" stroke="#059669" stroke-width="1.3"/>
  <text x="471" y="59" text-anchor="middle" fill="#065f46" font-size="8.6" font-weight="700">3. Đóng hộp AES-256-GCM</text>
  <text x="471" y="73" text-anchor="middle" fill="#047857" font-size="7.5">+ Nonce ngẫu nhiên (12 B)</text>
  <text x="471" y="85" text-anchor="middle" fill="#047857" font-size="7.5">+ AAD = ctx (toàn vẹn ngữ cảnh)</text>
  <text x="471" y="97" text-anchor="middle" fill="#065f46" font-size="7.2">→ Nonce ‖ Ciphertext ‖ Tag(16 B)</text>

  <line x1="554" y1="73" x2="588" y2="73" stroke="#0f2942" stroke-width="1.4" marker-end="url(#c-arr)"/>

  <!-- Stage 4: ECDSA -->
  <rect x="592" y="42" width="148" height="62" rx="6" fill="#fee2e2" stroke="#dc2626" stroke-width="1.3"/>
  <text x="666" y="59" text-anchor="middle" fill="#991b1b" font-size="8.6" font-weight="700">4. Xác thực ECDSA ES256</text>
  <text x="666" y="73" text-anchor="middle" fill="#7f1d1d" font-size="7.5">Ký SHA-256(JWS(signedData))</text>
  <text x="666" y="85" text-anchor="middle" fill="#7f1d1d" font-size="7.5">Khóa dài hạn (Keystore/NVS)</text>
  <text x="666" y="97" text-anchor="middle" fill="#991b1b" font-size="7.2">→ Chữ ký 64 B (r ‖ s)</text>

  <!-- Bottom note strip -->
  <rect x="20" y="120" width="720" height="58" rx="6" fill="#ffffff" stroke="#94a3b8"/>
  <text x="32" y="137" fill="#0f2942" font-size="8.4" font-weight="700">Ghi nhớ nhanh về vai trò bổ trợ nhau (đừng nhầm lẫn!):</text>
  <text x="32" y="152" fill="#334155" font-size="8">• <tspan font-weight="700">ECDH + HKDF + AES-GCM</tspan> bảo vệ <tspan font-weight="700">đường truyền phiên hiện tại</tspan> (bí mật &amp; chống sửa gói giữa đường) bằng khóa tạm.</text>
  <text x="32" y="167" fill="#334155" font-size="8">• <tspan font-weight="700">ECDSA (ES256)</tspan> chứng minh <tspan font-weight="700">danh tính dài hạn</tspan> (đúng chiếc điện thoại Owner/Friend và đúng bo Access ECU đã ghim) gắn vào bản ghi phiên.</text>
</svg>
<figcaption>Hình 3.1: Sự phối hợp tuần tự của 6 khối mật mã nền tảng trong AutoKey Lite R2.</figcaption>
</figure>

---

## 3.6. Certificate, Attestation và Quản lý khóa phần cứng: SE, TEE, StrongBox, Android Keystore [BẮT BUỘC HIỂU]

### 3.6.1. Certificate và Attestation [NÊN HIỂU]

- **Certificate (Chứng chỉ số):** Là một "chứng minh nhân dân điện tử" chứa một Khóa công khai, thông tin chủ sở hữu (định danh xe, slot, tùy chọn) và **chữ ký số của một cơ quan tin cậy (CA)** xác nhận khóa công khai đó đúng là của chủ thể đó. Trong chuẩn CCC *(HELLA PDF tr. 22–23)*, `Instance CA` trong SE ký chứng chỉ cho từng Digital Key để xe kiểm tra chuỗi tin cậy offline.
- **Attestation (Chứng thực):** Mang hai nghĩa trong hệ sinh thái Digital Key:
  1. *Friend Sharing Attestation (HELLA tr. 23, 56):* Bản cam kết chứa khóa công khai của người bạn + quyền hạn + thời hạn, do **khóa riêng của Owner ký**. Trong AutoKey Lite R2, vai trò này được hiện thực bằng cấu trúc **Grant `G2`** dài `108 byte` (`"G2" || carId(16) || grantId(16) || friendPub(65) || mask(1) || start(4) || end(4)`) kèm chữ ký ES256 `64 byte` (`R2/core/wire.mjs` hàm `claims`, `grantFields`).
  2. *Key/Device Attestation:* Bằng chứng mật mã do phần cứng (SE/StrongBox/TEE) ký chứng minh khóa riêng thật sự được sinh và nằm trong phần cứng an toàn chứ không bị giả lập bằng phần mềm. *(Lưu ý: R2 đọc mức bảo vệ cục bộ qua `KeyInfo` trên Android nhưng chưa triển khai chuỗi chứng chỉ Key Attestation gửi lên OEM Server.)*

### 3.6.2. Secure Element, TEE, StrongBox và Android Keystore [BẮT BUỘC HIỂU]

:::concept Phân tầng bảo vệ phần cứng: SE, TEE, StrongBox và Android Keystore
- **Là gì?** Là 4 khái niệm thường bị sinh viên trộn lẫn nhau khi nói về nơi cất khóa trên smartphone Android:
  1. **Android Keystore (API giao diện phần mềm):** Không phải một con chip, mà là **hệ thống API chuẩn của Android** cho phép ứng dụng tạo khóa, sử dụng khóa để ký (`Signature.initSign`) và xóa khóa **mà ứng dụng không bao giờ chạm được tới các byte khóa riêng thô** (`key.getEncoded()` luôn trả `null`). Bên dưới Android Keystore có thể là một trong ba tầng thực thi sau:
  2. **TEE (Trusted Execution Environment — Ví dụ ARM TrustZone):** Một **vùng thực thi cách ly bằng phần cứng ngay bên trong CPU chính (SoC)** của điện thoại, chạy hệ điều hành bảo mật riêng tách biệt với Android OS. Ngay cả khi Android bị root, ứng dụng thường vẫn không đọc trực tiếp được bộ nhớ TEE.
  3. **StrongBox (Keymaster / KeyMint trên chip tách biệt):** Mức bảo vệ cao nhất của Android Keystore — chạy trên một **vi xử lý bảo mật vật lý tách riêng hoàn toàn khỏi CPU chính** (có RAM, Flash, bộ sinh số ngẫu nhiên thật và cảm biến chống tấn công vật lý/kênh kèn riêng, ví dụ chip Titan M trên Pixel hoặc eSE tích hợp StrongBox).
  4. **Secure Element (eSE — chuẩn CCC):** Chip bảo mật độc lập đạt chứng nhận chống tấn công vật lý cấp cao (tương đương thẻ ngân hàng), chạy trực tiếp **Digital Key Applet** và nối thẳng tới chip NFC để hoạt động cả khi điện thoại tắt nguồn/hết pin *(HELLA PDF, tr. 21–22, 29)*.
- **Vì sao AutoKey Lite R2 dùng Android Keystore + HCE thay vì Applet trong eSE?**
  Vì để nạp một applet vào chip eSE của điện thoại thương mại (như Redmi 12) cần khóa quản trị GlobalPlatform/SD và quyền định tuyến từ nhà sản xuất điện thoại & nhà cung cấp SE — ứng dụng APK học tập không được cấp các quyền đặc quyền này *(docs/KIEM_CHUNG_R2.md)*.
- **Cách triển khai thực tế trong `R2/android/.../Keys.java`:**
  - Alias cố định: `akl2.device.p256` (sinh cặp khóa EC `secp256r1`, chỉ cho `PURPOSE_SIGN | PURPOSE_VERIFY`, digest `SHA256`).
  - Khi tạo khóa lần đầu (`publicBytes(create=true, strongBox)`): kiểm tra feature `android.hardware.strongbox_keystore` (trên API ≥ 28) để bật `setIsStrongBoxBacked(true)`. Nếu thiết bị báo `StrongBoxUnavailableException`, mã tự động hạ xuống `setIsStrongBoxBacked(false)` (dùng TEE/hardware/software sẵn có).
  - Hàm `protection()` dùng `KeyInfo.getSecurityLevel()` (Android 12+ / API 31) hoặc `isInsideSecureHardware()` (Android 10–11) để hiển thị trung thực trên màn hình app: `StrongBox`, `TEE`, `hardware`, `software` hoặc `unknown`. Trên máy ảo Android API 37 khi chạy `R2Instrumentation.java`, kết quả đo thực tế là **`software`** *(workshop-final.log dòng 321)* — khi bảo vệ cần đọc trực tiếp kết quả trên điện thoại thật (Redmi 12)!
- **Nếu thiếu bảo vệ khóa (ví dụ sinh khóa P-256 bằng JS lưu trong `localStorage` của WebView)?** Mọi ứng dụng đọc được thư mục dữ liệu hoặc bản sao lưu đều trích xuất được khóa riêng 32 byte để nhân bản chiếc điện thoại Owner. (Lưu ý thêm: `AndroidManifest.xml` dòng 40 của R2 đặt `android:allowBackup="false"` để chặn sao lưu dữ liệu ứng dụng ra ngoài!)
:::

<figure class="diagram">
<svg viewBox="0 0 760 222" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <!-- Left: Hardware security hierarchy -->
  <rect x="8" y="8" width="330" height="206" rx="8" fill="#f8fafc" stroke="#94a3b8"/>
  <text x="173" y="25" text-anchor="middle" fill="#0f2942" font-size="9.2" font-weight="700">PHÂN TẦNG BẢO VỆ KHÓA TRÊN SMARTPHONE</text>

  <rect x="22" y="36" width="302" height="32" rx="5" fill="#0f2942"/>
  <text x="173" y="51" text-anchor="middle" fill="#ffffff" font-size="8.6" font-weight="700">Android App (Web UI + Java) · Không bao giờ thấy Private Key</text>
  <text x="173" y="63" text-anchor="middle" fill="#7dd3fc" font-size="7.4">Chỉ gọi AndroidKeyStore API (Keys.sign) → nhận chữ ký 64 B</text>

  <rect x="22" y="76" width="94" height="72" rx="5" fill="#fef2f2" stroke="#dc2626"/>
  <text x="69" y="93" text-anchor="middle" fill="#991b1b" font-size="8.2" font-weight="700">Software</text>
  <text x="69" y="107" text-anchor="middle" fill="#7f1d1d" font-size="7.2">Chạy trên OS</text>
  <text x="69" y="119" text-anchor="middle" fill="#7f1d1d" font-size="7.2">(Máy ảo AVD)</text>
  <text x="69" y="138" text-anchor="middle" fill="#dc2626" font-size="7.2" font-weight="700">Thấp nhất</text>

  <rect x="126" y="76" width="94" height="72" rx="5" fill="#eff6ff" stroke="#2563eb"/>
  <text x="173" y="93" text-anchor="middle" fill="#1e3a8a" font-size="8.2" font-weight="700">TEE</text>
  <text x="173" y="107" text-anchor="middle" fill="#1d4ed8" font-size="7.2">Vùng cách ly</text>
  <text x="173" y="119" text-anchor="middle" fill="#1d4ed8" font-size="7.2">trong CPU SoC</text>
  <text x="173" y="138" text-anchor="middle" fill="#1d4ed8" font-size="7.2" font-weight="700">Khá (phổ biến)</text>

  <rect x="230" y="76" width="94" height="72" rx="5" fill="#dcfce7" stroke="#15803d" stroke-width="1.4"/>
  <text x="277" y="93" text-anchor="middle" fill="#14532d" font-size="8.2" font-weight="700">StrongBox / SE</text>
  <text x="277" y="107" text-anchor="middle" fill="#166534" font-size="7.2">Chip phần cứng</text>
  <text x="277" y="119" text-anchor="middle" fill="#166534" font-size="7.2">tách biệt chống</text>
  <text x="277" y="130" text-anchor="middle" fill="#166534" font-size="7.2">can thiệp vật lý</text>
  <text x="277" y="143" text-anchor="middle" fill="#15803d" font-size="7.2" font-weight="700">Cao nhất</text>

  <rect x="22" y="156" width="302" height="48" rx="5" fill="#eef2ff" stroke="#6366f1"/>
  <text x="32" y="172" fill="#312e81" font-size="8" font-weight="700">Ranh giới CCC vs. AutoKey Lite R2:</text>
  <text x="32" y="185" fill="#3730a3" font-size="7.4">• CCC: Applet chạy trong eSE (chạy được cả khi pin yếu).</text>
  <text x="32" y="197" fill="#3730a3" font-size="7.4">• R2: Keys.java ưu tiên StrongBox → TEE → software; HCE chạy trên Android.</text>

  <!-- Right: Who holds what secret in R2 -->
  <rect x="352" y="8" width="400" height="206" rx="8" fill="#ffffff" stroke="#0d9488" stroke-width="1.2"/>
  <rect x="352" y="8" width="400" height="25" rx="8" fill="#0d7377"/>
  <text x="552" y="24" text-anchor="middle" fill="#ffffff" font-size="9.2" font-weight="700">BẢN ĐỒ "AI GIỮ BÍ MẬT NÀO?" TRONG AUTOKEY LITE R2</text>

  <rect x="364" y="42" width="376" height="36" rx="5" fill="#eff6ff" stroke="#93c5fd"/>
  <text x="374" y="56" fill="#1e3a8a" font-size="8.2" font-weight="700">1. Điện thoại Owner / Friend:</text>
  <text x="374" y="70" fill="#334155" font-size="7.6">• Private Key P-256: <tspan font-weight="700">AndroidKeyStore (akl2.device.p256)</tspan> · PubKey xe &amp; Grant: <tspan font-weight="700">SharedPreferences r2</tspan></text>

  <rect x="364" y="84" width="376" height="38" rx="5" fill="#ecfdf5" stroke="#6ee7b7"/>
  <text x="374" y="98" fill="#065f46" font-size="8.2" font-weight="700">2. Access ECU — Phân vùng akl_r2/access (state3):</text>
  <text x="374" y="112" fill="#334155" font-size="7.6">• Private Key xe (<tspan font-weight="700">state.key</tspan>), PubKey Owner (<tspan font-weight="700">state.owner</tspan>), danh sách thu hồi, sàn giờ, lượt thử</text>

  <rect x="364" y="128" width="376" height="36" rx="5" fill="#fef3c7" stroke="#fcd34d"/>
  <text x="374" y="142" fill="#92400e" font-size="8.2" font-weight="700">3. Access ECU — Phân vùng chỉ đọc akl_oem/factory (0x530000):</text>
  <text x="374" y="156" fill="#334155" font-size="7.6">• Ticket chứa PubKey hãng (<tspan font-weight="700">issuer</tspan>), <tspan font-weight="700">salt</tspan>, verifier <tspan font-weight="700">(w0, L)</tspan> · <tspan fill="#b91c1c" font-weight="700">KHÔNG chứa PIN hay khóa riêng hãng</tspan></text>

  <rect x="364" y="170" width="376" height="36" rx="5" fill="#eef2ff" stroke="#a5b4fc"/>
  <text x="374" y="184" fill="#312e81" font-size="8.2" font-weight="700">4. OEM Server trên PC (host/build/oem/issuer.sqlite):</text>
  <text x="374" y="198" fill="#334155" font-size="7.6">• Khóa riêng ký của hãng (<tspan font-weight="700">car.issuer</tspan>), PIN chờ ghép (xóa sau enrolled), hash SHA-256 token đăng nhập</text>
</svg>
<figcaption>Hình 3.3: Phân tầng bảo vệ phần cứng trên điện thoại (trái) và bản đồ lưu trữ khóa thực tế trên 4 thành phần AutoKey Lite R2 (phải).</figcaption>
</figure>

:::sec Vệ sinh bộ nhớ RAM (Zeroization) trong R2 [NÊN HIỂU]
Một chi tiết kỹ thuật nhỏ nhưng thể hiện tư duy an ninh nhúng nghiêm túc trong AutoKey Lite R2: mọi vật liệu mật mã tạm thời (khóa riêng tạm `eph`, bí mật ECDH `secret`, khóa phiên `K_shared`, `derived`, `w0, w1`, buffer ngẫu nhiên, chuỗi LCD) đều được **xóa ghi đè bằng số `0` ngay trong khối `finally`** sau khi dùng xong — bằng hàm `wipe()` (`R2/core/wire.mjs` dòng 25), `Arrays.fill(..., 0)` (`CardProtocol.java`), và `mbedtls_platform_zeroize()` (`R2/access/main/board.c`) để tránh lưu dấu vết trên RAM hoặc bị trình biên dịch C tối ưu bỏ qua lệnh `memset`!
:::

---

:::summary Kiến thức trọng tâm Chương 3
- **Bốn mục tiêu mật mã:** Bí mật (`AES-CCM`, `AES-256-GCM`), Toàn vẹn (`SHA-256`, `GCM Tag`, `CMAC`), Xác thực (`ECDSA P-256 ES256`, `SPAKE2+`), Tươi mới (`nonce 16 B`, khóa tạm `ECDH`).
- **ECC NIST P-256:** Điểm công khai không nén dài `65 byte` (`04 || x || y`); chữ ký ES256 dài `64 byte` (`r || s`); mọi chữ ký R2 đều tách miền bằng `signedData("AKL2/<kind>/...")`.
- **SPAKE2+ & scrypt:** Chống đoán PIN ngoại tuyến từ gói tin nghe lén (kẻ nghe lén thiếu `x, y` nên dừng ở `Z = ???`); `scrypt(N=4096, r=8, p=1, dkLen=80)` làm chậm tấn công nếu bị lộ verifier `(w0, L)`; xác nhận hai chiều bằng `AES-CMAC-128` (`M1, M2`).
- **HKDF & AES-GCM:** Tách khóa con 32 B riêng cho từng chiều truyền và ràng buộc toàn bộ ngữ cảnh `ctx` vào AAD; tuyệt đối không tái sử dụng Nonce 12 B với cùng khóa.
- **Bảo vệ khóa:** `AndroidKeyStore` (`akl2.device.p256`, ưu tiên StrongBox → TEE → software, không xuất được khóa riêng), NVS tách biệt (`akl_r2` vs `akl_oem`) trên ESP32-S3, và khóa riêng hãng nằm độc lập tại `issuer.sqlite` trên PC.
:::

---

## 3.7. Câu hỏi tự kiểm tra Chương 3

:::qa Bộ 9 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Giải thích ngắn gọn sự khác nhau về công dụng giữa **mã hóa (AES-GCM)** và **chữ ký số (ECDSA)** trong một lần bấm mở khóa LED.
> **Đáp án:** **Mã hóa** giữ bí mật nội dung gói tin để kẻ nghe lén sóng vô tuyến không đọc được. **Chữ ký số** chứng minh danh tính người tạo thông điệp và đảm bảo thông điệp không bị chỉnh sửa (ví dụ đảm bảo đúng Owner ký lệnh `UNLOCK`, không bị đổi thành `START`). Hai cơ chế phục vụ hai mục đích hoàn toàn khác nhau *(docs/KIEM_CHUNG_R2.md)*.

**Câu 2 [Bắt buộc hiểu]:** Vì sao giao thức cũ `r = SHA-256(PIN || nonce)` dù đã có `nonce` ngẫu nhiên vẫn bị bẻ khóa PIN trong chưa đầy 1 giây?
> **Đáp án:** `nonce` chỉ chống phát lại (replay), không chống đoán ngoại tuyến. Vì kẻ nghe lén bắt được cả `nonce` lẫn `r`, chúng có sẵn một công thức tự kiểm tra độc lập trên máy tính: thử từng PIN có thể, tính `SHA-256(g || nonce)` rồi so với `r` mà không cần liên lạc với xe *(HELLA HTML P.64)*.

**Câu 3 [Bắt buộc hiểu]:** Trong SPAKE2+, ngay cả khi kẻ nghe lén bắt được toàn bộ `(X, Y, M1, M2)` và đoán trúng đúng mã PIN thật, tại sao họ vẫn không thể xác nhận phỏng đoán của mình là đúng?
> **Đáp án:** Để kiểm tra `M1` hay `M2`, kẻ tấn công phải tính được bí mật chung `Z = xy·P` và `V = yw1·P`. Dù biết `w0`, kẻ tấn công chỉ gỡ được mặt nạ ra `x·P` và `y·P`, nhưng không có số bí mật `x` hay `y` (hai số không bao giờ rời điện thoại và xe) nên không thể tính `xy·P` (bài toán Diffie-Hellman trên đường cong P-256) *(HELLA HTML P.73)*.

**Câu 4 [Bắt buộc hiểu]:** Trong SPAKE2+, vai trò của hai giá trị lưu trên xe `w0` và `L = w1·P` khác nhau thế nào, và tại sao phải dùng `scrypt` để sinh chúng?
> **Đáp án:** `w0` dùng để xe tạo mặt nạ `w0·N` và gỡ mặt nạ `X − w0·M` (chứng minh biết `w0` qua `Z`); còn `L = w1·P` cho phép xe tính `V = y·L` để kiểm chứng điện thoại biết `w1` mà xe không cần giữ `w1` hay PIN. Phải dùng `scrypt` (tốn CPU + RAM) để phòng trường hợp kẻ tấn công đánh cắp được `(salt, w0, L)` từ bộ nhớ xe thì chi phí đoán ngoại tuyến PIN sẽ bị đẩy lên rất cao *(HELLA HTML P.68)*.

**Câu 5 [Nên hiểu]:** Nêu ít nhất 3 điểm khác biệt kỹ thuật giữa SPAKE2+ trong bài lab Python (RFC 9383 thuần) và SPAKE2+ theo CCC v4.1.0 P.76 được áp dụng trong `R2/core/workshop-pair.mjs`.
> **Đáp án:** (1) Độ dài PIN: lab 6 số, CCC/R2 là **8 số**; (2) Công thức scalar: lab dùng `mod n`, CCC/R2 dùng `(z mod (n−1)) + 1` và yêu cầu `w0 ≠ w1`; (3) Thứ tự gửi: lab chìa khóa gửi `X` trước, CCC/R2 **xe gửi `Y` kèm tham số scrypt (`OP.OFFER`) trước**, rồi điện thoại gửi `X` (`OP.SHARE`); (4) Xác nhận: lab dùng `HMAC-SHA256`, CCC/R2 dùng **`CMAC-AES-128`** (`M1`, `M2` 16 byte); (5) Khi sai quá 3 lần: lab khóa tạm 60 s nhân đôi, CCC/R2 khóa hẳn ticket buộc cấp mới (`REISSUE_VERIFIER`) *(HELLA HTML P.75–76)*.

**Câu 6 [Bắt buộc hiểu]:** Tại sao trong hàm `box()` (`wire.mjs`) và `crypt()` (`CardProtocol.java`), R2 dùng **HKDF** với nhãn `direction` khác nhau (`rf-car`, `rf-phone`, `rf-grant`, `rf-result`) và đưa toàn bộ `ctx` vào làm **AAD** của AES-GCM?
> **Đáp án:** Dùng nhãn `direction` khác nhau trong HKDF sinh ra các khóa AES-256 độc lập cho từng chiều và từng bước, tránh tái sử dụng khóa/nonce và chặn tấn công phản chiếu (*reflection*). Đưa `ctx` vào AAD buộc thẻ xác thực 16 byte bảo vệ cả ngữ cảnh công khai trước đó (khóa tạm hai phía, mục đích, yêu cầu) — nếu bất kỳ byte nào của bước trước bị sửa, giải mã AES-GCM sẽ thất bại ngay.

**Câu 7 [Bắt buộc hiểu]:** Chuyện gì sẽ xảy ra nếu một lập trình viên lỡ viết cố định `nonce = 12 byte số 0` trong AES-GCM khi mã hóa hai bản tin khác nhau bằng cùng một khóa?
> **Đáp án:** Tính bảo mật và toàn vẹn của AES-GCM sụp đổ hoàn toàn: XOR hai bản mã sẽ triệt tiêu dòng khóa làm lộ trực tiếp `P1 ⊕ P2`, đồng thời kẻ tấn công giải được khóa xác thực GHASH để tự rèn thẻ Tag hợp lệ cho mọi gói tin giả mạo.

**Câu 8 [Bắt buộc hiểu]:** Phân biệt **Android Keystore**, **TEE**, **StrongBox** và **Secure Element (SE)**. Trên máy ảo Android khi chạy `R2Instrumentation.java`, `Keys.protection()` trả về mức nào?
> **Đáp án:** *Android Keystore* là lớp API hệ điều hành quản lý khóa không cho xuất raw bytes. Bên dưới nó có thể là *TEE* (vùng cách ly trong CPU chính) hoặc *StrongBox* (chip bảo mật tách biệt). *Secure Element (SE)* trong chuẩn CCC là chip bảo mật độc lập chạy Digital Key Applet và hỗ trợ cả NFC pin yếu. Trên máy ảo Android API 37 trong `workshop-final.log`, `Keys.protection()` trả về **`software`** — cần đo lại trên máy thật Redmi 12 khi nghiệm thu.

**Câu 9 [Nên hiểu]:** Vì sao trong `R2/core/wire.mjs` (dòng 80), mọi chữ ký ECDSA đều gắn chuỗi tiền tố `"AKL2/" + kind + "/"` (ví dụ `'car'`, `'phone'`, `'result'`, `'oem'`, `'applied'`)?
> **Đáp án:** Đó là kỹ thuật **tách miền ký (Domain Separation)**. Nó đảm bảo một chữ ký hợp lệ được sinh cho một bước hay vai trò này (ví dụ Access ký thử thách `'car'`) không thể bị kẻ tấn công tái sử dụng để đánh lừa là chữ ký của một bước khác (ví dụ Access ký kết quả `'result'` hay `'applied'`).
:::
