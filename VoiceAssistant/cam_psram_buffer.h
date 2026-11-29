#pragma once
#include <Arduino.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#endif

// Arduino 3.3.8 exposes these setters to String subclasses. Move the buffer
// into a normal String; its destructor accepts memory from either heap.
// Use direct initialization: assigning an empty reserved String to an existing
// String invokes Arduino's reuse-capacity move and discards the new buffer.
static String camPsramBuffer(size_t capacity) {
#if defined(ARDUINO_ARCH_ESP32)
  class Buffer : public String {
   public:
    explicit Buffer(size_t bytes) {
      if(bytes==SIZE_MAX)return;
      char* memory=static_cast<char*>(heap_caps_malloc(bytes+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
      if(!memory)return;
      invalidate();setSSO(false);setBuffer(memory);setCapacity(bytes);setLen(0);
    }
  };
  Buffer buffer(capacity);
  return String(static_cast<String&&>(buffer));
#else
  String buffer;buffer.reserve(capacity);return buffer;
#endif
}
