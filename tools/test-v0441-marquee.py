"""Exercise production marquee timing/cache with UTF-8 Chinese, without a board.

The fake canvas checks work and rectangles, not physical display performance.
"""
from pathlib import Path
import os
from host_toolchain import host_compiler
import subprocess

root = Path(__file__).resolve().parents[1]
out = root / 'validation/20261130-v0441-marquee/host'
out.mkdir(parents=True, exist_ok=True)
ino = (root / 'VoiceAssistant/VoiceAssistant.ino').read_text(encoding='utf-8')
assert '&& camMarqueeFrameDue(millis(),marqueeTick)' in ino
assert 'UiPage::Info && camInfoReady)camMarqueeTick(camInfoSprite,0)' in ino
assert 'camDrawMarquee(view,10,y,70,labels[index],index*2)' in ino
assert 'camDrawMarquee(view,86,y,144,values[index],index*2+1)' in ino
code = r'''
#include "Arduino.h"
#include <cassert>
#include <cstdio>
#define ARDUINO_ARCH_ESP32
#define ESP32
static uint32_t now=0;
static uint32_t millis(){return now;}
static constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2;
static void* heap_caps_malloc(size_t n,unsigned caps){assert(caps==3);return malloc(n);}
static unsigned prints=0,builds=0,blits=0;
static int blitX[2]={};
namespace lgfx {
struct IFont{};
struct TextStyle{uint32_t back_rgb888=0;};
struct rgb888_t{explicit rgb888_t(uint32_t){}};
struct LGFXBase {
 int32_t cx=0,cy=0,cw=240,ch=240;int x=0,y=0;
 TextStyle style;const IFont* font=nullptr;
 int textWidth(const String& s){
   int w=0;for(size_t i=0;i<s.length();++i){
     unsigned char c=s[i];if(c<128)w+=8;else if((c&0xc0)!=0x80)w+=16;
   }return w;
 }
 void getClipRect(int32_t*a,int32_t*b,int32_t*c,int32_t*d){*a=cx;*b=cy;*c=cw;*d=ch;}
 void setClipRect(int a,int b,int c,int d){cx=a;cy=b;cw=c;ch=d;}
 void setCursor(int a,int b){x=a;y=b;}
 void print(const String&){++prints;}
 const IFont* getFont(){return font;}void setFont(const IFont* f){font=f;}
 TextStyle getTextStyle(){return style;}void setTextStyle(TextStyle s){style=s;}
 void fillRect(int,int,int w,int h,rgb888_t){assert(w>0&&h>0&&h<=16);}
};}
static lgfx::LGFXBase tft;
struct LGFX_Sprite:lgfx::LGFXBase {
 unsigned pushes=0;
 void setPsram(bool){}void setColorDepth(int){}void setTextWrap(bool){}void deleteSprite(){}
 void* createSprite(int w,int h){assert(w>0&&w<=2048&&h==16);++builds;return this;}
 void pushSprite(LGFX_Sprite*,int x,int){blitX[blits%2]=x;++blits;}
 void pushSprite(int,int){++pushes;assert(tft.cx==34&&tft.cy==205&&tft.cw==194&&tft.ch==16);}
};
#include "cam_marquee.h"
// Run the actual offset and scheduler with 5 ms main-loop wakeups, then a
// variable 3..7 ms cost. Count spatial skips during uninterrupted travel.
static unsigned cadence(bool old,bool jitter){
 camMarquees[0]=CamMarquee{};now=0;LGFX_Sprite canvas;
 const String text="网络握手失败请稍后重试连接仍然中断语音识别暂时不可用";
 camMarqueeOffset(0,text,194,canvas);
 uint32_t last=0;int previous=0;unsigned skips=0,moves=0;
 for(unsigned step=0;now<6000;++step){
   now+=jitter?3+step%5:5;
   bool due=old?(now-last>=40):camMarqueeFrameDue(now,last);
   if(!due)continue;if(old)last=now;
   int offset=camMarqueeOffset(0,text,194,canvas);
   if(offset>previous){++moves;if(offset-previous>1)++skips;}
   previous=offset;
 }
 assert(moves>100);return skips;
}
int main(){
 LGFX_Sprite loopCanvas;now=0;const String loopText="Hello world, network unavailable";
 camMarqueeOffset(15,loopText,40,loopCanvas);
 const int period=loopCanvas.textWidth(loopText)+16;
 for(int step=0;step<period*4;++step){
   now=uint32_t(step)*32;
   assert(camMarqueeOffset(15,loopText,40,loopCanvas)==step%period);
 }
 now=0;camMarquees[15]=CamMarquee{};
 assert(camMarqueeOffset(15,"Hello",80,loopCanvas)==0);
 now=999999;assert(camMarqueeOffset(15,"Hello",80,loopCanvas)==0);
 puts("PASS seamless left loop: four full periods, no reversal or endpoint pause; fitting text stationary");

 now=0;camMarquees[0]=CamMarquee{};LGFX_Sprite seam;
 camDrawMarquee(seam,34,3,194,loopText,0);
 const int seamPeriod=seam.textWidth(loopText)+16;
 now=uint32_t(seamPeriod-8)*32;blits=0;camMarqueeTick(seam,202);
 assert(blits==2&&blitX[0]==34-(seamPeriod-8)&&blitX[1]==42);
 now=uint32_t(seamPeriod)*32;blits=0;camMarqueeTick(seam,202);
 assert(blits==2&&blitX[0]==34&&blitX[1]==34+seamPeriod);
 camMarqueeClear(seam);
 puts("PASS rendering: trailing copy enters right edge before wrap, leading copy resumes at same position after wrap");
 auto old= cadence(true,false),fixed=cadence(false,false),jitter=cadence(false,true);
 assert(old>0&&fixed==0&&jitter==0);
 printf("PASS Chinese motion: old 40ms cadence skips=%u; fixed skips=%u; variable-loop skips=%u\n",old,fixed,jitter);
 // Long stalls resume once, without replaying missed frames or expiring.
 uint32_t last=0;assert(!camMarqueeFrameDue(15,last));assert(camMarqueeFrameDue(16,last));
 assert(!camMarqueeFrameDue(16,last));assert(camMarqueeFrameDue(60019,last)&&last==60016);
 assert(!camMarqueeFrameDue(60019,last));assert(camMarqueeFrameDue(60032,last));
 last=UINT32_MAX-15;assert(camMarqueeFrameDue(0,last)&&last==0);
 assert(!camMarqueeFrameDue(15,last)&&camMarqueeFrameDue(16,last));
 puts("PASS scheduler: phase retained, long-stall recovery, no catch-up burst, millis wraparound");
 for(const char* text:{"网络握手失败请稍后重试连接仍然中断语音识别暂时不可用",
                       "English handshake failed: please retry the request after reconnecting",
                       "网络握手失败 STREAM-3 请稍后重试连接并检查当前网络状态"}){
   camMarquees[0]=CamMarquee{};now=0;LGFX_Sprite canvas;
   camDrawMarquee(canvas,34,3,194,String(text),0);
   const unsigned initialPrints=prints,initialBuilds=builds;
   uint32_t tick=0;
   for(now=0;now<180000;now+=5){
     if(now>=20000&&now<40000)continue;
     if(camMarqueeFrameDue(now,tick))camMarqueeTick(canvas,202);
   }
   assert(canvas.pushes>1000&&builds<=initialBuilds+1&&prints==initialPrints+1);
   assert(canvas.cx==0&&canvas.cy==0&&canvas.cw==240&&canvas.ch==240);
   assert(tft.cx==0&&tft.cy==0&&tft.cw==240&&tft.ch==240);
   camMarqueeClear(canvas);auto stopped=canvas.pushes;now+=500;camMarqueeTick(canvas,202);
   assert(canvas.pushes==stopped);
 }
 puts("PASS Chinese/English/mixed: 3min virtual cycles each, 20s interruption, one cached text render, strip-only transfers, clipping/state restored");
}
'''
(out / 'marquee.cpp').write_text(code, encoding='utf-8')
host = root / '.build-host';host.mkdir(parents=True,exist_ok=True)
env = os.environ.copy()
for name in ['tmp','global-cache','local-cache']:(host/name).mkdir(parents=True,exist_ok=True)
for key, value in [('TEMP','tmp'), ('TMP','tmp'), ('ZIG_GLOBAL_CACHE_DIR','global-cache'), ('ZIG_LOCAL_CACHE_DIR','local-cache')]:
    env[key] = str(host / value)
cmd = [*host_compiler(), '-std=c++17',
       '-I', str(root / 'tools/host-tests'), '-I', str(root / 'VoiceAssistant'),
       str(out / 'marquee.cpp'), '-o', str(out / 'marquee.exe')]
result = subprocess.run(cmd, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
(out / 'native-build.log').write_text(result.stdout + result.stderr, encoding='utf-8')
if result.returncode:
    raise RuntimeError(result.stderr)
result = subprocess.run([str(out / 'marquee.exe')], env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
(out / 'tests.log').write_text(result.stdout + result.stderr, encoding='utf-8')
print(result.stdout + result.stderr)
result.check_returncode()
