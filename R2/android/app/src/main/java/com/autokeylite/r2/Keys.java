package com.autokeylite.r2;

import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.security.keystore.KeyInfo;
import android.security.keystore.StrongBoxUnavailableException;
import android.os.Build;
import java.math.BigInteger;
import java.security.*;
import java.security.interfaces.ECPublicKey;
import java.security.spec.*;
import java.util.Arrays;
import java.util.Base64;

final class Keys {
    static final String ALIAS="akl2.device.p256";
    static byte[] b64(String s){return Base64.getUrlDecoder().decode(s);}
    static String enc(byte[] b){return Base64.getUrlEncoder().withoutPadding().encodeToString(b);}
    static KeyStore store() throws Exception {
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");ks.load(null);return ks;
    }
    static byte[] publicBytes(boolean create)throws Exception{return publicBytes(create,false);}
    static synchronized byte[] publicBytes(boolean create,boolean strongBox) throws Exception {
        KeyStore ks=store();
        if(!ks.containsAlias(ALIAS)){
            if(!create)throw new GeneralSecurityException("KEY_MISSING");
            KeyPairGenerator gen=KeyPairGenerator.getInstance("EC","AndroidKeyStore");
            KeyGenParameterSpec.Builder spec=new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_SIGN|KeyProperties.PURPOSE_VERIFY)
                .setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1")).setDigests(KeyProperties.DIGEST_SHA256);
            try {
                if(strongBox && Build.VERSION.SDK_INT>=28)spec.setIsStrongBoxBacked(true);
                gen.initialize(spec.build());gen.generateKeyPair();
            }catch(StrongBoxUnavailableException e){
                if(!strongBox)throw e;
                spec.setIsStrongBoxBacked(false);gen.initialize(spec.build());gen.generateKeyPair();
            }
        }
        ECPublicKey pub=(ECPublicKey)ks.getCertificate(ALIAS).getPublicKey();
        return CardProtocol.join(new byte[]{4},scalar(pub.getW().getAffineX()),scalar(pub.getW().getAffineY()));
    }
    static String protection()throws Exception{
        PrivateKey key=(PrivateKey)store().getKey(ALIAS,null);
        KeyInfo info=KeyFactory.getInstance("EC","AndroidKeyStore").getKeySpec(key,KeyInfo.class);
        if(Build.VERSION.SDK_INT>=31){
            switch(info.getSecurityLevel()){
                case KeyProperties.SECURITY_LEVEL_STRONGBOX:return "StrongBox";
                case KeyProperties.SECURITY_LEVEL_TRUSTED_ENVIRONMENT:return "TEE";
                case KeyProperties.SECURITY_LEVEL_SOFTWARE:return "software";
                default:return "unknown";
            }
        }
        return info.isInsideSecureHardware()?"hardware":"software";
    }
    static byte[] scalar(BigInteger n){
        byte[] out=new byte[32], raw=n.toByteArray();
        int len=Math.min(raw.length,32);System.arraycopy(raw,raw.length-len,out,32-len,len);return out;
    }
    static byte[] sign(byte[] payload) throws Exception {
        Signature signer=Signature.getInstance("SHA256withECDSA");
        signer.initSign((PrivateKey)store().getKey(ALIAS,null));signer.update(CardProtocol.jws(payload));
        byte[] der=signer.sign();int len=der[3]&255, pos=4+len;
        if(der[0]!=48 || der[2]!=2 || der[pos]!=2 || pos+2+(der[pos+1]&255)!=der.length)throw new SignatureException();
        return CardProtocol.join(scalar(new BigInteger(1,Arrays.copyOfRange(der,4,pos))),
            scalar(new BigInteger(1,Arrays.copyOfRange(der,pos+2,der.length))));
    }
}
