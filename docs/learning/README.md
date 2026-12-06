# Bộ Giáo Trình Học Tập & Tổng Ôn AutoKey Lite R2

Thư mục này chứa toàn bộ **4 tài liệu PDF** và **mã nguồn Markdown (+ sơ đồ SVG/MathML) có thể chỉnh sửa** biên soạn chuyên biệt cho dự án **AutoKey Lite R2** (mô hình LED), bám sát tài liệu hội thảo **FORVIA HELLA Smart Car Access** và mã nguồn R2 hiện hành.

## Danh sách 4 tài liệu PDF

| Tệp PDF | Nội dung chính | Nguồn chỉnh sửa |
|---|---|---|
| `Tap_1_Kien_thuc_nen_tang.pdf` | Chương 1 (Kiến trúc SCA & CCC), Chương 2 (BLE, L2CAP CoC, NFC/HCE/APDU, UART, CAN), Chương 3 (Mật mã học: ECC P-256, ECDH, ECDSA, SPAKE2+, scrypt, HKDF, AES-GCM, SE/TEE/StrongBox/Keystore) | `src/tap1/*.md` |
| `Tap_2_Nguyen_ly_Digital_Key.pdf` | Trọn vẹn 5 giai đoạn vòng đời Digital Key: Chương 4 (Pair), Chương 5 (Connect), Chương 6 (Use), Chương 7 (Share), Chương 8 (Retire) | `src/tap2/*.md` |
| `Tap_3_Phan_tich_du_an.pdf` | Chương 9 (Phân tích kiến trúc mã nguồn R2), Chương 10 (Kiểm thử host vs bàn thử, đọc log, xử lý lỗi, 6 bước demo mô hình LED), Phụ lục (UWB DS-TWR, BLE Channel Sounding & hướng mở rộng) | `src/tap3/*.md` |
| `AutoKey_Lite_Tong_on_nhanh.pdf` | Tài liệu tổng ôn ngắn gọn trước khi bảo vệ đồ án (bản đồ 1 phút, bảng tra cứu 10 khái niệm, ranh giới CCC vs R2, checklist 6 bước demo, 15 câu hỏi hội đồng bảo vệ kèm đáp án) | `src/tong_on/tong_on_nhanh.md` |

## Tự chỉnh sửa và biên dịch lại PDF

Sau khi chỉnh sửa bất kỳ tệp `.md` nào trong `docs/learning/src/`, mở PowerShell tại thư mục gốc repository và chạy:

```powershell
# Biên dịch lại toàn bộ 4 tệp PDF:
python -X utf8 docs/learning/build_pdfs.py

# Hoặc biên dịch riêng từng tập (tap1 | tap2 | tap3 | tong_on):
python -X utf8 docs/learning/build_pdfs.py tong_on
```

Công cụ `build_pdfs.py` tự động sinh Mục lục 2 lượt đúng số trang, gắn PDF Bookmarks và lưu bản HTML xem trước tại `docs/learning/src/_html/`.
