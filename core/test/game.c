#include <stdio.h>
#include <stdlib.h>
#include "../nox_int.h"
#include "../maps/maps.h"
static const char*SN="QMR";
/* the map argument: 0 open, 1 crater, 2..7 the trial maps of core/maps/ */
static const nox_u8*const MAPS[8]={map_open,map_crater,map_strait,map_islands,map_rims,map_plain,map_boulders,map_poor};
static const u8 MAIN[3]={NOX_B_CORE,NOX_B_LANDING,NOX_B_MINEHEAD};
static void show(void){int x,y;for(y=0;y<NOX_W;y++){for(x=0;x<NOX_W;x++){u16 t=NOX_TILE(x,y);u8 o=m_occ[t];char c;
 if(o&0x80)c=(o&0x7f)>=NOX_BPS?'#':'%';else if(o)c=(char)(((o-1)>=NOX_UPS?'A':'a')+u_kind[o-1]%6);else c=".:;_^=~?"[m_ground[t]&7];putchar(c);}
 putchar('\n');}}
int main(int c,char**v){int a=atoi(v[1]),b=atoi(v[2]),m=atoi(v[3]),seed=atoi(v[4]),lim=atoi(v[5]),verb=c>6?atoi(v[6]):0,i,s;
 nox_start(MAPS[m&7],(u8)a,(u8)b,(u8)(seed*7%NOX_SUN_LOOP),(u16)(seed*7919+1));
 nox_put_bld(MAIN[a],3,3);nox_put_bld(MAIN[b],26,27);nox_computer(0);nox_computer(1);
 for(i=0;i<lim&&nox_winner()==NOX_NONE;i++){nox_tick();
  if(verb&&i%verb==0){printf("t%5d",i);for(s=0;s<2;s++){int u,n=0,f=0;for(u=s*NOX_UPS;u<(s+1)*NOX_UPS;u++)if(u_kind[u]!=NOX_NONE){n++;f+=nox_u_damage[u_kind[u]]>0;}
   printf(" | %c sand %5d he %4d blds %2d units %2d fight %2d pow %d/%d",SN[g_side[s]],g_sand[s],g_he4[s]/4,g_nb[s],n,f,g_used[s],g_made[s]);}printf("\n");}
 }
 if(verb)show();
 printf("%c-%c map%d seed%d: %s at %d sum %04x\n",SN[a],SN[b],m,seed,nox_winner()==NOX_NONE?"none":nox_winner()==NOX_DRAW?"draw":nox_winner()==a?"first":"second",i,nox_checksum());return 0;}
