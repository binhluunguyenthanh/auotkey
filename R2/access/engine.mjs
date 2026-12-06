import { Access } from '../core/access.mjs';
import { b64, check, setNativeEc } from '../core/wire.mjs';
const host=globalThis.AKL;
const buf=u=>u.slice().buffer;
if(host.ecMul && host.ecMulAdd && host.ecSign && host.ecVerify){
  setNativeEc({
    mul:(s,p)=>new Uint8Array(host.ecMul(buf(s),p?buf(p):null)),
    mulAdd:(s1,p1,s2,p2,sub)=>{
      const r=host.ecMulAdd(buf(s1),p1?buf(p1):null,buf(s2),buf(p2),!!sub);
      return r?new Uint8Array(r):null;
    },
    sign:(d,h)=>new Uint8Array(host.ecSign(buf(d),buf(h))),
    verify:(q,h,s)=>!!host.ecVerify(buf(q),buf(h),buf(s))
  });
}
const port={
  load:()=>{const v=host.load(); return v===null?null:JSON.parse(v);},
  save:v=>host.save(JSON.stringify(v)), now:()=>host.now(), legacy:host.legacy(),
  derive:(input,salt)=>new Uint8Array(host.derive(input.buffer,salt.buffer)),
  active:(link,channel)=>host.active(Number(link),channel==='BLE'),
  submit:job=>host.submit(job.token,job.action,job.role==='owner'?1:2)
};
port.factory=JSON.parse(host.factory());
if(host.publicKey)port.publicKey=key=>new Uint8Array(host.publicKey(key.slice().buffer));
const access=new Access(port);
globalThis.aklEvent=function(kind,link,value,extra) {
  if(kind==='identity')return b64.encode(access.car);
  if (kind==='close') {access.disconnect(link);return '';}
  if (kind==='tick') {access.tick();return '';}
  if (kind==='window') {
    if (access.state.owner) return 'BOND';
    access.openVerifier(value==='migrate');return 'OEM';
  }
  if (kind==='closeWindow') {access.cancelPair(true);return '';}
  if (kind==='body') {
    const [code,state,at]=extra.split(',').map(Number);
    access.bodyResult(value,code,state,at); return '';
  }
  // A fixed peer lease is issued by the native BLE or reader transport.
  check(kind==='BLE'||kind==='NFC');
  const raw=Uint8Array.from(value.match(/../g)??[],p=>parseInt(p,16));
  return Array.from(access.exchange(link,kind,raw),b=>b.toString(16).padStart(2,'0')).join('');
};
