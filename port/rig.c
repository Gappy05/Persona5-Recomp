/* Offline replay of one captured SPURS job: rig <EBOOT.ELF> <mem.bin> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "spu_context.h"
#include "spu_workload.h"
#include "spu_interp.h"
extern uint8_t* vm_base;
extern __thread uint32_t g_spurs_job_base; extern __thread int g_spurs_job_trace;
static uint32_t be32(const uint8_t* p){return p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static void dumpctx(spu_context* c){ for (int i=0;i<128;i++) printf("r%-3d %08X %08X %08X %08X%s",i,c->gpr[i]._u32[0],c->gpr[i]._u32[1],c->gpr[i]._u32[2],c->gpr[i]._u32[3],i&1?"\n":"   ");
  FILE* f=fopen("/tmp/ls.bin","wb"); fwrite(c->ls,1,0x40000,f); fclose(f); printf("pc %X stop %X\n",c->pc,c->stop_code); fflush(stdout); }
#include <setjmp.h>
static __thread spu_context* g_c;
extern void (*g_spu_interp_hook)(spu_context*);
static FILE* g_tf; static uint32_t g_wa, g_wv, g_ppc;
/* one binary record per step: pc, then the register the previous instruction wrote (rt field) */
static void hook(spu_context* c){
  if (g_tf) { uint32_t pc=c->pc, in=be32(c->ls+pc); uint32_t r[2]={pc,in}; fwrite(r,4,2,g_tf);
     const int ids[4]={(in>>7)&127,(in>>14)&127,in&127,(in>>21)&127}; for(int i=0;i<4;i++) fwrite(&c->gpr[ids[i]],16,1,g_tf); }
  if (g_wa) { uint32_t v=be32(c->ls+g_wa); if (v!=g_wv) { printf("watch LS %05X: %08X -> %08X by pc %05X (rel %05X) insn %08X lr=%05X\n",g_wa,g_wv,v,g_ppc,g_ppc-0x1000,be32(c->ls+g_ppc),c->gpr[0]._u32[0]); g_wv=v; } }
  g_ppc=c->pc; }
static void onexit_dump(void){ if(g_c) dumpctx(g_c); }
static void entry(spu_context* c){ g_c=c; spu_interp_run_until(c, 0x1000, 0x3FF00); }
/* P5_RIG=<mem.bin>: replays a captured SPURS job instead of booting. */
int p5_rig(const char* path)
{
  uint32_t jh[2], h[2]; FILE* f = fopen(path, "rb"); if (!f) return 1; fread(jh,4,2,f);
  while (fread(h,4,2,f)==2) fread(vm_base+h[0],1,h[1],f);
  fclose(f);
  uint32_t job = jh[0]; for (int o=0;o<0x60;o+=4) printf("%08X%c",be32(vm_base+job+o),(o&31)==28?'\n':' ');
  g_spurs_job_base=0x1000; g_spurs_job_trace=1;
  uint8_t* snap = malloc(0x5000000); memcpy(snap,vm_base+0x40000000,0x5000000);
  uint8_t* snd = malloc(0x560000); memcpy(snd,vm_base+0xCE0000,0x560000);
  { const char* e=getenv("RIG_WATCH"); if(e) g_wa=strtoul(e,0,16); e=getenv("RIG_TRACE"); if(e) g_tf=fopen(e,"wb"); if(g_wa||g_tf) g_spu_interp_hook=hook; }
  int lid=0; extern spu_lifted_entry_fn spurs_jq_find_lifted(uint32_t,int*); extern __thread uint32_t g_spurs_job_base;
  spu_lifted_entry_fn lf = getenv("RIG_LIFTED") ? spurs_jq_find_lifted((uint32_t)(be32(vm_base+job+4)&~1u),&lid) : 0;
  printf("mode %s\n", lf ? "lifted" : "interp");
  spu_run_spurs_job(lf?lf:entry,lf?lid:0x7A00,job,jh[1]); if(g_tf) fclose(g_tf); onexit_dump();
  int k=0; for (uint32_t o=0;o<0x5000000&&k<60;o+=16) if (memcmp(snap+o,vm_base+0x40000000+o,16)) { printf("chg %08X:",0x40000000+o); for (int i=0;i<16;i+=4) printf(" %08X",be32(vm_base+0x40000000+o+i)); puts(""); k++; }
  k=0; for (uint32_t o=0;o<0x560000&&k<20;o+=16) if (memcmp(snd+o,vm_base+0xCE0000+o,16)) { printf("chg %08X\n",0xCE0000+o); k++; }
  fflush(stdout); return 0;
}
