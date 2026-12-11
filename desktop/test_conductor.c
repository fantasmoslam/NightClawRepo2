/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "conductor.h"
int main(void){
 pc_direction d={0,100,100,7391,0};int tick,p,changed=0,i,t,seen[DIRECTION_NFORM]={0},seed;uint32_t bar;
 for(tick=0;tick<4096;tick++)for(p=0;p<3;p++)assert(direction_admit(&d,p,tick));
 d.enabled=1;
 for(tick=0;tick<4096;tick++){
  int role=direction_role(&d,tick/16);
  assert(role>=0&&role<=4);
  for(p=0;p<3;p++)if(role==3||role==p)assert(direction_admit(&d,p,tick));
 }
 d.strength=d.space=0;
 for(tick=0;tick<4096;tick++)for(p=0;p<3;p++)assert(direction_admit(&d,p,tick));
 for(tick=0;tick<512;tick++){pc_direction other=d;other.seed++;changed+=direction_role(&d,tick)!=direction_role(&other,tick);}
 assert(changed>0);
 for(p=0;p<3;p++){
  assert(direction_resolve(p,0,0)==3);
  assert(direction_resolve(p,1u<<p,0)==p);
  assert(direction_resolve(p,7u,1)==0);
 }
 assert(direction_resolve(4,0,1)==4);
 assert(direction_resolve(3,7,0)==3);
 /* the forms: 16 to 64 bars, opening with a Statement or a Build, closing with a Release; Journey the old eight */
 for(i=0;i<DIRECTION_NFORM;i++){const direction_form *f=&DIRECTION_FORMS[i];
  assert(f->n>=4&&f->n<=DIRECTION_SPAN);
  assert(f->stage[0]==DS_STATEMENT||f->stage[0]==DS_BUILD);
  assert(f->stage[f->n-1]==DS_RELEASE);
  for(t=0;t<f->n;t++)assert(f->stage[t]<DS_NKIND);}
 {static const uint8_t old[8]={DS_STATEMENT,DS_BUILD,DS_LEAD,DS_DRIVE,DS_CONTRAST,DS_RETURN,DS_CLIMAX,DS_RELEASE};
  assert(DIRECTION_FORMS[0].n==8);for(t=0;t<8;t++)assert(DIRECTION_FORMS[0].stage[t]==old[t]);}
 /* every way of filling a span fills it exactly */
 for(i=0;i<DIRECTION_NTILE;i++){int sum=0;for(t=0;t<4&&DIRECTION_TILES[i][t]>=0;t++){assert(DIRECTION_TILES[i][t]<DIRECTION_NFORM);sum+=DIRECTION_FORMS[DIRECTION_TILES[i][t]].n;}assert(sum==DIRECTION_SPAN);}
 /* every bar lies in its form: the form starts on a stage, the stage is the form's, forms follow without a gap */
 for(seed=1;seed<40;seed++){direction_pos prev={0};d.seed=seed*7919;
  for(bar=0;bar<64u*300u;bar++){direction_pos w;direction_where(&d,bar,&w);
   assert(w.form>=0&&w.form<DIRECTION_NFORM&&w.count==DIRECTION_FORMS[w.form].n);
   assert(w.start%4==0&&(uint32_t)w.start<=bar&&bar<(uint32_t)(w.start+4*w.count));
   assert(w.index==(int)(bar-(uint32_t)w.start)/4&&w.kind==DIRECTION_FORMS[w.form].stage[w.index]);
   assert(direction_stage(&d,bar)==w.kind);
   if(bar&&w.start!=prev.start){assert((uint32_t)w.start==bar&&prev.index==prev.count-1&&prev.start+4*prev.count==w.start);}
   if(w.kind==DS_RELEASE)assert(direction_role(&d,bar)==4);
   if(w.kind==DS_STATEMENT||w.kind==DS_LEAD||w.kind==DS_RETURN)assert(direction_role(&d,bar)==0);
   if(w.kind==DS_CONTRAST)assert(direction_role(&d,bar)==3);
   if(w.kind==DS_BUILD||w.kind==DS_DRIVE)assert(direction_role(&d,bar)==1||direction_role(&d,bar)==2);
   seen[w.form]++;prev=w;}}
 for(i=0;i<DIRECTION_NFORM;i++)assert(seen[i]>0);
 /* the seed sets the order: two seeds' first spans' forms differ somewhere, one seed always plays the same */
 changed=0;for(bar=0;bar<64u*50u;bar+=4){pc_direction a=d,b=d;a.seed=7391;b.seed=7392;
  {direction_pos x,y;direction_where(&a,bar,&x);direction_where(&b,bar,&y);changed+=x.form!=y.form;direction_where(&a,bar,&y);assert(x.form==y.form&&x.kind==y.kind);}}
 assert(changed>0);
 /* the lift follows the stage's kind */
 d.development=100;d.seed=7391;
 for(bar=0;bar<64u*20u;bar++){int k=direction_stage(&d,bar);
  if(k==DS_CLIMAX)assert(direction_lift(&d,bar,0)==45);
  if(k==DS_RELEASE)assert(direction_lift(&d,bar,0)==-8&&direction_lift(&d,bar,3)==0);
  if(k==DS_DRIVE)assert(direction_lift(&d,bar,1)==25);}
 d.enabled=0;assert(direction_lift(&d,40,0)==0);
 puts("PASS: disabled transparency, admission, boundaries, seed variety, the seven forms tiling every 64 bars.");return 0;
}
