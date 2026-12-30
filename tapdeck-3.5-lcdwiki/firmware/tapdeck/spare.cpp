#include "spare.h"

#include <stdlib.h>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <sdkconfig.h>
#endif

volatile uint32_t* spare::take(size_t words) {
  void* p = nullptr;
#if defined(CONFIG_IDF_TARGET_ESP32)
  p = heap_caps_malloc(words * 4, MALLOC_CAP_EXEC | MALLOC_CAP_32BIT);
  if (p && ((uint32_t)p < 0x40080000 || (uint32_t)p >= 0x400A0000)) {     // it came out of the usual memory
    heap_caps_free(p);
    p = nullptr;
  }
#elif defined(ESP_PLATFORM)
  p = heap_caps_malloc(words * 4, MALLOC_CAP_SPIRAM);                       // plain malloc() would take the memory Wi-Fi and Bluetooth need
#endif
  if (!p) p = malloc(words * 4);
  volatile uint32_t* w = (volatile uint32_t*)p;                            // volatile: only whole words, see above
  for (size_t i = 0; w && i < words; i++) w[i] = 0;
  return w;
}

void spare::give(volatile uint32_t* p) {
#ifdef ESP_PLATFORM
  heap_caps_free((void*)p);
#else
  free((void*)p);
#endif
}
