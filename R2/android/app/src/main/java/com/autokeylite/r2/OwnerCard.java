package com.autokeylite.r2;
import android.app.KeyguardManager;
import android.content.Context;
import android.content.SharedPreferences;
import android.nfc.cardemulation.HostApduService;
import android.os.Bundle;
import android.os.PowerManager;
public class OwnerCard extends HostApduService {
    private CardProtocol card;
    @Override public void onCreate(){
        super.onCreate();
        SharedPreferences p=getSharedPreferences("r2",MODE_PRIVATE);
        card=new CardProtocol(new CardProtocol.Identity(){
            public byte[] car()throws Exception{
                String k=p.getString("owner",null);
                if(k==null && p.contains("friend"))k=new org.json.JSONObject(p.getString("friend","")).getString("car");
                return k==null?null:Keys.b64(k);
            }
            public byte[] candidate(){
                String value=p.getString("candidate",null);return value==null?null:Keys.b64(value);
            }
            public void confirmed(){PairMailbox.confirmed();}
            public byte[] grant()throws Exception{
                if(!p.contains("friend"))return null;
                String[] parts=new org.json.JSONObject(p.getString("friend","")).getString("grant").split("\\.");
                return CardProtocol.join(Keys.b64(parts[1]),Keys.b64(parts[2]));
            }
            public byte[] sign(byte[] data)throws Exception{return Keys.sign(data);}
            public boolean unlocked(){
                KeyguardManager kg=(KeyguardManager)getSystemService(Context.KEYGUARD_SERVICE);
                PowerManager power=(PowerManager)getSystemService(Context.POWER_SERVICE);
                return kg!=null && power!=null && kg.isDeviceSecure() && !kg.isDeviceLocked() && power.isInteractive();
            }
            public void outcome(String result){p.edit().putString("tap",result).commit();}
        });
    }
    @Override public byte[] processCommandApdu(byte[] data,Bundle extras){KeyguardManager kg=getSystemService(KeyguardManager.class);
        if(kg==null || kg.isDeviceLocked() || !kg.isDeviceSecure()){PairMailbox.reset();return CardProtocol.DENIED.clone();}
        byte[] r=PairMailbox.handle(data,card);return r!=null?r:card.process(data);}
    @Override public void onDeactivated(int reason){PairMailbox.reset();card.removed();}
}
