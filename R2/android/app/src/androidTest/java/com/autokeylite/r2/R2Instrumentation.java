package com.autokeylite.r2;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.ComponentName;
import android.content.Context;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.Bundle;
import java.util.Arrays;

/** On-device signature round trip plus manifest resolution. Does not exercise NFC radio. */
public final class R2Instrumentation extends Instrumentation {
    @Override public void onCreate(Bundle arguments){super.onCreate(arguments);start();}
    @Override public void onStart(){
        Bundle report=new Bundle();
        try {
            Context target=getTargetContext();
            ServiceInfo hce=target.getPackageManager().getServiceInfo(new ComponentName(target,OwnerCard.class),PackageManager.GET_META_DATA);
            if(!"android.permission.BIND_NFC_SERVICE".equals(hce.permission)
                || hce.metaData.getInt("android.nfc.cardemulation.host_apdu_service")==0)throw new AssertionError("HCE registration");
            byte[] pub=Keys.publicBytes(true),data=CardProtocol.ascii("AKL2 test signature");
            if(Keys.store().getKey(Keys.ALIAS,null).getEncoded()!=null)throw new AssertionError("export");
            byte[] signature=Keys.sign(data);
            if(!CardProtocol.verify(pub,data,signature))throw new AssertionError("signature");
            data[0]^=1;
            if(CardProtocol.verify(pub,data,signature) || !Arrays.equals(pub,Keys.publicBytes(false)))throw new AssertionError("identity");
            report.putString("evidence","PASS AndroidKeyStore identity ("+Keys.protection()+"), ES256 positive and altered-message check, HCE service registration");
            finish(Activity.RESULT_OK,report);
        }catch(Throwable error){report.putString("failure",error.toString());finish(Activity.RESULT_CANCELED,report);}
    }
}
