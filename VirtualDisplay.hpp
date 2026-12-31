#ifndef __VIRTUAL_DISPLAY_HPP__
#define __VIRTUAL_DISPLAY_HPP__

#include <algorithm>
#include <raylib.h>
#include <rlgl.h>

// The game is laid out in a fixed 1920x1080 virtual space. Each frame is
// rendered into a render texture whose size matches the selected resolution
// (letterboxing the 16:9 layout if needed) and then scaled into the real
// window. This makes resolution changes work both windowed and in fullscreen.
namespace vdisplay {

inline constexpr float kWidth = 1920.0f;
inline constexpr float kHeight = 1080.0f;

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

// The 16:9 game area inside the render target.
inline void InnerViewport(float &x, float &y, float &w, float &h) {
        const float targetW = static_cast<float>(gTargetWidth);
        const float targetH = static_cast<float>(gTargetHeight);
        const float scale = std::min(targetW / kWidth, targetH / kHeight);
        w = kWidth * scale;
        h = kHeight * scale;
        x = (targetW - w) * 0.5f;
        y = (targetH - h) * 0.5f;
}

inline Vector2 MousePosition() {
        const Rectangle dest = TargetDestinationRect();
        const Vector2 mouse = GetMousePosition();
        const float targetX = (mouse.x - dest.x) * (static_cast<float>(gTargetWidth) / dest.width);
        const float targetY = (mouse.y - dest.y) * (static_cast<float>(gTargetHeight) / dest.height);

        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        const float x = (targetX - ix) * (kWidth / iw);
        const float y = (targetY - iy) * (kHeight / ih);
        return {
                std::clamp(x, 0.0f, kWidth - 1.0f),
                std::clamp(y, 0.0f, kHeight - 1.0f)
        };
}

inline void WarpMouse(Vector2 virtualPosition) {
        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        const float targetX = ix + virtualPosition.x * (iw / kWidth);
        const float targetY = iy + virtualPosition.y * (ih / kHeight);
        const Rectangle dest = TargetDestinationRect();
        const float x = dest.x + targetX * (dest.width / static_cast<float>(gTargetWidth));
        const float y = dest.y + targetY * (dest.height / static_cast<float>(gTargetHeight));
        ::SetMousePosition(static_cast<int>(x), static_cast<int>(y));
}

inline void BeginVirtualView(RenderTexture2D target, Color clearColor) {
        SetTargetSize(target.texture.width, target.texture.height);
        BeginTextureMode(target);
        ClearBackground(clearColor);

        float ix = 0.0f, iy = 0.0f, iw = 1.0f, ih = 1.0f;
        InnerViewport(ix, iy, iw, ih);
        rlPushMatrix();
        rlTranslatef(ix, iy, 0.0f);
        rlScalef(iw / kWidth, ih / kHeight, 1.0f);
}

inline void EndVirtualView() {
        rlPopMatrix();
        EndTextureMode();
}

inline void Present(Texture2D texture) {
        SetTargetSize(texture.width, texture.height);
        ClearBackground(BLACK);
        const Rectangle source = {
                0.0f, 0.0f,
                static_cast<float>(texture.width),
                -static_cast<float>(texture.height)
        };
        DrawTexturePro(texture, source, TargetDestinationRect(), Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
}

} // namespace vdisplay

#endif
