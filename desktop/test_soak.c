/* SPDX-License-Identifier: GPL-3.0-only */
/* Engine soak: one scene for <hours>, Conductor off (0) or on (1); reports bad samples, peak, RMS range per
 * 10-minute window, silent windows, real-time factor and peak RSS. Build like test_expression.c, then:
 *   test_soak <scene 0-19> <0|1> <hours> */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <sys/resource.h>
#include "amb.h"
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2){(void)st;(void)d1;(void)d2;}
void en_desktop_direction(int,int,int,int,int);
static int32_t buf[512];
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv){
 int piece=atoi(argv[1]),dir=atoi(argv[2]);double hours=atof(argv[3]);
 int16_t pp[P_NPARAMS];uint16_t pl;
 en_init();en_piece(piece,pp,&pl);for(int p=0;p<P_NPARAMS;p++)en_set(p,pp[p]);en_pool(pl);en_piece_theme(piece);en_drum_pattern(en_piece_beat(piece));en_regrow();
 if(dir)en_desktop_direction(1,70,85,7391,70);
 en_play(1);
 long blocks_per_win=(long)(600.0*44100/256);int wins=(int)(hours*6+.5);
 double peak_all=0,minrms=1e9,maxrms=0,minrt=1e9,maxrt=0;int silent_wins=0,bad=0;long rss0=0;
 for(int w=0;w<wins;w++){double t0=now(),sq=0,pk=0;
  for(long b=0;b<blocks_per_win;b++){en_render(buf,256,2048);
   for(int j=0;j<512;j++){double x=buf[j]/8388608.0;if(x!=x||x>4||x<-4)bad++;sq+=x*x;if(fabs(x)>pk)pk=fabs(x);}}
  double rms=sqrt(sq/(blocks_per_win*512.0)),rt=600.0/(now()-t0);
  struct rusage ru;getrusage(RUSAGE_SELF,&ru);if(w==0)rss0=ru.ru_maxrss;
  if(rms<1e-5)silent_wins++;if(pk>peak_all)peak_all=pk;if(rms<minrms)minrms=rms;if(rms>maxrms)maxrms=rms;if(rt<minrt)minrt=rt;if(rt>maxrt)maxrt=rt;
  if(w==wins-1)printf("piece %2d dir %d %.1fh: bad %d peak %.3f rms %.4f..%.4f silent10min %d realtime x%.0f..x%.0f rss %ld->%ld KB\n",piece,dir,hours,bad,peak_all,minrms,maxrms,silent_wins,minrt,maxrt,rss0,ru.ru_maxrss);
 }
 return bad?1:0;}
