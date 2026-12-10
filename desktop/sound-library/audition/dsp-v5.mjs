// SPDX-License-Identifier: MIT
// Original offline audition DSP. Not a replacement for the NightClaw engine.
const TAU=Math.PI*2,SR=48000;
export function noise(seed=17){let s=seed>>>0;return ()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return (s>>>0)/2147483648-1;};}
function blep(t,dt){if(t<dt){t/=dt;return t+t-t*t-1;}if(t>1-dt){t=(t-1)/dt;return t*t+t+t+1;}return 0;}
function osc(phase,dt,type='saw',duty=.5){let p=phase-Math.floor(phase);if(type==='sine')return Math.sin(TAU*p);if(type==='pulse')return (p<duty?1:-1)+blep(p,dt)-blep((p-duty+1)%1,dt);return 2*p-1-blep(p,dt);}
function filter(type,f,q=.707){let w=TAU*Math.min(10000,Math.max(30,f))/SR,c=Math.cos(w),s=Math.sin(w),a=s/(2*q),a0=1+a;let b0,b1,b2;if(type==='band'){b0=a;b1=0;b2=-a;}else{b0=(1-c)/2;b1=1-c;b2=b0;}return {b0:b0/a0,b1:b1/a0,b2:b2/a0,a1:-2*c/a0,a2:(1-a)/a0,z1:0,z2:0};}
function tick(f,x){let y=f.b0*x+f.z1;f.z1=f.b1*x-f.a1*y+f.z2;f.z2=f.b2*x-f.a2*y;return y;}
function env(t,gate,p){let a=p.attack??.01,d=p.decay??.5,s=p.sustain??.7;function held(x){return x<a?x/a:s+(1-s)*Math.exp(-(x-a)/Math.max(.005,d));}return t<=gate?held(t):held(gate)*Math.max(0,1-(t-gate)/(p.release??.3));}
export function voice(p,note,gate,velocity=100,seed=17,fromNote=note){
  let duration=gate+(p.release??.3),count=Math.ceil(duration*SR),out=[new Float32Array(count),new Float32Array(count)],rng=noise(seed);
  let freq=440*2**((note-69)/12),from=440*2**((fromNote-69)/12),ph=[0,.173,.379,.53,.791],cycles=[0,.173,.379,.53,.791],detune=p.detune??7;
  let lp=[filter('low',p.cutoff??8500,.707),filter('low',p.cutoff??8500,.707)];
  let forms=(p.formants??[600,1100,2500]).map(f=>[filter('band',f,4),filter('band',f,4)]);
  let breathBand=[filter('band',2600,2),filter('band',2600,2)];
  let kslen=Math.max(8,Math.round(SR/freq)),ks=Float64Array.from({length:kslen},()=>rng()*.75),ki=0,lastNoise=0;
  let subPhase=0;
  for(let i=0;i<count;i++){
    let t=i/SR,vib=(p.vibrato??0)*Math.min(1,Math.max(0,(t-(p.vibratoDelay??.5))/(p.vibratoFade??.7)))*Math.sin(TAU*(p.vibratoRate??5.1)*t);
    let glide=p.glide??.045;
    let gl=p.role==='lead'&&glide>0?(freq+(from-freq)*Math.exp(-t/glide)):freq,f=gl*2**(vib/1200),dt=f/SR;
    for(let k=0;k<ph.length;k++){let advance=dt*2**(((k-2)*detune/2)/1200);ph[k]=(ph[k]+advance)%1;cycles[k]+=advance;}
    subPhase=(subPhase+dt*.5)%1;let amp=env(t,gate,p)*(velocity/127),raw=[0,0];
    for(let c=0;c<2;c++){
      let phase=ph[c?3:1],engine=p.engine;
      if(engine==='theremin')raw[c]=Math.sin(TAU*ph[2])*(p.fundamental??.9)+Math.sin(2*TAU*ph[2])*(p.harmonic2??.09)+Math.sin(3*TAU*ph[2])*(p.harmonic3??0);
      else if(engine==='analog')raw[c]=.55*osc(ph[c?4:0],dt,p.wave)+.4*osc(ph[2],dt,p.wave,(p.pulseWidth??.45)+(p.pwmDepth??.09)*Math.sin(TAU*(p.pwmRate??.37)*t));
      else if(engine==='ensemble')raw[c]=(osc(ph[c?4:0],dt)+osc(ph[c?3:1],dt)+osc(ph[2],dt))*.28;
      else if(engine==='sub')raw[c]=Math.sin(TAU*ph[2])*.88+Math.sin(TAU*ph[2]*2)*.1+Math.sin(TAU*ph[2]*3)*.04;
      else if(engine==='pulse')raw[c]=osc(phase,dt,'pulse',.25)*(.6+.4*Math.cos(TAU*2*t))*.6+Math.sin(TAU*ph[2])*.35;
      else if(engine==='fm'){let index=((p.index??2)*(.18+.82*Math.exp(-t/(p.indexDecay??.5)))+(p.indexMotion??0)*(.5+.5*Math.sin(TAU*(p.motionRate??.12)*t+c*.25)))*(1+(p.velocityToIndex??0)*(velocity/127-.5));raw[c]=Math.sin(TAU*phase+index*Math.sin(TAU*cycles[c?3:1]*(p.ratio??2)))*.8;}
      else if(engine==='ring')raw[c]=Math.sin(TAU*phase)*(.55+.45*Math.sin(TAU*cycles[c?3:1]*(p.ratio??.5)))+osc(ph[2],dt,'pulse',.3)*.15;
      else if(engine==='phase-distortion'){
        let bend=Math.max(.08,Math.min(.92,(p.bend??.25)+(p.motion??0)*Math.sin(TAU*(p.motionRate??.3)*t)));
        let point=phase<bend?phase/bend*.5:.5+(phase-bend)/(1-bend)*.5;
        raw[c]=Math.cos(TAU*point)*.75+Math.sin(TAU*ph[2])*(p.sub??.15);
      }
      else if(engine==='wavefold'){
        let carrier=Math.sin(TAU*phase)+Math.sin(TAU*phase*2)*.22;
        raw[c]=Math.sin(carrier*((p.fold??2)+(.2+.8*Math.exp(-t/(p.foldDecay??.5)))*(p.foldEnv??1)))*.65+Math.sin(TAU*ph[2])*(p.sub??.25);
      }
      else if(engine==='formant'){
        if(p.formantTarget&&(i&127)===0){let morph=.5-.5*Math.cos(TAU*(p.formantRate??.08)*t);for(let k=0;k<3;k++){let base=(p.formants??[600,1100,2500])[k],next=filter('band',base+(p.formantTarget[k]-base)*morph,4);next.z1=forms[k][c].z1;next.z2=forms[k][c].z2;forms[k][c]=next;}}
        let source=osc(ph[2],dt,p.wave??'saw');raw[c]=forms.reduce((v,pair,k)=>v+tick(pair[c],source)*[1,.8,.4][k],0)*2;
      }
      else if(engine==='partials'){
        let ratios=p.partials??[1,2.01,3.98,6.13],weights=p.partialLevels??[.65,.3,.17,.09];
        raw[c]=ratios.reduce((v,h,k)=>v+Math.sin(TAU*cycles[c?3:1]*h)*weights[k]*(.7+.3*Math.sin(TAU*((p.motionRate??.09)+k*.015)*t+k+c*.4)),0);
      }
      else if(engine==='air')raw[c]=tick(forms[0][c],rng())*(p.airLevel??1.2)+Math.sin(TAU*phase)*(p.toneLevel??.2)+Math.sin(TAU*phase*2.003)*.07;
      else if(engine==='bow'){let sum=0;for(let h=1;h<=8;h++)sum+=Math.sin(TAU*phase*h+.02*Math.sin(TAU*4.7*t))*Math.exp(-h/7)/h;raw[c]=sum*.6;}
      else if(engine==='organ')raw[c]=[1,2,3,4,6].reduce((v,h,k)=>v+Math.sin(TAU*ph[2]*h)*[.6,.35,.24,.14,.08][k],0);
      else if(engine==='current')raw[c]=Math.sin(TAU*phase)*.55+Math.sin(TAU*phase*2+.4*Math.sin(TAU*.19*t))*.25+Math.sin(TAU*ph[c?4:0]*4)*.12;
      else if(engine==='cloud')raw[c]=osc(phase,dt)*.25+Math.sin(TAU*phase)*.35+tick(forms[0][c],rng())*.7;
      else if(engine==='karplus'){if(c===0){let x=ks[ki],y=ks[(ki+1)%kslen];ks[ki]=(x+y)*.5*(p.damping??.985);lastNoise=x;ki=(ki+1)%kslen;}raw[c]=lastNoise;}
      else if(engine==='bell')raw[c]=(p.bellRatios??[1,2.76,5.4,8.93]).reduce((v,h,k)=>v+Math.sin(TAU*cycles[c?3:1]*h)*Math.exp(-t*(p.bellDamping??[.5,1.2,1.9,2.6])[k])*(p.bellLevels??[.65,.35,.22,.12])[k],0);
      else if(engine==='modal')raw[c]=(p.modalRatios??[1,1.51,2.08,3.73]).reduce((v,h,k)=>v+Math.sin(TAU*cycles[c?3:1]*h)*Math.exp(-t*(p.modalDamping??[1,2.4,3.8,5.2])[k])*(p.modalLevels??[.7,.35,.18,.1])[k],0);
      else if(engine==='string'){
        let sum=0,decay=(p.stringDecay??1.5)*(.65+.35*velocity/127);
        for(let h=1;h<=12;h++){let ratio=h*Math.sqrt(1+(p.stiffness??0)*h*h);if(f*ratio>19000)break;sum+=Math.sin(Math.PI*h*(p.pickPosition??.23))*Math.sin(TAU*cycles[c?3:1]*ratio)*Math.exp(-t*(1+h*(p.harmonicDamping??.18))/decay)/h;}
        raw[c]=sum*.8;
      }
      else if(engine==='kick')raw[c]=Math.sin(TAU*(45*t+90*.035*(1-Math.exp(-t/.035))))*Math.exp(-t*3.5)+rng()*.07*Math.exp(-t*80);
      else if(engine==='tom')raw[c]=Math.sin(TAU*(85*t+95*.04*(1-Math.exp(-t/.04))))*Math.exp(-t*4)+Math.sin(TAU*177*t)*.2*Math.exp(-t*7);
      else if(engine==='snare')raw[c]=rng()*.65*Math.exp(-t*13)+(Math.sin(TAU*170*t)+Math.sin(TAU*285*t))*.2*Math.exp(-t*20);
      else if(engine==='rattle')raw[c]=tick(forms[2][c],rng())*2*Math.exp(-t*20)*(.65+.35*Math.sin(TAU*45*t));
      else throw Error('Unknown engine '+engine);
      if(p.strikeNoise)raw[c]+=tick(breathBand[c],rng())*p.strikeNoise*Math.exp(-t*85);
      if(p.breath)raw[c]+=tick(breathBand[c],rng())*p.breath;
      if(p.tremolo)raw[c]*=1-p.tremolo*.5+p.tremolo*.5*Math.sin(TAU*(p.tremoloRate??3.2)*t);
      if(p.subOctave)raw[c]=raw[c]*(1-p.subOctave)+Math.sin(TAU*subPhase)*p.subOctave;
      if(p.drive){let drive=1+p.drive*4;raw[c]=Math.tanh(raw[c]*drive)/Math.tanh(drive);}
      if((i&127)===0){let cut=((p.cutoff??8500)+(p.sweep??0)*Math.exp(-t/.3))*(1+(p.velocityToCutoff??0)*(velocity/127-.5));if(p.role==='pad'){let depth=p.filterDepth??.22;cut*=1-depth+depth*Math.sin(TAU*(p.filterRate??.14)*t+c*.3);}let nf=filter('low',cut,.707+(p.res??0)*2);nf.z1=lp[c].z1;nf.z2=lp[c].z2;lp[c]=nf;}
      out[c][i]=tick(lp[c],raw[c])*amp;
      if(!Number.isFinite(out[c][i])||Math.abs(out[c][i])>20)throw Error('Unstable voice '+p.id);
    }
  }
  return out;
}
export function blank(seconds){return [new Float32Array(Math.ceil(seconds*SR)),new Float32Array(Math.ceil(seconds*SR))];}
export function add(dest,source,time,gain=1){let start=Math.round(time*SR);for(let c=0;c<2;c++)for(let i=0;i<source[c].length&&start+i<dest[c].length;i++)dest[c][start+i]+=source[c][i]*gain;}
export function space(channels,wet){
  if(!wet)return channels;
  let delays=[.137,.223,.317,.431].map((s,k)=>new Float32Array(Math.round((s+(k%2)*.003)*SR))),index=[0,0,0,0];
  let out=channels.map(a=>new Float32Array(a.length));
  for(let i=0;i<out[0].length;i++){
    let reflections=[0,0];for(let k=0;k<4;k++){let d=delays[k],pos=index[k],x=d[pos];reflections[k%2]+=x;d[pos]=channels[k%2][i]*.3+x*.43;index[k]=(pos+1)%d.length;}
    for(let c=0;c<2;c++)out[c][i]=channels[c][i]*(1-wet*.2)+reflections[c]*wet;
  }return out;
}
export const sampleRate=SR;
