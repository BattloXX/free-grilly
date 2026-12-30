#include <algorithm>
#include <esp_wifi.h>

// Arduino lets WiFi take up to 32 sending and 32 receiving buffers of about 1.6 KB from the heap: 100 KB,
// nearly all the grill has free. With a weak signal the packets pile up and nothing is left for the rest.
// Half of that is plenty for the web app, MQTT and a firmware upload. Linked in place of esp_wifi_init()
// with -Wl,--wrap in platformio.ini, because the framework has no setting for it.
constexpr int MAX_DYNAMIC_BUFFERS = 16;

extern "C" esp_err_t __real_esp_wifi_init(const wifi_init_config_t* config);

extern "C" esp_err_t __wrap_esp_wifi_init(const wifi_init_config_t* config){
    if(config == nullptr){ return __real_esp_wifi_init(config); }
    wifi_init_config_t limited = *config;
    limited.dynamic_rx_buf_num = std::min(limited.dynamic_rx_buf_num, MAX_DYNAMIC_BUFFERS);
    limited.dynamic_tx_buf_num = std::min(limited.dynamic_tx_buf_num, MAX_DYNAMIC_BUFFERS);
    return __real_esp_wifi_init(&limited);
}
