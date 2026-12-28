/* PART 0: 80 units fight, 48 buildings; 1: 80 units walk; 2: a computer game. */
#include <stdio.h>
#include "../nox_int.h"
#include "../maps/maps.h"
#ifndef PART
#define PART 0
#endif
#ifndef TICKS
#define TICKS 300
#endif
#define CY ((volatile unsigned long *)0xFFF0)
static u8 cur=9;
#ifdef __mos__
static unsigned long last, sum[6], worst[6], tot, tw;
static unsigned over;
#endif
void nox_mark(u8 p){
#ifdef __mos__
 unsigned long n=*CY,d=n-last;
 if(cur<6){sum[cur]+=d;if(d>worst[cur])worst[cur]=d;}
 last=n;
#endif
 cur=p;}
static const u8 MAIN[3]={NOX_B_CORE,NOX_B_LANDING,NOX_B_MINEHEAD};
#ifndef SA
#define SA 0
#define SB 1
#endif
#ifndef MAP
#define MAP map_open
#endif
int main(void){int i,j=0,x=0,y=0;u8 k=0,u=0;
 nox_start(MAP,SA,SB,20,77);nox_put_bld(MAIN[SA],3,3);nox_put_bld(MAIN[SB],26,27);
#if PART<2
 for(j=0;j<2;j++){k=(u8)(j?8:0);for(i=0;i<600;i++){x=1+random8()%30;y=1+random8()%14+(j?16:0);if(!(m_ground[NOX_TILE(x,y)]&SHUT_WALK)&&!m_amt[NOX_TILE(x,y)])nox_put_bld((u8)(k+1+i%7),(u8)x,(u8)y);if(g_nb[j]>=(PART?10:20))break;}}
 for(i=0;i<3000;i++){u=(x=1+random8()%30,y=1+random8()%30,nox_put_unit((u8)(i%12),(u8)x,(u8)y));}
 printf("units %d %d blds %d %d\n",g_utop[0],g_utop[1]-NOX_UPS,g_nb[0],g_nb[1]);
#else
 nox_computer(0);nox_computer(1);
#endif
 for(i=0;i<TICKS;i++){
#ifdef __mos__
  unsigned long a,b;
#endif
#if PART<2
  if(i%40==0)for(u=0;u<NOX_UNITS;u++)if(u_kind[u]!=NOX_NONE){x=2+random8()%28;y=2+random8()%28;nox_order(u,PART?NOX_MOVE:NOX_ATTACK,(u8)x,(u8)y);}
#endif
#ifdef __mos__
  a=*CY;last=a;
#endif
  cur=9;nox_tick();
#ifdef __mos__
  b=*CY-a;tot+=b;if(b>tw)tw=b;if(b>45000UL)over++;
#endif
  if(i%25==24)printf("T %d %04x\n",i,nox_checksum());
 }
#ifdef __mos__
 printf("part%d mean %lu worst %lu over45k %u of %d\n",PART,tot/TICKS,tw,over,TICKS);
 for(j=0;j<6;j++)printf(" %s %lu/%lu",j==0?"bld":j==1?"units":j==2?"see":j==3?"way":j==4?"ai":"-",sum[j]/TICKS,worst[j]);
 printf("\n");
#endif
 (void)j;(void)x;(void)y;(void)u;(void)k;return cur==99;}
