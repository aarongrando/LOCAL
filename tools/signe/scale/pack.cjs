// SPDX-License-Identifier: GPL-3.0-only
const fs=require('fs'),z=require('zlib');
// The source is a non-interlaced 8-bit RGB PNG. Reverse its per-row filters.
function readRGB(file){
  const src=fs.readFileSync(file),w=src.readUInt32BE(16),h=src.readUInt32BE(20),idat=[];
  if(src[24]!==8||src[25]!==2||src[28]!==0)throw Error("Expected 8-bit RGB");
  for(let i=8;i<src.length;){
    const n=src.readUInt32BE(i);
    if(src.toString("ascii",i+4,i+8)==="IDAT")idat.push(src.subarray(i+8,i+8+n));
    i+=n+12;
  }
  const raw=z.inflateSync(Buffer.concat(idat)),rgb=Buffer.alloc(w*h*3);
  for(let y=0,i=0,j=0;y<h;y++){
    const mode=raw[i++];
    for(let x=0;x<w*3;x++,j++){
      const a=x<3?0:rgb[j-3], b=rgb[j-w*3]||0, c=x<3?0:rgb[j-w*3-3]||0;
      const da=Math.abs(b-c),db=Math.abs(a-c),dc=Math.abs(a+b-c-c);
      const paeth=da<=db&&da<=dc?a:db<=dc?b:c;
      rgb[j]=raw[i++]+[0,a,b,(a+b)>>1,paeth][mode];
    }
  }
  return {rgb,w,h};
}
// Byte rANS. Quantize each histogram to 256 slots (inclusive upper bounds).
function model(h){
  // Slot zero must belong to symbol zero (no negative inclusive edge).
  if(!h[0])h[0]=1;
  const f=h.map(n=>n?1:0);
  for(let n=f.reduce((a,b)=>a+b);n<256;n++){
    let best=-1,b=0;
    for(let k=0;k<h.length;k++)if(h[k]){
      const gain=h[k]*Math.log1p(1/f[k]);
      if(gain>best){best=gain;b=k}
    }
    f[b]++;
  }
  let s=0;
  return f.map(x=>(s+=x)-1)
}
function encode(events,models){
  const out=[];let state=65536;
  for(let i=events.length-1;i>=0;i--){
    const [ctx,k]=events[i],t=models[ctx],lo=k?t[k-1]+1:0,f=t[k]-lo+1;
    if(!f)throw Error("symbol");
    if(state>=f*65536){out.push(state&255);state>>>=8}
    state=Math.floor(state/f)*256+state%f+lo;
  }
  return Buffer.from([state&255,state>>8&255,state>>16,...out.reverse()])
}
const rows=(n,m)=>Array.from({length:n},()=>Array(m).fill(0));
function sounds(raw){
  const counts=rows(18*64,16),items=[];
  for(let i=0;i<18;i++){
    const d=raw.subarray(raw.length-304+i*16),off=d.readUInt32LE(),n=d.readUInt32LE(4);
    const a=off<0x97000?off-0x93000:off-0xb1000+16384;
    let prior=0,changed=0,prev=0;
    const events=[];
    for(let j=0;j<n;j++){
      const v=raw[a+(j>>1)]>>(4*(j&1))&15,k=v^(prev&8);
      const ctx=i*64+8*(changed*4+(prior>>1))+(prev&7);
      events.push([ctx,k]);counts[ctx][k]++;
      changed=k>>3;prior=prev&7;prev=v;
    }
    items.push({events,entry:Buffer.from(d.subarray(0,16))});
  }
  // Share similar contexts between recordings.
  const K=72;
  let c=Array.from({length:K},(_,j)=>counts[Math.floor(j*counts.length/K)]);
  let lookup;
  for(let round=0;round<18;round++){
    const costs=c.map(row=>row.map(n=>Math.log((row.reduce((a,b)=>a+b)+4)/(n+.25))));
    c=rows(K,16);
    lookup=counts.map(row=>{
      let best=Infinity,id=0;
      for(let j=0;j<K;j++){
        let cost=0;
        for(let k=0;k<16;k++)cost+=row[k]*costs[j][k];
        if(cost<best){best=cost;id=j}
      }
      for(let k=0;k<16;k++)c[id][k]+=row[k];
      return id;
    });
  }
  const m=c.map(model);
  for(const item of items){
    item.data=encode(item.events.map(([ctx,k])=>[lookup[ctx],k]),m);
  }
  const tables=Buffer.from([...lookup,...m.flat()]);
  console.log('audio',items.reduce((s,i)=>s+i.data.length,tables.length));
  return {items,tables}
}
function scenes(){
  const {rgb,w,h}=readRGB(__dirname+'/inlays.png');
  if(w!==240||h!==244)throw Error('atlas');
  const counts=rows(32,5).concat(rows(32,32)),pics=[];
  for(let i=0;i<4;i++){
    const pal=[],pixels=[],events=[];
    for(let p=0;p<240*61;p++){
      const k=3*(p+i*240*61),v=rgb[k]>>3<<11|rgb[k+1]>>2<<5|rgb[k+2]>>3;
      if(!pal.includes(v))pal.push(v);
      pixels.push(pal.indexOf(v))
    }
    console.log('colors',pal.length);
    const row=new Uint8Array(242);
    for(let j=0;j<61;j++){
      let a=0,b=0,c=0;
      for(let x=1;x<=240;x++){
        const p=pixels[j*240+x-1],u=row[x],r=row[x+1];
        const t=(a===u)+2*(a===b)+4*(u===b)+8*(r===u)+16*(a===c);
        const sym=p===a?0:p===u?1:p===b?2:p===r?3:4;
        counts[t][sym]++;events.push([t,sym]);
        if(sym===4){counts[32+a][p]++;events.push([32+a,p])}
        b=u;c=a;a=row[x]=p;
      }
    }
    while(pal.length<32)pal.push(0);
    pics.push({events,palette:Buffer.from(pal.flatMap(v=>[v>>8,v&255]))})
  }
  const models=counts.map(model);
  const tables=Buffer.from(models.flat()),data=pics.map(p=>Buffer.concat([p.palette,encode(p.events,models)]));
  console.log('art',data.reduce((n,b)=>n+b.length,tables.length));
  return {tables,data}
}
const raw=fs.readFileSync(process.argv[2]);
if(z.crc32(raw.subarray(0,-16))!==0xe8836691)throw Error("Expected original Local ADPCM bank");
const audio=sounds(raw),art=scenes();
const moth=require('./moth.json'),coverage=Buffer.from(moth.coverage,'base64');
function font(n,subset){
  const f=moth.alphabet[n],h=f.cap+Math.ceil(f.cap/3);
  const out=Buffer.alloc(2+95*2);out[0]=h;out[1]=f.gap;
  const pixels=[];
  for(let c=0;c<95;c++){
    if(subset&&!subset.includes(String.fromCharCode(c+32)))continue;
    const w=f.w[c];
    if(pixels.length>=4096||w>=16)throw Error('font');
    out.writeUInt16LE((pixels.length<<4)+w,2+c*2);
    for(let i=0;i<h*w;i+=4){
      let b=0;
      for(let j=0;j<4 && i+j<h*w;j++){
        const k=i+j,v=coverage[f.at[c]+(k>>1)]>>((k&1)*4)&15;
        b|=Math.round(v/5)<<(2*j);
      }
      pixels.push(b)
    }
  }
  return Buffer.concat([out,Buffer.from(pixels)])
}
const regular=font(0),small=font(1,'EditABCDEFG#'),middle=font(2,' MixolydianHrmPghOuItfnCk0123456789'),large=font(3);
const logo=Buffer.from(fs.readFileSync('firmware/gen/signe_title.inc','utf8').split('sa_logo[]={')[1].split('}')[0].match(/0x[\da-f]+|\d+/g).map(Number));
// The host file is three pieces of flash in address order. The first sector
// stands for the end of the firmware image and holds only the sound models.
// It is not part of the media: the package gives A and B their own addresses.
const MODELS=0x600,A=0x1000,B=0x4000;
const file=Buffer.alloc(0x31000,255),dir=file.length-304,tail=file.length-16;
const flash=at=>at+(at<A?0x92000:at<B?0x93000:0xad000);
if(audio.tables.length!==0x900)throw Error('sound models');
audio.tables.copy(file,MODELS);
const first=[3,13,14];             // HORN, PLATFORM and MOTOR fill A with one byte to spare
let a=A,b=B;
for(const [k,item] of audio.items.entries()){
  const lower=first.includes(k),off=lower?a:b;
  item.data.copy(file,off);
  item.entry.writeUInt32LE(flash(off));
  item.entry.writeUInt16LE(item.data.length,14);
  item.entry.copy(file,dir+16*k);
  if(lower)a+=item.data.length;else b+=item.data.length
}
if(a>B)throw Error("Bank A overflow");
const header=['/* Generated by tools/signe/scale/pack.cjs. */'];
function define(name,n){header.push('#define SG_'+name+' 0x'+n.toString(16)+'u')}
function put(name,data){
  b+=b&1;define(name,flash(b));
  data.copy(file,b);b+=data.length
}
define('SOUND_MODELS',flash(MODELS));define('SOUND_MODELS_BYTES',audio.tables.length);
define('SOUND_MODELS_CRC',z.crc32(audio.tables));
put('ART_MODELS',art.tables);
art.data.forEach((data,i)=>put('ART_'+i,data));
put('FONT_1',small);put('FONT_2',middle);put('FONT_3',large);
put('TITLE',logo);
console.log({a,b,dir,free:dir-b,logo:logo.length,fonts:[regular.length,small.length,middle.length,large.length]});
if(b>dir)throw Error("Bank B overflow");
const id=z.crc32(file.subarray(A,tail));
file.write('SGAM',file.length-16);
file.writeUInt32LE(id,file.length-12);
file.writeUInt32LE(18,file.length-8);
file.writeUInt32LE(0xdded0,file.length-4);
for(let j=4096;j<=file.length;j+=4096)if(file.readUInt16LE(j-250)===0x5441)throw Error('update marker');
define('AMB_ID',id);define('AMB_TAIL',0xddff0);define('AMB_DIR',0xdded0);define('AMB_BYTES',file.length);
define('MEDIA_BYTES',file.length-A);
define('AMB_CRC_A',z.crc32(file.subarray(A,B)));define('AMB_CRC_B',z.crc32(file.subarray(B,tail)));
header.push('#define SG_AMB_SOUND 0xdfa1fc93u /* unchanged decoded samples */');
header.push('enum { SA_TRAFFIC, SA_TYRES, SA_PASS, SA_HORN, SA_WAVES, SA_FIRE, SA_TERN, SA_TERNS, SA_WIND, SA_LEAVES, SA_ROBIN, SA_SONG, SA_CHIRP, SA_PLATFORM, SA_MOTOR, SA_TRAIN, SA_STILE_A, SA_STILE_B, SA_ITEMS };');
fs.writeFileSync('firmware/src/signe_ambience_map.h',header.join('\n')+'\n');
fs.writeFileSync('tools/signe/ambience/signe_ambience.bin',file);
fs.writeFileSync('firmware/gen/signe_regular.inc','/* Moth regular, two-bit coverage. Generated by tools/signe/scale/pack.cjs. */\nstatic const uint8_t sa_regular[]={\n'+Array.from({length:Math.ceil(regular.length/20)},(_,i)=>'    '+Array.from(regular.subarray(i*20,i*20+20)).join(',')+',').join('\n')+'\n};\n');
