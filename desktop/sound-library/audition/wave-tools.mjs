import fs from 'node:fs/promises';
export function decodeWav(b) {
  if(b.toString('ascii',0,4)!=='RIFF'||b.toString('ascii',8,12)!=='WAVE')throw Error('Not RIFF WAVE');
  let fmt,data,loop;
  for(let p=12;p+8<=b.length;){let id=b.toString('ascii',p,p+4),n=b.readUInt32LE(p+4),s=p+8;if(s+n>b.length)throw Error('Truncated chunk '+id);
    if(id==='fmt '){let tag=b.readUInt16LE(s);if(tag===65534)tag=b.readUInt16LE(s+24);fmt={tag,channels:b.readUInt16LE(s+2),rate:b.readUInt32LE(s+4),align:b.readUInt16LE(s+12),bits:b.readUInt16LE(s+14)};}
    if(id==='data')data=b.subarray(s,s+n);
    if(id==='smpl'&&n>=60&&b.readUInt32LE(s+28)>0)loop={start:b.readUInt32LE(s+44),end:b.readUInt32LE(s+48)};
    p=s+n+(n%2);
  }
  if(!fmt||!data||![1,3].includes(fmt.tag)||![16,24,32].includes(fmt.bits)||fmt.tag===3&&fmt.bits!==32||fmt.channels<1||fmt.channels>2)throw Error('Unsupported WAV '+JSON.stringify(fmt));
  let count=Math.floor(data.length/fmt.align),channels=Array.from({length:fmt.channels},()=>new Float32Array(count));
  for(let i=0;i<count;i++)for(let c=0;c<fmt.channels;c++){let p=i*fmt.align+c*fmt.bits/8;let v=fmt.tag===3?data.readFloatLE(p):fmt.bits===16?data.readInt16LE(p)/32768:fmt.bits===24?data.readIntLE(p,3)/8388608:data.readInt32LE(p)/2147483648;if(!Number.isFinite(v))throw Error('Nonfinite WAV');channels[c][i]=v;}
  return {...fmt,frames:count,duration:count/fmt.rate,channels,loop};
}
export function encodeWav(channels,rate=48000) {
  let n=channels[0].length,c=channels.length,b=Buffer.alloc(44+n*c*2);
  b.write('RIFF');b.writeUInt32LE(b.length-8,4);b.write('WAVEfmt ',8);b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(c,22);b.writeUInt32LE(rate,24);b.writeUInt32LE(rate*c*2,28);b.writeUInt16LE(c*2,32);b.writeUInt16LE(16,34);b.write('data',36);b.writeUInt32LE(n*c*2,40);
  for(let i=0;i<n;i++)for(let k=0;k<c;k++){let v=channels[k][i];if(!Number.isFinite(v))throw Error('Nonfinite render');if(Math.abs(v)>1)throw Error('Clipped render');b.writeInt16LE(Math.round(v*32767),44+(i*c+k)*2);}
  return b;
}
export function parseMap(text) {
  text=text.replace(/\/\/[^\n]*/g,'');let global={},group={},regions=[];
  for(let m of text.matchAll(/<(global|group|region)>([\s\S]*?)(?=<|$)/g)){let v={};for(let x of m[2].matchAll(/(\w+)\s*=\s*([^\s]+)/g))v[x[1]]=x[2];if(m[1]==='global')global=v;else if(m[1]==='group')group=v;else regions.push({...global,...group,...v});}
  return regions;
}
export function candidates(regions,note,velocity) {
  return regions.filter(r=>note>=+(r.lokey??r.key??0)&&note<=+(r.hikey??r.key??127)&&velocity>=+(r.lovel??0)&&velocity<=+(r.hivel??127));
}
export function metrics(channels){let peak=0,sum=0;for(let ch of channels)for(let v of ch){if(!Number.isFinite(v))throw Error('Nonfinite');peak=Math.max(peak,Math.abs(v));sum+=v*v;}return {peak,peakDb:20*Math.log10(peak||1e-12),rms:Math.sqrt(sum/(channels.length*channels[0].length))};}
export async function loadWav(file){return decodeWav(await fs.readFile(file));}
