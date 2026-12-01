/* Neon Field: original GBA homebrew demo, MIT, Rizzo / 2026. No BIOS/assets. */
typedef unsigned short u16;
typedef unsigned int u32;
#define REG16(a) (*(volatile u16*)(a))
#define RGB(r,g,b) ((r)|((g)<<5)|((b)<<10))
volatile u16* const screen=(volatile u16*)0x06000000;
volatile u16* const save=(volatile u16*)0x0E000000;
/* Test telemetry in EWRAM: x, y, score, saved high score. */
volatile u32* const data=(volatile u32*)0x02000000;
static int x=114,y=75,tx=38,ty=62,score=0,best=0,tick=0,prev=0;
static u32 rng=417;
static const unsigned char glyphs[36][5]={
 {14,17,19,21,14},{4,12,4,4,14},{14,17,2,4,31},{30,1,6,1,30},{2,6,10,31,2},
 {31,16,30,1,30},{14,16,30,17,14},{31,1,2,4,4},{14,17,14,17,14},{14,17,15,1,14},
 {14,17,31,17,17},{30,17,30,17,30},{15,16,16,16,15},{30,17,17,17,30},
 {31,16,30,16,31},{31,16,30,16,16},{15,16,19,17,15},{17,17,31,17,17},
 {14,4,4,4,14},{7,2,2,18,12},{17,18,28,18,17},{16,16,16,16,31},
 {17,27,21,17,17},{17,25,21,19,17},{14,17,17,17,14},{30,17,30,16,16},
 {14,17,17,19,15},{30,17,30,18,17},{15,16,14,1,30},{31,4,4,4,4},
 {17,17,17,17,14},{17,17,17,10,4},{17,17,21,27,17},{17,10,4,10,17},
 {17,10,4,4,4},{31,2,4,8,31}
};
static u16 bg(int px,int py){if(px<6||px>233||py<32||py>133)return RGB(2,3,6);return (px%16==0||py%16==0)?RGB(4,7,10):RGB(2,4,7);}
static void rect(int px,int py,int w,int h,u16 c){for(int yy=py;yy<py+h;yy++)for(int xx=px;xx<px+w;xx++)if(xx>=0&&xx<240&&yy>=0&&yy<160)screen[yy*240+xx]=c;}
static void erase(int px,int py,int w,int h){for(int yy=py;yy<py+h;yy++)for(int xx=px;xx<px+w;xx++)screen[yy*240+xx]=bg(xx,yy);}
static void text(int px,int py,const char* s,u16 c){for(;*s;s++,px+=6){int n=*s>='0'&&*s<='9'?*s-'0':(*s>='A'&&*s<='Z'?*s-'A'+10:-1);if(n<0)continue;
 for(int yy=0;yy<5;yy++)for(int xx=0;xx<5;xx++)if(glyphs[n][yy]&(16>>xx))rect(px+xx,py+yy,1,1,c);}}
static void number(int px,int py,int n,u16 c){char s[4];s[0]='0'+((n/100)%10);s[1]='0'+((n/10)%10);s[2]='0'+(n%10);s[3]=0;text(px,py,s,c);}
static void sound(){REG16(0x04000084)=0x80;REG16(0x04000080)=0x1177;REG16(0x04000082)=2;REG16(0x04000062)=0xA280;REG16(0x04000064)=0xC600;}
static void persist(){volatile unsigned char* s=(volatile unsigned char*)save;s[0]='A';s[1]='D';s[2]=best&255;s[3]=(best>>8)&255;}
int main(void){
 REG16(0x04000208)=0;REG16(0x04000000)=0x0403;
 volatile unsigned char* s=(volatile unsigned char*)save;if(s[0]=='A'&&s[1]=='D'){best=s[2]|(s[3]<<8);if(best>999)best=0;}
 for(int yy=0;yy<160;yy++)for(int xx=0;xx<240;xx++)screen[yy*240+xx]=bg(xx,yy);
 text(16,12,"NEON FIELD",RGB(12,30,27));text(164,12,"GBA DEMO",RGB(15,16,22));
 text(16,23,"SCORE",RGB(17,19,25));text(150,23,"BEST",RGB(17,19,25));
 text(18,144,"MOVE  DPAD   BOOST  A   RESET  START",RGB(13,17,22));
 for(;;){
  while(REG16(0x04000006)>=160){}while(REG16(0x04000006)<160){}
  int key=(~REG16(0x04000130))&1023;erase(x,y,9,9);erase(tx,ty,7,7);
  int step=(key&1)?3:1;if(key&16)x+=step;if(key&32)x-=step;if(key&64)y-=step;if(key&128)y+=step;
  if(x<8)x=8;if(x>222)x=222;if(y<35)y=35;if(y>122)y=122;
  if((key&8)&&!(prev&8)){score=0;x=114;y=75;}
  if(x+9>tx&&x<tx+7&&y+9>ty&&y<ty+7){score++;if(score>999)score=0;if(score>best){best=score;persist();}
   rng=rng*1664525+1013904223;tx=16+((rng>>24)*200>>8);rng=rng*1664525+1013904223;ty=42+((rng>>24)*72>>8);sound();}
  rect(tx+2,ty,3,7,RGB(31,22,10));rect(tx,ty+2,7,3,RGB(31,22,10));
  rect(x,y,9,9,RGB(8,24,24));rect(x+1,y+1,7,7,RGB(15,31,27));rect(x+5,y+2,2,2,RGB(2,6,10));
  rect(53,23,25,5,RGB(2,3,6));number(53,23,score,RGB(24,30,31));rect(180,23,25,5,RGB(2,3,6));number(180,23,best,RGB(31,22,10));
  data[0]=x;data[1]=y;data[2]=score;data[3]=best;data[4]=++tick;prev=key;
 }
}
/* Signature recognized by mGBA's save-type detection. */
__attribute__((used)) const char save_type[]="SRAM_V113";
