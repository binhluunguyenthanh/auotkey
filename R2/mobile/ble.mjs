import { BleClient } from '@capacitor-community/bluetooth-le';
import {registerPlugin} from '@capacitor/core';
import {b64} from '../core/wire.mjs';
const socket=registerPlugin('CocTransport');
const uuid=n=>'9f7b00'+n+'-6b4e-4c8f-a4e8-9a1b2c3d4e5f';
const service=uuid('00'),info=uuid('01');
let device=null,pending=null;
function lost(id){
  if(device!==id)return;
  device=null;void socket.stop().catch(()=>{});
}
export async function connect(){
  await disconnect();await BleClient.initialize({androidNeverForLocation:true});
  const item=await BleClient.requestDevice({services:[service]});
  const id=item.deviceId;device=id;
  try {
    await BleClient.connect(id,()=>lost(id),{timeout:25000});
    if(!await BleClient.isBonded(id))await BleClient.createBond(id,{timeout:60000});
    const record=await BleClient.read(id,service,info);
    if(record.byteLength!==3 || record.getUint8(0)!==1)throw Error('COC_VERSION');
    await socket.open({address:id,psm:record.getUint16(1,true)});
    return item.name??'Access R2';
  }catch(e){await disconnect();throw e;}
}
export async function disconnect(){
  const id=device;if(!id)return;device=null;await socket.stop();
  try{await BleClient.disconnect(id);}catch{}
}
export async function send(raw){
  if(!device || pending)throw Error('BLE_NOT_READY');
  pending=true;
  try{return b64.decode((await socket.exchange({frame:b64.encode(raw)})).frame);}
  catch(e){await disconnect();throw e;}finally{pending=false;}
}
