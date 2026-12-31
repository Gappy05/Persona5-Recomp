/* Offline replay of one captured SPURS job: rig <EBOOT.ELF> <mem.bin> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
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
/* RIG_FRAME=<file>: a SPURS_JQ_FRAMEDUMP recording through the queue's lanes, RIG_LOOPS
 * times; prints the time per pass and a digest of the memory after each. */
#if defined(_WIN32) && __has_include(<zlib.h>)
#define RIG_HAVE_ZLIB 1
#include <zlib.h>
extern int32_t _cellSpursCreateJobQueue(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern int32_t _cellSpursJobQueuePort2CopyPushJobBody(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern int32_t cellSpursJobQueuePort2Sync(uint32_t,uint32_t);
extern int32_t cellSpursJobQueuePort2PushSync(void*,const void*,uint32_t,uint32_t,uint32_t*);
static int rig_frame(const char* path)
{
  gzFile g = gzopen(path,"rb"); if(!g) return 1;
  typedef struct { char k; uint32_t w[4]; uint8_t* d; } Ev; static Ev ev[16384]; int n=0; char k;
  typedef struct { uint32_t ea; uint8_t* d; } Pg; static Pg pg[65536]; int np=0;
  while (gzread(g,&k,1)==1) {
    if (k=='M') { uint32_t w[2]; gzread(g,w,8); pg[np].ea=w[0]; pg[np].d=malloc(w[1]); gzread(g,pg[np].d,w[1]); np++; continue; }
    Ev* e=&ev[n++]; e->k=k;
    if (k=='J') { gzread(g,e->w,16); e->d=malloc(e->w[1]); gzread(g,e->d,e->w[1]); }
    else if (k=='P') gzread(g,e->w,4); }
  const char* l=getenv("RIG_LOOPS"); const int loops=l?atoi(l):6; int syncs=0, from=0, to=n;
  for (int i=0;i<n;i++) if (ev[i].k=='S') { syncs++; if (syncs==1) from=i+1; if (syncs==2) { to=i+1; break; } }
  _cellSpursCreateJobQueue(0,0,0,0x57000000,0,0,0); memset(vm_base+0x57000080,0,4);
  int nj=0; for (int i=from;i<to;i++) nj+=ev[i].k=='J';
  printf("frame: %d pages, events %d..%d, %d jobs\n",np,from,to,nj);
  for (int r=0;r<loops;r++) {
    for (int i=0;i<np;i++) memcpy(vm_base+pg[i].ea,pg[i].d,65536);
    struct timespec a,b; timespec_get(&a,TIME_UTC);
    for (int i=from;i<to;i++) { Ev* e=&ev[i];
      if (e->k=='J') { memcpy(vm_base+0x57100000,e->d,e->w[1]); _cellSpursJobQueuePort2CopyPushJobBody(0x57000080,0x57100000,e->w[1],e->w[1],e->w[2],e->w[3]); }
      else if (e->k=='P') cellSpursJobQueuePort2PushSync((void*)(uintptr_t)0x57000080,(void*)(uintptr_t)e->w[0],0,0,0); }
    cellSpursJobQueuePort2Sync(0x57000080,0);
    timespec_get(&b,TIME_UTC);
    uint64_t h=1469598103934665603ull; int ch=0;
    for (int i=0;i<np;i++) if (pg[i].ea<0x57000000u||pg[i].ea>=0x58000000u) { if (memcmp(vm_base+pg[i].ea,pg[i].d,65536)) ch++; for (int o=0;o<65536;o+=8) h=(h^*(uint64_t*)(vm_base+pg[i].ea+o))*1099511628211ull; }
    printf("pass %d: %.2f ms  digest %016llx  pages changed %d\n",r,(b.tv_sec-a.tv_sec)*1e3+(b.tv_nsec-a.tv_nsec)/1e6,(unsigned long long)h,ch); fflush(stdout);
  }
  return 0;
}
#endif
/* P5_RIG=<mem.bin>: replays a captured SPURS job instead of booting. */
int p5_rig(const char* path)
{
#ifdef RIG_HAVE_ZLIB
  { const char* e=getenv("RIG_FRAME"); if (e) return rig_frame(e); }
#endif
  uint32_t jh[2], h[2]; FILE* f = fopen(path, "rb"); if (!f) return 1; fread(jh,4,2,f);
  static uint8_t pg[65536];   /* through a copy: fread does not fault guest pages in on Windows */
  while (fread(h,4,2,f)==2) for (uint32_t o=0;o<h[1];o+=sizeof pg) { size_t n=h[1]-o<sizeof pg?h[1]-o:sizeof pg; fread(pg,1,n,f); memcpy(vm_base+h[0]+o,pg,n); }
  fclose(f);
  uint32_t job = jh[0]; for (int o=0;o<0x60;o+=4) printf("%08X%c",be32(vm_base+job+o),(o&31)==28?'\n':' ');
  g_spurs_job_base=0x1000; g_spurs_job_trace=1;
  uint8_t* snap = malloc(0x5000000); memcpy(snap,vm_base+0x40000000,0x5000000);
  uint8_t* snd = malloc(0x560000); memcpy(snd,vm_base+0xCE0000,0x560000);
  /* RIG_LANES=<jobs>: the captured job pushed that many times through the queue's
   * lanes, then Port2Sync; prints the time and leaves the memory to compare. */
  { const char* e=getenv("RIG_LANES"); if(e){ extern int32_t _cellSpursCreateJobQueue(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
      extern int32_t _cellSpursJobQueuePort2CopyPushJobBody(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t); extern int32_t cellSpursJobQueuePort2Sync(uint32_t,uint32_t);
      g_spurs_job_base=0; g_spurs_job_trace=0; int n=atoi(e); _cellSpursCreateJobQueue(0,0,0,0x57000000,0,0,0); memset(vm_base+0x57000080,0,4); struct timespec a,b;
      for(int r=0;r<4;r++){ timespec_get(&a,TIME_UTC); for(int i=0;i<n;i++) _cellSpursJobQueuePort2CopyPushJobBody(0x57000080,job,jh[1],0,10+i%6,1); cellSpursJobQueuePort2Sync(0x57000080,0);
        timespec_get(&b,TIME_UTC); double us=(b.tv_sec-a.tv_sec)*1e6+(b.tv_nsec-a.tv_nsec)/1e3; printf("lanes: %d jobs %.0f us, %.1f us/job\n",n,us,us/n); }
      goto cmp; } }
  { const char* e=getenv("RIG_WATCH"); if(e) g_wa=strtoul(e,0,16); e=getenv("RIG_TRACE"); if(e) g_tf=fopen(e,"wb"); if(g_wa||g_tf) g_spu_interp_hook=hook; }
  int lid=0; extern spu_lifted_entry_fn spurs_jq_find_lifted(uint32_t,int*); extern __thread uint32_t g_spurs_job_base;
  spu_lifted_entry_fn lf = getenv("RIG_LIFTED") ? spurs_jq_find_lifted((uint32_t)(be32(vm_base+job+4)&~1u),&lid) : 0;
  printf("mode %s\n", lf ? "lifted" : "interp");
  spu_run_spurs_job(lf?lf:entry,lf?lid:0x7A00,job,jh[1]); if(g_tf) fclose(g_tf); onexit_dump();
cmp:;
  int k=0; for (uint32_t o=0;o<0x5000000&&k<60;o+=16) if (memcmp(snap+o,vm_base+0x40000000+o,16)) { printf("chg %08X:",0x40000000+o); for (int i=0;i<16;i+=4) printf(" %08X",be32(vm_base+0x40000000+o+i)); puts(""); k++; }
  k=0; for (uint32_t o=0;o<0x560000&&k<20;o+=16) if (memcmp(snd+o,vm_base+0xCE0000+o,16)) { printf("chg %08X\n",0xCE0000+o); k++; }
  fflush(stdout); return 0;
}
