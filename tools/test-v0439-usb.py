"""Native regression of production USB confirmation, raw I/O and FAT ownership."""
from pathlib import Path
import os
from host_toolchain import host_compiler
import subprocess

root=Path(__file__).resolve().parents[1]
out=root/'validation/20261129-v0439-usb/host'
out.mkdir(parents=True,exist_ok=True)
# Include the entire production header, with hardware interfaces replaced only.
for name in ['USB.h','USBMSC.h','ff.h','diskio.h']:
    (out/name).write_text('#pragma once\n')
code=r'''
#include "Arduino.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <array>
#include <vector>
#include <string>
#define SOC_USB_OTG_SUPPORTED 1
#define ARDUINO_USB_MODE 0
static uint32_t now=0;static uint32_t millis(){return now;}
static std::vector<std::string> events;
static bool detached=false,failSave=false,failSync=false,failDetach=false,failMount=false;
static bool lockFail=false,revokeOnLock=false,tfSession=false,identityOk=true;
static int reads=0,writes=0,failReadSector=-1,failWriteSector=-1,reloads=0,invalidates=0;
static std::array<uint8_t,2048> card;
struct SerialMock {
 std::string output;
 void println(const char* s){output+=s;output+='\n';}
 void printf(const char* fmt,...){char b[1024];va_list v;va_start(v,fmt);vsnprintf(b,sizeof(b),fmt,v);va_end(v);output+=b;}
}Serial;
struct MockDisk {
 bool writable=false,present=false;uint32_t sectors=0;
 void vendorID(const char*){}void productID(const char*){}void productRevision(const char*){}
 template<class T>void onRead(T){}template<class T>void onWrite(T){}template<class T>void onStartStop(T){}
 void isWritable(bool b){writable=b;}
 void mediaPresent(bool b){present=b;if(b){assert(detached);events.push_back("publish");}}
 bool begin(uint32_t n,int){sectors=n;return true;}
};
using USBMSC=MockDisk;
using esp_event_base_t=int;
static constexpr int ARDUINO_USB_EVENTS=1,ARDUINO_USB_STARTED_EVENT=2,ARDUINO_USB_STOPPED_EVENT=3;
static struct {void productName(const char*){}template<class T>void onEvent(T){}void begin(){}}USB;
using SemaphoreHandle_t=int*;static int mutexStorage=0;
static constexpr int pdTRUE=1;static int pdMS_TO_TICKS(int ms){return ms;}
static SemaphoreHandle_t xSemaphoreCreateMutex(){return &mutexStorage;}
static int xSemaphoreTake(SemaphoreHandle_t,int);
static void xSemaphoreGive(SemaphoreHandle_t){}
static struct {
 bool readRAW(uint8_t* p,uint32_t sector){++reads;if(sector>=4||int(sector)==failReadSector)return false;memcpy(p,card.data()+sector*512,512);return true;}
 bool writeRAW(uint8_t* p,uint32_t sector){assert(detached);++writes;if(sector>=4||int(sector)==failWriteSector)return false;memcpy(card.data()+sector*512,p,512);return true;}
 uint64_t cardSize(){return card.size();}int sectorSize(){return 512;}
 int numSectors(){return 3;} // Deliberately smaller than whole-card capacity.
 void end(){events.push_back("end");}
}SD_MMC;
struct FATFS{unsigned char pdrv=0;};static FATFS fat;using DWORD=uint32_t;
static constexpr int FR_OK=0,CTRL_SYNC=0,RES_OK=0;
static int f_getfree(const char*,DWORD* n,FATFS** fs){*n=10;*fs=&fat;return 0;}
static int disk_ioctl(unsigned char,int,void*){events.push_back("sync");return failSync?1:0;}
static int f_mount(FATFS*,const char*,int){events.push_back("detach");if(failDetach)return 1;detached=true;return 0;}
static bool camSdReady=true;
static bool camMountSd(){events.push_back("mount");detached=false;camSdReady=!failMount;return camSdReady;}
static bool saveChatHistory(){events.push_back("save");return !failSave;}
static bool chatSessionOnTf(){return tfSession;}
static bool chatStorageReady(){return identityOk;}
static void loadChatHistoryIntoPsram(){++reloads;}
static void camChatThumbInvalidate(){++invalidates;}
static bool recording=false,stoppingRecording=false,asrSessionActive=false,asrConnected=false,camHttpUiActive=false;
enum class AppState{Idle,Thinking};static AppState appState=AppState::Idle;
static unsigned camQuestionPhotoCount(){return 0;}
static bool camPhotoUiActive(){return false;}
static bool camAcquireModelTransport(){return true;}
static void camStopPreviewCamera(){}static void camAlbumClear(){}
static struct {void tick(bool,bool,bool){}}camDailyLog;
static bool camPhotoSequenceReady=true,screenSleeping=false;
static unsigned buttonUiGeneration=0;static uint32_t lastInteractionAt=0,wakeFeedbackUntil=0;
enum class UiPage{Page1};static UiPage uiPage=UiPage::Page1;
static void drawPage1(){}static void applyBrightness(){}
static constexpr int TFT_BLACK=0,TFT_CYAN=1;namespace fonts {static int efontCN_16;}
static struct {void fillScreen(int){}void setFont(int*){}void setTextColor(int,int){}void setCursor(int,int){}void print(const char*){}}tft;
static const char* uiText(const char* a,const char*,const char*){return a;}
#include "cam_usb_storage.h"
static int xSemaphoreTake(SemaphoreHandle_t,int){
 if(revokeOnLock){revokeOnLock=false;camUsbActive=false;camUsbEditable=false;}
 return lockFail?0:pdTRUE;
}
static void reset(){
 camUsbActive=false;camUsbRequested=false;camUsbExit=false;camUsbEditable=false;camUsbEditPending=false;
 camUsbDisk.writable=false;camUsbDisk.present=false;
 camSdReady=true;detached=false;failSave=failSync=failDetach=failMount=lockFail=false;
 failReadSector=failWriteSector=-1;events.clear();now=0;reads=writes=0;
 for(unsigned i=0;i<card.size();++i)card[i]=i%251;
}
int main(){
 camUsbBegin();assert(!camUsbEditable&&!camUsbDisk.writable);
 assert(camUsbCommand("y")&&!camUsbEditable);
 assert(camUsbCommand("usb mode edit")&&camUsbEditPending&&!camUsbEditable);
 assert(Serial.output.find("警告")!=std::string::npos&&Serial.output.find("y")!=std::string::npos&&Serial.output.find("30")!=std::string::npos);
 camUsbRequested=true;camUsbTick();assert(!camUsbActive); // No exposure during prompt.
 camUsbCommand("n");assert(!camUsbEditable&&!camUsbEditPending);camUsbRequested=false;
 camUsbCommand("usb mode edit");now=30000;camUsbCommand("y");assert(!camUsbEditable);
 now=UINT32_MAX-100;camUsbCommand("usb mode edit");now=29899;camUsbCommand("y");assert(!camUsbEditable);
 now=0;camUsbCommand("usb mode edit");camUsbCommand("meminfo");camUsbCommand("y");assert(!camUsbEditable);
 camUsbCommand("usb mode edit");camUsbCommand("usb status");camUsbCommand("y");assert(camUsbEditable);
 camUsbCommand("usb mode readonly");assert(!camUsbEditable);
 puts("PASS confirmation: default RO, warning before authorization, no pending y, n, 30s timeout, wraparound, unrelated-command cancellation, status then y");

 reset();camUsbCommand("usb on");camUsbTick();assert(camUsbActive&&detached&&!camSdReady&&!camUsbDisk.writable);
 assert(camUsbDisk.sectors==4&&events==std::vector<std::string>({"save","sync","detach","publish"}));
 auto original=card;uint8_t input[800],output[800];memset(input,0xa5,sizeof(input));
 assert(camUsbWrite(0,0,input,512)==-1&&card==original);
 camUsbCommand("usb mode edit");assert(!camUsbEditPending&&!camUsbEditable);
 assert(camUsbRead(0,503,output,800)==800);for(unsigned i=0;i<800;++i)assert(output[i]==original[503+i]);
 assert(camUsbRead(3,500,output,13)==-1);
 camUsbCommand("usb off");camUsbTick();assert(!camUsbActive&&!camUsbEditable&&camSdReady&&!detached);
 assert(events[4]=="end"&&events[5]=="mount"&&!camPhotoSequenceReady);
 puts("PASS read-only ownership: save/sync/detach before exposure, whole-card capacity, raw reads across sectors, bounds, reject writes/escalation, fresh mount after exit");

 reset();camUsbCommand("usb mode edit");camUsbCommand("y");camUsbCommand("usb on");camUsbTick();
 assert(camUsbActive&&camUsbDisk.writable&&camUsbEditable);
 assert(camUsbWrite(0,503,input,800)==800);
 for(unsigned i=0;i<card.size();++i)assert(card[i]==(i>=503&&i<1303?0xa5:original[i]));
 auto changed=card;assert(camUsbWrite(3,500,input,13)==-1&&card==changed);
 failReadSector=2;assert(camUsbWrite(2,1,input,10)==-1&&card==changed);failReadSector=-1;
 failWriteSector=2;assert(camUsbWrite(2,0,input,512)==-1&&card==changed);failWriteSector=-1;
 const auto r=reads;assert(camUsbWrite(2,0,input,512)==512&&reads==r); // Full sector needs no pre-read.
 lockFail=true;assert(camUsbWrite(0,0,input,1)==-1);lockFail=false;
 revokeOnLock=true;assert(camUsbWrite(0,0,input,1)==-1);
 puts("PASS editable raw I/O: cross-sector read/modify/write preserves neighboring bytes, bounds, read/write faults, aligned writes, mutex timeout and revocation recheck");

 reset();camUsbCommand("usb mode edit");camUsbCommand("y");camUsbCommand("usb on");camUsbTick();
 tfSession=true;reloads=0;camUsbStartStop(0,false,true);camUsbTick();assert(reloads==1&&!camUsbEditable&&camSdReady);
 reset();camUsbCommand("usb mode edit");camUsbCommand("y");camUsbCommand("usb on");camUsbTick();
 identityOk=false;camUsbStartStop(0,false,true);camUsbTick();assert(reloads==1);identityOk=true;tfSession=false;
 reset();failSave=true;camUsbCommand("usb mode edit");camUsbCommand("y");camUsbCommand("usb on");camUsbTick();
 assert(camUsbActive&&detached&&!camUsbEditable&&!camUsbDisk.writable);
 auto savedEvents=events;for(unsigned i=0;i<1000;++i)camUsbTick();assert(events==savedEvents);
 auto savedCard=card;assert(camUsbWrite(0,0,input,512)==-1&&card==savedCard);
 camUsbCommand("usb off");camUsbTick();assert(!camUsbActive&&camSdReady);
 puts("PASS save failure: one attempt, forced read-only export, writes rejected, normal remount");
 reset();failSync=true;camUsbCommand("usb on");camUsbTick();assert(!camUsbActive&&!detached&&!camUsbEditable);
 reset();failDetach=true;camUsbCommand("usb on");camUsbTick();assert(!camUsbActive&&!detached);
 reset();camUsbCommand("usb on");camUsbTick();failMount=true;camUsbExit=true;camUsbTick();assert(!camUsbActive&&!camSdReady&&!camUsbEditable);
 puts("PASS session lifecycle: eject revokes edit, TF history reload with identity guard, cache invalidation, save/sync/detach/mount failures handled without formatting");
}
'''
(out/'usb.cpp').write_text(code,encoding='utf-8')
host=root/'.build-host';host.mkdir(parents=True,exist_ok=True);env=os.environ.copy()
for name in ['tmp','global-cache','local-cache']:(host/name).mkdir(parents=True,exist_ok=True)
for k,v in [('TEMP','tmp'),('TMP','tmp'),('ZIG_GLOBAL_CACHE_DIR','global-cache'),('ZIG_LOCAL_CACHE_DIR','local-cache')]:env[k]=str(host/v)
cmd=[*host_compiler(),'-std=c++17','-I',str(out),'-I',str(root/'tools/host-tests'),'-I',str(root/'VoiceAssistant'),str(out/'usb.cpp'),'-o',str(out/'usb.exe')]
res=subprocess.run(cmd,env=env,capture_output=True,text=True,encoding='utf-8',errors='replace')
(out/'native-build.log').write_text(res.stdout+res.stderr,encoding='utf-8')
if res.returncode:raise RuntimeError(res.stderr)
res=subprocess.run([str(out/'usb.exe')],env=env,capture_output=True,text=True,encoding='utf-8',errors='replace')
(out/'tests.log').write_text(res.stdout+res.stderr,encoding='utf-8')
print(res.stdout+res.stderr);res.check_returncode()
