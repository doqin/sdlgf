#include "pch.h"
#include "TransitionCommand.h"
#include "Game.h"
#include <cstdio>
#include <cstdlib>

namespace Demo {
    // A wipe built from sheared bands: each band's leading edge is a diagonal instead of a
    // flat bar, the bands are staggered left to right, and the edge carries a short fade plus
    // a lit seam. The sheared edge is what makes it read as a shutter sweeping across the
    // screen rather than a row of rectangles growing.
    namespace {
        constexpr float SEAM_PX = 2.0f;         // lit line riding the leading edge
        constexpr float FADE_NEAR_PX = 10.0f;   // first soft step past the edge
        constexpr float FADE_FAR_PX = 26.0f;    // where the fade has fully died out
        constexpr float STRIP_PX = 8.0f;        // width of one draw column inside a band
        constexpr float STAGGER = 0.55f;        // how much of the timeline the stagger spans

        constexpr sdlgf::Color BAND_COLOR = 0xFF05060A;   // near-black, a touch of blue
        constexpr sdlgf::Color SEAM_COLOR = 0x66FFC96B;   // warm gold, the UI's trim colour
        constexpr sdlgf::Color FADE_NEAR_COLOR = 0x3C000000;
        constexpr sdlgf::Color FADE_FAR_COLOR = 0x14000000;
    }

    TransitionCommand::TransitionCommand(Game* game, sdlgf::Camera* uiCamera, float duration, bool isTransitioningIn, int numPillars)
        : game(game), uiCamera(uiCamera), duration(duration), elapsedTime(0.0f), isTransitioningIn(isTransitioningIn), numPillars(numPillars)
    {
        screenWidth = game->GetVirtualWidth();
        screenHeight = game->GetVirtualHeight();
        if (numPillars < 1) numPillars = 1;
    }

    void TransitionCommand::Execute(unsigned long long deltaTime) {
        if (IsFinished()) return;
        elapsedTime += static_cast<float>(deltaTime) / 1000.0f;
        if (elapsedTime >= duration) {
            elapsedTime = duration;
            MarkFinished();
        }

        const float progress = (duration > 0.0f) ? elapsedTime / duration : 1.0f;
        const float bandW = static_cast<float>(screenWidth) / static_cast<float>(numPillars);
        const float startX = -static_cast<float>(screenWidth) / 2.0f;
        const float startY = -static_cast<float>(screenHeight) / 2.0f;
        const float screenH = static_cast<float>(screenHeight);
        // The leading edge leans by about 4.5% of the screen height across one band's width.
        const float shear = screenH * 0.045f;

        auto gd = game->GetGraphicsDevice();
        gd->SetAlphaBlending(true);

        for (int i = 0; i < numPillars; ++i) {
            // Bands start left to right and overlap, so the wipe never stalls between steps.
            const float delay = (numPillars > 1)
                ? (static_cast<float>(i) / static_cast<float>(numPillars)) * STAGGER
                : 0.0f;
            float local = sdlgf::ease::Clamp01((progress - delay) / (1.0f - STAGGER));
            // Covering rushes in and settles; revealing hesitates, then sweeps away.
            local = isTransitioningIn ? sdlgf::ease::OutCubic(local) : sdlgf::ease::InOutCubic(local);
            if (local <= 0.0f) continue;

            const float covered = screenH * local;
            const float x0 = startX + static_cast<float>(i) * bandW;

            for (float x = x0; x < x0 + bandW; x += STRIP_PX) {
                const float w = (std::min)(STRIP_PX + 1.0f, x0 + bandW - x); // +1 overlaps the seam
                // 0 at the band's left edge, 1 at its right: the leading edge leans this way.
                const float u = (x - x0) / bandW;
                const float edge = (std::min)(screenH, covered + shear * (u - 0.5f));

                if (edge > 0.0f) {
                    gd->DrawRectangle(*uiCamera, x, startY, w, edge, BAND_COLOR, true);
                }

                const float seamY = startY + edge;
                if (seamY < startY + screenH) {
                    gd->DrawRectangle(*uiCamera, x, seamY - SEAM_PX, w, SEAM_PX, SEAM_COLOR, true);
                    gd->DrawRectangle(*uiCamera, x, seamY, w, FADE_NEAR_PX, FADE_NEAR_COLOR, true);
                    gd->DrawRectangle(*uiCamera, x, seamY + FADE_NEAR_PX, w, FADE_FAR_PX - FADE_NEAR_PX,
                        FADE_FAR_COLOR, true);
                }
            }
        }

        gd->SetAlphaBlending(false);
    }
}
