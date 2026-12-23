#include "TlsGate.h"

#include <Arduino.h>
#include <atomic>
#include "esp_heap_caps.h"
#include "TlsBudget.h"

namespace tls {

namespace {
    SemaphoreHandle_t lock = nullptr;
    std::atomic<int> turns{0};
}

void setup(){
    if(lock == nullptr){ lock = xSemaphoreCreateMutex(); }
}

bool busy(){ return turns.load() > 0; }

Turn::Turn(const char* who, uint32_t wait_ms){
    // Without the lock (setup() not called) the connection goes ahead as before
    held_ = lock != nullptr && xSemaphoreTake(lock, pdMS_TO_TICKS(wait_ms)) == pdTRUE;
    if(lock != nullptr && !held_){ Serial.printf("TLS: %s waited %u ms for another connection, going ahead\n", who, (unsigned)wait_ms); }

    turns++;    // from here on others keep their memory use down
    delay(200); // the mqtt task gives its buffers back

    // A passing peak (a web page being served, a reconnect) is waited out instead of failing on it.
    // After HEAP_WAIT_MS it tries anyway, so the error still says what the memory looked like.
    size_t free_bytes = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    size_t largest    = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    for(uint32_t waited = 0; !heap_fits(free_bytes, largest) && waited < HEAP_WAIT_MS; waited += 500){
        delay(500);
        free_bytes = heap_caps_get_free_size(MALLOC_CAP_8BIT);
        largest    = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    }
    Serial.printf("TLS: %s connecting, free heap %u, largest block %u%s\n", who, (unsigned)free_bytes,
                  (unsigned)largest, heap_fits(free_bytes, largest) ? "" : " (too little, trying anyway)");
}

Turn::~Turn(){
    turns--;
    if(held_){ xSemaphoreGive(lock); }
}

}  // namespace tls
