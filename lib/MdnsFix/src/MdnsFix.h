#pragma once

// The mDNS component of the Arduino framework (ESP-IDF 4.4.7, prebuilt in libmdns.a) crashes in
// _mdns_remove_scheduled_answer(): when another device's packets confirm the only answer of a waiting
// packet twice, the second one reads q->answers although the list is empty by then. The function is
// static, so --wrap cannot reach it.
//
// src/mdns.c, mdns_private.h and mdns_networking.h are unchanged copies from esp-idf commit
// 38eeba213a (the one the framework was built from), apart from the check marked "Grilly+" in mdns.c.
// library.json turns the archive off, so this mdns.c is linked and the one in libmdns.a is not.
//
// Remove this library once the framework ships a fixed component. When the pinned platform changes,
// compare these files with the ESP-IDF version it uses.
