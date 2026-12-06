package com.autokeylite.r2;
import android.os.Bundle;
import com.getcapacitor.BridgeActivity;
public class MainActivity extends BridgeActivity {
    @Override public void onCreate(Bundle state){registerPlugin(DigitalKey.class);registerPlugin(CocTransport.class);super.onCreate(state);}
}
