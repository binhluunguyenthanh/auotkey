import {workshopVerifier,ceremonyKeys,ceremonyContext,parameters} from './workshop-pair.mjs';
import {OP,RC,OWNER,b64,bytes,box,check,claims,compact,context,fixed,grantFields,hello,id,
  packet,pake,proverId,random,readPacket,registration,same,sha256,signedData,transaction,
  unpack,validKey,verifierId,verify,wipe} from './wire.mjs';

export async function rpc(send,op,body=new Uint8Array()) {
  const [reply,value]=readPacket(await send(packet(op,body)));
  check(reply===(op|128),'UNEXPECTED_RESPONSE'); return value;
}
export async function pairOwner(send,identity,code,saveCandidate,derive,channel='BLE',requireWorkshop=false) {
  const info=fixed(await rpc(send,OP.INFO),82);
  const workshop=info[65]===3;check(workshop || (!requireWorkshop && info[65]===1),'WINDOW_CLOSED');
  const car=validKey(info.slice(0,65)),salt=info.slice(66);
  const ctx=workshop?ceremonyContext(car,salt,channel):context(car,salt,channel);
  const {w0,w1}=workshop?workshopVerifier(code,salt):registration(code,salt,derive);
  let start,finish,keys;
  try {
    let shareV,proof;
    if(workshop){
      const offer=fixed(await rpc(send,OP.OFFER),71);check(same(offer.slice(0,6),parameters),'UNSUPPORTED_PARAMETERS');
      shareV=validKey(offer.slice(6));start=pake.clientStart(w0);proof=fixed(await rpc(send,OP.SHARE,start.shareP),16);
    }else{
      start=pake.clientStart(w0);const response=fixed(await rpc(send,OP.SHARE,start.shareP),97);
      shareV=validKey(response.slice(0,65));proof=response.slice(65);
    }
    finish=pake.clientFinish({w0,w1,x:start.x,shareV});
    if(workshop){
      const k=ceremonyKeys(ctx,w0,start.shareP,shareV,finish);keys={confirmV:k.M1,confirmP:k.M2,K_shared:k.shared};
    }else keys=pake.deriveKeys({context:ctx,idProver:proverId,idVerifier:verifierId,w0,shareP:start.shareP,shareV,...finish});
    check(same(keys.confirmV,proof),'WRONG_CODE');await rpc(send,OP.CONFIRM,keys.confirmP);
    // Persist the pinned car before the only write that can commit on Access.
    await saveCandidate(car);
    const receipt=await rpc(send,OP.BIND,box(keys.K_shared,ctx,'bind',identity.pub));
    check(same(box(keys.K_shared,ctx,'receipt',receipt,true),sha256(identity.pub)),'BAD_RECEIPT');
    return car;
  } finally {
    wipe(w0,w1,start?.x,finish?.Z,finish?.V,keys?.K_shared,keys?.K_main,keys?.K_confirmP,keys?.K_confirmV,keys?.confirmP,keys?.confirmV);
  }
}
export async function issueGrant(identity,car,friend,mask,start,end) {
  const data=claims(car,friend,random(16),mask,start,end);
  return {car:b64.encode(car),grant:compact(data,await identity.sign(data))};
}
export async function command(send,identity,car,action,{grant,arg,channel='BLE',wait=ms=>new Promise(r=>setTimeout(r,ms))}={}) {
  let grantId=OWNER;
  if (grant) {
    const [payload,sig]=unpack(grant),g=grantFields(payload);
    check(same(g.key,identity.pub) && same(g.car,id(car)),'WRONG_GRANT');
    await rpc(send,OP.PRESENT,bytes(payload,sig)); grantId=g.id;
  }
  const begin=hello(action,grantId,arg);
  const challenge=fixed(await rpc(send,OP.BEGIN,begin),80);
  const nonce=challenge.slice(0,16),tx=transaction(car,channel,begin,nonce);
  check(verify(car,signedData('car',tx),challenge.slice(16)),'WRONG_CAR');
  const proof=await identity.sign(signedData('phone',tx));
  const request=b64.encode(nonce);
  try {
    let response=await rpc(send,OP.PROOF,proof);
    for (let n=0;n<12;n++) {
      fixed(response,66);
      const data=response.slice(0,2);
      check(verify(car,signedData('result',tx,data),response.slice(2)),'BAD_RESULT');
      if (data[0]!==RC.PENDING) return {code:data[0],state:data[1],request};
      await wait(80); response=await rpc(send,OP.POLL,nonce);
    }
  } catch { /* An operation may already have reached Body. */ }
  return {code:RC.UNKNOWN,state:null,request};
}
