// Cryptographic operations are provided by the vendored node-forge library.
// Ciphertext is safe from unauthenticated observers if the HTTP page and
// invitation are obtained intact. The page itself remains unauthenticated.
const F=()=>globalThis.forge;
const bytes=b=>String.fromCharCode(...new Uint8Array(b));
const array=s=>Uint8Array.from(s,c=>c.charCodeAt(0));
function mac(key,msg){
  const h=F().hmac.create();h.start('sha256',key);h.update(msg);return h.digest().getBytes();
}
function equal(a,b){if(a.length!==b.length)return false;let d=0;for(let i=0;i<a.length;i++)d|=a.charCodeAt(i)^b.charCodeAt(i);return d===0;}
function random(n){return bytes(globalThis.crypto.getRandomValues(new Uint8Array(n)));}
function header(type,seq){
  if(seq>=4194304)throw Error("Session expired");
  const h=new Uint8Array(5);h[0]=type;new DataView(h.buffer).setUint32(1,seq,true);return h;
}
function nonce(h){return bytes(h.subarray(1))+"\0".repeat(8);}
export class Records {
  constructor(tx,rx){this.tx=tx;this.rx=rx;this.enc=F().cipher.createCipher("AES-GCM",tx);this.dec=F().cipher.createDecipher("AES-GCM",rx);this.sendSeq=0;this.recvSeq=0;}
  seal(type,plain){
    if(!this.enc||plain.length<1||plain.length>3872)throw Error("Invalid record");
    const h=header(type,this.sendSeq),c=this.enc;
    c.start({iv:nonce(h),additionalData:bytes(h),tagLength:128});
    c.update(F().util.createBuffer(plain));if(!c.finish())throw Error("Encryption failed");
    this.sendSeq++;return array(bytes(h)+c.output.getBytes()+c.mode.tag.getBytes());
  }
  open(data){
    const a=new Uint8Array(data);
    if(a.length<=21||a.length>3893||!equal(bytes(a.subarray(0,5)),bytes(header(a[0],this.recvSeq))))throw Error("Invalid or replayed packet");
    const h=a.subarray(0,5),c=this.dec;
    c.start({iv:nonce(h),additionalData:bytes(h),tagLength:128,tag:F().util.createBuffer(bytes(a.subarray(a.length-16)))});
    c.update(F().util.createBuffer(bytes(a.subarray(5,a.length-16))));
    if(!c.finish())throw Error("Unauthenticated packet");
    this.recvSeq++;return {type:a[0],data:c.output.getBytes()};
  }
  clear(){this.tx=this.rx=this.enc=this.dec=null;}
}
export class Handshake {
  constructor(psk){
    if(!/^[0-9a-f]{32}$/.test(psk)||!globalThis.crypto?.getRandomValues||!F())throw Error("Scan the current QR code or enter its full invitation key.");
    this.psk=psk;this.stage=0;
  }
  next(data){
    const a=bytes(data);
    if(this.stage===0&&a.length===16){
      this.trans=a+random(16);this.stage=1;
      return {send:array(this.trans.slice(16)+mac(this.psk,"SC5-client"+this.trans))};
    }
    if(this.stage===1&&a.length===288){
      const mod=a.slice(0,256);
      if(!equal(a.slice(256),mac(this.psk,"SC5-server"+this.trans+mod)))throw Error("Host authentication failed");
      const f=F(),n=new f.jsbn.BigInteger(f.util.bytesToHex(mod),16);
      if(n.bitLength()!==2048)throw Error("Invalid host key");
      const rsa=f.pki.setRsaPublicKey(n,new f.jsbn.BigInteger("65537",10)),pre=random(32);
      const box=rsa.encrypt(pre,'RSA-OAEP',{md:f.md.sha256.create(),mgf1:{md:f.md.sha256.create()},seed:random(32)});
      const master=mac(this.psk,"SC5-key"+this.trans+pre);
      const records=new Records(mac(master,"SC5-c2s"),mac(master,"SC5-s2c"));
      const finish=mac(this.psk,"SC5-box"+this.trans+box);
      this.psk=this.trans=null;this.stage=2;
      return {send:array(box+finish),records};
    }
    throw Error("Invalid handshake");
  }
}
export const textBytes=s=>bytes(new TextEncoder().encode(s));
export const decode=s=>new TextDecoder().decode(array(s));
export const audioBytes=s=>array(s).buffer;
