import {ACT,OP,OWNER,b64,box,bytes,check,ecMul,fixed,hello,id,packet,privateKey,publicKey,random,readPacket,same,sha256,sign,signedData,validKey,wipe} from './wire.mjs';

// Reader control commands are internal to the Access worker. Only RF APDUs leave the board.
export function readerCommand(ecu,lease,s,frame){
  const step=frame[1],body=frame.slice(2);
  const reply=(...p)=>bytes(Uint8Array.of(0xa3,step),...p);
  const ap=(op,data)=>readPacket(ecu.exchange(lease,'NFC',packet(op,data)))[1];
  if(step===1){
    check(body.length<=1 && (!body.length || body[0]===7) && !s.rf,'ALREADY_SELECTED');
    const purpose=body[0]??1;
    const eph=privateKey(),offer=bytes(Uint8Array.of(purpose),publicKey(eph),random(16));
    s.rf={eph,offer,step:2};return reply(offer);
  }
  const r=s.rf;check(r && r.step===step,'RF_ORDER');
  if(step===2){
    fixed(body,98);const peer=validKey(body.slice(0,65));r.begin=body.slice(65);check(r.begin[0]===(r.offer[0]===7?ACT.CHECK_OWNER:ACT.UNLOCK));
    if(r.offer[0]===7)check(same(r.begin.slice(1,17),OWNER),'OWNER_REQUIRED');
    r.ctx=bytes(r.offer,body);r.secret=ecMul(r.eph,peer).slice(1,33);wipe(r.eph);s.rfHash=sha256(r.ctx);
    r.friend=!same(r.begin.slice(1,17),OWNER);r.step=r.friend?3:4;
    return reply(Uint8Array.of(r.friend?1:0),sign(ecu.key,signedData('reader',r.ctx)));
  }
  if(step===3){
    ap(OP.PRESENT,box(r.secret,r.ctx,'rf-grant',body,true));r.step=4;return reply();
  }
  if(step===4){
    fixed(body,0);const challenge=ap(OP.BEGIN,r.begin);r.nonce=challenge.slice(0,16);r.step=5;
    return reply(box(r.secret,r.ctx,'rf-car',challenge));
  }
  let result;
  if(step===5){result=ap(OP.PROOF,box(r.secret,r.ctx,'rf-phone',body,true));r.step=6;}
  else{check(step===6);fixed(body,0);result=ap(OP.POLL,r.nonce);}
  if(result[0]===8)return reply(Uint8Array.of(0));
  r.step=0;const final=box(r.secret,r.ctx,'rf-result',result);wipe(r.secret);return reply(Uint8Array.of(1),final);
}
