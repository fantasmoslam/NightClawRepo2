/* SPDX-License-Identifier: GPL-3.0-only
 * Desktop direction of existing parts. No pitches, envelopes or audio levels. */
#pragma once
#include <stdint.h>
typedef struct { int enabled, strength, space, seed, development; } pc_direction;
static uint32_t direction_hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
/* The stages: four bars each, by kind. Each kind has its foreground (0 Lead, 1 Sequence, 2 Sequence 2, 3 the
 * ensemble, 4 closing space) and its lift (direction_lift). */
enum { DS_STATEMENT, DS_BUILD, DS_LEAD, DS_DRIVE, DS_CONTRAST, DS_RETURN, DS_CLIMAX, DS_RELEASE, DS_NKIND };
/* (11 December 2026) the forms: a piece's journeys, each a run of stages, 16 to 64 bars. Journey is the one form the
 * Conductor had before (32 bars, the same eight stages every time). Every form opens with a Statement or a Build and
 * closes with a Release */
#define DIRECTION_NFORM 7
#define DIRECTION_SPAN 16                         /* stages in a span (64 bars): the forms that follow each other fill it */
typedef struct { const char *name; uint8_t n; uint8_t stage[DIRECTION_SPAN]; } direction_form;
static const direction_form DIRECTION_FORMS[DIRECTION_NFORM] = {
 {"Journey",    8, {DS_STATEMENT,DS_BUILD,DS_LEAD,DS_DRIVE,DS_CONTRAST,DS_RETURN,DS_CLIMAX,DS_RELEASE}},
 {"Brief",      4, {DS_STATEMENT,DS_BUILD,DS_CLIMAX,DS_RELEASE}},
 {"Ballad",     8, {DS_STATEMENT,DS_LEAD,DS_BUILD,DS_LEAD,DS_CONTRAST,DS_RETURN,DS_LEAD,DS_RELEASE}},
 {"Long arc",  16, {DS_STATEMENT,DS_STATEMENT,DS_BUILD,DS_LEAD,DS_DRIVE,DS_CONTRAST,DS_LEAD,DS_DRIVE,
                    DS_RETURN,DS_BUILD,DS_DRIVE,DS_CLIMAX,DS_CLIMAX,DS_CONTRAST,DS_RETURN,DS_RELEASE}},
 {"Two peaks", 12, {DS_STATEMENT,DS_BUILD,DS_DRIVE,DS_CLIMAX,DS_RELEASE,DS_CONTRAST,DS_BUILD,DS_LEAD,DS_DRIVE,
                    DS_CLIMAX,DS_RETURN,DS_RELEASE}},
 {"Slow build",12, {DS_STATEMENT,DS_STATEMENT,DS_BUILD,DS_BUILD,DS_LEAD,DS_DRIVE,DS_DRIVE,DS_CONTRAST,DS_CLIMAX,
                    DS_CLIMAX,DS_RETURN,DS_RELEASE}},
 {"Engine",     8, {DS_BUILD,DS_DRIVE,DS_BUILD,DS_DRIVE,DS_CLIMAX,DS_CONTRAST,DS_CLIMAX,DS_RELEASE}}};
/* the ways a span is filled: forms in turn (-1 ends a list), their stages 16 in all; one chosen for each span by the
 * seed, so the same seed plays the same order of forms */
#define DIRECTION_NTILE 16
static const int8_t DIRECTION_TILES[DIRECTION_NTILE][4] = {
 {0,0,-1},{3,-1},{1,4,-1},{4,1,-1},{1,5,-1},{5,1,-1},{1,0,1,-1},{0,1,1,-1},
 {1,1,0,-1},{2,0,-1},{0,2,-1},{2,2,-1},{6,0,-1},{0,6,-1},{6,2,-1},{1,6,1,-1}};
/* where bar falls: its stage's kind, the form, the stage's place in the form, the form's stages and its first bar */
typedef struct { int kind, form, index, count, start; uint32_t h; } direction_pos;
static void direction_where(const pc_direction *d, uint32_t bar, direction_pos *p){
 const uint32_t span = bar / (4u * DIRECTION_SPAN);
 const int8_t *t = DIRECTION_TILES[direction_hash((uint32_t)d->seed ^ (span * 0x9e3779b9u + 0x632be5abu)) % DIRECTION_NTILE];
 int s = (int)(bar / 4u % DIRECTION_SPAN), at = 0, i;
 for (i = 0; i < 4 && t[i] >= 0; i++) {
  const direction_form *f = &DIRECTION_FORMS[t[i]];
  if (s < at + f->n || i == 3 || t[i + 1] < 0) {
   p->form = t[i]; p->index = s - at < f->n ? s - at : f->n - 1; p->count = f->n;
   p->kind = f->stage[p->index];
   p->start = (int)(span * 4u * DIRECTION_SPAN) + 4 * at;
   p->h = direction_hash((uint32_t)d->seed + (uint32_t)p->start);
   return;
  }
  at += f->n;
 }
}
static int direction_stage(const pc_direction *d, uint32_t bar){ direction_pos p; direction_where(d, bar, &p); return p.kind; }
/* Four-bar foreground windows. The opening and closing stages have stable roles; in each form the Build and the
 * Drive may trade the sequences, and a Climax gives the foreground to any part or the ensemble */
static int direction_role(const pc_direction *d,uint32_t bar){
 static const int roles[DS_NKIND]={0,1,0,2,3,0,3,4};
 direction_pos p;int role;
 direction_where(d,bar,&p);
 role=roles[p.kind];
 if((p.kind==DS_BUILD||p.kind==DS_DRIVE)&&(p.h&1))role=role==1?2:1;
 if(p.kind==DS_CLIMAX)role=(int)((direction_hash(p.h+(uint32_t)p.index)>>1)%4);
 return role;
}
/* Stateless admission keeps the original generator's random stream intact.
 * Foreground gets all its existing notes, supporting parts retain a pulse.
 * A gate is permission, not a request to synthesize a replacement note. */
static int direction_admit_role(const pc_direction *d,int part,uint32_t tick,int role){
 int threshold;
 if(!d->enabled)return 1;
 if(role==3||role==part)return 1;
 threshold=role==4?100-d->space*45/100:100-d->strength*35/100;
 return (int)(direction_hash((uint32_t)d->seed ^ (tick*3u+(uint32_t)part))%100u)<threshold;
}
static int direction_admit(const pc_direction *d,int part,uint32_t tick){
 return direction_admit_role(d,part,tick,direction_role(d,tick/16));
}
/* An unavailable or resting foreground yields to the ensemble. Deliberate
 * closing space remains space; manual Lead can take the foreground elsewhere. */
static int direction_resolve(int planned,unsigned active,int manual_lead){
 if(planned==4)return 4;
 if(manual_lead)return 0;
 return planned<3&&!(active&(1u<<planned))?3:planned;
}

/* Positive direction: density, phrase opportunity, drum motion and evolution, by the stage's kind.
 * The saved knobs remain the baseline. Zero development adds nothing. */
static int direction_lift(const pc_direction *d,uint32_t bar,int kind){
 static const int lift[4][DS_NKIND]={
  {8,22,14,35,4,24,45,-8},
  {15,15,40,25,5,45,35,-8},
  {0,10,5,18,0,12,30,-5},
  {10,30,15,45,10,20,60,0}};
 return d->enabled?lift[kind][direction_stage(d,bar)]*d->development/100:0;
}
