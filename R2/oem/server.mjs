import {workshopVerifier} from '../core/workshop-pair.mjs';
import { DatabaseSync } from 'node:sqlite';
import { randomInt, randomBytes, createHash } from 'node:crypto';
import { createServer } from 'node:http';
import { mkdirSync,writeFileSync } from 'node:fs';
import { resolve,join } from 'node:path';
import { pathToFileURL } from 'node:url';
import { b64,bytes,check,fixed,grantFields,id,pake,privateKey,publicKey,random,registration,same,sign,signedData,u32,unpack,validKey,verify,wipe } from '../core/wire.mjs';

const hash=s=>createHash('sha256').update(s).digest('hex');
const ident=s=>{check(typeof s==='string' && /^[A-Za-z0-9_-]{1,48}$/.test(s),'INVALID_NAME');return s;};
const token=()=>randomBytes(32).toString('base64url');
export class Manufacturer {
  constructor(file) {
    this.db=new DatabaseSync(file);
    this.db.exec('PRAGMA busy_timeout=5000; PRAGMA synchronous=FULL; CREATE TABLE IF NOT EXISTS records (k TEXT PRIMARY KEY, v TEXT NOT NULL)');
    this.get=this.db.prepare('SELECT v FROM records WHERE k=?');
    this.put=this.db.prepare('INSERT INTO records(k,v) VALUES(?,?) ON CONFLICT(k) DO UPDATE SET v=excluded.v');
  }
  read(k){const row=this.get.get(k);return row?JSON.parse(row.v):null;}
  save(k,v){this.put.run(k,JSON.stringify(v));return v;}
  atomic(fn){this.db.exec('BEGIN IMMEDIATE');try{const r=fn();this.db.exec('COMMIT');return r;}catch(e){this.db.exec('ROLLBACK');throw e;}}
  // Factory operator works locally. The public HTTP handler cannot create accounts or reassign cars.
  account(name){
    return this.atomic(()=>{ident(name);check(!this.read('account:'+name),'ACCOUNT_EXISTS');const bearer=token();
      this.save('account:'+name,true);this.save('login:'+hash(bearer),name);return bearer;});
  }
  provision(name,owner,ecu,rotate=false){
    return this.atomic(()=>{
      const k='car:'+ident(name);check(this.read('account:'+ident(owner)),'UNKNOWN_ACCOUNT');validKey(b64.decode(ecu));
      const old=this.read(k);
      const mapped=this.read('ecu:'+ecu);check(!mapped || mapped===name,'ECU_ALREADY_ASSIGNED');this.save('ecu:'+ecu,name);
      if(old){
        check(old.owner===owner && old.ecu===ecu,'ALREADY_PROVISIONED');
        if(!old.retired){check(old.pin && old.factory,'OWNER_EXISTS');if(!rotate)return old.factory;}
      }
      const issuer=old?.issuer??b64.encode(privateKey()),pin=String(randomInt(100000000)).padStart(8,'0');
      const salt=random(16),{w0,w1}=workshopVerifier(pin,salt);
      const f={profile:1,car:ecu,issuer:b64.encode(publicKey(b64.decode(issuer))),ticket:(old?.ticket??0)+1,salt:b64.encode(salt),w0:b64.encode(w0),L:b64.encode(pake.registerVerifier(w1))};
      wipe(w0,w1);
      this.save(k,{...old,owner,ecu,issuer,pin,factory:f,ticket:f.ticket,retired:false,device:null,queue:old?.queue??[]});
      return f;
    });
  }
  request(bearer,msg){
    return this.atomic(()=>{
      const actor=this.read('login:'+hash(bearer));check(actor,'LOGIN_REQUIRED');
      const k='car:'+ident(msg.car),car=this.read(k);check(car,'NO_ACCESS');
      const owner=car.owner===actor, ecu=b64.decode(car.ecu);
      const commit=()=>this.save(k,car);
      if(msg.op==='vehicle'){check(owner || this.read('invite:'+msg.invite)?.friend===actor && this.read('invite:'+msg.invite)?.car===msg.car,'NO_ACCESS');return {ecu:car.ecu};}
      if(msg.op==='pin'){check(owner && car.pin && !car.retired,'NO_ACCESS');return {pin:car.pin};}
      if(msg.op==='enrolled'){
        check(owner && !car.retired,'NO_ACCESS');
        const receipt=fixed(b64.decode(msg.receipt),133),generation=receipt.slice(0,4),pub=validKey(receipt.slice(4,69));
        check(same(generation,u32(car.ticket)) && verify(ecu,signedData('enrolled',bytes(ecu,generation,pub)),receipt.slice(69)),'BAD_RECEIPT');
        check(!car.device || car.device===b64.encode(pub),'OWNER_CHANGED');
        car.device=b64.encode(pub);car.pin=null;commit();return {registered:true,activation:b64.encode(sign(b64.decode(car.issuer),signedData('track',bytes(ecu,generation,pub))))};
      }
      if(msg.op==='invite'){
        check(owner && car.device && !car.retired && msg.friend!==actor && this.read('account:'+ident(msg.friend)),'NO_ACCESS');
        const invite=token();this.save('invite:'+invite,{car:msg.car,friend:msg.friend,device:car.device});
        return {invite};
      }
      if(['accept','inspect','deliver','collect','activated'].includes(msg.op)){
        const ik='invite:'+msg.invite,i=this.read(ik);
        check(i && i.car===msg.car && i.device===car.device && !car.retired,'NO_INVITE');
        if(msg.op==='accept'){
          check(i.friend===actor,'NO_ACCESS');const pub=validKey(b64.decode(msg.public));
          check(verify(pub,signedData('accept',bytes(ecu,b64.decode(msg.invite))),b64.decode(msg.signature)),'NO_PROOF');
          check(!i.public || i.public===msg.public,'KEY_CHANGED');i.public=msg.public;this.save(ik,i);return {accepted:true};
        }
        if(msg.op==='activated'){
          check((owner || actor===i.friend) && i.grantId && verify(ecu,signedData('first-use',bytes(ecu,b64.decode(i.grantId))),b64.decode(msg.receipt)),'BAD_RECEIPT');
          i.active=true;this.save(ik,i);return {active:true};
        }
        if(msg.op==='inspect'){check(owner && i.public,'NO_ACCESS');return {public:i.public,grantId:i.grantId,active:!!i.active};}
        if(msg.op==='deliver'){
          check(owner && i.public,'NO_ACCESS');const [p,s]=unpack(msg.grant),g=grantFields(p);
          check(same(g.key,b64.decode(i.public)) && same(g.car,id(ecu)) && verify(b64.decode(car.device),p,s),'INVALID_GRANT');
          check(!i.grant || i.grant===msg.grant,'ALREADY_DELIVERED');
          i.grant=msg.grant;i.grantId=b64.encode(g.id);this.save(ik,i);return {id:i.grantId};
        }
        check(i.friend===actor && i.grant,'NO_ACCESS');return {car:car.ecu,grant:i.grant};
      }
      if(msg.op==='loss'){
        check(owner && car.device && !car.retired,'NO_ACCESS');
        const losingOwner=msg.kind==='owner';
        const i=losingOwner?null:this.read('invite:'+msg.invite);
        check(losingOwner || (msg.kind==='friend' && i?.car===msg.car && i.device===car.device && i.grantId),'NO_GRANT');
        const target=losingOwner?id(b64.decode(car.device)):b64.decode(i.grantId),kind=losingOwner?2:1;
        const prior=car.queue.find(e=>e.ticket===car.ticket && e.kind===kind && e.target===b64.encode(target));
        if(prior)return {sequence:prior.sequence,applied:prior.applied};
        const sequence=car.queue.length+1,m=bytes(id(ecu),u32(sequence),Uint8Array.of(kind),target);
        car.queue.push({sequence,ticket:car.ticket,kind,target:b64.encode(target),event:b64.encode(bytes(m,sign(b64.decode(car.issuer),signedData('oem',m)))),applied:false});
        commit();return {sequence,applied:false};
      }
      if(msg.op==='pending'){check(owner,'NO_ACCESS');return {event:car.queue.find(e=>!e.applied)?.event??null};}
      if(msg.op==='ack'){
        check(owner,'NO_ACCESS');const e=car.queue.find(e=>e.event===msg.event);check(e,'UNKNOWN_EVENT');
        check(verify(ecu,signedData('applied',b64.decode(e.event).slice(0,37)),b64.decode(msg.receipt)),'BAD_RECEIPT');
        if(!e.applied && e.kind===2){car.retired=true;car.pin=null;car.device=null;}
        e.applied=true;commit();return {applied:true};
      }
      throw Error('UNKNOWN_OPERATION');
    });
  }
}
export function serve(oem){
  return createServer(async(req,res)=>{
    res.setHeader('Cache-Control','no-store');res.setHeader('Content-Type','application/json');
    try{
      check(req.method==='POST' && req.url==='/v1','BAD_ROUTE');
      const chunks=[];let size=0;for await(const chunk of req){size+=chunk.length;check(size<=8192,'TOO_LARGE');chunks.push(chunk);}
      const bearer=req.headers.authorization??'';check(/^Bearer [\w-]{43}$/.test(bearer),'LOGIN_REQUIRED');
      res.end(JSON.stringify(oem.request(bearer.slice(7),JSON.parse(Buffer.concat(chunks).toString('utf8')))));
    }catch(e){res.statusCode=403;res.end(JSON.stringify({error:e.message}));}
  });
}
if(process.argv[1] && pathToFileURL(resolve(process.argv[1])).href===import.meta.url){
  const [action,...args]=process.argv.slice(2),dir=resolve(process.env.AKL_OEM_DIR??'host/build/oem');
  mkdirSync(dir,{recursive:true});const oem=new Manufacturer(join(dir,'issuer.sqlite'));
  if(action==='serve')serve(oem).listen(8787,'127.0.0.1',()=>console.log('OEM http://127.0.0.1:8787/v1'));
  else if(action==='account')console.log(oem.account(args[0]));
  else if(action==='provision' || action==='rotate'){
    const f=oem.provision(...args.slice(0,3),action==='rotate');
    // NVS string reads require a string entry. The generator takes the UTF-8 content from a file.
    writeFileSync(join(dir,'ticket.json'),JSON.stringify(f));
    writeFileSync(join(dir,'factory.csv'),'key,type,encoding,value\nfactory,namespace,,\nticket,file,string,"'+join(dir,'ticket.json').replaceAll('"','""')+'"\n');
    console.log(join(dir,'factory.csv'));
  }else throw Error('Use account NAME | provision VEHICLE OWNER ECU_PUBLIC_BASE64URL | serve');
}
