#!/usr/bin/env python3
"""
Trình biên dịch bộ giáo trình AutoKey Lite R2 từ Markdown (+ inline SVG/MathML) sang PDF.
- Hỗ trợ đầy đủ tiếng Việt UTF-8, công thức toán (MathML/Unicode), sơ đồ vector SVG.
- Tạo Mục lục 2 lượt (2-pass) với số trang chính xác 100%, liên kết bấm được và PDF Bookmarks.
- Yêu cầu: Python 3.10+, markdown, pymupdf (fitz), Google Chrome hoặc Microsoft Edge.

Cách dùng:
    python -X utf8 docs/learning/build_pdfs.py            # Build tất cả các tập có sẵn nguồn
    python -X utf8 docs/learning/build_pdfs.py tap1       # Chỉ build Tập 1
    python -X utf8 docs/learning/build_pdfs.py tong_on    # Chỉ build Tổng ôn nhanh
"""

from __future__ import annotations

import html
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

import fitz  # PyMuPDF
import markdown

ROOT = Path(__file__).resolve().parent
SRC_DIR = ROOT / "src"

CHROME_CANDIDATES = [
    r"C:\Program Files\Google\Chrome\Application\chrome.exe",
    r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
]

VOLUMES: dict[str, dict[str, Any]] = {
    "tap1": {
        "pdf": ROOT / "Tap_1_Kien_thuc_nen_tang.pdf",
        "volume_tag": "GIÁO TRÌNH AUTOKEY LITE R2 · TẬP 1 / 3",
        "title": "Kiến Thức Nền Tảng",
        "subtitle": "Kiến trúc Smart Car Access, CCC Digital Key, Giao thức truyền thông (BLE, NFC, UART, CAN) và Mật mã học ứng dụng",
        "running_title": "AutoKey Lite R2 · Tập 1: Kiến thức nền tảng",
        "chapters": [
            SRC_DIR / "tap1" / "chuong_01_kien_truc.md",
            SRC_DIR / "tap1" / "chuong_02_giao_thuc.md",
            SRC_DIR / "tap1" / "chuong_03_mat_ma.md",
        ],
        "cover_highlights": [
            "Chương 1: Kiến trúc tổng thể Smart Car Access & CCC Digital Key",
            "Chương 2: Giao thức truyền thông: BLE Stack, L2CAP CoC, NFC/HCE, UART & CAN Bus",
            "Chương 3: Mật mã học & Quản lý khóa: ECC P-256, SPAKE2+, HKDF, AES-GCM, SE/TEE/Keystore",
        ],
        "compact": False,
    },
    "tap2": {
        "pdf": ROOT / "Tap_2_Nguyen_ly_Digital_Key.pdf",
        "volume_tag": "GIÁO TRÌNH AUTOKEY LITE R2 · TẬP 2 / 3",
        "title": "Nguyên Lý Hoạt Động Digital Key",
        "subtitle": "Trọn vẹn 5 giai đoạn vòng đời chìa khóa số: Pair, Connect, Use, Share và Retire — đối chiếu FORVIA HELLA và mã nguồn R2",
        "running_title": "AutoKey Lite R2 · Tập 2: Nguyên lý hoạt động Digital Key",
        "chapters": [
            SRC_DIR / "tap2" / "chuong_04_pair.md",
            SRC_DIR / "tap2" / "chuong_05_connect.md",
            SRC_DIR / "tap2" / "chuong_06_use.md",
            SRC_DIR / "tap2" / "chuong_07_share.md",
            SRC_DIR / "tap2" / "chuong_08_retire.md",
        ],
        "cover_highlights": [
            "Chương 4: Pair — Đăng ký Owner qua BLE & NFC, OEM, SPAKE2+ và Tracking",
            "Chương 5: Connect — Khám phá GATT, Bond bảo mật, L2CAP CoC và quản lý Lease",
            "Chương 6: Use — RKE, PEPS, Standard/Fast Transaction, AUTH0/AUTH1/EXCHANGE & Body ECU",
            "Chương 7: Share — Friend Key, lời mời, chứng minh sở hữu, Grant ký số & First Use",
            "Chương 8: Retire — Thu hồi, báo mất thiết bị, xe ngoại tuyến và đồng bộ ACK từ ECU",
        ],
        "compact": False,
    },
    "tap3": {
        "pdf": ROOT / "Tap_3_Phan_tich_du_an.pdf",
        "volume_tag": "GIÁO TRÌNH AUTOKEY LITE R2 · TẬP 3 / 3",
        "title": "Phân Tích & Triển Khai Dự Án",
        "subtitle": "Giải phẫu toàn bộ mã nguồn AutoKey Lite R2, hệ thống kiểm thử, chẩn đoán log, kịch bản demo mô hình LED và mở rộng UWB / BLE Channel Sounding",
        "running_title": "AutoKey Lite R2 · Tập 3: Phân tích & Triển khai dự án",
        "chapters": [
            SRC_DIR / "tap3" / "chuong_09_ma_nguon_r2.md",
            SRC_DIR / "tap3" / "chuong_10_kiem_thu_trien_khai.md",
            SRC_DIR / "tap3" / "phu_luc_uwb_btcs.md",
        ],
        "cover_highlights": [
            "Chương 9: Phân tích kiến trúc mã nguồn R2 — Call Graph, State Machine và 4 thành phần hệ thống",
            "Chương 10: Kiểm thử host vs phần cứng thực, đọc log, xử lý lỗi và kịch bản demo mô hình LED",
            "Phụ lục: Nguyên lý UWB (DS-TWR, STS), BLE Channel Sounding (PBR, RTT, NADM) và hướng mở rộng",
        ],
        "compact": False,
    },
    "tong_on": {
        "pdf": ROOT / "AutoKey_Lite_Tong_on_nhanh.pdf",
        "volume_tag": "TÀI LIỆU TỔNG ÔN NHANH TRƯỚC KHI BẢO VỆ ĐỒ ÁN",
        "title": "AutoKey Lite R2 · Tổng Ôn Bảo Vệ",
        "subtitle": "Sơ đồ cốt lõi, bảng tra cứu nhanh, 7 câu hỏi vàng, đối chiếu CCC vs R2 và bộ câu hỏi phản biện hội đồng",
        "running_title": "AutoKey Lite R2 · Tài liệu Tổng ôn nhanh bảo vệ đồ án",
        "chapters": [
            SRC_DIR / "tong_on" / "tong_on_nhanh.md",
        ],
        "cover_highlights": [],
        "compact": True,
    },
}


def find_browser() -> str:
    for path in CHROME_CANDIDATES:
        if os.path.exists(path):
            return path
    raise FileNotFoundError("Không tìm thấy Google Chrome hoặc Microsoft Edge để xuất PDF.")


CSS_BASE = """
@page {
  size: A4;
  margin: 16mm 15mm 16mm 15mm;
  @top-left {
    content: "__RUNNING_TITLE__";
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 8pt;
    color: #64748b;
    border-bottom: 0.5pt solid #cbd5e1;
    padding-bottom: 3pt;
    margin-bottom: 6pt;
    vertical-align: bottom;
  }
  @top-right {
    content: "FORVIA HELLA SCA · Mô hình LED";
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 8pt;
    color: #64748b;
    border-bottom: 0.5pt solid #cbd5e1;
    padding-bottom: 3pt;
    margin-bottom: 6pt;
    vertical-align: bottom;
  }
  @bottom-left {
    content: "Giáo trình học tập nội bộ · AutoKey Lite R2";
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 8pt;
    color: #64748b;
    border-top: 0.5pt solid #cbd5e1;
    padding-top: 3pt;
    vertical-align: top;
  }
  @bottom-right {
    content: "Trang " counter(page) " / " counter(pages);
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 8.5pt;
    font-weight: 600;
    color: #1e3a5f;
    border-top: 0.5pt solid #cbd5e1;
    padding-top: 3pt;
    vertical-align: top;
  }
}

@page :first {
  margin: 0;
  @top-left { content: none; }
  @top-right { content: none; }
  @bottom-left { content: none; }
  @bottom-right { content: none; }
}

@page compact_first {
  margin: 14mm 14mm 15mm 14mm;
  @top-left { content: none; }
  @top-right { content: none; }
  @bottom-left {
    content: "AutoKey Lite R2 · Tài liệu Tổng ôn nhanh bảo vệ đồ án";
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 7.8pt;
    color: #64748b;
    border-top: 0.5pt solid #cbd5e1;
    padding-top: 3pt;
  }
  @bottom-right {
    content: "Trang " counter(page) " / " counter(pages);
    font-family: "Segoe UI", "DejaVu Sans", sans-serif;
    font-size: 8pt;
    font-weight: 600;
    color: #1e3a5f;
    border-top: 0.5pt solid #cbd5e1;
    padding-top: 3pt;
  }
}

* { box-sizing: border-box; }

body {
  font-family: "Segoe UI", "DejaVu Sans", Arial, sans-serif;
  font-size: 9.2pt;
  line-height: 1.48;
  color: #1e293b;
  margin: 0;
  padding: 0;
  orphans: 3;
  widows: 3;
}

body.compact {
  font-size: 9pt;
  line-height: 1.44;
}

/* Cover page */
.cover-page {
  width: 210mm;
  height: 297mm;
  background: linear-gradient(155deg, #0b2239 0%, #10375c 52%, #0e5a63 100%);
  color: #f8fafc;
  padding: 24mm 20mm 18mm 20mm;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  page-break-after: always;
  position: relative;
  overflow: hidden;
}

.cover-accent-bar {
  width: 68mm;
  height: 2.5mm;
  background: linear-gradient(90deg, #38bdf8, #34d399, #fbbf24);
  border-radius: 2mm;
  margin-bottom: 10mm;
}

.cover-tag {
  font-size: 10pt;
  letter-spacing: 1.4pt;
  font-weight: 700;
  color: #7dd3fc;
  text-transform: uppercase;
  margin-bottom: 5mm;
}

.cover-title {
  font-size: 29pt;
  line-height: 1.16;
  font-weight: 800;
  margin: 0 0 6mm 0;
  color: #ffffff;
}

.cover-subtitle {
  font-size: 12pt;
  line-height: 1.5;
  color: #cbd5e1;
  max-width: 162mm;
  margin: 0 0 11mm 0;
}

.cover-box {
  background: rgba(255, 255, 255, 0.08);
  border: 1pt solid rgba(255, 255, 255, 0.18);
  border-left: 3.5pt solid #38bdf8;
  border-radius: 6pt;
  padding: 12pt 14pt;
  margin-bottom: 10mm;
}

.cover-box h3 {
  margin: 0 0 6pt 0;
  font-size: 10pt;
  text-transform: uppercase;
  letter-spacing: 0.8pt;
  color: #bae6fd;
}

.cover-box ul {
  margin: 0;
  padding-left: 14pt;
  font-size: 9.8pt;
  line-height: 1.6;
  color: #f1f5f9;
}

.cover-legend {
  background: rgba(15, 23, 42, 0.45);
  border: 1pt solid rgba(148, 163, 184, 0.25);
  border-radius: 6pt;
  padding: 10pt 12pt;
  font-size: 8.8pt;
  line-height: 1.48;
  color: #e2e8f0;
}

.cover-legend-title {
  font-weight: 700;
  color: #fde68a;
  margin-bottom: 5pt;
  font-size: 9.2pt;
}

.cover-footer {
  border-top: 0.8pt solid rgba(255, 255, 255, 0.22);
  padding-top: 8pt;
  display: flex;
  justify-content: space-between;
  font-size: 8.6pt;
  color: #cbd5e1;
}

/* Compact header for quick review */
.compact-header {
  background: linear-gradient(135deg, #0b2239 0%, #12406a 65%, #0e636b 100%);
  color: #ffffff;
  border-radius: 6pt;
  padding: 11pt 14pt;
  margin-bottom: 10pt;
}
.compact-header .tag { font-size: 7.8pt; font-weight: 700; letter-spacing: 1pt; color: #7dd3fc; text-transform: uppercase; }
.compact-header h1 { margin: 2pt 0 3pt 0; font-size: 17pt; color: #ffffff; border: none; padding: 0; background: none; page-break-before: auto; }
.compact-header p { margin: 0; font-size: 8.8pt; color: #e2e8f0; }

/* TOC Page */
.toc-page {
  page-break-after: always;
}

.toc-heading {
  font-size: 18pt;
  font-weight: 800;
  color: #0f2942;
  border-bottom: 2.2pt solid #0f2942;
  padding-bottom: 5pt;
  margin: 0 0 10pt 0;
}

.toc-intro {
  font-size: 8.8pt;
  color: #475569;
  margin-bottom: 10pt;
  background: #f8fafc;
  border-left: 3pt solid #0284c7;
  padding: 6pt 9pt;
  border-radius: 0 4pt 4pt 0;
}

.toc-list {
  list-style: none;
  margin: 0;
  padding: 0;
}

.toc-item {
  margin: 0;
  padding: 0;
}

.toc-item.lvl-1 {
  margin-top: 8pt;
  font-weight: 700;
  font-size: 10.2pt;
  color: #0f2942;
}

.toc-item.lvl-2 {
  padding-left: 14pt;
  font-size: 9.2pt;
  color: #334155;
}

.toc-item.lvl-3 {
  padding-left: 28pt;
  font-size: 8.5pt;
  color: #475569;
}

.toc-link {
  display: flex;
  align-items: baseline;
  text-decoration: none;
  color: inherit;
  padding: 2pt 0;
  border-bottom: 0.5pt dotted #cbd5e1;
}

.toc-text {
  flex: 1 1 auto;
  padding-right: 8pt;
}

.toc-page-num {
  flex: 0 0 auto;
  font-weight: 700;
  color: #0f2942;
  font-variant-numeric: tabular-nums;
  min-width: 18pt;
  text-align: right;
}

/* Headings */
h1.chapter-title {
  page-break-before: always;
  break-before: page;
  background: linear-gradient(120deg, #0f2942 0%, #164e63 100%);
  color: #ffffff;
  padding: 12pt 14pt;
  border-radius: 6pt;
  font-size: 16.5pt;
  line-height: 1.25;
  margin: 0 0 11pt 0;
  border-left: 5pt solid #38bdf8;
}

body.compact h1.chapter-title {
  page-break-before: auto;
  break-before: auto;
  padding: 7pt 10pt;
  font-size: 12.5pt;
  margin: 9pt 0 6pt 0;
}

.chapter-kicker {
  display: block;
  font-size: 8pt;
  font-weight: 700;
  letter-spacing: 1pt;
  color: #7dd3fc;
  text-transform: uppercase;
  margin-bottom: 2pt;
}

h2 {
  font-size: 12.5pt;
  font-weight: 700;
  color: #0f2942;
  border-bottom: 1.4pt solid #0284c7;
  padding-bottom: 3pt;
  margin: 15pt 0 7pt 0;
  break-after: avoid;
  page-break-after: avoid;
}

body.compact h2 {
  font-size: 10.6pt;
  margin: 9pt 0 4pt 0;
  padding-bottom: 2pt;
}

h3 {
  font-size: 10.8pt;
  font-weight: 700;
  color: #155e75;
  margin: 11pt 0 5pt 0;
  break-after: avoid;
  page-break-after: avoid;
}

body.compact h3 {
  font-size: 9.6pt;
  margin: 7pt 0 3pt 0;
}

h4 {
  font-size: 9.8pt;
  font-weight: 700;
  color: #334155;
  margin: 8pt 0 3pt 0;
  break-after: avoid;
  page-break-after: avoid;
}

p {
  margin: 0 0 6.5pt 0;
  text-align: justify;
}

body.compact p {
  margin: 0 0 4.5pt 0;
  text-align: left;
}

ul, ol {
  margin: 3pt 0 7pt 0;
  padding-left: 16pt;
}

li {
  margin-bottom: 2.5pt;
}

a {
  color: #0369a1;
  text-decoration: none;
}

/* Priority Badges */
.badge {
  display: inline-block;
  font-size: 7.2pt;
  font-weight: 700;
  padding: 1.2pt 5.5pt;
  border-radius: 9pt;
  vertical-align: middle;
  margin-left: 4pt;
  letter-spacing: 0.2pt;
  text-transform: uppercase;
  white-space: nowrap;
}

.badge-must {
  background: #fee2e2;
  color: #991b1b;
  border: 0.6pt solid #fca5a5;
}

.badge-should {
  background: #dbeafe;
  color: #1e40af;
  border: 0.6pt solid #93c5fd;
}

.badge-ext {
  background: #d1fae5;
  color: #065f46;
  border: 0.6pt solid #6ee7b7;
}

/* Code & Pre */
code {
  font-family: "Consolas", "DejaVu Sans Mono", monospace;
  font-size: 8.4pt;
  background: #f1f5f9;
  color: #0f172a;
  padding: 0.8pt 3.2pt;
  border-radius: 3pt;
  border: 0.4pt solid #e2e8f0;
}

pre {
  background: #0f172a;
  color: #e2e8f0;
  border-radius: 5pt;
  padding: 8pt 10pt;
  margin: 6pt 0 8pt 0;
  overflow-x: auto;
  font-size: 8pt;
  line-height: 1.42;
  break-inside: avoid;
  page-break-inside: avoid;
  border-left: 3pt solid #38bdf8;
}

pre code {
  background: none;
  color: inherit;
  padding: 0;
  border: none;
  font-size: inherit;
}

/* Tables */
table {
  width: 100%;
  border-collapse: collapse;
  margin: 7pt 0 9pt 0;
  font-size: 8.6pt;
  line-height: 1.4;
}

body.compact table {
  font-size: 8pt;
  line-height: 1.32;
  margin: 4.5pt 0 6pt 0;
}

thead {
  display: table-header-group;
}

tr {
  break-inside: avoid;
  page-break-inside: avoid;
}

th {
  background: #0f2942;
  color: #ffffff;
  font-weight: 700;
  text-align: left;
  padding: 5pt 6.5pt;
  border: 0.6pt solid #0f2942;
}

td {
  padding: 4.5pt 6.5pt;
  border: 0.6pt solid #cbd5e1;
  vertical-align: top;
}

body.compact th, body.compact td {
  padding: 3pt 5pt;
}

tbody tr:nth-child(even) {
  background: #f8fafc;
}

/* Callout Boxes */
.callout {
  border-radius: 5pt;
  padding: 7.5pt 10pt;
  margin: 7pt 0 9pt 0;
  border-left: 3.5pt solid #0284c7;
  background: #f0f9ff;
  break-inside: avoid;
  page-break-inside: avoid;
}

.callout.allow-split {
  break-inside: auto;
  page-break-inside: auto;
}

.callout-title {
  font-weight: 700;
  font-size: 9.2pt;
  margin-bottom: 4pt;
  display: flex;
  align-items: center;
  gap: 5pt;
  break-after: avoid;
  page-break-after: avoid;
}

.callout-body p:last-child, .callout-body ul:last-child, .callout-body ol:last-child {
  margin-bottom: 0;
}

.callout-led {
  background: #ecfdf5;
  border-left-color: #059669;
  border-top: 0.5pt solid #a7f3d0;
  border-right: 0.5pt solid #a7f3d0;
  border-bottom: 0.5pt solid #a7f3d0;
}
.callout-led .callout-title { color: #065f46; }

.callout-ccc {
  background: #eef2ff;
  border-left-color: #4f46e5;
  border-top: 0.5pt solid #c7d2fe;
  border-right: 0.5pt solid #c7d2fe;
  border-bottom: 0.5pt solid #c7d2fe;
}
.callout-ccc .callout-title { color: #3730a3; }

.callout-def {
  background: #f8fafc;
  border-left-color: #0284c7;
  border-top: 0.5pt solid #cbd5e1;
  border-right: 0.5pt solid #cbd5e1;
  border-bottom: 0.5pt solid #cbd5e1;
}
.callout-def .callout-title { color: #0c4a6e; }

.callout-sec {
  background: #fef2f2;
  border-left-color: #dc2626;
  border-top: 0.5pt solid #fecaca;
  border-right: 0.5pt solid #fecaca;
  border-bottom: 0.5pt solid #fecaca;
}
.callout-sec .callout-title { color: #991b1b; }

.callout-concept {
  background: #ffffff;
  border: 0.8pt solid #94a3b8;
  border-left: 4pt solid #0f2942;
  box-shadow: 0 1pt 2pt rgba(15, 41, 66, 0.06);
}
.callout-concept .callout-title {
  color: #0f2942;
  border-bottom: 0.6pt solid #e2e8f0;
  padding-bottom: 3pt;
  margin-bottom: 5pt;
}

.callout-formula {
  background: #fffbeb;
  border: 0.7pt solid #fde68a;
  border-left: 3.5pt solid #d97706;
  text-align: center;
  font-family: "Cambria Math", "Cambria", "Georgia", serif;
  font-size: 10.2pt;
}
.callout-formula .callout-title {
  font-family: "Segoe UI", "DejaVu Sans", sans-serif;
  color: #92400e;
  justify-content: center;
}

.callout-qa {
  background: #f8fafc;
  border: 0.7pt solid #cbd5e1;
  border-left: 3.5pt solid #0d9488;
}
.callout-qa .callout-title { color: #115e59; }

/* Blockquotes */
blockquote {
  margin: 6pt 0 8pt 0;
  padding: 6pt 10pt;
  background: #f8fafc;
  border-left: 3pt solid #64748b;
  color: #334155;
  font-style: italic;
}

/* Diagrams */
figure.diagram {
  margin: 8pt 0 10pt 0;
  padding: 7pt 8pt 5pt 8pt;
  background: #ffffff;
  border: 0.7pt solid #cbd5e1;
  border-radius: 6pt;
  text-align: center;
  break-inside: avoid;
  page-break-inside: avoid;
}

figure.diagram svg {
  max-width: 100%;
  height: auto;
  display: block;
  margin: 0 auto;
}

figure.diagram figcaption {
  margin-top: 5pt;
  font-size: 8.3pt;
  color: #475569;
  font-style: italic;
  text-align: center;
}

/* MathML */
math {
  font-family: "Cambria Math", "STIX Two Math", "DejaVu Serif", serif;
  font-size: 10.6pt;
}
.math-expr {
  font-family: "Cambria Math", "Cambria", "Georgia", serif;
  font-size: 10.4pt;
  line-height: 1.6;
}

/* Learning objectives box */
.objectives-box {
  background: linear-gradient(135deg, #f0f9ff 0%, #ecfeff 100%);
  border: 0.8pt solid #7dd3fc;
  border-left: 4pt solid #0369a1;
  border-radius: 5pt;
  padding: 8pt 11pt;
  margin: 0 0 10pt 0;
  break-inside: avoid;
  page-break-inside: avoid;
}
.objectives-box .callout-title { color: #0c4a6e; }

/* Summary box */
.summary-box {
  background: #f0fdf4;
  border: 0.8pt solid #86efac;
  border-left: 4pt solid #15803d;
  border-radius: 5pt;
  padding: 8pt 11pt;
  margin: 8pt 0 10pt 0;
  break-inside: avoid;
  page-break-inside: avoid;
}
.summary-box .callout-title { color: #166534; }

.page-break { page-break-before: always; break-before: page; }
.two-col { display: grid; grid-template-columns: 1fr 1fr; gap: 8pt; }
"""


BADGE_PATTERNS = [
    (re.compile(r"\[BẮT BUỘC HIỂU\]", re.IGNORECASE), '<span class="badge badge-must">Bắt buộc hiểu</span>'),
    (re.compile(r"\[NÊN HIỂU\]", re.IGNORECASE), '<span class="badge badge-should">Nên hiểu</span>'),
    (re.compile(r"\[KIẾN THỨC MỞ RỘNG\]", re.IGNORECASE), '<span class="badge badge-ext">Kiến thức mở rộng</span>'),
]

CALLOUT_META = {
    "led": ("callout callout-led", "MÔ HÌNH LED · "),
    "ccc": ("callout callout-ccc allow-split", "ĐỐI CHIẾU CHUẨN CCC · HELLA · R2 · "),
    "def": ("callout callout-def allow-split", "GIẢI THÍCH THUẬT NGỮ · "),
    "sec": ("callout callout-sec", "LƯU Ý BẢO MẬT · "),
    "concept": ("callout callout-concept allow-split", "PHÂN TÍCH 7 GÓC ĐỘ · "),
    "formula": ("callout callout-formula", ""),
    "objectives": ("objectives-box", "MỤC TIÊU HỌC TẬP · "),
    "summary": ("summary-box", "TÓM TẮT TRỌNG TÂM · "),
    "qa": ("callout callout-qa allow-split", ""),
}


def apply_badges(text: str) -> str:
    for pat, repl in BADGE_PATTERNS:
        text = pat.sub(repl, text)
    return text


def strip_badges_plain(text: str) -> str:
    text = re.sub(r'<span class="badge[^"]*">.*?</span>', "", text, flags=re.DOTALL)
    text = re.sub(r"\[(BẮT BUỘC HIỂU|NÊN HIỂU|KIẾN THỨC MỞ RỘNG)\]", "", text, flags=re.IGNORECASE)
    text = re.sub(r"<[^>]+>", "", text)
    return re.sub(r"\s+", " ", html.unescape(text)).strip()


def normalize_md_lists(md_text: str) -> str:
    """Chèn dòng trống trước danh sách - / 1. khi dòng ngay trước là đoạn văn, giữ nguyên fenced code."""
    lines = md_text.splitlines()
    out: list[str] = []
    in_code = False
    list_re = re.compile(r"^\s*(?:[-*+]|\d+\.)\s+")
    for line in lines:
        if line.strip().startswith("```"):
            in_code = not in_code
            out.append(line)
            continue
        if not in_code and out and list_re.match(line):
            prev = out[-1]
            if prev.strip() and not list_re.match(prev) and not prev.lstrip().startswith((">", "#", "|")):
                out.append("")
        out.append(line)
    return "\n".join(out)


def render_md_fragment(md_text: str) -> str:
    md = markdown.Markdown(
        extensions=["tables", "fenced_code", "sane_lists", "md_in_html"],
        output_format="html5",
    )
    return md.convert(normalize_md_lists(md_text))


def preprocess_and_render_chapter(md_text: str, heading_counter: list[int], toc_entries: list[dict[str, Any]]) -> str:
    """
    Chuyển một chương Markdown (+ các khối :::type, <figure class="diagram">, <svg>, <math>) thành HTML,
    đồng thời ghi nhận các heading H1/H2/H3 để tạo mục lục và PDF bookmarks.
    """
    # 1. Bảo vệ các khối HTML thô (<figure ...>...</figure> và <svg ...>...</svg> và <math ...>...</math>)
    placeholders: dict[str, str] = {}

    def stash(m: re.Match[str]) -> str:
        key = f"@@RAWBLOCK_{len(placeholders)}@@"
        placeholders[key] = m.group(0)
        return f"\n\n{key}\n\n"

    # Bảo vệ <figure class="diagram">...</figure> trước (chứa <svg>)
    text = re.sub(r"<figure\b[^>]*>.*?</figure>", stash, md_text, flags=re.DOTALL)
    text = re.sub(r"<svg\b[^>]*>.*?</svg>", stash, text, flags=re.DOTALL)
    text = re.sub(r"<math\b[^>]*>.*?</math>", stash, text, flags=re.DOTALL)

    # 2. Xử lý các khối custom :::kind Tiêu đề ... :::
    def replace_callout(m: re.Match[str]) -> str:
        kind = m.group(1).strip().lower()
        title = m.group(2).strip()
        body_md = m.group(3).strip()
        css_cls, prefix = CALLOUT_META.get(kind, ("callout", ""))
        title_html = apply_badges(html.escape(title)) if title else ""
        # Cho phép `code` trong title
        title_html = re.sub(r"`([^`]+)`", r"<code>\1</code>", title_html)
        body_html = render_md_fragment(apply_badges(body_md))
        full_title = f"{prefix}{title_html}" if title_html else prefix.rstrip(" · ")
        key = f"@@RAWBLOCK_{len(placeholders)}@@"
        block = f'<div class="{css_cls}">'
        if full_title:
            block += f'<div class="callout-title">{full_title}</div>'
        block += f'<div class="callout-body">{body_html}</div></div>'
        placeholders[key] = block
        return f"\n\n{key}\n\n"

    text = re.sub(
        r"^:::([a-zA-Z0-9_-]+)[ \t]*([^\n]*)\n(.*?)\n:::[ \t]*$",
        replace_callout,
        text,
        flags=re.MULTILINE | re.DOTALL,
    )

    # 3. Render Markdown chính
    text = apply_badges(text)
    rendered = render_md_fragment(text)

    # 4. Khôi phục các khối bảo vệ (lặp 2 lần phòng lồng nhau)
    for _ in range(2):
        for key, val in placeholders.items():
            rendered = rendered.replace(f"<p>{key}</p>", val)
            rendered = rendered.replace(key, val)

    # 5. Gắn ID tuần tự vào h1, h2, h3 và ghi nhận mục lục
    def replace_heading(m: re.Match[str]) -> str:
        level = int(m.group(1))
        inner = m.group(2).strip()
        heading_counter[0] += 1
        sec_id = f"sec-{heading_counter[0]}"
        plain = strip_badges_plain(inner)
        toc_entries.append({"level": level, "id": sec_id, "title": plain, "html": inner})
        if level == 1:
            # Tách tiền tố "Chương X:" hoặc "Phụ lục:" thành kicker đẹp
            km = re.match(r"^(Chương\s+\d+|Phụ\s+lục)\s*[:：\-–—]\s*(.+)$", inner)
            if km:
                kicker = strip_badges_plain(km.group(1))
                rest = km.group(2)
                return f'<h1 id="{sec_id}" class="chapter-title"><span class="chapter-kicker">{html.escape(kicker)}</span>{rest}</h1>'
            return f'<h1 id="{sec_id}" class="chapter-title">{inner}</h1>'
        return f'<h{level} id="{sec_id}">{inner}</h{level}>'

    rendered = re.sub(r"<h([123])>(.*?)</h\1>", replace_heading, rendered, flags=re.DOTALL)
    return rendered


def build_cover_html(spec: dict[str, Any]) -> str:
    highlights_li = "".join(f"<li>{html.escape(item)}</li>" for item in spec["cover_highlights"])
    return f"""
<section class="cover-page">
  <div>
    <div class="cover-accent-bar"></div>
    <div class="cover-tag">{html.escape(spec["volume_tag"])}</div>
    <h1 class="cover-title">{html.escape(spec["title"])}</h1>
    <p class="cover-subtitle">{html.escape(spec["subtitle"])}</p>
    <div class="cover-box">
      <h3>Nội dung chính trong tập này</h3>
      <ul>{highlights_li}</ul>
    </div>
  </div>
  <div>
    <div class="cover-legend">
      <div class="cover-legend-title">Hướng dẫn đọc nhanh theo 3 mức ưu tiên (dành cho ôn tập trước bảo vệ)</div>
      <div><span class="badge badge-must">Bắt buộc hiểu</span> Kiến thức lõi quyết định khả năng giải thích nguyên lý và trả lời câu hỏi hội đồng bảo vệ.</div>
      <div style="margin-top:4pt"><span class="badge badge-should">Nên hiểu</span> Chi tiết giao thức, cấu trúc gói tin, xử lý ngoại lệ và đối chiếu hàm trong mã nguồn R2.</div>
      <div style="margin-top:4pt"><span class="badge badge-ext">Kiến thức mở rộng</span> So sánh sâu với tiêu chuẩn thương mại CCC Digital Key v4.1.0, UWB, BLE Channel Sounding.</div>
    </div>
    <div class="cover-footer" style="margin-top:8mm">
      <div><strong>Dự án:</strong> AutoKey Lite R2 (Mô hình LED)</div>
      <div><strong>Cơ sở tham chiếu:</strong> FORVIA HELLA SCA Workshop &amp; Mã nguồn R2</div>
      <div><strong>Phiên bản:</strong> 2026</div>
    </div>
  </div>
</section>
"""


def build_toc_html(toc_entries: list[dict[str, Any]], page_map: dict[str, int] | None = None) -> str:
    items = []
    for entry in toc_entries:
        if entry["level"] > 2:
            continue
        sec_id = entry["id"]
        page_str = str(page_map[sec_id]) if (page_map and sec_id in page_map) else "--"
        items.append(
            f'<li class="toc-item lvl-{entry["level"]}">'
            f'<a class="toc-link" href="#{sec_id}">'
            f'<span class="toc-text">{html.escape(entry["title"])}</span>'
            f'<span class="toc-page-num">{page_str}</span>'
            f"</a></li>"
        )
    return (
        '<section class="toc-page">'
        '<div class="toc-heading">Mục Lục</div>'
        '<div class="toc-intro">Bấm trực tiếp vào từng đề mục để nhảy đến trang tương ứng trong tài liệu PDF. '
        'Mọi số trang tài liệu FORVIA HELLA đều dẫn theo số trang PDF của <code>Smart_Car_Access_Tai_lieu_day_du.pdf</code> '
        'hoặc slide <code>P.xx</code> của <code>SCA_Lecture_University_Session2_vi.html</code>.</div>'
        f'<ul class="toc-list">{"".join(items)}</ul>'
        "</section>"
    )


def render_html_to_pdf(browser: str, html_path: Path, pdf_path: Path) -> None:
    cmd = [
        browser,
        "--headless=new",
        "--disable-gpu",
        "--no-sandbox",
        "--no-pdf-header-footer",
        "--allow-file-access-from-files",
        f"--print-to-pdf={pdf_path}",
        html_path.as_uri(),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0 or not pdf_path.exists():
        raise RuntimeError(f"Chrome xuất PDF thất bại (rc={res.returncode}): {res.stderr}")


def extract_toc_page_numbers(pdf_path: Path, toc_entries: list[dict[str, Any]]) -> dict[str, int]:
    """
    Đọc liên kết nội bộ do Chrome tạo ra trên các trang Mục lục (trang 2 trở đi)
    để lấy số trang đích chính xác 100% của từng mục.
    """
    doc = fitz.open(pdf_path)
    toc_visible = [e for e in toc_entries if e["level"] <= 2]
    page_map: dict[str, int] = {}
    ordered_pages: list[int] = []

    # Trang 1 (index 0) là bìa; mục lục nằm từ trang 2 (index 1)
    for pno in range(1, min(len(doc), 8)):
        page = doc[pno]
        links = sorted(
            [l for l in page.get_links() if "page" in l and l.get("kind") in (fitz.LINK_GOTO, fitz.LINK_NAMED)],
            key=lambda l: (round(l["from"].y0, 1), round(l["from"].x0, 1)),
        )
        for l in links:
            target = int(l["page"]) + 1
            dest = l.get("nameddest") or ""
            if dest.startswith("sec-"):
                page_map[dest] = target
            ordered_pages.append(target)
        if len(page_map) >= len(toc_visible) or len(ordered_pages) >= len(toc_visible):
            break

    if len(page_map) < len(toc_visible) and len(ordered_pages) >= len(toc_visible):
        for entry, target_page in zip(toc_visible, ordered_pages):
            page_map.setdefault(entry["id"], target_page)

    # Dự phòng cho các mục chưa ánh xạ (tìm từ trang 3 trở đi để tránh trùng trang Mục lục)
    start_search = 2 if len(doc) > 2 else 0
    for entry in toc_entries:
        if entry["id"] not in page_map:
            needle = entry["title"][:40]
            for pno in range(start_search, len(doc)):
                if needle and doc[pno].search_for(needle):
                    page_map[entry["id"]] = pno + 1
                    break

    doc.close()
    return page_map


def inject_bookmarks_and_metadata(pdf_path: Path, spec: dict[str, Any], toc_entries: list[dict[str, Any]], page_map: dict[str, int]) -> int:
    doc = fitz.open(pdf_path)
    toc_tree: list[list[Any]] = []
    if not spec["compact"]:
        toc_tree.append([1, "Mục lục", 2])
    for entry in toc_entries:
        if entry["level"] > 2:
            continue
        pno = page_map.get(entry["id"], 1)
        toc_tree.append([entry["level"], entry["title"], pno])
    if toc_tree:
        # Đảm bảo mục đầu tiên có level 1 theo chuẩn PyMuPDF
        if toc_tree[0][0] != 1:
            toc_tree[0][0] = 1
        doc.set_toc(toc_tree)
    doc.set_metadata(
        {
            "title": f"AutoKey Lite R2 — {spec['title']}",
            "author": "Giáo trình AutoKey Lite R2 (Tham chiếu FORVIA HELLA SCA)",
            "subject": spec["subtitle"],
            "keywords": "AutoKey Lite R2, CCC Digital Key, FORVIA HELLA, BLE, NFC, SPAKE2+, CAN Bus",
        }
    )
    pages = len(doc)
    tmp_out = pdf_path.with_suffix(".tmp.pdf")
    doc.save(tmp_out, deflate=True, garbage=3)
    doc.close()
    tmp_out.replace(pdf_path)
    return pages


def build_volume(key: str, browser: str) -> None:
    spec = VOLUMES[key]
    missing = [p for p in spec["chapters"] if not p.exists()]
    if missing:
        print(f"[SKIP] {key}: thiếu tệp nguồn {[str(m) for m in missing]}")
        return

    heading_counter = [0]
    toc_entries: list[dict[str, Any]] = []
    chapters_html: list[str] = []
    for ch_path in spec["chapters"]:
        md_text = ch_path.read_text(encoding="utf-8")
        chapters_html.append(preprocess_and_render_chapter(md_text, heading_counter, toc_entries))

    css = CSS_BASE.replace("__RUNNING_TITLE__", spec["running_title"])
    if spec["compact"]:
        css += "\n@page :first { margin: 14mm 14mm 15mm 14mm; }\n@page { margin: 15mm 14mm 15mm 14mm; }\n"

    body_cls = ' class="compact"' if spec["compact"] else ""

    def assemble(page_map: dict[str, int] | None) -> str:
        if spec["compact"]:
            header = (
                '<div class="compact-header">'
                f'<div class="tag">{html.escape(spec["volume_tag"])}</div>'
                f'<h1>{html.escape(spec["title"])}</h1>'
                f'<p>{html.escape(spec["subtitle"])}</p>'
                "</div>"
            )
            content = header + "\n".join(chapters_html)
        else:
            content = build_cover_html(spec) + build_toc_html(toc_entries, page_map) + "\n".join(chapters_html)
        return (
            '<!DOCTYPE html><html lang="vi"><head><meta charset="utf-8">'
            f'<title>{html.escape(spec["title"])}</title>'
            f"<style>{css}</style></head><body{body_cls}>{content}</body></html>"
        )

    pdf_path: Path = spec["pdf"]
    pdf_path.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as td:
        td_path = Path(td)
        html_p1 = td_path / f"{key}_p1.html"
        pdf_p1 = td_path / f"{key}_p1.pdf"
        html_p1.write_text(assemble(None), encoding="utf-8")
        render_html_to_pdf(browser, html_p1, pdf_p1)

        if spec["compact"]:
            page_map = extract_toc_page_numbers(pdf_p1, toc_entries)
            # Tìm trang cho từng heading trong bản compact
            doc = fitz.open(pdf_p1)
            for entry in toc_entries:
                needle = entry["title"][:35]
                for pno in range(len(doc)):
                    if needle and doc[pno].search_for(needle):
                        page_map[entry["id"]] = pno + 1
                        break
            doc.close()
            pdf_p1.replace(pdf_path)
        else:
            page_map = extract_toc_page_numbers(pdf_p1, toc_entries)
            html_p2 = td_path / f"{key}_p2.html"
            html_p2.write_text(assemble(page_map), encoding="utf-8")
            render_html_to_pdf(browser, html_p2, pdf_path)

        # Lưu thêm bản HTML nguồn chỉnh sửa được vào src/_html để dễ kiểm tra trên trình duyệt
        html_out_dir = SRC_DIR / "_html"
        html_out_dir.mkdir(parents=True, exist_ok=True)
        (html_out_dir / f"{key}.html").write_text(assemble(page_map), encoding="utf-8")

    total_pages = inject_bookmarks_and_metadata(pdf_path, spec, toc_entries, page_map)
    size_kb = pdf_path.stat().st_size / 1024
    print(f"[OK] {pdf_path.name}: {total_pages} trang ({size_kb:.1f} KiB), {len(toc_entries)} đề mục")


def main() -> None:
    browser = find_browser()
    targets = sys.argv[1:] if len(sys.argv) > 1 else list(VOLUMES.keys())
    for t in targets:
        if t not in VOLUMES:
            raise SystemExit(f"Không nhận diện được tập '{t}'. Chọn trong: {', '.join(VOLUMES.keys())}")
        build_volume(t, browser)


if __name__ == "__main__":
    main()
