import {p256} from '@noble/curves/p256';
import {scrypt} from '@noble/hashes/scrypt';
import {CMAC} from '@stablelib/cmac';
import {AES} from '@stablelib/aes';
import {ascii,bytes,check,context,ecMul,ecMulAdd,fixed,pake,privateKey,proverId,u32,validKey,verifierId,wipe} from './wire.mjs';

const order=p256.CURVE.n;
const ONE=Uint8Array.from({length:32},(_,i)=>i===31?1:0);
const int=raw=>raw.reduce((v,b)=>(v<<8n)+BigInt(b),0n);
const scalar=raw=>Uint8Array.from(((int(raw)%(order-1n))+1n).toString(16).padStart(64,'0').match(/../g),b=>parseInt(b,16));
export const parameters=bytes(u32(4096),Uint8Array.of(8,1));
export function workshopVerifier(pin,salt){
  check(/^\d{8}$/.test(pin),'INVALID_CODE');fixed(salt,16);
  const input=ascii(pin),out=scrypt(input,salt,{N:4096,r:8,p:1,dkLen:80});
  try{
    const w0=scalar(out.slice(0,40)),w1=scalar(out.slice(40));
    check(int(w0)!==int(w1),'REISSUE_VERIFIER');return {w0,w1};
  }finally{wipe(input,out);}
}
export function vehicleOffer(w0){
  const y=privateKey();
  const shareV=ecMulAdd(y,null,w0,pake.N_BYTES,false);
  check(shareV,'INVALID_SHARE');
  return {y,shareV};
}
export function vehicleFinish(w,offer,shareP){
  const unmasked=ecMulAdd(ONE,validKey(shareP),w.w0,pake.M_BYTES,true);
  check(unmasked,'INVALID_SHARE');
  return {Z:ecMul(offer.y,unmasked),V:ecMul(offer.y,w.L)};
}
export function cmac128(key,input){
  const cipher=new AES(fixed(key,16)),mac=new CMAC(cipher);
  try{return mac.update(input).digest();}finally{mac.clean();cipher.clean();}
}
export const ceremonyContext=(car,salt,channel)=>bytes(ascii('AKL/workshop/1/'),context(car,salt,channel),parameters);
export function ceremonyKeys(ctx,w0,X,Y,points){
  // Workshop P.76 gives the confirmation inputs and scalar rule. The lab transcript
  // and key schedule here are explicitly versioned until a normative vector is available.
  const k=pake.deriveKeys({context:ctx,idProver:proverId,idVerifier:verifierId,w0,shareP:X,shareV:Y,...points});
  try{return {M1:cmac128(k.K_confirmV.subarray(0,16),X),M2:cmac128(k.K_confirmP.subarray(0,16),Y),shared:k.K_shared};}
  finally{wipe(k.K_confirmP,k.K_confirmV,k.K_main,k.confirmP,k.confirmV);}
}
