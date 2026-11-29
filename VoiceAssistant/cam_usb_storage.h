#pragma once
#include <atomic>
// Native S3 USB only. CH340/UART cannot enumerate as a disk.
static std::atomic<bool> camUsbActive{false},camUsbRequested{false},camUsbExit{false};
// Authorization is RAM-only and consumed by one USB ownership session.
static std::atomic<bool> camUsbEditable{false};
static bool camUsbEditPending=false;
static uint32_t camUsbEditAskedAt=0;
static void camUsbExpireConfirmation() {
  if(camUsbEditPending && uint32_t(millis()-camUsbEditAskedAt)>=30000) {
    camUsbEditPending=false;Serial.println("[USB-TF] edit confirmation expired; mode remains read-only");
  }
}
#if SOC_USB_OTG_SUPPORTED && !ARDUINO_USB_MODE
#include <USB.h>
#include <USBMSC.h>
#include <ff.h>
#include <diskio.h>
static USBMSC camUsbDisk;
static SemaphoreHandle_t camUsbIoLock=nullptr;
static uint32_t camUsbSectors=0;
static int32_t camUsbRead(uint32_t lba,uint32_t offset,void* output,uint32_t size) {
  if(!camUsbActive || !camUsbIoLock || uint64_t(lba)*512+offset+size>uint64_t(camUsbSectors)*512 ||
      xSemaphoreTake(camUsbIoLock,pdMS_TO_TICKS(1000))!=pdTRUE)return -1;
  if(!camUsbActive){xSemaphoreGive(camUsbIoLock);return -1;}
  auto* target=static_cast<uint8_t*>(output);uint32_t copied=0;alignas(4) uint8_t sector[512];
  uint64_t position=uint64_t(lba)*512+offset;
  while(copied<size) {
    const uint32_t within=position%512,n=min<uint32_t>(512-within,size-copied);
    if(!SD_MMC.readRAW(sector,uint32_t(position/512)))break;
    memcpy(target+copied,sector+within,n);copied+=n;position+=n;
  }
  xSemaphoreGive(camUsbIoLock);return copied==size?int32_t(copied):-1;
}
static int32_t camUsbWrite(uint32_t lba,uint32_t offset,uint8_t* input,uint32_t size) {
  if(!camUsbActive || !camUsbEditable || !camUsbIoLock ||
      uint64_t(lba)*512+offset+size>uint64_t(camUsbSectors)*512 ||
      xSemaphoreTake(camUsbIoLock,pdMS_TO_TICKS(1000))!=pdTRUE)return -1;
  // Exit/revocation may have happened while this callback waited for the lock.
  if(!camUsbActive || !camUsbEditable){xSemaphoreGive(camUsbIoLock);return -1;}
  uint32_t copied=0;alignas(4) uint8_t sector[512];uint64_t position=uint64_t(lba)*512+offset;
  while(copied<size) {
    const uint32_t within=position%512,n=min<uint32_t>(512-within,size-copied);
    if((within || n<512) && !SD_MMC.readRAW(sector,uint32_t(position/512)))break;
    memcpy(sector+within,input+copied,n);
    if(!SD_MMC.writeRAW(sector,uint32_t(position/512)))break;
    copied+=n;position+=n;
  }
  xSemaphoreGive(camUsbIoLock);return copied==size?int32_t(copied):-1;
}
static bool camUsbStartStop(uint8_t,bool start,bool eject) {
  if(eject && !start){camUsbRequested=false;camUsbExit=true;}return true;
}
static void camUsbEvent(void*,esp_event_base_t base,int32_t id,void*) {
  if(base!=ARDUINO_USB_EVENTS)return;
  if(id==ARDUINO_USB_STARTED_EVENT)camUsbRequested=true;
  if(id==ARDUINO_USB_STOPPED_EVENT){camUsbRequested=false;camUsbExit=true;}
}
static void camUsbBegin() {
  camUsbIoLock=xSemaphoreCreateMutex();if(!camUsbIoLock)return;
  camUsbDisk.vendorID("ESP32");camUsbDisk.productID("CAM TF Disk");camUsbDisk.productRevision("0440");
  camUsbDisk.onRead(camUsbRead);camUsbDisk.onWrite(camUsbWrite);camUsbDisk.onStartStop(camUsbStartStop);
  camUsbDisk.isWritable(false);camUsbDisk.mediaPresent(false);camUsbDisk.begin(1,512);
  USB.productName("CAM VoiceAssistant TF");USB.onEvent(camUsbEvent);USB.begin();
}
static void camUsbLeave() {
  camUsbRequested=false;camUsbExit=false;camUsbEditPending=false;camUsbDisk.mediaPresent(false);
  if(!camUsbActive){camUsbEditable=false;camUsbDisk.isWritable(false);return;}
  // Serialize the last host read against return of filesystem ownership.
  if(xSemaphoreTake(camUsbIoLock,pdMS_TO_TICKS(1000))!=pdTRUE){camUsbExit=true;return;}
  const bool edited=camUsbEditable.load();camUsbActive=false;camUsbEditable=false;
  camUsbDisk.isWritable(false);xSemaphoreGive(camUsbIoLock);
  // FAT was detached before raw host I/O. Never reuse its cached FAT/free-space
  // state after edits; end() retires the old VFS allocation and driver too.
  SD_MMC.end();camSdReady=false;
  const bool mounted=camMountSd();camChatThumbInvalidate();camAlbumClear();
  camPhotoSequenceReady=false;
  // Reload TF-backed history before any later save can overwrite PC edits.
  // Identity mismatch keeps the old RAM copy and the existing write guard.
  if(edited && mounted && chatSessionOnTf() && chatStorageReady())loadChatHistoryIntoPsram();
  ++buttonUiGeneration;lastInteractionAt=millis();wakeFeedbackUntil=0;uiPage=UiPage::Page1;drawPage1();
  Serial.printf("[USB-TF] stopped remounted=%u previous_edit=%u mode=readonly\n",mounted,edited);
}
static void camUsbTick() {
  camUsbExpireConfirmation();
  if(camUsbExit){camUsbLeave();return;}
  if(camUsbActive || !camUsbRequested || camUsbEditPending)return;
  if(recording || stoppingRecording || asrSessionActive || asrConnected ||
      camQuestionPhotoCount() || camPhotoUiActive() || appState==AppState::Thinking || camHttpUiActive)return;
  if(!camSdReady || !camUsbIoLock)return;
  // Drain and retire the canceled probe here. Merely returning lets the normal
  // monitor immediately requeue it, starving USB ownership indefinitely.
  if(!camAcquireModelTransport())return;
  if(!saveChatHistory()) {
    // Export remains available even when saving needs the original card or free
    // space. Never allow host edits while an unsaved RAM history is retained.
    camUsbEditable=false;
    Serial.println("[USB-TF] chat save failed; entering READ-ONLY recovery export; RAM history retained");
  }
  camDailyLog.tick(camSdReady,true,true);camStopPreviewCamera();camAlbumClear();
  // numSectors() in Arduino-ESP32 is derived from FAT totalBytes(), excluding
  // partition overhead. MSC must advertise the physical whole-card capacity.
  const uint64_t sectors=SD_MMC.cardSize()/512;
  if(SD_MMC.sectorSize()!=512 || !sectors || sectors>UINT32_MAX)return;
  FATFS* fs=nullptr;DWORD freeClusters=0;
  // This project has one FAT volume (SD_MMC uses "0:" internally; SPIFFS is
  // separate). Detach FAT while retaining the SD driver for raw sector I/O.
  if(f_getfree("0:",&freeClusters,&fs)!=FR_OK || !fs || disk_ioctl(fs->pdrv,CTRL_SYNC,nullptr)!=RES_OK ||
      f_mount(nullptr,"0:",0)!=FR_OK) {
    camUsbRequested=false;camUsbEditable=false;
    Serial.println("[USB-TF] cannot sync/detach FAT; disk not exposed");return;
  }
  camSdReady=false;camUsbSectors=uint32_t(sectors);
  camUsbDisk.begin(camUsbSectors,512);camUsbDisk.isWritable(camUsbEditable.load());
  ++buttonUiGeneration;screenSleeping=false;applyBrightness();wakeFeedbackUntil=0;
  camUsbActive=true;camUsbDisk.mediaPresent(true);
  tft.fillScreen(TFT_BLACK);tft.setFont(&fonts::efontCN_16);tft.setTextColor(TFT_CYAN,TFT_BLACK);
  tft.setCursor(10,28);tft.print(camUsbEditable?uiText("TF 可编辑 U 盘模式","TF editable USB disk","TF editable USB disk"):uiText("TF 只读 U 盘模式","TF read-only USB disk","TF read-only USB disk"));
  tft.setCursor(10,70);tft.print(camUsbEditable?uiText("电脑可写入、删除文件","PC can write/delete files","PC can write/delete files"):uiText("电脑可查看、复制照片","View/copy photos on PC","View/copy photos on PC"));
  tft.setCursor(10,100);tft.print(uiText("板端写卡已暂停","Local card writes paused","Local card writes paused"));
  tft.setCursor(10,170);tft.print(uiText("安全弹出后按A退出","Eject on PC, then A:exit","Eject on PC, then A:exit"));
  Serial.printf("[USB-TF] started sectors=%lu read_only=%u local_io_paused=1 fat_detached=1\n",(unsigned long)camUsbSectors,!camUsbEditable.load());
}
#else
static void camUsbBegin(){}
static void camUsbTick(){camUsbExpireConfirmation();}
static void camUsbLeave(){camUsbRequested=false;camUsbExit=false;camUsbEditable=false;camUsbEditPending=false;}
#endif
static bool camUsbCommand(const String& line) {
  camUsbExpireConfirmation();
  if(line=="usb status") {Serial.printf("[USB-TF] native_otg=%u active=%u pending=%u readonly=%u confirm_pending=%u\n",unsigned(!ARDUINO_USB_MODE),unsigned(camUsbActive.load()),unsigned(camUsbRequested.load()),!camUsbEditable.load(),camUsbEditPending);return true;}
  if(line=="usb mode readonly" || line=="usb mode edit") {
    if(camUsbActive){Serial.println("[USB-TF] safely eject on PC and usb off before changing mode");return true;}
    camUsbEditPending=false;camUsbEditable=false;
    if(line=="usb mode readonly"){Serial.println("[USB-TF] mode=readonly");return true;}
#if SOC_USB_OTG_SUPPORTED && !ARDUINO_USB_MODE
    camUsbEditAskedAt=millis();camUsbEditPending=true;
    Serial.println(uiText("[USB-TF] 警告：编辑模式允许电脑写入、删除或格式化 TF 卡，可能丢失所有数据。请先备份。30 秒内输入 y 允许，n 取消；退出前先在电脑安全弹出。尚未开启。",
      "[USB-TF] WARNING: PC can write/delete/format the TF card; all data may be lost. Back up first. Type y within 30s to allow, n to cancel; safely eject before exit. Not enabled yet.",
      "[USB-TF] WARNING: PC can write/delete/format the TF card; all data may be lost. Back up first. Type y within 30s to allow, n to cancel; safely eject before exit. Not enabled yet."));
#else
    Serial.println("[USB-TF] requires TinyUSB USB-OTG build and native USB port");
#endif
    return true;
  }
  String reply=line;reply.trim();reply.toLowerCase();
  if(reply=="y" || reply=="n") {
    if(!camUsbEditPending){Serial.println("[USB-TF] no pending edit confirmation; mode unchanged");return true;}
    camUsbEditPending=false;
    if(reply=="y") {camUsbEditable=true;Serial.println("[USB-TF] mode=edit authorized for one session; usb on to enter");}
    else Serial.println("[USB-TF] canceled; mode=readonly");
    return true;
  }
  // A different command cancels the prompt; a later unrelated y must not grant
  // write access. usb status above is the only non-answer that retains it.
  camUsbEditPending=false;
  if(line=="usb on") {
#if SOC_USB_OTG_SUPPORTED && !ARDUINO_USB_MODE
    camUsbRequested=true;Serial.println("[USB-TF] requested; waiting for idle and TF; RAM drafts retained");
#else
    Serial.println("[USB-TF] requires TinyUSB USB-OTG build and native USB port");
#endif
    return true;
  }
  if(line=="usb off"){camUsbRequested=false;camUsbExit=true;return true;}
  return false;
}
