#pragma once
#include <atomic>
#include <type_traits>

#if defined(ARDUINO_ARCH_ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
static TaskHandle_t camUiOwner=nullptr;
static bool camHttpUiActive=false,camLlmNetworkWaiting=false;
static uint32_t camLlmWaitingSince=0,camBusyHeaderTicks=0;
static void camTickBusyUi();
struct CamHttpUiJob {
  void* operation=nullptr;int(*invoke)(void*)=nullptr;
  std::atomic<bool> done{false};int result=-1001;unsigned stackRemaining=0;
};
// Reserve one reusable worker stack. Per-audio-packet task creation leaves
// deferred-delete stacks behind when core 0 is busy and fragments internal RAM.
static StackType_t camHttpStack[8192/sizeof(StackType_t)];
static StaticTask_t camHttpTaskState;
static StaticQueue_t camHttpQueueState;
static uint8_t camHttpQueueStorage[sizeof(CamHttpUiJob*)];
static QueueHandle_t camHttpQueue=nullptr;static TaskHandle_t camHttpTask=nullptr;
static void camHttpUiWorker(void*) {
  CamHttpUiJob* job=nullptr;
  for(;;)if(xQueueReceive(camHttpQueue,&job,portMAX_DELAY)==pdTRUE && job) {
    job->result=job->invoke(job->operation);job->stackRemaining=uxTaskGetStackHighWaterMark(nullptr);
    job->done.store(true,std::memory_order_release);
  }
}
static bool camHttpUiBegin() {
  if(camHttpTask)return true;
  if(!camHttpQueue)camHttpQueue=xQueueCreateStatic(1,sizeof(CamHttpUiJob*),camHttpQueueStorage,&camHttpQueueState);
  if(!camHttpQueue)return false;
  camHttpTask=xTaskCreateStaticPinnedToCore(camHttpUiWorker,"va-http",sizeof(camHttpStack),nullptr,1,camHttpStack,&camHttpTaskState,0);
  return camHttpTask!=nullptr;
}
#endif

// HTTP/TLS ownership crosses tasks only at completion. Background health
// workers never call the GUI; only the registered UI task runs the heartbeat.
template<class Operation> static int camRunHttpWithUi(Operation&& operation,bool llmWaiting=false) {
#if defined(ARDUINO_ARCH_ESP32)
  if(!camUiOwner || xTaskGetCurrentTaskHandle()!=camUiOwner)return operation();
  using Callable=typename std::remove_reference<Operation>::type;
  CamHttpUiJob job;job.operation=&operation;
  job.invoke=[](void* context)->int{return (*static_cast<Callable*>(context))();};
  const uint32_t start=millis(),headerBefore=camBusyHeaderTicks;
  const bool previousWaiting=camLlmNetworkWaiting;const uint32_t previousSince=camLlmWaitingSince;
  camHttpUiActive=true;camLlmNetworkWaiting=llmWaiting;camLlmWaitingSince=start;
  CamHttpUiJob* queued=&job;
  const bool launched=camHttpUiBegin() && xQueueSend(camHttpQueue,&queued,0)==pdTRUE;
  if(launched)while(!job.done.load(std::memory_order_acquire)){camTickBusyUi();delay(5);yield();}
  // The worker keeps its stack; no idle-task reclamation delay is needed.
  camHttpUiActive=false;camLlmNetworkWaiting=previousWaiting;camLlmWaitingSince=previousSince;
  Serial.printf("[HTTP-UI] elapsed_ms=%lu header_ticks=%lu task_stack_remaining=%u result=%d\n",
      (unsigned long)(millis()-start),(unsigned long)(camBusyHeaderTicks-headerBefore),job.stackRemaining,job.result);
  return launched?job.result:-1001;
#else
  (void)llmWaiting;return operation();
#endif
}
