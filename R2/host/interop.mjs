import {Manufacturer,serve} from '../oem/server.mjs';
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { Access } from '../core/access.mjs';
import { command,pairOwner,rpc,issueGrant } from '../core/phone.mjs';
import {ACT,OP,RC,b64,bytes,packet,signedData,u32,unpack} from '../core/wire.mjs';
function peer(program,args){
  const proc=spawn(program,args,{stdio:['pipe','pipe','inherit']});
  const lines=createInterface({input:proc.stdout})[Symbol.asyncIterator]();
  return {proc,write:s=>proc.stdin.write(s+'\n'),read:async()=>{const r=await lines.next();if(r.done)throw Error('Fixture stopped');return r.value;},
    async call(s){this.write(s);return this.read();}};
}
const [java,classes,reader]=process.argv.slice(2);
const javaPeer=()=>peer(java,['-cp',classes,'com.autokeylite.r2.CardPeer']);
const ownerCard=javaPeer(),friendCard=javaPeer(),rf=peer(reader,[]),body=peer(process.argv[5],[]);
let card=ownerCard,bluetooth=true;const oem=new Manufacturer(':memory:'),server=serve(oem);
await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
const account=oem.account('owner'),friendAccount=oem.account('friend');
async function api(bearer,op,data={}){
  const r=await fetch('http://127.0.0.1:'+server.address().port+'/v1',{method:'POST',
    headers:{Authorization:'Bearer '+bearer,'Content-Type':'application/json'},body:JSON.stringify({car:'LED01',op,...data})});
  const j=await r.json();if(!r.ok)throw Error(j.error);return j;
}
const hex=b=>Buffer.from(b).toString('hex');
let now=10,db=null,count=0,failAt=0,apdus=0,selected=false;
try{
  let job,seq=0;
  const port={load:()=>db,save:v=>db=structuredClone(v),now:()=>now,submit:j=>{job=j;count++;return true;}};
  let access=new Access(port);
  port.factory=oem.provision('LED01','owner',b64.encode(access.car));access=new Access(port);
  const identity=async peer=>({pub:Uint8Array.from(Buffer.from(await peer.call('KEY'),'hex')),
    sign:async data=>Uint8Array.from(Buffer.from(await peer.call('SIGN '+hex(data)),'hex'))});
  const owner=await identity(ownerCard),friend=await identity(friendCard);assert.notDeepEqual(owner.pub,friend.pub);
  const ble=raw=>{assert.ok(bluetooth);return access.exchange('ble','BLE',raw);};
  const lookup=token=>command(ble,owner,access.car,ACT.TAP_RESULT,{arg:b64.decode(token)});
  const applyBody=async()=>{
    const result=await body.call([7,++seq,job.action,job.role==='owner'?1:2].join(' '));
    const [generation,transaction,rc,state]=result.split(' ').map(Number);assert.equal(generation,7);assert.equal(transaction,seq);
    assert.equal(access.bodyResult(job.token,rc,state),true);return {rc,state};
  };
  await assert.rejects(api(friendAccount,'pin'),/NO_ACCESS/);const {pin}=await api(account,'pin');access.openVerifier();
  await assert.rejects(pairOwner(ble,owner,pin==='00000000'?'99999999':'00000000',()=>{}),/WRONG_CODE/);access.disconnect('ble');
  await assert.rejects(pairOwner(raw=>{const r=ble(raw);if(raw[1]===OP.BIND)throw Error('lost receipt');return r;},owner,pin,
    async car=>assert.equal(await card.call('CAR '+hex(car)),'OK')),/lost receipt/);
  access=new Access(port);assert.equal((await command(ble,owner,access.car,ACT.CHECK_OWNER)).code,RC.OK);
  assert.throws(()=>access.openVerifier(),/OWNER_EXISTS/);const receipt=await rpc(ble,OP.STATUS);
  assert.equal(access.state.awaitTracking,true);
  await assert.rejects(rpc(ble,OP.ACTIVATE,new Uint8Array(64)),/INVALID_TRACKING_RECEIPT/);
  const finish=await api(account,'enrolled',{receipt:b64.encode(receipt)});
  await rpc(ble,OP.ACTIVATE,b64.decode(finish.activation));await assert.rejects(api(account,'pin'));
  console.log('PASS HTTP OEM account binding, wrong account/PIN, reboot after lost enrollment receipt, second Owner rejected');
  for(const [act,led] of [[ACT.UNLOCK,1],[ACT.LOCK,0]]){
    const r=await command(ble,owner,access.car,act,{wait:applyBody});assert.equal(r.code,RC.OK);assert.equal(r.state&1,led);
  }
  count=0;access.disconnect('ble');bluetooth=false;
  let mailbox=null,damage=null;
  async function step(action){
    rf.write(action);
    while(true){
      const line=await rf.read();if(line==='DONE')break;
      const [kind,lease,raw]=line.split(' ');
      if(kind==='CLOSE'){access.disconnect(lease);continue;}
      if(kind==='APDU'){
        apdus++;
        if(apdus===failAt){rf.write('LOST');continue;}
        let reply;
        if(mailbox){
          if(raw.startsWith('00a404'))reply='509000';
          else if(raw.startsWith('8075'))reply=mailbox.out?'01'+hex(mailbox.out)+'9000':'009000';
          else if(raw.startsWith('8076')){
            const f=Buffer.from(raw,'hex');assert.equal(f.length,f[4]+6);
            assert.equal(f[6],mailbox.out[1]|128);mailbox.out=null;mailbox.resolve(new Uint8Array(f.subarray(5,-1)));reply='9000';
          }else throw Error('Unexpected commissioning APDU');
        }else{
          let wire=raw;
          if(damage && wire.startsWith(damage)){const f=Buffer.from(wire,'hex');f[f.length-2]^=1;wire=hex(f);}
          reply=await card.call('APDU '+wire);
        }
        if(raw.startsWith('00a404') && reply.endsWith('9000'))selected=true;
        rf.write(reply);
      }else if(kind==='NFC'){
        try{rf.write(hex(access.exchange(lease,'NFC',Uint8Array.from(Buffer.from(raw,'hex')))));}catch{rf.write('LOST');}
      }else throw Error('Unexpected reader event');
    }
    if(action==='remove'){await card.call('REMOVE');apdus=0;failAt=0;}
  }
  await step('tap');assert.equal(selected,true);assert.equal(count,1);const first=access.bus.token;
  assert.equal(await card.call('STATUS'),'UNKNOWN/'+first);
  const opened=await applyBody();assert.equal(opened.rc,0);assert.equal(opened.state&1,1);await step('poll');assert.equal(await card.call('STATUS'),'0/'+opened.state+'/'+first);bluetooth=true;
  await step('tap');assert.equal(count,1);console.log('PASS SELECT, mutual authentication, signed result and one dispatch per hold');
  await step('remove');failAt=2;await step('tap');assert.equal(count,1);
  await step('remove');await step('tap');assert.equal(count,2);const lost=access.bus.token;await step('remove');now+=301;access.tick();
  assert.equal(await card.call('STATUS'),'UNKNOWN/'+lost);assert.equal((await lookup(lost)).code,RC.UNKNOWN);
  console.log('PASS removal before proof and missing Body response after submission');
  await step('tap');const late=access.bus.token;await step('remove');assert.equal(access.bodyResult(late,RC.OK,1),true);
  assert.equal((await lookup(late)).state,1);assert.equal((await lookup(late)).code,RC.OK);assert.equal(count,3);
  now+=300001;assert.equal((await lookup(late)).code,RC.UNKNOWN);console.log('PASS authenticated BLE lookup of exactly one NFC receipt after lifting phone, then expiry');
  await card.call('LOCK');await step('tap');assert.equal(count,3);console.log('PASS locked phone rejects NFC');
  await step('remove');
  card=friendCard;await card.call('CAR '+hex(access.car));damage='8071';
  const before=count;await step('tap');assert.equal(count,before);await step('remove');damage=null;
  console.log('PASS altered encrypted AUTH1 rejected before CAN');
  const nowUnix=1900000000;assert.equal((await command(ble,owner,access.car,ACT.TIME,{arg:u32(nowUnix)})).code,RC.OK);
  const {invite}=await api(account,'invite',{friend:'friend'}), signature=await friend.sign(signedData('accept',bytes(access.car,b64.decode(invite))));
  await assert.rejects(api(account,'accept',{invite,public:b64.encode(friend.pub),signature:b64.encode(signature)}));
  await api(friendAccount,'accept',{invite,public:b64.encode(friend.pub),signature:b64.encode(signature)});
  const target=(await api(account,'inspect',{invite})).public;assert.equal(target,b64.encode(friend.pub));
  const g=await issueGrant(owner,access.car,friend.pub,ACT.UNLOCK,nowUnix,nowUnix+600);
  await api(account,'deliver',{invite,grant:g.grant});const grant=(await api(friendAccount,'collect',{invite})).grant;
  await command(ble,owner,access.car,ACT.LOCK,{wait:applyBody});
  card=friendCard;await card.call('CAR '+hex(access.car));await card.call('GRANT '+hex(bytes(...unpack(grant))));
  access.disconnect('ble');bluetooth=false;await step('tap');const use=await applyBody();assert.equal(use.rc,RC.OK);
  await step('poll');assert.match(await card.call('STATUS'),/^0\//);await step('remove');bluetooth=true;
  assert.equal((await command(ble,friend,access.car,ACT.START,{grant})).code,RC.DENIED);
  const tracked=await api(account,'inspect',{invite});assert.equal(tracked.active,false);
  await api(friendAccount,'activated',{invite,receipt:b64.encode(await rpc(ble,OP.FIRST_USE,b64.decode(tracked.grantId)))});
  assert.equal((await api(account,'inspect',{invite})).active,true);
  await api(account,'loss',{kind:'friend',invite});
  assert.equal((await command(ble,friend,access.car,ACT.UNLOCK,{grant,wait:applyBody})).code,RC.ALREADY);
  async function deliverLoss(){
    const {event}=await api(account,'pending'),raw=b64.decode(event),bad=raw.slice();bad[37]^=1;
    assert.throws(()=>access.exchange('ble','BLE',packet(OP.OEM_EVENT,bad)),/INVALID_ISSUER/);
    const r=await rpc(ble,OP.OEM_EVENT,raw);
    access=new Access(port);assert.deepEqual(await rpc(ble,OP.OEM_EVENT,raw),r);
    await api(account,'ack',{event,receipt:b64.encode(r)});
  }
  await deliverLoss();assert.equal((await command(ble,friend,access.car,ACT.UNLOCK,{grant})).code,RC.REVOKED);
  assert.equal((await api(account,'pending')).event,null);
  await api(account,'loss',{kind:'owner'});await deliverLoss();
  await assert.rejects(command(ble,owner,access.car,ACT.CHECK_OWNER),/NO_OWNER/);
  assert.throws(()=>access.openVerifier(),/OEM_TICKET_REQUIRED/);
  console.log('PASS single lifecycle: Owner BLE unlock/lock -> Bluetooth disabled in fixture -> Java NFC unlock / C Body ACK');
  console.log('PASS Friend invitation, possession, signed grant, NFC unlock, out-of-scope denial, offline window, revoke/reboot, lost Owner');
  await step('remove');
  port.factory=oem.provision('LED01','owner',b64.encode(access.car));access=new Access(port);access.openVerifier();
  const pin2=(await api(account,'pin')).pin;mailbox={};
  const nfcSend=raw=>new Promise(resolve=>{assert.equal(mailbox.out==null,true);mailbox.out=raw;mailbox.resolve=resolve;});
  async function activation(task){
    let done=false,error;task.then(()=>{done=true;},e=>{done=true;error=e;});
    await step('tap');for(let i=0;i<200 && !done;i++)await step('poll');
    assert.equal(done,true);if(error)throw error;
  }
  await activation(pairOwner(nfcSend,friend,pin2,()=>{},undefined,'NFC'));
  assert.equal(access.state.owner,null);assert.equal(access.state.staged.key,b64.encode(friend.pub));
  await step('remove');access=new Access(port);
  mailbox=null;await card.call('ARM');await step('tap');assert.equal(await card.call('STATUS'),'CONFIRMED');
  mailbox={};
  const finishTap=(async()=>{
    const evidence=await rpc(nfcSend,OP.STATUS),r=await api(account,'enrolled',{receipt:b64.encode(evidence)});
    await rpc(nfcSend,OP.ACTIVATE,b64.decode(r.activation));
  })();
  let trackedOnTap=false;finishTap.then(()=>{trackedOnTap=true;});
  for(let n=0;n<200 && !trackedOnTap;n++)await step('poll');
  assert.equal(trackedOnTap,true);await finishTap;assert.equal(access.state.awaitTracking,false);
  assert.equal(access.state.owner,b64.encode(friend.pub));mailbox=null;
  console.log('PASS two separate NFC commissioning activations: actual C reader, PAKE, reboot, Java AUTH0/AUTH1 then tracking on the same second activation');
}finally{for(const p of [ownerCard,friendCard,rf,body])p.proc.stdin.end();server.closeAllConnections();server.close();oem.db.close();}
