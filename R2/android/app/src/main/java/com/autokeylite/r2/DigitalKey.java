package com.autokeylite.r2;
import android.app.KeyguardManager;
import android.content.Context;
import android.content.Intent;
import android.app.Activity;
import androidx.activity.result.ActivityResult;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.nfc.NfcAdapter;
import com.getcapacitor.*;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.getcapacitor.annotation.ActivityCallback;
@CapacitorPlugin(name="DigitalKey")
public class DigitalKey extends Plugin {
    private volatile long approvedUntil;
    private SharedPreferences prefs(){return getContext().getSharedPreferences("r2",Context.MODE_PRIVATE);}
    @PluginMethod public void approve(PluginCall c){
        KeyguardManager k=getContext().getSystemService(KeyguardManager.class);
        Intent prompt=k==null?null:k.createConfirmDeviceCredentialIntent("AutoKey Lite R2",c.getString("reason"));
        if(prompt==null){c.reject("DEVICE_LOCK_REQUIRED");return;}
        startActivityForResult(c,prompt,"approved");
    }
    @ActivityCallback private void approved(PluginCall c,ActivityResult r){
        if(c!=null){if(r.getResultCode()==Activity.RESULT_OK){approvedUntil=android.os.SystemClock.elapsedRealtime()+30000;c.resolve();}else c.reject("CANCELLED");}
    }
    @PluginMethod public void confirmNfc(PluginCall c){
        try{ready();if(android.os.SystemClock.elapsedRealtime()>=approvedUntil)throw new Exception("APPROVAL_REQUIRED");
            approvedUntil=0;PairMailbox.arm(c);}catch(Exception e){c.reject(e.getMessage());}
    }
    @PluginMethod public void nfcFrame(PluginCall c){
        try{ready();PairMailbox.submit(c,Keys.b64(c.getString("frame")));}catch(Exception e){c.reject("NFC_NOT_READY");}
    }
    private void ready()throws Exception{
        KeyguardManager k=getContext().getSystemService(KeyguardManager.class);
        if(k==null || !k.isDeviceSecure() || k.isDeviceLocked())throw new Exception("DEVICE_LOCK_REQUIRED");
    }
    @PluginMethod public void status(PluginCall c) {
        try{
            ready();SharedPreferences p=prefs();JSObject r=new JSObject();
            r.put("pub",Keys.enc(Keys.publicBytes(!p.contains("owner")&&!p.contains("candidate")&&!p.contains("friend"),getContext().getPackageManager().hasSystemFeature("android.hardware.strongbox_keystore"))));
            r.put("security",Keys.protection());
            for(String k:new String[]{"candidate","owner","friend","tap"})r.put(k,p.getString(k,""));
            PackageManager pm=getContext().getPackageManager();NfcAdapter n=NfcAdapter.getDefaultAdapter(getContext());
            r.put("ble",pm.hasSystemFeature(PackageManager.FEATURE_BLUETOOTH_LE));
            r.put("hce",pm.hasSystemFeature(PackageManager.FEATURE_NFC_HOST_CARD_EMULATION));r.put("nfcOn",n!=null&&n.isEnabled());
            c.resolve(r);
        }catch(Exception e){c.reject(e.getMessage());}
    }
    @PluginMethod public void sign(PluginCall c){
        try{ready();if(android.os.SystemClock.elapsedRealtime()>=approvedUntil)throw new Exception("APPROVAL_REQUIRED");approvedUntil=0;byte[] msg=Keys.b64(c.getString("data"));if(msg.length>180)throw new Exception("SIZE");
            JSObject r=new JSObject();r.put("signature",Keys.enc(Keys.sign(msg)));c.resolve(r);
        }catch(Exception e){c.reject(e.getMessage());}
    }
    @PluginMethod public void save(PluginCall c){
        try{ready();String field=c.getString("field"),value=c.getString("value");SharedPreferences p=prefs();
            if(value==null || value.length()>2048 || !("candidate".equals(field)||"owner".equals(field)||"friend".equals(field)))throw new Exception("INVALID");
            if(!field.equals("friend") && (Keys.b64(value).length!=65 || p.contains("friend") ||
                (p.contains("owner") && !value.equals(p.getString("owner","")))))throw new Exception("IDENTITY_CONFLICT");
            if(field.equals("owner") && !value.equals(p.getString("candidate","")))throw new Exception("CANDIDATE_MISMATCH");
            if(field.equals("candidate") && p.contains("candidate") && !value.equals(p.getString("candidate","")))throw new Exception("PENDING_REGISTRATION");
            if(field.equals("friend") && (p.contains("owner")||p.contains("candidate")))throw new Exception("IDENTITY_CONFLICT");
            SharedPreferences.Editor edit=p.edit().putString(field,value);
            if(field.equals("owner"))edit.remove("candidate");
            if(!edit.commit())throw new Exception("STORAGE");c.resolve();
        }catch(Exception e){c.reject(e.getMessage());}
    }
}
