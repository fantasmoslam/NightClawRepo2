// SPDX-License-Identifier: MIT
import fs from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {voice,blank,add,space} from './dsp-v5.mjs';
import {encodeWav,metrics} from './wave-tools.mjs';
import {loadEncoder,encodeMp3} from './mp3.mjs';
const here=path.dirname(fileURLToPath(import.meta.url)),root=process.cwd();
const out=path.resolve(process.argv[2]??path.join(here,'output'));
await fs.mkdir(out,{recursive:true});
const bank=JSON.parse(await fs.readFile(path.join(here,'../batches/batch05.json'),'utf8'));
const Encoder=await loadEncoder(process.env.NIGHTCLAW_LAMEJS??path.join(here,'../node_modules/lamejs/lame.all.js'));
const reel=blank(6*bank.patches.length),stats=[],timeline=[],events=[];
for(let [i,p]of bank.patches.entries()){
  let dry=blank(6);
  for(let [j,[time,note,gate,velocity]]of [[.1,60,.7,85],[1.4,67,.7,112],[2.8,63,1.0,98]].entries()){
    const seed=12001+i*7+j;add(dry,voice(p,note,gate,velocity,seed,note),time);
    events.push({patch:p.id,time,note,gate,velocity,seed});
  }
  let rendered=space(dry,p.space??0);for(let a of rendered)for(let n=a.length-5760;n<a.length;n++)a[n]*=(a.length-n)/5760;
  const before=metrics(rendered);if(before.rms<1e-7)throw Error('Silent '+p.id);
  const gain=Math.min(.65/before.peak,.1/before.rms);for(let a of rendered)for(let n=0;n<a.length;n++)a[n]*=gain;
  const after=metrics(rendered);if(after.peak>.99)throw Error('Clipping');add(reel,rendered,i*6);
  const edges=[];for(let note of p.performance.preferredMidiRange){let m=metrics(voice(p,note,.3,127,22001,note));if(m.rms<1e-8)throw Error('Silent edge');edges.push({note,rawPeak:m.peak,rawRms:m.rms});}
  stats.push({id:p.id,...after,gainDb:20*Math.log10(gain),edges});timeline.push({id:p.id,name:p.name,family:p.family,start:i*6,end:(i+1)*6});
  console.log(`${i+1}/${bank.patches.length} ${p.id}`);
}
function frame(id,payload){const h=Buffer.alloc(10);h.write(id);h.writeUInt32BE(payload.length,4);return Buffer.concat([h,payload]);}
function textFrame(id,s){return frame(id,Buffer.concat([Buffer.from([0]),Buffer.from(s,'latin1')]));}
const chapters=timeline.map(x=>{let times=Buffer.alloc(16);times.writeUInt32BE(x.start*1000,0);times.writeUInt32BE(x.end*1000,4);times.writeUInt32BE(0xffffffff,8);times.writeUInt32BE(0xffffffff,12);return frame('CHAP',Buffer.concat([Buffer.from(x.id+'\0'),times,textFrame('TIT2',x.name)]));});
const toc=frame('CTOC',Buffer.concat([Buffer.from('toc\0'),Buffer.from([3,timeline.length]),...timeline.map(x=>Buffer.from(x.id+'\0'))]));
const tag=Buffer.concat([textFrame('TIT2','NightClaw Batch 05 - Keys, Bells and Plucks'),textFrame('TPE1','NightClaw'),textFrame('TALB','Factory Patch Auditions'),toc,...chapters]);
const id3=Buffer.alloc(10);id3.write('ID3');id3[3]=3;for(let n=0;n<4;n++)id3[6+n]=(tag.length>>((3-n)*7))&127;
const mp3=encodeMp3(Encoder,reel);await fs.writeFile(path.join(out,'NightClaw-Batch05-Audio-Preview.mp3'),Buffer.concat([id3,tag,mp3]));
await fs.writeFile(path.join(out,'source.wav'),encodeWav(reel));
await fs.writeFile(path.join(out,'render-metrics.json'),JSON.stringify(stats,null,2));
await fs.writeFile(path.join(out,'timeline.json'),JSON.stringify(timeline,null,2));
await fs.writeFile(path.join(out,'events.json'),JSON.stringify(events,null,2));
console.log(JSON.stringify({patches:bank.patches.length,seconds:bank.patches.length*6,registerEdgeChecks:stats.length*2,source:metrics(reel)}));
