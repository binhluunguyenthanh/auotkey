import { p256 } from '@noble/curves/p256';
import { sha256 } from '@noble/hashes/sha256';
import { hkdf } from '@noble/hashes/hkdf';
import { pbkdf2 } from '@noble/hashes/pbkdf2';
import { gcm } from '@noble/ciphers/aes';
import { base64urlnopad as b64 } from '@scure/base';
import { p256 as pake } from '@cipherman/pake-js/spake2plus';

export { b64, pake, sha256 };
export const OP = Object.freeze({ INFO:1, SHARE:2, CONFIRM:3, BIND:4, PRESENT:5, BEGIN:6, PROOF:7, POLL:8, OEM_EVENT:9, STATUS:10, ACTIVATE:11, FIRST_USE:12, OFFER:13 });
export const ACT = Object.freeze({ LOCK:1, UNLOCK:2, START:4, TIME:16, REVOKE:17, CHECK_OWNER:18, TAP_RESULT:19 });
export const RC = Object.freeze({ OK:0, ALREADY:1, DENIED:2, EXPIRED:3, CLOCK:4, REVOKED:5, CAN_NOT_READY:6, UNKNOWN:7, PENDING:8, BUSY:9, EARLY:10, STORAGE:11, BODY_FAULT:12, CONDITIONS:13 });
export const OWNER = new Uint8Array(16);
export const ascii = s => Uint8Array.from(s, c => c.charCodeAt(0));
export const bytes = (...parts) => {
  const out = new Uint8Array(parts.reduce((size, part) => size + part.length, 0));
  let offset = 0;
  for (const part of parts) { out.set(part, offset); offset += part.length; }
  return out;
};
export function check(condition, error = 'BAD_FRAME') { if (!condition) throw Error(error); }
export function fixed(data, size) { check(data instanceof Uint8Array && data.length === size); return data; }
export function same(a, b) { return a.length === b.length && pake.verifyConfirmation(a, b); }
export function random(size) { return globalThis.crypto.getRandomValues(new Uint8Array(size)); }
export function wipe(...items) { for (const item of items) item?.fill?.(0); }
let nativeEc = null;
export function setNativeEc(impl) { nativeEc = impl; }
const toBig = raw => raw.reduce((v, b) => (v << 8n) + BigInt(b), 0n);
export function publicKey(key) { return nativeEc ? nativeEc.mul(fixed(key, 32), null) : p256.getPublicKey(key, false); }
export function validKey(key) { fixed(key,65); check(key[0]===4); p256.ProjectivePoint.fromHex(key).assertValidity(); return key; }
export function ecMul(scalar, point = null) {
  fixed(scalar, 32);
  if (nativeEc) return nativeEc.mul(scalar, point ? validKey(point) : null);
  const base = point ? p256.ProjectivePoint.fromHex(validKey(point)) : p256.ProjectivePoint.BASE;
  return base.multiply(toBig(scalar)).toRawBytes(false);
}
export function ecMulAdd(s1, p1, s2, p2, subtract = false) {
  fixed(s1, 32); fixed(s2, 32); validKey(p2); if (p1) validKey(p1);
  if (nativeEc) return nativeEc.mulAdd(s1, p1, s2, p2, subtract);
  const a = (p1 ? p256.ProjectivePoint.fromHex(p1) : p256.ProjectivePoint.BASE).multiply(toBig(s1));
  const b = p256.ProjectivePoint.fromHex(p2).multiply(toBig(s2));
  const r = subtract ? a.subtract(b) : a.add(b);
  return r.equals(p256.ProjectivePoint.ZERO) ? null : r.toRawBytes(false);
}
export function privateKey() { return p256.utils.randomPrivateKey(); }
export function id(key) { return sha256(key).slice(0,16); }
export function u32(n) { check(Number.isInteger(n) && n>=0 && n<=0xffffffff); const out=new Uint8Array(4); new DataView(out.buffer).setUint32(0,n); return out; }
export function number(b) { fixed(b,4); return new DataView(b.buffer,b.byteOffset,4).getUint32(0); }
export function packet(op, ...parts) { const out=bytes(Uint8Array.of(0xa2,op),...parts); check(out.length<=180); return out; }
export function readPacket(data) { check(data instanceof Uint8Array && data.length>=2 && data.length<=180 && data[0]===0xa2); return [data[1],data.slice(2)]; }
export function jwsInput(payload) { return ascii('eyJhbGciOiJFUzI1NiJ9.'+b64.encode(payload)); }
export function sign(secret,payload) {
  const digest = sha256(jwsInput(payload));
  return nativeEc ? nativeEc.sign(fixed(secret, 32), digest) : p256.sign(digest, secret).toCompactRawBytes();
}
export function verify(key,payload,sig) {
  try {
    const pub = validKey(key), raw = fixed(sig, 64), digest = sha256(jwsInput(payload));
    return nativeEc ? nativeEc.verify(pub, digest, raw) : p256.verify(raw, digest, pub, {lowS:false});
  } catch { return false; }
}
export function compact(payload,sig) { return 'eyJhbGciOiJFUzI1NiJ9.'+b64.encode(payload)+'.'+b64.encode(fixed(sig,64)); }
export function unpack(token) {
  const parts=token.split('.'); check(parts.length===3 && parts[0]==='eyJhbGciOiJFUzI1NiJ9');
  return [b64.decode(parts[1]),fixed(b64.decode(parts[2]),64)];
}
export const proverId=ascii('Owner'), verifierId=ascii('Access');
function lengthPrefix(data) { return bytes(Uint8Array.of(data.length,0,0,0,0,0,0,0),data); }
export function registration(code,salt,derive) {
  check(/^[0-9]{8}$/.test(code),'INVALID_CODE'); fixed(salt,16);
  const input=bytes(lengthPrefix(ascii(code)),lengthPrefix(proverId),lengthPrefix(verifierId));
  const out=derive ? derive(input,salt) : pbkdf2(sha256,input,salt,{c:100000,dkLen:80});
  try { return pake.deriveScalars(fixed(out,80)); } finally { wipe(input,out); }
}
export function context(car,salt,channel='BLE') { check(['BLE','NFC'].includes(channel)); return bytes(ascii('AKL2/Owner/'+channel+'/'),validKey(car),fixed(salt,16)); }
export function box(key,ctx,direction,data,open=false) {
  const derived=hkdf(sha256,key,sha256(ctx),ascii('AKL2/'+direction),32);
  const nonce=open?data.slice(0,12):random(12);
  try { const cipher=gcm(derived,nonce,ctx); return open?cipher.decrypt(data.slice(12)):bytes(nonce,cipher.encrypt(data)); }
  finally { wipe(derived); }
}
export function claims(car,friend,grantId,mask,start,end) {
  check(mask>0 && !(mask&~7) && end>start && !same(grantId,OWNER));
  return bytes(ascii('G2'),id(car),fixed(grantId,16),validKey(friend),Uint8Array.of(mask),u32(start),u32(end));
}
export function grantFields(data) {
  fixed(data,108); check(data[0]===71 && data[1]===50);
  const grant={car:data.slice(2,18),id:data.slice(18,34),key:validKey(data.slice(34,99)),mask:data[99],start:number(data.slice(100,104)),end:number(data.slice(104,108))};
  check(grant.mask>0 && !(grant.mask&~7) && grant.end>grant.start && !same(grant.id,OWNER)); return grant;
}
export function hello(action,grant=OWNER,arg=new Uint8Array()) {
  return bytes(Uint8Array.of(action),fixed(grant,16),random(16),arg);
}
export function parseHello(body) {
  const action=body[0], length=[ACT.REVOKE,ACT.TAP_RESULT].includes(action)?16:action===ACT.TIME?4:0;
  check(Object.values(ACT).includes(action) && body.length===33+length);
  return {action,grant:body.slice(1,17),arg:body.slice(33)};
}
export function transaction(car,channel,begin,nonce) {
  check(channel==='BLE'||channel==='NFC'); return bytes(ascii('AKL2/'+channel+'/'),id(car),begin,fixed(nonce,16));
}
export function signedData(kind,transcript,data=new Uint8Array()) { return bytes(ascii('AKL2/'+kind+'/'),sha256(transcript),data); }
