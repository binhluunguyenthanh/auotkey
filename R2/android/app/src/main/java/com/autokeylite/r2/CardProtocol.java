package com.autokeylite.r2;

import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.security.spec.*;
import java.util.Arrays;
import javax.crypto.*;
import javax.crypto.spec.*;
import java.security.interfaces.ECPublicKey;
import java.util.Base64;

/** ISO-DEP application. One proof per RF activation, only for the pinned car and UNLOCK. */
public final class CardProtocol {
    public interface Identity {
        byte[] car() throws Exception;
        byte[] sign(byte[] payload) throws Exception;
        default byte[] candidate()throws Exception{return car();}
        default void confirmed()throws Exception{}
        default byte[] grant() throws Exception {return null;}
        void outcome(String value);
        boolean unlocked();
    }
    static final byte[] SELECT={0,(byte)0xa4,4,0,7,(byte)0xf0,65,75,76,50,1,1};
    static final byte[] OK={(byte)0x90,0}, DENIED={0x69,(byte)0x85};
    private final Identity identity;
    private final SecureRandom rng=new SecureRandom();
    private byte[] car,begin,tx;
    private String receipt;
    private byte[] ctx,secret,grant;
    private int stage;
    private boolean confirmOwner;
    public void armConfirmation(){if(stage==0)confirmOwner=true;}
    public CardProtocol(Identity identity){this.identity=identity;}
    static byte[] ascii(String s){return s.getBytes(StandardCharsets.US_ASCII);}
    public static byte[] join(byte[]... parts){
        int n=0;for(byte[] b:parts)n+=b.length;
        byte[] out=new byte[n];int pos=0;
        for(byte[] b:parts){System.arraycopy(b,0,out,pos,b.length);pos+=b.length;}return out;
    }
    static byte[] hash(byte[] b)throws Exception{return MessageDigest.getInstance("SHA-256").digest(b);}
    public static byte[] jws(byte[] b){
        return ascii("eyJhbGciOiJFUzI1NiJ9."+Base64.getUrlEncoder().withoutPadding().encodeToString(b));
    }
    private static byte[] signed(String phase,byte[] tx,byte[] data)throws Exception{
        return join(ascii("AKL2/"+phase+"/"),hash(tx),data);
    }
    static boolean verify(byte[] pub,byte[] payload,byte[] raw)throws Exception {
        if(pub.length!=65 || pub[0]!=4 || raw.length!=64)return false;
        AlgorithmParameters p=AlgorithmParameters.getInstance("EC");p.init(new ECGenParameterSpec("secp256r1"));
        ECPoint point=new ECPoint(new BigInteger(1,Arrays.copyOfRange(pub,1,33)),new BigInteger(1,Arrays.copyOfRange(pub,33,65)));
        PublicKey key=KeyFactory.getInstance("EC").generatePublic(new ECPublicKeySpec(point,p.getParameterSpec(ECParameterSpec.class)));
        byte[] r=new BigInteger(1,Arrays.copyOf(raw,32)).toByteArray(),s=new BigInteger(1,Arrays.copyOfRange(raw,32,64)).toByteArray();
        byte[] der=join(new byte[]{48,(byte)(4+r.length+s.length),2,(byte)r.length},r,new byte[]{2,(byte)s.length},s);
        Signature v=Signature.getInstance("SHA256withECDSA");v.initVerify(key);v.update(jws(payload));return v.verify(der);
    }
    private static byte[] coordinate(BigInteger n){
        byte[] a=n.toByteArray(),out=new byte[32];int count=Math.min(32,a.length);
        System.arraycopy(a,a.length-count,out,32-count,count);return out;
    }
    private byte[] crypt(String phase,byte[] data,boolean decrypt)throws Exception {
        Mac mac=Mac.getInstance("HmacSHA256");mac.init(new SecretKeySpec(hash(ctx),"HmacSHA256"));
        byte[] prk=mac.doFinal(secret);mac.init(new SecretKeySpec(prk,"HmacSHA256"));
        byte[] key=mac.doFinal(join(ascii("AKL2/rf-"+phase),new byte[]{1}));
        byte[] iv=new byte[12];if(decrypt)System.arraycopy(data,0,iv,0,12);else rng.nextBytes(iv);
        try {
            Cipher aes=Cipher.getInstance("AES/GCM/NoPadding");
            aes.init(decrypt?Cipher.DECRYPT_MODE:Cipher.ENCRYPT_MODE,new SecretKeySpec(key,"AES"),new GCMParameterSpec(128,iv));
            aes.updateAAD(ctx);return decrypt?aes.doFinal(data,12,data.length-12):join(iv,aes.doFinal(data));
        }finally{Arrays.fill(key,(byte)0);Arrays.fill(prk,(byte)0);}
    }
    public byte[] process(byte[] a) {
        try {
            if(!identity.unlocked() || a==null)throw new GeneralSecurityException();
            if((a.length==12 || (a.length==13 && a[12]==0)) && Arrays.equals(Arrays.copyOf(a,12),SELECT)) {
                if(stage!=0)throw new GeneralSecurityException();
                car=confirmOwner?identity.candidate():identity.car();if(car==null || car.length!=65)throw new GeneralSecurityException();
                grant=confirmOwner?null:identity.grant();stage=1;return join(new byte[]{(byte)(confirmOwner?83:68)},OK);
            }
            if(a.length<6 || a[0]!=(byte)0x80 || a[2]!=0 || a[3]!=0)throw new GeneralSecurityException();
            int len=a[4]&255;if(a.length!=len+6 || a[a.length-1]!=0)throw new GeneralSecurityException();
            byte[] p=Arrays.copyOfRange(a,5,5+len);
            if(stage==1 && a[1]==0x70 && len==82 && p[0]==(confirmOwner?7:1) && p[1]==4){
                KeyPairGenerator gen=KeyPairGenerator.getInstance("EC");gen.initialize(new ECGenParameterSpec("secp256r1"));
                KeyPair ep=gen.generateKeyPair();ECPublicKey local=(ECPublicKey)ep.getPublic();ECPoint point=local.getW();
                ECPoint other=new ECPoint(new BigInteger(1,Arrays.copyOfRange(p,2,34)),new BigInteger(1,Arrays.copyOfRange(p,34,66)));
                PublicKey remote=KeyFactory.getInstance("EC").generatePublic(new ECPublicKeySpec(other,local.getParams()));
                KeyAgreement agree=KeyAgreement.getInstance("ECDH");agree.init(ep.getPrivate());agree.doPhase(remote,true);secret=agree.generateSecret();
                byte[] salt=new byte[16];rng.nextBytes(salt);
                begin=join(new byte[]{(byte)(confirmOwner?18:2)},grant==null?new byte[16]:Arrays.copyOfRange(grant,18,34),salt);
                byte[] answer=join(new byte[]{4},coordinate(point.getAffineX()),coordinate(point.getAffineY()),begin);
                ctx=join(p,answer);stage=grant==null?3:2;return join(answer,OK);
            }
            if(stage==2 && a[1]==0x74 && len==64 && verify(car,signed("reader",ctx,new byte[0]),p)){
                stage=3;return join(crypt("grant",grant,false),OK);
            }
            if(stage==3 && a[1]==0x71){
                byte[] challenge=crypt("car",p,true);if(challenge.length!=80)throw new GeneralSecurityException();
                byte[] nonce=Arrays.copyOf(challenge,16);
                tx=join(ascii("AKL2/NFC/"),Arrays.copyOf(hash(car),16),begin,nonce,hash(ctx));
                if(!verify(car,signed("car",tx,new byte[0]),Arrays.copyOfRange(challenge,16,80)))throw new GeneralSecurityException();
                byte[] proof=crypt("phone",identity.sign(signed("phone",tx,new byte[0])),false);
                receipt=Base64.getUrlEncoder().withoutPadding().encodeToString(nonce);
                if(!confirmOwner)identity.outcome("UNKNOWN/"+receipt);stage=4;return join(proof,OK);
            }
            if(stage==4 && a[1]==0x72){
                byte[] result=crypt("result",p,true);if(result.length!=66)throw new GeneralSecurityException();
                byte[] data=Arrays.copyOf(result,2);
                if(!verify(car,signed("result",tx,data),Arrays.copyOfRange(result,2,66)) || data[0]==8)throw new GeneralSecurityException();
                if(confirmOwner){if(data[0]!=0)throw new GeneralSecurityException();identity.confirmed();}
                else identity.outcome((data[0]&255)+"/"+(data[1]&255)+"/"+receipt);
                removed();stage=-1;return OK.clone();
            }
        }catch(Exception ignored){}
        removed();stage=-1;return DENIED.clone();
    }
    public void removed(){if(secret!=null)Arrays.fill(secret,(byte)0);secret=null;ctx=null;confirmOwner=false;begin=null;tx=null;car=null;receipt=null;stage=0;}
}
