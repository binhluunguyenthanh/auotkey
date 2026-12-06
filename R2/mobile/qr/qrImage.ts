// QR encoder vendored locally from the MIT-licensed qrcode-terminal QRCode core.
// Encoding happens entirely on-device; the credential JSON (including K) is never sent to a QR service.
// @ts-ignore The vendored JavaScript module intentionally has no declaration file.
import QRCode from './qr-vendor/index.mjs';
// @ts-ignore The vendored JavaScript module intentionally has no declaration file.
import QRErrorCorrectLevel from './qr-vendor/QRErrorCorrectLevel.mjs';

export function createQrSvgDataUrl(text: string): string {
  const bytes = new TextEncoder().encode(text);
  if (bytes.length > 1024) throw new Error('QR_PAYLOAD_TOO_LARGE');

  const qr = new QRCode(0, QRErrorCorrectLevel.M);
  qr.addData(text);
  qr.make();

  const count: number = qr.getModuleCount();
  const quiet = 4;
  const size = count + quiet * 2;
  const path: string[] = [];
  for (let row = 0; row < count; row += 1) {
    for (let col = 0; col < count; col += 1) {
      if (qr.isDark(row, col)) {
        path.push(`M${col + quiet},${row + quiet}h1v1h-1z`);
      }
    }
  }

  const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${size} ${size}" shape-rendering="crispEdges"><rect width="100%" height="100%" fill="#fff"/><path d="${path.join('')}" fill="#000"/></svg>`;
  return `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svg)}`;
}
