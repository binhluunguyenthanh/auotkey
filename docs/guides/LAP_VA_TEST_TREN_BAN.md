# Lắp và chạy AutoKey Lite R2 trên bàn

Bài đầu tiên chỉ cần đạt một kết quả: trên Redmi bấm **Mở khóa**, đèn nhỏ PC13 trên Blue Pill sáng, app báo **OK**. Bấm **Khóa lại**, đèn tắt. Để thử NFC, bắt đầu từ chính trạng thái đèn đang tắt này.

## 1. Đặt các món lên bàn

Đặt **ESP32-S3 (Access)** bên trái và **STM32F103C8T6 Blue Pill (Body)** bên phải. Access kiểm chìa và ra lệnh; Body điều khiển đèn. Đặt một module **SN65HVD230** cạnh mỗi bo, tổng cộng hai module. Để LCD SPI ST7735, nút nhấn và PN532 cạnh ESP. Chuẩn bị dây USB truyền dữ liệu, ST-LINK để nạp Blue Pill, điện thoại có khóa màn hình. Muốn thử Friend độc lập, dùng thêm điện thoại Android thứ hai. Có thể hoàn thành bài Owner trước.

Dùng mô hình LED độc lập chạy từ USB. Rút USB của cả hai bo, ST-LINK và USB–UART trước khi thay dây. Đọc tên **in trên bo**, vì hai bo nhìn giống nhau có thể đảo vị trí chân. 3V3 là nguồn 3,3 volt, GND là điểm chung, TX là gửi, RX là nhận. Cấp từng bo từ một nguồn duy nhất. Khi mỗi bo có USB riêng, chỉ nối GND giữa hai bo; giữ hai đường nguồn 3V3 riêng nhau. Nếu module của bạn khác tên hoặc chưa xác định được chân nguồn, để riêng module đó cho đến khi đối chiếu được nhãn/sơ đồ của đúng phiên bản.

## 2. Đi dây khi chưa cấp nguồn

### Bên trái · Access và các module

| Từ ESP32-S3 | Đến đâu |
|---|---|
| 3V3, GND | VCC 3,3 V và GND của SN65HVD230 bên trái |
| GPIO17 | D/TXD/CTX (đầu vào phát) của SN65 bên trái |
| GPIO18 | R/RXD/CRX (đầu ra thu) của SN65 bên trái |
| GPIO12, GPIO11 | SCK/SCL và MOSI/SDA của **LCD SPI**, theo đúng thứ tự |
| GPIO10, GPIO9, GPIO8 | CS, DC/A0, RESET/RES của LCD, theo đúng thứ tự |
| GND, nguồn LCD | GND chung; VCC và BL/LED theo tài liệu module LCD cụ thể. Firmware không điều khiển chân đèn nền. |
| GPIO4 | Một tiếp điểm của nút nhấn thường hở; tiếp điểm còn lại xuống GND. Với nút bốn chân hãy chọn hai chân chỉ thông nhau lúc nhấn. Nút BOOT có sẵn trên nhiều ESP dùng GPIO0. |
| GPIO15 | **RX** của PN532 |
| GPIO16 | **TX** của PN532 |
| GND, nguồn PN532 | GND chung; chọn nguồn theo nhãn module, giao tiếp UART phải ở mức logic 3,3 V. Khi tắt nguồn, đặt công tắc/gạt jumper theo bảng **HSU/UART** trên đúng phiên bản PN532. |

### Bên phải · Body và dây giữa hai bo

| Từ đâu | Đến đâu |
|---|---|
| Blue Pill 3V3, GND | VCC 3,3 V và GND của SN65 bên phải |
| Blue Pill **PB9**, **PB8** | PB9 → D/TXD/CTX; PB8 ← R/RXD/CRX của SN65 bên phải |
| SN65 trái **CANH**, **CANL** | CANH → CANH phải; CANL → CANL phải |
| ESP GND | Blue Pill GND |
| LED cửa | Dùng LED có sẵn ở **PC13**. Đèn nguồn có thể sáng liên tục. Chỉ theo dõi LED đổi khi bấm lệnh. |

Mỗi đầu CAN cần một điện trở kết thúc 120 Ω giữa H và L. Kiểm tra jumper/điện trở có sẵn trên hai module trước khi thêm. Khi toàn bộ bàn đã ngắt nguồn, đo giữa H và L thường được khoảng **60 Ω** nếu có đủ hai điện trở 120 Ω song song. Nếu module đưa chân RS ra ngoài, kiểm sơ đồ module để chọn chế độ truyền hoạt động; SN65HVD230 dùng RS nối GND cho chế độ tốc độ cao. [Thông số TI](https://www.ti.com/product/SN65HVD230) · [Tài liệu PN532](https://www.nxp.com/docs/en/user-guide/141520.pdf)

## 3. Nạp Body, rồi nạp Access

**Body.** Kiểm BOOT0 ở vị trí 0. Khi chưa cấp nguồn, nối ST-LINK **SWDIO → PA13/SWDIO**, **SWCLK → PA14/SWCLK**, **GND → GND**. Nếu probe có VTref đầu vào, nối với 3V3 đích theo tài liệu probe. Với ST-LINK clone, chân ghi 3.3V có thể là **đầu ra**; khi Blue Pill đã dùng USB riêng, để đầu ra đó hở. Sau đó cấp nguồn và cắm ST-LINK vào PC.

Mở **STM32CubeProgrammer**, chọn **ST-LINK**, giao diện **SWD**, bấm **Connect**. Trong **Erasing & Programming**, chọn `C:\Users\ADMIN\Downloads\autokey\R2\body\build\body.bin`, địa chỉ **0x08000000**, bật Verify, bấm **Start Programming**. Khi Verify thành công, Disconnect và nhấn RESET trên Blue Pill. Giữ trang flash cuối của Body vì firmware dùng trang đó làm bộ đếm boot; tránh chọn xóa toàn chip.

**Access.** Cắm cáp dữ liệu ESP vào PC. Mở Device Manager → Ports (COM & LPT). Rút/cắm riêng cáp ESP để biết chính xác COM nào biến mất và xuất hiện lại. Đặt tên cửa sổ này là **A — ESP**: mở **ESP-IDF 5.5.1 PowerShell**, chạy từng dòng:

```powershell
cd C:\Users\ADMIN\Downloads\autokey\R2\access
$port = Read-Host 'Nhap COM cua ESP, vi du COM7'
idf.py -p $port flash monitor
```

Lệnh flash ghi firmware trên ESP đã chọn. Bản build này dành cho ESP32-S3 N16R8, flash 16 MB. Dùng đầy đủ lệnh trên vì firmware ứng dụng, bootloader và bảng phân vùng có địa chỉ khác nhau. Khi monitor chạy, nhấn RESET trên ESP nếu cần xem lại dòng đầu. **Chép riêng chuỗi sau** `ECU public key`. Tìm `PN532 HSU ready`; nếu thấy `absent`, có thể thử BLE trước rồi kiểm lại reader khi tắt nguồn. Nhấn **Ctrl+]** để nhả cổng COM, giữ cửa sổ A mở.

**Nếu PowerShell báo `idf.py is not recognized`**, máy này đã có Python của Espressif và bộ firmware build sẵn. Chọn cách dưới đây ngay trong PowerShell thường. Ngày 05/12, COM3 đã trả đúng chip ESP32-S3 và flash 16 MB. Nếu lần sau Windows đổi cổng, thay COM3 bằng số mới. `Read-Host COM3` chỉ hiện lời nhắc; gán trực tiếp như dưới đây để lấy đúng giá trị.

```powershell
cd C:\Users\ADMIN\Downloads\autokey\R2\access\build
$py = 'C:\Espressif\tools\python\v5.5.1\venv\Scripts\python.exe'
$port = 'COM3'
& $py -m esptool --chip esp32s3 -p $port write_flash '@flash_args'
```

Sau khi ghi thành công, chạy `& $py -m serial.tools.miniterm $port 115200`, nhấn RESET/EN trên ESP, rồi chép chuỗi sau `ECU public key`. Thoát miniterm bằng **Ctrl+]**. Trở về thư mục access bằng `cd ..`. Khi tới bước ghi factory.bin bên dưới, trong PowerShell thường dùng `& $py -m esptool --chip esp32s3 -p $port write_flash 0x530000 ../host/build/oem/factory.bin` rồi mở lại miniterm như trên.

## 4. Gắn chính chiếc ESP này với tài khoản chủ xe

Mở cửa sổ **B — Hãng**, PowerShell thông thường. Chạy:

```powershell
cd C:\Users\ADMIN\Downloads\autokey\R2
$ownerToken = node oem/server.mjs account an
$friendToken = node oem/server.mjs account binh
$ownerToken
$friendToken
$ecu = Read-Host 'Dan chuoi ECU public key'
powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu
```

Hai lệnh `account` chỉ chạy **lần đầu**. Lưu riêng token của An và Bình, mỗi máy nhập token của chính mình. Nếu đã tạo tài khoản thì dùng token đã lưu. Phải thấy file `host/build/oem/factory.bin` dài **24576 byte** và tên xe LED01. Quay lại **A — ESP** (đang ở R2/access), chạy:

```powershell
python -m esptool --chip esp32s3 -p $port write_flash 0x530000 ../host/build/oem/factory.bin
idf.py -p $port monitor
```

Nếu bo chưa tự chạy lại, nhấn RESET. Giữ monitor để xem giao dịch. Tại **B — Hãng**, chạy `node oem/server.mjs serve` và giữ cửa sổ này mở. Dấu đạt là dịch vụ báo địa chỉ 127.0.0.1:8787. Từ đây những lần bật lại mô hình thường chỉ cần chạy lại server khi dùng nghiệp vụ hãng; dữ liệu tài khoản, Owner và thu hồi tồn tại qua reboot.

## 5. Cài điện thoại và ghép Owner qua BLE

1. Trên Redmi, đặt PIN/khóa màn hình. Bật Bluetooth. Trong Tùy chọn nhà phát triển bật **USB debugging**. Cắm cáp dữ liệu và đồng ý hộp thoại cho phép máy tính gỡ lỗi.
2. Mở cửa sổ **C — Điện thoại**, chạy từ thư mục gốc:

```powershell
cd C:\Users\ADMIN\Downloads\autokey
$adb = "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
& $adb devices -l
$serial = Read-Host 'Nhap serial cua Redmi hien trong danh sach'
& $adb -s $serial install -r R2/android/app/build/outputs/apk/debug/app-debug.apk
& $adb -s $serial reverse tcp:8787 tcp:8787
& $adb -s $serial reverse --list
```

3. Phải thấy trạng thái **device**, cài APK báo **Success** và có ánh xạ tcp:8787. Nếu thấy **unauthorized**, mở khóa màn hình và chấp nhận trên điện thoại. Dây USB lúc này giúp app tới dịch vụ hãng trên PC; lệnh mở qua BLE vẫn đi bằng radio.
4. Mở app **AutoKey Lite**, chấp nhận quyền thiết bị ở gần khi được hỏi. Mục **Tài khoản hãng trên máy tính**: tên xe **LED01**, nhập token An vào **Mã đăng nhập tài khoản thử**, bấm **Nhận mã Owner**. App tự điền mã tám số vào mục **Đăng ký Owner**.
5. Giữ nút nối **GPIO4** trên Access khoảng **3 giây** (8 giây nếu LCD ghi HOLD 8s). Khi thấy **OWNER: OEM**, trên Redmi bấm **Kết nối BLE** → chọn **AutoKey R2**. Nếu Android hỏi ghép đôi, nhập **sáu số** ở dòng BLE trên LCD. Sau khi app báo kết nối, chọn **Đăng ký Owner → Ghép Owner**, xác nhận khóa màn hình. Giữ server và USB trong lúc app đồng bộ biên nhận. Nếu cửa sổ 60 giây hết trước khi bắt đầu, mở lại cửa sổ.
6. Kiểm app hiện **Owner**. Nếu rớt kết nối sau khi ECU ghi, kết nối lại rồi bấm **Kiểm tra đăng ký sau mất kết nối** nếu app còn khóa chờ. Nếu đã hiện Owner nhưng chưa hoàn tất tracking, chọn **Báo khóa Owner đã kích hoạt** khi BLE và dịch vụ hãng đều có mặt. Tránh đoán mã: sau ba lượt bắt đầu không hoàn tất trên ticket, có thể phải cấp lại bằng `prepare.ps1 -Rotate` cùng các tham số cũ và ghi ảnh ticket mới.

## 6. Thử chức năng theo thứ tự

| Ca | Thao tác | Dấu đạt |
|---|---|---|
| **BLE mở và khóa** | Cấp nguồn hai bo, đợi khoảng 2 giây. Owner bấm **Mở khóa**, xác nhận trên Android. Sau đó **Khóa lại** và xác nhận. | PC13 sáng rồi tắt; app báo OK, hoặc ALREADY nếu cửa đã ở trạng thái yêu cầu. Cửa sổ A có dòng CAN queued kèm số giao dịch. |
| **START mô phỏng** | Khi đang khóa, Owner bấm **Thử quyền START**. Mở cửa rồi thử START lại. | Khi khóa, Body từ chối vì điều kiện cửa. Khi mở, Body cho phép START tạm thời. Mô hình chỉ thay cờ phần mềm, PC13 vẫn biểu diễn cửa. |
| **NFC khi Bluetooth tắt** | Dùng BLE khóa lại và nhìn PC13 tắt. **Tắt Bluetooth trong cài đặt Redmi**, bật NFC, mở khóa màn hình. Đưa lưng điện thoại sát anten PN532, dịch chậm tìm vị trí rồi giữ yên tới khi có kết quả. Nhấc ra, trở lại app, bấm **Đọc kết quả trên máy**. | PC13 sáng, có một giao dịch cho lần giữ máy và app ghi kết quả lần chạm. Nếu nhấc quá sớm và kết quả chưa rõ, bật BLE, kết nối và chọn **Tra lần chạm qua BLE** trong 5 phút, trước khi Access reboot. |
| **Friend chỉ được mở** | Bật lại BLE. Owner kết nối và bấm **Đặt giờ cho Access**. Cài APK và adb reverse cho điện thoại Bình dùng serial thứ hai. Cả hai nhập LED01 và token riêng. An nhập tên Friend **binh** → **Mời Friend** → gửi mã lời mời cho Bình. Bình dán mã → **Friend gửi khóa công khai**. An giữ mã mời, chọn thời hạn (ví dụ 5 phút) → **Owner ký và gửi quyền mở**. Bình → **Friend nhận chìa**. | App Bình hiện Friend. An khóa lại rồi **Ngắt BLE** để nhường kết nối. Giữ GPIO4 trên Access để cho phép bond mới; Bình **Kết nối BLE**, nhập passkey khi được hỏi. Bình mở được cửa; bấm START bị DENIED. |
| **Hết hạn** | Giữ xe chạy và giờ đã đặt. Thử UNLOCK sau thời hạn ghi trên grant. | EXPIRED. Để test thu hồi, cấp một grant mới còn hạn. |
| **Thu hồi và reboot** | An giữ đúng mã mời của grant còn hạn, bấm **Báo mất chìa Friend**. Trước khi đồng bộ, Bình thử lại trong hạn. Bình ngắt BLE; An kết nối → **Chuyển lệnh thu hồi sang xe**. An ngắt, Bình kết nối thử lại. RESET Access, kết nối lại rồi thử thêm lần nữa. | Trước khi xe nhận lệnh, grant còn có thể dùng. Sau khi xe xác nhận đồng bộ, cả hai lần thử đều REVOKED và PC13 không đổi. Grant khác còn hạn có thể báo CLOCK sau reboot cho đến khi Owner đặt giờ lại. |
| **Body mất nguồn** | Ngắt nguồn **toàn bộ cụm Body** kể cả nguồn từ probe nếu có, giữ Access chạy; đợi 2 giây, Owner ra lệnh qua BLE. Khôi phục nguồn Body, đợi heartbeat rồi thử lại. | CAN_NOT_READY cho ca chưa gửi; khi bus phục hồi thì có kết quả Body. UNKNOWN nghĩa là có khả năng lệnh đã gửi nhưng chưa xác minh được kết quả. Hai ca được tái hiện riêng bằng lệnh test bên dưới. |

**Ghép Owner qua NFC là bài riêng.** Dùng ECU chưa có Owner và đã provision, app mới với danh tính chưa ghép, PIN Owner hợp lệ, NFC bật và dịch vụ hãng sẵn sàng. Mở cửa sổ GPIO4. Chọn **Ghép NFC · chạm lần một**, xác nhận trên điện thoại rồi giữ đến khi app yêu cầu nhấc. **Nhấc máy ra hẳn**. Bấm **Xác nhận NFC · chạm lần hai**, xác nhận rồi chạm lại đến khi báo kích hoạt. Sau đó thử chạm mở như bảng. Với chiếc xe đang dùng cho bài BLE, hãy làm các bài khác trước; chức năng **Báo mất điện thoại Owner** rồi đồng bộ sẽ chấm dứt cả Owner lẫn quyền đã cấp. Để ghép lại sau đó cần ticket đời mới và danh tính điện thoại mới.

## 7. Nếu bị kẹt, tìm đúng tầng

| Hiện tượng | Kiểm trước |
|---|---|
| Không thấy AutoKey R2 hoặc không nhập được passkey | LCD có chạy? Có nhấn đúng nút GPIO4? Android đã cho quyền Bluetooth? Máy khác còn giữ kết nối? Mở lại cửa sổ bond trước khi thử. |
| PN532 HSU absent | Rút nguồn, kiểm HSU theo nhãn, GPIO15→RX, GPIO16←TX, GND chung, rồi bật reader cùng ESP. Kiểm app báo **Có HCE** và NFC đang bật trên chính điện thoại dùng thử. |
| App không lấy được mã / không tracking | Server ở B còn mở? Đúng token và LED01? Sau khi rút cáp, chạy lại adb reverse đúng serial. |
| CAN_NOT_READY | Kiểm nguồn Body, GND chung, TX/RX từng module, H/H và L/L, điện trở cuối bus, hai đầu 500 kbit/s. Nếu bus đã vào bus-off, sửa dây khi ngắt nguồn rồi khởi động lại hai bo. |
| Không rõ Body thực sự đã làm gì | Có thể nối USB–UART mức 3,3 V: PA9 Blue Pill → RX adapter, GND → GND; bỏ trống VCC và TX adapter. Mở terminal cổng riêng 115200 8N1. Body in dòng B kèm boot ID, số giao dịch và trạng thái dạng hex. Đối chiếu với Access và PC13. |

Để kiểm phần mềm trên PC độc lập với dây, từ thư mục gốc chạy `powershell -ExecutionPolicy Bypass -File R2/host/check.ps1`. Khi ghi kết quả bàn thật, ghi bốn thứ cho mỗi ca: thao tác, kết quả app, LED trước/sau và số giao dịch trong log nếu có. Với lệnh bị từ chối tại Access, kết quả đúng là **không phát sinh** giao dịch Body.

