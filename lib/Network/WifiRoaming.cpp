#include <WiFi.h>

#include "Config.h"
#include "Grill.h"
#include "Network.h"
#include "Roaming.h"
#include "SharedLock.h"
#include "TlsGate.h"

// Moves to a stronger access point of the same network. Everything here runs in the webserver task.
namespace {
    Roaming roaming;
    bool    scanning = false;
    char    scan_ssid[33];

    void finish_scan(int found){
        scanning = false;
        const String current = WiFi.BSSIDstr();
        int current_rssi = WiFi.RSSI();     // when the scan missed it
        int best_other   = Roaming::NO_SIGNAL;
        String best_bssid;
        for(int i = 0; i < found; i++){
            if(WiFi.SSID(i) != scan_ssid){ continue; }
            if(WiFi.BSSIDstr(i) == current){ current_rssi = WiFi.RSSI(i); }
            else if(WiFi.RSSI(i) > best_other){ best_other = WiFi.RSSI(i); best_bssid = WiFi.BSSIDstr(i); }
        }
        WiFi.scanDelete();
        if(!grill::wifi_connected || !roaming.should_move(current_rssi, best_other)){ return; }

        Serial.printf("Roaming: %s (%d dBm) to %s (%d dBm)\n", current.c_str(), current_rssi, best_bssid.c_str(), best_other);
        // event_wifi_disconnected() reconnects, and a connect picks the strongest access point (see
        // connect_to_wifi()). Not tied to best_bssid, or the grill would be stuck when that one goes away.
        WiFi.disconnect();
    }
}

void loop_wifi_roaming(){
    static unsigned long last = 0;
    if(millis() - last < 1000){ return; }
    last = millis();

    if(scanning){
        const int found = WiFi.scanComplete();
        if(found != WIFI_SCAN_RUNNING){ finish_scan(found); }
        return;
    }

    const bool connected = grill::wifi_connected && grill::wifi_ip[0] != '\0';
    const bool busy = grill::alarm_sounding || grill::shutting_down.load() || tls::busy() || WiFi.softAPgetStationNum() > 0;
    if(!roaming.scan_due(millis(), connected, connected ? WiFi.RSSI() : 0, busy)){ return; }

    {
        SharedLock lock;
        strlcpy(scan_ssid, config::wifi_ssid.c_str(), sizeof(scan_ssid));
    }
    // Only this network, 120 ms per channel: about 2 seconds, in between the connection keeps working
    scanning = WiFi.scanNetworks(true, true, false, 120, 0, scan_ssid) == WIFI_SCAN_RUNNING;
}

void stop_roaming_scan(){
    if(!scanning){ return; }
    const unsigned long started = millis();
    while(WiFi.scanComplete() == WIFI_SCAN_RUNNING && millis() - started < 5000){ delay(50); }
    WiFi.scanDelete();
    scanning = false;
}
