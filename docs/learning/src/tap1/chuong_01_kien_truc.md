# Chương 1: Kiến trúc tổng thể Smart Car Access và CCC Digital Key

:::objectives Chương 1
Sau khi hoàn thành chương này, bạn sẽ nắm vững và tự giải thích được:
1. Vì sao ngành ô tô phải dịch chuyển từ chìa cơ và chìa fob thụ động sang **Chìa khóa số (Digital Key)**, đặc biệt là cơ chế của tấn công **Replay** và tấn công **Relay** *(Bắt buộc hiểu)*.
2. Vai trò của **Car Connectivity Consortium (CCC)**, ba mục tiêu cốt lõi của CCC Digital Key và sự khác biệt giữa các phiên bản Release 2, Release 3 và Release 4 (v4.1.0) *(Bắt buộc hiểu)*.
3. Kiến trúc tổng thể, các bên tham gia, mô hình tin cậy (**Root of Trust**, chuỗi chứng chỉ) và **4 trạng thái của xe** theo bài giảng FORVIA HELLA *(Bắt buộc hiểu)*.
4. Kiến trúc phần cứng và phần mềm 4 thành phần của dự án **AutoKey Lite R2** với mô hình đèn LED, đồng thời phân biệt rành mạch ranh giới giữa tiêu chuẩn thương mại CCC, nội dung workshop HELLA và bản triển khai học tập R2 *(Bắt buộc hiểu)*.
:::

---

## 1.1. Bắt đầu từ câu hỏi dẫn đường trên mô hình LED [BẮT BUỘC HIỂU]

Trước khi bước vào các thuật ngữ chuyên ngành về ô tô, vô tuyến hay mật mã học, hãy bắt đầu bằng một tình huống trực quan nhất trong phòng thí nghiệm của nhóm.

:::led Câu hỏi dẫn đường: Chuyện gì thực sự xảy ra khi đèn LED bật sáng?
Hãy hình dung bạn đứng trước mô hình AutoKey Lite R2 đặt trên bàn thử: một bo mạch **ESP32-S3** đóng vai trò bộ điều khiển truy cập cửa (**Access ECU**), nối qua hai dây tín hiệu CAN tới một bo mạch **STM32F103C8T6 (Blue Pill)** đóng vai trò bộ điều khiển thân xe (**Body ECU**). Trên bo Blue Pill có một bóng đèn LED hàn sẵn ở chân `PC13` đang tắt — tượng trưng cho **cửa xe đang khóa**.

Bạn cầm điện thoại Android, bấm nút **"Mở khóa"** trên ứng dụng AutoKey Lite. Chưa đầy một giây sau, đèn LED `PC13` bật sáng — cửa xe mô hình đã mở.

Nếu chỉ dừng ở góc nhìn người dùng, mọi thứ trông giống như một bài tập Bluetooth bật/tắt đèn đơn giản. Nhưng với tư cách kỹ sư hệ thống nhúng và an ninh mạng ô tô, bạn phải trả lời được **4 câu hỏi cốt lõi**:
1. Làm sao bo **Access ECU** biết chắc yêu cầu đó đến từ đúng chiếc điện thoại của chủ xe (hoặc người bạn được cấp phép), chứ không phải một điện thoại lạ đang đứng cạnh mô hình?
2. Làm sao **điện thoại** biết chắc mình đang gửi yêu cầu cho đúng mô hình xe của mình, chứ không phải một thiết bị giả mạo đang câu mật khẩu?
3. Nếu ai đó thu âm lại sóng Bluetooth lúc đèn sáng rồi phát lại ngày mai, tại sao đèn LED **không bật**?
4. Khi đèn LED sáng rồi, làm sao **ứng dụng trên điện thoại** chắc chắn rằng bo Body ECU thực sự đã nhận lệnh và bật đèn (chứ không phải lệnh bị rơi dọc đường)?
:::

Toàn bộ ba tập giáo trình này được xây dựng để giúp bạn trả lời trọn vẹn bốn câu hỏi trên — từ nguyên lý nền tảng trong bài giảng của **FORVIA HELLA** cho đến từng dòng mã nguồn thực tế của **AutoKey Lite R2**.

---

## 1.2. Từ chìa khóa cơ đến Smart Car Access và bài toán an ninh [BẮT BUỘC HIỂU]

:::def Các thuật ngữ nền tảng trước khi đọc mục 1.2
- **Smart Car Access (SCA):** Hệ thống truy cập xe thông minh — tập hợp phần cứng, phần mềm và công nghệ vô tuyến giúp mở khóa, khóa cửa và khởi động xe an toàn bằng chìa điện tử hoặc điện thoại thông minh.
- **ECU (Electronic Control Unit):** Bộ điều khiển điện tử trên ô tô — thực chất là một máy tính nhúng chuyên dụng (vi điều khiển kèm giao tiếp mạng xe) phụ trách một chức năng cụ thể, ví dụ điều khiển cửa, động cơ hay túi khí.
- **Key Fob (Fob):** Chìa khóa điện tử cầm tay có mạch phát sóng vô tuyến (loại chìa bấm nút hoặc để trong túi đi tới mở cửa trên xe đời 2000–2020).
- **LF / RF UHF:** *Low Frequency* (tần số thấp, thường `125 kHz` để xe đánh thức fob ở cự ly gần) và *Radio Frequency Ultra High Frequency* (tần số siêu cao `315 MHz` hoặc `433 MHz` để fob phản hồi về xe).
- **ASPICE, FuSa (ISO 26262), Cybersecurity (ISO/SAE 21434 · UN R155):** Ba bộ chuẩn bắt buộc trong công nghiệp ô tô — lần lượt kiểm soát quy trình phát triển (*làm có đúng cách không?*), an toàn chức năng (*lỗi phần cứng/phần mềm có gây nguy hiểm cho người không?*) và an ninh mạng (*chống bị tấn công thế nào?*).
:::

### 1.2.1. Vì sao mở ô tô bằng điện thoại khó hơn nhiều so với khóa cửa nhà thông minh? [NÊN HIỂU]

Theo tài liệu hội thảo FORVIA HELLA *(Smart_Car_Access_Tai_lieu_day_du.pdf, tr. 5–6, 96)*, điện thoại thông minh, khóa cửa nhà thông minh và ô tô thông minh trông rất giống nhau ở bề mặt: cùng dùng NFC, BLE, UWB, cùng có chip bảo mật, ứng dụng di động và cập nhật phần mềm. Tuy nhiên, **ngưỡng kỹ thuật của ô tô khắc nghiệt hơn gấp nhiều lần**:

| Tiêu chí so sánh | Điện thoại / Nhà thông minh (IoT) | Ô tô thông minh (Automotive SCA) |
|---|---|---|
| **Vòng đời sản phẩm** | 2–5 năm | **15 năm trở lên** (bao gồm linh kiện thay thế và vá lỗi bảo mật) |
| **Môi trường làm việc** | Túi quần, phòng khách | **−40 °C đến +85 °C** (và khắc nghiệt hơn), rung xóc, nước, nhiễu điện từ |
| **Hậu quả khi xảy ra lỗi** | Khởi động lại ứng dụng | Có thể **gây nguy hiểm tính mạng** (tự mở cửa/khởi động ngoài ý muốn) hoặc khiến người lái kẹt giữa đường |
| **Phê duyệt trước khi bán** | Hãng tự quyết định | Phải đạt **phê duyệt kiểu loại (Type Approval)** theo luật định: **UN R155** (quản lý an ninh mạng), **UN R156** (cập nhật phần mềm) |
| **Ba trụ cột chuẩn hóa** | Tùy chọn | **ASPICE** (truy vết yêu cầu–thiết kế–code–test), **ISO 26262** (ASIL A–D), **ISO/SAE 21434** |

### 1.2.2. Bốn thế hệ chìa khóa xe và mối đe dọa Replay vs. Relay [BẮT BUỘC HIỂU]

Sự phát triển của khóa xe suốt hơn một thế kỷ đi theo một quy luật rõ ràng *(HELLA PDF, tr. 10–11, 96)*: **mỗi thế hệ mới bỏ đi một thao tác thủ công của người lái, nhưng lại mở ra bề mặt tấn công mới trên sóng vô tuyến**:

1. **Thế hệ 1 — Chìa khóa cơ (Mechanical Key, thập niên 1900s):** Dùng răng chìa vật lý tra vào ổ khóa. Không có vô tuyến; rủi ro nằm ở sao chép phôi chìa hoặc phá ổ khóa.
2. **Thế hệ 2 — Khóa thụ động không chạm dùng Fob (Passive Keyless Entry, từ ~2000):** Người lái chỉ cần mang fob trong túi, chạm tay nắm cửa. Xe phát sóng LF `125 kHz` để đánh thức fob, fob trả lời bằng mật mã qua sóng RF UHF `315/433 MHz`. Rất tiện lợi, nhưng để lộ hai lỗ hổng chí mạng: **Replay** (nếu mã cố định) và đặc biệt là **Relay Attack**.
3. **Thế hệ 3 — Chìa khóa số trên điện thoại (Digital Key, từ ~2020):** Điện thoại thông minh đóng vai trò chìa khóa, phối hợp ba công nghệ vô tuyến (**NFC**, **BLE**, **UWB**) cùng phần cứng bảo mật (**Secure Element**) và học máy hỗ trợ định vị. Đây là trọng tâm của tiêu chuẩn CCC Digital Key và dự án AutoKey Lite.
4. **Thế hệ 4 — Truy cập sinh trắc học (Biometric Access, tương lai):** Camera, UWB, V2X và AI nhận diện chủ xe kết hợp giám sát hành vi bất thường liên tục.

:::concept Tấn công Replay và Tấn công Relay (Relay Attack)
- **Là gì?**
  - **Replay Attack (Tấn công phát lại):** Kẻ tấn công nghe lén, ghi lại một thông điệp hợp lệ mà chìa khóa đã gửi cho xe (như câu chuyện *"Vừng ơi, mở ra!"* của Ali Baba trong *HELLA PDF, tr. 13*), rồi phát lại chính thông điệp đó vào lúc khác để lừa xe mở cửa.
  - **Relay Attack (Tấn công chuyển tiếp):** Hai kẻ tấn công dùng hai bộ thu phát vô tuyến nối với nhau theo **thời gian thực**. Kẻ thứ nhất đứng sát xe đang đỗ, kẻ thứ hai đứng gần chủ xe (ví dụ sát tường nhà hoặc trong quán cà phê). Tín hiệu hỏi (challenge) của xe được chuyển tức thời tới chìa khóa thật; câu trả lời hợp lệ của chìa khóa thật được chuyển ngược tức thời về xe *(HELLA PDF, tr. 12, 14, 97)*.
- **Tại sao cần phân biệt rõ hai khái niệm này?** Vì rất nhiều sinh viên nhầm lẫn rằng *"dùng mật mã mạnh là chống được mọi cuộc tấn công"*. Thực tế, **mật mã học chống được Replay** (nhờ số ngẫu nhiên dùng một lần — *nonce* — khiến mỗi lần trao đổi có chữ ký hoàn toàn khác nhau), nhưng **mật mã học đơn thuần KHÔNG chống được Relay**, vì trong tấn công Relay, kẻ trộm không giải mã và không sửa một bit nào — câu trả lời mà xe nhận được hoàn toàn do chìa khóa thật tạo ra!
- **Hoạt động như thế nào trong thực tế?** Thử nghiệm của tổ chức ADAC năm 2019 cho thấy **230 trên 237 mẫu xe keyless** bị mở khóa và khởi động bằng hộp relay; năm 2022, nhóm nghiên cứu **NCC Group** tiếp tục chứng minh điện thoại dùng **BLE làm chìa khóa thụ động (Tesla Model 3)** vẫn bị tấn công relay qua kênh chuyển tiếp có độ trễ chỉ ~8 ms *(HELLA PDF, tr. 12, 97)*.
- **Nằm ở đâu trong hệ thống?** Xảy ra trên tầng liên kết vô tuyến giữa **Chìa khóa/Điện thoại** và **Xe**.
- **Được đối phó khi nào?**
  - Chống **Replay**: Mọi lúc, trong mọi giao dịch BLE và NFC (thông qua challenge/nonce ngẫu nhiên, bộ đếm tăng dần `transaction_id`, `sequence`).
  - Chống **Relay**: Bắt buộc trong kịch bản **mở cửa thụ động (PEPS)** khi người lái không chủ động bấm xác nhận, bằng cách đo khoảng cách vật lý theo **Thời gian bay của sóng ánh sáng (Time of Flight — ToF)** qua UWB hoặc BLE Channel Sounding.
- **Áp dụng như thế nào trong AutoKey Lite R2?**
  - **Chống Replay được triển khai đầy đủ:** mọi giao dịch BLE/NFC đều có `random(16)` ở cả hai phía (`R2/core/wire.mjs` hàm `hello`, `R2/core/access.mjs` hàm `exchange` ở `OP.BEGIN`), lệnh CAN gắn `(access_boot_id, transaction_id)` tăng đơn điệu (`R2/access/main/bus.c`, `R2/body/logic.c`), lệnh OEM gắn `sequence` tăng liên tiếp (`R2/core/access.mjs` hàm `oemEvent`).
  - **Chống Relay trên mô hình R2:** Vì không dùng UWB do giới hạn chi phí, AutoKey Lite R2 **không triển khai PEPS thụ động tự mở khi lại gần**. Thay vào đó, R2 chọn hai cơ chế bảo vệ phù hợp mô hình học tập: (1) **RKE chủ động qua BLE** yêu cầu người dùng xác thực màn hình (`DigitalKey.approve` trong `R2/android/.../DigitalKey.java`) ngay trước khi ký từng lệnh, và (2) **chạm vật lý NFC ở cự ly vài centimet** (điện thoại đang mở khóa màn hình).
- **Nếu thiếu thành phần phòng vệ thì sao?** Thiếu chống Replay: kẻ nghe lén ghi gói tin mở LED một lần rồi bật LED lại bao nhiêu lần tùy thích. Thiếu chống Relay mà lại bật tự động mở khi thấy sóng BLE (hoặc dựa vào cường độ tín hiệu RSSI): kẻ trộm chỉ cần khuếch đại và chuyển tiếp sóng BLE từ xa để bật LED mà chủ xe không hề hay biết.
:::

<figure class="diagram">
<svg viewBox="0 0 760 250" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="arr-red" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#dc2626"/>
    </marker>
    <marker id="arr-blue" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#2563eb"/>
    </marker>
    <marker id="arr-green" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#15803d"/>
    </marker>
  </defs>

  <!-- Panel 1: Replay Attack -->
  <rect x="8" y="8" width="356" height="234" rx="8" fill="#fef2f2" stroke="#fca5a5" stroke-width="1.2"/>
  <rect x="8" y="8" width="356" height="28" rx="8" fill="#991b1b"/>
  <text x="186" y="26" text-anchor="middle" fill="#ffffff" font-size="11.5" font-weight="700">1. TẤN CÔNG REPLAY (PHÁT LẠI)</text>

  <rect x="24" y="52" width="90" height="44" rx="6" fill="#ffffff" stroke="#0f2942" stroke-width="1.2"/>
  <text x="69" y="71" text-anchor="middle" fill="#0f2942" font-size="10" font-weight="700">Chìa thật</text>
  <text x="69" y="86" text-anchor="middle" fill="#475569" font-size="8.5">(Lúc t = 1)</text>

  <rect x="258" y="52" width="90" height="44" rx="6" fill="#ffffff" stroke="#0f2942" stroke-width="1.2"/>
  <text x="303" y="71" text-anchor="middle" fill="#0f2942" font-size="10" font-weight="700">Xe / Access</text>
  <text x="303" y="86" text-anchor="middle" fill="#475569" font-size="8.5">LED cửa</text>

  <line x1="114" y1="68" x2="254" y2="68" stroke="#2563eb" stroke-width="1.5" marker-end="url(#arr-blue)"/>
  <text x="186" y="62" text-anchor="middle" fill="#1e40af" font-size="8.5" font-weight="600">Gói mở khóa cố định M</text>

  <rect x="130" y="114" width="112" height="42" rx="6" fill="#fee2e2" stroke="#dc2626" stroke-width="1.2"/>
  <text x="186" y="132" text-anchor="middle" fill="#991b1b" font-size="9.5" font-weight="700">Kẻ nghe lén</text>
  <text x="186" y="146" text-anchor="middle" fill="#7f1d1d" font-size="8">Ghi lại M, phát lại t = 2</text>

  <line x1="186" y1="70" x2="186" y2="110" stroke="#dc2626" stroke-width="1.2" stroke-dasharray="4,2" marker-end="url(#arr-red)"/>
  <path d="M 242 135 Q 303 135 303 100" fill="none" stroke="#dc2626" stroke-width="1.5" marker-end="url(#arr-red)"/>
  <text x="292" y="152" text-anchor="middle" fill="#991b1b" font-size="8" font-weight="600">Phát lại M</text>

  <rect x="22" y="172" width="328" height="58" rx="6" fill="#ecfdf5" stroke="#6ee7b7" stroke-width="1"/>
  <text x="32" y="189" fill="#065f46" font-size="9" font-weight="700">Cách chặn trong mật mã &amp; AutoKey Lite R2:</text>
  <text x="32" y="204" fill="#1e293b" font-size="8.4">• Mỗi giao dịch sinh nonce ngẫu nhiên 16 byte ở cả 2 phía.</text>
  <text x="32" y="219" fill="#1e293b" font-size="8.4">• Gói M cũ mang nonce cũ → chữ ký sai với thử thách mới → Từ chối.</text>

  <!-- Panel 2: Relay Attack -->
  <rect x="380" y="8" width="372" height="234" rx="8" fill="#fff7ed" stroke="#fdba74" stroke-width="1.2"/>
  <rect x="380" y="8" width="372" height="28" rx="8" fill="#c2410c"/>
  <text x="566" y="26" text-anchor="middle" fill="#ffffff" font-size="11.5" font-weight="700">2. TẤN CÔNG RELAY (CHUYỂN TIẾP THỜI GIAN THỰC)</text>

  <rect x="394" y="54" width="76" height="44" rx="6" fill="#ffffff" stroke="#0f2942" stroke-width="1.2"/>
  <text x="432" y="72" text-anchor="middle" fill="#0f2942" font-size="9.5" font-weight="700">Chìa thật</text>
  <text x="432" y="86" text-anchor="middle" fill="#475569" font-size="8">(Trong nhà)</text>

  <rect x="488" y="54" width="66" height="44" rx="6" fill="#ffedd5" stroke="#ea580c" stroke-width="1.2"/>
  <text x="521" y="72" text-anchor="middle" fill="#9a3412" font-size="9" font-weight="700">Relay A</text>
  <text x="521" y="86" text-anchor="middle" fill="#9a3412" font-size="7.8">Kẻ trộm 2</text>

  <rect x="578" y="54" width="66" height="44" rx="6" fill="#ffedd5" stroke="#ea580c" stroke-width="1.2"/>
  <text x="611" y="72" text-anchor="middle" fill="#9a3412" font-size="9" font-weight="700">Relay B</text>
  <text x="611" y="86" text-anchor="middle" fill="#9a3412" font-size="7.8">Kẻ trộm 1</text>

  <rect x="662" y="54" width="76" height="44" rx="6" fill="#ffffff" stroke="#0f2942" stroke-width="1.2"/>
  <text x="700" y="72" text-anchor="middle" fill="#0f2942" font-size="9.5" font-weight="700">Xe đỗ</text>
  <text x="700" y="86" text-anchor="middle" fill="#475569" font-size="8">(Bãi đỗ xe)</text>

  <!-- Challenge right to left -->
  <line x1="662" y1="66" x2="646" y2="66" stroke="#2563eb" stroke-width="1.4" marker-end="url(#arr-blue)"/>
  <line x1="578" y1="66" x2="556" y2="66" stroke="#dc2626" stroke-width="1.6" stroke-dasharray="3,2" marker-end="url(#arr-red)"/>
  <line x1="488" y1="66" x2="472" y2="66" stroke="#2563eb" stroke-width="1.4" marker-end="url(#arr-blue)"/>
  <text x="566" y="48" text-anchor="middle" fill="#1e40af" font-size="8">Challenge mới (từ xe → chìa thật)</text>

  <!-- Signed response left to right -->
  <line x1="470" y1="86" x2="486" y2="86" stroke="#15803d" stroke-width="1.4" marker-end="url(#arr-green)"/>
  <line x1="554" y1="86" x2="576" y2="86" stroke="#dc2626" stroke-width="1.6" stroke-dasharray="3,2" marker-end="url(#arr-red)"/>
  <line x1="644" y1="86" x2="660" y2="86" stroke="#15803d" stroke-width="1.4" marker-end="url(#arr-green)"/>
  <text x="566" y="114" text-anchor="middle" fill="#9a3412" font-size="8.2" font-weight="600">Chữ ký hợp lệ 100% — nhưng thêm trễ truyền dẫn Δt!</text>

  <rect x="394" y="128" width="344" height="102" rx="6" fill="#ecfdf5" stroke="#6ee7b7" stroke-width="1"/>
  <text x="404" y="145" fill="#065f46" font-size="9" font-weight="700">Tại sao mật mã không chặn được &amp; Giải pháp:</text>
  <text x="404" y="160" fill="#1e293b" font-size="8.3">• Câu trả lời là THẬT và MỚI, cường độ RSSI có thể khuếch đại giả.</text>
  <text x="404" y="175" fill="#1e293b" font-size="8.3">• Chuẩn CCC chặn Relay bằng đo thời gian bay ToF (UWB): tốc độ ánh</text>
  <text x="404" y="189" fill="#1e293b" font-size="8.3">  sáng ≈ 30 cm/ns; mọi mạch relay chỉ làm sóng đến MUỘN hơn.</text>
  <text x="404" y="204" fill="#0f2942" font-size="8.3" font-weight="600">• Mô hình R2: Không bật PEPS tự mở; yêu cầu xác thực màn hình</text>
  <text x="404" y="218" fill="#0f2942" font-size="8.3" font-weight="600">  khi bấm BLE RKE hoặc chạm NFC vật lý ≤ 4 cm.</text>
</svg>
<figcaption>Hình 1.1: Phân biệt tấn công Replay và tấn công Relay cùng cơ chế phòng vệ (tham chiếu HELLA PDF tr. 12–15).</figcaption>
</figure>

---

## 1.3. Tiêu chuẩn CCC Digital Key [BẮT BUỘC HIỂU]

:::def Giải thích thuật ngữ về tiêu chuẩn CCC
- **CCC (Car Connectivity Consortium):** Liên minh toàn cầu quy tụ các hãng xe (BMW, Mercedes, Hyundai, Ford...), các hãng điện thoại/hệ điều hành (Apple, Google, Samsung...) và các nhà cung cấp hệ thống Tier-1 như **FORVIA HELLA** nhằm xây dựng tiêu chuẩn mở cho kết nối xe và smartphone *(HELLA PDF, tr. 17, 78)*.
- **CCC-TS-101 Digital Key:** Bộ đặc tả kỹ thuật chuẩn hóa toàn bộ giao diện lưu trữ, xác thực, sử dụng, chia sẻ và thu hồi chìa khóa số. Phiên bản tham chiếu của khóa học HELLA là **Release 4 · v4.1.0 (2025)**.
- **Offline by design (Thiết kế hoạt động ngoại tuyến):** Nguyên tắc bắt buộc rằng các thao tác hằng ngày (khóa, mở khóa, khởi động động cơ) diễn ra trực tiếp giữa điện thoại và xe, **không bao giờ chờ máy chủ cloud/Internet** — nhờ vậy chìa khóa vẫn hoạt động bình thường dưới hầm gửi xe mất sóng *(HELLA PDF, tr. 18, 20)*.
:::

:::concept Tiêu chuẩn CCC Digital Key
- **Là gì?** Bộ chuẩn giao thức chung giúp điện thoại của bất kỳ hãng nào (tuân thủ CCC) có thể làm chìa khóa cho ô tô của bất kỳ hãng xe nào (tuân thủ CCC), không bị khóa cứng vào một hệ sinh thái đóng.
- **Tại sao nó cần thiết?** Nếu mỗi hãng xe tự thiết kế giao thức riêng và tự chạy ứng dụng riêng trên điện thoại, người dùng sẽ không thể lưu nhiều chìa khóa xe trong một khu vực bảo mật chung của hệ điều hành (Wallet/Secure Element), không thể chia sẻ chìa khóa giữa iPhone và Android, và cũng không có chuẩn chung để chống relay.
- **Tiến hóa theo từng Release như thế nào?** Theo nguyên tắc *"Each release adds, none takes away"* — bản sau bổ sung năng lực mà vẫn tương thích ngược *(HELLA PDF, tr. 17, 97)*:
  - **Release 2 (2020):** Chìa khóa **NFC** chạm để mở/khởi động, Owner Pairing, chia sẻ khóa cơ bản.
  - **Release 3 (2021–2023):** Bổ sung **BLE + UWB** cho mở cửa và khởi động rảnh tay (**PEPS**), điện thoại vẫn ở trong túi.
  - **Release 4 (2025 · v4.1.0):** Bổ sung chìa khóa cho **đội xe (Fleet)** và dịch vụ (thuê xe, valet), **chia sẻ lại nhiều cấp theo chuỗi**, và **Bluetooth Channel Sounding (BTCS)**.
- **Cấu trúc 6 nhóm chương của đặc tả CCC v4.1.0** *(HELLA PDF, tr. 19, 98)*:
  1. `§1–2` *The system*: Kiến trúc, vai trò, 4 trạng thái xe, quản lý phiên bản.
  2. `§3, 5–6, 18` *Getting a key*: NFC, Owner Pairing, SPAKE2+ (`§18.1`), mật khẩu 8 chữ số (`§6.2`).
  3. `§7–10` *Using a key*: Standard Transaction, Fast Transaction, Check Presence, xác thực người dùng.
  4. `§11–13, 17` *Sharing and retiring*: Chia sẻ Friend/Fleet, chấm dứt/thu hồi (`§13.6`), API giữa các server.
  5. `§14–16` *Security building blocks*: Khóa xác thực, khóa bảo vệ quyền riêng tư, Digital Key Applet trong SE, chứng chỉ.
  6. `§19–22` *The radios*: Bluetooth LE (`§19`, gồm BTCS `§19.9`) và UWB (`§20–22`).
- **Ba mục tiêu thiết kế cốt lõi** *(HELLA PDF, tr. 18)*:
  1. **An toàn và riêng tư tối thiểu ngang bằng chìa khóa kim loại:** chống nghe lén/theo dõi, khóa riêng không rời Secure Element.
  2. **Chủ xe nắm quyền kiểm soát:** mọi sự tin cậy bắt đầu từ Owner Pairing; chủ xe quyết định chia sẻ và thu hồi.
  3. **Hoạt động mọi nơi, kể cả ngoại tuyến:** nhiều chìa của nhiều hãng trên cùng một điện thoại; mở khóa/khởi động không cần mạng.
- **Áp dụng như thế nào trong AutoKey Lite R2?** R2 bám sát mô hình vòng đời 5 giai đoạn (**Pair → Connect → Use → Share → Retire**) và các nguyên lý bảo mật cốt lõi của bài giảng HELLA (mật khẩu 8 chữ số, SPAKE2+ với scrypt & AES-CMAC, GATT + L2CAP CoC, NFC Standard Transaction AUTH0/AUTH1/EXCHANGE, chữ ký ECDSA P-256, hoạt động offline khi sử dụng). Tuy nhiên, **R2 là mô hình học tập tự định nghĩa khung byte riêng (profile lab)**, không phải sản phẩm đã chứng nhận CCC.
- **Nếu thiếu chuẩn hóa chung thì sao?** Điện thoại Android của bạn sẽ không thể giao tiếp với xe của hãng khác nếu thiếu định dạng chứng chỉ, dịch vụ GATT, SPSM, AID và định dạng thông điệp thống nhất.
:::

---

## 1.4. Các thành phần, vai trò và kiến trúc tổng thể hệ thống [BẮT BUỘC HIỂU]

### 1.4.1. Kiến trúc hệ thống CCC Digital Key thương mại [NÊN HIỂU]

Theo slide *"Kiến trúc hệ thống Digital Key"* *(HELLA PDF, tr. 20, 98)*, một hệ thống thương mại đầy đủ có hai tầng tách biệt rõ ràng:

1. **Tầng Backend (chỉ dùng khi cấp phát, chia sẻ, theo dõi, thu hồi — KHÔNG tham gia mở cửa hằng ngày):**
   - **Car OEM Backend (Máy chủ hãng xe):** Gắn xe với tài khoản chủ xe, sinh mật khẩu pairing 8 chữ số + verifier, theo dõi trạng thái chìa khóa (*Key Tracking Server*), phát lệnh thu hồi.
   - **Phone OEM Backend (Máy chủ hãng điện thoại — Apple/Google/Samsung):** Chuyển tiếp lời mời chia sẻ liên hãng (Relay Server), quản lý chứng thư thiết bị, hỗ trợ xóa khóa từ xa khi mất điện thoại (*Remote Wipe*).
   - **Service Platforms (Nền tảng dịch vụ/đội xe — từ Release 4):** Phục vụ thuê xe tự lái, car-sharing, dịch vụ bảo dưỡng.
2. **Tầng Giao tiếp trực tiếp Offline (Chìa khóa ↔ Xe):**
   - **Phía thiết bị chìa khóa:** Có thể là **Smartphone** (đủ 3 sóng NFC + BLE + UWB), **Key Fob** (NFC + BLE + UWB) hoặc **Smart Card** (chỉ NFC). Bên trong có **Secure Element (SE)** lưu khóa.
   - **Phía ô tô:** Bao gồm **Door NFC** (đầu đọc ngoài tay nắm cửa), **In-car NFC** (khay sạc trong cabin để ghép đôi và khởi động dự phòng), **BLE module**, mạng lưới **UWB anchors** + **Ranging MCU** (đo khoảng cách ±10 cm), **Gateway / Access ECU** (xử lý xác thực, quyền truy cập) nối với mạng nội bộ xe (CAN/Ethernet) và **Body ECU** (chốt cửa, đèn, khóa động cơ).

### 1.4.2. Kiến trúc 4 thành phần thực tế của AutoKey Lite R2 [BẮT BUỘC HIỂU]

Dự án **AutoKey Lite R2** ánh xạ trực tiếp kiến trúc công nghiệp trên xuống một mô hình phần cứng học tập gọn nhẹ, có thể tự kiểm chứng từng gói tin trên bàn thử và bằng bộ kiểm thử tự động trên máy tính *(README.md; docs/KIEM_CHUNG_R2.md)*:

| Thành phần trong R2 | Phần cứng / Môi trường | Mã nguồn chính | Vai trò & Bằng chứng tin cậy |
|---|---|---|---|
| **1. Điện thoại Owner / Friend** | Smartphone Android (API ≥ 29 / Android 10+) chạy Capacitor + Web UI + Native Java | `R2/mobile/`, `R2/core/phone.mjs`, `R2/android/.../r2/*.java` | Lưu khóa riêng P-256 trong `AndroidKeyStore`, gửi yêu cầu qua BLE (GATT + L2CAP CoC) hoặc NFC (HCE ISO-DEP), xác minh chữ ký của xe và ký hành động vừa chọn. |
| **2. Access ECU** | Bo **ESP32-S3 N16R8** (chạy ESP-IDF 5.5.1, NimBLE, TWAI CAN, UART PN532, LCD ST7735, nút nhấn GPIO4, máy ảo QuickJS-NG) | `R2/access/main/*.c`, `R2/access/engine.mjs`, `R2/core/access.mjs`, `R2/core/nfc.mjs` | **Bộ não quyết định quyền truy cập.** Lưu khóa riêng xe, khóa công khai Owner, danh sách thu hồi trong NVS (`akl_r2`). Kiểm tra xác thực, quyền, thời hạn; gửi lệnh CAN cho Body ECU; ký biên nhận kết quả trả điện thoại. |
| **3. Body ECU** | Bo **STM32F103C8T6 (Blue Pill)** (Cortex-M3, thạch anh 8 MHz, CAN1 trên PB8/PB9, LED cửa trên **PC13 mức thấp**, UART log PA9) | `R2/body/logic.c`, `R2/body/logic.h`, `R2/body/bluepill.c` | **Cơ cấu chấp hành và xác nhận trạng thái vật lý.** Chỉ nhận lệnh CAN `0x100` khi liên kết heartbeat hợp lệ và số giao dịch tăng dần; điều khiển bật/tắt **LED `PC13`**; trả khung phản hồi `0x101` chứa mã kết quả và trạng thái đèn. |
| **4. Dịch vụ OEM cục bộ** | Máy tính Windows chạy Node.js HTTP server (`127.0.0.1:8787/v1`) + CSDL `SQLite` (`issuer.sqlite`), nối điện thoại qua `adb reverse` | `R2/oem/server.mjs`, `R2/oem/prepare.ps1` | Đóng vai Car OEM Backend + Relay Server thu gọn: quản lý tài khoản, gắn xe với chủ xe, sinh phiếu factory `factory.bin` (24 KiB chứa `salt, w0, L, issuer`), cấp mã 8 số, ký biên nhận tracking, chuyển tiếp chia sẻ Friend và xếp hàng lệnh thu hồi. |

<figure class="diagram">
<svg viewBox="0 0 760 320" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="a-navy" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/>
    </marker>
    <marker id="a-blue" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#2563eb"/>
    </marker>
    <marker id="a-gold" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#d97706"/>
    </marker>
    <marker id="a-teal" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0d9488"/>
    </marker>
  </defs>

  <!-- Background Regions -->
  <rect x="8" y="8" width="744" height="86" rx="8" fill="#f8fafc" stroke="#94a3b8" stroke-dasharray="5,3"/>
  <text x="20" y="24" fill="#475569" font-size="9" font-weight="700">TẦNG BACKEND / HÃNG (CHỈ DÙNG KHI PAIR, TRACKING, SHARE, RETIRE — KHÔNG DÙNG KHI MỞ CỬA THƯỜNG)</text>

  <rect x="8" y="106" width="744" height="206" rx="8" fill="#f0f9ff" stroke="#7dd3fc"/>
  <text x="20" y="122" fill="#0369a1" font-size="9" font-weight="700">TẦNG GIAO TIẾP TRỰC TIẾP OFFLINE TRÊN BÀN THỬ AUTOKEY LITE R2</text>

  <!-- OEM Server Box -->
  <rect x="205" y="34" width="350" height="50" rx="6" fill="#eef2ff" stroke="#4f46e5" stroke-width="1.4"/>
  <text x="380" y="53" text-anchor="middle" fill="#312e81" font-size="10.5" font-weight="700">Dịch vụ OEM cục bộ trên PC (R2/oem/server.mjs)</text>
  <text x="380" y="68" text-anchor="middle" fill="#4338ca" font-size="8.4">HTTP 127.0.0.1:8787/v1 · SQLite issuer.sqlite · Tài khoản · Verifier · Relay · Hàng đợi thu hồi</text>

  <!-- Phone Box -->
  <rect x="22" y="142" width="188" height="154" rx="7" fill="#ffffff" stroke="#0f2942" stroke-width="1.5"/>
  <rect x="22" y="142" width="188" height="26" rx="7" fill="#0f2942"/>
  <text x="116" y="159" text-anchor="middle" fill="#ffffff" font-size="10" font-weight="700">Điện thoại Owner / Friend</text>
  <text x="32" y="184" fill="#1e293b" font-size="8.4">• UI Web (mobile/ui.mjs)</text>
  <text x="32" y="199" fill="#1e293b" font-size="8.4">• Lõi ký lệnh (core/phone.mjs)</text>
  <text x="32" y="214" fill="#1e293b" font-size="8.4">• BLE GATT + L2CAP CoC</text>
  <text x="32" y="229" fill="#1e293b" font-size="8.4">  (CocTransport.java)</text>
  <text x="32" y="244" fill="#1e293b" font-size="8.4">• NFC HCE (OwnerCard.java,</text>
  <text x="32" y="258" fill="#1e293b" font-size="8.4">  CardProtocol.java)</text>
  <rect x="32" y="267" width="168" height="21" rx="4" fill="#fee2e2" stroke="#dc2626"/>
  <text x="116" y="281" text-anchor="middle" fill="#991b1b" font-size="8.2" font-weight="700">AndroidKeyStore (P-256)</text>

  <!-- Access ECU Box -->
  <rect x="292" y="142" width="212" height="154" rx="7" fill="#ffffff" stroke="#0d9488" stroke-width="1.5"/>
  <rect x="292" y="142" width="212" height="26" rx="7" fill="#0d7377"/>
  <text x="398" y="159" text-anchor="middle" fill="#ffffff" font-size="10" font-weight="700">Access ECU (ESP32-S3 N16R8)</text>
  <text x="302" y="184" fill="#1e293b" font-size="8.4">• NimBLE CoC Server (radio.c)</text>
  <text x="302" y="199" fill="#1e293b" font-size="8.4">• PN532 UART HSU + Reader</text>
  <text x="302" y="213" fill="#1e293b" font-size="8.4">  (pn532.c, reader.c · GPIO15/16)</text>
  <text x="302" y="228" fill="#1e293b" font-size="8.4">• QuickJS-NG + core/access.mjs</text>
  <text x="302" y="243" fill="#1e293b" font-size="8.4">• LCD ST7735 + Nút GPIO4 (board.c)</text>
  <text x="302" y="258" fill="#1e293b" font-size="8.4">• TWAI CAN 500 kbps (bus.c · 17/18)</text>
  <rect x="302" y="267" width="192" height="21" rx="4" fill="#fef3c7" stroke="#d97706"/>
  <text x="398" y="281" text-anchor="middle" fill="#92400e" font-size="8.1" font-weight="700">NVS: akl_r2 (state3) &amp; akl_oem (ticket)</text>

  <!-- Body ECU Box -->
  <rect x="576" y="142" width="164" height="154" rx="7" fill="#ffffff" stroke="#15803d" stroke-width="1.5"/>
  <rect x="576" y="142" width="164" height="26" rx="7" fill="#15803d"/>
  <text x="658" y="159" text-anchor="middle" fill="#ffffff" font-size="10" font-weight="700">Body ECU (Blue Pill)</text>
  <text x="586" y="184" fill="#1e293b" font-size="8.4">• STM32F103C8T6 (8 MHz)</text>
  <text x="586" y="199" fill="#1e293b" font-size="8.4">• CAN1 PB8/PB9 + 120 Ω</text>
  <text x="586" y="214" fill="#1e293b" font-size="8.4">• logic.c: body_receive()</text>
  <text x="586" y="229" fill="#1e293b" font-size="8.4">• Flash cuối: boot counter</text>
  <text x="586" y="244" fill="#1e293b" font-size="8.4">• UART PA9 (115200 log)</text>
  <rect x="586" y="258" width="144" height="30" rx="5" fill="#dcfce7" stroke="#16a34a" stroke-width="1.2"/>
  <circle cx="604" cy="273" r="6" fill="#22c55e" stroke="#14532d"/>
  <text x="668" y="271" text-anchor="middle" fill="#14532d" font-size="8.5" font-weight="700">LED cửa PC13</text>
  <text x="668" y="282" text-anchor="middle" fill="#166534" font-size="7.6">(Mức thấp: bật = mở)</text>

  <!-- Arrows OEM <-> Phone & OEM -> Access -->
  <path d="M 205 62 L 116 62 L 116 138" fill="none" stroke="#4f46e5" stroke-width="1.5" marker-end="url(#a-navy)" marker-start="url(#a-navy)"/>
  <text x="110" y="54" text-anchor="middle" fill="#3730a3" font-size="8" font-weight="600">HTTP qua adb reverse</text>
  <text x="60" y="99" text-anchor="middle" fill="#3730a3" font-size="7.6">PIN · Track · Share · Loss</text>

  <path d="M 398 84 L 398 138" fill="none" stroke="#4f46e5" stroke-width="1.5" stroke-dasharray="4,2" marker-end="url(#a-navy)"/>
  <text x="480" y="100" text-anchor="middle" fill="#3730a3" font-size="7.8" font-weight="600">prepare.ps1 → nạp factory.bin (0x530000)</text>

  <!-- Phone <-> Access BLE & NFC -->
  <line x1="212" y1="194" x2="288" y2="194" stroke="#2563eb" stroke-width="1.8" marker-end="url(#a-blue)" marker-start="url(#a-blue)"/>
  <text x="250" y="186" text-anchor="middle" fill="#1d4ed8" font-size="8.4" font-weight="700">BLE CoC</text>
  <text x="250" y="206" text-anchor="middle" fill="#3b82f6" font-size="7.5">Bấm nút RKE</text>

  <line x1="212" y1="242" x2="288" y2="242" stroke="#d97706" stroke-width="1.8" marker-end="url(#a-gold)" marker-start="url(#a-gold)"/>
  <text x="250" y="234" text-anchor="middle" fill="#b45309" font-size="8.4" font-weight="700">NFC HCE</text>
  <text x="250" y="254" text-anchor="middle" fill="#d97706" font-size="7.5">Chạm PN532</text>

  <!-- Access <-> Body CAN -->
  <line x1="506" y1="205" x2="572" y2="205" stroke="#0d9488" stroke-width="1.8" marker-end="url(#a-teal)"/>
  <text x="540" y="197" text-anchor="middle" fill="#0f766e" font-size="8" font-weight="700">CAN 0x100</text>
  <text x="540" y="216" text-anchor="middle" fill="#0f766e" font-size="7.2">Lệnh + HB 0x181</text>

  <line x1="572" y1="244" x2="506" y2="244" stroke="#15803d" stroke-width="1.8" marker-end="url(#a-teal)"/>
  <text x="540" y="236" text-anchor="middle" fill="#166534" font-size="8" font-weight="700">CAN 0x101</text>
  <text x="540" y="256" text-anchor="middle" fill="#166534" font-size="7.2">Kết quả + HB 0x180</text>
</svg>
<figcaption>Hình 1.2: Kiến trúc 4 thành phần thực tế của hệ thống AutoKey Lite R2 với mô hình LED (đối chiếu HELLA PDF tr. 20 và README.md).</figcaption>
</figure>

---

## 1.5. Mô hình tin cậy, Root of Trust và 4 trạng thái xe [BẮT BUỘC HIỂU]

### 1.5.1. Secure Element, Applet và Chuỗi chứng chỉ theo chuẩn CCC [BẮT BUỘC HIỂU]

:::def Giải thích thuật ngữ về mô hình tin cậy
- **Root of Trust (Gốc tin cậy):** Thành phần nền tảng nhất mà mọi thành phần khác trong hệ thống buộc phải tin tưởng tuyệt đối, vì nó được bảo vệ bằng phần cứng chuyên dụng chống đọc trộm và chống sửa đổi.
- **Secure Element (SE):** Một vi mạch bảo mật vật lý độc lập (giống chip trên thẻ ngân hàng EMV) đặt trong điện thoại hoặc xe, có bộ nhớ và bộ xử lý mật mã tách biệt hoàn toàn với hệ điều hành chính *(HELLA PDF, tr. 21, 98)*.
- **Digital Key Applet:** Chương trình nhỏ chạy *bên trong* Secure Element; là thành phần duy nhất được phép chạm tới khóa riêng của chìa khóa số *(HELLA PDF, tr. 22)*.
- **Instance CA (Instance Certificate Authority):** Cơ quan cấp chứng chỉ thu nhỏ nằm ngay trong applet (mỗi hãng xe một Instance CA), giúp điện thoại tự ký chứng chỉ cho chìa khóa nó tạo ra để xe có thể xác minh **ngoại tuyến** *(HELLA PDF, tr. 22–23)*.
- **Attestation (Chứng thực / Giấy bảo lãnh có chữ ký):** Bản ghi chứa khóa công khai của người bạn, quyền truy cập và thời hạn hiệu lực, được **chủ xe ký số** để chứng minh trước xe rằng người bạn này được phép dùng xe *(HELLA PDF, tr. 23, 56)*.
:::

:::concept Mô hình tin cậy (Trust Model) và Chuỗi tin cậy (Chain of Trust)
- **Là gì?** Là quy tắc toán học trả lời câu hỏi *"Ai có quyền tin ai, và dựa trên bằng chứng nào?"*. Trong Digital Key, xe không tin vào "lời nói suông" hay địa chỉ MAC Bluetooth; xe chỉ tin khi **lần theo chuỗi chữ ký mật mã về đúng một khóa gốc đã tin cậy**.
- **Tại sao nó cần thiết?** Hệ điều hành điện thoại có thể bị cài phần mềm độc hại, đường truyền BLE/NFC có thể bị nghe lén hoặc giả mạo, và xe thường đỗ ở nơi không có Internet. Nếu khóa bí mật nằm ở file thường trong app hoặc xe chỉ tin vào tên thiết bị, kẻ tấn công chỉ cần sao chép file là có thể nhân bản chìa khóa.
- **Hoạt động như thế nào trong CCC?** *(HELLA PDF, tr. 21–23)*
  1. **Trong điện thoại:** Ứng dụng hãng xe hoặc ứng dụng Ví (*Wallet*) **không bao giờ đọc được khóa riêng**. Ứng dụng chỉ gửi yêu cầu qua *Digital Key Framework* của hệ điều hành xuống *Digital Key Applet* trong **Secure Element**. SE vừa chống can thiệp vật lý (*tamper-resistant*), vừa cô lập (*isolated*), vừa bảo đảm toàn vẹn (*integrity*) và giữ bí mật (*confidentiality*).
  2. **Chuỗi chứng chỉ khi chia sẻ:** `Instance CA` ký *Chứng chỉ Digital Key* (gắn định danh xe, khóa công khai thiết bị, quy tắc). Khi chủ xe chia sẻ cho bạn bè, chủ xe ký bản *Attestation* chứa khóa công khai bạn bè, phạm vi quyền và thời hạn. Khi bạn bè đến xe ngoại tuyến, xe kiểm tra chữ ký của chủ xe bằng `Owner public key` mà xe đã ghim từ bước Owner Pairing — chỉ cần tin mắt xích gốc là kiểm chứng được toàn bộ chuỗi.
- **Nằm ở đâu trong hệ thống?** Phân tán ở hai đầu: khóa riêng nằm trong phần cứng bảo mật của từng thiết bị; khóa công khai tin cậy được "ghim" (pinning) ở đối tác (xe ghim khóa công khai hãng + khóa công khai Owner; điện thoại ghim khóa công khai xe).
- **Được sử dụng khi nào?** Ngay từ bước nạp phiếu xưởng (xe tin khóa công khai hãng `factory.issuer`), sang bước Pair (xe ghim `state.owner`, điện thoại ghim `owner` là khóa công khai xe), rồi trong mọi lần Use, Share và Retire.
- **Áp dụng như thế nào trong AutoKey Lite R2?**
  - **Phía điện thoại:** Vì ứng dụng học tập APK không có quyền quản trị applet trong chip eSE của hãng điện thoại *(docs/KIEM_CHUNG_R2.md)*, R2 dùng **Android Keystore** (`R2/android/.../Keys.java`, alias `akl2.device.p256`), ưu tiên **StrongBox** nếu thiết bị hỗ trợ rồi lùi về **TEE / hardware / software** tùy thiết bị, đảm bảo khóa riêng không xuất ra khỏi Keystore qua API (`getEncoded() == null`, đã kiểm trong `R2Instrumentation.java`). Khóa công khai xe và grant Friend lưu trong `SharedPreferences("r2", MODE_PRIVATE)`.
  - **Phía Access ECU:** Lưu khóa riêng xe (`state.key`), khóa công khai Owner (`state.owner`), danh sách thu hồi (`state.revoked`), sàn thời gian (`state.floor`) trong phân vùng NVS `akl_r2/access` (`state3`). Khóa công khai hãng (`factory.issuer`) và verifier SPAKE2+ nằm trong phân vùng chỉ đọc riêng `akl_oem/factory` (`0x530000`).
  - **Phía OEM Server:** Lưu khóa riêng ký của hãng (`car.issuer`) trong `issuer.sqlite` trên PC — khóa này **không bao giờ** đưa vào điện thoại hay ECU!
- **Nếu thiếu mô hình tin cậy (ví dụ lưu khóa riêng ở file JSON thường hoặc không ghim khóa công khai xe)?** Kẻ tấn công sao chép được khóa riêng là nhân bản vô hạn chìa khóa. Nếu điện thoại không ghim khóa công khai xe, một thiết bị ESP32 giả mạo có thể đóng vai Access ECU để lừa điện thoại ký yêu cầu hoặc thu thập thông tin.
:::

<figure class="diagram">
<svg viewBox="0 0 760 218" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="t-arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/>
    </marker>
    <marker id="t-ind" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#4f46e5"/>
    </marker>
  </defs>

  <!-- Top Row: CCC Chain of Trust -->
  <rect x="8" y="8" width="744" height="94" rx="7" fill="#eef2ff" stroke="#c7d2fe"/>
  <text x="20" y="25" fill="#312e81" font-size="9.2" font-weight="700">A. CHUỖI TIN CẬY TRONG CHUẨN CCC DIGITAL KEY (HELLA PDF TR. 21–23)</text>

  <rect x="20" y="36" width="150" height="54" rx="6" fill="#ffffff" stroke="#4f46e5" stroke-width="1.3"/>
  <text x="95" y="53" text-anchor="middle" fill="#312e81" font-size="9" font-weight="700">Secure Element (SE)</text>
  <text x="95" y="67" text-anchor="middle" fill="#4338ca" font-size="8">Root of Trust + Applet</text>
  <text x="95" y="80" text-anchor="middle" fill="#64748b" font-size="7.6">Chứa Instance CA riêng</text>

  <line x1="170" y1="63" x2="206" y2="63" stroke="#4f46e5" stroke-width="1.5" marker-end="url(#t-ind)"/>
  <text x="188" y="57" text-anchor="middle" fill="#4338ca" font-size="7.5" font-weight="700">ký</text>

  <rect x="210" y="36" width="160" height="54" rx="6" fill="#ffffff" stroke="#4f46e5" stroke-width="1.3"/>
  <text x="290" y="53" text-anchor="middle" fill="#312e81" font-size="9" font-weight="700">Chứng chỉ Digital Key</text>
  <text x="290" y="67" text-anchor="middle" fill="#4338ca" font-size="8">ID xe, slot, PubKey thiết bị</text>
  <text x="290" y="80" text-anchor="middle" fill="#64748b" font-size="7.6">Kiểm tra được khi offline</text>

  <line x1="370" y1="63" x2="408" y2="63" stroke="#4f46e5" stroke-width="1.5" marker-end="url(#t-ind)"/>
  <text x="389" y="57" text-anchor="middle" fill="#4338ca" font-size="7.5" font-weight="700">chia sẻ</text>

  <rect x="412" y="36" width="164" height="54" rx="6" fill="#ffffff" stroke="#4f46e5" stroke-width="1.3"/>
  <text x="494" y="53" text-anchor="middle" fill="#312e81" font-size="9" font-weight="700">Attestation (Bạn bè)</text>
  <text x="494" y="67" text-anchor="middle" fill="#4338ca" font-size="8">PubKey bạn, profile, hạn dùng</text>
  <text x="494" y="80" text-anchor="middle" fill="#64748b" font-size="7.6">Do Owner Private Key ký</text>

  <line x1="576" y1="63" x2="610" y2="63" stroke="#4f46e5" stroke-width="1.5" marker-end="url(#t-ind)"/>

  <rect x="614" y="36" width="126" height="54" rx="6" fill="#312e81" stroke="#312e81"/>
  <text x="677" y="54" text-anchor="middle" fill="#ffffff" font-size="9" font-weight="700">Xe xác minh</text>
  <text x="677" y="68" text-anchor="middle" fill="#c7d2fe" font-size="7.8">Lần chuỗi về khóa gốc</text>
  <text x="677" y="81" text-anchor="middle" fill="#c7d2fe" font-size="7.8">đã tin → Mở cửa</text>

  <!-- Bottom Row: AutoKey Lite R2 Trust Model -->
  <rect x="8" y="112" width="744" height="98" rx="7" fill="#ecfdf5" stroke="#a7f3d0"/>
  <text x="20" y="129" fill="#065f46" font-size="9.2" font-weight="700">B. MÔ HÌNH TIN CẬY THỰC TẾ TRONG AUTOKEY LITE R2 (KHÔNG CÓ CHUỖI CHỨNG CHỈ CA THƯƠNG MẠI)</text>

  <rect x="20" y="140" width="162" height="58" rx="6" fill="#ffffff" stroke="#059669" stroke-width="1.3"/>
  <text x="101" y="156" text-anchor="middle" fill="#065f46" font-size="8.8" font-weight="700">1. Gốc OEM (akl_oem)</text>
  <text x="101" y="170" text-anchor="middle" fill="#1e293b" font-size="7.8">factory.issuer (PubKey PC)</text>
  <text x="101" y="183" text-anchor="middle" fill="#475569" font-size="7.5">Ký Tracking &amp; lệnh Thu hồi</text>

  <line x1="182" y1="169" x2="212" y2="169" stroke="#0f2942" stroke-width="1.4" marker-end="url(#t-arr)"/>

  <rect x="216" y="140" width="164" height="58" rx="6" fill="#ffffff" stroke="#059669" stroke-width="1.3"/>
  <text x="298" y="156" text-anchor="middle" fill="#065f46" font-size="8.8" font-weight="700">2. Ghim đôi (Pair)</text>
  <text x="298" y="170" text-anchor="middle" fill="#1e293b" font-size="7.8">Access ghim state.owner</text>
  <text x="298" y="183" text-anchor="middle" fill="#475569" font-size="7.5">Phone ghim car PubKey (r2)</text>

  <line x1="380" y1="169" x2="410" y2="169" stroke="#0f2942" stroke-width="1.4" marker-end="url(#t-arr)"/>

  <rect x="414" y="140" width="164" height="58" rx="6" fill="#ffffff" stroke="#059669" stroke-width="1.3"/>
  <text x="496" y="156" text-anchor="middle" fill="#065f46" font-size="8.8" font-weight="700">3. Giấy quyền Friend</text>
  <text x="496" y="170" text-anchor="middle" fill="#1e293b" font-size="7.8">JWS ES256 (108 B + 64 B)</text>
  <text x="496" y="183" text-anchor="middle" fill="#475569" font-size="7.5">Owner ký bằng Keystore</text>

  <line x1="578" y1="169" x2="608" y2="169" stroke="#0f2942" stroke-width="1.4" marker-end="url(#t-arr)"/>

  <rect x="612" y="140" width="128" height="58" rx="6" fill="#065f46" stroke="#065f46"/>
  <text x="676" y="158" text-anchor="middle" fill="#ffffff" font-size="8.8" font-weight="700">Access.policy()</text>
  <text x="676" y="172" text-anchor="middle" fill="#a7f3d0" font-size="7.8">Kiểm chữ ký + hạn +</text>
  <text x="676" y="185" text-anchor="middle" fill="#a7f3d0" font-size="7.8">revoked → gửi CAN</text>
</svg>
<figcaption>Hình 1.3: So sánh chuỗi chứng chỉ chuẩn CCC (trên) và mô hình ghim khóa/ký số trực tiếp trong AutoKey Lite R2 (dưới).</figcaption>
</figure>

### 1.5.2. Bốn trạng thái của xe và phân loại quyền sở hữu [BẮT BUỘC HIỂU]

Theo đặc tả CCC mục 2.7 được trình bày trong tài liệu HELLA *(HELLA PDF, tr. 24, 98)*, mỗi chiếc xe hỗ trợ Digital Key tại mọi thời điểm luôn nằm ở đúng **1 trong 4 trạng thái**:

1. **`Unpaired` (Chưa ghép đôi):** Xe chưa có điện thoại chủ xe — lúc mới xuất xưởng, hoặc ngay sau khi chủ xe thực hiện lệnh hủy ghép đôi (*owner unpair*, xóa toàn bộ chìa khóa).
2. **`Pairing` (Đang ghép đôi):** Xe đang mở cửa sổ chờ ghép với điện thoại chủ xe bằng mật khẩu 8 chữ số / verifier SPAKE2+.
3. **`Paired` (Đã ghép đôi):** Xe đã gắn với chủ xe, kể cả trong tình huống chủ xe sau này thay điện thoại mới.
4. **`Blocked` (Bị khóa ghép đôi):** Trạng thái bảo vệ khi có quá số lần ghép đôi thất bại liên tiếp (hoặc gặp sự cố bảo mật), ngăn kẻ tấn công dò mật khẩu trực tuyến.

Độc lập với 4 trạng thái trên, CCC Release 4 phân loại xe theo quyền sở hữu thành 3 loại: **`Un-owned`** (nhà máy, vận chuyển, đại lý), **`Private`** (xe cá nhân đã ghép chủ xe), và **`Fleet`** (xe đội do máy chủ vận hành quản lý mà không cần Owner Pairing).

<figure class="diagram">
<svg viewBox="0 0 760 225" xmlns="http://www.w3.org/2000/svg" font-family="'Segoe UI', 'DejaVu Sans', sans-serif">
  <defs>
    <marker id="sm-b" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f2942"/>
    </marker>
    <marker id="sm-r" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#dc2626"/>
    </marker>
    <marker id="sm-g" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#15803d"/>
    </marker>
  </defs>

  <!-- Left: CCC 4 States -->
  <rect x="8" y="8" width="418" height="209" rx="8" fill="#f8fafc" stroke="#cbd5e1"/>
  <text x="20" y="26" fill="#0f2942" font-size="9.5" font-weight="700">MÁY TRẠNG THÁI 4 TRẠNG THÁI XE (CCC §2.7 · HELLA TR. 24)</text>

  <rect x="24" y="64" width="96" height="44" rx="22" fill="#e0f2fe" stroke="#0284c7" stroke-width="1.5"/>
  <text x="72" y="84" text-anchor="middle" fill="#0c4a6e" font-size="9.5" font-weight="700">Unpaired</text>
  <text x="72" y="98" text-anchor="middle" fill="#0369a1" font-size="7.6">Chưa có Owner</text>

  <rect x="172" y="64" width="96" height="44" rx="22" fill="#fef3c7" stroke="#d97706" stroke-width="1.5"/>
  <text x="220" y="84" text-anchor="middle" fill="#92400e" font-size="9.5" font-weight="700">Pairing</text>
  <text x="220" y="98" text-anchor="middle" fill="#b45309" font-size="7.6">Cửa sổ ghép mở</text>

  <rect x="316" y="64" width="96" height="44" rx="22" fill="#dcfce7" stroke="#16a34a" stroke-width="1.5"/>
  <text x="364" y="84" text-anchor="middle" fill="#14532d" font-size="9.5" font-weight="700">Paired</text>
  <text x="364" y="98" text-anchor="middle" fill="#166534" font-size="7.6">Đã có Owner</text>

  <rect x="172" y="156" width="96" height="44" rx="22" fill="#fee2e2" stroke="#dc2626" stroke-width="1.5"/>
  <text x="220" y="176" text-anchor="middle" fill="#991b1b" font-size="9.5" font-weight="700">Blocked</text>
  <text x="220" y="190" text-anchor="middle" fill="#b91c1c" font-size="7.6">Khóa ghép đôi</text>

  <!-- Transitions -->
  <line x1="120" y1="78" x2="168" y2="78" stroke="#0f2942" stroke-width="1.4" marker-end="url(#sm-b)"/>
  <text x="144" y="72" text-anchor="middle" fill="#0f2942" font-size="7.4">start pairing</text>

  <line x1="172" y1="95" x2="124" y2="95" stroke="#64748b" stroke-width="1.2" stroke-dasharray="3,2" marker-end="url(#sm-b)"/>
  <text x="146" y="109" text-anchor="middle" fill="#475569" font-size="7.2">hủy / hết giờ</text>

  <line x1="268" y1="86" x2="312" y2="86" stroke="#15803d" stroke-width="1.5" marker-end="url(#sm-g)"/>
  <text x="290" y="79" text-anchor="middle" fill="#15803d" font-size="7.3" font-weight="700">thành công</text>

  <line x1="220" y1="108" x2="220" y2="152" stroke="#dc2626" stroke-width="1.4" marker-end="url(#sm-r)"/>
  <text x="272" y="135" text-anchor="middle" fill="#991b1b" font-size="7.3">sai quá số lần</text>

  <path d="M 172 178 Q 72 178 72 112" fill="none" stroke="#0f2942" stroke-width="1.2" stroke-dasharray="3,2" marker-end="url(#sm-b)"/>
  <text x="96" y="186" text-anchor="middle" fill="#334155" font-size="7.2">gỡ khóa (cấp ticket mới)</text>

  <path d="M 364 64 Q 220 34 76 62" fill="none" stroke="#dc2626" stroke-width="1.3" stroke-dasharray="4,2" marker-end="url(#sm-r)"/>
  <text x="220" y="45" text-anchor="middle" fill="#991b1b" font-size="7.4" font-weight="600">owner unpairs / báo mất Owner: xóa mọi chìa</text>

  <!-- Right: Mapping to R2 access.mjs -->
  <rect x="438" y="8" width="314" height="209" rx="8" fill="#ffffff" stroke="#0d9488" stroke-width="1.2"/>
  <rect x="438" y="8" width="314" height="26" rx="8" fill="#0d7377"/>
  <text x="595" y="25" text-anchor="middle" fill="#ffffff" font-size="9.2" font-weight="700">ÁNH XẠ VÀO TRẠNG THÁI R2 (core/access.mjs)</text>

  <text x="450" y="54" fill="#0c4a6e" font-size="8.4" font-weight="700">• Unpaired:</text>
  <text x="458" y="67" fill="#334155" font-size="8">state.owner === null, window === null (OP.INFO trả 0)</text>

  <text x="450" y="86" fill="#92400e" font-size="8.4" font-weight="700">• Pairing (60s window):</text>
  <text x="458" y="99" fill="#334155" font-size="8">openVerifier() tạo window, tries.used &lt; 3 (OP.INFO trả 3)</text>

  <text x="450" y="118" fill="#14532d" font-size="8.4" font-weight="700">• Paired (có phân tầng kích hoạt):</text>
  <text x="458" y="131" fill="#334155" font-size="8">1) NFC lần 1: state.staged != null (chờ chạm lần 2)</text>
  <text x="458" y="143" fill="#334155" font-size="8">2) Chờ tracking: state.owner != null &amp;&amp; awaitTracking=true</text>
  <text x="458" y="155" fill="#334155" font-size="8">3) Hoạt động: state.owner != null &amp;&amp; awaitTracking=false</text>

  <text x="450" y="174" fill="#991b1b" font-size="8.4" font-weight="700">• Blocked (hết 3 lượt thử):</text>
  <text x="458" y="187" fill="#334155" font-size="8">state.tries.used &gt;= 3 → báo lỗi REISSUE_VERIFIER</text>
  <text x="458" y="200" fill="#475569" font-size="7.8">(Bền qua reboot; cần prepare.ps1 -Rotate nạp ticket mới)</text>
</svg>
<figcaption>Hình 1.4: Đối chiếu máy trạng thái 4 trạng thái xe của CCC (trái) với biến trạng thái thực tế trong <code>R2/core/access.mjs</code> (phải).</figcaption>
</figure>

---

## 1.6. Kiến trúc phần cứng và phần mềm AutoKey Lite R2 [BẮT BUỘC HIỂU]

Để chuẩn bị cho các chương tiếp theo, bạn cần nắm bức tranh phần cứng và phần mềm hiện hành của R2 (trích trực tiếp từ `R2/access/main/board.c`, `R2/access/partitions.csv`, `R2/access/main/Kconfig.projbuild`, `R2/body/bluepill.c`, `R1/R1-host-work/main/include/board_pins.h` mà `R2/access/main/CMakeLists.txt` biên dịch trực tiếp):

### 1.6.1. Sơ đồ chân và kết nối phần cứng trên mô hình LED [NÊN HIỂU]

| Bo mạch / Module | Giao tiếp | Chân kết nối trong bản build R2 | Chức năng cụ thể |
|---|---|---|---|
| **Access ECU** (`ESP32-S3 N16R8`) | SPI2 (LCD ST7735) | `CS=GPIO10`, `DC=GPIO9`, `RST=GPIO8`, `MOSI=GPIO11`, `SCLK=GPIO12` | Hiển thị `AUTOKEY R2`, `OWNER: OEM`, `BLE: xxxxxx` (passkey 6 số), hoặc hướng dẫn nhấn giữ nút. |
| **Access ECU** | Nút nhấn vật lý | `GPIO4` (kéo lên nội, mức thấp khi nhấn) | Nhấn giữ **3 giây** (hoặc **8 giây** nếu phát hiện dữ liệu R1 cũ trong `akl_keys`) để mở cửa sổ 60 giây cho pairing OEM hoặc BLE bond. |
| **Access ECU** | UART1 HSU (115200 8N1) | `TX=GPIO15` → RX PN532; `RX=GPIO16` ← TX PN532 | Giao tiếp đầu đọc NFC **PN532** chế độ HSU 3,3 V (`R2/access/main/pn532.c`). |
| **Access ECU** | CAN TWAI (500 kbit/s) | `TX=GPIO17`, `RX=GPIO18` qua transceiver 3,3 V (`SN65HVD230`) | Truyền lệnh `0x100`, heartbeat `0x181`; nhận phản hồi `0x101`, heartbeat `0x180` (`R2/access/main/bus.c`). |
| **Body ECU** (`STM32F103C8T6`) | CAN1 remap (500 kbit/s) | `TX=PB9`, `RX=PB8` qua transceiver 3,3 V + điện trở 120 Ω hai đầu (~60 Ω đo tĩnh) | Nhận lệnh điều khiển cửa, trả kết quả và phát heartbeat mỗi 200 ms (`R2/body/bluepill.c`). |
| **Body ECU** | LED cửa & UART log | **LED `PC13` (mức thấp: 0 = sáng/mở, 1 = tắt/khóa)**; UART1 `TX=PA9` (115200) | Hiển thị trực quan trạng thái cửa mô hình và xuất log giao dịch `B <gen>/<tx> <state>`. |

### 1.6.2. Bố cục phần mềm & phân vùng bộ nhớ Flash trên ESP32-S3 [NÊN HIỂU]

Một điểm kiến trúc rất thông minh của R2 là **dùng chung một bộ lõi nghiệp vụ JavaScript** (`R2/core/access.mjs`, `wire.mjs`, `nfc.mjs`, `workshop-pair.mjs`) cho cả hai nơi: chạy trực tiếp trên **Node.js** khi kiểm thử tự động trên PC, và đóng gói bằng `esbuild` (`R2/build.mjs`) thành tệp `R2/access/main/engine.js` rồi nhúng vào firmware ESP32-S3 chạy trên **máy ảo QuickJS-NG** trong một luồng FreeRTOS duy nhất (`worker` ở `board.c`, ngăn xếp 64 KiB, giới hạn stack JS 48 KiB).

Cách thiết kế *"một vòng lặp sự kiện tuần tự duy nhất"* (*One serialized event loop*, dòng 7 `R2/core/access.mjs`) giúp loại bỏ hoàn toàn các lỗi tranh chấp dữ liệu (*race condition*) giữa BLE, NFC, CAN và ghi bộ nhớ bền NVS.

Trên Flash 16 MB của ESP32-S3 (`R2/access/partitions.csv`), dữ liệu bảo mật được tách thành các phân vùng NVS độc lập:
- `akl_r2` (`0x120000`, 64 KiB): chứa namespace `access` (khóa riêng xe, Owner, thu hồi, lượt thử) và namespace `can` (bộ đếm `boot` tăng đơn điệu qua mỗi lần khởi động).
- `r2` (`0x130000`, 4 MiB): phân vùng mã ứng dụng firmware R2 (`autokey_r2.bin`).
- `akl_oem` (`0x530000`, 24 KiB): phân vùng riêng chỉ đọc (`NVS_READONLY` trong `board.c`) chứa phiếu nhà máy `factory.bin` (`ticket` với khóa công khai hãng `issuer`, `salt`, `w0`, `L`). Việc tách phân vùng giúp kỹ thuật viên có thể nạp phiếu mới khi xoay vòng (`-Rotate`) mà không xóa trạng thái thu hồi trong `akl_r2`.

---

## 1.7. Phân biệt rạch ròi: Chuẩn CCC · Workshop HELLA · AutoKey Lite R2 [BẮT BUỘC HIỂU]

:::ccc Ranh giới chính xác — Không được nhầm lẫn khi bảo vệ đồ án!
Do nhóm **không sở hữu toàn văn đặc tả thương mại CCC-TS-101 v4.1.0** (chỉ có slide bài giảng, HTML buổi 2 của FORVIA HELLA và các chuẩn mở công khai như RFC 9383, RFC 4493, Bluetooth Core, ISO 7816-4), bạn **tuyệt đối không được tuyên bố** AutoKey Lite R2 *"tuân thủ hoàn toàn chuẩn CCC"*. Hãy trình bày trung thực và chính xác theo bảng đối chiếu sau *(docs/KIEM_CHUNG_R2.md)*:

| Khía cạnh | Tiêu chuẩn CCC Digital Key v4.1.0 | Nội dung Workshop FORVIA HELLA | Triển khai thực tế trong AutoKey Lite R2 |
|---|---|---|---|
| **Lưu trữ khóa điện thoại** | Chip Secure Element (eSE) độc lập + Digital Key Applet + Instance CA | Giảng giải SE, Applet, Instance CA, chuỗi chứng chỉ *(PDF tr. 21–23)* | `AndroidKeyStore` (ưu tiên StrongBox → TEE → software), không dùng applet SE do APK không có quyền nhà sản xuất. |
| **Ghép đôi Owner (Pair)** | SPAKE2+ (`§18.1`), mật khẩu 8 số (`§6.2`), `WRITE DATA`/`GET DATA`, chứng chỉ, immobiliser token, tracking | Giảng 5 giai đoạn NFC/BLE *(tr. 50–54)*; so sánh chi tiết SPAKE2+ CCC vs Lab *(HTML P.76)* | Có OEM Server, phiếu factory `w0, L`, mật khẩu 8 số, `scrypt` (`N=4096, r=8, p=1`), `AES-CMAC`, thứ tự xe gửi `Y` trước, NFC 2 phiên, tracking receipt. Khung gói tin (`0xA2`, `OP.*`) là **profile lab**. |
| **Đường truyền BLE** | Service UUID CCC, GATT trả phiên bản & SPSM, L2CAP CoC, BLE Pairing OOB | Giảng BLE stack 5 bước từ `CONNECT_IND` đến AES-CCM *(tr. 32–34, 54)* | Service UUID riêng `9f7b0000-...`, GATT trả `{version=1, PSM=0x81}`, socket LE CoC bảo mật. Android dùng **passkey 6 số hiển thị trên LCD** vì `createBondOutOfBand` đòi quyền hệ thống `BLUETOOTH_PRIVILEGED`. |
| **Giao dịch NFC (Use)** | Standard Transaction, Fast Transaction, Check Presence, AID CCC, pin dự phòng | Giảng NFC-A + ISO-DEP 12 khung, AUTH0/AUTH1/EXCHANGE *(tr. 28–29, 60)* | HCE (`OwnerCard.java`), AID riêng `F0414B4C320101`, INS `0x70/0x71/0x72/0x74` tái hiện Standard Transaction (ECDH tạm + HKDF + AES-GCM + chữ ký hai chiều). **Chưa có** Fast Transaction, Check Presence, hay dùng khi hết pin. |
| **Đo khoảng cách & PEPS** | UWB DS-TWR + STS bắt buộc cho PEPS; BLE Channel Sounding tùy chọn (`§19.9`) | Giảng sâu UWB *(tr. 35–40, 63–69)* và BTCS *(HTML P.43–59)* | **Không triển khai UWB/BTCS/PEPS** do giới hạn phần cứng (ESP32-S3, Redmi 12) và chi phí. Dùng RKE bấm nút (có xác thực màn hình) và chạm NFC. |
| **Chia sẻ & Thu hồi** | Relay liên hãng, yếu tố thứ 2, grace period, Fleet key, chia sẻ lại nhiều cấp | Giảng 6 bước chia sẻ *(tr. 55–57)* và 4 cách chấm dứt *(tr. 58)* | Có OEM relay cục bộ, chứng minh giữ khóa Friend, grant ES256 giới hạn quyền + thời hạn, tracking lần dùng đầu, thu hồi trực tiếp & hàng đợi OEM có ACK từ ECU. **Chưa có** grace period, Fleet, chia sẻ lại nhiều cấp. |
:::

---

:::summary Kiến thức trọng tâm Chương 1
- **Lý do ra đời SCA:** Chìa fob keyless chịu lỗ hổng **Relay Attack** (chuyển tiếp sóng thời gian thực). Mật mã học chống được **Replay**, nhưng chỉ **đo khoảng cách vật lý theo thời gian bay (ToF)** mới chặn được Relay trong mở khóa thụ động.
- **Chuẩn CCC Digital Key:** Đảm bảo 3 mục tiêu (*An toàn như chìa kim loại*, *Chủ xe kiểm soát*, *Hoạt động ngoại tuyến*) qua 3 thế hệ Release 2 (NFC) → Release 3 (+BLE/UWB) → Release 4 (+Fleet, chia sẻ chuỗi, BTCS).
- **Mô hình tin cậy:** Bắt đầu từ **Root of Trust** (SE trong CCC; Android Keystore + phân vùng NVS tách biệt trong R2). Xe luôn ở 1 trong 4 trạng thái: `Unpaired`, `Pairing`, `Paired`, `Blocked`.
- **AutoKey Lite R2:** Gồm 4 thành phần (**Android App**, **OEM Server PC**, **Access ECU ESP32-S3**, **Body ECU Blue Pill**), điều khiển **LED `PC13`**, theo đúng tinh thần *"Điện thoại yêu cầu, Access quyết định, Body đổi đèn và báo kết quả"*.
:::

---

## 1.8. Câu hỏi tự kiểm tra Chương 1

:::qa Bộ 7 câu hỏi ôn tập kèm đáp án
**Câu 1 [Bắt buộc hiểu]:** Tại sao dùng chữ ký số mạnh và số ngẫu nhiên (nonce) chống được tấn công Replay, nhưng lại không chống được tấn công Relay?
> **Đáp án:** Replay phát lại thông điệp cũ đã ghi âm nên nonce mới sẽ làm chữ ký cũ vô hiệu. Ngược lại, trong Relay Attack, kẻ trộm chuyển tiếp câu hỏi mới của xe tới chìa khóa thật theo thời gian thực và đưa câu trả lời mới do chính chìa khóa thật ký về xe. Vì chữ ký hoàn toàn hợp lệ và tươi mới, mật mã không phát hiện được — chỉ đo thời gian truyền vật lý (ToF) mới phát hiện độ trễ phát sinh do chuyển tiếp *(HELLA PDF, tr. 13–15)*.

**Câu 2 [Bắt buộc hiểu]:** Nguyên tắc *"Offline by design"* trong CCC Digital Key có ý nghĩa gì, và nó thể hiện ra sao trên mô hình AutoKey Lite R2?
> **Đáp án:** Các thao tác sử dụng hằng ngày (mở khóa, khóa, khởi động) không bao giờ phụ thuộc vào kết nối Internet hay máy chủ hãng. Trên R2, sau khi Owner đã ghép và kích hoạt tracking xong, bạn có thể tắt hẳn `oem/server.mjs` trên PC mà vẫn bấm BLE mở/khóa LED hoặc chạm NFC mở LED bình thường vì Access ECU tự xác minh chữ ký bằng khóa đã lưu trong NVS `akl_r2`.

**Câu 3 [Bắt buộc hiểu]:** Trong AutoKey Lite R2, nếu log trên điện thoại chỉ báo *"Đã kết nối BLE"*, tại sao chưa thể kết luận đèn LED đã mở? Cần thêm những bằng chứng nào?
> **Đáp án:** Kết nối BLE chỉ mới mở kênh truyền dữ liệu. Để kết luận cửa mô hình đã mở, phải có: (1) Access ECU xác minh chữ ký/quyền và gửi lệnh CAN `0x100` kèm mã giao dịch; (2) Body ECU thực hiện đổi trạng thái LED `PC13` và gửi phản hồi CAN `0x101` khớp `(boot_id, transaction_id)`; (3) Access ECU ký số lên kết quả đó trả về điện thoại, và điện thoại kiểm tra chữ ký hợp lệ thấy mã `OK` hoặc `ALREADY` *(docs/KIEM_CHUNG_R2.md)*.

**Câu 4 [Bắt buộc hiểu]:** Giải thích vai trò của 4 trạng thái xe theo CCC (`Unpaired`, `Pairing`, `Paired`, `Blocked`) và cho biết trạng thái `Blocked` ánh xạ vào đâu trong `R2/core/access.mjs`?
> **Đáp án:** `Unpaired` là chưa có chủ; `Pairing` là đang mở cửa sổ ghép; `Paired` là đã gắn chủ xe; `Blocked` là khóa ghép sau quá nhiều lần thử sai. Trong `R2/core/access.mjs`, hàm `openVerifier()` và `enroll()` ghi số lượt thử vào NVS `state.tries.used` trước khi gửi `OFFER`; khi đạt 3 lượt chưa hoàn tất, ECU từ chối mở ghép với lỗi `REISSUE_VERIFIER` kể cả sau khi khởi động lại, cho đến khi quản trị nạp ticket đời mới (`-Rotate`).

**Câu 5 [Nên hiểu]:** Vì sao trong AutoKey Lite R2 lại cần tách riêng phân vùng NVS `akl_oem` (`0x530000`) với phân vùng `akl_r2` (`0x120000`) trên ESP32-S3?
> **Đáp án:** `akl_oem` được mở ở chế độ chỉ đọc (`NVS_READONLY` trong `board.c`) để chứa phiếu cấp phát của hãng (`factory.bin`: khóa công khai `issuer`, `salt`, `w0`, `L`). Khi cần xoay vòng phiếu ghép mới (`prepare.ps1 -Rotate`), kỹ thuật viên ghi đè riêng `0x530000` mà không làm mất khóa riêng của xe, danh sách thu hồi `revoked` hay bộ đếm `can/boot` đang lưu trong `akl_r2`.

**Câu 6 [Bắt buộc hiểu]:** Nếu hội đồng hỏi: *"Hệ thống AutoKey Lite R2 của nhóm có tuân thủ chuẩn CCC Digital Key v4.1.0 hay không?"*, bạn trả lời thế nào cho chính xác và thuyết phục?
> **Đáp án:** Không khẳng định tuân thủ toàn phần vì nhóm không có toàn văn đặc tả CCC v4.1.0 và mô hình sử dụng khung thông điệp/UUID/AID riêng (profile lab), Android Keystore + HCE thay cho applet trong eSE, BLE passkey thay cho OOB có quyền hệ thống, và không triển khai UWB/Fast Transaction. Tuy nhiên, R2 tái hiện đúng kiến trúc vòng đời 5 giai đoạn và các trụ cột bảo mật theo workshop FORVIA HELLA (SPAKE2+ với scrypt/CMAC, GATT → L2CAP CoC, NFC AUTH0/AUTH1/EXCHANGE, chữ ký ES256, hoạt động offline và thu hồi có xác nhận từ ECU).

**Câu 7 [Kiến thức mở rộng]:** Tại sao ô tô thông minh buộc phải đáp ứng thêm ASPICE, ISO 26262 và ISO/SAE 21434 (UN R155) dù phần cứng vô tuyến gần giống khóa cửa thông minh gia đình?
> **Đáp án:** Vì ô tô có vòng đời trên 15 năm, hoạt động ở môi trường −40 °C đến +85 °C đầy rung chấn, sai sót phần mềm có thể đe dọa trực tiếp tính mạng con người (nên cần ISO 26262 đánh giá ASIL), bị tấn công có thể gây mất tài sản hoặc tai nạn hàng loạt (nên bắt buộc ISO/SAE 21434 / UN R155 để được phê duyệt kiểu loại bán xe), và mọi yêu cầu phải truy vết được đến từng bài kiểm thử (ASPICE) *(HELLA PDF, tr. 6, 96)*.
:::
