package com.autokeylite.r2;
import java.io.*;
import java.math.BigInteger;
import java.security.*;
import java.security.interfaces.ECPublicKey;
import java.security.spec.*;
import java.util.*;

/** Host fixture for the exact Android HCE message handler. Only public wire messages leave this process. */
public final class CardPeer implements CardProtocol.Identity {
    private final KeyPair pair;
    private byte[] car,grant;
    public byte[] grant(){return grant;}
    private String outcome="NONE";
    private boolean unlocked=true;
    public void confirmed(){outcome="CONFIRMED";}
    private final CardProtocol card=new CardProtocol(this);
    private CardPeer()throws Exception{
        var g=KeyPairGenerator.getInstance("EC");g.initialize(new ECGenParameterSpec("secp256r1"));pair=g.generateKeyPair();
    }
    public byte[] car(){return car;}
    public void outcome(String value){outcome=value;}
    public boolean unlocked(){return unlocked;}
    static byte[] coord(BigInteger n){byte[] buf=n.toByteArray();return Arrays.copyOfRange(CardProtocol.join(new byte[32],buf),buf.length,buf.length+32);}
    public byte[] sign(byte[] payload)throws Exception{
        var s=Signature.getInstance("SHA256withECDSAinP1363Format");s.initSign(pair.getPrivate());s.update(CardProtocol.jws(payload));return s.sign();
    }
    String request(String line)throws Exception{
        var hex=HexFormat.of();
        if(line.equals("KEY")){var p=((ECPublicKey)pair.getPublic()).getW();return hex.formatHex(CardProtocol.join(new byte[]{4},coord(p.getAffineX()),coord(p.getAffineY())));}
        if(line.startsWith("GRANT ")){grant=hex.parseHex(line.substring(6));return "OK";}
        if(line.startsWith("CAR ")){car=hex.parseHex(line.substring(4));return "OK";}
        if(line.equals("ARM")){card.armConfirmation();return "OK";}
        if(line.equals("REMOVE")){card.removed();return "OK";}
        if(line.equals("STATUS"))return outcome;
        if(line.startsWith("SIGN "))return hex.formatHex(sign(hex.parseHex(line.substring(5))));
        if(line.equals("LOCK")){unlocked=false;return "OK";}
        if(line.startsWith("APDU "))return hex.formatHex(card.process(hex.parseHex(line.substring(5))));
        throw new IOException("Unknown fixture operation");
    }
    public static void main(String[] args)throws Exception{
        var p=new CardPeer();var input=new BufferedReader(new InputStreamReader(System.in));
        for(String line;(line=input.readLine())!=null;)System.out.println(p.request(line));
    }
}
