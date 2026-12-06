import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {Access} from '../core/access.mjs';
import {pairOwner,command} from '../core/phone.mjs';
import {ACT,RC,privateKey,publicKey,sign} from '../core/wire.mjs';

const peer=spawn(process.argv[2],[],{stdio:['pipe','pipe','inherit']});
const replies=createInterface({input:peer.stdout})[Symbol.asyncIterator]();
const secret=privateKey(),owner={pub:publicKey(secret),sign:data=>sign(secret,data)};
const boot=7;
let db=null,ms=0,tx=0,job=null,mode='ready';
const ecu=new Access({now:()=>ms,load:()=>db,save:value=>{db=structuredClone(value);},
  submit(request){
    if(mode==='offline')return false;
    job=request;tx++;
    console.log('Access request='+request.token+' CAN=0x100 boot='+boot+' tx='+tx);
    peer.stdin.write([boot,tx,request.action,1].join(' ')+'\n');return true;
  }});
const ble=raw=>ecu.exchange('owner','BLE',raw);
async function wait(dt){
  ms+=dt;
  if(job){
    const {value,done}=await replies.next();assert.equal(done,false);
    const [gen,id,rc,led]=value.split(' ').map(Number);
    assert.equal(gen,boot);assert.equal(id,tx);
    console.log('Body   CAN=0x101 boot='+gen+' tx='+id+' LED='+((led&1)?'OPEN':'LOCKED')+(mode==='loss'?' [reply dropped]':''));
    if(mode==='ready')assert.equal(ecu.bodyResult(job.token,rc,led),true);
    job=null;
  }
  ecu.tick();
}
try{
  ecu.openWindow('00814293');await pairOwner(ble,owner,'00814293',()=>{});
  for(const [action,setting,expected] of [[ACT.UNLOCK,'ready',RC.OK],[ACT.LOCK,'ready',RC.OK],
      [ACT.UNLOCK,'offline',RC.CAN_NOT_READY],[ACT.UNLOCK,'loss',RC.UNKNOWN]]){
    mode=setting;const before=tx;
    const r=await command(ble,owner,ecu.car,action,{wait});assert.equal(r.code,expected);
    assert.equal(tx-before,mode==='offline'?0:1);
    console.log('Phone  request='+r.request+' '+Object.keys(RC).find(k=>RC[k]===r.code));
  }
}finally{peer.stdin.end();}
