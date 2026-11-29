#pragma once
#include <Arduino.h>
#include <cstdlib>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif
static constexpr size_t CAM_SEARCH_BODY_LIMIT=98304;
static constexpr size_t CAM_SEARCH_RESULTS_PER_QUERY=12;
static constexpr size_t CAM_SEARCH_DIGEST_MAX_BYTES=12288;
static constexpr uint32_t CAM_SEARCH_BODY_TIMEOUT_MS=15000;
// Keep the wire body out of TLS's internal heap. No fallback to internal RAM
// on ESP32: allocation failure must remain recoverable, not starve the UI.
class CamSearchBuffer {
 public:
  CamSearchBuffer()=default;
  CamSearchBuffer(const CamSearchBuffer&)=delete;
  CamSearchBuffer& operator=(const CamSearchBuffer&)=delete;
  ~CamSearchBuffer(){free(data_);}
  size_t length()const{return length_;}
  const char* c_str()const{return data_?data_:"";}
  bool concat(const char* bytes,size_t count) {
    if(count>CAM_SEARCH_BODY_LIMIT-length_)return false;
    const size_t needed=length_+count+1;
    if(needed>capacity_) {
      const size_t next=min<size_t>(CAM_SEARCH_BODY_LIMIT+1,max<size_t>(needed,max<size_t>(1024,capacity_*2)));
#if defined(ARDUINO_ARCH_ESP32)
      void* grown=heap_caps_realloc(data_,next,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
      void* grown=realloc(data_,next);
#endif
      if(!grown)return false;
      data_=static_cast<char*>(grown);capacity_=next;
    }
    memcpy(data_+length_,bytes,count);length_+=count;data_[length_]=0;return true;
  }
 private:
  char* data_=nullptr;size_t length_=0,capacity_=0;
};
// HTTPClient decodes chunked transfer into this sink. A short write aborts
// oversized/slow responses, rather than allocating an unbounded getString().
class CamSearchBody:public Stream {
 public:
  CamSearchBuffer text;
  bool takeText(String& output){output="";return output.concat(text.c_str(),text.length());}
  bool rejected=false;
  bool (*cancelled)()=nullptr;
  uint32_t budgetMs=CAM_SEARCH_BODY_TIMEOUT_MS;
  uint32_t started=millis();
  size_t write(uint8_t byte)override{return write(&byte,1);}
  size_t write(const uint8_t* bytes,size_t count)override{
    if(rejected || (cancelled && cancelled()) || millis()-started>budgetMs || count>CAM_SEARCH_BODY_LIMIT-text.length()){
      rejected=true;return 0;
    }
    if(!text.concat((const char*)bytes,count)){rejected=true;return 0;}
    yield();return count;
  }
  int available()override{return 0;}
  int read()override{return -1;}
  int peek()override{return -1;}
  void flush()override{}
};
