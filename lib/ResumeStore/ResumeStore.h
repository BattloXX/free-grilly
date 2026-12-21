#pragma once
#include "Resume.h"

// Keeps the resume snapshot (lib/Resume) in a file on the spare "spiffs" partition, mounted as
// LittleFS. A save goes to a temporary file that is then renamed, so a power loss during the write
// leaves the previous snapshot intact. Every call takes the store's own lock, so an erase never lands
// in the middle of a save.
namespace resume_store {
    // Mounts the partition, formatting it on first use. False when it can't be used.
    bool begin();

    // False when the partition can't be used, or after close(): a save would do nothing
    bool available();

    bool save(const resume::Snapshot& snapshot);

    // False when there is no snapshot, or it is unreadable or of another version (then it's removed)
    bool load(resume::Snapshot& snapshot);

    void erase();

    // Factory reset: erases the cook and refuses every save after it, until the restart
    void close();
}
