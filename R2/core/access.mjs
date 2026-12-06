import {vehicleOffer,vehicleFinish,ceremonyKeys,ceremonyContext,parameters} from './workshop-pair.mjs';
import {readerCommand} from './nfc.mjs';
import {OP,ACT,RC,OWNER,ascii,b64,bytes,box,check,context,fixed,grantFields,id,number,
  packet,pake,parseHello,privateKey,proverId,publicKey,random,readPacket,registration,
  same,sha256,sign,signedData,u32,transaction,validKey,verifierId,verify,wipe} from './wire.mjs';

// One serialized event loop owns pairing, authorization and persistent writes.
export class Access {
  constructor(port) {
    this.port=port;
    const saved=port.load();
    if (saved===null) {
      const key=privateKey();
      try { this.commit({version:2,key:b64.encode(key),owner:null,revoked:[],floor:0}); }
      finally { wipe(key); }
    } else {
      check(saved.version===2 && Array.isArray(saved.revoked) && Number.isInteger(saved.floor),'RECOVERY_REQUIRED');
      if (saved.owner!==null) validKey(b64.decode(saved.owner));
      this.state=saved;
    }
    this.key=fixed(b64.decode(this.state.key),32);
    this.car=(port.publicKey??publicKey)(this.key);
    this.factory=port.factory??null;
    this.links=new Map();
    this.clock=null;
    this.window=null;
    this.pair=null;
    this.bus=null;
    this.taps=new Map();
  }
  commit(next) {
    try { this.port.save(next); this.state=next; }
    catch(e) { this.storageUncertain=true; throw e; }
  }
  now() { return this.port.now(); }
  openWindow(code,legacyConfirmed=false) {
    this.cancelPair(true);
    check(!this.state.owner,'OWNER_EXISTS');
    check(!this.port.legacy || legacyConfirmed,'LOCAL_MIGRATION_REQUIRED');
    check(!this.factory,'OEM_VERIFIER_REQUIRED');
    const salt=random(16);
    const {w0,w1}=registration(code,salt,this.port.derive);
    try { this.window={salt,w0,L:pake.registerVerifier(w1),deadline:this.now()+60000,attempts:0}; }
    finally { wipe(w1); }
  }
  openVerifier(legacyConfirmed=false) {
    this.cancelPair(true);
    check(!this.state.owner,'OWNER_EXISTS');
    check(!this.port.legacy || legacyConfirmed,'LOCAL_MIGRATION_REQUIRED');
    const f=this.factory;
    check(f && f.profile===1 && f.car===b64.encode(this.car) && Number.isSafeInteger(f.ticket) && f.ticket>(this.state.ticket??0),'OEM_TICKET_REQUIRED');
    check(f.ticket>=(this.state.tries?.ticket??0),'STALE_TICKET');
    const attempts=this.state.tries?.ticket===f.ticket?this.state.tries.used:0;
    check(attempts<3,'REISSUE_VERIFIER');
    this.window={salt:fixed(b64.decode(f.salt),16),w0:fixed(b64.decode(f.w0),32),
      L:validKey(b64.decode(f.L)),deadline:this.now()+60000,attempts,ticket:f.ticket};
  }
  oemEvent(body) {
    check(this.factory && body.length===101,'NO_FACTORY');
    const message=body.slice(0,37), sequence=number(message.slice(16,20)), kind=message[20], target=message.slice(21);
    check(same(message.slice(0,16),id(this.car)) && verify(b64.decode(this.factory.issuer),signedData('oem',message),body.slice(37)),'INVALID_ISSUER');
    const last=this.state.sequence??0;
    if(sequence===last) check(this.state.lastEvent===b64.encode(sha256(message)),'EVENT_CONFLICT');
    else {
      check(sequence===last+1,'EVENT_GAP');
      const next={...this.state,sequence,lastEvent:b64.encode(sha256(message))};
      if(kind===1){
        const k=b64.encode(target);
        check(!same(target,OWNER),'INVALID_GRANT');
        if(!next.revoked.includes(k)){check(next.revoked.length<96,'REVOCATION_TABLE_FULL');next.revoked=[...next.revoked,k];}
      }else{
        check(kind===2 && next.owner && same(target,id(b64.decode(next.owner))),'WRONG_OWNER');
        next.retired=[...(next.retired??[]),next.owner];check(next.retired.length<=16,'RECOVERY_REQUIRED');
        next.owner=null;next.staged=null;next.revoked=[];next.seen=[];next.awaitTracking=false;
      }
      this.commit(next);
      this.links.clear();this.cancelPair(true);
    }
    return packet(OP.OEM_EVENT|128,sign(this.key,signedData('applied',message)));
  }
  cancelPair(close=false) {
    if (this.pair) { wipe(this.pair.confirmP,this.pair.shared,this.pair.offer?.y); this.pair=null; }
    if (close && this.window) { wipe(this.window.w0,this.window.L); this.window=null; }
  }
  disconnect(link) {
    const rf=this.links.get(link)?.rf;if(rf)wipe(rf.eph,rf.secret);
    this.links.delete(link);
    if (this.pair?.link===link) this.cancelPair();
    // A submitted CAN transaction stays occupied until completion or its deadline.
    if (this.bus?.link===link) this.bus.abandoned=true;
  }
  current(link,channel) { return !this.port.active || this.port.active(link,channel); }
  tick() {
    const now=this.now();
    for (const [token,tap] of this.taps) if (now>=tap.until) this.taps.delete(token);
    if (this.window && now>=this.window.deadline) this.cancelPair(true);
    if (this.bus && now>=this.bus.deadline) this.completeBus(RC.UNKNOWN,0);
    for (const [link,s] of this.links) if (now>=s.deadline) this.disconnect(link);
  }
  unix() { return this.clock ? this.clock.unix+Math.floor((this.now()-this.clock.at)/1000) : null; }
  policy(grant,action) {
    if (!grant) return RC.OK;
    if (this.state.revoked.includes(b64.encode(grant.id))) return RC.REVOKED;
    const now=this.unix();
    if (now===null) return RC.CLOCK;
    if (now<grant.start) return RC.EARLY;
    if (now>=grant.end) return RC.EXPIRED;
    return [ACT.UNLOCK,ACT.LOCK,ACT.START].includes(action) && (grant.mask&action) ? RC.OK : RC.DENIED;
  }
  exchange(link,channel,raw) {
    this.tick();
    check(!this.storageUncertain,'RECOVERY_REQUIRED');
    check(this.current(link,channel),'STALE_LINK');
    check(channel==='BLE'||channel==='NFC');

    let s=this.links.get(link);
    if (!s) { check(this.links.size<2,'BUSY'); s={channel,deadline:this.now()+30000}; this.links.set(link,s); }
    check(s.channel===channel);
    if(channel==='NFC' && raw[0]===0xa3)return readerCommand(this,link,s,raw);
    const [op,body]=readPacket(raw);
    if(op===OP.OEM_EVENT) return this.oemEvent(body);
    if(op===OP.ACTIVATE){
      check(this.factory && this.state.owner,'NO_OWNER');
      const ticket=this.state.ticket || this.factory.ticket;
      const claim=bytes(this.car,u32(ticket),b64.decode(this.state.owner));
      check(verify(b64.decode(this.factory.issuer),signedData('track',claim),body),'INVALID_TRACKING_RECEIPT');
      if(this.state.awaitTracking || ticket!==this.state.ticket)this.commit({...this.state,ticket,awaitTracking:false});
      return packet(op|128);
    }
    if(op===OP.FIRST_USE){
      fixed(body,16);check(this.state.owner && (this.state.seen??[]).includes(b64.encode(body)),'NOT_ACTIVE');
      return packet(op|128,sign(this.key,signedData('first-use',bytes(this.car,body))));
    }
    if(op===OP.STATUS){
      fixed(body,0);check(this.state.owner,'NO_OWNER');
      const owner=b64.decode(this.state.owner);
      const generation=u32(this.state.ticket || this.factory?.ticket || 0);
      return packet(op|128,generation,owner,sign(this.key,signedData('enrolled',bytes(this.car,generation,owner))));
    }
    if (op===OP.INFO) {
      fixed(body,0);
      return packet(op|128,this.car,Uint8Array.of(this.state.owner?2:this.window?(this.factory?3:1):0),this.window?.salt??new Uint8Array(16));
    }
    if ([OP.OFFER,OP.SHARE,OP.CONFIRM,OP.BIND].includes(op)) {
      check(!this.state.owner && this.window && (!this.state.staged || channel==='NFC'),'WINDOW_CLOSED');
      try { return this.enroll(link,channel,op,body); }
      catch (e) { if (this.pair?.link===link || !this.pair) this.cancelPair(this.window?.attempts>=3); throw e; }
    }
    check(this.state.owner || (channel==='NFC' && this.state.staged && !s.staging),'NO_OWNER');
    if (op===OP.PRESENT) {
      check(this.state.owner && (!s.tx || s.result) && body.length===172);
      const payload=body.slice(0,108);
      check(verify(b64.decode(this.state.owner),payload,body.slice(108)),'INVALID_GRANT');
      const grant=grantFields(payload); check(same(grant.car,id(this.car)),'WRONG_CAR');
      s.grant=grant; return packet(op|128);
    }
    if (op===OP.BEGIN) {
      check(!s.tx || s.result,'BUSY');
      const request=parseHello(body);
      if(channel==='NFC') check([ACT.UNLOCK,ACT.CHECK_OWNER].includes(request.action),'NFC_ACTION');
      if(!this.state.owner) check(request.action===ACT.CHECK_OWNER && same(request.grant,OWNER),'SECOND_TAP_REQUIRED');
      const owner=same(request.grant,OWNER);
      if (!owner) check(s.grant && same(s.grant.id,request.grant),'GRANT_REQUIRED');
      const nonce=random(16);
      s.tx=bytes(transaction(this.car,channel,body,nonce),s.rfHash??new Uint8Array());
      s.public=owner?b64.decode(this.state.owner??this.state.staged.key):s.grant.key;
      s.authority=owner?null:s.grant;
      s.request=request; s.nonce=nonce; s.used=false; s.result=null; s.deadline=this.now()+15000;
      return packet(op|128,nonce,sign(this.key,signedData('car',s.tx)));
    }
    check(s.tx,'NO_CHALLENGE');
    if (op===OP.POLL) {
      check(s.used && same(body,s.nonce),'WRONG_TRANSACTION');
      return this.result(s,op);
    }
    check(op===OP.PROOF && !s.used,'STALE_REQUEST');
    s.used=true;
    if (!verify(s.public,signedData('phone',s.tx),body)) {
      this.disconnect(link); throw Error('INVALID_PROOF');
    }
    check(this.current(link,channel) && this.now()<s.deadline,'STALE_LINK');
    if(this.state.awaitTracking)check(s.request.action===ACT.CHECK_OWNER,'TRACKING_REQUIRED');
    let code=this.policy(s.authority,s.request.action), state=0;
    if (code===RC.OK) {
      const {action,arg}=s.request;
      if(s.authority){
        const key=b64.encode(s.authority.id),seen=this.state.seen??[];
        if(!seen.includes(key)){check(seen.length<96,'TRACKING_FULL');this.commit({...this.state,seen:[...seen,key]});}
      }
      if (action===ACT.TIME || action===ACT.REVOKE) {
        try {
          if (action===ACT.TIME) {
            const unix=number(arg);
            check(unix>=Math.max(this.state.floor,this.unix()??0),'CLOCK_ROLLBACK');
            this.commit({...this.state,floor:unix}); this.clock={unix,at:this.now()};
          } else {
            const key=b64.encode(arg);
            check(!same(arg,OWNER),'INVALID_GRANT');
            if (!this.state.revoked.includes(key)) {
              check(this.state.revoked.length<96,'REVOCATION_TABLE_FULL');
              this.commit({...this.state,revoked:[...this.state.revoked,key]});
            }
          }
        } catch { code=RC.STORAGE; }
      } else if (action===ACT.CHECK_OWNER) {
        if(!this.state.owner) {
          const staged=this.state.staged;check(staged && same(s.public,b64.decode(staged.key)),'STALE_KEY');
          this.commit({...this.state,owner:staged.key,ticket:staged.ticket,staged:null,awaitTracking:!!this.factory});this.cancelPair(true);
        }
        code=RC.OK;
      }
      else if (action===ACT.TAP_RESULT) {
        const tap=this.taps.get(b64.encode(arg));
        code=tap?.code??RC.UNKNOWN; state=tap?.state??0;
      }
      else if (this.bus) { code=RC.BUSY; }
      else {
        const token=b64.encode(s.nonce);
        this.bus={token,link,channel,deadline:this.now()+300,abandoned:false};
        let accepted;
        try { accepted=this.port.submit({token,action,role:s.authority?'friend':'owner',request:b64.encode(s.nonce)}); }
        catch { this.completeBus(RC.UNKNOWN,0); }
        if (this.bus && !accepted) this.completeBus(RC.CAN_NOT_READY,0);
        code=s.result?.[0]??RC.PENDING; state=s.result?.[1]??0;
      }
    }
    if (code!==RC.PENDING) s.result=Uint8Array.of(code,state);
    return this.result(s,op);
  }
  enroll(link,channel,op,body) {
    const w=this.window, ctx=this.factory?ceremonyContext(this.car,w.salt,channel):context(this.car,w.salt,channel);
    if(op===OP.OFFER){
      fixed(body,0);check(this.factory && !this.pair && w.attempts<3,'REISSUE_VERIFIER');
      this.commit({...this.state,tries:{ticket:w.ticket,used:w.attempts+1}});w.attempts++;
      const offer=vehicleOffer(w.w0);this.pair={link,offer};return packet(op|128,parameters,offer.shareV);
    }
    if(op===OP.SHARE && this.factory){
      const p=this.pair;check(p?.link===link && p.offer,'OFFER_REQUIRED');
      const points=vehicleFinish(w,p.offer,body);
      const k=ceremonyKeys(ctx,w.w0,body,p.offer.shareV,points);
      wipe(p.offer.y,points.Z,points.V);p.offer=null;p.confirmP=k.M2;p.shared=k.shared;p.confirmed=false;
      return packet(op|128,k.M1);
    }
    if (op===OP.SHARE) {
      check(!this.pair && w.attempts<3,'BUSY'); w.attempts++;
      validKey(body);
      const server=pake.serverRespond({w0:w.w0,L:w.L,shareP:body});
      const k=pake.deriveKeys({context:ctx,idProver:proverId,idVerifier:verifierId,w0:w.w0,shareP:body,...server});
      this.pair={link,confirmP:k.confirmP,shared:k.K_shared,confirmed:false};
      wipe(server.y,server.Z,server.V,k.K_main,k.K_confirmP,k.K_confirmV);
      return packet(op|128,server.shareV,k.confirmV);
    }
    const p=this.pair; check(p?.link===link,'WRONG_SESSION');
    if (op===OP.CONFIRM) {
      check(!p.confirmed && p.confirmP && same(fixed(body,this.factory?16:32),p.confirmP),'WRONG_CODE');
      p.confirmed=true; wipe(p.confirmP); return packet(op|128);
    }
    check(p.confirmed,'CONFIRM_REQUIRED');
    const owner=validKey(box(p.shared,ctx,'bind',fixed(body,93),true));
    const receipt=box(p.shared,ctx,'receipt',sha256(owner));
    check(this.current(link,channel) && this.now()<w.deadline,'WINDOW_CLOSED');
    const key=b64.encode(owner),ticket=w.ticket??0;
    check(!(this.state.retired??[]).includes(key),'RETIRED_KEY');
    if(channel==='NFC'){
      check(!this.state.staged || this.state.staged.key===key,'PENDING_REGISTRATION');
      this.commit({...this.state,staged:{key,ticket}});this.links.get(link).staging=true;
    }else this.commit({...this.state,owner:key,staged:null,ticket,awaitTracking:!!this.factory});
    this.cancelPair(true);
    return packet(op|128,receipt);
  }
  result(s,op) {
    const value=s.result??Uint8Array.of(RC.PENDING,0);
    return packet(op|128,value,sign(this.key,signedData('result',s.tx,value)));
  }
  completeBus(code,state) {
    const bus=this.bus; this.bus=null;
    if (!bus) return;
    if (bus.channel==='NFC') {
      if (this.taps.size>=8) this.taps.delete(this.taps.keys().next().value);
      this.taps.set(bus.token,{code,state,until:this.now()+300000});
    }
    if (bus.abandoned) return;
    const s=this.links.get(bus.link);
    if (s && b64.encode(s.nonce)===bus.token) s.result=Uint8Array.of(code,state);
  }
  bodyResult(token,code,state,receivedAt=this.now()) {
    if (this.bus?.token!==token || receivedAt>=this.bus.deadline ||
        ![RC.OK,RC.ALREADY,RC.BODY_FAULT,RC.CONDITIONS].includes(code) || !Number.isInteger(state) || state<0 || state>31) return false;
    this.completeBus(code,state); return true;
  }
}
