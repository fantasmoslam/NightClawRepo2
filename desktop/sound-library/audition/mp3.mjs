// SPDX-License-Identifier: MIT
import fs from 'node:fs/promises';
export async function loadEncoder(file){
  // The encoder is the pinned, integrity-checked upstream JS distribution.
  // Keep it function-scoped while using native same-realm typed arrays.
  return new Function((await fs.readFile(file,'utf8'))+';return lamejs.Mp3Encoder;')();
}
export function encodeMp3(Encoder,channels,rate=48000,kbps=192){
  const encoder=new Encoder(2,rate,kbps),parts=[];
  const pcm=channels.map(a=>Int16Array.from(a,v=>{if(!Number.isFinite(v)||Math.abs(v)>1)throw Error('Bad MP3 input');return Math.round(v*32767);}));
  for(let i=0;i<pcm[0].length;i+=1152){const chunk=encoder.encodeBuffer(pcm[0].subarray(i,i+1152),pcm[1].subarray(i,i+1152));if(chunk.length)parts.push(Buffer.from(chunk));}
  const tail=encoder.flush();if(tail.length)parts.push(Buffer.from(tail));return Buffer.concat(parts);
}
