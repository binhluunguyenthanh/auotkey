# AutoKey Lite R2

Mô hình khóa xe số (Digital Key) lấy cảm hứng từ **CCC Digital Key** và tài liệu workshop **FORVIA HELLA Smart Car Access**, minh họa thực tế bằng hai ECU kết nối qua CAN Bus và đèn LED cửa (`PC13`).

```text
Điện thoại Owner / Friend (Android · Keystore + BLE L2CAP CoC / NFC HCE)
        │  BLE (RKE / Pair / Share / Retire) · NFC HCE (Tap)
        ▼
Access ECU (ESP32-S3 · QuickJS + mbedTLS P-256 + NimBLE + PN532 + ST7735)
        │  CAN 500 kbit/s (0x100 lệnh · 0x101 phản hồi · 0x180/0x181 heartbeat)
        ▼
Body ECU (STM32F103C8T6 Blue Pill) ───► LED cửa (PC13)
```

Dịch vụ hãng cục bộ (`R2/oem/server.mjs`) quản lý tài khoản, phiếu SPAKE2+ (`factory.bin`), lời mời Friend, tracking kích hoạt và hàng đợi thu hồi có chữ ký.

---

## Cấu trúc thư mục

```text
autokey/
├── README.md
├── .gitignore
├── .vscode/                     # Profile Terminal ESP-IDF 5.5.1 và 4 nút Task nhanh
├── docs/
│   ├── guides/                  # Hướng dẫn lắp mạch, terminal VS Code và kiểm chứng R2
│   │   ├── LAP_VA_TEST_TREN_BAN.md
│   │   ├── HUONG_DAN_TERMINAL_VSCODE.md
│   │   └── KIEM_CHUNG_R2.md
│   ├── learning/                # Bộ giáo trình tiếng Việt 3 tập + Tổng ôn bảo vệ (PDF + nguồn)
│   │   ├── Tap_1_Kien_thuc_nen_tang.pdf
│   │   ├── Tap_2_Nguyen_ly_Digital_Key.pdf
│   │   ├── Tap_3_Phan_tich_du_an.pdf
│   │   ├── AutoKey_Lite_Tong_on_nhanh.pdf
│   │   └── src/
│   └── references/              # Sổ tay R2 & tài liệu gốc FORVIA HELLA
│       ├── AutoKey_Lite_Tu_BLE_den_chia_khoa_so.pdf
│       ├── Smart_Car_Access_Tai_lieu_day_du.pdf
│       └── SCA_Lecture_University_Session2_vi.html
└── R2/
    ├── core/                    # Giao thức chung: Access, Phone, SPAKE2+ Workshop, NFC, mật mã
    ├── shared/                  # Driver dùng chung C (CAN codec, LCD ST7735, pin map)
    ├── access/                  # Firmware ESP32-S3 (ESP-IDF 5.5.1 · NimBLE CoC · mbedTLS · PN532)
    ├── body/                    # Firmware STM32F103C8T6 Blue Pill (CAN + logic khóa/mở LED PC13)
    ├── mobile/                  # Giao diện web + tầng BLE L2CAP CoC + bộ tạo QR cục bộ
    ├── android/                 # Ứng dụng Android (Capacitor · Keystore P-256 · HCE · L2CAP CoC)
    ├── oem/                     # Dịch vụ hãng cục bộ (Node SQLite) & script tạo ảnh NVS factory.bin
    ├── host/                    # Bộ kiểm thử tự động (Node + C Body + C Reader + Java HCE)
    ├── build.mjs                # Đóng gói esbuild cho ECU (engine.js) và app mobile
    └── package.json
```

---

## Bắt đầu nhanh

### 1. Tài liệu nên mở đầu tiên
- **Lắp dây và chạy trên phần cứng thật:** [docs/guides/LAP_VA_TEST_TREN_BAN.md](docs/guides/LAP_VA_TEST_TREN_BAN.md)
- **Thao tác terminal ngắn gọn trong VS Code:** [docs/guides/HUONG_DAN_TERMINAL_VSCODE.md](docs/guides/HUONG_DAN_TERMINAL_VSCODE.md)
- **Học lý thuyết & ôn bảo vệ đồ án:** [docs/learning/README.md](docs/learning/README.md) · [Tổng ôn nhanh (PDF)](docs/learning/AutoKey_Lite_Tong_on_nhanh.pdf)
- **Đối chiếu kỹ thuật & kiểm chứng R2:** [docs/guides/KIEM_CHUNG_R2.md](docs/guides/KIEM_CHUNG_R2.md)

### 2. Cài đặt và chạy kiểm thử trên máy tính (Windows PowerShell)

```powershell
# Cài phụ thuộc Node (chỉ cần chạy lần đầu khi clone repo mới)
npm.cmd --prefix R2 ci

# Chạy toàn bộ bộ kiểm thử tự động (Node + Body C + Reader C + Java HCE + interop)
powershell -ExecutionPolicy Bypass -File R2/host/check.ps1
```

### 3. Build từng thành phần

```powershell
# Firmware Body ECU (STM32F103C8T6) -> R2/body/build/body.bin
powershell -ExecutionPolicy Bypass -File R2/body/build.ps1

# Firmware Access ECU (ESP32-S3 N16R8) -> R2/access/build/autokey_r2.bin
powershell -ExecutionPolicy Bypass -File R2/access/build.ps1

# Ứng dụng Android -> R2/android/app/build/outputs/apk/debug/app-debug.apk
npm.cmd --prefix R2 run android
R2\android\gradlew.bat -p R2\android :app:assembleDebug
```

*(Hoặc chạy toàn bộ test + 3 build một lượt bằng `powershell -ExecutionPolicy Bypass -File R2/host/verify.ps1`.)*

---

## Lưu ý bảo mật khi dùng Git

Các tệp sinh ra khi build và toàn bộ dữ liệu bí mật cục bộ của OEM (`R2/host/build/oem/issuer.sqlite`, `ticket.json`, `factory.bin`) đã được chặn trong [.gitignore](.gitignore) để không bị đẩy lên kho Git công khai.
