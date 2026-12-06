# 1. Bản đồ 1 phút toàn hệ thống AutoKey Lite R2

> **Câu thần chú cốt lõi khi mở bài bảo vệ:** *"Điện thoại yêu cầu và ký đúng hành động; Access ECU (ESP32-S3) xác minh danh tính, quyền và thời hạn rồi gửi lệnh qua CAN; Body ECU (Blue Pill) kiểm tra liên động, đổi trạng thái LED `PC13` và trả kết quả kèm mã giao dịch; Access ký biên nhận gửi về điện thoại. BLE và NFC là hai đường truyền độc lập đi vào cùng một bộ lõi quyết định."*

<figure class="diagram">
<svg viewBox="0 0 760 170" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="q-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#1d4ed8"/></marker>
    <marker id="q-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#15803d"/></marker>
    <marker id="q-o" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse"><path d="M 0 1 L 10 5 L 0 9 z" fill="#b45309"/></marker>
  </defs>

  <rect x="8" y="8" width="172" height="104" rx="6" fill="#eff6ff" stroke="#1d4ed8" stroke-width="1.3"/>
  <rect x="8" y="8" width="172" height="22" rx="6" fill="#0f2942"/>
  <text x="94" y="22" text-anchor="middle" fill="#fff" font-size="8.2" font-weight="700">1. Điện thoại Android</text>
  <text x="16" y="44" fill="#1e293b" font-size="7.3">• Keystore: <tspan font-weight="700">akl2.device.p256</tspan></text>
  <text x="16" y="57" fill="#1e293b" font-size="7.3">• BLE: GATT + <tspan font-weight="700">CoC PSM 0x81</tspan></text>
  <text x="16" y="70" fill="#1e293b" font-size="7.3">• NFC HCE: <tspan font-weight="700">F0414B4C320101</tspan></text>
  <text x="16" y="83" fill="#1e293b" font-size="7.3">• Prefs r2: candidate/owner/friend</text>
  <text x="16" y="98" fill="#b91c1c" font-size="7.2" font-weight="700">Xác thực màn hình trước khi ký</text>

  <rect x="242" y="8" width="218" height="104" rx="6" fill="#f0fdfa" stroke="#0d9488" stroke-width="1.3"/>
  <rect x="242" y="8" width="218" height="22" rx="6" fill="#0d7377"/>
  <text x="351" y="22" text-anchor="middle" fill="#fff" font-size="8.2" font-weight="700">2. Access ECU (ESP32-S3)</text>
  <text x="250" y="44" fill="#1e293b" font-size="7.3">• QuickJS-NG (<tspan font-weight="700">core/access.mjs</tspan>)</text>
  <text x="250" y="57" fill="#1e293b" font-size="7.3">• NimBLE SC Lv4 + PN532 UART15/16</text>
  <text x="250" y="70" fill="#1e293b" font-size="7.3">• NVS <tspan font-weight="700">akl_r2</tspan>: khóa xe, Owner, revoked</text>
  <text x="250" y="83" fill="#1e293b" font-size="7.3">• NVS <tspan font-weight="700">akl_oem</tspan>: ticket (issuer, w0, L)</text>
  <text x="250" y="98" fill="#0f766e" font-size="7.2" font-weight="700">LCD GPIO8–12 · Nút GPIO4 (3s/8s)</text>

  <rect x="524" y="8" width="228" height="104" rx="6" fill="#f0fdf4" stroke="#16a34a" stroke-width="1.3"/>
  <rect x="524" y="8" width="228" height="22" rx="6" fill="#15803d"/>
  <text x="638" y="22" text-anchor="middle" fill="#fff" font-size="8.2" font-weight="700">3. Body ECU (Blue Pill STM32F103)</text>
  <text x="534" y="44" fill="#1e293b" font-size="7.3">• CAN1 PB9/PB8 · 500 kbps · 2×120 Ω</text>
  <text x="534" y="57" fill="#1e293b" font-size="7.3">• <tspan font-weight="700">logic.c</tspan>: HB 600ms, interlock START</text>
  <text x="534" y="70" fill="#1e293b" font-size="7.3">• Flash cuối <tspan font-weight="700">0x0800FC00</tspan>: boot ID</text>
  <text x="534" y="83" fill="#1e293b" font-size="7.3">• UART PA9: log <tspan font-weight="700">B &lt;gen&gt;/&lt;tx&gt; &lt;st&gt;</tspan></text>
  <text x="534" y="98" fill="#14532d" font-size="7.4" font-weight="700">● LED cửa PC13 (mức thấp: 0 = MỞ)</text>

  <rect x="8" y="124" width="744" height="38" rx="6" fill="#eef2ff" stroke="#4f46e5"/>
  <text x="20" y="140" fill="#312e81" font-size="8" font-weight="700">4. OEM Server PC (R2/oem/server.mjs · 127.0.0.1:8787/v1 qua adb reverse · SQLite issuer.sqlite):</text>
  <text x="20" y="153" fill="#4338ca" font-size="7.3">Chỉ cần khi: ① Pair (cấp PIN 8 số, factory.bin, tracking) · ② Share (relay lời mời &amp; grant) · ③ Retire (hàng đợi lệnh thu hồi có ACK). <tspan font-weight="700">Mở cửa hằng ngày: HOÀN TOÀN OFFLINE!</tspan></text>

  <line x1="182" y1="48" x2="240" y2="48" stroke="#1d4ed8" stroke-width="1.5" marker-end="url(#q-b)" marker-start="url(#q-b)"/>
  <text x="211" y="42" text-anchor="middle" fill="#1d4ed8" font-size="7.1" font-weight="700">BLE CoC</text>
  <line x1="182" y1="80" x2="240" y2="80" stroke="#b45309" stroke-width="1.5" marker-end="url(#q-o)" marker-start="url(#q-o)"/>
  <text x="211" y="74" text-anchor="middle" fill="#b45309" font-size="7.1" font-weight="700">NFC HCE</text>

  <line x1="462" y1="50" x2="522" y2="50" stroke="#15803d" stroke-width="1.6" marker-end="url(#q-g)"/>
  <text x="492" y="44" text-anchor="middle" fill="#14532d" font-size="7" font-weight="700">0x100/181</text>
  <line x1="522" y1="78" x2="462" y2="78" stroke="#15803d" stroke-width="1.6" marker-end="url(#q-g)"/>
  <text x="492" y="72" text-anchor="middle" fill="#14532d" font-size="7" font-weight="700">0x101/180</text>
</svg>
</figure>

# 2. Bảng tra cứu 10 khái niệm trụ cột (Ôn trong 5 phút)

| Khái niệm | Bản chất & Lý do tồn tại | Cách áp dụng thực tế trong AutoKey Lite R2 |
|---|---|---|
| **1. Replay vs. Relay** | *Replay* phát lại gói cũ (chặn bằng nonce + chữ ký). *Relay* chuyển tiếp sóng thời gian thực (chữ ký vẫn thật → chỉ chặn bằng đo thời gian bay **ToF**). | Chống Replay toàn diện (`random(16)`, `boot_id/tx`, `sequence`). Không có UWB nên **không làm PEPS tự mở**; dùng RKE xác thực màn hình + NFC chạm ≤ 4 cm *(HELLA tr. 12–15)*. |
| **2. 4 trạng thái xe** | `Unpaired` → `Pairing` → `Paired` và `Blocked` (khi sai quá số lần) *(HELLA tr. 24)*. | `state.owner=null` (`0`) → `openVerifier()` (`3`) → `staged` / `owner+awaitTracking` / active (`2`); 3 lượt thử hỏng → `REISSUE_VERIFIER` bền qua reboot. |
| **3. BLE GATT + CoC** | GATT là "quầy lễ tân" đọc Version & `SPSM`; **L2CAP CoC** là ống SDU có kiểm soát luồng theo credit *(HELLA tr. 34)*. | UUID `9f7b0000-...`, GATT `9f7b0001-...` trả `{1, 0x81, 0x00}`; mở `createL2capChannel(0x81)` (`CocTransport.java` ↔ `radio.c`), khung 2 B độ dài + ≤ 180 B. |
| **4. BLE SMP Lv4** | Mã hóa vô tuyến **AES-CCM 16 B**, chống MITM, **LE Secure Connections Only** (`sm_sc_only=1`). | Lần đầu nhấn nút `GPIO4` hiện **Passkey 6 số** trên LCD (do APK thường không có quyền `BLUETOOTH_PRIVILEGED` làm OOB); lần sau `known_peer()` tự mã hóa lại. |
| **5. NFC / HCE / APDU** | Từ trường `13,56 MHz` ≤ 4 cm; Xe = **Poller**, Phone = **Listener**; chạy **ISO-DEP** mang gói **APDU** (`SW=90 00`/`69 85`) *(HELLA tr. 28–29)*. | `OwnerCard.java` (`HostApduService`, AID `F0414B4C320101`, đòi màn hình mở khóa), `CardProtocol.java` (`0x70/74/71/72`), `PairMailbox.java` (`0x75/76`), `pn532.c` (UART HSU). |
| **6. CAN Bus 500 kbps** | Cặp dây vi sai `CANH/CANL` + 2 điện trở `120 Ω` (~`60 Ω` đo tĩnh) + `GND` chung; chống nhiễu ô tô. | 4 ID chuẩn 11-bit (DLC=8): `0x100` Lệnh, `0x101` Đáp, `0x180` Body HB, `0x181` Access HB; single-shot (`ss=1`/`NART`); cần `streak ≥ 3` (timeout `600 ms`). |
| **7. ECC P-256, ECDH, ECDSA** | Điểm công khai **65 B** (`04 ‖ x ‖ y`), chữ ký **ES256 64 B** (`r ‖ s`), tách miền `AKL2/<kind>/`. | `ECDH` tạm sinh khóa phiên cho mỗi cú chạm NFC; `ECDSA` ký mọi lệnh, thử thách, grant `G2`, biên nhận Body và lệnh OEM. |
| **8. SPAKE2+ & scrypt** | Biến PIN 8 số thành khóa chung mạnh mà không gửi PIN, không thử ngoại tuyến được (thiếu `x, y` → `Z = ???`); xe chỉ lưu `(w0, L)` *(HELLA HTML P.64–76)*. | `workshop-pair.mjs`: `scrypt(N=4096, r=8, p=1, dkLen=80)`, scalar `(z mod (n−1))+1`, `w0 ≠ w1`, xe gửi `Y` trước (`OP.OFFER`), xác nhận **AES-CMAC-128** (`M1, M2`). |
| **9. HKDF & AES-GCM** | `HKDF` tách khóa con 32 B riêng theo chiều; `AES-256-GCM` mã hóa + thẻ toàn vẹn 16 B gắn `AAD=ctx` + `Nonce 12 B` duy nhất. | `wire.mjs` (`box`) & `CardProtocol.java` (`crypt`): bảo vệ `bind`, `receipt`, `rf-grant`, `rf-car`, `rf-phone`, `rf-result`. Sửa 1 bit gói NFC → chặn trước CAN. |
| **10. Keystore / SE** | Chuẩn CCC dùng chip **eSE** + Applet + Instance CA (chạy được khi pin yếu). Android có API **Keystore** chạy trên **StrongBox / TEE / Software**. | `Keys.java` tạo khóa `akl2.device.p256` không xuất được (`getEncoded()==null`), ưu tiên StrongBox → TEE → software. Máy ảo AVD đo là `software` (cần đo thật trên Redmi 12). |

# 3. Tóm tắt 5 giai đoạn vòng đời Digital Key trong mã nguồn R2

| Giai đoạn | Luồng chuẩn trong AutoKey Lite R2 (kèm Opcode / Hàm chính) | Điểm dễ bị hỏi xoáy khi bảo vệ |
|---|---|---|
| **1. Pair** *(HELLA tr. 50–54)* | **Prepare:** `oem/server.mjs provision` → `factory.bin` (`0x530000`, chứa `issuer, ticket, salt, w0, L`). **BLE:** giữ `GPIO4` 3s → `INFO → OFFER → SHARE(X)/M1 → CONFIRM(M2) → BIND` (lưu `candidate` trước `BIND`!) → `STATUS → enrolled` (OEM xóa PIN) → `ACTIVATE` (`awaitTracking=false`). **NFC 2 chạm:** Lần 1 (`PairMailbox 0x75/0x76`) lưu `staged` → nhấc máy → Lần 2 (`AUTH0/AUTH1 purpose=7 CHECK_OWNER` nâng `owner`) + tự nối `STATUS/enrolled/ACTIVATE`. | • Vì sao ghi `tries.used++` vào NVS **trước khi gửi `OP.OFFER`**? Chống rút điện/ngắt BLE sau `M1` để đoán vô hạn.<br>• Mất biên nhận sau `BIND` xử lý thế nào? Dùng `candidate` + `ACT.CHECK_OWNER` (`actions.recover`), không cấp Owner thứ 2.<br>• Phân biệt **Passkey BLE 6 số (LCD)** vs **PIN Owner 8 số (OEM)**! |
| **2. Connect** *(HELLA tr. 34)* | GAP quảng bá `9f7b0000-...` → `CONNECT_IND` → SMP Bond LE SC Lv4 (máy mới cần nút `GPIO4` hiện Passkey; máy cũ `known_peer()` tự `ble_gap_security_initiate`) → GATT Read `9f7b0001-...` lấy `{1, 0x81}` → `CocTransport.open(0x81)`. | • Vai trò `lease/epoch`: tăng mỗi lần connect/open/close; `radio_current(lease)` chặn gói "ma" (`STALE_LINK`).<br>• Tại sao dùng `readFully()` trong `CocTransport.java`? Vì socket trả dạng stream, có thể bị cắt mảnh. |
| **3. Use** *(HELLA tr. 59–61)* | **BLE RKE:** `approve()` (1 lần ký) → `[OP.PRESENT]` → `OP.BEGIN` (xe ký `tx`) → `OP.PROOF` (phone kiểm xe, ký đúng lệnh) → `Access.policy()` → `CAN 0x100` → Body bật **LED `PC13`** → `CAN 0x101` → `OP.POLL` trả kết quả đã ký.<br>**NFC (tắt BLE):** `SELECT ('D')` → `AUTH0 (0x70)` (ECDH tạm) → `[0x74 Grant mã hóa sau khi kiểm xe]` → `AUTH1 (0x71)` (AES-GCM 2 chiều, ghi sẵn `UNKNOWN/tok`) → CAN → `EXCHANGE (0x72)` (`stage=-1`). | • Thứ tự `Access.policy()`: **`REVOKED → CLOCK → EARLY → EXPIRED → mask (DENIED)`**.<br>• Phân biệt **`CAN_NOT_READY (6)`** (0 khung gửi) vs **`UNKNOWN (7)`** (đã gửi CAN, mất `0x101` quá 300ms — LED có thể đã bật!).<br>• Phân biệt **`DENIED (2)`** (Friend bấm `START`, chặn ở Access) vs **`CONDITIONS (13)`** (Owner bấm `START` khi LED tắt, chặn ở Body).<br>• Nhấc máy NFC sớm sau `AUTH1`: tra lại qua BLE `ACT.TAP_RESULT` trong 5 phút! |
| **4. Share** *(HELLA tr. 55–57)* | **OEM Relay:** Owner `invite` (gắn đích tài khoản Friend) → Friend `join` ký Proof-of-Possession `accept` → Owner `inspect` & `deliver` ký **Grant `G2` (108 B + 64 B ES256, chỉ `mask=UNLOCK`)** → Friend `collect` → Owner đặt giờ `ACT.TIME` (lưu bền sàn `state.floor`) → Friend dùng lần đầu (ghi `state.seen`) → `OP.FIRST_USE` → OEM `activated`. *(Có thêm đường QR trực tiếp bắt buộc đối chiếu vân tay 8 B.)* | • Chép QR/Grant sang máy thứ 3 có mở được không? **Không**, thiếu khóa riêng của Friend trong Keystore.<br>• Sửa thời hạn trong Grant? Sai chữ ký Owner → `INVALID_GRANT`.<br>• Reboot Access xong Friend bị lỗi gì? `RC.CLOCK (4)` vì ESP không có pin RTC; Owner phải đặt lại `ACT.TIME` (`>= state.floor`). |
| **5. Retire** *(HELLA tr. 58)* | **Trực tiếp:** Owner gửi `ACT.REVOKE(grantId)` lưu bền vào `state.revoked` (≤96).<br>**Hàng đợi OEM (`OP.OEM_EVENT`, 101 B):** `T0` báo mất (`op='loss'`, `kind=1` Friend / `kind=2` Owner) → `T1` đồng bộ BLE (`syncLoss`), Access kiểm `factory.issuer`, `sequence=last+1`, ghi NVS, cắt phiên, ký `ACK ('applied')` → `T2` OEM kiểm `ACK` đánh dấu `applied=true`. | • Tại sao giữa `T0` và `T1` Friend vẫn mở được? **Cửa sổ ngoại tuyến** — xe chưa nhận lệnh.<br>• Mất máy Owner có cần khóa cũ để hủy không? **Không!** Dùng máy thay thế + tài khoản OEM + nhấn nút `GPIO4` (chế độ `BOND`) để chuyển lệnh `kind=2` có chữ ký hãng; khóa cũ vào `state.retired`, mọi Friend cũ vô hiệu.<br>• Mất `ACK` gửi lại? `sequence===last && lastEvent` khớp → trả lại đúng `ACK`! |

# 4. Bảng ranh giới trung thực (Tránh mất điểm trước hội đồng!)

## 4.1. Chuẩn CCC Digital Key v4.1.0 vs. AutoKey Lite R2

| Thành phần | Đã triển khai trong AutoKey Lite R2 | Chưa thuộc phạm vi R2 / Khác với thương mại CCC |
|---|---|---|
| **Mật mã & Pair** | SPAKE2+ P-256 (`scrypt 4096,8,1`, `mod n-1 + 1`, xe gửi `Y` trước, `AES-CMAC-128`), 3 lượt thử bền, NFC 2 phiên, tracking receipt | Khung `0xA2 / OP.*` là profile lab; chưa có chuỗi chứng chỉ X.509 OEM/Instance CA, `WRITE/GET DATA` TLV chuẩn CCC và immobiliser token động cơ |
| **BLE** | Service UUID riêng `9f7b0000-...`, GATT trả `{1, 0x81}`, L2CAP CoC bảo mật, LE SC Only Lv4 | Dùng Passkey 6 số trên LCD thay cho OOB (`BLUETOOTH_PRIVILEGED`); chưa kiểm byte `DK_APDU`/RKE chuẩn CCC |
| **NFC** | HCE (`OwnerCard.java`), AID riêng `F0414B4C320101`, Standard Transaction (`0x70/74/71/72`) ECDH + HKDF + AES-GCM + chữ ký 2 chiều | Chưa có `Fast Transaction`, `Check Presence`, applet trong eSE và chế độ chạm khi hết pin (*Power Reserve*) |
| **Định vị & Share/Retire** | RKE bấm nút (xác thực màn hình), chạm NFC, Friend grant ES256, `FIRST_USE`, thu hồi offline có `ACK` | Không triển khai **UWB / BLE Channel Sounding / PEPS** (giới hạn phần cứng & chi phí); chưa có **Grace Period**, Fleet key, chia sẻ lại nhiều cấp |

## 4.2. Đã kiểm chứng trên Host/Emulator vs. Cần nghiệm thu trên bàn thử vật lý

- **ĐÃ ĐẠT (`R2/host/build/workshop-final.log`):** 12 test Node (`RFC 9383`, `RFC 4493`, độc lập `scrypt`, 3 lượt qua reboot, phục hồi mất receipt, lỗi NVS, quyền Friend, NFC 2 chạm); `test_body.c`; `bench.mjs`; `interop.mjs` (HTTP OEM + SQLite + 2× Java `CardProtocol` + C `reader.c` + C `logic.c` + `bluetooth=false` + sửa 1 bit `AUTH1` + thu hồi sau reboot); `vm_smoke.c` (QuickJS 48 KiB); build `app-debug.apk`, `autokey_r2.bin`, `body.bin`; và `R2Instrumentation.java` trên AVD API 37 (Keystore không xuất được, HCE manifest hợp lệ, mức bảo vệ đo được là `software`).
- **CHỜ BÀN THỬ VẬT LÝ:** Mua và đấu nối đầu đọc **PN532 HSU**; đo sóng BLE CoC & Passkey LCD thực tế; đo tốc độ APDU RF & tắt Bluetooth thực trên Redmi 12; đọc mức Keystore thật trên Redmi 12; kiểm sóng CAN 500 kbit/s + điện trở 60 Ω, mất nguồn vật lý và ánh sáng **LED `PC13`**.

# 5. Bản đồ File/Hàm, Đọc Log 3 đầu & Checklist 6 bước Demo LED

## 5.1. Tra cứu nhanh File → Hàm khi giảng viên mở mã nguồn

- `R2/oem/server.mjs`: `Manufacturer.account`, `provision`, `request` (13 `op` HTTP `/v1`), `serve`
- `R2/core/wire.mjs`: `OP/ACT/RC`, `packet`, `sign/verify`, `box` (HKDF+AES-GCM), `claims/grantFields` (108 B), `transaction`, `signedData`
- `R2/core/workshop-pair.mjs`: `workshopVerifier`, `vehicleOffer`, `vehicleFinish`, `cmac128`, `ceremonyKeys`
- `R2/core/phone.mjs`: `rpc`, `pairOwner`, `issueGrant`, `command`
- `R2/core/access.mjs`: `Access.openVerifier`, `enroll`, `oemEvent`, `exchange`, `policy`, `bodyResult`, `tick`
- `R2/core/nfc.mjs`: `readerCommand` (6 bước `0xA3`)
- `R2/mobile/ui.mjs` & `ble.mjs`: `actions.*`, `trackOwner`, `connect` (GATT → `CocTransport.open`), `send`
- `R2/android/.../r2/`: `Keys.java` (`publicBytes`, `protection`, `sign`), `DigitalKey.java` (`approve`, `save`), `CocTransport.java`, `OwnerCard.java`, `CardProtocol.java` (`process`), `PairMailbox.java`
- `R2/access/main/`: `board.c` (`worker`, `native 0..8`), `radio.c` (`on_gap`, `discover`, `coc`), `bus.c` (`bus_submit`, `poll_driver`), `pn532.c`, `reader.c` (`reader_present`, `pair_step`)
- `R2/body/`: `logic.c` (`body_tick`, `body_receive`), `bluepill.c` (`next_boot`, `main`, `GPIOC->BSRR` LED `PC13`, `log_tx` UART `PA9`)

## 5.2. Checklist đọc Log 3 đầu & 6 bước Demo mô hình LED

```text
Access: Access request=Na_JGdqS1fDiU8vhmqzs-A CAN=0x100 boot=7 tx=3
Body  : B 00000007/0003 1   (hoặc host: Body CAN=0x101 boot=7 tx=3 LED=OPEN [reply dropped])
Phone : UNKNOWN · Na_JGdqS1fDiU8vhmqzs-A   ← So khớp request, boot=7, tx=3 và mắt thường LED PC13!
```

1. **Chuẩn bị bàn:** Đo tĩnh `CANH↔CANL ≈ 60 Ω`; nạp `body.bin` (`0x08000000`), nạp `autokey_r2.bin`, đọc `ECU public key`, chạy `prepare.ps1` nạp `factory.bin` (`0x530000`), chạy `node oem/server.mjs serve`, chạy `adb reverse tcp:8787 tcp:8787`.
2. **Demo 1 (Pair/Connect):** Lấy PIN 8 số → giữ nút `GPIO4` 3s (`OWNER: OEM`) → kết nối BLE (nhập Passkey 6 số) → `Ghép Owner` → kiểm đã kích hoạt tracking.
3. **Demo 2 (Use BLE):** Bấm `Mở khóa` (xác nhận màn hình) → LED `PC13` sáng, app `OK` → bấm `Khóa lại` → LED tắt.
4. **Demo 3 (Use NFC):** Tắt hẳn Bluetooth trong Cài đặt Android → chạm PN532 → chỉ 1 khung CAN, LED `PC13` sáng.
5. **Demo 4 (Share Friend):** Đặt giờ `ACT.TIME` → mời `binh` → `join` → `deliver` (15 phút, chỉ `UNLOCK`) → `collect` → Bình mở LED `OK`, bấm `START` bị **`DENIED`** (0 khung CAN) → đọc `OP.FIRST_USE`.
6. **Demo 5 & 6 (Retire & Lỗi CAN):** Báo mất Friend (`T0`: vẫn mở được) → `syncLoss` (`T1/T2`: `REVOKED`) → reboot ESP32-S3 (vẫn `REVOKED`!). Ngắt nguồn Body > 600 ms → chứng minh `CAN_NOT_READY`.

# 6. Bộ 15 câu hỏi phản biện hội đồng bảo vệ & Cách trả lời chuẩn xác

:::qa 15 Câu hỏi thường gặp nhất của Hội đồng và Đáp án ngắn gọn, trúng đích
**1. Tại sao không đưa khóa riêng của hãng (`issuer`) vào điện thoại Owner để Owner tự ký lệnh kích hoạt/thu hồi cho gọn?**
> Hai danh tính có vai trò tách biệt. Điện thoại Owner giữ khóa riêng để ký hành động và cấp grant Friend. Hãng (`oem/server.mjs`) giữ `car.issuer` để chứng nhận chủ sở hữu tài khoản, ký biên nhận tracking và ký lệnh thu hồi **kể cả khi điện thoại Owner đã bị mất**! Đưa khóa hãng xuống điện thoại sẽ phá vỡ hoàn toàn khả năng thu hồi khi mất máy *(docs/KIEM_CHUNG_R2.md)*.

**2. Vì sao không dùng mật mã mạnh để chặn tấn công Relay thay vì cần UWB hay BLE Channel Sounding?**
> Vì trong tấn công Relay, kẻ trộm không giải mã và không sửa gói tin — chúng chuyển tiếp thời gian thực thử thách của xe tới chìa khóa thật và đưa chữ ký thật về xe. Chữ ký hoàn toàn hợp lệ và tươi mới, nên chỉ đo **thời gian bay vật lý (ToF)** mới phát hiện độ trễ phát sinh *(HELLA PDF tr. 12–15)*.

**3. Vậy AutoKey Lite R2 không có UWB thì có bị Relay Attack không? Nhóm xử lý thế nào?**
> Nếu làm mở khóa thụ động tự mở khi lại gần (PEPS) bằng BLE RSSI thì sẽ bị Relay Attack. Vì giới hạn phần cứng/chi phí không có UWB, R2 **chủ động không triển khai PEPS thụ động**, mà dùng **RKE bấm nút đòi xác thực màn hình (`DigitalKey.approve`)** kết hợp **chạm vật lý NFC ≤ 4 cm** *(docs/KIEM_CHUNG_R2.md)*.

**4. Giao thức SPAKE2+ giải quyết bài toán gì mà `SHA-256(PIN || nonce)` không làm được?**
> `SHA-256(PIN || nonce)` cho phép kẻ nghe lén bắt 1 cặp `(nonce, hash)` rồi dò ngoại tuyến toàn bộ 10⁶–10⁸ mã PIN trong chưa đầy 1 giây mà xe không biết. SPAKE2+ dùng điểm mặt nạ `M, N` và khóa tạm bí mật `x, y` khiến kẻ nghe lén không có cách nào kiểm tra phỏng đoán ngoại tuyến (kể cả đoán trúng PIN vẫn dừng ở `Z = ???`); mọi phỏng đoán buộc phải hỏi trực tiếp xe, nơi xe giới hạn cứng 3 lượt bền qua reboot *(HELLA HTML P.64–74)*.

**5. Nếu kẻ tấn công tháo chip nhớ ESP32-S3 đọc trộm được phân vùng `akl_oem`, chúng có lấy được mã PIN 8 chữ số không?**
> Không lấy trực tiếp được vì `factory.bin` chỉ chứa `(salt, w0, L = w1·P)`, không chứa PIN hay `w1`. Hơn nữa, vì `(w0, w1)` được dẫn xuất qua hàm chậm tốn bộ nhớ **`scrypt(N=4096, r=8, p=1)`**, chi phí tấn công thử đoán ngoại tuyến từ verifier bị đẩy lên rất cao *(HELLA PDF tr. 94; `workshop-pair.mjs`)*.

**6. Khóa riêng trên điện thoại Android không xuất được ra ngoài thì đã đạt chuẩn CCC chưa?**
> Chưa! Đọc được `KeyInfo` và chứng minh `getEncoded() == null` là bằng chứng bảo mật tốt cho ứng dụng học tập, nhưng chuẩn CCC còn quy định applet trong chip **eSE** độc lập (chạy khi pin yếu), chuỗi chứng chỉ **Instance CA**, đúng byte giao thức `DK_APDU`/`WRITE DATA`, OOB BLE pairing, UWB ranging và quy trình chứng nhận liên thông *(docs/KIEM_CHUNG_R2.md)*.

**7. Tại sao kênh BLE của R2 lại phức tạp: phải Bond xong mới đọc GATT rồi mở thêm L2CAP CoC?**
> Theo kiến trúc CCC *(HELLA tr. 34)*, GATT chỉ là quầy thông tin để đọc phiên bản (`1`) và mã `SPSM (0x81)`, còn toàn bộ gói Digital Key dài tới 180 byte chạy trên kênh **L2CAP CoC** có kiểm soát luồng theo tín dụng (credit). R2 bắt buộc `secure(h)` (LE SC Only, MITM, Bonded, khóa 16 byte) trước cả GATT lẫn CoC để đảm bảo mọi dữ liệu ứng dụng luôn đi trong đường hầm mã hóa.

**8. Nếu điện thoại tắt hoàn toàn Bluetooth, chạm NFC mở đèn LED hoạt động bằng cách nào?**
> Khi chạm ≤ 4 cm vào đầu đọc PN532, điện thoại chạy dịch vụ **HCE (`OwnerCard.java`)** trên đường **ISO-DEP**, nhận `SELECT AID (F0414B4C320101)` rồi thực hiện Standard Transaction độc lập (`AUTH0 0x70` thỏa thuận ECDH tạm → `AUTH1 0x71` xác thực hai chiều trong đường hầm AES-GCM → `EXCHANGE 0x72` nhận kết quả Body đã ký). Đã chứng minh hoàn toàn không gọi BLE nhờ chốt chặn `bluetooth = false` trong `interop.mjs`.

**9. Tại sao ghép Owner qua NFC phải chạm 2 lần và nhấc máy ở giữa?**
> Bám sát quy trình NFC 2 phiên của FORVIA HELLA *(PDF tr. 53)*: lần chạm 1 chạy SPAKE2+ qua `PairMailbox` (`0x75/0x76`) và chỉ ghi khóa vào trạng thái chờ **`state.staged`** (chặn tự xác nhận trên cùng phiên nhờ `link.staging = true`). Người dùng phải nhấc máy kết thúc `lease`, rồi chạm lần 2 chạy `AUTH0/AUTH1` (`purpose=7`, `ACT.CHECK_OWNER`) để chứng minh giữ khóa dài hạn trước khi nâng lên `state.owner` và chạy tracking.

**10. Nếu Friend sửa thời hạn trong mã QR hoặc chép QR sang điện thoại khác thì điều gì xảy ra?**
> Sửa dù chỉ 1 bit thời hạn hay bitmask quyền làm sai chữ ký ES256 của Owner trên 108 byte Grant `G2` → Access lập tức từ chối **`INVALID_GRANT`**. Chép nguyên văn QR sang máy khác cũng vô ích vì máy kia không có khóa riêng tương ứng với `friendPubKey` trong Grant để ký thử thách `OP.PROOF`.

**11. Khi nào thì Friend nhận lỗi `CLOCK`, `EARLY`, `EXPIRED`, `DENIED`, `REVOKED`? Tại sao thứ tự kiểm tra lại quan trọng?**
> Trong `Access.policy()` (`access.mjs` dòng 101–109), thứ tự là `REVOKED → CLOCK → EARLY → EXPIRED → mask (DENIED)`. Kiểm `REVOKED` đầu tiên đảm bảo chìa đã thu hồi luôn báo `REVOKED` ngay cả sau khi ESP32-S3 reboot chưa đặt lại giờ `ACT.TIME` (tránh báo nhầm `CLOCK`).

**12. Chuyện gì xảy ra khi bấm báo mất máy Friend trên PC nhưng Access ECU đang ngoại tuyến?**
> Ở mốc `T0`, chỉ mới xếp lệnh vào SQLite trên PC; xe ngoại tuyến chưa biết nên Friend còn hạn vẫn mở được. Chỉ khi Owner đồng bộ qua BLE (`T1`, `OP.OEM_EVENT`), Access mới kiểm chữ ký hãng, ghi bền vào `state.revoked` (bền qua reboot) và ký trả `ACK` về OEM (`T2`). Muốn tuyên bố "đã thu hồi trên xe", phải có chữ ký `ACK` của chính ECU!

**13. Mất luôn điện thoại Owner thì làm sao thu hồi và ghép điện thoại mới?**
> Đăng nhập tài khoản OEM trên máy thay thế, tạo sự kiện `loss (kind=2)`. Nhấn giữ nút `GPIO4` trên bo để mở cửa sổ `BOND`, kết nối BLE và bấm `syncLoss`. Vì lệnh thu hồi do **khóa riêng hãng** ký nên không cần khóa Owner cũ; Access đưa khóa Owner cũ vào `state.retired`, xóa `owner` (làm vô hiệu toàn bộ Friend cũ) và trả `ACK`. Sau đó quản trị cấp `factory.bin` đời mới để ghép máy thay thế.

**14. Phân biệt hai mã lỗi `CAN_NOT_READY` và `UNKNOWN` khi bấm Mở khóa LED.**
> `CAN_NOT_READY (6)`: Access kiểm tra thấy bus CAN chưa đủ 3 heartbeat liên tiếp hoặc lỗi bus → **chưa gửi khung CAN nào**, chắc chắn LED chưa đổi. `UNKNOWN (7)`: Access **đã gửi khung `0x100`**, nhưng quá `300 ms` không nhận được phản hồi `0x101` (hoặc rớt sóng BLE) → LED có thể **đã bật sáng**, cần kiểm tra log hai đầu và quan sát mắt thường LED `PC13` trước khi bấm lại!

**15. Vì sao không thể nâng cấp phần mềm trên ESP32-S3 để bổ sung BLE Channel Sounding?**
> Vì phép đo pha (PBR) và thời gian nano-giây (RTT) của Channel Sounding chạy hoàn toàn trong **phần cứng Controller của chip Bluetooth Core 6.0+**. ESP32-S3 chỉ tích hợp Controller BLE 5 nên cần nâng cấp phần cứng SoC mới ở giai đoạn mở rộng tiếp theo *(HELLA HTML P.50; docs/KIEM_CHUNG_R2.md)*.
:::

# 7. Bảng tra cứu mã lệnh (`OP`, `ACT`, `RC`) và Lệnh chạy nhanh

| Nhóm mã (`R2/core/wire.mjs`) | Giá trị số và ý nghĩa thực tế cần nhớ khi đọc log / trả lời hội đồng |
|---|---|
| **Opcode (`OP`)** | `1 INFO` · `2 SHARE` · `3 CONFIRM` · `4 BIND` · `5 PRESENT` · `6 BEGIN` · `7 PROOF` · `8 POLL` · `9 OEM_EVENT` · `10 STATUS` · `11 ACTIVATE` · `12 FIRST_USE` · `13 OFFER` |
| **Hành động (`ACT`)** | `1 LOCK` · `2 UNLOCK` · `4 START` · `16 TIME` · `17 REVOKE` · `18 CHECK_OWNER` · `19 TAP_RESULT` |
| **Mã kết quả (`RC`)** | `0 OK` · `1 ALREADY` · `2 DENIED` · `3 EXPIRED` · `4 CLOCK` · `5 REVOKED` · `6 CAN_NOT_READY` · `7 UNKNOWN` · `8 PENDING` · `9 BUSY` · `10 EARLY` · `11 STORAGE` · `12 BODY_FAULT` · `13 CONDITIONS` |
| **APDU NFC (`reader.c`)** | `SELECT AID F0414B4C320101` (`'P'=80` pair, `'S'=83` confirm, `'D'=68` unlock) · `0x70 AUTH0` · `0x74 Grant` · `0x71 AUTH1` · `0x72 Result` · `0x75/0x76 PairMailbox` |
| **Lệnh chạy kiểm thử Windows** | `powershell -ExecutionPolicy Bypass -File R2/host/check.ps1` (test host) · `verify.ps1 -EmulatorSerial emulator-5582` (test + build + AVD) · `node oem/server.mjs serve` (OEM) |

