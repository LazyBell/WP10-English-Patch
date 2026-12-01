/* WP10 1.0.4 word-wrap add-on (test build).
   Sits in front of the English add-on: rename the current dinput8.dll to dinput8_addon.dll and put this file in as dinput8.dll.
   The game breaks long dialogue lines where the box ends, even inside an English word ("che / ck").
   This moves that break back to the last space on the line. Nothing else changes; line count stays the same in almost all cases. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef void* HANDLE; typedef int BOOL; typedef unsigned long DWORD;
#define WINAPI __stdcall
__declspec(dllimport) HANDLE WINAPI GetModuleHandleA(const char*);
__declspec(dllimport) DWORD WINAPI GetModuleFileNameA(HANDLE,char*,DWORD);
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) BOOL WINAPI VirtualProtect(void*,u64,DWORD,DWORD*);
__declspec(dllimport) BOOL WINAPI FlushInstructionCache(HANDLE,const void*,u64);
__declspec(dllimport) void* WINAPI VirtualAlloc(void*,u64,DWORD,DWORD);
__declspec(dllimport) HANDLE WINAPI CreateThread(void*,u64,DWORD (WINAPI*)(void*),void*,DWORD,DWORD*);
__declspec(dllimport) void WINAPI Sleep(DWORD);
__declspec(dllimport) HANDLE WINAPI LoadLibraryA(const char*);
__declspec(dllimport) void* WINAPI GetProcAddress(HANDLE,const char*);
__declspec(dllimport) u64 WINAPI VirtualQuery(const void*,void*,u64);

static HANDLE self, next_; static char dir[520]; static u32 dirlen;
static u32 slen(const char*s){u32 n=0;while(s[n])n++;return n;}
static void path(char*out,const char*name){u32 i;for(i=0;i<dirlen;i++)out[i]=dir[i];u32 j=0;while(name[j]){out[i++]=name[j++];}out[i]=0;}
static void lg(const char*s){ char fn[600]; path(fn,"WP10_EN_wordwrap.log"); HANDLE h=CreateFileA(fn,4,1,0,4,0x80,0); if(h==(HANDLE)-1) return;
  DWORD w; WriteFile(h,s,slen(s),&w,0); CloseHandle(h); }

/* ---- the break fix ---- */
static int wordch(u8 c){ return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='\''||c=='-'||c=='.'||c==','||c=='!'||c=='?'||c==':'||c==';'||c=='"'||c==')'||c=='%'; }
static volatile u32 nfix;
/* p = paragraph text, off[i] = byte offset of character i, start = first character of this line,
   end = first character of the next line (game's choice), total = characters in the paragraph */
__attribute__((used)) int ww_adjust(const u8*p,const short*off,int start,int end,int total){
  if(end<=start+1||end>=total) return end;
  u8 a=p[off[end-1]], b=p[off[end]];
  if(a>=0x80||b>=0x80||!wordch(a)||!wordch(b)) return end;    /* not inside an English word */
  for(int j=end-1;j>start;j--){ u8 c=p[off[j]]; if(c>=0x80) return end; if(c==' '){ nfix++; return j+1; } }
  return end;                                                  /* one word longer than the line: leave it */
}
/* trampoline at game+0x895d43 (mov r13,[rsp+0x58]); live: esi=end, ecx=total, [rsp+0x4c]=start, [rsp+0x78]=paragraph, rbp+0x80=offsets */
extern void ww_tramp(void); extern u64 ww_ret;
__asm__(".globl ww_tramp\nww_tramp:\n"
  " push %rax\n push %rcx\n push %rdx\n push %r8\n push %r9\n push %r10\n push %r11\n"   /* 0x38 */
  " sub $0x98,%rsp\n"                 /* total 0xd0 */
  " movdqu %xmm0,0x30(%rsp)\n movdqu %xmm1,0x40(%rsp)\n movdqu %xmm2,0x50(%rsp)\n"
  " movdqu %xmm3,0x60(%rsp)\n movdqu %xmm4,0x70(%rsp)\n movdqu %xmm5,0x80(%rsp)\n"
  " mov %ecx,0x20(%rsp)\n"            /* 5th arg: total */
  " mov 0x148(%rsp),%rcx\n"           /* paragraph = game [rsp+0x78] */
  " lea 0x80(%rbp),%rdx\n"            /* char offset table */
  " mov 0x11c(%rsp),%r8d\n"           /* line start = game [rsp+0x4c] */
  " mov %esi,%r9d\n"                  /* game's break */
  " call ww_adjust\n"
  " mov %eax,%esi\n"
  " movdqu 0x30(%rsp),%xmm0\n movdqu 0x40(%rsp),%xmm1\n movdqu 0x50(%rsp),%xmm2\n"
  " movdqu 0x60(%rsp),%xmm3\n movdqu 0x70(%rsp),%xmm4\n movdqu 0x80(%rsp),%xmm5\n"
  " add $0x98,%rsp\n"
  " pop %r11\n pop %r10\n pop %r9\n pop %r8\n pop %rdx\n pop %rcx\n pop %rax\n"
  " mov 0x58(%rsp),%r13\n"            /* the instruction we replaced */
  " jmp *ww_ret(%rip)\n"
  ".globl ww_ret\n.data\nww_ret: .quad 0\n.text\n");

static const u8 SITE[]={0x4c,0x8b,0x6c,0x24,0x58,0x3b,0xf1,0x41,0x0f,0xbf,0xc4,0x49,0x8b,0xd7,0x0f,0x47,0xf1};  /* 0x895d43.. */

__attribute__((used)) int ww_adjust2(const u8*buf,const short*off,int base,int end,int total){
  if(end<1||end>=total) return end;
  int oa=off[end-1]-base, ob=off[end]-base;
  if(oa<0||ob<=0||ob>=0x410) return end;
  u8 a=buf[oa], b=buf[ob];
  if(a>=0x80||b>=0x80||!wordch(a)||!wordch(b)) return end;
  for(int j=end-1; j>0 && off[j]>base; j--){ int o=off[j]-base; if(o>=0x410) return end; u8 c=buf[o]; if(c>=0x80) return end; if(c==' '){ nfix++; return j+1; } }
  return end;
}
extern void ww_tramp2(void); extern u64 ww_ret2;
__asm__(".globl ww_tramp2\nww_tramp2:\n"
  " push %rax\n push %rcx\n push %rdx\n push %r8\n push %r9\n push %r10\n push %r11\n"
  " sub $0x98,%rsp\n"
  " movdqu %xmm0,0x30(%rsp)\n movdqu %xmm1,0x40(%rsp)\n movdqu %xmm2,0x50(%rsp)\n"
  " movdqu %xmm3,0x60(%rsp)\n movdqu %xmm4,0x70(%rsp)\n movdqu %xmm5,0x80(%rsp)\n"
  " mov %r12d,0x20(%rsp)\n"
  " lea 0x30(%rbp),%rcx\n lea 0x450(%rbp),%rdx\n mov %r13d,%r8d\n mov %r14d,%r9d\n"
  " call ww_adjust2\n mov %eax,%r14d\n"
  " movdqu 0x30(%rsp),%xmm0\n movdqu 0x40(%rsp),%xmm1\n movdqu 0x50(%rsp),%xmm2\n"
  " movdqu 0x60(%rsp),%xmm3\n movdqu 0x70(%rsp),%xmm4\n movdqu 0x80(%rsp),%xmm5\n"
  " add $0x98,%rsp\n"
  " pop %r11\n pop %r10\n pop %r9\n pop %r8\n pop %rdx\n pop %rcx\n pop %rax\n"
  " mov 0x40(%rsp),%r11\n"
  " jmp *ww_ret2(%rip)\n"
  ".data\nww_ret2: .quad 0\n.text\n");
static const u8 SITE2[]={0x4c,0x8b,0x5c,0x24,0x40,0x48,0x8d,0x55,0x30,0x45,0x3b,0xf4,0x41,0x8b,0xfe};
static int eq(const u8*a,const u8*b,u32 n){while(n--)if(*a++!=*b++)return 0;return 1;}
static u8*stubp; static u32 stubn;
static int hook(u8*site,void*tr,u64*ret){
  u8*st=stubp+stubn*16; stubn++;
  st[0]=0xff; st[1]=0x25; *(u32*)(st+2)=0; *(u64*)(st+6)=(u64)tr;
  *ret=(u64)(site+5);
  DWORD old; if(!VirtualProtect(site,5,0x40,&old)) return 0;
  u8 j[5]={0xe9}; *(int*)(j+1)=(int)(long long)(st-(site+5));
  for(int i=0;i<5;i++) site[i]=j[i];
  VirtualProtect(site,5,old,&old); FlushInstructionCache((HANDLE)-1,site,5); return 1; }
static DWORD WINAPI worker(void*x){
  u8*base=(u8*)GetModuleHandleA(0); u8*s1=base+0x895d43, *s2=base+0x88dae8;
  for(int t=0;t<600;t++){ if(eq(s1,SITE,sizeof SITE)&&eq(s2,SITE2,sizeof SITE2)) break; Sleep(100); }
  if(!eq(s1,SITE,sizeof SITE)||!eq(s2,SITE2,sizeof SITE2)){ lg("wordwrap: game code not found (only for game version 1.0.4) - off\r\n"); return 0; }
  for(u64 a=((u64)base-0x10000)&~0xffffull; a>(u64)base-0x70000000ull && !stubp; a-=0x10000) stubp=(u8*)VirtualAlloc((void*)a,0x1000,0x3000,0x40);
  if(!stubp){ lg("wordwrap: no memory near game - off\r\n"); return 0; }
  hook(s1,ww_tramp,&ww_ret); hook(s2,ww_tramp2,&ww_ret2);
  lg("wordwrap v2: on (2 boxes)\r\n"); return 0; }

typedef long (WINAPI*DI8C)(void*,DWORD,void*,void**,void*);
__declspec(dllexport) long WINAPI DirectInput8Create(void*hinst,DWORD ver,void*riid,void**out,void*outer){
  DI8C f=next_?(DI8C)GetProcAddress(next_,"DirectInput8Create"):0; if(!f) return 0x80004005; return f(hinst,ver,riid,out,outer); }
BOOL WINAPI DllMain(HANDLE inst,DWORD reason,void*r){
  if(reason==1){ self=inst; dirlen=GetModuleFileNameA(inst,dir,500); while(dirlen&&dir[dirlen-1]!='\\') dirlen--;
    char fn[600]; path(fn,"dinput8_addon.dll"); next_=LoadLibraryA(fn);
    if(!next_) lg("wordwrap: dinput8_addon.dll NOT FOUND (rename the old dinput8.dll to dinput8_addon.dll)\r\n");
    CreateThread(0,0,worker,0,0,0); }
  return 1; }
