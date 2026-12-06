# AutoKey Lite R2 · Từ BLE đến chìa khóa số
Sổ tay thực hành theo workshop FORVIA HELLA · Bản đối chiếu 04.12.2026.

## Bắt đầu từ một lần mở đèn
<!-- hella 49 59 -->
Bạn đứng cạnh mô hình có một đèn LED đang tắt. Bấm Mở khóa trên điện thoại. Nếu đèn sáng, ai đã làm gì? Đó là câu hỏi dẫn đường cho toàn bộ dự án.

| Vai | Việc phải làm | Bằng chứng để tin |
|---|---|---|
| Điện thoại | Xin mở và ký đúng việc vừa chọn | Chữ ký kiểm được bằng khóa công khai của điện thoại |
| Access, ESP32-S3 | Kiểm xe, người, quyền, thời gian rồi gửi lệnh | Một yêu cầu CAN gắn với giao dịch riêng |
| Body, Blue Pill | Đọc lệnh, xét điều kiện, đổi trạng thái đèn | Phản hồi CAN chứa kết quả và trạng thái cửa mô hình |
| Dịch vụ hãng trên PC | Biết tài khoản nào sở hữu xe, cấp mã, theo dõi và chuyển tiếp | Phiếu ghép riêng cho xe và biên nhận ký số |

Một kết nối Bluetooth chỉ mở đường trao đổi. Muốn biết cửa đã mở, app phải lần theo yêu cầu tới tận Body và kiểm chữ ký trên kết quả Access gửi về. Trên mô hình, trạng thái Body ghi nhận là trạng thái nó đã điều khiển. LED thật cần được quan sát trên bàn.
Học theo thứ tự Pair → Connect → Use → Share → Retire. Sau mỗi bước, hãy chỉ được dữ liệu nào được tạo ra, ai giữ nó và ai có quyền tin nó. Phần cuối hướng dẫn chạy trên Windows, đấu bàn và tự chấm demo.
> Tự kiểm mốc 1 — Khi log điện thoại chỉ có dòng “đã kết nối”, còn thiếu những bằng chứng nào trước khi kết luận cửa đã mở?

## Đọc workshop cùng mã nguồn
<!-- hella 34 49 52 53 59 60 -->
Số trang trong sách này là số trang PDF đầy đủ, tính từ 1. Trong HTML buổi 2, tìm cụm “Owner Pairing”, “AUTH0”, “Key Sharing” hoặc “Track Key”. Có thể bấm số trang HELLA ở chân trang PDF để mở hình gốc khi hai PDF ở cùng thư mục.

| Luồng | Workshop | R2 trước lần sửa | Phiên bản này và phép kiểm |
|---|---|---|---|
| Pair | Tài khoản gắn xe, mã hãng, hai phiên NFC | Bo tự sinh PIN, chỉ ghép BLE | OEM + verifier cho một ECU, tracking, hai lần chạm; sai chủ/mã và mất biên nhận trên host |
| Connect | GATT khám phá, SPSM, mở LE CoC | GATT Write/Indicate chở dữ liệu | Android socket và NimBLE CoC đã build; chờ thu trace vô tuyến |
| Use | RKE ký hành động; NFC Standard tạo khóa phiên | Lệnh BLE có ký; NFC riêng chỉ Owner | Hai khóa tạm, chữ ký, AES-GCM, Owner/Friend; C + Java + Body C trên host |
| Share | Owner mời, Friend tạo/giữ khóa, Owner ký quyền | Cấp grant và quét QR | OEM chuyển tiếp, chứng minh giữ khóa, bằng chứng lần dùng đầu |
| Retire | Yêu cầu chấm dứt đến được xe | Thu hồi trực tiếp khi Owner ở gần | Hàng đợi lệnh hãng, xe ký xác nhận, thử trước/sau đồng bộ và reboot |

Mốc gốc có 9 test Node đạt, cùng bài Body C, mô phỏng mất phản hồi CAN và reader C ↔ Java. Bản chụp mã và PDF cũ nằm trong R2/host/build/R2-before-workshop.zip. Log gốc là baseline-workshop.log, log nghiệm thu mới là workshop-final.log trong cùng thư mục.

## CCC được dùng ở đâu?
<!-- hella 34 53 54 59 60 -->
Tài liệu buổi 2 dẫn CCC-TS-101 Digital Key v4.1.0. Trang phát hành chính thức yêu cầu gửi biểu mẫu để nhận bản v4.1.0. Bộ tài liệu bàn giao có slide và HTML, chưa có toàn văn đặc tả đó. Bảng sau cho biết chính xác đến đâu có thể đối chiếu.

| Điểm đối chiếu | Thành phần chạy ở R2 | Chi tiết còn khác hoặc cần đặc tả |
|---|---|---|
| Chu trình ghép và kích hoạt | SPAKE2+ hai chiều, ghi khóa, OEM ký tracking receipt, ECU kiểm trước khi dùng | Định danh OEM và ECU cục bộ; chuỗi chứng chỉ OEM/framework và immobiliser token của xe thương mại còn thiếu |
| Đường BLE | Service UUID riêng, GATT trả phiên bản + SPSM, socket LE Credit Based CoC bảo mật | Giao thức R2 đóng khung riêng, chưa kiểm byte DK_APDU/RKE, UUID/SPSM hoặc thông số thời gian của CCC |
| Standard Transaction NFC | SELECT, vai trò AUTH0, AUTH1, EXCHANGE cho lần chạm mở | AID, INS, transcript và phép dẫn khóa của profile lab; Fast Transaction, Check Presence và applet SE chưa triển khai |
| Share / Retire | Hai danh tính, grant ES256, tracking, thu hồi cục bộ có xác nhận | Hệ sinh thái chứng thư, dịch vụ liên hãng, grace period sản phẩm và chứng nhận CCC còn ngoài phạm vi đã kiểm |

ISO-DEP/APDU, Bluetooth LE, P-256 và RFC 9383 là những thành phần kỹ thuật có tên riêng. HTML buổi 2 P.76 dẫn §18.1 cho SPAKE2+ và §6.2 cho mã tám số. Phần thu hồi dẫn §13.6; Channel Sounding dẫn §19.9. Các số mục này lấy trực tiếp từ HTML. Có các thành phần đó chưa đủ để suy ra app có thể làm chìa cho xe thương mại. Để đánh giá tương thích, cần đặt trace hai đầu cạnh đúng bảng trường và vector của v4.1.0, rồi chạy kiểm thử liên thông.
[Trang phát hành CCC v3.1.6 và v4.1.0](https://carconnectivity.org/digital-key-specification-v3-1-6-and-v4-1-0/)

## Ai giữ bí mật nào?
<!-- hella 50 52 53 -->
Hãy hình dung chữ ký như một dấu chỉ máy của người ký tạo được. Người khác có thể phát hiện một chữ trong thông điệp đã bị sửa nhờ khóa công khai. Chữ ký xác nhận người giữ khóa đồng ý với nội dung đó. Mã hóa giữ nội dung khỏi người chỉ nghe đường truyền. Hai việc phục vụ hai mục đích khác nhau.

| Vật cần tìm | Nơi thực tế lưu | Dùng để làm gì |
|---|---|---|
| Khóa riêng dài hạn của điện thoại | AndroidKeyStore, alias akl2.device.p256, Keys.java | Điện thoại tự tạo. Ứng dụng gọi ký và nhận chữ ký. Hãng chỉ nhận thông tin công khai |
| Khóa công khai xe và quyền Friend | SharedPreferences r2 trong vùng riêng của app; candidate, owner hoặc friend | Ghim đúng xe trước khi ký. Friend giữ giấy quyền có chữ ký của Owner |
| Khóa riêng xe, Owner công khai, thu hồi, trạng thái tracking | NVS akl_r2/access, state3; có đọc state cũ | Xe tự xác minh khi ngoại tuyến và nhớ qua mất điện |
| Dữ liệu hãng | SQLite issuer.sqlite trên PC. NVS akl_oem/factory trên bo chỉ nhận ticket chứa khóa công khai và verifier | Khóa riêng hãng ký biên nhận/lệnh thu hồi nằm trên PC; mã đăng nhập tài khoản được lưu dạng băm ở dịch vụ |

Keystore là giao diện Android cho việc tạo và dùng khóa. Khi tạo mới, R2 ưu tiên StrongBox nếu thiết bị công bố hỗ trợ, rồi dùng nhà cung cấp Keystore sẵn có khi StrongBox báo không khả dụng. KeyInfo trả mức bảo vệ thực tế. TEE là vùng thực thi cách ly trong bộ xử lý. StrongBox là mức bảo vệ trên phần cứng tách biệt theo yêu cầu Android. HCE vẫn xử lý APDU trong ứng dụng. Applet CCC trong Secure Element cần quyền quản trị applet và chính sách định tuyến do nhà cung cấp SE/OEM cấp. APK học tập trên Redmi không có các quyền này.
Màn hình app hiển thị StrongBox, TEE, hardware, software hoặc unknown tùy phiên bản Android. Máy giả lập lần chạy này báo software. Khóa cũ đã đăng ký được giữ nguyên. Đọc kết quả trực tiếp trên Redmi 12 trước khi ghi vào biên bản.
[Android Keystore và mức bảo vệ](https://developer.android.com/privacy-and-security/keystore)

## Pair · Từ tài khoản đến mã ghép
<!-- hella 50 51 52 -->
Giả sử nhà trường giao mô hình LED01 cho An. Nếu ai đi ngang cũng lấy được mã ở màn hình mô hình, vai trò chủ xe trên tài khoản chưa có ý nghĩa. Trong R2 mới, người quản trị gắn tên xe, tài khoản An và khóa công khai thực của Access ở bước provision. Tài khoản của Bình xin mã cho LED01 sẽ bị từ chối.

```sequence
Hãng trên PC | Điện thoại Owner | Access
0>2 | Ticket riêng cho xe
1>0 | Xin mã bằng tài khoản
0>1 | Mã Owner tám chữ số
1>2 | Bắt tay SPAKE2+
2>1 | Xác nhận phía xe
1>2 | Xác nhận phía Owner
```

Manufacturer.provision tạo salt ngẫu nhiên và một verifier gồm w0, L. Salt là dữ liệu công khai khiến cùng một mã cho kết quả dẫn xuất khác nhau giữa các lần cấp. Verifier giúp Access kiểm bằng chứng mà không cần nhận mã tám chữ số. Kỹ thuật viên đưa ticket vào phân vùng riêng. Đây là vai trò mà telematics đảm nhiệm trong workshop.
Giữ nút Access để mở cửa sổ ghép. R2 thử tối đa ba lượt trong cửa sổ 60 giây. Ba lượt ghép chưa hoàn tất dùng hết ticket, kể cả khi reboot hoặc mở cửa sổ lại. Quản trị chạy lại prepare.ps1 với -Rotate rồi chuyển ảnh ticket mới vào ECU; Owner nhận lại mã trong app. Số sáu chữ số hiển thị với chữ BLE phục vụ Android ghép đôi đường Bluetooth. Số tám chữ số lấy từ tài khoản hãng phục vụ SPAKE2+ và quyền Owner. Có bond Bluetooth vẫn phải có quyền ứng dụng.

## Pair · Ghi khóa và khôi phục
<!-- hella 52 53 54 -->
SPAKE2+ cho điện thoại và xe tạo một bí mật chung từ mã ghép cùng các giá trị mới của phiên. Mỗi bên gửi bằng chứng xác nhận. Khi sai mã, app dừng trước khi đăng ký khóa dài hạn. Bài test so cả hai vai với vector P-256 của RFC 9383, trong đó có các điểm, khóa dẫn xuất và mã xác nhận.

| Thời điểm | Vật được lưu | Nếu đột ngột ngắt |
|---|---|---|
| Trước BIND | App lưu candidate là khóa công khai xe; khóa riêng đã có trong Keystore | Có thể thử lại. ECU chưa ghi Owner thì chứng minh CHECK_OWNER sẽ không thành công |
| BIND ghi thành công | BLE lưu Owner chờ tracking; NFC lưu staged ở lần một | Mất biên nhận không cấp Owner thứ hai. Dùng đúng khóa riêng để xác nhận lại với xe |
| Lần chạm NFC thứ hai | Owner chứng minh sở hữu khóa đã đăng ký. ECU chuyển staged thành Owner | Candidate và staged tồn tại qua reboot. Cùng một lần giữ máy chưa hoàn tất hai phiên vật lý |
| Track Key | Xe ký thông tin xe + đời ticket + Owner; hãng kiểm và ký lại; ECU kiểm bằng OP.ACTIVATE | Chủ đã ghi nhưng chưa có tracking receipt thì xe chưa cho dùng. Gửi lại receipt được |

Trên đường hãng, pairOwner thực hiện INFO → OFFER → SHARE → CONFIRM → BIND. OFFER là lượt xe gửi Y và tham số scrypt trước khi điện thoại gửi X. Access.enroll kiểm xác nhận rồi mới commit. Sau đó trackOwner gọi STATUS, enrolled và ACTIVATE. Mã cục bộ bảo vệ BIND/receipt qua khóa phiên. Hai bên dùng ngữ cảnh riêng cho ghép BLE và NFC. Việc cấp chứng thư thiết bị chính hãng và kích hoạt immobiliser token còn cần hạ tầng/đặc tả hãng.
> Tự kiểm mốc 2 — Khi ECU đã ghi khóa nhưng app chưa nhận phản hồi, dữ liệu nào cho phép thử lại mà vẫn ngăn một máy khác trở thành Owner?
[RFC 9383 · SPAKE2+](https://www.rfc-editor.org/rfc/rfc9383)

## Connect · Tại sao cần hai kênh BLE?
<!-- hella 34 54 -->
Hãy hình dung GATT là quầy thông tin. Điện thoại tìm đúng dịch vụ và đọc nơi mở cuộc trao đổi kế tiếp. SPSM là con số xác định dịch vụ L2CAP trên thiết bị. CoC là kênh hướng kết nối. “Credit” là số phần dữ liệu phía nhận còn sẵn sàng tiếp nhận.

```sequence
Android | Access ESP32-S3
1>0 | Quảng bá UUID dịch vụ
0>1 | Kết nối và tìm GATT
0>1 | Bond, mã hóa, đọc phiên bản và SPSM
0>1 | Mở LE CoC ở SPSM đã đọc
0>1 | Gửi yêu cầu có độ dài
1>0 | Trả thông điệp trên cùng kênh
```

mobile/ble.mjs dùng BleClient khám phá và yêu cầu bond. Bản workshop đòi liên kết có bảo mật trước khi đọc thông tin dịch vụ riêng. CocTransport.open gọi BluetoothDevice.createL2capChannel từ API 29. radio.c mở server bằng ble_l2cap_create_server. Phía xe yêu cầu liên kết đã bond, mã hóa, xác thực và khóa 16 byte. Phiên mới có lease mới để dữ liệu cũ không tiếp tục được phép dùng.
Hai đầu cùng dùng phiên bản lab 1, PSM 0x81, độ dài hai byte đầu và payload tối đa 180 byte. API stream ở Android cần đọc đủ độ dài ngay cả khi một lần đọc chỉ trả một phần. Thông tin và thông điệp thuộc profile R2. Workshop mô tả LE Secure Connections OOB. Trong Android, đường createBondOutOfBand dùng quyền hệ thống BLUETOOTH_PRIVILEGED. APK thông thường trên Redmi dùng passkey hiển thị. Chưa xác minh giới hạn thời gian trên sóng.
[Mã Android · quyền tạo bond OOB](https://android.googlesource.com/platform/packages/apps/Bluetooth/+/b9f403765c8a035d73e544846e016132cb3e67c0/src/com/android/bluetooth/btservice/AdapterService.java)
[Android BluetoothDevice · LE CoC](https://developer.android.com/reference/android/bluetooth/BluetoothDevice#createL2capChannel(int))

## Use · Bấm lệnh và biết kết quả
<!-- hella 59 61 -->
An chọn UNLOCK. Android hiện màn hình xác nhận thiết bị. App cấp một lần ký trong cửa sổ ngắn cho thao tác foreground. HCE khi chạm dùng chính sách riêng ở trang tiếp. Quyền Owner đến từ đăng ký đã kích hoạt. Friend còn cần giấy quyền.

```sequence
Điện thoại | Access | Body
0>1 | BEGIN hành động
1>0 | Thử thách đã ký
0>1 | PROOF đúng phiên
1>2 | CAN lệnh 0x100
2>1 | CAN kết quả 0x101
1>0 | Kết quả đã ký
```

command xây nội dung có xe, kênh, lệnh, ID quyền và số mới ở cả hai phía. Access ký thử thách để điện thoại nhận ra đúng xe. Điện thoại ký bằng chứng chứa chính lệnh vừa chọn. Thay UNLOCK thành START làm thay đổi nội dung kiểm chữ ký. Access.policy kiểm quyền trước bus_submit. Body nhận lệnh và trả cả mã kết quả lẫn trạng thái. App kiểm chữ ký trên kết quả và gắn nó với đúng giao dịch.
CAN_NOT_READY cho biết Access không nhận gửi lệnh. UNKNOWN cho biết kết quả chưa xác định: đã có thể đổi LED rồi nhưng phản hồi mất. OK hoặc ALREADY kèm trạng thái mới cho biết Body đã trả lời. Kiểm cả ID lần khởi động, số giao dịch và LED trước khi quyết định bấm lại.
> Tự kiểm mốc 3 — Nếu Body đã bật LED nhưng app báo UNKNOWN, dòng nào trong hai log giải thích được cả hai quan sát?

## NFC · Ghép Owner bằng hai lần chạm
<!-- hella 52 53 -->
HCE là chế độ điện thoại tự trả lời như một thẻ thông minh. Đầu đọc ở xe làm bên hỏi. Điều này đảo chiều so với nút bấm BLE: app không thể tự đẩy APDU qua sóng. Nó phải đợi đầu đọc hỏi. ISO-DEP chở các cặp lệnh/đáp; hai byte cuối câu trả lời cho biết trạng thái.

| Giai đoạn | Hành động trên máy | Điều Access kiểm |
|---|---|---|
| Chuẩn bị | Đăng nhập tài khoản trên app, lấy mã, chọn Ghép NFC. Mở cửa sổ trên bo | Ticket gắn đúng khóa công khai ECU. App chỉ báo sẵn sàng sau khi người dùng xác nhận |
| Chạm lần một | Giữ máy đến khi app báo nhấc. PairMailbox chuyển yêu cầu của pairOwner qua APDU đến reader | SELECT đánh dấu phiên commissioning; SPAKE2+ kiểm hai chiều. Ghi khóa staged và trả biên nhận |
| Nhấc máy | HCE báo deactivated; reader kết thúc lease khi mất thẻ | Giữ nguyên khóa chờ trong NVS, kết thúc phiên truyền |
| Chạm lần hai | Chọn xác nhận, chạm lại và giữ để app lấy tracking receipt qua dịch vụ PC | AUTH0 tạo khóa tạm, AUTH1 chứng minh quyền giữ khóa đã staged bằng CHECK_OWNER, EXCHANGE trả kết quả. Sau đó kiểm biên nhận tracking trên cùng lần chạm. Có thể tiếp tục bước tracking nếu rớt mạng |

PairMailbox.java, OwnerCard.processCommandApdu và reader.c/pair_step là ba chỗ để lần theo chiều truyền. Reader hỏi qua INS riêng 0x75, chuyển trả qua 0x76. Ở lần hai, reader chọn phiên xác nhận, CardProtocol trên Java xác minh xe và ký bằng khóa dài hạn. Host chạy reader C và Java thật cho phiên này; RF và hộp thư nối UI Android được thay bằng fixture. Phần nhập mã, luồng foreground và tốc độ APDU của Redmi cần kiểm trên bàn.
Slide 53 còn có SELECT framework/applet riêng, WRITE DATA/GET DATA, chuỗi chứng chỉ, transaction type 07/08 và token khởi động. R2 tái hiện hai phiên, lưu khóa, bằng chứng sở hữu và tracking với AID và thông điệp lab. Bước ghép với đủ byte theo đặc tả và applet SE vẫn mở.
[Android HCE và HostApduService](https://developer.android.com/develop/connectivity/nfc/hce)

## NFC · Chạm mở sau khi đã ghép
<!-- hella 60 61 -->
Lúc này xe đã biết khóa Owner, điện thoại đã ghim khóa công khai xe. Việc chạm chỉ xin mở. Android phải có bảo mật màn hình, đang mở khóa, màn hình đang hoạt động và NFC bật. Bluetooth của điện thoại có thể tắt. R2 không hỗ trợ dùng HCE khi hết pin.

```sequence
Reader / Access | Điện thoại HCE
0>1 | SELECT AID mô hình
0>1 | AUTH0 mục đích mở, khóa tạm, số mới
1>0 | Khóa tạm và yêu cầu
0>1 | AUTH1 chứng minh xe
1>0 | Bằng chứng chủ chìa được mã hóa
0>1 | EXCHANGE kết quả Body được bảo vệ
```

Hai khóa tạm P-256 cho hai bên tính cùng một bí mật ECDH. HKDF dẫn khóa riêng theo chiều và mục đích. AES-GCM bảo vệ dữ liệu phiên; sửa nội dung sẽ làm sai thẻ xác thực. Cả hai chữ ký có ràng buộc với transcript chứa hai khóa tạm, thử thách và yêu cầu của phiên. Số cũ từ lần chạm trước không đủ để mở. Friend còn trả grant mã hóa sau khi xác minh chữ ký reader.
Trong profile này, INS 0x70 làm vai trò AUTH0, 0x71 làm AUTH1, 0x72 chuyển kết quả, 0x74 lấy grant Friend. SELECT chạy theo ISO 7816-4 với AID riêng F0414B4C320101. Hàm readerCommand ở core/nfc.mjs và CardProtocol.process ở Java xây cùng transcript, cùng quy ước byte. Giá trị RC trả về chỉ được coi là thành công sau khi kiểm biên nhận.
Giữ máy tại chỗ chỉ phát một lệnh mở. Nhấc trước proof thì không gửi CAN. Nhấc sau proof có thể làm app mất kết quả: Owner có thể tra token của lần chạm qua BLE trong vòng 5 phút khi Access còn chạy. Reboot làm mất bộ đệm biên nhận tạm.
> Tự kiểm mốc 4 — Lần chạm đầu tiên để đăng ký tạo ra vật gì tồn tại lâu dài? Cặp khóa tạm của một lần chạm mở tồn tại đến lúc nào?

## Share · Mời và cấp đúng quyền
<!-- hella 55 56 57 -->
An muốn Bình được mở LED trong 15 phút. Dịch vụ cho phép tài khoản Bình nhận lời mời, nhưng quyền mở chỉ có hiệu lực khi An ký đúng khóa công khai của Bình. Bình dùng danh tính riêng tạo trong Keystore trên điện thoại của mình. Trong app lab, khóa được tạo lần đầu app đọc danh tính máy; bước nhận lời mời chứng minh chính Friend giữ khóa đó.

```sequence
Owner | Hãng / relay | Friend
0>1 | Mời tài khoản Friend
1>2 | Mã lời mời qua Owner
2>1 | Khóa công khai và chữ ký
1>0 | Khóa Friend đã xác minh
0>1 | Grant ký, chỉ cho mở
1>2 | Nhận giấy quyền
```

Grant chứa định danh xe, ID grant, khóa công khai Friend, mặt nạ lệnh và hai mốc thời gian. ES256 dùng P-256 và SHA-256. Relay kiểm chữ ký Owner trước khi chuyển. Khi nhập, app kiểm grant khớp chính máy và xe. Trên lần dùng đầu, xe kiểm chữ ký Owner và thử thách chính Friend. Sao chép một QR hoặc grant lên điện thoại khác vẫn thiếu khóa riêng.
Đồng hồ Access dùng giờ do Owner ký, sàn thời gian lưu bền để chống chỉnh lùi. Sau reboot, Owner phải đặt giờ lại trước khi dùng một grant còn hạn. Nếu giờ hiện tại sớm hơn đầu hạn hoặc đã đến cuối hạn thì xe từ chối. Sau lần xác thực hợp lệ, xe nhớ ID grant đã gặp và có thể ký bằng chứng cho dịch vụ tracking. Điều này xác nhận chìa đã xuất trình hợp lệ; muốn biết đèn đổi vẫn phải xem Body.
Trong app, Owner có thể chọn “Đọc bằng chứng lần dùng đầu” sau khi xe gặp Friend. Lời mời gắn với tài khoản đích. Mã mời được Owner chuyển riêng cho Friend. Hai thiết bị có bản cài độc lập là cách dễ nhất kiểm đầy đủ giao diện. Lối chuyển QR trực tiếp của R2 cũ vẫn dùng cho bài so sánh.

## Retire · Xe ngoại tuyến biết gì?
<!-- hella 58 -->
Bình báo mất máy khi xe đang ngoại tuyến. Đúng lúc An bấm báo mất, dịch vụ chỉ mới ghi yêu cầu. Nếu điện thoại bị mất vẫn giữ grant hợp lệ và xe chưa nhận tin, xe còn có thể cho mở. Hạn sử dụng và tình trạng đồng hồ vẫn áp dụng.

| Lúc quan sát | Dịch vụ hãng | Quyết định tại xe |
|---|---|---|
| T0 · yêu cầu | Tạo sự kiện có số thứ tự, định danh xe, loại mất máy và đối tượng. Hãng ký | Chưa có thay đổi nếu ECU chưa nhận |
| T1 · xe nhận | Máy đăng nhập tài khoản Owner chuyển sự kiện qua BLE | Access kiểm khóa hãng, đúng xe, đúng số kế tiếp và lưu thu hồi trước khi ký ACK |
| T2 · hãng nhận ACK | Xác minh chữ ký ECU, đánh dấu đã áp dụng | Friend bị REVOKED kể cả sau reboot. Nếu ACK bị mất, gửi lại cùng sự kiện |
| Mất chính Owner | Chủ đăng nhập trên máy thay thế và đồng bộ lệnh hãng | Xóa Owner đang hoạt động, các grant cũ mất người ký được tin. Ghép lại cần ticket đời mới và khóa mới |

Nếu Owner còn cầm máy và ở cạnh xe, R2 cũng có lệnh REVOKE ký trực tiếp cho ID grant. Nếu mất Owner, máy thay thế cần có tài khoản OEM và một liên kết BLE bảo mật tới xe. Có thể mở cửa sổ bond bằng nút vật lý. Thu hồi không phụ thuộc vào việc lấy lại khóa riêng đã mất.
Tại mốc T1, lệnh CAN đã gửi trước đó có thể hoàn thành. Việc thu hồi chặn những lần xác thực tiếp theo. Không có kết nối mạng tự động trên xe thử. Không có grace period được lập lịch trong mô hình. Nếu cần thêm nhiều danh tính hoặc thiết bị vào dự án, phải lập chính sách bảo trì các bảng lưu có kích thước hữu hạn.
> Tự kiểm mốc 5 — Muốn nói “đã thu hồi trên xe” trước hội đồng, bạn cần chữ ký của ai? Tại sao chỉ có dòng “đã xếp lệnh” vẫn còn thiếu?

## Bản đồ file và hàm
<!-- hella 49 -->
Các đường dẫn bên dưới tính từ R2. Đọc theo chiều một yêu cầu. Với mỗi hàm, hãy dự đoán đầu vào, đầu ra và thời điểm nó được phép tác động lên thiết bị.

| File / hàm | Đầu vào → kết quả |
|---|---|
| oem/server.mjs · Manufacturer.provision, request | Tài khoản, danh tính ECU → ticket, mã ghép, lời mời, biên nhận, lệnh chấm dứt |
| mobile/ui.mjs · actions, trackOwner | Nút bấm → xác thực người dùng, gọi OEM và chọn kênh vận chuyển |
| core/phone.mjs · pairOwner, issueGrant, command | Dữ liệu app → SPAKE2+, quyền có chữ ký, yêu cầu đúng hành động |
| core/wire.mjs · registration, transaction, signedData | Dữ liệu hai đầu cần ký → cùng chuỗi byte để ký hoặc kiểm |
| core/access.mjs · exchange, enroll, policy, oemEvent, bodyResult | Frame trên lease đang sống → quyết định, thay đổi NVS hay biên nhận |
| core/nfc.mjs · readerCommand; CardProtocol.java · process | Đổi khóa tạm → chứng minh hai phía → kiểm chữ ký kết quả |
| radio.c · coc; CocTransport.java · open, exchange | SDU trên LE CoC ↔ gói có độ dài mà lõi hiểu |
| pn532.c · command, exchange; reader.c · reader_present, pair_step | UART HSU → ISO-DEP → APDU → bộ xử lý Access |
| access/main/bus.c · bus_submit, bus_poll; body/logic.c · body_receive | Giao dịch Access → khung CAN → trạng thái Body và phản hồi |

Phần đuôi Android nằm ở android/app/src/main/java/com/autokeylite/r2/. access/engine.mjs nối mã JavaScript với QuickJS trong board.c; các file engine.js và dist/app.js là đầu ra sinh tự động. Sửa nguồn .mjs rồi build lại. host/interop.mjs nối chương trình C và Java bằng pipe để kiểm cùng logic khi chưa có radio.

## Windows · Chạy và kiểm kết quả
Mở PowerShell tại thư mục chứa README.md, R1, R2 và docs. Cấu hình đã chạy ở đây gồm Node 26, GCC, JDK 21, Android SDK, ESP-IDF 5.5.1, ARM GCC và STM32CubeF1 1.8.7. Giữ R1 cạnh R2 vì build dùng chung phần mã hóa CAN và driver LCD.

```powershell
npm.cmd --prefix R2 ci
powershell -ExecutionPolicy Bypass -File R2/host/check.ps1
powershell -ExecutionPolicy Bypass -File R2/host/verify.ps1
```

check.ps1 chạy test logic, biên dịch logic Body, nối reader C với CardProtocol.java, khởi động OEM HTTP trên cổng tạm rồi chạy cả vòng đời. verify.ps1 còn build hai firmware và APK. Nếu Android SDK/JDK nằm nơi khác, đặt ANDROID_HOME và JAVA_HOME trước. Hai build.ps1 ở access, body có tham số đổi đường dẫn bộ công cụ; xem phần param ở đầu từng file.
```powershell
$adb = "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
& $adb devices -l
# Khi danh sách đã có máy ảo đang chạy:
powershell -ExecutionPolicy Bypass -File R2/host/verify.ps1 -EmulatorSerial emulator-5582
```
Dùng đúng số emulator đang hiện. Nếu chưa có, mở Android Studio → Device Manager và khởi động AVD. Build ra R2/android/app/build/outputs/apk/debug/app-debug.apk, R2/access/build/autokey_r2.bin và R2/body/build/body.bin. Mỗi lần chạy tạo số thử thách khác nhau; so mã kết quả, thứ tự và trạng thái LED. Kiểm chuỗi PASS và exit code cuối thay cho so các token ngẫu nhiên.

## Windows · Dựng hãng cho bàn thử
Ba vai cần tách: người quản trị xưởng tạo tài khoản và gắn ECU, Owner nhận mã bằng tài khoản của mình, Friend đăng nhập bằng tài khoản khác. Thư mục làm việc cho các lệnh trang này là R2. Các tên LED01, an, binh là ví dụ có thể đổi. Thư mục OEM chứa bí mật chỉ dành cho máy thử.

```powershell
Set-Location R2
$ownerToken = node oem/server.mjs account an
$friendToken = node oem/server.mjs account binh
# In token riêng trên máy quản trị để nhập vào app tương ứng.
$ownerToken
# Nhập public key sau khi đọc UART của chính ESP32-S3:
$ecu = Read-Host 'ECU public key'
powershell -ExecutionPolicy Bypass -File oem/prepare.ps1 -Vehicle LED01 -Owner an -EcuPublicKey $ecu
node oem/server.mjs serve
```

Đăng ký tài khoản một lần và giữ riêng token đăng nhập. Dữ liệu tồn tại qua lần đóng server trong host/build/oem/issuer.sqlite. prepare.ps1 sinh factory.bin dài 24 KiB cho đúng ECU. Định danh là khóa công khai Base64url ở dòng “ECU public key” khi firmware Access khởi động. Nạp lại cùng ticket được; chuẩn bị ticket mới cho Owner thay thế sau khi hãng nhận ACK chấm dứt.
Mở PowerShell thứ hai. Cắm điện thoại có USB debugging, lấy serial thực từ adb devices -l, dùng lệnh dưới cho từng điện thoại. Dịch vụ chỉ lắng nghe loopback của PC. adb reverse cho phép app gọi 127.0.0.1:8787 của chính nó rồi được chuyển về PC qua USB. Dịch vụ không cần có mặt cho lần mở thông thường sau khi đã kích hoạt. Giữ đường chuyển tiếp khi cấp mã, hoàn tất tracking, mời bạn và nhận lệnh thu hồi.
```powershell
$adb = "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
$serial = Read-Host 'Serial Android trong adb devices'
& $adb -s $serial reverse tcp:8787 tcp:8787
& $adb -s $serial install -r R2/android/app/build/outputs/apk/debug/app-debug.apk
```
Đoạn lệnh thứ hai chạy từ thư mục gốc. Trong app mở “Tài khoản hãng trên máy tính”, nhập LED01 và token đúng vai. Với hai máy USB, lần lượt chọn đúng serial. Khi khôi phục sau mất máy, dùng một cài đặt mới với khóa mới. Đừng xóa dữ liệu của Owner để thử lỗi trước khi có đường thu hồi qua tài khoản.

## Bàn thử · Nạp và đấu mô hình
Mốc vật lý bắt đầu ở đây. Máy tính hiện có build cho Access ESP32-S3 N16R8, Body STM32F103C8T6 Blue Pill và app Android 10 trở lên. Hãy đối chiếu tên chân trên đúng bo đang cầm trước khi cấp nguồn cho mô hình LED.

| Thiết bị | Nối theo bản build và quan sát |
|---|---|
| CAN phía Access | GPIO17 TX → D/TXD của transceiver, GPIO18 RX ← R/RXD. Phía Blue Pill dùng PB9 TX và PB8 RX. Mỗi đầu bus cần một transceiver mức logic 3,3 V như SN65HVD230 |
| Hai đầu CAN | CANH ↔ CANH, CANL ↔ CANL, GND chung. Bus 500 kbit/s. Kiểm điện trở kết thúc 120 Ω ở mỗi đầu; khi tắt nguồn, hai điện trở song song cho khoảng 60 Ω giữa H/L |
| Body | Thạch anh 8 MHz, LED PC13 mức thấp, UART TX PA9 115200. Dùng STM32CubeProgrammer và ST-LINK/SWD ghi body.bin tại 0x08000000. Chừa trang cuối chứa bộ đếm khởi động |
| Reader được chọn | PN532 ở chế độ HSU/UART TTL 3,3 V, 115200. GPIO15 TX của ESP → RX reader, GPIO16 RX ← TX reader, GND chung. Kiểm nguồn và công tắc chế độ theo module. Driver pn532.c đã build; chưa mua/đo RF |
| Bo Access | LCD SPI GPIO10 CS, 9 DC, 8 RST, 11 MOSI, 12 SCLK; nút GPIO4. Đọc monitor lúc boot, xác định ECU public key, PN532 HSU ready/absent và log CAN |

Trong ESP-IDF PowerShell đã kích hoạt 5.5.1, chuyển vào R2/access. idf.py flash ghi bootloader, bảng phân vùng và ứng dụng đúng offset theo bộ build; cần đối chiếu sơ đồ flash của bo trước khi chạy. Tránh erase-flash vì các khóa và lịch sử thu hồi tồn tại trong NVS. Giữ bản sao cấu hình cũ trước khi nạp bo đang sử dụng.
```powershell
$port = Read-Host 'COM cua ESP32-S3'
idf.py -p $port flash monitor
# Ghi lai ECU public key, thoat monitor Ctrl+], tao factory.bin.
python -m esptool --chip esp32s3 -p $port write_flash 0x530000 ../host/build/oem/factory.bin
idf.py -p $port monitor
```
Nút giữ thông thường 3 giây; khi phát hiện dữ liệu R1 thì 8 giây. LCD báo OWNER: OEM cho phiếu đã đưa vào ECU. Nếu ECU đã có Owner, nút chỉ mở cửa sổ cho bond mới. Driver PN532 dùng GetFirmwareVersion, SAMConfiguration, InListPassiveTarget, InDataExchange và Diagnose 0x06. Reader phải bật trước khi ESP khởi động. MFRC522 đọc UID đơn thuần không đáp ứng luồng đã viết.
[Hướng dẫn PN532 của NXP](https://www.nxp.com/docs/en/user-guide/141520.pdf)

## Bàn thử · Chạy demo theo thứ tự
<!-- hella 49 60 -->
Mỗi lần thử, giữ log Access, log Body và màn hình điện thoại có mã yêu cầu. Ghi bo, phiên bản app, mức bảo vệ khóa, thời điểm và kết quả. Những thao tác trên trang này vẫn cần người cầm thiết bị.

| Bước | Làm trên bàn | Điều phải nhìn thấy |
|---|---|---|
| 1 · Pair / Connect | Trên Redmi kiểm Có BLE, Có HCE, bật NFC, đặt khóa màn hình. Nhập tài khoản Owner, lấy mã, mở cửa sổ trên bo. Kết nối, nhập passkey nếu Android hỏi rồi ghép | Service GATT công bố info, mở CoC, Access ghi Owner rồi xác minh tracking. Sai mã thử trên ECU chưa đăng ký |
| 2 · Use BLE | Mở rồi khóa lại. Xác nhận Android từng lệnh. Lưu log và quan sát PC13 | Cặp 0x100/0x101 cùng giao dịch, app OK/ALREADY, LED trở về khóa |
| 3 · Use NFC | Tắt Bluetooth tại cài đặt Redmi, giữ NFC bật và màn hình mở khóa. Chạm PN532 đến khi app nhận kết quả, nhấc máy | Chỉ một yêu cầu Body cho mỗi lần giữ. LED mở, trạng thái lần chạm khớp UART |
| 4 · Share | Bật lại BLE, Owner đặt giờ. Mời tài khoản Friend, Friend gửi khóa, Owner đặt hạn và ký, Friend nhận, kết nối trên máy Friend | Friend UNLOCK được, START bị DENIED, không có lệnh CAN cho START. Đọc bằng chứng lần dùng đầu |
| 5 · Retire | Báo mất Friend nhưng tạm chưa đồng bộ; thử khi còn hạn. Đồng bộ bằng Owner. Thử lại, khởi động lại Access rồi thử tiếp | Trước đồng bộ có thể dùng. Sau ECU ACK và sau reboot đều REVOKED. Với grant còn hiệu lực khác, cần đặt lại giờ |
| 6 · Hai lần chạm | Dùng xe thử khác hoặc kết thúc Owner cũ, cấp ticket đời mới và khóa máy mới. Chọn Ghép NFC lần một, nhấc, chọn xác nhận lần hai | Mất nguồn giữa hai lần vẫn còn staged. Chỉ sau tracking mới được phép mở. Ghi thời gian từng APDU và số lần retry |

Kiểm hai trường hợp lỗi CAN riêng: ngắt nguồn Body trước khi ra lệnh rồi đợi heartbeat hết hạn để quan sát CAN_NOT_READY. Ca mất phản hồi sau khi gửi đã có mô phỏng xác định trên host. Trên bàn chỉ kết luận UNKNOWN do mất phản hồi khi trace chứng minh command đã ra bus và thiếu đúng response. Đừng suy ra điều này chỉ từ một đầu cáp rút.
> Tự kiểm mốc 6 — Nếu chưa mua PN532, trong biên bản dòng nào có thể ghi “đạt trên host”, và dòng nào phải để trống đến khi có RF?

## Biên bản · Đã kiểm ở môi trường nào?
Kết quả dưới đây tương ứng bộ mã hiện tại. Log đầy đủ có trong R2/host/build/workshop-final.log. Đây cũng là bảng dùng để tránh gán nhầm một kết quả máy tính cho Redmi hoặc bo vật lý.

| Bài kiểm | Cách chạy | Kết quả và giới hạn |
|---|---|---|
| 12 test logic | Node chạy core/phone và core/access | Đạt. Có vector RFC 9383, RFC 4493, scrypt đối chiếu độc lập, giới hạn ticket qua reboot, sai PIN, lưu lỗi, mất reply, quyền theo hạn và NFC hai lần |
| Một vòng đời liên tục | HTTP thật trên loopback, SQLite, Owner/Friend hai tiến trình Java; reader C, codec CAN và Body C. BLE/RF, đồng hồ và NVS được mô phỏng | Đạt từ ghép, BLE mở/khóa, chặn đường BLE trong fixture, NFC mở có Body trả lời, Friend mở, từ chối START, thu hồi sau reboot và báo mất Owner |
| Tách lỗi và kiểm chữ ký | CAN chưa gửi / đã gửi mất reply; APDU bị sửa, nhấc sớm, máy khóa. Chạy thêm hai lần commissioning với ticket mới | Đạt trên host. Cấp mã trái tài khoản bị từ chối; không thể đăng ký thêm Owner. Có thử gửi lặp lệnh thu hồi sau khi mất biên nhận |
| Android | APK và APK kiểm thử trên emulator API 37 | AndroidKeyStore ký/kiểm, từ chối dữ liệu đã sửa, khóa riêng không xuất qua API, khai báo HostApduService đúng. Mức bảo vệ đo được là software. Chưa thử radio |
| Firmware | ESP-IDF 5.5.1 ESP32-S3 với NimBLE CoC và PN532 HSU; ARM GCC build Blue Pill | Build đạt. Đã sinh thử phân vùng factory 24 KiB. QuickJS-NG chạy bundle và từ chối ghép khi thiếu verifier. Chưa nạp bo trong lần nghiệm thu này |
| Redmi, NFC thật, hai ECU | Cần điện thoại, hai bo, transceiver và reader | Chưa kiểm BLE CoC trên sóng, RF timing, tắt Bluetooth thực, mất nguồn thực, ánh sáng PC13 và dây CAN |

Đọc host/interop.mjs khi muốn tự giải thích “đạt”: mã đặt bluetooth=false khiến một lời gọi BLE ngoài ý muốn làm test thất bại. Body C phải trả đúng mã giao dịch mới được xác nhận. Ca lỗi timeout khác vẫn dùng phản hồi mô phỏng có chủ đích. Nhờ vậy người đọc biết ranh giới của từng phép thử.

## Channel Sounding và khoảng cách
<!-- hella 34 67 -->
Nút mở từ xa cần biết ai ra lệnh. Tự động mở chỉ vì người đến gần còn cần biết vị trí của điện thoại. Workshop có UWB cho đo khoảng cách bảo mật. Bạn chủ động bỏ UWB vì chi phí; demo chính chọn bấm nút hoặc chạm thẻ.

Bluetooth Channel Sounding là kỹ thuật đo khoảng cách dùng phép đo pha qua nhiều tần số và/hoặc thời gian đi-về. RSSI chỉ cho biết cường độ tín hiệu mà thiết bị thu nhận. Bàn tay che máy, hướng anten hoặc kim loại đều có thể đổi số RSSI trong khi khoảng cách đứng yên.
ESP32-S3 có Bluetooth LE thế hệ 5 và bộ điều khiển hiện tại không công bố Channel Sounding. Redmi 12 bản toàn cầu công bố Bluetooth 5.3, NFC tùy thị trường; app đọc được feature HCE và trạng thái NFC trên máy thật. Phiên bản Android mới hoặc việc mở được CoC không tự xác nhận bộ điều khiển có Channel Sounding.
Muốn làm mở rộng, cần hai bộ điều khiển công bố hỗ trợ và phù hợp vai initiator/reflector, firmware cho phép cấu hình CS, API Android Ranging tương thích, quyền truy cập và phép đo kiểm chứng được. Dùng mốc khoảng cách thật đặt trước, ghi độ lệch và tỉ lệ thất bại trong các hướng đặt máy. Đợt này chưa triển khai phép đo cự ly hay mở khóa thụ động.
[Bluetooth SIG · Channel Sounding](https://www.bluetooth.com/learn-about-bluetooth/feature-enhancements/channel-sounding/)
[Android · Ranging](https://developer.android.com/develop/connectivity/ranging)
[Espressif · ESP32-S3](https://www.espressif.com/en/products/socs/esp32-s3)
[Xiaomi · Redmi 12 theo thị trường](https://www.mi.com/global/product/redmi-12/specs/)

## Tập duyệt thiết kế như trưởng nhóm
<!-- hella 49 58 59 60 -->
Mở log, chọn một mã request và giao cho mỗi người một câu hỏi. Người nói về điện thoại phải chỉ được hành động đã ký. Người nói về Access phải chỉ được khóa tin cậy và điều kiện từ chối. Người nói về Body phải tìm được boot ID, số giao dịch, trạng thái đèn. Người nói về hãng phải phân biệt yêu cầu đang đợi với lệnh ECU đã nhận.

| Câu hỏi lúc phỏng vấn | Một câu trả lời có thể kiểm lại |
|---|---|
| Tại sao không đưa “khóa riêng hãng” vào điện thoại Owner? | Hai danh tính có việc khác nhau. Điện thoại tạo khóa riêng để ký hành động. Hãng ký việc gắn xe, tracking và thu hồi. Chỉ chuyển khóa công khai, verifier hoặc bằng chứng tương ứng |
| Friend tự sửa hạn trong QR thì sao? | Sửa một byte trong payload làm chữ ký Owner không còn hợp lệ. Cần kiểm cả liên kết xe, khóa Friend, giờ và trạng thái thu hồi |
| Android có khóa riêng không xuất được thì đạt CCC chưa? | Đọc được mức KeyInfo và chứng minh chữ ký là bằng chứng cho ứng dụng lab. CCC còn quy định protocol, applet, chứng thư, chính sách và kiểm liên thông |
| Cần debug ở đâu khi có hãng báo đã cấp nhưng chưa mở được? | Xem ECU có awaitTracking, app dùng đúng khóa, giờ xe sau reboot, quyền lệnh và tình trạng Body. Mỗi nguyên nhân dừng ở một tầng khác nhau |
| Khi nào có thể kết luận demo hoàn tất trên bàn? | Cần thấy đúng thay đổi LED, phản hồi Body, biên nhận trên điện thoại, từ chối sai quyền và thu hồi còn hiệu lực sau reboot; lưu cả bằng chứng BLE tắt cho ca NFC |

Bài tự làm: đổi thời hạn cấp Friend xuống một phút và dự đoán ba kết quả trước khi chạy: ngay khi nhận, sau khi hết hạn, sau khi reboot trước lúc đặt lại giờ. Sau đó tìm Access.policy và giải thích vì sao thứ tự kiểm revoked, clock, start, end và mask có thể làm thay đổi mã hiển thị.


## Bản đồ hình gốc của HELLA
<!-- hella 34 53 60 -->
Ba hình gốc dưới đây cho thấy thứ tự trên đường truyền. Bấm hình để mở trang đầy đủ, sau đó trở lại mục tương ứng để tìm hàm trong R2.
<!-- pic 34 | GATT rồi mới đến L2CAP | Theo hướng mũi tên từ quảng bá đến đọc SPSM. Trong app, đặt ble.connect cạnh CocTransport.open để nhìn thấy ranh giới giữa khám phá và vận chuyển. -->
<!-- pic 53 | Hai phiên có một lần nhấc ở giữa | Đánh dấu chỗ giữ dữ liệu lâu dài. Hỏi điều gì còn nguyên nếu tắt nguồn ngay sau khi xe lưu khóa. So với staged và awaitTracking của Access. -->
<!-- pic 60 | Ba việc trong một lần chạm mở | Theo khóa tạm ở AUTH0, chữ ký ở AUTH1 rồi dữ liệu phiên ở EXCHANGE. Đối chiếu core/nfc.mjs với CardProtocol.process. -->

## Đọc gần HTML buổi 2 · P.76
<!-- hella 52 53 -->
Phần so sánh ở cuối HTML nêu bốn khác biệt dễ bỏ sót nếu chỉ chạy bài SPAKE2+ mẫu. Ở R2 hiện tại, đường ghép có OEM dùng workshop-pair.mjs. Hành vi cũ được dùng trong test hồi quy để giữ mốc trước sửa. App yêu cầu profile workshop.
| Chi tiết HTML đối chiếu với CCC v4.1.0 | Dữ liệu thật ở R2 | Bằng chứng |
|---|---|---|
| §6.2, §18.1 · mã và dẫn xuất | Mã tám số, salt 16 byte, scrypt N=4096, r=8, p=1, đầu ra 80 byte. Hai nửa 40 byte đổi thành số từ 1 đến n−1 bằng cách lấy dư theo n−1 rồi cộng 1, hai số phải khác nhau | Test dùng scryptSync độc lập của Node và phép toán số nguyên đối chiếu. Máy tính hãng giữ w0, L; ESP không chạy scrypt |
| Xe gửi trước | Xe gửi điểm tạm Y và tham số trước. Điện thoại gửi điểm X. Hai bên tính Z, V từ dữ liệu riêng và dữ liệu công khai | Test buộc đúng thứ tự OFFER trước SHARE, so Z/V phía xe với vector đường cong đã công bố |
| Xác nhận hai chiều | Xe gửi M1 = CMAC-AES-128(K1,X); app kiểm rồi gửi M2 = CMAC-AES-128(K2,Y). Sai mã làm hai kết quả khác nhau | Test CMAC độc lập theo RFC 4493, sai PIN thật với verifier từ OEM, thử lại sau reboot |
| Vượt giới hạn | Access ghi số lượt bắt đầu vào NVS trước khi gửi Y. Hết ba lượt, cần mã và verifier mới từ hãng | Đóng/mở cửa sổ, khởi động lại và cấp ticket mới đều có test |

Nội dung slide chưa đủ để dựng từng byte của transcript, cách định dạng đầu vào scrypt, lịch dẫn khóa và toàn bộ lớp thông điệp theo v4.1.0. R2 định nghĩa rõ các phần đó trong ceremonyContext, ceremonyKeys và wire.mjs; các vector RFC kiểm từng thành phần chứ chưa xác nhận liên thông CCC.
[RFC 4493 · AES-CMAC](https://www.rfc-editor.org/rfc/rfc4493)
