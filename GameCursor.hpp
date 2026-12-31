#ifndef ROOMS_GAME_CURSOR_HPP
#define ROOMS_GAME_CURSOR_HPP

#include <raylib.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace gamecursor {

// Hides/shows the mouse cursor while playing. On the web raylib's HideCursor()
// sets an internal flag that makes it ignore mouse-move events (it expects
// pointer lock to be active). Since this game still tracks the absolute mouse
// position, update the canvas CSS cursor directly instead.
inline void SetVisible(bool visible) {
#ifdef __EMSCRIPTEN__
    EM_ASM({
        var canvas = document.getElementById('canvas');
        if (canvas) canvas.style.cursor = $0 ? 'default' : 'none';
    }, visible ? 1 : 0);
#else
    if (visible) ShowCursor();
    else HideCursor();
#endif
}

} // namespace gamecursor

#endif // ROOMS_GAME_CURSOR_HPP
