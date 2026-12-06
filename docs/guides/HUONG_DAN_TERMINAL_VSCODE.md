# Hướng dẫn thao tác Terminal trong VS Code — AutoKey Lite R2

Tài liệu này tóm gọn cách dùng Terminal trong VS Code **sau khi đã cấu hình sẵn** profile `ESP-IDF 5.5.1` (trong `.vscode/settings.json`) và 4 nút tác vụ nhanh (trong `.vscode/tasks.json`). Bạn **không cần** dán lại các đoạn lệnh `$py = ...` dài dòng mỗi lần tắt/mở terminal nữa.

---

## 0. Trạng thái hiện tại (đã làm xong — không cần làm lại)

- ESP32-S3 (`COM3`) **đã được nạp bản firmware Access R2 đã sửa lỗi** tại phân vùng ứng dụng `0x130000`.
- Khóa định danh của chính bo ESP này đã được sinh và lưu bền trong NVS (`akl_r2`), giữ nguyên qua mọi lần rút/cắm nguồn:
  ```text
  BEwGaqL9yIKuo-clw9bkp41zON2jB3o5Un4MEU0IMgU5y3ECp0O_h99Np5f4s12By57A70aD3opTVA6tif8gt8Q
  ```
- **Lưu ý quan trọng:**
  - Không bấm lệnh `ESP-IDF: Open ESP-IDF Terminal` của extension VS Code (bị lỗi `command not found`). Thay vào đó dùng profile **`ESP-IDF 5.5.1`** đã tạo sẵn ở mục 1 bên dưới.
  - **Không chạy** `erase_flash` nếu bạn muốn giữ nguyên khóa ECU, Owner và dữ liệu thu hồi trong NVS.

---

## 1. Cách mở đúng 3 tab Terminal trong VS Code

Mở khung Terminal bên dưới VS Code (`Ctrl + `` ` hoặc menu `Terminal -> New Terminal`), sau đó tạo 3 tab:

| Tab | Cách mở trong VS Code | Mục đích |
|---|---|---|
| **A — ESP** | Ở góc trên phải khung Terminal, bấm **mũi tên `v`** ngay cạnh dấu **`+`** → chọn **`ESP-IDF 5.5.1`** | Nạp ESP32-S3 và xem log (`idf.py`, `esptool.py`, tự vào `R2\access`, đặt sẵn `ESPPORT=COM3`) |
| **B — Hãng** | Bấm dấu **`+`** (PowerShell thường) | Tạo tài khoản OEM, tạo `factory.bin`, chạy server hãng `127.0.0.1:8787` |
| **C — Điện thoại** | Bấm dấu **`+`** thêm lần nữa (PowerShell thường) | Cài APK lên Android và mở cầu `adb reverse` |

> Mẹo: Chuột phải vào tên từng tab bên phải khung Terminal → chọn **Rename** để đặt tên là `A-ESP`, `B-OEM`, `C-ADB` cho đỡ nhầm.

---

## 2. Thao tác LẦN ĐẦU (làm từ bước hiện tại để chạy được trên bàn)

### Bước 1 — Tạo tài khoản và ảnh `factory.bin` (tại Tab B — Hãng)

```powershell
cd C:\Users\ADMIN\Downloads\autokey\R2
$ownerToken = node oem/server.mjs account an
$friendToken = node oem/server.mjs account binh
$ownerToken
$friendToken
$ecu = 'BEwGaqL9yIKuo-clw9bkp41zON2jB3o5Un4MEU0IMgU5y3ECp0O_h99Np5f4s12By57A70aD3opTVA6tif8gt8Q'
powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu
```

- **Lưu lại 2 chuỗi `$ownerToken` (của An) và `$friendToken` (của Bình)** ra Notepad để nhập trên app Android. Hai lệnh `account` chỉ chạy **đúng 1 lần đầu**.
- **Dấu hiệu đạt:** In dòng `Factory image for LED01 at 0x530000 -> ...\host\build\oem\factory.bin` (file đúng `24576` byte).

### Bước 2 — Nạp `factory.bin` vào ESP32-S3 và mở log (tại Tab A — ESP)

> Trước khi nạp, nếu Tab A đang mở `monitor` thì nhấn **`Ctrl + ]`** để thoát và nhả `COM3`.

Chọn **1 trong 2 cách**:

- **Cách A (nhanh nhất — bấm menu, không cần gõ):**
  Nhấn `Ctrl + Shift + P` → gõ `Tasks: Run Task` → chọn **`Access: Flash Factory (0x530000) + Monitor`**.
- **Cách B (gõ trong Tab A — `ESP-IDF 5.5.1`):**
  ```powershell
  esptool.py --chip esp32s3 -p COM3 write_flash 0x530000 ..\host\build\oem\factory.bin
  idf.py monitor
  ```

- **Dấu hiệu đạt:** Log hiện `ECU public key BEwGaqL9yIKuo-...` và không có dòng lỗi đỏ `Engine init:`. Giữ Tab A mở để theo dõi giao dịch. (Muốn thoát log nhấn **`Ctrl + ]`**.)

### Bước 3 — Bật OEM Server (tại Tab B — Hãng)

Chọn **1 trong 2 cách**:
- **Cách A (Task):** `Ctrl + Shift + P` → `Tasks: Run Task` → **`OEM: Chay Server (127.0.0.1:8787)`**.
- **Cách B (gõ trong Tab B, đang ở `R2`):**
  ```powershell
  node oem/server.mjs serve
  ```

- **Dấu hiệu đạt:** Hiện `OEM http://127.0.0.1:8787/v1`. **Giữ tab này mở.**

### Bước 4 — Cài APK và nối cầu mạng cho điện thoại (tại Tab C — Điện thoại)

Cắm cáp dữ liệu Redmi vào PC (đã bật **USB debugging** và đã đặt khóa màn hình trên máy):

```powershell
cd C:\Users\ADMIN\Downloads\autokey
$adb = "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
& $adb devices -l
$serial = Read-Host 'Nhap serial cua dien thoai hien o tren'
& $adb -s $serial install -r R2/android/app/build/outputs/apk/debug/app-debug.apk
& $adb -s $serial reverse tcp:8787 tcp:8787
& $adb -s $serial reverse --list
```

- **Dấu hiệu đạt:** `install` báo `Success` và `reverse --list` có dòng `tcp:8787 tcp:8787`.

### Bước 5 — Ghép Owner & thử mở/khóa đèn PC13

1. Mở app **AutoKey Lite** trên Redmi → mục **Tài khoản hãng trên máy tính**: nhập xe `LED01` và token của **An** → bấm **Nhận mã Owner**.
2. Nhấn giữ nút nối **GPIO4** trên Access khoảng **3 giây** cho tới khi LCD hiện `OWNER: OEM`.
3. Trên Redmi bấm **Kết nối BLE** → chọn **AutoKey R2** (nếu Android hỏi ghép đôi, nhập 6 số `BLE:` trên LCD) → vào **Đăng ký Owner → Ghép Owner** và xác nhận khóa màn hình.
4. Sau khi app báo **Owner**, bấm **Mở khóa** (đèn `PC13` trên Blue Pill sáng, app báo `OK`) rồi bấm **Khóa lại** (đèn `PC13` tắt).

---

## 3. Thao tác cho NHỮNG LẦN MỞ LẠI SAU NÀY (tắt VS Code / rút USB cắm lại)

Từ sau lần đầu, **firmware Access và `factory.bin` đã nằm bền trong Flash/NVS**, bạn **KHÔNG cần build hay nạp lại nữa**. Mỗi lần mở máy test lại chỉ cần:

1. **Xem log ESP (nếu cần theo dõi):**
   - Bấm `Ctrl + Shift + P` → `Tasks: Run Task` → **`Access: Monitor (COM3)`**
   - *(Hoặc mở Tab A `ESP-IDF 5.5.1` rồi gõ `idf.py monitor`.)*
2. **Bật lại OEM Server (khi cần nhận mã Owner / mời Friend / thu hồi):**
   - Bấm `Ctrl + Shift + P` → `Tasks: Run Task` → **`OEM: Chay Server (127.0.0.1:8787)`**
   - *(Hoặc mở PowerShell thường: `cd C:\Users\ADMIN\Downloads\autokey\R2; node oem/server.mjs serve`.)*
3. **Nếu vừa rút/cắm lại dây USB điện thoại:** chạy lại lệnh nối cầu ở Tab C:
   ```powershell
   & "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" reverse tcp:8787 tcp:8787
   ```
   *(Nếu cắm 2 điện thoại cùng lúc thì thêm `-s <serial>` trước chữ `reverse`.)*

---

## 4. Chỉ dùng khi bạn SỬA CODE firmware Access

Nếu bạn sửa code trong `R2/access/` hoặc `R2/core/`, cần build lại cả bundle JS (`engine.js`) và firmware C rồi nạp riêng phân vùng ứng dụng `0x130000` (giữ nguyên khóa NVS):

1. Nếu đang mở `monitor` ở Tab A, nhấn **`Ctrl + ]`** để nhả `COM3`.
2. Chọn **1 trong 2 cách**:
   - **Cách A (khuyên dùng — 1 nút bấm):**
     `Ctrl + Shift + P` → `Tasks: Run Task` → **`Access: Build + Flash App (0x130000, giu NVS) + Monitor`**.
   - **Cách B (gõ trong Tab A — `ESP-IDF 5.5.1`):**
     ```powershell
     powershell -ExecutionPolicy Bypass -File .\build.ps1
     idf.py app-flash monitor
     ```
     *(Quan trọng: luôn chạy `build.ps1` trước khi `app-flash` nếu bạn có sửa file `.mjs`, vì chỉ mình `idf.py` sẽ không chạy `node build.mjs --ecu`.)*

---

## 5. Bảng tra cứu nhanh các thao tác phụ & lỗi hay gặp

| Tình huống | Cách xử lý |
|---|---|
| **Thoát khỏi màn hình log ESP (`monitor`)** | Nhấn **`Ctrl + ]`** |
| **Chạy toàn bộ kiểm thử tự động trên PC** (không cần cắm phần cứng) | PowerShell thường tại thư mục gốc `autokey`:<br>`powershell -ExecutionPolicy Bypass -File R2/host/check.ps1` |
| **Cấp lại verifier mới** (khi nhập sai mã Owner quá 3 lần hoặc sau khi báo mất Owner) | Trong `R2` chạy lại `prepare.ps1` có thêm `-Rotate`:<br>`powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu -Rotate`<br>rồi chạy lại Task **`Access: Flash Factory (0x530000) + Monitor`**. |
| **Nạp lại toàn bộ từ đầu** (bootloader + partition + app, vẫn giữ NVS) | Thoát `monitor`, trong Tab A (`ESP-IDF 5.5.1`) gõ: `idf.py flash monitor` |
| **Lỗi `Could not open COM3` / `Access is denied`** | Có tab khác đang giữ `COM3` (thường là `idf.py monitor` hoặc `miniterm`). Chuyển sang tab đó nhấn **`Ctrl + ]`** (hoặc bấm biểu tượng thùng rác đóng tab đó) rồi chạy lại. |
| **Windows đổi cổng từ `COM3` sang cổng khác (VD: `COM4`)** | Kiểm tra số cổng mới trong Device Manager → Ports (COM & LPT), rồi đổi chữ `COM3` thành số mới trong `.vscode/settings.json` và `.vscode/tasks.json` (và chạy `setx ESPPORT COM4`). |
| **`adb devices` báo `unauthorized`** | Mở khóa màn hình điện thoại và bấm **Allow / Cho phép** trên hộp thoại USB debugging. |
| **Log báo `PN532 HSU absent`** | Bình thường nếu chưa cắm PN532 hoặc chưa gạt sang chế độ HSU; vẫn test toàn bộ chức năng BLE bình thường. Khi thử NFC, rút nguồn rồi kiểm tra jumper HSU và dây `GPIO15 -> RX`, `GPIO16 <- TX`, chung `GND`. |
