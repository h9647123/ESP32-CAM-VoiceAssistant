#pragma once
#include <WiFiClientSecure.h>
#include <time.h>
#include <mbedtls/platform.h>
#include <esp_heap_caps.h>
#include "cam_board.h"
#include "cam_psram_buffer.h"

// Only mbedTLS uses this allocator. Do not change the global malloc policy:
// Wi-Fi/PHY and camera DMA still require internal RAM. Large TLS record and
// certificate buffers are CPU-accessed and can live in the board's OPI PSRAM.
static void* camTlsCalloc(size_t count, size_t size) {
  if (size && count > SIZE_MAX / size) return nullptr;
  const size_t bytes=count*size;
  if (bytes>=4096 && psramFound()) {
    void* memory=heap_caps_calloc(count,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(memory)return memory;
  }
  return heap_caps_calloc(count,size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
}
static void camTlsMemoryBegin() {
  // Install once, before Wi-Fi or any TLS session; frees accept both heaps.
  const int result=mbedtls_platform_set_calloc_free(camTlsCalloc,heap_caps_free);
  Serial.printf("[CAM-TLS-MEM] allocator=%d large_buffers=psram trust=verified\n",result);
}

// Arduino ESP32 3.3.8 / ESP-IDF ships the Mozilla trust bundle in libmbedtls.
extern const uint8_t camCaBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t camCaBundleEnd[] asm("_binary_x509_crt_bundle_end");

static bool camEnsureTlsClock() {
#if CAM_TLS_DIAGNOSTIC_INSECURE
  return true;
#else
  if (time(nullptr) >= 1700000000) return true;
  configTime(8 * 3600, 0, "ntp.aliyun.com", "ntp1.aliyun.com", "pool.ntp.org");
  const uint32_t started = millis();
  while (time(nullptr) < 1700000000 && millis() - started < 12000) {
    delay(50);
    yield();
  }
  return time(nullptr) >= 1700000000;
#endif
}

static bool camConfigureTls(WiFiClientSecure& client) {
#if CAM_TLS_DIAGNOSTIC_INSECURE
  Serial.println("[CAM-TLS] DIAGNOSTIC ONLY: certificate verification disabled");
  client.setInsecure();
#else
  if (CAM_TLS_CA_PEM) client.setCACert(CAM_TLS_CA_PEM);
  else client.setCACertBundle(camCaBundleStart, camCaBundleEnd - camCaBundleStart);
#endif
  const bool clockReady = camEnsureTlsClock();
  if (!clockReady) Serial.println("[CAM-TLS] NTP failed; certificate verification remains required");
  return clockReady;
}
