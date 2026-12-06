import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import {cmac128,workshopVerifier,vehicleFinish} from '../core/workshop-pair.mjs';
import {Manufacturer} from '../oem/server.mjs';
import { scryptSync,pbkdf2Sync } from 'node:crypto';
import { Access } from '../core/access.mjs';
import { pairOwner,command,issueGrant,rpc } from '../core/phone.mjs';
import * as w from '../core/wire.mjs';
const {OP,ACT,RC,OWNER,pake,ascii,b64,bytes,hello,publicKey,signedData}=w;
const code='04871963'; // Public fixture only.
const kdf=(i,s)=>new Uint8Array(pbkdf2Sync(i,s,100000,80,'sha256'));
const identity=()=>{const key=w.privateKey();return {pub:publicKey(key),sign:async data=>w.sign(key,data)};};
const fixture=()=>{
  const f={ms:100,db:null,failSave:false,mode:'offline',led:0,actions:[],owner:identity()};
  f.port={now:()=>f.ms,derive:kdf,load:()=>structuredClone(f.db),save:v=>{if(f.failSave)throw Error('IO');f.db=structuredClone(v);},
    submit(job){if(f.mode==='offline')return false;f.actions.push(job);f.led=job.action===ACT.UNLOCK?1:0;return true;}};
  f.boot=()=>{f.ecu=new Access(f.port);};f.boot();
  f.link=(name='ble',channel='BLE')=>async raw=>f.ecu.exchange(name,channel,raw);
  f.bind=async()=>{f.ecu.openWindow(code);await pairOwner(f.link(),f.owner,code,async pk=>{f.car=pk;},kdf);};
  f.run=(action,options={},who=f.owner,link='ble')=>command(f.link(link,options.channel),who,f.car,action,
    {wait:async ms=>{f.ms+=ms;if(f.mode==='ready' && f.ecu.bus)f.ecu.bodyResult(f.ecu.bus.token,RC.OK,f.led);f.ecu.tick();},...options});
  return f;
};
test('RFC 9383 Appendix C: both shares, points, derived keys and confirmations',()=>{
  const {inputs:i,expected:e}=JSON.parse(readFileSync(new URL('rfc9383.json',import.meta.url)));
  const hex=k=>Uint8Array.from(Buffer.from(k,'hex')), eq=(a,b)=>assert.equal(Buffer.from(a).toString('hex'),b);
  const [w0,w1]=[hex(i.w0),hex(i.w1)],L=pake.registerVerifier(w1);
  const p=pake.__clientStartWithScalar(w0,BigInt('0x'+i.x));
  const v=pake.__serverRespondWithScalar({w0,L,shareP:p.shareP},BigInt('0x'+i.y));
  const c=pake.clientFinish({w0,w1,x:p.x,shareV:v.shareV});
  eq(L,e.L);eq(p.shareP,e.shareP);eq(v.shareV,e.shareV);
  for (const side of [c,v]) {
    eq(side.Z,e.Z);eq(side.V,e.V);
    const keys=pake.deriveKeys({context:ascii(i.Context),idProver:ascii(i.idProver),idVerifier:ascii(i.idVerifier),w0,shareP:p.shareP,shareV:v.shareV,...side});
    for(const k of ['K_main','K_confirmP','K_confirmV','K_shared'])eq(keys[k],e[k]);
    eq(keys.confirmP,e.confirmP_hmacKcP_shareV);eq(keys.confirmV,e.confirmV_hmacKcV_shareP);
  }
});
test('Registration KDF independent Node PBKDF2 / scalar arithmetic, leading zero PIN',()=>{
  const salt=Uint8Array.from({length:16},(_,i)=>i), args=[code,w.proverId,w.verifierId];
  const input=Buffer.concat(args.map(x=>{const d=Buffer.from(x),l=Buffer.alloc(8);l.writeBigUInt64LE(BigInt(d.length));return Buffer.concat([l,d]);}));
  const raw=kdf(input,salt),actual=w.registration(code,salt);
  const order=0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551n;
  for(const [i,key] of ['w0','w1'].entries())assert.equal(BigInt('0x'+Buffer.from(actual[key]).toString('hex')),BigInt('0x'+Buffer.from(raw.slice(i*40,i*40+40)).toString('hex'))%order);
});
test('Physical window, wrong PIN, three attempts, expiry and migration gate',async()=>{
  const f=fixture();f.port.legacy=true;
  assert.throws(()=>f.ecu.openWindow(code),/MIGRATION/);f.ecu.openWindow(code,true);
  for(let n=0;n<3;n++){await assert.rejects(pairOwner(f.link(),f.owner,'00000000',()=>{},kdf),/WRONG_CODE/);f.ecu.disconnect('ble');}
  await assert.rejects(pairOwner(f.link(),f.owner,code,()=>{},kdf));assert.equal(f.db.owner,null);
  f.ecu.openWindow(code,true);f.ms+=60000;await assert.rejects(pairOwner(f.link(),f.owner,code,()=>{},kdf));
});
test('Commit, lost receipt recovery by proof, reboot, old session, second Owner',async()=>{
  const f=fixture();f.ecu.openWindow(code);
  const send=async raw=>{const reply=await f.link()(raw);if(raw[1]===OP.BIND)throw Error('lost receipt');return reply;};
  await assert.rejects(pairOwner(send,f.owner,code,pk=>{f.car=pk;},kdf),/lost receipt/);
  assert.ok(f.db.owner);f.boot();assert.equal((await f.run(ACT.CHECK_OWNER)).code,RC.OK);
  assert.throws(()=>f.ecu.openWindow(code),/OWNER_EXISTS/);
  await assert.rejects(rpc(f.link(),OP.PROOF,new Uint8Array(64)));
});
test('Disconnect or storage failure during pairing keeps orphan registration out',async()=>{
  for(const failure of ['disconnect','storage']){
    const f=fixture();f.ecu.openWindow(code);
    await assert.rejects(pairOwner(f.link(),f.owner,code,()=>{if(failure==='disconnect')f.ecu.disconnect('ble');else f.failSave=true;},kdf));
    f.failSave=false;f.boot();assert.equal(f.db.owner,null);
  }
});
test('BLE: unavailable, confirmed, and LED changed with lost reply',async()=>{
  const f=fixture();await f.bind();
  assert.equal((await f.run(ACT.UNLOCK)).code,RC.CAN_NOT_READY);assert.equal(f.actions.length,0);
  f.mode='ready';let r=await f.run(ACT.UNLOCK);assert.equal(r.code,RC.OK);assert.equal(r.request,f.actions.at(-1).request);
  await f.run(ACT.LOCK);assert.equal(f.led,0);
  f.mode='loss';r=await f.run(ACT.UNLOCK);assert.equal(r.code,RC.UNKNOWN);assert.equal(f.led,1);
  assert.equal(f.ecu.bodyResult(r.request,RC.OK,1),false);
});
test('Signed Friend grant, wrong key, time bounds, command scope and durable revoke',async()=>{
  const f=fixture();await f.bind();f.mode='ready';
  const friend=identity(),other=identity(),start=1800000000;
  const {grant}=await issueGrant(f.owner,f.car,friend.pub,ACT.UNLOCK,start,start+60);
  const run=action=>f.run(action,{grant},friend,'friend');
  assert.equal((await run(ACT.UNLOCK)).code,RC.CLOCK);
  assert.equal((await f.run(ACT.TIME,{arg:w.u32(start-1)})).code,RC.OK);
  assert.equal((await run(ACT.UNLOCK)).code,RC.EARLY);
  f.ms+=1000;assert.equal((await run(ACT.UNLOCK)).code,RC.OK);
  assert.equal((await run(ACT.START)).code,RC.DENIED);
  await assert.rejects(f.run(ACT.UNLOCK,{grant},other,'friend'),/WRONG_GRANT/);
  const [payload,signature]=w.unpack(grant);
  const altered=signature.slice();altered[0]^=1;
  await assert.rejects(rpc(f.link('friend'),OP.PRESENT,bytes(payload,altered)),/INVALID_GRANT/);
  const wrongCar=await issueGrant(f.owner,other.pub,friend.pub,ACT.UNLOCK,start,start+60);
  await assert.rejects(rpc(f.link('friend'),OP.PRESENT,bytes(...w.unpack(wrongCar.grant))),/WRONG_CAR/);
  f.ms+=60000;assert.equal((await run(ACT.UNLOCK)).code,RC.EXPIRED);
  const gid=w.grantFields(w.unpack(grant)[0]).id;
  assert.equal((await f.run(ACT.REVOKE,{arg:gid})).code,RC.OK);f.boot();
  assert.equal((await run(ACT.UNLOCK)).code,RC.REVOKED);
});
test('Unknown owner and stale transport cannot dispatch; ambiguous storage requires restart',async()=>{
  const f=fixture();
  await assert.rejects(rpc(f.link('tap','NFC'),OP.BEGIN,hello(ACT.UNLOCK)),/NO_OWNER/);
  await f.bind();const newOwner=identity();f.db.owner=b64.encode(newOwner.pub);f.boot();
  await assert.rejects(rpc(f.link('tap','NFC'),OP.PROOF,new Uint8Array(64)),/NO_CHALLENGE/);
  assert.equal((await f.run(ACT.UNLOCK,{channel:'NFC'},f.owner,'tap')).code,RC.UNKNOWN);
  f.port.active=()=>false;
  await assert.rejects(rpc(f.link(),OP.INFO),/STALE_LINK/);assert.equal(f.actions.length,0);
  f.port.active=()=>true;f.failSave=true;
  assert.equal((await f.run(ACT.TIME,{arg:w.u32(1800000000)},newOwner)).code,RC.STORAGE);
  await assert.rejects(rpc(f.link(),OP.INFO),/RECOVERY_REQUIRED/);
});
test('NFC Owner unlock, per-channel proofs, stale challenge and overlapping requests',async()=>{
  const f=fixture();await f.bind();f.mode='ready';
  await f.run(ACT.LOCK);f.ecu.disconnect('ble');
  assert.equal((await f.run(ACT.UNLOCK,{channel:'NFC'},f.owner,'card')).code,RC.OK);
  const begin=hello(ACT.UNLOCK),send=f.link('card','NFC');
  const ch=await rpc(send,OP.BEGIN,begin);
  const tx=w.transaction(f.car,'BLE',begin,ch.slice(0,16));
  await assert.rejects(rpc(send,OP.PROOF,await f.owner.sign(signedData('phone',tx))),/INVALID_PROOF/);
  await assert.rejects(rpc(send,OP.PROOF,new Uint8Array(64)));assert.equal(f.actions.length,2);
  const other=f.link('ble','BLE'),msg=hello(ACT.UNLOCK);
  const c=await rpc(other,OP.BEGIN,msg);
  await rpc(other,OP.PROOF,await f.owner.sign(signedData('phone',w.transaction(f.car,'BLE',msg,c.slice(0,16)))));
  assert.equal((await f.run(ACT.UNLOCK,{channel:'NFC'},f.owner,'card')).code,RC.BUSY);
  f.ecu.disconnect('ble');f.ms+=301;f.ecu.tick();assert.equal(f.ecu.bus,null);
});

test('NFC commissioning requires a different activation and surviving candidate after reboot',async()=>{
  const f=fixture();f.ecu.openWindow(code);let pinned;
  const link=f.link('first','NFC');
  await pairOwner(link,f.owner,code,pk=>{pinned=pk;},kdf,'NFC');
  assert.equal(f.db.owner,null);assert.equal(f.db.staged.key,b64.encode(f.owner.pub));
  await assert.rejects(command(link,f.owner,pinned,ACT.CHECK_OWNER,{channel:'NFC'}));
  f.boot();
  await assert.rejects(command(f.link('intruder','NFC'),identity(),pinned,ACT.CHECK_OWNER,{channel:'NFC'}).then(r=>{if(r.code!==RC.OK)throw Error('NOT_ACTIVE');}));
  assert.equal(f.db.owner,null);assert.equal(f.actions.length,0);
  const second=f.link('second','NFC');await assert.rejects(command(second,f.owner,pinned,ACT.UNLOCK,{channel:'NFC'}),/SECOND_TAP/);
  assert.equal((await command(second,f.owner,pinned,ACT.CHECK_OWNER,{channel:'NFC'})).code,RC.OK);
  f.boot();assert.equal(f.db.staged,null);assert.equal(f.db.owner,b64.encode(f.owner.pub));
  assert.equal((await command(f.link('recovery','NFC'),f.owner,pinned,ACT.CHECK_OWNER,{channel:'NFC'})).code,RC.OK);
});

test('Workshop P.76: independent scrypt/scalars, RFC 4493 CMAC and published P-256 server shares',()=>{
  const raw=scryptSync(code,Buffer.alloc(16),80,{N:4096,r:8,p:1}),order=0xffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551n;
  const g=workshopVerifier(code,new Uint8Array(16));
  for(const [i,k] of [g.w0,g.w1].entries()){
    const expected=BigInt('0x'+raw.subarray(i*40,i*40+40).toString('hex'))%(order-1n)+1n;
    assert.equal(BigInt('0x'+Buffer.from(k).toString('hex')),expected);
  }
  const hex=s=>new Uint8Array(Buffer.from(s,'hex'));
  const mac=cmac128(hex('2b7e151628aed2a6abf7158809cf4f3c'),hex('6bc1bee22e409f96e93d7e117393172a'));
  assert.equal(Buffer.from(mac).toString('hex'),'070a16b46b4d4144f79bdd9dd04a287c');
  const v=JSON.parse(readFileSync(new URL('rfc9383.json',import.meta.url))),p=v.inputs,e=v.expected;
  const points=vehicleFinish({w0:hex(p.w0),L:hex(e.L??p.L)},{y:hex(p.y)},hex(e.shareP));
  assert.deepEqual(points.Z,hex(e.Z));assert.deepEqual(points.V,hex(e.V));
});
test('OEM attempts survive re-opening and reboot; minting a new verifier restores pairing',async()=>{
  const f=fixture(),m=new Manufacturer(':memory:');try{
    const token=m.account('o');f.port.factory=m.provision('lab','o',b64.encode(f.ecu.car));f.boot();
    const {pin}=m.request(token,{car:'lab',op:'pin'});
    for(let attempt=1;attempt<=3;attempt++){
      f.ecu.openVerifier();await assert.rejects(pairOwner(f.link(),f.owner,pin==='12345678'?'99999999':'12345678',()=>{}),/WRONG_CODE/);
      f.boot();assert.equal(f.db.tries.used,attempt);
    }
    assert.throws(()=>f.ecu.openVerifier(),/REISSUE_VERIFIER/);
    f.port.factory=m.provision('lab','o',b64.encode(f.ecu.car),true);f.boot();f.ecu.openVerifier();
    const order=[];await pairOwner(raw=>{order.push(raw[1]);return f.link()(raw);},f.owner,m.request(token,{car:'lab',op:'pin'}).pin,()=>{},undefined,'BLE',true);
    assert.deepEqual(order,[OP.INFO,OP.OFFER,OP.SHARE,OP.CONFIRM,OP.BIND]);assert.ok(f.db.awaitTracking);
  }finally{m.db.close();}
});
