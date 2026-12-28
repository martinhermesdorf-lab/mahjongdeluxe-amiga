/* SPDX-License-Identifier: GPL-3.0-or-later
 * Minimal LHA archiver for the Aminet package: -lh5- (or -lh0- if a file does not
 * shrink), level 0 headers as expected by LhA on the Amiga.
 * Build: gcc -O2 -o lh5pack tools/lh5pack.c
 * Usage: lh5pack OUT.lha FILE...   (relative names, stored as given) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#define WIN 8192
#define MAXM 256
#define NC 510
#define NP 14
#define NT 19
#define BLOCK 32768
typedef unsigned char u8;
typedef unsigned short u16;
static u8 *out; static size_t outn, outcap; static unsigned acc; static int nbits;
static void byte(int c){ if(outn==outcap){ outcap=outcap?outcap*2:65536; out=realloc(out,outcap); if(!out)exit(1);} out[outn++]=c; }
static void put(int n,unsigned v){ while(n--){ acc=acc<<1|(v>>n&1); if(++nbits==8){ byte(acc&255); nbits=0; acc=0; } } }

/* Code lengths of at most 16 bits; returns the number of used symbols. */
static int lengths(const unsigned *freq,int n,u8 *len){
  unsigned f[NC]; int i,used=0,last=0;
  memcpy(f,freq,n*sizeof *f); memset(len,0,n);
  for(i=0;i<n;i++) if(f[i]) used++,last=i;
  if(used<2){ if(used) len[last]=1; return used; }
  for(;;){
    unsigned w[2*NC]; int par[2*NC],live[NC],l=0,m=n,max=0;
    for(i=0;i<n;i++) if(f[i]){ w[i]=f[i]; live[l++]=i; }
    while(l>1){ int k,a=0,b;
      for(k=1;k<l;k++) if(w[live[k]]<w[live[a]]) a=k;
      i=live[a]; live[a]=live[--l];
      for(b=0,k=1;k<l;k++) if(w[live[k]]<w[live[b]]) b=k;
      w[m]=w[i]+w[live[b]]; par[i]=par[live[b]]=m; live[b]=m++; }
    for(i=0;i<n;i++) if(f[i]){ int d=0,k=i; while(k!=m-1){ k=par[k]; d++; } len[i]=d; if(d>max) max=d; }
    if(max<=16) return used;
    for(i=0;i<n;i++) if(f[i]) f[i]=f[i]/2+1;
  }
}
static void codes(const u8 *len,int n,u16 *code){ int l,i; unsigned c=0;
  for(l=1;l<=16;l++){ for(i=0;i<n;i++) if(len[i]==l) code[i]=c++; c<<=1; } }
static int single(const unsigned *f,int n){ int i; for(i=0;i<n;i++) if(f[i]) return i; return 0; }
static void put_ptlen(const u8 *len,int n,int bits,int special){ int i=0;
  while(n>0&&!len[n-1]) n--;
  put(bits,n);
  while(i<n){ int k=len[i++];
    if(k<=6) put(3,k); else put(k-3,(1u<<(k-3))-2);
    if(i==special){ while(i<6&&!len[i]) i++; put(2,(i-3)&3); } } }

static struct { u16 c,p; } tok[BLOCK]; static int ntok;
static int plog(unsigned p){ int c=0; while(p){ c++; p>>=1; } return c; }
static void flush_block(void){
  unsigned cf[NC]={0},pf[NP]={0},tf[NT]={0}; u8 cl[NC],pl[NP],tl[NT]; u16 cc[NC],pc[NP],tc[NT];
  struct { u8 s,b; u16 v; } r[NC]; int nr=0,i,n,used;
  if(!ntok) return;
  for(i=0;i<ntok;i++){ cf[tok[i].c]++; if(tok[i].c>255) pf[plog(tok[i].p)]++; }
  put(16,ntok);
  used=lengths(cf,NC,cl); codes(cl,NC,cc);
  if(used<2){ put(5,0); put(5,0); put(9,0); put(9,single(cf,NC)); }
  else {
    for(n=NC;!cl[n-1];) n--;
    for(i=0;i<n;){
      if(cl[i]){ r[nr].s=cl[i++]+2; r[nr].b=0; r[nr++].v=0; continue; }
      { int z=0; while(i<n&&!cl[i]) i++,z++;
        if(z<=2) while(z--){ r[nr].s=0; r[nr].b=0; r[nr++].v=0; }
        else if(z<=18){ r[nr].s=1; r[nr].b=4; r[nr++].v=z-3; }
        else if(z==19){ r[nr].s=0; r[nr].b=0; r[nr++].v=0; r[nr].s=1; r[nr].b=4; r[nr++].v=15; }
        else { r[nr].s=2; r[nr].b=9; r[nr++].v=z-20; } } }
    for(i=0;i<nr;i++) tf[r[i].s]++;
    if(lengths(tf,NT,tl)<2){ put(5,0); put(5,single(tf,NT)); memset(tl,0,NT); }
    else put_ptlen(tl,NT,5,3);
    codes(tl,NT,tc);
    put(9,n);
    for(i=0;i<nr;i++){ put(tl[r[i].s],tc[r[i].s]); put(r[i].b,r[i].v); }
  }
  if(used<2) memset(cl,0,NC);
  if(lengths(pf,NP,pl)<2){ put(4,0); put(4,single(pf,NP)); memset(pl,0,NP); }
  else put_ptlen(pl,NP,4,-1);
  codes(pl,NP,pc);
  for(i=0;i<ntok;i++){ int c=tok[i].c; put(cl[c],cc[c]);
    if(c>255){ unsigned p=tok[i].p; int k=plog(p); put(pl[k],pc[k]); if(k>1) put(k-1,p&((1u<<(k-1))-1)); } }
  ntok=0;
}
static int *prevp; static int headp[65536];
static unsigned hash(const u8 *p){ return ((p[0]<<8|p[1])*31u^p[2]*2917u)&65535; }
static int find(const u8 *d,int n,int i,int *dist){ int best=2,chain=512,j;
  int max=n-i<MAXM?n-i:MAXM;
  if(max<3) return 0;
  for(j=headp[hash(d+i)];j>=0&&i-j<WIN&&chain--;j=prevp[j]){ int l;
    if(d[j+best]!=d[i+best]) continue;
    for(l=0;l<max&&d[j+l]==d[i+l];l++);
    if(l>best){ best=l; *dist=i-j; if(l==max) break; } }
  return best>2?best:0; }
static void insert(const u8 *d,int n,int i){ if(i+2<n){ unsigned h=hash(d+i); prevp[i]=headp[h]; headp[h]=i; } }
static void emit(int c,int p){ tok[ntok].c=c; tok[ntok++].p=p; if(ntok==BLOCK) flush_block(); }
static void lh5(const u8 *d,int n){ int i,k;
  outn=0; acc=0; nbits=0; ntok=0; prevp=malloc((n+1)*sizeof *prevp); if(!prevp) exit(1);
  for(i=0;i<65536;i++) headp[i]=-1;
  for(i=0;i<n;){ int dist=0,d2=0,l=find(d,n,i,&dist);
    insert(d,n,i);
    if(l&&l<MAXM&&i+1<n&&find(d,n,i+1,&d2)>l) l=0;
    if(!l){ emit(d[i++],0); continue; }
    emit(l-3+256,dist-1);
    for(k=1;k<l;k++) insert(d,n,i+k);
    i+=l; }
  flush_block(); if(nbits) put(8-nbits,0);
  free(prevp); }
static unsigned crc16(const u8 *d,size_t n){ unsigned c=0; int k; while(n--){ c^=*d++; for(k=0;k<8;k++) c=c&1?c>>1^0xa001:c>>1; } return c; }
static void le(u8 *p,unsigned v,int n){ while(n--){ *p++=v; v>>=8; } }
int main(int argc,char **argv){ FILE *o; int a;
  if(argc<3||!(o=fopen(argv[1],"wb"))) return 2;
  for(a=2;a<argc;a++){ const char *name=argv[a]; struct stat s; struct tm *t; FILE *f=fopen(name,"rb");
    u8 h[300],*d; unsigned sum=0; int i,nl=strlen(name),stored; size_t n;
    if(!f||fstat(fileno(f),&s)||nl>200){ fprintf(stderr,"cannot add %s\n",name); return 1; }
    n=s.st_size; d=malloc(n+1); if(!d||fread(d,1,n,f)!=n) return 1;
    fclose(f); lh5(d,n); stored=outn>=n; t=gmtime(&s.st_mtime);
    memcpy(h+2,stored?"-lh0-":"-lh5-",5); le(h+7,stored?n:outn,4); le(h+11,n,4);
    le(h+15,(unsigned)(t->tm_year-80)<<25|(t->tm_mon+1)<<21|t->tm_mday<<16|t->tm_hour<<11|t->tm_min<<5|t->tm_sec/2,4);
    h[19]=0; h[20]=0; h[21]=nl; memcpy(h+22,name,nl); le(h+22+nl,crc16(d,n),2);
    h[0]=22+nl; for(i=2;i<24+nl;i++) sum+=h[i]; h[1]=sum;
    if(fwrite(h,1,24+nl,o)!=(size_t)24+nl||fwrite(stored?d:out,1,stored?n:outn,o)!=(stored?n:outn)) return 1;
    free(d); }
  putc(0,o); return fclose(o)!=0; }
