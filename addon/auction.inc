/* ---- auction: the big price display shows dollars ----
   Two functions draw an amount (in units of 10,000 yen) into text slots as  [億 number][億][万 number][万円]
   (1.0.4 0x7821b0 = one display, slots 2-5; 0x782d50 = bid panel: slots 2-5 of obj+0x1c0 and 3-6 of obj).
   After the game fills them, put the whole amount in dollars in the number slot that small prices use and blank the rest. */
typedef void (*SLOTF)(void*,int,const char*);
typedef void (*AUC1)(void*,u32); typedef void (*AUC2)(void*,u32,u32,u32);
static SLOTF auc_set; static AUC1 auc_o1; static AUC2 auc_o2; static volatile u32 auc_n;
static void auc_fill(void*obj,int first,u32 man){
  char o[48]; int L=usd((i64)man*10000,0,o,10); o[L]=0;
  auc_set(obj,first,""); auc_set(obj,first+1,""); auc_set(obj,first+2,o); auc_set(obj,first+3,""); auc_n++; }
static void auc_h1(void*obj,u32 man){ auc_o1(obj,man); auc_fill(obj,2,man); }
static void auc_h2(u8*obj,u32 id,u32 man,u32 w){ auc_o2(obj,id,man,w); auc_fill(obj+0x1c0,2,man); auc_fill(obj,3,man); }

/* bidder list etc.: names typed with full-width letters ("Ａｔｏｍｉｃ") show letter-spaced.
   The list builds each name with the CRT sprintf("%s", name) (first copy: 1.0.4 0x2a130, 1.0.1.1 0x2a020); fold the result to half-width. */
typedef int (*SPRF)(char*,const char*,u64,u64,u64,u64,u64,u64);
static SPRF auc_osp;
static void fwonly(u8*s){ int has=0; for(u8*q=s;*q;q++){ if(q[0]==0x82&&q[1]>=0x60&&q[1]<=0x9a){has=1;break;} if(q[0]>=0x80&&q[1]) q++; } if(!has) return;
  u8*d=s; while(*s){ u8 c=s[0];
    if((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc)){ u8 t=s[1]; if(!t){ *d++=c; s++; break; } u8 r=0;
      if(c==0x82){ if(t>=0x60&&t<=0x79) r='A'+(t-0x60); else if(t>=0x81&&t<=0x9a) r='a'+(t-0x81); else if(t>=0x4f&&t<=0x58) r='0'+(t-0x4f); }
      else if(c==0x81){ if(t==0x40) r=' '; else if(t==0x44) r='.'; else if(t==0x66) r=0x27; else if(t==0x95) r='&'; else if(t==0x7c) r='-'; }
      if(r) *d++=r; else { *d++=c; *d++=t; } s+=2; }
    else *d++=*s++; }
  *d=0; }
static int auc_hsp(char*b,const char*f,u64 a1,u64 a2,u64 a3,u64 a4,u64 a5,u64 a6){
  int r=auc_osp(b,f,a1,a2,a3,a4,a5,a6); if(b&&f&&f[0]=='%'&&f[1]=='s'&&!f[2]) fwonly((u8*)b); return r; }
static void namefold_init(u8*tx,u32 txs){
  static const u8 sg[]={0x48,0x89,0x54,0x24,0x10,0x4c,0x89,0x44,0x24,0x18,0x4c,0x89,0x4c,0x24,0x20,0x53,0x56,0x57,0x48,0x83,0xec,0x30,0x48,0x8b,0xda,0x48,0x8d,0x74,0x24,0x60,0x48,0x8b,0xf9,0xe8};
  u8*f=0; for(u8*p=tx;p+64<tx+txs;p++) if(p[0]==0x48&&eq(p,sg,34)){ f=p; break; }   /* first copy */
  if(!f){ lg("list name fold: code not found (skipped)\r\n"); return; }
  auc_osp=(SPRF)tramp((u32)(f-base),15,auc_hsp); lg("list name fold: on\r\n"); }

/* DIAGNOSTIC (temporary, remove later): find the code that splits the narrow comment bubbles.
   Our padded bubble texts contain three spaces in a row; when such a text is put into a UI text slot,
   log the game's call chain once per distinct chain (max 24) to WP10_EN_long.log as "BUBBLE chain". */
typedef void* (*SETF3)(void*,int,const char*);
static SETF3 bub_o; static u64 bub_seen[24]; static volatile long bub_n;
__declspec(dllimport) unsigned short WINAPI RtlCaptureStackBackTrace(DWORD,DWORD,void**,DWORD*);
/* Text put on screen: full-width letters/digits (names typed before input narrowing, e.g. "Ａｔｏｍｉｃ Farm")
   are shown as plain ASCII; a full-width space only when it sits between such letters. Game text is left as is. */
static char dsp_buf[8][1024]; static volatile long dsp_i;
static const char* dispfold(const char*t){ if(!t) return t; const u8*s=(const u8*)t; int has=0,n=0;
  for(const u8*q=s;*q&&n<1000;q++,n++){ if(q[0]==0x82&&((q[1]>=0x60&&q[1]<=0x79)||(q[1]>=0x81&&q[1]<=0x9a))){has=1;break;} if(((q[0]>=0x81&&q[0]<=0x9f)||(q[0]>=0xe0&&q[0]<=0xfc))&&q[1]) q++; }
  if(!has) return t; char*d=dsp_buf[(dsp_i++)&7]; int k=0; int prevfw=0;
  while(*s&&k<1020){ u8 c=s[0];
    if(((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc))&&s[1]){ u8 x=s[1]; char r=0;
      if(c==0x82){ if(x>=0x60&&x<=0x79) r=(char)('A'+x-0x60); else if(x>=0x81&&x<=0x9a) r=(char)('a'+x-0x81); else if(x>=0x4f&&x<=0x58) r=(char)('0'+x-0x4f); }
      else if(c==0x81&&x==0x40&&prevfw&&s[2]==0x82&&((s[3]>=0x60&&s[3]<=0x79)||(s[3]>=0x81&&s[3]<=0x9a))) r=' ';
      if(r){ d[k++]=r; prevfw=1; } else { d[k++]=(char)c; d[k++]=(char)x; prevfw=0; } s+=2; }
    else { d[k++]=(char)*s++; prevfw=0; } }
  if(*s) return t; d[k]=0; return d; }
static void* bub_h(void*o,int slot,const char*t){
  if(t&&bub_n<24){ int sp=0,hit=0; for(int i=0;t[i]&&i<300;i++){ if(t[i]==' '){ if(++sp>=3){hit=1;break;} } else sp=0; }
    if(hit){ void*bt[12]; int k=RtlCaptureStackBackTrace(1,12,bt,0); u64 h=0; for(int i=0;i<k;i++) h=h*31+(u64)bt[i];
      int f=0; for(int i=0;i<bub_n;i++) if(bub_seen[i]==h) f=1;
      if(!f){ bub_seen[bub_n++]=h; lg("BUBBLE chain slot "); lgh((u32)slot,2); lg(" :");
        for(int i=0;i<k;i++){ u64 a=(u64)bt[i]; lg(" "); lgh(a>(u64)base&&a<(u64)base+0x8000000?a-(u64)base:0,8); }
        lg(" \""); char c[64]; int j=0; for(;j<60&&t[j];j++) c[j]=(t[j]>=0x20&&t[j]<0x7f)?t[j]:'?'; c[j]=0; lg(c); lg("\"\r\n"); } } }
  return bub_o(o,slot,dispfold(t)); }
static void bubdiag_init(u8*f){
  static const u8 pr[]={0x40,0x53,0x57,0xb8,0x38,0x10,0x00,0x00,0xe8};
  if(!eq(f,pr,9)||f[0xd]!=0x48||f[0xe]!=0x2b||f[0xf]!=0xe0){ lg("bubble diag: setter differs (skipped)\r\n"); return; }
  u8*chk=f+0xd+*(int*)(f+9); u8*t=VirtualAlloc(0,64,0x3000,0x40); if(!t) return; int k=0;
  t[k++]=0x40;t[k++]=0x53;t[k++]=0x57;t[k++]=0xb8;t[k++]=0x38;t[k++]=0x10;t[k++]=0;t[k++]=0;
  t[k++]=0x49;t[k++]=0xbb; cpy(t+k,(u8*)&chk,8); k+=8; t[k++]=0x41;t[k++]=0xff;t[k++]=0xd3;          /* mov r11,chkstk ; call r11 */
  t[k++]=0x49;t[k++]=0xbb; { u64 b=(u64)(f+0xd); cpy(t+k,(u8*)&b,8); } k+=8; t[k++]=0x41;t[k++]=0xff;t[k++]=0xe3; /* jmp f+0xd */
  bub_o=(SETF3)t;
  DWORD old; VirtualProtect(f,13,0x40,&old);
  *(volatile u16*)f=0xfeeb; u64 h=(u64)bub_h; cpy(f+2,(u8*)&h,8); f[10]=0xff;f[11]=0xe0;f[12]=0x90; *(volatile u16*)f=0xb848;
  FlushInstructionCache((HANDLE)-1,f,13); VirtualProtect(f,13,old,&old); lg("bubble diag + display name fold: on\r\n"); }
static void auction_init(void){
  u32 pe=*(u32*)(base+0x3c); u16 ns=*(u16*)(base+pe+6); u8*sh=base+pe+24+*(u16*)(base+pe+20); u8*tx=0; u32 txs=0;
  for(u16 i=0;i<ns;i++){ u8*s=sh+i*40; if(eq(s,(const u8*)".text",6)){tx=base+*(u32*)(s+12);txs=*(u32*)(s+8);} }
  static const u8 s1[]={0x8b,0xf2,0xb8,0x59,0x17,0xb7,0xd1,0xf7,0xe2,0x0f,0x57,0xc0,0x0f,0x11,0x44,0x24,0x20,0x48,0x8b,0xf9,0x8b,0xda,0xc1,0xeb,0x0d,0x69,0xc3,0x10,0x27,0x00,0x00,0x2b,0xf0,0x85,0xdb,0x74,0x57,0x85,0xf6,0x75};
  static const u8 s2[]={0xb8,0x59,0x17,0xb7,0xd1,0x44,0x89,0x81,0xa0,0x02,0x00,0x00,0x0f,0xb7,0xf2,0x44,0x89,0x89,0xa4,0x02,0x00,0x00,0x41,0xf7,0xe0};
  static const u8 p1[]={0x48,0x89,0x5c,0x24,0x18,0x55,0x56,0x57,0x48,0x83,0xec,0x40};
  static const u8 p2[]={0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x70};
  u8*f1=0,*f2=0; int n1=0,n2=0;
  if(tx) for(u8*p=tx;p+64<tx+txs;p++){ if(p[0]==0x8b&&eq(p,s1,40)){ f1=p-0x1b; n1++; } else if(p[0]==0xb8&&eq(p,s2,25)){ f2=p-0x1e; n2++; } }
  if(n1!=1||n2!=1||!eq(f1,p1,12)||!eq(f2,p2,15)||f1[0x4e]!=0xe8){ lg("auction dollars: code not found (skipped)\r\n"); if(tx) namefold_init(tx,txs); return; }
  auc_set=(SLOTF)(f1+0x53+*(int*)(f1+0x4f));
  auc_o1=(AUC1)tramp((u32)(f1-base),12,auc_h1); auc_o2=(AUC2)tramp((u32)(f2-base),15,auc_h2);
  lg("auction dollars: on\r\n");
  namefold_init(tx,txs);
  bubdiag_init((u8*)auc_set); }
