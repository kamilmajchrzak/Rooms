#ifndef ROOMS_WEB_PLATFORM_HPP
#define ROOMS_WEB_PLATFORM_HPP

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

namespace webplatform {

// Mounts an IndexedDB-backed filesystem at /rooms_data so best times and saved
// .rooms levels survive page reloads in the browser.
EM_JS(void, rooms_mount_idbfs, (), {
    if (Module.roomsIdbfsMounted) return;
    Module.roomsIdbfsMounted = true;
    Module.roomsIdbfsLoaded = false;
    try {
        if (!FS.analyzePath('/rooms_data').exists) {
            FS.mkdir('/rooms_data');
        }
        FS.mount(IDBFS, {}, '/rooms_data');
        FS.syncfs(true, function (err) {
            if (err) console.warn('Rooms: failed to load saved data', err);
            Module.roomsIdbfsLoaded = true;
        });
    } catch (err) {
        console.warn('Rooms: persistent storage unavailable', err);
        Module.roomsIdbfsLoaded = true;
    }
});

EM_JS(int, rooms_idbfs_loaded, (), {
    return Module.roomsIdbfsLoaded ? 1 : 0;
});

EM_JS(void, rooms_sync_idbfs, (), {
    if (!Module.roomsIdbfsMounted) return;
    FS.syncfs(false, function (err) {
        if (err) console.warn('Rooms: failed to save data', err);
    });
});

inline void MountPersistence() {
    rooms_mount_idbfs();
}

inline bool PersistenceReady() {
    return rooms_idbfs_loaded() != 0;
}

inline void WaitForPersistence() {
    // Give IndexedDB a few seconds at most, then continue with empty storage.
    for (int i = 0; i < 500 && !PersistenceReady(); i++) {
        emscripten_sleep(10);
    }
}

inline void SyncPersistence() {
    rooms_sync_idbfs();
}


} // namespace webplatform

#else

namespace webplatform {

inline void MountPersistence() {}
inline bool PersistenceReady() { return true; }
inline void WaitForPersistence() {}
inline void SyncPersistence() {}


} // namespace webplatform

#endif // __EMSCRIPTEN__

#endif // ROOMS_WEB_PLATFORM_HPP
