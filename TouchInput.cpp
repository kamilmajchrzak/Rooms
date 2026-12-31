#include "TouchInput.hpp"

#include "VirtualDisplay.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

EM_JS(void, rooms_touch_install, (), {
    if (Module.roomsTouchInstalled) return;
    Module.roomsTouchInstalled = true;

    var canvas = document.getElementById('canvas');
    if (!canvas) return;

    var state = Module.roomsTouch = {
        active: false,
        id: -1,
        startWinX: 0,
        startWinY: 0,
        currentWinX: 0,
        currentWinY: 0,
        startClientX: 0,
        startClientY: 0,
        currentClientX: 0,
        currentClientY: 0,
        deltaCssX: 0,
        deltaCssY: 0,
        moveCss: 0,
        startMs: 0,
        lastTouchEndMs: -100000,
        downSerial: 0,
        tapSerial: 0,
        swipeSerial: 0,
        swipeDirX: 0,
        swipeDirY: 0,
        swipeConsumed: false,
        ignoreActive: false,
        suppressedId: -1,
        touchMode: false,
        mobile: false
    };

    var SWIPE_MIN_CSS = 20.0;
    var SWIPE_RATIO = 1.22;
    var SWIPE_RELEASE_RATIO = 1.08;

    var coarse = false;
    try {
        coarse = window.matchMedia && window.matchMedia('(pointer: coarse)').matches;
    } catch (e) {}
    var touchCapable = (navigator.maxTouchPoints || 0) > 0 || ('ontouchstart' in window);
    var minScreen = Math.min(window.screen ? window.screen.width : window.innerWidth,
                             window.screen ? window.screen.height : window.innerHeight);
    state.mobile = coarse || (touchCapable && minScreen <= 900);
    state.touchMode = state.mobile;

    function canvasPoint(clientX, clientY) {
        var rect = canvas.getBoundingClientRect();
        var sx = rect.width > 0 ? (canvas.width / rect.width) : 1;
        var sy = rect.height > 0 ? (canvas.height / rect.height) : 1;
        return { x: (clientX - rect.left) * sx, y: (clientY - rect.top) * sy };
    }

    function findTouch(list, id) {
        for (var i = 0; list && i < list.length; i++) {
            if (list[i].identifier === id) return list[i];
        }
        return null;
    }

    function updatePosition(t) {
        state.currentClientX = t.clientX;
        state.currentClientY = t.clientY;
        state.deltaCssX = t.clientX - state.startClientX;
        state.deltaCssY = t.clientY - state.startClientY;
        var dist = Math.sqrt(state.deltaCssX * state.deltaCssX + state.deltaCssY * state.deltaCssY);
        if (dist > state.moveCss) state.moveCss = dist;
        var p = canvasPoint(t.clientX, t.clientY);
        state.currentWinX = p.x;
        state.currentWinY = p.y;
    }

    // A single flick produces exactly one discrete move. Movement must be
    // clearly horizontal or vertical; the diagonal band is ignored so the
    // player never guesses between two directions.
    function trySwipe(force) {
        if (!state.active || state.swipeConsumed || state.ignoreActive) return;
        var dist = state.moveCss;
        if (dist < SWIPE_MIN_CSS) return;
        var dx = state.deltaCssX;
        var dy = state.deltaCssY;
        var adx = Math.abs(dx);
        var ady = Math.abs(dy);
        var ratio = force ? SWIPE_RELEASE_RATIO : SWIPE_RATIO;
        var horizontal = adx >= ady * ratio;
        var vertical = ady >= adx * ratio;
        if (!horizontal && !vertical) return;
        if (horizontal) {
            if (dx === 0) return;
            state.swipeDirX = dx > 0 ? 1 : -1;
            state.swipeDirY = 0;
        } else {
            if (dy === 0) return;
            state.swipeDirX = 0;
            state.swipeDirY = dy > 0 ? 1 : -1;
        }
        state.swipeConsumed = true;
        state.swipeSerial++;
    }

    canvas.addEventListener('touchstart', function (e) {
        try { canvas.focus({ preventScroll: true }); } catch (err) { try { canvas.focus(); } catch (err2) {} }
        if (!state.active && state.suppressedId === -1 && e.changedTouches && e.changedTouches.length > 0) {
            var t = e.changedTouches[0];
            state.active = true;
            state.id = t.identifier;
            state.startClientX = t.clientX;
            state.startClientY = t.clientY;
            state.currentClientX = t.clientX;
            state.currentClientY = t.clientY;
            state.deltaCssX = 0;
            state.deltaCssY = 0;
            state.moveCss = 0;
            state.startMs = performance.now();
            state.ignoreActive = false;
            state.swipeConsumed = false;
            var p = canvasPoint(t.clientX, t.clientY);
            state.startWinX = p.x;
            state.startWinY = p.y;
            state.currentWinX = p.x;
            state.currentWinY = p.y;
            state.downSerial++;
            state.touchMode = true;
        }
        e.preventDefault();
    }, { passive: false });

    canvas.addEventListener('touchmove', function (e) {
        if (state.active) {
            var t = findTouch(e.changedTouches, state.id);
            if (t) {
                updatePosition(t);
                trySwipe(false);
            }
        }
        e.preventDefault();
    }, { passive: false });

    function finishTouch(e, cancelled) {
        if (state.suppressedId !== -1 && findTouch(e.changedTouches, state.suppressedId)) {
            state.suppressedId = -1;
        }
        if (state.active) {
            var t = findTouch(e.changedTouches, state.id);
            if (t) {
                updatePosition(t);
                if (!cancelled) trySwipe(true);
            }
            if (t || e.type === 'touchcancel') {
                var duration = performance.now() - state.startMs;
                var wasTap = !cancelled && !state.swipeConsumed &&
                             !state.ignoreActive &&
                             state.moveCss <= 14.0 && duration <= 650.0;
                state.active = false;
                state.id = -1;
                state.lastTouchEndMs = performance.now();
                state.ignoreActive = false;
                state.swipeConsumed = false;
                if (wasTap) state.tapSerial++;
            }
        }
        e.preventDefault();
    }

    canvas.addEventListener('touchend', function (e) { finishTouch(e, false); }, { passive: false });
    canvas.addEventListener('touchcancel', function (e) { finishTouch(e, true); }, { passive: false });

    // Let a real mouse take over again on hybrid touch-screen laptops.
    canvas.addEventListener('mousemove', function (e) {
        if (state.active) return;
        var synthetic = false;
        if (e.sourceCapabilities && e.sourceCapabilities.firesTouchEvents) synthetic = true;
        if (performance.now() - state.lastTouchEndMs < 1000.0) synthetic = true;
        if (!synthetic) state.touchMode = false;
    }, { passive: true });

    function cancelActive() {
        if (state.active) {
            state.active = false;
            state.id = -1;
            state.ignoreActive = false;
            state.swipeConsumed = false;
        }
        state.suppressedId = -1;
    }
    window.addEventListener('blur', cancelActive);
    document.addEventListener('visibilitychange', function () {
        if (document.hidden) cancelActive();
    });
});

EM_JS(int, rooms_touch_active, (), {
    var s = Module.roomsTouch; return s && s.active ? 1 : 0;
});
EM_JS(int, rooms_touch_id, (), {
    var s = Module.roomsTouch; return s ? s.id : -1;
});
EM_JS(int, rooms_touch_down_serial, (), {
    var s = Module.roomsTouch; return s ? s.downSerial : 0;
});
EM_JS(int, rooms_touch_tap_serial, (), {
    var s = Module.roomsTouch; return s ? s.tapSerial : 0;
});
EM_JS(int, rooms_touch_swipe_serial, (), {
    var s = Module.roomsTouch; return s ? s.swipeSerial : 0;
});
EM_JS(int, rooms_touch_swipe_dir_x, (), {
    var s = Module.roomsTouch; return s ? s.swipeDirX : 0;
});
EM_JS(int, rooms_touch_swipe_dir_y, (), {
    var s = Module.roomsTouch; return s ? s.swipeDirY : 0;
});
EM_JS(float, rooms_touch_start_x, (), {
    var s = Module.roomsTouch; return s ? s.startWinX : 0;
});
EM_JS(float, rooms_touch_start_y, (), {
    var s = Module.roomsTouch; return s ? s.startWinY : 0;
});
EM_JS(float, rooms_touch_current_x, (), {
    var s = Module.roomsTouch; return s ? s.currentWinX : 0;
});
EM_JS(float, rooms_touch_current_y, (), {
    var s = Module.roomsTouch; return s ? s.currentWinY : 0;
});
EM_JS(float, rooms_touch_delta_css_x, (), {
    var s = Module.roomsTouch; return s ? s.deltaCssX : 0;
});
EM_JS(float, rooms_touch_delta_css_y, (), {
    var s = Module.roomsTouch; return s ? s.deltaCssY : 0;
});
EM_JS(float, rooms_touch_move_css, (), {
    var s = Module.roomsTouch; return s ? s.moveCss : 0;
});
EM_JS(int, rooms_touch_mode, (), {
    var s = Module.roomsTouch; return s && s.touchMode ? 1 : 0;
});
EM_JS(int, rooms_touch_mobile, (), {
    var s = Module.roomsTouch; return s && s.mobile ? 1 : 0;
});
EM_JS(void, rooms_touch_reset_for_new_game, (), {
    var s = Module.roomsTouch;
    if (!s) return;
    // A tap on START / YES / BACK can still be held down when the new Game is
    // constructed. Cancel that touch completely so it cannot swipe or rotate.
    s.suppressedId = s.active ? s.id : s.suppressedId;
    s.active = false;
    s.id = -1;
    s.ignoreActive = false;
    s.swipeConsumed = false;
    s.tapSerial = 0;
    s.swipeSerial = 0;
    s.swipeDirX = 0;
    s.swipeDirY = 0;
});
#endif

namespace touchinput {

void Initialize() {
#ifdef __EMSCRIPTEN__
    rooms_touch_install();
#endif
}

bool IsMobileLayout() {
#ifdef __EMSCRIPTEN__
    return rooms_touch_mobile() != 0;
#else
    return false;
#endif
}

bool IsTouchMode() {
#ifdef __EMSCRIPTEN__
    return rooms_touch_mode() != 0;
#else
    return false;
#endif
}

State ReadState() {
    State result;
#ifdef __EMSCRIPTEN__
    result.active = rooms_touch_active() != 0;
    result.id = rooms_touch_id();
    result.downSerial = rooms_touch_down_serial();
    result.tapSerial = rooms_touch_tap_serial();
    result.swipeSerial = rooms_touch_swipe_serial();
    result.swipeDirX = rooms_touch_swipe_dir_x();
    result.swipeDirY = rooms_touch_swipe_dir_y();
    result.deltaCssX = rooms_touch_delta_css_x();
    result.deltaCssY = rooms_touch_delta_css_y();
    result.moveCss = rooms_touch_move_css();
    const Vector2 startWindow = { rooms_touch_start_x(), rooms_touch_start_y() };
    const Vector2 currentWindow = { rooms_touch_current_x(), rooms_touch_current_y() };
    result.start = vdisplay::WindowToVirtual(startWindow);
    result.current = vdisplay::WindowToVirtual(currentWindow);
#endif
    return result;
}

void ResetForNewGame() {
#ifdef __EMSCRIPTEN__
    rooms_touch_reset_for_new_game();
#endif
}

} // namespace touchinput
