#pragma once
#include <Arduino.h>
#include <SD_MMC.h>
#include <time.h>

// Structured diagnostics only: never tee Serial, requests, transcripts, URLs,
// credentials or server bodies into TF. All callers supply fixed event names.
class CamDailyLog {
 public:
  bool enabled=true;
  uint32_t dropped=0,written=0,ioFailures=0;
  static constexpr unsigned CAPACITY=24;
  static constexpr size_t FILE_LIMIT=1024U*1024U;
  struct Entry {uint32_t uptime,a,b,c;int64_t epoch;const char* event;const char* code;};
  void event(const char* name,const char* code,uint32_t a=0,uint32_t b=0,uint32_t c=0) {
    if(!enabled)return;
    if(count_==CAPACITY){++dropped;head_=(head_+1)%CAPACITY;--count_;}
    queue_[(head_+count_)%CAPACITY]={millis(),a,b,c,int64_t(time(nullptr)),name,code};++count_;
  }
  unsigned pending()const{return count_;}
  void tick(bool sdReady,bool idle,bool force=false) {
    if(!enabled || !sdReady || !idle)return;
    const uint32_t now=millis();
    if((retryAt_ && int32_t(now-retryAt_)<0) || (!force && now-lastTick_<250))return;
    lastTick_=now;
    if(!count_)return;
    const Entry& e=queue_[head_];char path[64];
    if(e.epoch>=1700000000) {
      const time_t epoch=time_t(e.epoch);struct tm local={};localtime_r(&epoch,&local);
      strftime(path,sizeof(path),"/logs/%Y%m%d.log",&local);
    } else snprintf(path,sizeof(path),"/logs/unsynced-%08lx.log",(unsigned long)bootId_);
    if(!SD_MMC.exists("/logs") && !SD_MMC.mkdir("/logs")){++ioFailures;retryAt_=now+30000;return;}
    File file=SD_MMC.open(path,FILE_APPEND);
    if(!file){++ioFailures;retryAt_=now+30000;return;}
    // Stop at the cap without deleting old logs or touching chat/media files.
    if(file.size()>=FILE_LIMIT){file.close();++dropped;head_=(head_+1)%CAPACITY;--count_;return;}
    char line[224];const int n=snprintf(line,sizeof(line),
      "epoch=%lld uptime_ms=%lu boot=%08lx event=%s code=%s a=%lu b=%lu c=%lu dropped=%lu\n",
      (long long)e.epoch,(unsigned long)e.uptime,(unsigned long)bootId_,e.event,e.code,
      (unsigned long)e.a,(unsigned long)e.b,(unsigned long)e.c,(unsigned long)dropped);
    const bool ok=n>0 && size_t(n)<sizeof(line) && file.write((const uint8_t*)line,size_t(n))==size_t(n);
    file.flush();file.close();
    if(!ok){++ioFailures;retryAt_=now+30000;return;}
    retryAt_=0;++written;head_=(head_+1)%CAPACITY;--count_;
  }
  void begin(uint32_t id){bootId_=id;event("boot","start");}
 private:
  Entry queue_[CAPACITY]={};unsigned head_=0,count_=0;
  uint32_t lastTick_=0,bootId_=0,retryAt_=0;
};
static CamDailyLog camDailyLog;

static const char* camLogErrorClass(const String& error) {
  // Classify locally, rather than copying arbitrary error text into a log.
  if(error.indexOf("upload")>=0)return "asr_upload";
  if(error.indexOf("ASR")>=0 || error.indexOf("IAT")>=0)return "asr";
  if(error.indexOf("JSON")>=0)return "json";
  if(error.indexOf("memory")>=0 || error.indexOf("allocation")>=0)return "memory";
  if(error.indexOf("TF")>=0 || error.indexOf("photo")>=0 || error.indexOf("image")>=0)return "image_storage";
  if(error.indexOf("Camera")>=0 || error.indexOf("camera")>=0)return "camera";
  if(error.indexOf("HTTP")>=0 || error.indexOf("http")>=0)return "http";
  return "other";
}
