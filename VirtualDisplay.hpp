#ifndef __VIRTUAL_DISPLAY_HPP__
#define __VIRTUAL_DISPLAY_HPP__

#include <algorithm>
#include <raylib.h>
#include <rlgl.h>

#include "TouchInput.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// JS interop to get canvas scaling factor for proper DPI handling
// This addresses the ImGui issue #8733 where mouse coordinates need scaling
// due to CSS canvas sizing vs actual pixel size
// These functions are defined as static inline to avoid duplicate symbol errors
static inline float GetCanvasScaleX() {
    static float scaleX = 1.0f;
    static bool initialized = false;
    if (!initialized) {
        EM_ASM_ARGS({
            if (typeof Module !== 'undefined' && Module.canvas) {
                var canvas = Module.canvas;
                var scaleX = canvas.width / canvas.clientWidth;
                var scaleY = canvas.height / canvas.clientHeight;
                var avgScale = (scaleX + scaleY) * 0.5;
                $0 = avgScale;
            } else {
                $0 = 1.0;
            }
        }, &scaleX);
        initialized = true;
    }
    return scaleX;
}

static inline float GetCanvasScaleY() {
    static float scaleY = 1.0f;
    static bool initialized = false;
    if (!initialized) {
        EM_ASM_ARGS({
            if (typeof Module !== 'undefined' && Module.canvas) {
                var canvas = Module.canvas;
                var scaleY = canvas.height / canvas.clientHeight;
                $0 = scaleY;
            } else {
                $0 = 1.0;
            }
        }, &scaleY);
        initialized = true;
    }
    return scaleY;
}
#endif

// The game is laid out in a virtual space matching the screen orientation:
// 1920x1080 in landscape and 1080x1920 in portrait. Each frame is rendered
// into a render texture whose size matches the selected resolution in the
// current orientation, then scaled into the real window. This makes
// resolution changes, fullscreen and phone rotation work consistently.
namespace vdisplay {

inline bool IsPortrait() {
        return GetScreenWidth() < GetScreenHeight() && touchinput::IsMobileLayout();
}

inline float Width() {
        return IsPortrait() ? 1080.0f : 1920.0f;
}

inline float Height() {
        return IsPortrait() ? 1920.0f : 1080.0f;
}

inline int gTargetWidth = 1920;
inline int gTargetHeight = 1080;

inline void SetTargetSize(int width, int height) {
        gTargetWidth = std::max(width, 1);
        gTargetHeight = std::max(height, 1);
}

// Destination rectangle of the full render target inside the real window,
// preserving the target's aspect ratio.
inline Rectangle TargetDestinationRect() {
        const float winW = static_cast<float>(std::max(GetScreenWidth(), 1));
        const float winH = static_cast<float>(std::max(GetScreenHeight(), 1));
        const float targetW = static_cast<float>(gTargetWidth);
        const float targetH = static_cast<float>(gTargetHeight);
        const float scale = std::min(winW / targetW, winH / targetH);
        const float w = targetW * scale;
        const float h = targetH * scale;
        return { (winW - w) * 0.5f, (winH - h) * 0.5f, w, h };
}

// The virtual game area inside the render target.
inline void InnerViewport(float &x, float &y, float &w, float &h) {
        const float virtualW = Width();
        const float virtualH = Height();
        const float targetW = static_cast<float>(gTargetWidth);
        const float targetH = static_cast<float>(gTargetHeight);
        const float scale = std::min(targetW / virtualW, targetH / virtualH);
        w = virtualW * scale;
        h = virtualH * scale;
        x = (targetW - w) * 0.5f;
        y = (targetH - h) * 0.5f;
}

// Converts a raw window/screen coordinate (as returned by GetMousePosition or
// a touch callback) into the current virtual layout.
inline Vector2 WindowToVirtual(Vector2 windowPosition) {
        const Rectangle dest = TargetDestinationRect();
        
#ifdef __EMSCRIPTEN__
        // Get canvas scaling factor to handle DPI scaling issues
        // This addresses the ImGui issue #8733 where mouse coordinates need scaling
        // due to CSS canvas sizing vs actual pixel size
        const float scaleX = GetCanvasScaleX();
        const float scaleY = GetCanvasScaleY();
        // Scale window position to canvas pixel coordinates
        const float scaledX = windowPosition.x * scaleX;
        const float scaledY = windowPosition.y * scaleY;
        
        const float targetX = (scaledX - dest.x) *
                              (static_cast<float>(gTargetWidth) / dest.width);
        const float targetY = (scaledY - dest.y) *
                              (static_cast<float>(gTargetHeight) / dest.height);
#else
        const float targetX = (windowPosition.x - dest.x) *
                              (static_cast<float>(gTargetWidth) / dest.width);
        const float targetY = (windowPosition.y - dest.y) *
                              (static_cast<float>(gTargetHeight) / dest.height);
#endif

        const float virtualW = Width();
        const float virtualH = Height();
        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        const float x = (targetX - ix) * (virtualW / iw);
        const float y = (targetY - iy) * (virtualH / ih);
        
        return {
                std::clamp(x, 0.0f, virtualW - 1.0f),
                std::clamp(y, 0.0f, virtualH - 1.0f)
        };
}

inline Vector2 MousePosition() {
        return WindowToVirtual(GetMousePosition());
}

inline void WarpMouse(Vector2 virtualPosition) {
        const float virtualW = Width();
        const float virtualH = Height();
        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        const float targetX = ix + virtualPosition.x * (iw / virtualW);
        const float targetY = iy + virtualPosition.y * (ih / virtualH);
        const Rectangle dest = TargetDestinationRect();
        const float x = dest.x + targetX * (dest.width / static_cast<float>(gTargetWidth));
        const float y = dest.y + targetY * (dest.height / static_cast<float>(gTargetHeight));
        
#ifdef __EMSCRIPTEN__
        // Apply inverse scaling for web builds to handle DPI scaling
        const float scaleX = GetCanvasScaleX();
        const float scaleY = GetCanvasScaleY();
        const float unscaledX = x / scaleX;
        const float unscaledY = y / scaleY;
        ::SetMousePosition(static_cast<int>(unscaledX), static_cast<int>(unscaledY));
#else
        ::SetMousePosition(static_cast<int>(x), static_cast<int>(y));
#endif
}

inline void BeginVirtualView(RenderTexture2D target, Color clearColor) {
        SetTargetSize(target.texture.width, target.texture.height);
        BeginTextureMode(target);
        ClearBackground(clearColor);

        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        rlPushMatrix();
        rlTranslatef(ix, iy, 0.0f);
        rlScalef(iw / Width(), ih / Height(), 1.0f);
}

inline void EndVirtualView() {
        rlPopMatrix();
        EndTextureMode();
}

inline void Present(Texture2D texture, Color clearColor = BLACK) {
        SetTargetSize(texture.width, texture.height);
        ClearBackground(clearColor);
        const Rectangle source = {
                0.0f, 0.0f,
                static_cast<float>(texture.width),
                -static_cast<float>(texture.height)
        };
        DrawTexturePro(texture, source, TargetDestinationRect(), Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
}

} // namespace vdisplay

#endif
