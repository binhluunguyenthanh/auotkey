package com.autokeylite.r2;

import java.util.Arrays;
import android.os.Handler;
import android.os.Looper;
import com.getcapacitor.*;

// The foreground app arms one exchange. Each RF removal ends the current lease.
final class PairMailbox {
    private static final Handler timer=new Handler(Looper.getMainLooper());
    private static PluginCall pending,confirmation;
    private static byte[] next;
    private static boolean selected,sent;
    static synchronized void arm(PluginCall call){
        if(confirmation!=null || pending!=null || selected){call.reject("NFC_BUSY");return;}
        confirmation=call;timer.postDelayed(()->{synchronized(PairMailbox.class){if(call==confirmation)reset();}},60000);
    }
    static synchronized void confirmed(){
        if(confirmation==null)throw new IllegalStateException("NOT_ARMED");
        PluginCall c=confirmation;confirmation=null;selected=true;c.resolve();
    }
    static synchronized void submit(PluginCall call,byte[] frame){
        if(confirmation!=null || pending!=null || frame.length<2 || frame.length>180){call.reject("NFC_BUSY");return;}
        next=frame;pending=call;sent=false;
        timer.postDelayed(()->{synchronized(PairMailbox.class){if(call==pending)reset();}},60000);
    }
    static synchronized void reset(){
        selected=false;next=null;sent=false;
        if(confirmation!=null){PluginCall c=confirmation;confirmation=null;c.reject("NFC_REMOVED_OR_TIMEOUT");}
        if(pending!=null){PluginCall p=pending;pending=null;p.reject("NFC_REMOVED_OR_TIMEOUT");}
    }
    static synchronized byte[] handle(byte[] a,CardProtocol card){
        if(a==null)return null;
        if((a.length==12 || (a.length==13 && a[12]==0)) && Arrays.equals(Arrays.copyOf(a,12),CardProtocol.SELECT)){
            if(confirmation!=null){card.armConfirmation();return null;}
            if(pending==null)return null;
            if(selected)return CardProtocol.DENIED.clone();
            selected=true;return CardProtocol.join(new byte[]{80},CardProtocol.OK);
        }
        if(!selected)return null;
        if(a.length<6 || a[0]!=(byte)0x80 || a[2]!=0 || a[3]!=0 || a.length!=(a[4]&255)+6 || a[a.length-1]!=0)return CardProtocol.DENIED.clone();
        if(a[1]==0x75 && a.length==6){
            if(next==null || sent)return CardProtocol.join(new byte[]{0},CardProtocol.OK);
            sent=true;return CardProtocol.join(new byte[]{1},next,CardProtocol.OK);
        }
        if(a[1]==0x76 && pending!=null && sent){
            byte[] response=Arrays.copyOfRange(a,5,a.length-1);
            if(response.length<2 || response[0]!=next[0] || response[1]!=(byte)(next[1]|128)){reset();return CardProtocol.DENIED.clone();}
            JSObject r=new JSObject();r.put("frame",Keys.enc(response));
            PluginCall p=pending;pending=null;next=null;sent=false;p.resolve(r);return CardProtocol.OK.clone();
        }
        return CardProtocol.DENIED.clone();
    }
}
