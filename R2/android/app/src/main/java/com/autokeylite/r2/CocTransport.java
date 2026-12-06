package com.autokeylite.r2;

import android.bluetooth.*;
import android.os.Build;
import com.getcapacitor.*;
import com.getcapacitor.annotation.CapacitorPlugin;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.util.concurrent.*;

@CapacitorPlugin(name="CocTransport")
public class CocTransport extends Plugin {
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private final ScheduledExecutorService deadlines=Executors.newSingleThreadScheduledExecutor();
    private BluetoothSocket socket;
    private synchronized void close(BluetoothSocket which){
        if(which!=null)try{which.close();}catch(IOException ignored){}
        if(socket==which)socket=null;
    }
    @PluginMethod public synchronized void stop(PluginCall c){close(socket);c.resolve();}
    @PluginMethod public void open(PluginCall c){
        if(Build.VERSION.SDK_INT<29){c.reject("ANDROID_10_REQUIRED");return;}
        try{
            BluetoothDevice peer=getContext().getSystemService(BluetoothManager.class).getAdapter().getRemoteDevice(c.getString("address"));
            int psm=c.getInt("psm",0);
            if(psm<128 || psm>255 || peer.getBondState()!=BluetoothDevice.BOND_BONDED)throw new IOException("BOND_OR_PSM");
            BluetoothSocket next=peer.createL2capChannel(psm);
            synchronized(this){close(socket);socket=next;}
            io.execute(()->{
                ScheduledFuture<?> alarm=deadlines.schedule(()->close(next),12,TimeUnit.SECONDS);
                try{next.connect();c.resolve();}catch(Exception e){close(next);c.reject("COC_CONNECT");}finally{alarm.cancel(false);}
            });
        }catch(Exception e){c.reject("COC_UNAVAILABLE");}
    }
    @PluginMethod public synchronized void exchange(PluginCall c){
        BluetoothSocket current=socket;
        if(current==null){c.reject("COC_CLOSED");return;}
        io.execute(()->{
            ScheduledFuture<?> alarm=deadlines.schedule(()->close(current),12,TimeUnit.SECONDS);
            try{
                byte[] request=Keys.b64(c.getString("frame"));
                if(request.length<2 || request.length>180)throw new IOException("SIZE");
                byte[] frame=new byte[request.length+2];frame[1]=(byte)request.length;System.arraycopy(request,0,frame,2,request.length);
                DataOutputStream out=new DataOutputStream(current.getOutputStream());out.write(frame);out.flush();
                DataInputStream in=new DataInputStream(current.getInputStream());int size=in.readUnsignedShort();
                if(size<2 || size>180)throw new IOException("SIZE");
                byte[] data=new byte[size];in.readFully(data);
                JSObject r=new JSObject();r.put("frame",Keys.enc(data));c.resolve(r);
            }catch(Exception e){close(current);c.reject("COC_EXCHANGE");}finally{alarm.cancel(false);}
        });
    }
    @Override protected synchronized void handleOnDestroy(){close(socket);io.shutdownNow();deadlines.shutdownNow();}
}
