/* Track record holders (Records screen, record lists): the name getter (1.0.4 0x183250, 1.0.1.1 0x182920) copies the
   horse's name as kana codes from a 20-byte record table and turns it into katakana. Show the English name instead
   (real-horse list / dictionary / romaji, same as the old-save scan); anything else goes through the game's converter. */
typedef void (*RCONV)(const u8*,u8*,u32);
static RCONV rn_conv; static u8*rn_dst; static volatile u32 rn_n;
static void recname_h(const u8*src){
  int n=0,kana=1; while(n<15&&src[n]){ u8 c=src[n]; if(!((c>=1&&c<=0x56)||c==0xfe)) kana=0; n++; }
  if(kana&&n>=2&&htab){ char o[64]; int l=hname(src,n,o,30); if(l>0&&l<=30){ for(int i=0;i<l;i++) rn_dst[i]=(u8)o[i]; rn_dst[l]=0; rn_n++; return; } }
  rn_conv(src,rn_dst,0x1f); }

/* Hall of Fame horses (Record > HoF Horse, HoF list, yearly HoF): the getter (1.0.4 0x154790) turns the stored kana codes
   (record +0x14, 0x4f08 per horse) into katakana with the game's converter. Same English lookup as above. */
static RCONV hof_conv; static volatile u32 hof_n;
__attribute__((used)) static void hof_h(const u8*src,u8*dst,u32 max){
  int n=0,kana=1; while(n<15&&src[n]){ u8 c=src[n]; if(!((c>=1&&c<=0x56)||c==0xfe)) kana=0; n++; }
  if(kana&&n>=2&&htab&&max>=32){ char o[64]; int l=hname(src,n,o,30); if(l>0&&l<=30){ for(int i=0;i<l;i++) dst[i]=(u8)o[i]; dst[l]=0; hof_n++; return; } }
  hof_conv(src,dst,max); }
static void hofname_init(u8*tx,u32 txs){
  static const u8 a[]={0x48,0x69,0xcb,0x08,0x4f,0x00,0x00,0x48,0x8d,0x14,0x40,0x48,0x8b,0x05};
  static const u8 b[]={0x48,0xc1,0xe2,0x04,0x48,0x83,0xc0,0x14,0x48,0x03,0xc8,0x48,0x03,0xd7,0xe8};
  u8*f=0; int n=0; for(u8*p=tx;p+64<tx+txs;p++) if(p[0]==0x48&&eq(p,a,14)&&eq(p+18,b,15)){ f=p+32; n++; }
  if(n!=1){ lg("hall of fame names: code not found (skipped)\r\n"); return; }
  u8*blk=0; for(u64 q=((u64)base&~0xffffull)-0x30000; q>(u64)base-0x70000000ull; q-=0x10000){ blk=VirtualAlloc((void*)q,0x1000,0x3000,0x40); if(blk)break; }
  if(!blk){ lg("hall of fame names: no memory near the game (skipped)\r\n"); return; }
  hof_conv=(RCONV)(f+5+*(int*)(f+1));
  blk[0]=0x48; blk[1]=0xb8; *(u64*)(blk+2)=(u64)(void*)hof_h; blk[10]=0xff; blk[11]=0xe0;
  long long d=(long long)blk-(long long)(f+5); if(d<-0x7fffffffLL||d>0x7fffffffLL) return;
  DWORD old; VirtualProtect(f+1,4,0x40,&old); *(int*)(f+1)=(int)d; VirtualProtect(f+1,4,old,&old); FlushInstructionCache((HANDLE)-1,f,5);
  lg("hall of fame names: English\r\n"); }
static void recname_init(void){
  u32 pe=*(u32*)(base+0x3c); u16 ns=*(u16*)(base+pe+6); u8*sh=base+pe+24+*(u16*)(base+pe+20); u8*tx=0; u32 txs=0;
  for(u16 i=0;i<ns;i++){ u8*s=sh+i*40; if(eq(s,(const u8*)".text",6)){tx=base+*(u32*)(s+12);txs=*(u32*)(s+8);} }
  static const u8 a[]={0x41,0xb8,0x0f,0x00,0x00,0x00,0x48,0x8b,0xd0,0x48,0x8d,0x4c,0x24,0x30,0xe8};
  static const u8 b[]={0x41,0xb8,0x1f,0x00,0x00,0x00,0x48,0x8d,0x15};
  static const u8 c[]={0x48,0x8d,0x4c,0x24,0x30,0xe8};
  u8*f=0; int n=0; if(tx) for(u8*p=tx;p+64<tx+txs;p++) if(p[0]==0x41&&eq(p,a,15)&&eq(p+0x13,b,9)&&eq(p+0x20,c,6)&&p[0x2a]==0x48&&p[0x2b]==0x8d&&p[0x2c]==0x05){ f=p; n++; }
  if(tx) hofname_init(tx,txs);
  if(n!=1){ lg("record names: code not found (skipped)\r\n"); return; }
  rn_dst=f+0x20+*(int*)(f+0x1c); rn_conv=(RCONV)(f+0x2a+*(int*)(f+0x26));
  u8 pt[23]={0x48,0x8d,0x4c,0x24,0x30, 0x48,0xb8,0,0,0,0,0,0,0,0, 0xff,0xd0, 0x90,0x90,0x90,0x90,0x90,0x90};
  u64 h=(u64)recname_h; cpy(pt+7,(u8*)&h,8);
  u8*s=f+0x13; DWORD old; if(!VirtualProtect(s,23,0x40,&old)) return;
  *(volatile u16*)s=0xfeeb; cpy(s+2,pt+2,21); *(volatile u16*)s=*(u16*)pt; FlushInstructionCache((HANDLE)-1,s,23); VirtualProtect(s,23,old,&old);
  lg("record names: English\r\n"); }
