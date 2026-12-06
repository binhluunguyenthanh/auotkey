import { registerPlugin,CapacitorHttp } from '@capacitor/core';
import { BrowserQRCodeReader } from '@zxing/browser';
import { createQrSvgDataUrl } from './qr/qrImage.ts';
import {ACT,OP,RC,b64,bytes,check,id,signedData,same,u32,unpack,grantFields,validKey} from '../core/wire.mjs';
import { pairOwner,command,issueGrant,rpc } from '../core/phone.mjs';
import * as ble from './ble.mjs';
const native=registerPlugin('DigitalKey'), el=k=>document.getElementById(k);
const approve=reason=>native.approve({reason});
const save=(field,value)=>native.save({field,value});
let device,identity,busy=false,inspected='',camera;
const names=Object.fromEntries(Object.entries(RC).map(([key,v])=>[v,key]));
const fingerprint=key=>Array.from(id(key).slice(0,8),b=>b.toString(16).padStart(2,'0')).join(' ');
const grantList=()=>JSON.parse(localStorage.getItem('issued')??'[]');
function qr(text){el('qr').src=createQrSvgDataUrl(text);el('qr').hidden=false;}
async function refresh(){
  device=await native.status();
  identity={pub:b64.decode(device.pub),sign:async data=>b64.decode((await native.sign({data:b64.encode(data)})).signature)};
  el('cap').textContent=[device.owner?'Owner':device.friend?'Friend':'Chưa đăng ký',device.ble?'Có BLE':'Thiếu BLE',
    device.hce?(device.nfcOn?'HCE sẵn sàng':'NFC đang tắt'):'Máy thiếu HCE'].join(' · ');
  el('finger').textContent='Vân tay máy này · '+fingerprint(identity.pub)+' · Keystore '+device.security;
  el('tap').textContent='Lần chạm gần nhất · '+(device.tap?device.tap.startsWith('UNKNOWN')?'Chưa xác định':names[Number(device.tap.split('/')[0])]:'Chưa có');
  const previous=el('issued').value;el('issued').replaceChildren();
  for(const g of grantList()){const option=document.createElement('option');option.value=g.id;option.textContent=g.label;el('issued').append(option);}
  if(previous)el('issued').value=previous;
}
function keys(){
  if(device.owner)return {car:b64.decode(device.owner)};
  if(device.friend){const g=JSON.parse(device.friend);return {car:b64.decode(g.car),grant:g.grant};}
  throw Error('Hãy đăng ký hoặc nhận quyền Friend trước.');
}
async function run(action,arg){
  const {car,grant}=keys();
  const r=await command(ble.send,identity,car,action,{grant,arg});
  const hasBodyState=[ACT.UNLOCK,ACT.LOCK,ACT.START].includes(action) && r.code<=1;
  return names[r.code]+' · '+r.request+(hasBodyState?' · LED '+(r.state&1?'mở':'khóa'):'');
}
const input=()=>JSON.parse(el('incoming').value);
const selected=()=>{const g=grantList().find(g=>g.id===el('issued').value);check(g,'Hãy chọn chìa đã cấp');return g;};
function stopCamera(){camera?.stop();camera=null;el('camera').hidden=true;}
const nfcSend=async frame=>b64.decode((await native.nfcFrame({frame:b64.encode(frame)})).frame);
async function oem(op,data={}){
  const r=await CapacitorHttp.post({url:'http://127.0.0.1:8787/v1',connectTimeout:5000,readTimeout:7000,
    headers:{Authorization:'Bearer '+el('token').value.trim(),'Content-Type':'application/json'},
    data:{op,car:el('vehicle').value.trim(),invite:el('inv').value.trim(),...data}});
  check(r.status===200,r.data?.error??'OEM_UNREACHABLE');return r.data;
}
async function trackOwner(send){
  const receipt=await rpc(send,OP.STATUS),{activation}=await oem('enrolled',{receipt:b64.encode(receipt)});
  await rpc(send,OP.ACTIVATE,b64.decode(activation));
}
const actions={
  getPin:async()=>{el('code').value=(await oem('pin')).pin;return 'Mã đã điền vào mục Đăng ký Owner';},
  track:async()=>{check(device.owner || device.candidate,'Cần Owner');await trackOwner(ble.send);return 'Access đã kiểm biên nhận tracking và kích hoạt';},
  trackFriend:async()=>{const info=await oem('inspect');check(info.grantId,'Chưa cấp quyền');
    const receipt=await rpc(ble.send,OP.FIRST_USE,b64.decode(info.grantId));
    await oem('activated',{receipt:b64.encode(receipt)});return 'Hãng đã nhận bằng chứng Friend từng xác thực thành công tại xe';},
  invite:async()=>{await approve('Mời tài khoản Friend');el('inv').value=(await oem('invite',{friend:el('recipient').value.trim()})).invite;return 'Gửi mã lời mời cho đúng tài khoản Friend';},
  join:async()=>{await approve('Xác nhận khóa Friend');const {ecu}=await oem('vehicle');
    const sig=await identity.sign(signedData('accept',bytes(b64.decode(ecu),b64.decode(el('inv').value.trim()))));
    await oem('accept',{public:b64.encode(identity.pub),signature:b64.encode(sig)});return 'Friend đã gửi bằng chứng giữ khóa';},
  deliver:async()=>{const friend=validKey(b64.decode((await oem('inspect')).public)),minutes=Number(el('minutes').value);
    check(device.owner && Number.isInteger(minutes) && minutes>=1 && minutes<=1440,'Cần Owner và thời hạn 1–1440 phút');
    await approve('Cho phép mở cửa trong '+minutes+' phút · '+fingerprint(friend));const start=Math.floor(Date.now()/1000);
    const g=await issueGrant(identity,b64.decode(device.owner),friend,ACT.UNLOCK,start,start+60*minutes);
    await oem('deliver',{grant:g.grant});return 'Đã chuyển quyền mở có thời hạn tới Friend';},
  collect:async()=>{const g=await oem('collect'),p=grantFields(unpack(g.grant)[0]);
    check(same(p.key,identity.pub)&&same(p.car,id(b64.decode(g.car))),'WRONG_GRANT');
    await approve('Nhận chìa Friend');await save('friend',JSON.stringify(g));return 'Đã nhập chìa. Xe xác minh khi dùng.';},
  lossFriend:async()=>{await approve('Yêu cầu thu hồi Friend');await oem('loss',{kind:'friend'});return 'Đã xếp lệnh. Hãy đồng bộ với xe.';},
  lossOwner:async()=>{await approve('Báo mất khóa Owner và vô hiệu các quyền đã cấp');await oem('loss',{kind:'owner'});return 'Đã xếp lệnh. Dùng máy có tài khoản chủ xe để đồng bộ.';},
  syncLoss:async()=>{await approve('Đồng bộ thu hồi với xe');let count=0;
    for(;;){const {event}=await oem('pending');if(!event)break;
      const ack=await rpc(ble.send,OP.OEM_EVENT,b64.decode(event));await oem('ack',{event,receipt:b64.encode(ack)});count++;}
    return 'Xe xác nhận '+count+' lệnh thu hồi';},
  pairTap:async()=>{
    await approve('Ghép Owner · lần chạm thứ nhất');const pin=el('code').value;el('code').value='';
    el('feedback').textContent='Giữ điện thoại trên reader cho tới khi ứng dụng yêu cầu nhấc.';
    await pairOwner(nfcSend,identity,pin,pk=>save('candidate',b64.encode(pk)),undefined,'NFC',true);
    return 'Đã lưu khóa chờ. Nhấc máy, chọn Xác nhận lần hai rồi chạm lại.';
  },
  confirmTap:async()=>{
    check(device.candidate || device.owner,'Chưa có khóa chờ');if(device.owner){await approve('Đồng bộ biên nhận qua NFC');await trackOwner(nfcSend);return 'Đã đồng bộ tracking qua NFC';}await approve('Xác nhận lần chạm thứ hai');
    el('feedback').textContent='Chạm lại để chứng minh đang giữ khóa đã đăng ký.';
    await native.confirmNfc();await save('owner',device.candidate);await trackOwner(nfcSend);return 'Đã kích hoạt Owner qua NFC';
  },
  connect:async()=> 'Đã kết nối · '+await ble.connect(), disconnect:async()=>{await ble.disconnect();return 'Đã ngắt BLE';},
  refresh:async()=>{await refresh();return 'Đã đọc trạng thái trên điện thoại';},
  lookup:async()=>{await refresh();const token=device.tap.split('/').pop();
    check(device.owner && token?.length===22,'Chưa có lần chạm để tra');
    await approve('Tra kết quả lần chạm qua BLE');
    const r=await command(ble.send,identity,b64.decode(device.owner),ACT.TAP_RESULT,{arg:b64.decode(token)});
    return 'Kết quả tại Access · '+names[r.code]+(r.code<=1?' · LED '+(r.state&1?'mở':'khóa'):'');},
  pair:async()=>{await approve('Đăng ký Owner');const pin=el('code').value;el('code').value='';
    try{const car=await pairOwner(ble.send,identity,pin,pk=>save('candidate',b64.encode(pk)),undefined,'BLE',true);await save('owner',b64.encode(car));await trackOwner(ble.send);return 'Đã kích hoạt Owner qua BLE';}
    catch(e){await ble.disconnect();throw e;}},
  recover:async()=>{check(device.candidate,'Chưa có đăng ký chờ xác nhận');await approve('Khôi phục đăng ký');
    const r=await command(ble.send,identity,b64.decode(device.candidate),ACT.CHECK_OWNER);
    check(r.code===RC.OK,'Chưa xác minh được đăng ký');await save('owner',device.candidate);await trackOwner(ble.send);return 'Đã xác nhận Owner';},
  unlock:async()=>{await approve('Mở khóa LED');return run(ACT.UNLOCK);},
  lock:async()=>{await approve('Khóa lại LED');return run(ACT.LOCK);},
  start:async()=>{await approve('Thử quyền START mô phỏng');return run(ACT.START);},
  clock:async()=>{await approve('Đặt giờ ECU');return run(ACT.TIME,u32(Math.floor(Date.now()/1000)));},
  myqr:async()=>{qr(JSON.stringify({v:2,public:device.pub}));return 'Đưa QR khóa công khai cho Owner';},
  inspect:async()=>{const p=validKey(b64.decode(input().public));inspected=b64.encode(p);return 'Đối chiếu trên điện thoại Friend · '+fingerprint(p);},
  issue:async()=>{check(device.owner,'Cần Owner');const p=validKey(b64.decode(input().public));
    check(inspected===b64.encode(p),'Hãy xem và đối chiếu vân tay trước');await approve('Cấp UNLOCK cho '+fingerprint(p));
    const mins=Number(el('minutes').value);check(Number.isInteger(mins)&&mins>=1&&mins<=1440,'Thời hạn 1–1440 phút');
    const start=Math.floor(Date.now()/1000),grant=await issueGrant(identity,b64.decode(device.owner),p,ACT.UNLOCK,start,start+mins*60);
    const grantId=b64.encode(grantFields(unpack(grant.grant)[0]).id);
    const list=grantList();list.push({id:grantId,label:fingerprint(p)+' · '+new Date(start*1000).toLocaleString(),grant});
    localStorage.setItem('issued',JSON.stringify(list));qr(JSON.stringify(grant));return 'Cho Friend quét QR quyền';},
  grantqr:async()=>{qr(JSON.stringify(selected().grant));return 'QR quyền đã cấp';},
  accept:async()=>{const g=input(),p=grantFields(unpack(g.grant)[0]),car=validKey(b64.decode(g.car));
    check(same(p.key,identity.pub)&&same(p.car,id(car)),'QR không thuộc máy này hoặc xe này');
    await approve('Nhận quyền Friend');await save('friend',JSON.stringify({car:g.car,grant:g.grant}));return 'Đã lưu quyền. Access sẽ kiểm chữ ký khi sử dụng.';},
  revoke:async()=>{const g=selected();await approve('Thu hồi '+g.label);return run(ACT.REVOKE,b64.decode(g.id));},
  scan:async()=>{stopCamera();el('camera').hidden=false;
    camera=await new BrowserQRCodeReader().decodeFromVideoDevice(undefined,el('camera'),(r,_e,controls)=>{
      if(r){el('incoming').value=r.getText();controls.stop();el('camera').hidden=true;inspected='';}
    });return 'Đưa mã QR vào camera';},
  stopscan:async()=>{stopCamera();return 'Đã dừng camera';}
};
for(const [key,fn] of Object.entries(actions))el(key).onclick=async()=>{
  if(busy)return;busy=true;
  try{if(!device)await refresh();const message=await fn();el('feedback').textContent=message;await refresh();}
  catch(e){el('feedback').textContent=String(e.message??e);}
  finally{busy=false;}
};
refresh().catch(e=>{el('feedback').textContent='Cần máy Android có khóa màn hình · '+e.message;});
