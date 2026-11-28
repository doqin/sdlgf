#include "pch.h"
#include "TransitionCommand.h"
#include "Game.h"
#include "ScreenTransition.h"

namespace Demo {
    // Kept as the call sites' shape, but all it does now is ask the shared ScreenTransition for
    // a cover or a reveal. The curtain itself is drawn by Game::DrawOverlay, above every scene,
    // so a transition can never be hidden behind the scene that started it.
    TransitionCommand::TransitionCommand(Game* game, sdlgf::Camera* uiCamera, float duration, bool isTransitioningIn, int numPillars)
        : game(game), uiCamera(uiCamera), duration(duration), elapsedTime(0.0f), isTransitioningIn(isTransitioningIn), numPillars(numPillars)
    {
        screenWidth = game->GetVirtualWidth();
        screenHeight = game->GetVirtualHeight();
    }

    void TransitionCommand::Execute(unsigned long long deltaTime) {
        if (IsFinished()) return;

        auto& transition = ScreenTransition::Get();
        if (!started) {
            started = true;
            // true = close the screen, false = open it again. The manager refuses to play a
            // reveal while it is already open, so a stray one can no longer flicker the screen.
            if (isTransitioningIn) transition.Cover(duration);
            else transition.Reveal(duration);
        }

        elapsedTime += static_cast<float>(deltaTime) / 1000.0f;

        if (elapsedTime >= duration && !transition.IsBusy()) {
            MarkFinished();
            return;
        }
        // Belt and braces: a scene waiting on this must never be left waiting forever.
        if (elapsedTime >= duration + 0.5f) {
            MarkFinished();
        }
    }
}
