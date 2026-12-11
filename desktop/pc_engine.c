/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <windows.h>
#define API __declspec(dllexport)
static CRITICAL_SECTION guard;
static int guard_ready;
void pc_lock(void){if(guard_ready)EnterCriticalSection(&guard);}
void pc_unlock(void){if(guard_ready)LeaveCriticalSection(&guard);}
#else
#define API
void pc_lock(void){}
void pc_unlock(void){}
#endif
#include "../firmware/src/app/app.h"
#include "../firmware/src/pt/pt.h"
int plat_store_load(uint32_t o,void *p,uint32_t n){(void)o;(void)p;(void)n;return -1;}
int plat_store_save(uint32_t o,const void *p,uint32_t n){(void)o;(void)p;(void)n;return 0;}
void en_midi_out(uint32_t a,uint32_t b,uint32_t c){(void)a;(void)b;(void)c;}
#include "../firmware/src/app/project.c"
#include "planner.h"
#include "conductor.h"
#include "pb_data.h"
extern void en_lead_auto(int on);
extern void en_desktop_lead_note(int note,int velocity);
extern void en_desktop_lead_bend(float semis);
static pc_planner planner;
#include "pc_plugins.c"                           /* (each melodic track's plugin slot, its Surge, 20 November 2026) */
#include "pc_space.c"                             /* (the shared space from Surge XT Effects, 21 November 2026) */
#include "pc_beats.c"                             /* (the Skins' PC beats, 21 November 2026) */
static void tools_release(void);
static void tools_init(void);
static void release_note(void);
static pc_direction direction={0,70,85,7391,70};
extern void en_desktop_direction(int,int,int,int,int);
extern int en_desktop_direction_stat(int);
extern void en_desktop_direction_reset(void);
static void apply_direction(void){en_desktop_direction(direction.enabled,direction.strength,direction.space,direction.seed,direction.development);}
/* the Bank, each part's (0 Lead; 1-3 bass, accompaniment, drums, kept for their banks): the share of its fresh ideas
 * from the phrase bank, 0..100 (0: the generator's alone, as ever). Saved with the project (v6) */
static int bank_share[4];
/* (11 December 2026) the Chord bank: the share of the chord progressions from the progression bank, 0..100 (0: the walk
 * alone, as ever). Saved with the project (v18) */
static int prog_share;
extern void en_desktop_prog(int);
extern int en_desktop_prog_stat(int);
extern const char *en_desktop_prog_name(int);
/* the creatures (18 November 2026): each scene's Creature 2 and 3 beside its creature (-1 none), and Answers, how
 * often a call is answered (0..100). A new project starts with every scene's factory cast and Answers at 40; a
 * project saved before v8 opens with none and 0, as it sounded; Reset scene brings the scene's cast back */
static int8_t cast[NPIECES][2];
#define SAU_SETS 7                                /* (the SAURUS controls' sets, below: four tracks, the cast's three) */
static int16_t saurus[NPIECES][SAU_SETS][PT_NSAU];
static void saurus_set_own(int set);
static int answers;
extern void en_desktop_cast(int,int);
extern void en_desktop_answers(int);
static void apply_cast(void){en_desktop_cast(cast[proj.piece][0],cast[proj.piece][1]);en_desktop_answers(answers);}
static void designed_slot_legacy(int slot);     /* (pc_designer.c: a slot given a legacy creature holds no designed one) */
static void designed_cast_clear(void);
static void cast_factory(int i){cast[i][0]=(int8_t)en_piece_cast(i,1);cast[i][1]=(int8_t)en_piece_cast(i,2);}
static void cast_all_factory(void){int i;for(i=0;i<NPIECES;i++)cast_factory(i);answers=40;}
API int pc_cast_get(int slot){return slot==1||slot==2?cast[proj.piece][slot-1]:-1;}
API void pc_cast_set(int slot,int v){if(slot!=1&&slot!=2)return;pc_lock();v=v<0||v>=PT_NCALL?-1:v;if(cast[proj.piece][slot-1]!=v)saurus_set_own(4+slot);cast[proj.piece][slot-1]=(int8_t)v;apply_cast();designed_slot_legacy(slot);pc_unlock();}   /* (another creature: its own SAURUS controls) */
API int pc_answers_get(void){return answers;}
API void pc_answers_set(int v){pc_lock();answers=v<0?0:v>100?100:v;apply_cast();pc_unlock();}
API int pc_creature_count(void){return PT_NCALL;}
API const char *pc_creature_name(int k){return k>=0&&k<PT_NCALL?pt_name(PT_CALLS,k):"";}
/* Return to classic's: no cast in any scene, no answers (the calls as before) */
API void pc_cast_clear(void){pc_lock();memset(cast,-1,sizeof cast);answers=0;apply_cast();designed_cast_clear();pc_unlock();}   /* (and no designed Creature 2 or 3) */
extern void en_desktop_bank(int,int);
static void apply_bank(void){int i;for(i=0;i<4;i++)en_desktop_bank(i,bank_share[i]);}
API int pc_prog_get(void){return prog_share;}
API void pc_prog_set(int v){pc_lock();prog_share=v<0?0:v>100?100:v;en_desktop_prog(prog_share);pc_unlock();}
API int pc_prog_stat(int field){int v;pc_lock();v=en_desktop_prog_stat(field);pc_unlock();return v;}
API const char *pc_prog_name(int f){return en_desktop_prog_name(f);}
API int pc_bank_get(int part){return part>=0&&part<4?bank_share[part]:-1;}
API void pc_bank_set(int part,int v){if(part<0||part>3)return;pc_lock();bank_share[part]=v<0?0:v>100?100:v;apply_bank();pc_unlock();}
extern int en_desktop_bank_stat(int);
API int pc_bank_stat(int field){int v;pc_lock();v=en_desktop_bank_stat(field);pc_unlock();return v;}
/* the scenes' own phrase families (pb_data.c, handed to the engine at pc_init): how many loaded (-1: the data built
 * in is not a bank this engine reads), and scene i's own */
static int bank_own=-1;
void en_desktop_bank_own(int scene,int *lo,int *hi);
API int pc_bank_own(int scene){int lo,hi;if(scene<0)return bank_own;if(scene>=NPIECES)return 0;en_desktop_bank_own(scene,&lo,&hi);return hi-lo;}
API int pc_direction_get(int p){return p==0?direction.enabled:p==1?direction.strength:p==2?direction.space:p==3?direction.seed:p==4?direction.development:-1;}
API int pc_direction_stat(int p){int v;pc_lock();v=en_desktop_direction_stat(p);pc_unlock();return v;}
API int pc_direction_preview(int bar){return direction_role(&direction,(uint32_t)bar);}
/* bar's place in the Conductor's forms (field 0 the stage's kind, 1 the form, 2 the stage in it, 3 its stages, 4 its first
 * bar), as the plan strip draws them */
API int pc_direction_where(int bar,int field){direction_pos w;direction_where(&direction,(uint32_t)(bar<0?0:bar),&w);return field==0?w.kind:field==1?w.form:field==2?w.index:field==3?w.count:field==4?w.start:-1;}
API const char *pc_direction_form_name(int form){return form>=0&&form<DIRECTION_NFORM?DIRECTION_FORMS[form].name:"";}
API void pc_direction_set(int p,int v){
 pc_lock();
 if(p==0){direction.enabled=!!v;if(direction.enabled){if(planner.enabled)release_note();planner.enabled=0;en_lead_auto(1);}}
 else if(p==1)direction.strength=v<0?0:v>100?100:v;
 else if(p==2)direction.space=v<0?0:v>100?100:v;
 else if(p==3)direction.seed=v<1?1:v;
 else if(p==4)direction.development=v<0?0:v>100?100:v;
 apply_direction();pc_unlock();
}
static double clock_samples;
static int tick_index,event_index,note=-1,off_tick=-1,playing,manual_note=-1;
static int master_gain=2400;
static int wait_bar;
static float peak;
static const int controls[7][4]={
 {P_CHORD,P_CCOL,P_MW0,P_DRREV},{P_SEQ,P_CUTOFF,P_MW1,P_SQREV},
 {P_LEAD,P_LTONE,P_MW2,P_LDREV},{P_SEQ2,P_S2CUT,P_MW3,P_S2REV},
 {P_CRACKLE,P_NCOL,P_MW4,P_NPLATE},{P_SKLEVEL,P_SKTONE,P_SKDENS,P_SKVERB},
 {P_CLLEVEL,P_CLTONE,P_CLCHANCE,P_CLVERB}};
static const int voices[7]={P_CVOICE,P_SVOICE,P_LVOICE,P_S2VOICE,P_NCHAR,-1,P_CLVOICE};
static int env_layer(int tr){return tr==4?EN_ENV_ATMOS:tr==6?PT_CALLS:tr<4?tr:-1;}
static void release_note(void){if(note>=0)en_lead_midi(note,0);note=-1;off_tick=-1;}
static void reset_clock(void){wait_bar=0;release_note();clock_samples=0;tick_index=0;event_index=0;}
static void flush(void){int32_t b[2];en_render(b,1,0);}
/* SAURUS's controls (19 November 2026) on a SAURUS voice: pt.h's sixteen, each scene's own for each of seven sets: the
 * four melodic tracks (0-3: the Drone's Sauropod, the Lead's Rex Roar) and the creature calls' cast (4-6: the scene's own
 * creature, Creature 2, Creature 3, each a SAURUS creature, Classic or SAURUS 2). PT_SAU_OWN the voice's own (a new
 * project, and a project saved before v9: all the voices' own). Saved with the project (v9); Reset scene, and a cast
 * slot given another creature, bring the voice's own back */
static int saurus_sound(int set){static const int own[4]={EN_NCV,EN_NSV,EN_NBV,EN_NS2V};return set>=0&&set<4?proj.par[voices[set]]-own[set]:set==4?proj.par[P_CLVOICE]:set==5||set==6?cast[proj.piece][set-5]:-1;}
static int saurus_layer(int set){return set<4?set:PT_CALLS;}
static void saurus_clear(int piece){int l,k;for(l=0;l<SAU_SETS;l++)for(k=0;k<PT_NSAU;k++)saurus[piece][l][k]=PT_SAU_OWN;}
static void saurus_all_clear(void){int i;for(i=0;i<NPIECES;i++)saurus_clear(i);}
static void saurus_send(int set,int k,int v){if(set<4)en_saurus(set,k,v);else en_saurus_call(set-4,k,v);}
static void apply_saurus(void){int l,k;for(l=0;l<SAU_SETS;l++)for(k=0;k<PT_NSAU;k++)saurus_send(l,k,saurus[proj.piece][l][k]);}
static void saurus_set_own(int set){int k;for(k=0;k<PT_NSAU;k++){saurus[proj.piece][set][k]=PT_SAU_OWN;saurus_send(set,k,PT_SAU_OWN);}}
static void saurus_range(int set,int k,int *lo,int *hi){pt_saurus_range(saurus_layer(set),saurus_sound(set),k,lo,hi);}
API int pc_saurus_count(void){return PT_NSAU;}
API int pc_saurus_sets(void){return SAU_SETS;}
API int pc_saurus_active(int set){return set>=0&&set<SAU_SETS&&saurus_sound(set)>=0&&pt_saurus_preset(saurus_layer(set),saurus_sound(set),0)!=PT_SAU_OWN;}
static void saurus_span(int k,int *lo,int *hi){int lo2,hi2;pt_saurus_range(PT_CALLS,0,k,lo,hi);pt_saurus_range(PT_CALLS,PT_NCALL-1,k,&lo2,&hi2);if(lo2<*lo)*lo=lo2;if(hi2>*hi)*hi=hi2;}   /* (any creature's: Classic's and SAURUS 2's) */
static int saurus_valid(int k,int v){int lo,hi;if(v==PT_SAU_OWN)return 1;saurus_span(k,&lo,&hi);return v>=lo&&v<=hi;}   /* (a file's) */
/* control k's range for the set's sound now; set -1: any creature's (a MIDI target's for a cast slot) */
API int pc_saurus_min(int set,int k){int lo,hi;if(set==-1){saurus_span(k,&lo,&hi);return lo;}if(set<0||set>=SAU_SETS)return 0;saurus_range(set,k,&lo,&hi);return lo;}
API int pc_saurus_max(int set,int k){int lo,hi;if(set==-1){saurus_span(k,&lo,&hi);return hi;}if(set<0||set>=SAU_SETS)return 0;saurus_range(set,k,&lo,&hi);return hi;}
/* the set's sound: a track's voice in its own list, a cast slot's creature; -1 none */
API int pc_saurus_sound(int set){return set>=0&&set<SAU_SETS?saurus_sound(set):-1;}
API int pc_saurus_custom(int set,int k){return set>=0&&set<SAU_SETS&&k>=0&&k<PT_NSAU&&saurus[proj.piece][set][k]!=PT_SAU_OWN;}
API int pc_saurus_get(int set,int k){int v,lo,hi;if(set<0||set>=SAU_SETS||k<0||k>=PT_NSAU)return 0;v=saurus[proj.piece][set][k];if(v==PT_SAU_OWN){v=pt_saurus_preset(saurus_layer(set),saurus_sound(set),k);return v==PT_SAU_OWN?0:v;}saurus_range(set,k,&lo,&hi);return v<lo?lo:v>hi?hi:v;}
API void pc_saurus_set(int set,int k,int v){int lo,hi;if(set<0||set>=SAU_SETS||k<0||k>=PT_NSAU)return;saurus_range(set,k,&lo,&hi);v=v<lo?lo:v>hi?hi:v;pc_lock();saurus[proj.piece][set][k]=(int16_t)v;saurus_send(set,k,v);pc_unlock();}
API void pc_saurus_reset(int set){if(set<0||set>=SAU_SETS)return;pc_lock();saurus_set_own(set);pc_unlock();}
API void pc_saurus_text(int set,int k,int v,char *out){if(set<0||set>=SAU_SETS){out[0]=0;return;}pt_saurus_text(saurus_layer(set),saurus_sound(set),k,v,out);}
#include "pc_designer.c"                         /* (designed creatures: the SAURUS tab's Creatures, 5 December 2026) */
API void pc_init(void){
#ifdef _WIN32
 if(!guard_ready){InitializeCriticalSection(&guard);guard_ready=1;}
#endif
 plugins_init();designer_init();designed_clear();
 pc_lock();if(bank_own<0)bank_own=pb_data_load();en_init();space_quiet();tools_init();project_defaults();project_piece(2);proj.par[P_LVOICE]=3;
 pc_planner_init(&planner);direction=(pc_direction){0,70,85,7391,70};apply_direction();memset(bank_share,0,sizeof bank_share);apply_bank();prog_share=0;en_desktop_prog(0);cast_all_factory();saurus_all_clear();en_desktop_direction_reset();playing=0;manual_note=-1;project_apply();apply_cast();apply_designed();apply_saurus();en_regrow();en_play(0);en_lead_auto(1);reset_clock();flush();pc_unlock();
}
API int pc_scene_count(void){return NPIECES;}
API const char *pc_scene_name(int i){return en_piece_name(i);}
API int pc_scene_current(void){return proj.piece;}
API void pc_scene(int i){if(i<0||i>=NPIECES)return;scene_keep(proj.piece);   /* (each track's Surge: the scene left keeps its sound, the scene entered plays its own) */
 pc_lock();tools_release();release_note();project_piece(i);project_apply();apply_cast();apply_designed();apply_saurus();en_regrow();en_play(playing);reset_clock();flush();pc_unlock();scene_enter(i);}
API int pc_param_count(void){return P_NPARAMS;}
API const char *pc_param_name(int p){return p>=0&&p<P_NPARAMS?en_param_info(p)->name:"";}
API int pc_get(int p){return p>=0&&p<P_NPARAMS?proj.par[p]:0;}
API int pc_min(int p){return p>=0&&p<P_NPARAMS?en_param_info(p)->lo:0;}
API int pc_max(int p){return p>=0&&p<P_NPARAMS?en_param_info(p)->hi:0;}
API void pc_set(int p,int v){if(p<0||p>=P_NPARAMS)return;pc_lock();const en_param_t *q=en_param_info(p);v=v<q->lo?q->lo:v>q->hi?q->hi:v;if(p==P_CLVOICE&&proj.par[p]!=v)saurus_set_own(4);proj.par[p]=(int16_t)v;en_set(p,v);if(p==P_CLVOICE)designed_slot_legacy(0);if(p==P_MODE){proj.pool=EN_MODE_POOL[v];en_pool(proj.pool);}pc_unlock();surge_param_set(p,v);}   /* (a Surge track's: Surge's own control with it) */
API int pc_track_param(int tr,int col){return tr>=0&&tr<7&&col>=0&&col<4?controls[tr][col]:-1;}
API int pc_voice_param(int tr){return tr>=0&&tr<7?voices[tr]:-1;}
API void pc_value_text(int p,int v,char *out){if(p>=0&&p<P_NPARAMS){if(!surge_param_text(p,v,out))en_param_text(p,v,out);}else out[0]=0;}   /* (a Surge track's: as Surge writes it) */
API uint32_t pc_envelope_ms10(int v){return pt_envelope_ms10(v);}
API int pc_master_get(void){return master_gain;}
API int pc_envelope_get(int tr,int s){int l=env_layer(tr);return l>=0&&s>=0&&s<4?project_envelope(l,s):-1;}
API void pc_envelope_set(int tr,int s,int v){int l=env_layer(tr);if(l<0||s<0||s>3)return;pc_lock();project_envelope_set(l,s,v);pc_unlock();surge_env_set(tr,s,v);}
API int pc_beat(void){return project_drum_pattern();}
API int pc_beat_count(void){return EN_NBEAT;}   /* (the hardware's fourteen, then the PC's 24; each scene's in proj.beat) */
API const char *pc_beat_name(int i){return en_beat_name(i);}
API void pc_beat_set(int i){if(i<0||i>=EN_NBEAT)return;pc_lock();project_drum_pattern_set(i);en_drum_pattern(i);pc_unlock();}
API int pc_percussion_decay_id(void){return P_SKDECAY;}
API int pc_global_id(int i){static const int ids[]={P_TEMPO,P_ROOT,P_MODE,P_MOTION,P_ECHO,P_REVERB,P_CLOUD,P_LDIN,P_BRIDGE,P_ARC,P_LMEM};return i>=0&&i<11?ids[i]:-1;}
API void pc_master(int v){pc_lock();master_gain=v<0?0:v>4096?4096:v;pc_unlock();}
API void pc_play(int on){pc_lock();playing=!!on;if(!playing){release_note();if(manual_note>=0)en_lead_midi(manual_note,0);manual_note=-1;}en_play(playing);pc_unlock();}
API int pc_playing(void){return playing;}
API int pc_pad_note(int degree){int scale[12],n=en_scale(proj.pool,scale);return 48+proj.par[P_ROOT]+(n?scale[degree%n]+12*(degree/n):2*degree);}
API void pc_note(int n,int on){pc_lock();if(on){release_note();if(manual_note>=0)en_lead_midi(manual_note,0);manual_note=n;en_lead_midi(n,1);}else if(n<0||n==manual_note){if(manual_note>=0)en_lead_midi(manual_note,0);manual_note=-1;}pc_unlock();}
/* A MIDI keyboard note with its velocity (1..127; 0 lets it go). pc_note stays the mouse pads' full-level note. */
API void pc_note_velocity(int n,int vel){if(vel<=0){pc_note(n,0);return;}pc_lock();release_note();if(manual_note>=0)en_lead_midi(manual_note,0);manual_note=n;en_desktop_lead_note(n,vel);pc_unlock();}
/* Pitch bend on the Lead, in cents (-1200..1200); 0 is no bend. */
API void pc_bend(int cents){pc_lock();en_desktop_lead_bend((float)(cents<-1200?-1200:cents>1200?1200:cents)/100.0f);pc_unlock();}
API void pc_call(int n){pc_lock();en_call(n);pc_unlock();}
API void pc_panic(void){pc_lock();en_desktop_lead_bend(0.0f);tools_release();release_note();manual_note=-1;playing=0;en_play(0);en_panic();pc_unlock();}
API int pc_planner_get(int p){switch(p){case 0:return planner.enabled;case 1:return planner.variation;case 2:return planner.space;case 3:return planner.memory;case 4:return planner.register_oct;case 5:return planner.seed;}return 0;}
API void pc_planner_set(int p,int v){
 pc_lock();if(p==0){planner.enabled=!!v;if(planner.enabled){direction.enabled=0;apply_direction();}en_lead_auto(!planner.enabled);reset_clock();if(planner.enabled&&playing)wait_bar=(int)(en_bars/16u+1u)*16;}
 else if(p>=1&&p<=3){v=v<0?0:v>100?100:v;if(p==1)planner.variation=v;if(p==2)planner.space=v;if(p==3)planner.memory=v;}
 else if(p==4)planner.register_oct=v<-2?-2:v>2?2:v;
 else if(p==5){planner.seed=v;planner.rng=(uint32_t)v? (uint32_t)v:1;planner.theme_count=planner.theme_next=0;pc_plan(&planner);reset_clock();}
 pc_unlock();
}
API void pc_replan(void){pc_lock();pc_plan(&planner);reset_clock();pc_unlock();}
API int pc_plan_count(void){return planner.count;}
API int pc_plan_event(int i,int field){if(i<0||i>=planner.count)return -1;pc_event *e=&planner.events[i];return field==0?e->tick:field==1?e->duration:field==2?e->degree:e->section;}
API int pc_tick(void){return tick_index;}
/* en_bars counts sixteenths, not bars (amb.h); a bar is 16 of them. */
API int pc_sixteenth(void){return (int)en_bars;}
API int pc_cycle(void){return (int)planner.cycles;}
API float pc_peak(void){return peak;}
static void planner_tick(void){
 if(tick_index>=PC_PLAN_TICKS){release_note();pc_plan(&planner);tick_index=event_index=0;}
 if(off_tick>=0&&tick_index>=off_tick)release_note();
 while(event_index<planner.count&&planner.events[event_index].tick<=tick_index){
  pc_event *e=&planner.events[event_index++];
  if(e->tick==tick_index&&manual_note<0){
   int scale[12],n=en_scale(proj.pool,scale),deg=e->degree;
   int root=proj.par[P_ROOT];
   if(!(e->section==3&&e->tick==500))deg+=en_deg_of(proj.pool,((int)en_chord_root-root+12)%12);
   int semi=n?scale[deg%n]+12*(deg/n):deg*2;
   release_note();note=48+root+semi+12*planner.register_oct;en_lead_midi(note,1);off_tick=tick_index+e->duration;
  }
 }
 tick_index++;
}
API void pc_render(float *out,int frames){
 int32_t b[256];int done=0,j;pc_lock();peak=0;
 while(done<frames){int n=frames-done;if(n>128)n=128;
  if(wait_bar&&(int)en_bars>=wait_bar)wait_bar=0;
  if(planner.enabled&&playing&&!wait_bar){double length=EN_SR*60.0/(proj.par[P_TEMPO]*4.0);if(clock_samples<=0){planner_tick();clock_samples+=length;}if(n>(int)ceil(clock_samples))n=(int)ceil(clock_samples);clock_samples-=n;}
  en_render(b,(uint32_t)n,(uint32_t)master_gain);plug_idle(0);
  for(j=0;j<2*n;j++)out[done*2+j]=b[j]*(1.0f/8388608.0f);
  audition_mix(out+done*2,n);                     /* (a designed creature's take on its own, over the scene) */
  for(j=0;j<2*n;j++){float x=out[done*2+j];if(fabsf(x)>peak)peak=fabsf(x);}
  done+=n;
 }
 pc_unlock();
}
/* Versioned desktop project: all scenes plus motif bank and planner settings. v1 to v6 hold 20 scenes (project20.h);
 * v7 to v15, 30 (project30.h); v16, every scene, each one's beat in project_t.beat */
#include "project20.h"
#include "project30.h"
typedef struct {uint32_t magic,version,size,hash;} pc_head;
typedef struct {pc_head head;project_t project;pc_planner plan;int32_t gain;} pc_saved;
typedef struct {pc_head head;project20_t project;pc_planner plan;int32_t gain;} pc_saved20;
typedef struct {pc_head head;project30_t project;pc_planner plan;int32_t gain;} pc_saved30;
static uint32_t checksum(const uint8_t *p,int n){uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;}
typedef struct {int enabled,strength,space,seed;} pc_direction_v2;
typedef struct {pc_saved20 legacy;pc_direction_v2 direction;} pc_saved_v2;
typedef struct {pc_saved20 legacy;pc_direction direction;} pc_saved_v3;
/* v4 and v5: the test builds of 15 November 2026, which added recorded instruments (since removed); they open with
 * everything else as saved, the recorded-instrument choices after the v3 data ignored */
typedef struct {pc_saved_v3 v3;char sample[4][32];int32_t sample_level[4];} pc_saved_v4;
typedef struct {pc_saved_v3 v3;char sample[PROJECT20_N][4][32];int32_t sample_level[PROJECT20_N][4];} pc_saved_v5;
/* v6: v3 and each part's Bank (bank_share) */
typedef struct {pc_saved_v3 v3;int32_t bank[4];} pc_saved_v6;
/* v7 (17 November 2026): v6's with all thirty scenes then, the ten desktop scenes too */
typedef struct {pc_saved30 legacy;pc_direction direction;int32_t bank[4];} pc_saved_v7;
/* v8 (18 November 2026): v7's and the creatures: each scene's cast and Answers */
typedef struct {pc_saved_v7 v7;int8_t cast[PROJECT30_N][2];int32_t answers;} pc_saved_v8;
/* v9 (19 November 2026): v8's and SAURUS's controls, each scene's for each melodic track */
typedef struct {pc_saved_v8 v8;int16_t saurus[PROJECT30_N][SAU_SETS][PT_NSAU];} pc_saved_v9;
/* v10 (20 November 2026): v9's as it is; the Lead's list had five electric guitars after the Whistler, so its sounds
 * after them (Rex Roar, then the Surge from v11) were five places on. v17 (10 December 2026): v16's as it is; the
 * guitars are gone again (their cabinets and recordings may not be shared), so the Lead's list is v9's once more. A
 * project from v10 to v16 opens with its sounds after the guitars moved back, and a guitar as the Lead's Surge on
 * Lead Guitar (Dylan's preset beside Surge: lead_guitar_scenes) where Surge is the engine and the Lead's slot is
 * Surge's, else as the Nylon Gtr. A project before v10 (and the western test builds' "v10") opens as it was */
#define PC_V9_LEAD_MODELS 19                      /* (the Lead's modelled instruments before the guitars, and after) */
#define PC_V10_GUITARS 5
static int lead_voices_from_v16(project_t *p,int to_surge,uint8_t *gtr){   /* (gtr: each scene that played one, 1; the
                                                  * head's, the scene playing: the return, 1) */
 const int from=EN_NBV+22+PC_V9_LEAD_MODELS,after=from+PC_V10_GUITARS;
 int i,k,nylon=-1,now=0;
 int16_t *v[1+NPIECES];
 for(k=0;k<PT_NLEAD;k++)if(!strcmp(pt_name(PT_LEAD,k),"Nylon Gtr"))nylon=EN_NBV+k;
 v[0]=&p->par[P_LVOICE];
 for(i=0;i<NPIECES;i++)v[1+i]=&p->slot[i].par[P_LVOICE];
 for(i=0;i<1+NPIECES;i++){
  if(*v[i]>=from&&*v[i]<after){
   *v[i]=(int16_t)(to_surge?EN_NBV+PT_NLEAD-1:nylon);
   if(i)gtr[i-1]=(uint8_t)to_surge;else now=to_surge;
  }
  else if(*v[i]>=after&&*v[i]<after+PT_NDN_LEAD+PT_NPL)*v[i]=(int16_t)(*v[i]-PC_V10_GUITARS);
 }
 return now;
}
/* v11 (20 November 2026): v10's, then the Lead's plugin slots (pc_plugins.c), so its size is the plugins' too:
 * pc_save_size takes their states as they are, and pc_save writes those (another pc_save_size, the states again) */
static int plug_snapped;
/* v12 (21 November 2026): v11's, then each scene's PC beat (pc_beats.c). v13 (22 November 2026): v12's, then the
 * patches' levels evened (pc_plugins.c lv_write). v14 (25 November 2026): v13's, then each track's octave (pc_plugins.c
 * oc_write). v15 (5 December 2026): v14's, then each scene's designed creatures by name (pc_designer.c des_write) */
/* v16 (9 December 2026, the twelve western scenes): every scene, 42, each one's beat in project_t.beat (any of the 38;
 * no "NCKT" part), then the plugin slots, the levels, the octaves and the designed creatures, each with every scene.
 * The western scenes' test builds (19 to 20 November 2026, never merged) saved this base alone, with no parts, as
 * their "v10": told from v10 by its length, it opens as a project from before the guitars. v17 (10 December 2026):
 * v16's layout, the Lead's list without the guitars (above). v18 (11 December 2026): v17's, then the Chord bank (8 bytes:
 * "NCPG", its share). A project with the Chord bank Off saves as v17, as before (older builds open it); on, as v18 */
#define PG_PART 8
typedef struct {pc_saved legacy;pc_direction direction;int32_t bank[4];int8_t cast[NPIECES][2];int32_t answers;int16_t saurus[NPIECES][SAU_SETS][PT_NSAU];} pc_saved_v16;
API int pc_save_size(void){plug_snapshot();plug_snapped=1;return (int)sizeof(pc_saved_v16)+plug_size()+lv_size(NPIECES)+oc_size(NPIECES)+des_size()+(prog_share?PG_PART:0);}
API int pc_save(uint8_t *out,int cap){
 static pc_saved_v16 w;int i,total,at;
 if(!plug_snapped)plug_snapshot();plug_snapped=0;
 total=(int)sizeof w+plug_size()+lv_size(NPIECES)+oc_size(NPIECES)+des_size()+(prog_share?PG_PART:0);if(cap<total)return -1;
 pc_lock();keep();memset(&w,0,sizeof w);
 w.legacy.head.magic=0x3150434e;w.legacy.head.version=prog_share?18:17;w.legacy.head.size=(uint32_t)total;
 w.legacy.project=proj;w.legacy.plan=planner;w.legacy.gain=master_gain;w.direction=direction;
 for(i=0;i<4;i++)w.bank[i]=bank_share[i];
 memcpy(w.cast,cast,sizeof cast);w.answers=answers;memcpy(w.saurus,saurus,sizeof saurus);
 memcpy(out,&w,sizeof w);at=(int)sizeof w;
 plug_write(out+at);at+=plug_size();lv_write(out+at);at+=lv_size(NPIECES);oc_write(out+at);at+=oc_size(NPIECES);des_write(out+at);
 if(prog_share){int32_t ps=prog_share;memcpy(out+total-PG_PART,"NCPG",4);memcpy(out+total-4,&ps,4);}
 w.legacy.head.hash=checksum(out+16,total-16);memcpy(out+12,&w.legacy.head.hash,4);pc_unlock();return total;
}
/* the parts after a v11 to v18 file's base (v18's Chord bank taken off its end first) (p, rest bytes, the file's ns scenes), each checked whole: 0 good */
static int parts_parse(const uint8_t *p,int rest,int v,int ns,plug_read *pr,beats_read_t *kr,lv_read_t *lr,oc_read_t *orr,des_read_t *dr){
 int used,n;
 if(plug_parse(p,rest,ns,pr,&used))return -1;
 p+=used;rest-=used;
 if(v==11)return rest?-1:0;
 if(v<16){n=v==12?rest:beats_size(ns);if(rest<n||beats_parse(p,n,ns,kr))return -1;p+=n;rest-=n;if(v==12)return 0;}   /* (v12 to v15: the PC beats) */
 n=v==13?rest:lv_size(ns);if(rest<n||lv_parse(p,n,ns,lr))return -1;p+=n;rest-=n;if(v==13)return 0;
 n=v==14?rest:oc_size(ns);if(rest<n||oc_parse(p,n,ns,orr))return -1;p+=n;rest-=n;if(v==14)return 0;
 return des_parse(p,rest,ns,dr);
}
/* an older project's head, its first n scenes' slots and envelopes, and their beats from rsv's nibbles, as today's (proj:
 * the defaults already, so the scenes added since stay at their recipes and their beats) */
#define PROJECT_FROM_OLD(o,n) do{int i_;\
 proj.magic=(o)->magic;proj.format=(o)->format;memcpy(proj.par,(o)->par,sizeof proj.par);proj.pool=(o)->pool;\
 proj.leds=(o)->leds;proj.piece=(o)->piece;proj.screen=(o)->screen;proj.rsv0=(o)->rsv0;\
 for(i_=0;i_<(n);i_++){proj.slot[i_]=(o)->slot[i_];memcpy(proj.envelope[i_],(o)->envelope[i_],sizeof proj.envelope[i_]);proj.beat[i_]=(uint8_t)project_rsv_beat((o)->rsv,(unsigned)i_);}\
 proj.rsv[10]=(o)->rsv[10];}while(0)
static void project_from20(const project20_t *o){PROJECT_FROM_OLD(o,PROJECT20_N);}   /* (its ten desktop scenes' rsv bytes unused then) */
static void project_from30(const project30_t *o){PROJECT_FROM_OLD(o,PROJECT30_N);}
#undef PROJECT_FROM_OLD
static int envelopes_ok(const uint8_t (*e)[EN_ENV_LAYERS][4],int n){int i,l,k;for(i=0;i<n;i++)for(l=0;l<EN_ENV_LAYERS;l++)for(k=0;k<4;k++)if(e[i][l][k]>128)return 0;return 1;}
API int pc_load(const uint8_t *data,int len){
 static pc_saved20 s20;static pc_saved_v9 s9;static pc_saved_v16 s16;static project_t prior;
 static plug_read pr[NSLOT];static beats_read_t kr;static lv_read_t lr;static oc_read_t orr;static des_read_t dr;
 static int8_t cs[NPIECES][2];static int16_t sau[NPIECES][SAU_SETS][PT_NSAU];static uint8_t gtr[NPIECES];static char lg[1200];
 pc_head h;pc_direction d={0,70,85,7391,70};const pc_planner *plan;int32_t gain,ans=0,prog=0;int i,l,k,n,v,ns=0,gtr_now=0;int32_t bank[4]={0,0,0,0};
 if(len<(int)sizeof h)return -1;
 memcpy(&h,data,sizeof h);
 if(h.magic!=0x3150434e||h.size!=(uint32_t)len||h.hash!=checksum(data+16,len-16))return -1;
 v=(int)h.version;
 if(v==10&&len==(int)sizeof s16)v=-10;            /* (the western scenes' test builds' "v10": v16's base alone) */
 memset(cs,-1,sizeof cs);                         /* (before v8: no cast, no answers: as it sounded) */
 for(i=0;i<NPIECES;i++)for(l=0;l<SAU_SETS;l++)for(k=0;k<PT_NSAU;k++)sau[i][l][k]=PT_SAU_OWN;   /* (before v9: the voices' own) */
 if(v>=1&&v<=6){
  static const int size[7]={0,sizeof(pc_saved20),sizeof(pc_saved_v2),sizeof(pc_saved_v3),sizeof(pc_saved_v4),sizeof(pc_saved_v5),sizeof(pc_saved_v6)};
  if(len!=size[v])return -1;
  memcpy(&s20,data,sizeof s20);
  if(v==2)memcpy(&d,data+sizeof s20,sizeof(pc_direction_v2));
  else if(v>=3)memcpy(&d,data+sizeof s20,sizeof d);
  if(v==6){memcpy(bank,data+offsetof(pc_saved_v6,bank),sizeof bank);}
  plan=&s20.plan;gain=s20.gain;n=PROJECT20_N;
  if(!envelopes_ok((const uint8_t(*)[EN_ENV_LAYERS][4])s20.project.envelope,n)||s20.project.piece>=n)return -1;
 }
 else if(v>=7&&v<=15){
  pc_saved_v8 *const s8p=&s9.v8;pc_saved_v7 *const s7p=&s9.v8.v7;
  ns=PROJECT30_N;
  if(v>=11){if(len<(int)sizeof s9||parts_parse(data+sizeof s9,len-(int)sizeof s9,v,ns,pr,&kr,&lr,&orr,&dr))return -1;}
  else if(len!=(int)(v==7?sizeof(pc_saved_v7):v==8?sizeof(pc_saved_v8):sizeof s9))return -1;
  memset(&s9,0,sizeof s9);memcpy(&s9,data,v>=11?sizeof s9:(size_t)len);
  d=s7p->direction;memcpy(bank,s7p->bank,sizeof bank);plan=&s7p->legacy.plan;gain=s7p->legacy.gain;n=PROJECT30_N;
  if(!envelopes_ok((const uint8_t(*)[EN_ENV_LAYERS][4])s7p->legacy.project.envelope,n)||s7p->legacy.project.piece>=n)return -1;
  if(v>=8){
   ans=s8p->answers;
   for(i=0;i<NPIECES;i++){if(i<n){cs[i][0]=s8p->cast[i][0];cs[i][1]=s8p->cast[i][1];}else{cs[i][0]=(int8_t)en_piece_cast(i,1);cs[i][1]=(int8_t)en_piece_cast(i,2);}}   /* (the scenes added since: their factory cast) */
  }
  if(v>=9)for(i=0;i<n;i++)memcpy(sau[i],s9.saurus[i],sizeof sau[i]);
 }
 else if(v==16||v==17||v==18||v==-10){
  const int tail=v==18?PG_PART:0;
  ns=NPIECES;
  if(len<(int)sizeof s16+tail||(v>=16?parts_parse(data+sizeof s16,len-(int)sizeof s16-tail,v,ns,pr,&kr,&lr,&orr,&dr):len!=(int)sizeof s16))return -1;
  if(tail){if(memcmp(data+len-PG_PART,"NCPG",4))return -1;memcpy(&prog,data+len-4,4);if(prog<0||prog>100)return -1;}
  memcpy(&s16,data,sizeof s16);
  d=s16.direction;memcpy(bank,s16.bank,sizeof bank);plan=&s16.legacy.plan;gain=s16.legacy.gain;n=NPIECES;
  if(!envelopes_ok((const uint8_t(*)[EN_ENV_LAYERS][4])s16.legacy.project.envelope,n))return -1;
  for(i=0;i<n;i++)if(s16.legacy.project.beat[i]>=(v>=16?EN_NBEAT:EN_NBEAT_HW))return -1;   /* (the test builds had the fourteen) */
  memcpy(cs,s16.cast,sizeof cs);ans=s16.answers;memcpy(sau,s16.saurus,sizeof sau);
 }
 else return -1;
 if(ans<0||ans>100)return -1;
 for(i=0;i<NPIECES;i++)for(k=0;k<2;k++)if(cs[i][k]<-1||cs[i][k]>=PT_NCALL)return -1;
 for(i=0;i<NPIECES;i++)for(l=0;l<SAU_SETS;l++)for(k=0;k<PT_NSAU;k++)if(!saurus_valid(k,sau[i][l][k]))return -1;
 for(i=0;i<4;i++)if(bank[i]<0||bank[i]>100)return -1;
 if(d.enabled<0||d.enabled>1||d.strength<0||d.strength>100||d.space<0||d.space>100||d.seed<1||d.development<0||d.development>100||(d.enabled&&plan->enabled))return -1;
 if(plan->count<0||plan->count>PC_PLAN_EVENTS||plan->theme_count>8||plan->theme_next>=8||plan->enabled<0||plan->enabled>1||plan->variation<0||plan->variation>100||plan->space<0||plan->space>100||plan->memory<0||plan->memory>100||plan->register_oct<-2||plan->register_oct>2||gain<0||gain>4096)return -1;
 for(i=0;i<plan->count;i++)if(plan->events[i].tick>=PC_PLAN_TICKS||plan->events[i].degree>6||!plan->events[i].duration||plan->events[i].section>3)return -1;
 pc_lock();prior=proj;
 if(v>=16||v==-10)proj=s16.legacy.project;
 else{project_defaults();if(v>=7)project_from30(&s9.v8.v7.legacy.project);else project_from20(&s20.project);if(v>=12)beats_take(&kr);}
 memset(gtr,0,sizeof gtr);
 if(v>=10&&v<=16)gtr_now=lead_voices_from_v16(&proj,!lead_guitar_path(lg,sizeof lg)&&(v<11||lead_slot_surge(pr[PT_LEAD].path)),gtr);
 if(!project_valid()){proj=prior;pc_unlock();return -1;}
 tools_release();en_panic();direction=d;apply_direction();for(i=0;i<4;i++)bank_share[i]=bank[i];apply_bank();prog_share=prog;en_desktop_prog(prog_share);memcpy(cast,cs,sizeof cast);answers=ans;memcpy(saurus,sau,sizeof saurus);en_desktop_direction_reset();planner=*plan;master_gain=gain;manual_note=-1;playing=0;project_apply();apply_cast();des_apply(v>=15?&dr:0);apply_saurus();en_regrow();en_lead_auto(!planner.enabled);en_play(0);reset_clock();flush();pc_unlock();
 if(v<11){memset(pr,0,sizeof pr);for(i=0;i<NSLOT;i++)pr[i].bend=2;}   /* (before v11: no plugins) */
 oc_apply(v>=14?&orr:0);plug_apply(pr);lv_apply(v>=13?&lr:0);if(v<14)oc_older();
 if(v>=10&&v<=16)lead_guitar_scenes(gtr,gtr_now);   /* (a guitar's scenes: Lead Guitar on the Lead's Surge) */
 return 0;
}

#include "tool_groups.h"
static int tool_state[7]={0};
static void tools_init(void){memset(tool_state,0,sizeof tool_state);}
API int pc_tool_state(int kind){return kind>=0&&kind<7?tool_state[kind]:0;}
API void pc_tool_set(int kind,int value){
 if(kind<0||kind>=7)return;pc_lock();
 if(kind==0){value=!!value;en_freeze(value);}
 if(kind==1){value=!!value;en_lock(value);}
 if(kind==2){value&=127;en_mute(value);}
 if(kind==3){value&=65535;en_fx(value);}
 if(kind==4){value&=7;en_move(value);}
 if(kind==5){value&=31;en_perf(value);}
 if(kind==6){value=!!value;en_calls_auto(value);}
 tool_state[kind]=value;flush();pc_unlock();
}
API int pc_macro_get(int i){int v;if(i<0||i>=EN_NMAC)return 0;pc_lock();v=en_macro_now(i);pc_unlock();return v==EN_MAC_BUSY?0:v;}
API void pc_macro_set(int i,int v){if(i<0||i>=EN_NMAC)return;pc_lock();en_macro(i,v<-50?-50:v>50?50:v);flush();pc_unlock();}
API const char *pc_fx_name(int i){return i>=0&&i<EN_NFX?EN_FX_NAME[i]:"";}
API int pc_param_is_mask(int p){return p==P_SGATE0||p==P_SGATE1||p==P_SOCT0||p==P_SOCT1||p==P_SACC0||p==P_SACC1||p==P_SSKIP0;}
API int pc_param_is_midi(int p){return p==P_MIDI;}
static void tools_release(void){int i;en_freeze(0);en_lock(0);en_mute(0);en_fx(0);en_move(0);en_perf(0);for(i=0;i<6;i++)tool_state[i]=0;for(i=0;i<EN_NMAC;i++)en_macro(i,0);}
API void pc_tool_action(int action){
 pc_lock();
 if(action==0)en_next();
 else if(action==1){tools_release();en_seq(0);proj.slot[proj.piece].pings_ok=0;en_regrow();}
 else if(action==2)en_lead_forget();
 else if(action==3)en_prog_rewalk();
 else if(action==4){tools_release();project_piece_reset();project_apply();cast_factory(proj.piece);apply_cast();designed_piece_clear(proj.piece);apply_designed();saurus_clear(proj.piece);apply_saurus();en_regrow();}
 else if(action==5)en_call(-1);
 flush();pc_unlock();
}

API int pc_pool_get(void){return proj.pool;}
API const char *pc_pool_note_name(int step){return EN_NOTE_NAME[(proj.par[P_ROOT]+step+120)%12];}
API int pc_pool_set(int mask){int n=0,i;if(!(mask&1)||(mask&~4095))return -1;for(i=0;i<12;i++)n+=(mask>>i)&1;if(n<3)return -1;pc_lock();proj.pool=(uint16_t)mask;en_pool(proj.pool);flush();pc_unlock();return 0;}
