# AutoKey Lite R2 — Hệ thống Khóa Xe Số (Digital Key) trên Mô hình Hai ECU

**AutoKey Lite R2** là mô hình học tập và triển khai thực tế hệ thống **Smart Car Access / Digital Key**, lấy cảm hứng từ đặc tả **CCC Digital Key** và tài liệu workshop **FORVIA HELLA**. Dự án mô phỏng trọn vẹn vòng đời một chiếc chìa khóa số (**Pair · Connect · Use · Share · Retire**) từ ứng dụng **Android** và **OEM Server** xuống hai vi điều khiển **Access ECU (ESP32-S3)** và **Body ECU (STM32F103C8T6 Blue Pill)** giao tiếp qua **CAN Bus**, biểu diễn trạng thái đóng/mở cửa bằng **LED `PC13`**.

> **Lưu ý phạm vi:** Đây là mô hình học tập chạy trên bàn mạch LED (không can thiệp xe thật). Giao thức vận hành bám sát kiến trúc và nguyên lý bảo mật của workshop CCC/HELLA nhưng dùng định dạng gói gọn riêng cho môi trường thử nghiệm.

---

## Mục lục

1. [Kiến trúc tổng thể & Nguyên lý hoạt động](#1-kiến-trúc-tổng-thể--nguyên-lý-hoạt-động)
2. [Phân tích kiến trúc phần mềm & Cây thư mục](#2-phân-tích-kiến-trúc-phần-mềm--cây-thư-mục)
3. [Sơ đồ phần cứng & Nối dây trên bàn](#3-sơ-đồ-phần-cứng--nối-dây-trên-bàn)
4. [Thiết lập môi trường & Thao tác Terminal trong VS Code](#4-thiết-lập-môi-trường--thao-tác-terminal-trong-vs-code)
5. [Hướng dẫn chạy trên bàn từng bước (từ lúc chưa nạp đến khi mở LED)](#5-hướng-dẫn-chạy-trên-bàn-từng-bước)
6. [Thao tác những lần mở lại sau này & Khi sửa code](#6-thao-tác-những-lần-mở-lại-sau-này--khi-sửa-code)
7. [Kịch bản kiểm thử trên phần cứng thật](#7-kịch-bản-kiểm-thử-trên-phần-cứng-thật)
8. [Xử lý nhanh các lỗi hay gặp](#8-xử-lý-nhanh-các-lỗi-hay-gặp)

---

## 1. Kiến trúc tổng thể & Nguyên lý hoạt động

### 1.1. Mô hình phân tách trách nhiệm (Trust & Responsibility Model)

Hệ thống tách rõ 4 thành phần để không một khâu đơn lẻ nào nắm toàn quyền giả mạo lệnh mở cửa:

```text
                ┌───────────────────────────────────────────────────────┐
                │          OEM Server cục bộ (PC · Node/SQLite)         │
                │  http://127.0.0.1:8787/v1 (nối qua adb reverse 8787)  │
                │  Tài khoản · Verifier SPAKE2+ · Tracking · Thu hồi    │
                └──────────────────────────┬────────────────────────────┘
                                           │ HTTPS/HTTP JSON (Bearer token)
                                           ▼
┌───────────────────────────────────────────────────────────────────────────────┐
│                  Điện thoại Android (Owner / Friend)                          │
│  Android Keystore (P-256 ECDSA) · BLE GATT + L2CAP CoC · NFC HCE (ISO-DEP)    │
└───────────────────┬───────────────────────────────────────┬───────────────────┘
                    │ BLE LE Secure Connections             │ NFC HCE (APDU)
                    │ L2CAP CoC (PSM 0x0081 / 129)          │ AID F0414B4C320101
                    ▼                                       ▼
┌───────────────────────────────────────────────────────────────────────────────┐
│                       Access ECU — ESP32-S3 N16R8                             │
│  NimBLE · PN532 HSU · ST7735S LCD · Nút GPIO4 · QuickJS-NG + mbedTLS HW MPI   │
│  Quản lý phiên, xác thực mật mã, kiểm quyền Owner/Friend, lưu NVS bền vững    │
└───────────────────┬───────────────────────────────────────▲───────────────────┘
                    │ CAN 0x100 (Command) · 0x181 (HB)      │ CAN 0x101 (Result) · 0x180 (HB)
                    │            CAN Bus 500 kbit/s (2 × SN65HVD230)
                    ▼                                       │
┌───────────────────────────────────────────────────────────────────────────────┐
│                 Body ECU — STM32F103C8T6 (Blue Pill)                          │
│  Kiểm tra Boot ID + Transaction ID chống phát lại · Liên động cửa/START       │
│  Điều khiển LED PC13 (Cửa mở / khóa) và phản hồi trạng thái về Access         │
└───────────────────────────────────────────────────────────────────────────────┘
```

**Nguyên tắc cốt lõi:** *Điện thoại chỉ gửi yêu cầu có chữ ký; Access ECU quyết định quyền và kiểm mật mã; Body ECU chỉ chấp hành lệnh từ CAN Bus hợp lệ, thay đổi LED `PC13` và báo kết quả có mã giao dịch ngược lại.*

### 1.2. Các lớp truyền thông & bảo mật triển khai trong R2

| Lớp | Chi tiết kỹ thuật thực tế trong R2 |
|---|---|
| **BLE Pairing & Transport** | NimBLE bật **LE Secure Connections Only** (`sm_sec_lvl=4`, `MITM=1`, DisplayOnly 6 chữ số trên LCD, tối đa 4 bond). Sau khi bond, Android đọc characteristic GATT `9f7b0001-...` (thuộc service `9f7b0000-6b4e-4c8f-a4e8-9a1b2c3d4e5f`) lấy phiên bản `0x01` + **SPSM `0x0081` (129)** rồi mở kênh **LE L2CAP CoC** truyền khung `[2 byte length][0xA2][OP][payload]`. |
| **NFC HCE & Reader** | Đầu đọc **PN532** chạy chế độ **HSU (UART1 115200 bps)** trao đổi APDU ISO-DEP với dịch vụ Android HCE (`OwnerCard.java`, AID `F0 41 4B 4C 32 01 01`). Phiên NFC thiết lập khóa phiên tạm bằng **ECDH P-256** và mã hóa các thông điệp tiếp theo bằng **AES-256-GCM** (gắn `rfHash` vào transcript xác thực để chống relay/chuyển kênh). |
| **Mật mã khóa công khai** | Dùng chuẩn **NIST P-256 (`secp256r1`)**: trên Android khóa riêng được tạo và lưu trong **Android Keystore** (TEE/StrongBox nếu máy hỗ trợ, buộc mở khóa màn hình khi ký); trên ESP32-S3 toàn bộ nhân điểm, SPAKE2+, ECDSA ký/kiểm và ECDH được tăng tốc bằng **C `mbedTLS` + Hardware MPI** trong `R2/access/main/board.c`. |
| **CAN Bus & Chống phát lại** | CAN 500 kbit/s dùng 4 ID: `0x100` (Lệnh Access→Body), `0x101` (Phản hồi Body→Access), `0x180` (Heartbeat Body mỗi 200 ms), `0x181` (Heartbeat Access mỗi 200 ms). Access chỉ gửi lệnh khi nhận đủ **3 nhịp heartbeat liên tiếp** (<600 ms); Body lưu `boot_id` vào trang flash cuối và kiểm `transaction_id` tăng dần để loại bỏ khung lặp. |
| **Lưu trữ bền vững (NVS)** | ESP32-S3 giữ 2 phân vùng NVS riêng của R2: `akl_r2` (`0x120000`, 64 KB) lưu khóa riêng ECU, khóa công khai Owner, bộ đếm thử ghép, mốc đồng hồ `floor`, danh sách Friend đã thu hồi (`revoked`, tối đa 96 mục); và `akl_oem` (`0x530000`, 24 KB) lưu phiếu `factory.bin` của hãng. |

### 1.3. Năm luồng vòng đời chìa khóa số

1. **Pair (Đăng ký Owner):**
   - Hãng sinh mã PIN 8 chữ số, băm bằng **scrypt** (`N=4096, r=8, p=1`) ra cặp `(w0, w1)` và điểm verifier `L = w1·G`, đóng gói cùng khóa công khai `issuer` vào `factory.bin` nạp ở `0x530000` (xe **không lưu PIN gốc**).
   - Chủ xe giữ nút `GPIO4` (3 giây, hoặc 8 giây nếu còn dữ liệu R1 cũ) để mở cửa sổ 60 giây (`OWNER: OEM` trên LCD).
   - Điện thoại và Access chạy nghi thức **SPAKE2+ (P-256)** (`OP.INFO → OP.OFFER → OP.SHARE → OP.CONFIRM` với xác nhận `M1/M2` bằng **AES-128-CMAC**). Mỗi phiếu `ticket` chỉ cho tối đa **3 lượt bắt đầu thất bại**.
   - Hai bên dùng khóa phiên `K_shared` (qua **HKDF-SHA256 + AES-256-GCM**) để trao đổi khóa công khai Owner (`OP.BIND`) và biên nhận. Sau đó điện thoại lấy biên nhận `OP.STATUS`, gửi về OEM Server (`enrolled`) để nhận chữ ký **tracking**, rồi nộp lại xe (`OP.ACTIVATE`) — xe chỉ mở khóa thao tác RKE/NFC sau khi hoàn tất tracking.
   - *(Với ghép qua NFC: quy trình bắt buộc **2 lần chạm tách biệt** — lần 1 lưu `staged`, lần 2 xác minh quyền sở hữu khóa `CHECK_OWNER` rồi mới kích hoạt.)*
2. **Connect (Kết nối):**
   - Quét BLE theo Service UUID `9f7b0000-...`, ghép đôi bảo mật (passkey 6 số hiển thị trên LCD ở lần đầu), đọc GATT lấy PSM `129`, mở socket **L2CAP CoC** (với timeout 12 giây/lệnh ở `CocTransport.java`).
3. **Use (Sử dụng — Mở khóa / Khóa lại / START):**
   - **Xác thực hai chiều (Mutual Auth):** Điện thoại gửi `OP.BEGIN` (hành động + `grantId` + nonce điện thoại) → Access trả `nonce` 16 byte + chữ ký ECDSA (`car`) → Điện thoại kiểm chữ ký xe, yêu cầu người dùng xác nhận màn hình và gửi chữ ký (`OP.PROOF`) → Access xác minh chữ ký và chính sách.
   - **Thực thi CAN & Trạng thái rõ ràng:** Access phát khung `0x100` xuống Body ECU (hạn chờ 300 ms). Body kiểm liên động (ví dụ `START` bị từ chối với mã `CONDITIONS` nếu cửa đang khóa), đổi LED `PC13`, trả `0x101`. Access ký kết quả trả app (`OK`, `ALREADY`, `CONDITIONS`, `CAN_NOT_READY`, hoặc `UNKNOWN` nếu lệnh đã gửi lên CAN nhưng mất gói phản hồi).
4. **Share (Chia sẻ Friend Key):**
   - Owner tạo lời mời trên OEM Server (`invite`) → Friend gửi khóa công khai có chữ ký chứng minh sở hữu (`accept`) → Owner đặt thời hạn (1–1440 phút) và ký **Grant 108 byte** (`ACT.UNLOCK`, giới hạn thời gian `[start, end]`) gửi qua hãng (`deliver`) → Friend nhận chìa (`collect`).
   - Khi Friend kết nối (sau khi Owner mở cửa sổ bond bằng nút `GPIO4` và đã bấm **Đặt giờ cho Access**), Friend trình `OP.PRESENT` (chỉ được phép `UNLOCK`; thử `START` bị từ chối `DENIED`; quá hạn báo `EXPIRED`; nếu chưa có giờ sau reboot báo `CLOCK`). Lần dùng thành công đầu tiên được Access ghi nhận để báo bằng chứng `OP.FIRST_USE` về hãng.
5. **Retire (Thu hồi Friend / Báo mất Owner):**
   - Owner gửi yêu cầu mất chìa (`loss` loại `friend` hoặc `owner`) lên OEM Server → hãng xếp lệnh thu hồi có **số thứ tự đơn điệu (`sequence`)** và chữ ký `issuer`.
   - Khi Owner kết nối BLE và bấm **Chuyển lệnh thu hồi sang xe** (`OP.OEM_EVENT`), Access kiểm chữ ký hãng, lưu `grantId` vào bảng `revoked` trong NVS (hoặc xóa sạch `owner` + `revoked`, đưa khóa Owner cũ vào `retired` nếu báo mất Owner) và trả biên nhận ký xác nhận (`ack`) về hãng. Trạng thái thu hồi tồn tại bền vững qua reboot.

---

## 2. Phân tích kiến trúc phần mềm & Cây thư mục

```text
autokey/
├── README.md                    # Tài liệu tổng quan, phân tích và hướng dẫn thao tác
├── .gitignore                   # Bỏ qua thư viện, tệp build và bí mật OEM cục bộ
├── .vscode/
│   ├── settings.json            # Profile Terminal "ESP-IDF 5.5.1" + ẩn thư mục build
│   └── tasks.json               # 4 tác vụ 1-bấm (Monitor, Flash Factory, Build+Flash App, OEM Server)
└── R2/
    ├── package.json             # Khai báo phụ thuộc JS/Capacitor và scripts npm
    ├── build.mjs                # Đóng gói esbuild: engine.js (cho ESP32) và dist/app.js (cho Android)
    ├── capacitor.config.json    # Cấu hình đóng gói Capacitor Web -> Android
    ├── core/                    # Lõi giao thức & mật mã dùng chung (Node · QuickJS · Android)
    │   ├── access.mjs           # Máy trạng thái trung tâm của Access ECU (Pair/Use/Share/Retire)
    │   ├── phone.mjs            # Luồng phía điện thoại (pairOwner, command, issueGrant, rpc)
    │   ├── wire.mjs             # Đóng gói khung 0xA2, mã lệnh OP/ACT/RC, P-256/HKDF/AES-GCM + hook native EC
    │   ├── workshop-pair.mjs    # Nghi thức SPAKE2+ Workshop P.76 (scrypt, vehicleOffer/Finish, CMAC-128)
    │   └── nfc.mjs              # Máy trạng thái phiên NFC bảo vệ bằng ECDH + AES-GCM (khung nội bộ 0xA3)
    ├── shared/                  # Mã C dùng chung giữa Access ECU và bộ test host
    │   ├── include/             # access_types.h, board_pins.h, lcd_display.h, protocol.h
    │   └── src/                 # lcd_display.c (driver ST7735S bitmap 5x7), protocol.c (CAN codec)
    ├── access/                  # Firmware Access ECU — ESP32-S3 N16R8 (ESP-IDF 5.5.1)
    │   ├── CMakeLists.txt       # Dự án ESP-IDF mục tiêu esp32s3
    │   ├── sdkconfig.defaults   # Cấu hình Flash 16MB, Octal PSRAM 8MB, NimBLE SC-Only + L2CAP CoC
    │   ├── partitions.csv       # Bảng phân vùng (akl_r2 0x120000, app r2 0x130000, akl_oem 0x530000)
    │   ├── engine.mjs           # Cầu nối giữa QuickJS (AKL.*) và core/access.mjs
    │   ├── build.ps1            # Script build đầy đủ: bundle engine.js -> idf.py build
    │   └── main/
    │       ├── CMakeLists.txt   # Đăng ký nguồn C, nhúng engine.js, bật -fno-strict-aliasing cho QuickJS
    │       ├── board.c          # Task worker akl2, QuickJS runtime, mbedTLS HW MPI P-256, NVS, LCD, nút GPIO4
    │       ├── radio.c          # NimBLE GAP/GATT/SMP (Passkey DisplayOnly) + L2CAP CoC server PSM 0x81
    │       ├── bus.c            # Driver TWAI CAN 500 kbit/s, heartbeat 200 ms, hàng đợi lệnh/phản hồi
    │       ├── reader.c         # Máy trạng thái đầu đọc ISO-DEP (SELECT AID, polling kết quả & ghép NFC)
    │       └── pn532.c          # Giao tiếp vật lý PN532 qua UART1 HSU (GPIO15/16)
    ├── body/                    # Firmware Body ECU — STM32F103C8T6 Blue Pill
    │   ├── bluepill.c           # Khởi tạo clock/CAN1/PB8-PB9/LED PC13/Flash counter/UART1 debug PA9
    │   ├── logic.c / logic.h    # Logic kiểm tra boot_id, transaction_id, liên động cửa & trạng thái LED
    │   ├── bluepill.ld          # Linker script STM32F103C8T6
    │   └── build.ps1            # Biên dịch arm-none-eabi-gcc -> R2/body/build/body.bin
    ├── mobile/                  # Ứng dụng Web/Mobile nhúng trong Android WebView
    │   ├── index.html           # Giao diện tiếng Việt đầy đủ 5 luồng thao tác
    │   ├── ui.mjs               # Điều phối UI, gọi OEM HTTP API, Keystore, BLE và NFC
    │   ├── ble.mjs              # Quản lý quét/kết nối BLE, tạo bond, đọc PSM và trao đổi L2CAP CoC
    │   └── qr/                  # Bộ sinh QR SVG cục bộ (qrImage.ts + qr-vendor)
    ├── android/                 # Dự án Android Gradle + Plugin Native Java
    │   └── app/src/main/java/com/autokeylite/r2/
    │       ├── Keys.java        # Sinh và ký ECDSA P-256 trong Android Keystore (có xác nhận màn hình)
    │       ├── DigitalKey.java  # Plugin Capacitor nối WebView với Keystore, lưu trạng thái, NFC
    │       ├── CocTransport.java# Socket BLE L2CAP CoC (timeout 12s/khung)
    │       ├── OwnerCard.java   # Dịch vụ Android HCE (HostApduService) tiếp nhận APDU từ PN532
    │       ├── CardProtocol.java# Xử lý giao thức thẻ HCE (ECDH + AES-GCM + ký AUTH1)
    │       └── PairMailbox.java # Hộp thư trung gian ghép Owner qua NFC giữa UI và HCE
    ├── oem/                     # Dịch vụ hãng cục bộ
    │   ├── server.mjs           # CLI quản lý tài khoản/provision và HTTP server 127.0.0.1:8787/v1 (SQLite)
    │   └── prepare.ps1          # Tạo ticket + biên dịch ảnh NVS 24576 byte (factory.bin cho 0x530000)
    └── host/                    # Kiểm thử tự động trên PC (không cần phần cứng)
        ├── check.ps1            # Chạy toàn bộ test Node + C Body + bench + Java HCE/C Reader interop
        ├── verify.ps1           # Chạy check.ps1 + build cả 3 thành phần (Body, Access, Android)
        ├── test.mjs             # 12 bộ test đơn vị (RFC 9383 SPAKE2+, Workshop P.76, BLE/NFC/Friend/Retire)
        ├── interop.mjs          # Kiểm thử liên thông chéo: JS Phone + C Reader + Java HCE + C Body + OEM HTTP
        ├── bench.mjs            # Mô phỏng kịch bản CAN OK / ALREADY / CAN_NOT_READY / UNKNOWN
        └── vm_smoke.c           # Kiểm thử nạp thực tế engine.js trên QuickJS-NG
```

> **Chi tiết kỹ thuật quan trọng đã khắc phục trên phần cứng thật ESP32-S3:**
> - **Tắt strict aliasing cho QuickJS-NG** (`-fno-strict-aliasing` trong `R2/access/main/CMakeLists.txt`): tránh lỗi GCC 14.2 `-Os` tối ưu mất lệnh cập nhật `it->idx` trong `js_string_iterator_next` gây lặp vô hạn và OOM khi khởi chạy `engine.js`.
> - **Tăng tốc phần cứng mbedTLS P-256** (`ecMul`, `ecMulAdd`, `ecSign`, `ecVerify` trong `R2/access/main/board.c`): chuyển toàn bộ nhân điểm SPAKE2+, ký/kiểm ECDSA và ECDH từ JS `BigInt` (>12 giây, quá hạn `CocTransport`) xuống bộ tăng tốc MPI phần cứng trên ESP32-S3 (chỉ còn vài chục mili-giây).

---

## 3. Sơ đồ phần cứng & Nối dây trên bàn

> **Quy tắc an toàn nguồn:** Luôn **rút USB của cả hai bo, ST-LINK và USB–UART trước khi đổi dây**. Cấp từng bo từ **1 nguồn duy nhất**. Khi hai bo dùng hai nguồn USB riêng, **chỉ nối chung `GND`**, tuyệt đối **không nối chung `3V3`/`5V`** giữa hai bo.

### 3.1. Bên trái — Access ECU (`ESP32-S3 N16R8`)

| Chân ESP32-S3 | Nối tới | Ghi chú |
|---|---|---|
| `3V3`, `GND` | `VCC (3.3V)`, `GND` của SN65HVD230 (trái) | Nếu module có chân `RS`, nối `RS -> GND` |
| `GPIO17` | `D / TXD / CTX` của SN65HVD230 (trái) | CAN TX (500 kbit/s) |
| `GPIO18` | `R / RXD / CRX` của SN65HVD230 (trái) | CAN RX (500 kbit/s) |
| `GPIO12`, `GPIO11` | `SCL/SCK`, `SDA/MOSI` của LCD ST7735S | Kiểm tra đúng thứ tự, không đảo 11–12 |
| `GPIO10`, `GPIO9`, `GPIO8` | `CS`, `DC/A0/RS`, `RES/RST` của LCD ST7735S | SPI2, 128×160 |
| `VCC`, `GND`, `BLK` LCD | Nguồn theo nhãn LCD (`3V3` hoặc `5V`), `GND` chung | Firmware không điều khiển chân `BLK` |
| `GPIO4` | 1 tiếp điểm nút nhấn thường hở; chân kia xuống `GND` | Với nút 4 chân chọn 2 chân chỉ thông lúc nhấn (không dùng nút `BOOT` vì `BOOT` là `GPIO0`) |
| `GPIO15`, `GPIO16` | `RX`, `TX` của PN532 *(chéo TX–RX)* | Đặt công tắc/jumper PN532 sang chế độ **HSU/UART** trước khi cấp nguồn |

### 3.2. Bên phải — Body ECU (`STM32F103C8T6 Blue Pill`) & Bus CAN

| Từ đâu | Đến đâu | Ghi chú |
|---|---|---|
| Blue Pill `3V3`, `GND` | `VCC`, `GND` của SN65HVD230 (phải) | |
| Blue Pill `PB9`, `PB8` | `PB9 -> CTX/TXD`; `PB8 <- CRX/RXD` của SN65 phải | CAN1 remap trên PB8/PB9 |
| SN65 trái `CANH`, `CANL` | `CANH -> CANH` phải; `CANL -> CANL` phải | Đo khi ngắt nguồn ~**60 Ω** (hai điện trở 120 Ω song song ở hai đầu bus) |
| ESP32-S3 `GND` | Blue Pill `GND` | Bắt buộc nối chung mass |
| LED cửa | Dùng sẵn LED **`PC13`** trên Blue Pill | Chỉ quan sát `PC13` đổi khi bấm lệnh |
| *(Tùy chọn)* Debug UART | `PA9` Blue Pill → `RX` USB-UART 3,3V (`GND` chung) | 115200 8N1, in dòng `B ...` theo dõi boot ID & mã giao dịch |

---

## 4. Thiết lập môi trường & Thao tác Terminal trong VS Code

### 4.1. Yêu cầu công cụ trên Windows
- **Node.js** (≥ v22.5 có `node:sqlite`), **GCC** (MinGW/TDM-GCC), **JDK 21** (`javac`/`java`), **Android SDK Platform-Tools** (`adb`).
- **ESP-IDF v5.5.1** (cài qua EIM tại `C:\esp\v5.5.1\esp-idf` và `C:\Espressif\tools`).
- **STM32CubeProgrammer** + **ST-LINK** (nạp `body.bin`), và `arm-none-eabi-gcc` + STM32CubeF1 (nếu build lại `body.bin`).

### 4.2. Cài đặt lần đầu sau khi `git clone`

```powershell
cd autokey

# 1. Cài các gói Node theo đúng file khóa
npm.cmd --prefix R2 ci

# 2. Chạy toàn bộ kiểm thử tự động trên PC (không cần cắm phần cứng)
powershell -ExecutionPolicy Bypass -File R2/host/check.ps1
```

Dấu hiệu đạt: 12/12 test Node **PASS**, `PASS Blue Pill logic`, mô phỏng CAN (`OK` / `CAN_NOT_READY` / `UNKNOWN`), và toàn bộ chuỗi liên thông Java HCE / C Reader / OEM HTTP đều **PASS**.

### 4.3. Cách mở đúng 3 tab Terminal trong VS Code

Dự án đã cấu hình sẵn [.vscode/settings.json](.vscode/settings.json) và [.vscode/tasks.json](.vscode/tasks.json) để bạn không cần gõ lặp lại đường dẫn Python/esptool mỗi khi tắt mở terminal *(không cần dùng lệnh `ESP-IDF: Open ESP-IDF Terminal` của extension)*.

Mở Terminal trong VS Code (`Ctrl + `` `) và tạo 3 tab:

| Tab | Cách mở | Công dụng |
|---|---|---|
| **Tab A — ESP** | Bấm **mũi tên `v`** cạnh nút **`+`** ở khung Terminal → chọn **`ESP-IDF 5.5.1`** | Tự nạp môi trường EIM v5.5.1 (`idf.py`, `esptool.py`), tự `cd` vào `R2\access`, đặt sẵn `ESPPORT=COM3` |
| **Tab B — Hãng** | Bấm nút **`+`** (PowerShell thường) | Tạo tài khoản OEM, tạo `factory.bin`, chạy server hãng `127.0.0.1:8787` |
| **Tab C — Điện thoại** | Bấm nút **`+`** thêm lần nữa (PowerShell thường) | Cài APK lên Android, mở cầu `adb reverse tcp:8787 tcp:8787` |

> **4 nút tác vụ nhanh có sẵn:** Nhấn **`Ctrl + Shift + P`** → gõ **`Tasks: Run Task`** → chọn:
> - `Access: Monitor (COM3)` — mở log ESP32-S3 (thoát bằng **`Ctrl + ]`**)
> - `Access: Flash Factory (0x530000) + Monitor` — nạp `factory.bin` và mở log
> - `Access: Build + Flash App (0x130000, giu NVS) + Monitor` — build đầy đủ `engine.js` + C rồi nạp riêng app, giữ nguyên khóa NVS
> - `OEM: Chay Server (127.0.0.1:8787)` — bật OEM Server tại `R2`

*(Nếu Windows gán cổng khác `COM3`, kiểm tra trong Device Manager → Ports (COM & LPT) rồi sửa `COM3` trong `.vscode/settings.json` và `.vscode/tasks.json`.)*

---

## 5. Hướng dẫn chạy trên bàn từng bước

### Bước 1 — Build các bản nhị phân (nếu vừa clone mới)

```powershell
cd C:\Users\ADMIN\Downloads\autokey

# 1. Build Body ECU (STM32F103C8T6) -> R2/body/build/body.bin
powershell -ExecutionPolicy Bypass -File R2/body/build.ps1

# 2. Build Access ECU (ESP32-S3) -> R2/access/build/autokey_r2.bin
powershell -ExecutionPolicy Bypass -File R2/access/build.ps1

# 3. Build Android APK -> R2/android/app/build/outputs/apk/debug/app-debug.apk
npm.cmd --prefix R2 run android
R2\android\gradlew.bat -p R2\android :app:assembleDebug
```

### Bước 2 — Nạp Body ECU (Blue Pill)
1. Đặt jumper `BOOT0 = 0`. Khi chưa cấp nguồn, nối ST-LINK: `SWDIO -> PA13`, `SWCLK -> PA14`, `GND -> GND` *(nếu Blue Pill dùng USB riêng, để hở chân 3.3V của ST-LINK clone)*.
2. Mở **STM32CubeProgrammer** → **ST-LINK / SWD → Connect** → **Erasing & Programming**:
   - File: `R2\body\build\body.bin`
   - Địa chỉ: **`0x08000000`**, bật **Verify** → **Start Programming** *(không chọn Full Chip Erase để giữ trang flash cuối lưu bộ đếm boot)*.
3. Disconnect, bấm **RESET** trên Blue Pill. Sau bước này có thể rút ST-LINK ra.

### Bước 3 — Nạp Access ECU (ESP32-S3) & Lấy `ECU public key`
Tại **Tab A — ESP (`ESP-IDF 5.5.1`)**, cắm cáp USB vào cổng UART (CH343) của ESP32-S3 và chạy **lần đầu** (nạp đủ bootloader + partition table + app):

```powershell
idf.py flash monitor
```

- Chờ ~9 giây cho QuickJS khởi chạy, tìm dòng:
  ```text
  I (....) AKL2: ECU public key <CHUOI_87_KY_TU_BASE64URL>
  I (....) AKL2: PN532 HSU ready   (hoặc absent nếu chưa gắn PN532)
  ```
- **Chép lại chuỗi 87 ký tự sau `ECU public key`.**
- Nhấn **`Ctrl + ]`** để thoát monitor và nhả cổng `COM3`.

### Bước 4 — Gắn chiếc ESP32-S3 này với tài khoản chủ xe (`factory.bin`)
Tại **Tab B — Hãng** (PowerShell thường):

```powershell
cd C:\Users\ADMIN\Downloads\autokey\R2

# Hai lệnh account chỉ chạy ĐÚNG LẦN ĐẦU; lưu 2 token ra chỗ riêng
$ownerToken = node oem/server.mjs account an
$friendToken = node oem/server.mjs account binh
$ownerToken
$friendToken

# Dán đúng chuỗi 87 ký tự từ Bước 3 vào biến $ecu
$ecu = '<DAN_ECU_PUBLIC_KEY_TU_MONITOR>'
powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu
```

- **Dấu hiệu đạt:** In dòng `Factory image for LED01 at 0x530000 -> ...\host\build\oem\factory.bin` (đúng `24576` byte).

Quay lại **Tab A — ESP (`ESP-IDF 5.5.1`)**, nạp `factory.bin` vào đúng phân vùng `akl_oem` (`0x530000`) trên **1 dòng duy nhất** rồi mở lại monitor:

```powershell
esptool.py --chip esp32s3 -p COM3 write_flash 0x530000 ..\host\build\oem\factory.bin
idf.py monitor
```

*(Hoặc chạy Task **`Access: Flash Factory (0x530000) + Monitor`**.)*

Sau đó quay lại **Tab B — Hãng**, bật OEM Server và **giữ tab này mở**:

```powershell
node oem/server.mjs serve
```

- **Dấu hiệu đạt:** Hiện `OEM http://127.0.0.1:8787/v1`. *(Đây là API POST cho app Android gọi; không mở bằng trình duyệt web.)*

### Bước 5 — Cài APK lên điện thoại Android & Mở cầu `adb reverse`
Trên điện thoại Android: đặt khóa màn hình (PIN/vân tay), bật **Bluetooth**, bật **USB debugging**, cắm cáp USB vào PC và bấm **Cho phép**.

Tại **Tab C — Điện thoại** (PowerShell thường):

```powershell
cd C:\Users\ADMIN\Downloads\autokey
$adb = "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
& $adb devices -l
```

Lấy mã serial ở cột đầu (bên trái chữ `device`), rồi chạy tiếp (thay `MA_SERIAL`):

```powershell
$serial = 'MA_SERIAL'
& $adb -s $serial install -r R2/android/app/build/outputs/apk/debug/app-debug.apk
& $adb -s $serial reverse tcp:8787 tcp:8787
& $adb -s $serial reverse --list
```

- **Dấu hiệu đạt:** `install` báo `Success` và `reverse --list` có `tcp:8787 tcp:8787`.

> **Mẹo nếu laptop thiếu cổng USB / chỉ có 1 sợi cáp Type-C (dùng Wi-Fi ADB chung mạng Wi-Fi):**
> Lúc điện thoại vẫn đang cắm USB vào PC, chạy trong Tab C:
> ```powershell
> & $adb -s $serial shell ip -f inet addr show wlan0   # Xem IP điện thoại, VD 192.168.1.4
> & $adb -s $serial tcpip 5555
> & $adb connect 192.168.1.4:5555
> & $adb -s 192.168.1.4:5555 reverse tcp:8787 tcp:8787
> ```
> Sau đó bạn có thể **rút cáp USB khỏi điện thoại** để cắm sang ESP32-S3; điện thoại vẫn gọi được `127.0.0.1:8787` qua Wi-Fi cho tới khi reboot điện thoại.

### Bước 6 — Ghép Owner qua BLE & Kích hoạt Tracking
1. Mở app **AutoKey Lite**, chấp nhận quyền thiết bị ở gần.
2. Kéo xuống mục **Tài khoản hãng trên máy tính**: nhập Tên xe **`LED01`**, dán **`$ownerToken`** của `an` vào **Mã đăng nhập tài khoản thử** *(giữ nguyên token trong ô này, không xóa)* → bấm **Nhận mã Owner**. Cuộn lên mục **Đăng ký Owner** kiểm tra ô 8 số đã có `••••••••`.
3. Nhấn giữ nút **`GPIO4`** trên Access ECU **3 giây** *(8 giây nếu LCD ghi `HOLD 8s`)* cho tới khi LCD hiện **`OWNER: OEM`**.
4. Bấm **Kết nối BLE** → chọn **`AutoKey R2`** → nếu Android hỏi ghép đôi, nhập **6 số ở dòng `BLE:`** trên LCD → chờ hộp trạng thái trên cùng hiện **`Đã kết nối · AutoKey R2`**.
5. Bấm **Đăng ký Owner → Ghép Owner** và xác nhận khóa màn hình. Chờ hộp trạng thái báo **`Đã kích hoạt Owner qua BLE`** và dòng đầu app đổi thành **`Owner`**.

---

## 6. Thao tác những lần mở lại sau này & Khi sửa code

### Mở lại để test sau khi tắt VS Code / rút cắm nguồn
Firmware Access và `factory.bin` đã nằm bền trong Flash/NVS — bạn **không cần build hay nạp lại nữa**, chỉ cần:
1. *(Nếu muốn xem log ESP)* Mở **Tab A (`ESP-IDF 5.5.1`)** → `idf.py monitor` (hoặc Task `Access: Monitor (COM3)`).
2. *(Khi cần nhận mã / mời Friend / thu hồi)* Mở **Tab B** → `cd R2; node oem/server.mjs serve` (hoặc Task `OEM: Chay Server`).
3. *(Nếu rút cắm lại cáp điện thoại)* Mở **Tab C** → `& "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" reverse tcp:8787 tcp:8787`.

### Chỉ khi bạn sửa code trong `R2/access/` hoặc `R2/core/`
1. Thoát `monitor` đang chạy bằng **`Ctrl + ]`** để nhả `COM3`.
2. Chọn Task **`Access: Build + Flash App (0x130000, giu NVS) + Monitor`** — hoặc gõ trong Tab A:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\build.ps1
   idf.py app-flash monitor
   ```
   *(Lưu ý: luôn chạy `build.ps1` trước `app-flash` nếu bạn sửa file `.mjs` để `node build.mjs --ecu` đóng gói lại `engine.js`. Dùng `app-flash` chỉ ghi `0x130000`, **không bao giờ** chạy `erase_flash` để giữ khóa NVS.)*

---

## 7. Kịch bản kiểm thử trên phần cứng thật

| Ca kiểm thử | Thao tác | Kết quả đạt |
|---|---|---|
| **1. BLE Mở & Khóa** | Cấp nguồn cả 2 bo, đợi 2s. Owner kết nối BLE → bấm **Mở khóa**, xác nhận màn hình → bấm **Khóa lại**. | LED `PC13` sáng rồi tắt; app báo `OK` (hoặc `ALREADY` nếu đã đúng trạng thái). Tab A hiện dòng `CAN queued request=...`. |
| **2. Liên động START** | Khi cửa đang khóa, bấm **Thử quyền START**. Sau đó **Mở khóa** rồi bấm **Thử quyền START** lại. | Khi khóa báo `CONDITIONS` (từ chối). Khi mở báo `OK` (chỉ bật cờ phần mềm trên Body, `PC13` vẫn biểu diễn cửa). |
| **3. Friend chỉ được mở** | Owner bấm **Đặt giờ cho Access**. Cài APK + `adb reverse` cho điện thoại thứ 2 (tài khoản `binh`). An nhập `binh` → **Mời Friend** → gửi mã mời cho Bình → Bình bấm **Friend gửi khóa công khai** → An chọn số phút và bấm **Owner ký và gửi quyền mở** → Bình bấm **Friend nhận chìa**. An **Ngắt BLE**, giữ `GPIO4` mở cửa sổ bond → Bình kết nối BLE. | Bình bấm **Mở khóa** thành công (`OK`, `PC13` sáng); bấm **Thử quyền START** bị từ chối **`DENIED`** (không phát khung CAN). |
| **4. Hết hạn & Thu hồi** | Chờ quá thời hạn Grant → Bình thử mở. Cấp Grant mới còn hạn → An bấm **Báo mất chìa Friend** → Bình ngắt BLE, An kết nối bấm **Chuyển lệnh thu hồi sang xe** → RESET Access → Bình kết nối thử lại. | Quá hạn báo **`EXPIRED`**. Sau khi đồng bộ thu hồi (kể cả sau reboot Access), Bình thử mở luôn bị **`REVOKED`** và `PC13` không đổi. |
| **5. NFC không cần BLE** | *(Cần điện thoại Android có chip NFC/HCE báo `HCE sẵn sàng` và ESP báo `PN532 HSU ready`.)* Khóa cửa (`PC13` tắt), **tắt Bluetooth**, bật NFC, mở khóa màn hình, đưa lưng máy vào anten PN532 giữ yên đến khi xong → nhấc ra, bấm **Đọc kết quả trên máy**. | `PC13` sáng; đúng 1 giao dịch CAN cho mỗi lần giữ; app ghi nhận kết quả (nếu nhấc sớm có thể **Tra lần chạm qua BLE** trong 5 phút). |
| **6. Body mất nguồn** | Ngắt nguồn hoàn toàn cụm Body ECU, đợi 2s, Owner bấm **Mở khóa** qua BLE. Sau đó cấp nguồn lại Body và thử lại. | Khi mất Body trả **`CAN_NOT_READY`** (không treo hệ thống); khi Body hồi phục heartbeat thì mở bình thường trở lại. |

---

## 8. Xử lý nhanh các lỗi hay gặp

| Hiện tượng / Lỗi | Nguyên nhân & Cách khắc phục |
|---|---|
| **`Failed to connect to /127.0.0.1:8787`** | OEM Server đang tắt hoặc mất cầu nối `adb reverse`. Kiểm tra Tab B còn chạy `node oem/server.mjs serve`, rồi chạy lại `adb reverse tcp:8787 tcp:8787` ở Tab C. |
| **`LOGIN_REQUIRED`** | Ô *Mã đăng nhập tài khoản thử* bị trống sau khi tắt/mở lại app (app cố ý không lưu token). Dán lại đúng token của `an` (hoặc `binh`), bỏ khoảng trắng thừa. |
| **`BLE_NOT_READY` / `Connection timeout.`** | App chưa ở trạng thái `Đã kết nối · AutoKey R2`. Tắt rồi bật lại Bluetooth trên điện thoại *(**không** bấm Quên/Unpair `AutoKey R2` trong cài đặt Bluetooth vì `radio.c` từ chối repeat pairing)*, chờ khung xanh báo đã kết nối rồi mới bấm lệnh. |
| **Quá 3 lượt ghép thất bại (`REISSUE_VERIFIER`)** | Mỗi `factory.bin` chỉ cho 3 lượt bắt đầu ghép. Chạy lại `prepare.ps1` có thêm cờ **`-Rotate`** rồi nạp lại `factory.bin` vào `0x530000`. |
| **LCD ST7735S trắng tinh không có chữ** | Đèn nền đã sáng nhưng sai/lỏng dây trong 5 dây SPI (`12=SCL, 11=SDA, 10=CS, 9=DC, 8=RES`) hoặc thiếu nguồn `VCC`/`GND` chung. Rút USB trước khi kiểm lại từng chân. |
| **Nhấn nút `GPIO4` không hiện `OWNER: OEM`** | Chờ đủ ~10 giây sau khi cấp nguồn cho QuickJS khởi động xong (`ECU public key ...`); kiểm tra đúng chân `GPIO4` nối xuống `GND` (không phải nút `BOOT`/`GPIO0`), giữ đủ 3 giây (hoặc 8 giây nếu LCD ghi `HOLD 8s`). |
| **`Could not open COM3` / `Access is denied`** | Tab khác đang giữ `COM3` (thường là `idf.py monitor`). Sang tab đó nhấn **`Ctrl + ]`** để thoát rồi chạy lại. |
| **App báo `Máy thiếu HCE` / Log `PN532 HSU absent`** | Điện thoại không có chip NFC phần cứng (vẫn dùng đủ 100% tính năng BLE; cần máy Android có NFC để thử chạm HCE). Với PN532, rút nguồn kiểm công tắc HSU và chéo dây `GPIO15->RX`, `GPIO16<-TX`. |
| **`CAN_NOT_READY`** | Kiểm nguồn Body, `GND` chung giữa 2 bo, chân `TX/RX` ở 2 SN65HVD230, `CANH–CANH`, `CANL–CANL` và điện trở kết thúc (~60 Ω khi tắt nguồn). |

---

## Lưu ý bảo mật Git

Toàn bộ sản phẩm build (`build/`, `node_modules/`, `.gradle/`, `engine.js`), thư mục tài liệu nội bộ (`docs/`) và dữ liệu bí mật OEM cục bộ (`R2/host/build/oem/issuer.sqlite`, `ticket.json`, `factory.bin`) đã được chặn trong [.gitignore](.gitignore) để không bao giờ bị đẩy lên kho Git.
