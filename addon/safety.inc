/* ---- memory safety net (both game versions) ----
   English text is longer than the Japanese the game was built for. A few places copy text or names into memory sized
   for the Japanese, spill a little past the end and corrupt the next block -> random crashes later (often at quit).
   This gives every small memory block a few spare bytes at the end, so a small spill lands in unused space.
   1) the game's own memory pools: the pool class's two allocate functions (vtable +0x28/+0x38) get size+PAD
   2) Windows heap (HeapAlloc/HeapReAlloc called by the game exe): size+PAD
   If a pool is ever too full for the padded size, it retries with the normal size (never fails where the game would not).
   Put an empty file WP10_nopad.txt in the game folder to switch this off. */
#define SN_PAD 48
#define SN_MAX 8192
/* The pool's allocate functions take more arguments than size (r9 and stack slots). Pass every one of them on unchanged -
   dropping them (old 3/4-argument wrappers) crashed Options > Licenses > libogg at exe+02442e78. */
typedef void* (*PA28)(void*,u64,u64,u64,u64,u64);
typedef void* (*PA38)(void*,u64,u64,u64,u64,u64);
static PA28 sn_a28; static PA38 sn_a38;
static u64 sn_rlo,sn_rhi;   /* the pool's own grow/realloc function: blocks it asks for are not padded (padding them crashed Options > Licenses > libogg) */
static void* sn_w28(void*t,u64 sz,u64 a,u64 b,u64 c,u64 d){ u64 ra=(u64)__builtin_return_address(0); if(sz&&sz<=SN_MAX&&!(ra>=sn_rlo&&ra<sn_rhi)){ void*r=sn_a28(t,sz+SN_PAD,a,b,c,d); if(r) return r; } return sn_a28(t,sz,a,b,c,d); }
static void* sn_w38(void*t,u64 sz,u64 a,u64 b,u64 c,u64 d){ u64 ra=(u64)__builtin_return_address(0); if(sz&&sz<=SN_MAX&&!(ra>=sn_rlo&&ra<sn_rhi)){ void*r=sn_a38(t,sz+SN_PAD,a,b,c,d); if(r) return r; } return sn_a38(t,sz,a,b,c,d); }
typedef void* (WINAPI*HA)(HANDLE,DWORD,u64); typedef void* (WINAPI*HRA)(HANDLE,DWORD,void*,u64);
static HA sn_ha; static HRA sn_hra;
static void* WINAPI sn_heapalloc(HANDLE h,DWORD f,u64 sz){ if(sz<=SN_MAX){ void*r=sn_ha(h,f&~4u,sz+SN_PAD); if(r) return r; } return sn_ha(h,f,sz); }
static void* WINAPI sn_heaprealloc(HANDLE h,DWORD f,void*p,u64 sz){ if(sz<=SN_MAX){ void*r=sn_hra(h,f&~4u,p,sz+SN_PAD); if(r) return r; } return sn_hra(h,f,p,sz); }

/* Race result payouts: the game prints the return on a 100-yen ticket ("310" + a separate "円" piece).
   Show it as a dividend per $1 instead (Aussie TAB style): 310 -> "$3.10", and the "円" piece becomes empty.
   Two places (one per payout table half), same code both versions: imul eax,[rax+0x1c],0xa ; mov r8d,eax ;
   lea rdx,"%d" ; lea rcx,buf ; call sprintf ... ; lea r8,"円". */
__attribute__((used)) int pay_fmt(char*b,const char*f,int n){
  (void)f; unsigned u=n<0?0u:(unsigned)n, d=u/100u, c=u%100u; char t[12]; int k=0, j=0;
  do{ t[k++]=(char)('0'+d%10u); d/=10u; }while(d&&k<11);
  b[j++]='$'; while(k) b[j++]=t[--k]; b[j++]='.'; b[j++]=(char)('0'+c/10u); b[j++]=(char)('0'+c%10u); b[j]=0; return j;
}
/* UI text line breaks (comment bubbles, Koei Sports articles and other auto-wrapped UI text).
   The UI engine is set up once with Japanese line-break rules: two lists of characters that may not start / end a line.
   Mode 2 (default): add English letters, digits and closing punctuation to the "may not start a line" list, so the
   engine can no longer break inside a word and breaks at the spaces instead.
   Mode 1: switch the Japanese rules off. Mode 0: leave the game alone.
   Mode is the first digit in WP10_linebreak.txt (game folder), default 2. */
static char lb_list[256];
static int lb_mode(void){ char fn[600]; path(fn,"WP10_linebreak.txt"); HANDLE h=CreateFileA(fn,0x80000000,1,0,3,0x80,0); if(h==(HANDLE)-1) return 2;
  char c=0; DWORD r=0; ReadFile(h,&c,1,&r,0); CloseHandle(h); return (r&&c>='0'&&c<='2')?c-'0':2; }
static void linebreak(u8*tx,u32 txs,u8*blk){
  static const u8 sig[]={0x88,0x9d,0x21,0x01,0x00,0x00,0x88,0x9d,0x22,0x01,0x00,0x00,0x88,0x9d,0x25,0x01,0x00,0x00};
  int m=lb_mode(); if(!m){ lg("line breaks: game default\r\n"); return; }
  u8*fs=0; for(u8*p=tx;p+32<tx+txs;p++) if(p[0]==0x88&&eq(p,sig,18)){ fs=p-0x58; break; }
  if(!fs||fs[0]!=0x40||fs[1]!=0x53){ lg("line breaks: code not found (skipped)\r\n"); return; }
  DWORD old;
  if(m==1){ u8*site=0; for(u8*p=tx;p+16<tx+txs;p++) if(p[0]==0xb9&&p[1]==1&&p[2]==0&&p[3]==0&&p[4]==0&&p[5]==0xe8&&p+10+*(int*)(p+6)==fs){ site=p; break; }
    if(!site){ lg("line breaks: call not found (skipped)\r\n"); return; }
    VirtualProtect(site+1,1,0x40,&old); site[1]=0; VirtualProtect(site+1,1,old,&old); lg("line breaks: Japanese rules off\r\n"); return; }
  u8*ld=fs+0xb7; if(ld[0]!=0x48||ld[1]!=0x8d||ld[2]!=0x15){ lg("line breaks: list not found (skipped)\r\n"); return; }
  const u8*org=ld+7+*(int*)(ld+3); int n=0; while(org[n]&&n<120){ lb_list[n]=(char)org[n]; n++; }
  static const char add[]="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,!?;:)]}'\"%-";   /* not space: with space in the list a long text had nowhere to break and showed blank (detective bubbles, AMD licence page) */
  for(int i=0;add[i]&&n<250;i++) lb_list[n++]=add[i]; lb_list[n]=0;
  u8*to=(u8*)lb_list; if(blk){ cpy(blk+0x100,(u8*)lb_list,n+1); to=blk+0x100; }
  long long d=(long long)to-(long long)(ld+7); if(d<-0x7fffffffLL||d>0x7fffffffLL){ lg("line breaks: list too far (skipped)\r\n"); return; }
  VirtualProtect(ld+3,4,0x40,&old); *(int*)(ld+3)=(int)d; VirtualProtect(ld+3,4,old,&old);
  FlushInstructionCache((HANDLE)-1,ld,7); lg("line breaks: English words kept together\r\n");
}

static void payouts(u8*tx,u32 txs){
  static const u8 pat[]={0x6b,0x40,0x1c,0x0a,0x44,0x8b,0xc0,0x48,0x8d,0x15}; u8*hit[4]; int n=0;
  for(u8*p=tx;p+64<tx+txs&&n<4;p++) if(p[0]==0x6b&&eq(p,pat,10)&&p[14]==0x48&&p[15]==0x8d&&p[16]==0x0d&&p[21]==0xe8&&p[50]==0x4c&&p[51]==0x8d&&p[52]==0x05) hit[n++]=p;
  if(n!=2){ lg("payouts: code not found (skipped)\r\n"); linebreak(tx,txs,0); return; }
  u8*blk=0; for(u64 a=((u64)base&~0xffffull)-0x20000; a>(u64)base-0x70000000ull; a-=0x10000){ blk=VirtualAlloc((void*)a,0x1000,0x3000,0x40); if(blk)break; }
  if(!blk){ lg("payouts: no memory near the game (skipped)\r\n"); linebreak(tx,txs,0); return; }
  blk[0]=0x48; blk[1]=0xb8; *(u64*)(blk+2)=(u64)(void*)pay_fmt; blk[10]=0xff; blk[11]=0xe0;
  for(int i=0;i<2;i++){ u8*c=hit[i]+21; long long d=(long long)blk-(long long)(c+5); if(d<-0x7fffffffLL||d>0x7fffffffLL) continue;
    DWORD old; VirtualProtect(c,5,0x40,&old); *(int*)(c+1)=(int)d; VirtualProtect(c,5,old,&old);
    u8*yen=hit[i]+57+*(int*)(hit[i]+53);
    if(yen[0]==0x89&&yen[1]==0x7e&&yen[2]==0){ VirtualProtect(yen,2,0x40,&old); yen[0]=0; VirtualProtect(yen,2,old,&old); } }
  FlushInstructionCache((HANDLE)-1,tx,txs); lg("payouts: $ dividends\r\n");
  linebreak(tx,txs,blk);
}

/* Racing History pages (museum): the page text is wrapped into a fixed table of 30 lines (0x721 bytes each,
   line count right after it at +0xe034) with no limit check. English needs more lines than the Japanese, so a
   long page wrote line 31 over the count itself and the next copy went to a wild address (crash inside Racing
   Historia, 2026-12-01). Every place that raises the line count now stops at 30 (extra lines are dropped). */
static void hist_lines(u8*tx,u32 txs){
  static const u8 pinc[]={0x41,0xff,0x85,0x34,0xe0,0x00,0x00}, pmov[]={0x41,0x89,0x85,0x34,0xe0,0x00,0x00};
  u8*hi[4],*hm[4]; int ni=0,nm=0;
  for(u8*p=tx;p+8<tx+txs;p++){ if(p[0]!=0x41) continue;
    if(eq(p,pinc,7)){ if(ni<4) hi[ni]=p; ni++; } else if(eq(p,pmov,7)){ if(nm<4) hm[nm]=p; nm++; } }
  if(ni!=2||(nm!=0&&nm!=2)){ lg("history lines: code not found (skipped)\r\n"); payouts(tx,txs); return; }
  u8*blk=0; for(u64 a=((u64)base&~0xffffull)-0x10000; a>(u64)base-0x70000000ull; a-=0x10000){ blk=VirtualAlloc((void*)a,0x1000,0x3000,0x40); if(blk)break; }
  if(!blk){ lg("history lines: no memory near the game (skipped)\r\n"); payouts(tx,txs); return; }
  static const u8 sinc[]={0x41,0x81,0xbd,0x34,0xe0,0x00,0x00,0x1e,0x00,0x00,0x00, 0x73,0x07, 0x41,0xff,0x85,0x34,0xe0,0x00,0x00, 0xc3};
  static const u8 smov[]={0x83,0xf8,0x1e, 0x76,0x05, 0xb8,0x1e,0x00,0x00,0x00, 0x41,0x89,0x85,0x34,0xe0,0x00,0x00, 0xc3};
  cpy(blk,sinc,sizeof(sinc)); cpy(blk+32,smov,sizeof(smov));
  for(int k=0;k<ni+nm;k++){ u8*p=k<ni?hi[k]:hm[k-ni]; u8*st=k<ni?blk:blk+32;
    long long d=(long long)st-(long long)(p+5); if(d<-0x7fffffffLL||d>0x7fffffffLL) continue;
    DWORD old; VirtualProtect(p,7,0x40,&old); p[5]=0x66; p[6]=0x90; *(int*)(p+1)=(int)d; *(volatile u8*)p=0xe8; VirtualProtect(p,7,old,&old); }
  /* 1.0.4 also stops each page at 456 characters (lea eax,[rsi+0x1c8]) - fine for Japanese, but only ~11 English
     lines of a ~15-line page. Raise it to 768: the game's own fit test (it measures the text) still decides. */
  { static const u8 pch[]={0x8d,0x86,0xc8,0x01,0x00,0x00}; u8*hit=0; int nh=0;
    for(u8*p=tx;p+8<tx+txs;p++) if(p[0]==0x8d&&eq(p,pch,6)){ hit=p; nh++; }
    if(nh==1){ DWORD old; VirtualProtect(hit+2,4,0x40,&old); *(u32*)(hit+2)=0x300; VirtualProtect(hit+2,4,old,&old); lg("history pages: 768 chars\r\n"); } }
  FlushInstructionCache((HANDLE)-1,tx,txs); lg("history lines: capped at 30 ("); lgh(ni+nm,2); lg(" places)\r\n");
  payouts(tx,txs);
}

/* WMM text bank slots: the game reads each message bank into one of 10 buffers of 0x40000 bytes.
   The English jockey/trainer bank (13) is bigger than that -> it was written past the end every time it loaded.
   Make those buffers 0x50000. Runs before anything else so the buffers are created with the new size. */
static void bank_slots(void){
  u32 pe=*(u32*)(base+0x3c); u16 ns=*(u16*)(base+pe+6); u8*sh=base+pe+24+*(u16*)(base+pe+20); u8*tx=0; u32 txs=0;
  for(u16 i=0;i<ns;i++){ u8*s=sh+i*40; if(eq(s,(const u8*)".text",6)){tx=base+*(u32*)(s+12);txs=*(u32*)(s+8);} }
  static const u8 pat[]={0xb9,0x00,0x00,0x04,0x00,0x44,0x8d,0x42,0x41,0xe8};
  u8*hit[4]; int n=0; DWORD t0=GetTickCount();
  while(1){ n=0; if(tx) for(u8*p=tx;p+16<tx+txs&&n<4;p++) if(p[0]==0xb9&&eq(p,pat,10)) hit[n++]=p;
    if(n==2||GetTickCount()-t0>120000) break; Sleep(20); }   /* that code is unpacked a little later: keep looking */
  if(n!=2){ lg("bank slots: code not found (skipped)\r\n"); hist_lines(tx,txs); return; }
  for(int i=0;i<2;i++){ DWORD old; if(VirtualProtect(hit[i]+1,4,0x40,&old)){ *(u32*)(hit[i]+1)=0x50000; VirtualProtect(hit[i]+1,4,old,&old); } }
  FlushInstructionCache((HANDLE)-1,tx,txs); lg("bank slots: 0x50000\r\n");
  hist_lines(tx,txs);
}

/* ---- main dialogue box: keep English words together ----
   The typing routine asks one function "does this character still fit on the line?" (x limit 880 px, 80 chars).
   When a word runs past the edge the game moves only the rest of that word to the next line ("it / s").
   Replacement: same answer as the game, plus at the FIRST letter of a word it measures the whole word
   (DejaVu-based width table, +6%) and starts a new line there if the word would not fit.
   r14 in the caller points just past the current character, r15 is the message window (x at +0x2cb8, chars at +0x2cb0).
   Off with an empty file WP10_nowrap.txt in the game folder. */
static const u16 wwm_tbl[95]={835,1053,1208,2201,1671,2496,2049,722,1025,1025,1313,2201,835,948,835,885,1671,1671,1671,1671,1671,1671,1671,1671,1671,1671,885,885,2201,2201,2201,1394,2627,1797,1802,1834,2023,1660,1511,2035,1975,775,775,1723,1464,2266,1965,2068,1584,2068,1825,1668,1604,1923,1797,2597,1799,1604,1799,1025,885,1025,2201,1313,1313,1610,1668,1444,1668,1616,925,1668,1665,730,730,1521,730,2559,1665,1607,1668,1668,1080,1368,1030,1665,1555,2148,1555,1555,1379,1671,885,1671,2201};
typedef int(*WWQ)(u32);
static WWQ wwm_qa,wwm_qb; static volatile u32 wwm_n;
static int wwm_wc(u8 c){ return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='\''||c=='-'||c=='.'||c==','||c=='!'||c=='?'||c==':'||c==';'||c=='"'||c==')'||c=='%'; }
__attribute__((used)) int wwm_fit(int newx,u32 ch,const u8*next,u8*win){
  ch&=0xffff; int lim=0x370;
  if(wwm_qa(ch)) lim=0x386; else if(wwm_qb(ch)) lim=0x318;
  if(newx>lim) return 1;
  if(ch<0x21||ch>0x7e||!next||!win) return 0;
  u8 c=(u8)ch; if(!wwm_wc(c)||next[-1]!=c) return 0;
  u32 xb=*(u32*)(win+0x2cb8); if(xb>=0x80000000u||xb<=0x3f800000u) return 0;            /* line start: nothing to move */
  u8 pv=next[-2]; if(pv<0x80&&wwm_wc(pv)) return 0;                     /* not the first letter of a word */
  u32 w=0; int j=0; while(j<60){ u8 d=next[j]; if(d<0x21||d>0x7e||!wwm_wc(d)) break; w+=wwm_tbl[d-0x20]; j++; }
  if(j==0) return 0;
  if(newx+(int)((w*106u)/10000u)>0x370){ wwm_n++; return 1; }
  int cnt=*(int*)(win+0x2cb0); if(cnt>0&&cnt+1+j>=0x50){ wwm_n++; return 1; }
  return 0; }
extern void wwm_stub(void);
__asm__(".globl wwm_stub\nwwm_stub:\n mov %r14,%r8\n mov %r15,%r9\n jmp wwm_fit\n");
static void wwmain(void){
  char fn[600]; path(fn,"WP10_nowrap.txt"); HANDLE hh=CreateFileA(fn,0x80000000,1,0,3,0x80,0); if(hh!=(HANDLE)-1){ CloseHandle(hh); lg("dialogue word wrap: OFF (WP10_nowrap.txt)\r\n"); return; }
  u32 pe=*(u32*)(base+0x3c); u16 ns=*(u16*)(base+pe+6); u8*sh=base+pe+24+*(u16*)(base+pe+20); u8*tx=0; u32 txs=0;
  for(u16 i=0;i<ns;i++){ u8*s=sh+i*40; if(eq(s,(const u8*)".text",6)){tx=base+*(u32*)(s+12);txs=*(u32*)(s+8);} }
  /* caller: cvttss2si ecx,xmm0 ; call fit ; test eax,eax ; jne +10 ; mov eax,[r15+2cb0] ; cmp eax,50 */
  static const u8 cp1[]={0xf3,0x0f,0x2c,0xc8,0xe8}; static const u8 cp2[]={0x85,0xc0,0x75,0x10,0x41,0x8b,0x87,0xb0,0x2c,0x00,0x00,0x83,0xf8,0x50};
  static const u8 fs[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x8b,0xf1,0x0f,0xb7,0xfa,0x0f,0xb7,0xca,0xbb,0x70,0x03,0x00,0x00,0xe8};
  u8*f=0; int n=0; DWORD t0=GetTickCount();
  while(1){ n=0; if(tx) for(u8*p=tx;p+40<tx+txs;p++) if(p[0]==0xf3&&eq(p,cp1,5)&&eq(p+9,cp2,14)){ u8*t=p+9+*(int*)(p+5); if(t>=tx&&t+0x40<tx+txs&&eq(t,fs,29)){ f=t; n++; } }
    if(n>=1||GetTickCount()-t0>120000) break; Sleep(50); }
  if(n!=1){ lg("dialogue word wrap: code not found (skipped)\r\n"); return; }
  /* the two character-class helpers the original calls */
  if(f[0x2f]!=0xe8){ lg("dialogue word wrap: helper not found (skipped)\r\n"); return; }
  wwm_qa=(WWQ)(f+0x21+*(int*)(f+0x1d)); wwm_qb=(WWQ)(f+0x34+*(int*)(f+0x30));
  DWORD old; if(!VirtualProtect(f,14,0x40,&old)){ lg("dialogue word wrap: protect failed\r\n"); return; }
  u64 a=(u64)wwm_stub; f[0]=0xff; f[1]=0x25; *(u32*)(f+2)=0; for(int i=0;i<8;i++) f[6+i]=(u8)(a>>(8*i));
  VirtualProtect(f,14,old,&old); FlushInstructionCache((HANDLE)-1,f,14);
  lg("dialogue word wrap: on\r\n"); }

#ifdef DUMPKEY
/* ONE-OFF snapshot build: press F10 in game -> WP10_memdump_N.bin in the game folder
   ([u64 addr][u64 size][bytes] for every writable committed region, private + exe data). Two beeps when done. */
__declspec(dllimport) BOOL WINAPI Beep(DWORD,DWORD);
static DWORD WINAPI dumpkey_t(void*x){ int n=0;
  while(1){ Sleep(100); if(!(GetAsyncKeyState(0x79)&0x8000)) continue;
    char nm[40]="WP10_memdump_0.bin"; nm[13]='0'+(n%10); char fn[600]; path(fn,nm); n++;
    HANDLE h=CreateFileA(fn,0x40000000,0,0,2,0x80,0); if(h==(HANDLE)-1) continue; Beep(800,150);
    u64 tot=0; for(u8*a=(u8*)0x10000; (u64)a<0x7fffffff0000ull; ){ u8 mbi[48]; if(!VirtualQuery(a,mbi,48)) break;
      u8*b=*(u8**)mbi; u64 sz=*(u64*)(mbi+24); u32 st=*(u32*)(mbi+32), pr=*(u32*)(mbi+36), ty=*(u32*)(mbi+40);
      if(st==0x1000 && (pr==0x04||pr==0x40||pr==0x08||pr==0x80) && (ty==0x20000||ty==0x1000000) && sz<0x40000000ull){
        u64 hd[2]={(u64)b,sz}; DWORD w; WriteFile(h,hd,16,&w,0); u64 off=0; while(off<sz){ DWORD c=(DWORD)((sz-off)>0x1000000?0x1000000:(sz-off)); WriteFile(h,b+off,c,&w,0); off+=c; } tot+=sz; }
      a=b+sz; if(!sz) break; }
    CloseHandle(h); lg("memdump written: "); lg(nm); lg("\r\n"); Beep(1200,150); Sleep(100); Beep(1200,150);
    while(GetAsyncKeyState(0x79)&0x8000) Sleep(50); }
  return 0; }
#endif
static void auction_init(void); static void recname_init(void);
static DWORD WINAPI bank_slots_t(void*x){
#ifdef DUMPKEY
  CreateThread(0,0,dumpkey_t,0,0,0); lg("memdump: press F10\r\n");
#endif
  bank_slots(); wwmain(); auction_init(); recname_init(); return 0; }
static int sn_rd(const void*p){ u8 mbi[48]; if(!VirtualQuery(p,mbi,48)) return 0; u32 st=*(u32*)(mbi+32), pr=*(u32*)(mbi+36); return st==0x1000 && (pr&0xee) && !(pr&0x101); }
static void safety_net(void){
  char fn[600]; path(fn,"WP10_nopad.txt"); HANDLE hh=CreateFileA(fn,0x80000000,1,0,3,0x80,0); if(hh!=(HANDLE)-1){ CloseHandle(hh); lg("memory safety net: OFF (WP10_nopad.txt)\r\n"); return; }
  u32 pe=*(u32*)(base+0x3c); u16 ns=*(u16*)(base+pe+6); u8*sh=base+pe+24+*(u16*)(base+pe+20);
  u8*tx=0,*rd=0; u32 txs=0,rds=0;
  for(u16 i=0;i<ns;i++){ u8*s=sh+i*40; if(eq(s,(const u8*)".text",6)){tx=base+*(u32*)(s+12);txs=*(u32*)(s+8);} if(eq(s,(const u8*)".rdata",7)){rd=base+*(u32*)(s+12);rds=*(u32*)(s+8);} }
  /* 1) pool class: find its free function by its code, then the vtable that points at it */
  static const u8 fsig[]={0x48,0x83,0xec,0x08,0x4c,0x8b,0xc9,0x48,0x85,0xd2,0x0f,0x84};
  static const u8 fsig2[]={0x48,0x83,0x79,0x20,0x00,0x0f,0x84};
  u8*fr=0; int nf=0;
  for(int tr=0;tr<20&&nf!=1;tr++){ if(tr) Sleep(250); nf=0; if(tx) for(u8*p=tx;p+40<tx+txs;p++) if(p[0]==0x48&&eq(p,fsig,12)&&eq(p+16,fsig2,7)){ fr=p; nf++; } }
  int okp=0;
  if(nf==1&&rd){ u64 want=(u64)fr; int nv=0; u64*vt=0;
    for(u64*q=(u64*)rd;(u8*)(q+1)<=rd+rds;q++) if(*q==want){ vt=q-11; nv++; }
    if(nv==1 && vt[5]>(u64)tx && vt[5]<(u64)(tx+txs) && vt[7]>(u64)tx && vt[7]<(u64)(tx+txs)){
      DWORD old; if(VirtualProtect(vt,0x60,0x04,&old)){ sn_rlo=vt[9]; sn_rhi=vt[9]+0x160; sn_a28=(PA28)vt[5]; sn_a38=(PA38)vt[7]; vt[5]=(u64)sn_w28; vt[7]=(u64)sn_w38; VirtualProtect(vt,0x60,old,&old); okp=1; } } }
  lg(okp?"memory safety net: game pools padded\r\n":"memory safety net: game pool not found (skipped)\r\n");
  /* 2) Windows heap calls from the exe */
  u32 imp=*(u32*)(base+pe+0x90); int okh=0;
  for(u8*d=base+imp; *(u32*)(d+12); d+=20){ const char*dll=(const char*)(base+*(u32*)(d+12));
    if((dll[0]|32)!='k'||(dll[1]|32)!='e') continue;
    u64*ilt=(u64*)(base+(*(u32*)d?*(u32*)d:*(u32*)(d+16))); u64*iat=(u64*)(base+*(u32*)(d+16));
    for(int i=0;ilt[i];i++){ if(ilt[i]>>63) continue; const char*nm=(const char*)(base+(u32)ilt[i]+2);
      int a=eq((const u8*)nm,(const u8*)"HeapAlloc",10), r=eq((const u8*)nm,(const u8*)"HeapReAlloc",12);
      if(a||r){ DWORD old; if(VirtualProtect(&iat[i],8,0x04,&old)){ if(a){ sn_ha=(HA)iat[i]; iat[i]=(u64)sn_heapalloc; } else { sn_hra=(HRA)iat[i]; iat[i]=(u64)sn_heaprealloc; } VirtualProtect(&iat[i],8,old,&old); okh++; } } } }
  lg(okh==2?"memory safety net: heap padded\r\n":"memory safety net: heap hooks incomplete\r\n");
}
/* crash log extra: show readable text around each register, so a log says WHICH text/name overflowed */
static void sn_dumpregs(HANDLE h,u8*cx){
  static const char*rn[16]={"rax","rcx","rdx","rbx","rsp","rbp","rsi","rdi","r8","r9","r10","r11","r12","r13","r14","r15"};
  for(int i=0;i<16;i++){ if(i==4) continue; u64 v=*(u64*)(cx+0x78+8*i);
    /* register itself holding text (like the overwritten pointer) */
    int txt=1; for(int b=0;b<6;b++){ u8 c=(u8)(v>>(8*b)); if(c<0x20||c>0x7e) { txt=0; break; } }
    if(txt){ char s[10]; int n=0; for(int b=0;b<8;b++){ u8 c=(u8)(v>>(8*b)); if(!c) break; s[n++]=(c>=0x20&&c<0x7f)?c:'.'; } s[n]=0; cw(h,"\r\n ");cw(h,rn[i]);cw(h," is text: \"");cw(h,s);cw(h,"\""); continue; }
    if(v<0x10000||!sn_rd((void*)(v-32))||!sn_rd((void*)(v+64))) continue;
    u8*p=(u8*)v; char s[100]; int n=0, pr=0;
    for(int b=-32;b<64;b++){ u8 c=p[b]; if(c>=0x20&&c<0x7f){ s[n++]=c; pr++; } else s[n++]=(c==0x0a)?'/':'.'; }
    s[n]=0; if(pr<12) continue;
    cw(h,"\r\n ");cw(h,rn[i]);cw(h," -32..+64: ");cw(h,s); }
}
