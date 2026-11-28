#pragma once
#include "sdlgf.h"
#include <functional>

namespace Demo {
	// One transition for the whole game, drawn above every scene.
	//
	// Scenes ask for a transition instead of drawing their own, which is what makes it safe to
	// use: a Cover always ends with the screen completely shut, a Reveal always starts from a
	// shut screen, and holding in between is automatic. There is no way to play a reveal
	// backwards or to leave a sliver of the scene showing through.
	//
	// The visual is a stitched curtain: the screen closes like fabric being sewn shut across
	// its middle, with a gold thread running along the seam, and parts again when it is done.
	class ScreenTransition {
	public:
		static ScreenTransition& Get();

		/// Drives the animation. Called once per frame by Game, before anything draws.
		void Update(unsigned long long deltaTime);
		/// Draws the curtain over the play area (virtualWidth x virtualHeight, centred on the UI
		/// camera's origin); the letterbox bars are left alone. Call it after every scene has
		/// drawn. No-op when clear.
		void Draw(sdlgf::GraphicsDevice* graphicsDevice, const sdlgf::Camera& uiCamera,
			float virtualWidth, float virtualHeight);

		/// Safety net for covers nobody reveals. Call once per frame with the scene that is on
		/// screen. When the screen has been left shut and the scene underneath has since changed
		/// (a battle removed itself, the game fell back to the main menu, a loading screen ran
		/// and ended) it opens the screen again, so a caller that only knows how to cover can
		/// never strand the player behind a black screen. Waits while `loading` is true.
		void WatchScene(const void* currentScene, bool loading, unsigned long long deltaTime);

		/// Closes the screen, runs `swap` while it is fully shut, then opens it again. This is
		/// the whole scene-change gesture in one call.
		/// Returns false (and does nothing) when a transition is already running, so a double
		/// click cannot queue the same scene change twice.
		bool Play(std::function<void()> swap, float coverSeconds = 0.55f, float revealSeconds = 0.45f);
		/// Shorter variant for menus that open over the current scene (settings, shops, credits).
		bool PlayQuick(std::function<void()> swap) { return Play(std::move(swap), 0.38f, 0.36f); }
		/// Closes the screen and leaves it shut. onCovered runs when it is fully black.
		void Cover(float seconds, std::function<void()> onCovered = nullptr);
		/// Opens the screen. Safe to call when it is already open (it simply does nothing).
		void Reveal(float seconds, std::function<void()> onRevealed = nullptr);
		/// Jump to fully shut / fully open with no animation.
		void SnapCovered();
		void SnapClear();

		/// True while a Cover/Reveal/Play is running.
		bool IsBusy() const { return animating; }
		/// True while the screen is (or is heading to being) shut, so input can be swallowed.
		bool IsCovered() const { return amount >= 0.999f; }
		/// 0 = fully open, 1 = fully shut.
		float Amount() const { return amount; }

	private:
		ScreenTransition() = default;
		void AnimateTo(float target, float seconds, sdlgf::ease::Fn easing, std::function<void()> onArrive);

		float clock = 0.0f;           // ms, runs always: drives the shimmer on the held seam
		const void* watchedScene = nullptr;
		bool watching = false;        // a held cover is being watched for a scene change
		bool sceneChanged = false;
		float holdMs = 0.0f;

		float amount = 0.0f;          // 0 = clear, 1 = fully covered
		float fromAmount = 0.0f;
		float toAmount = 0.0f;
		float elapsed = 0.0f;
		float duration = 0.0f;        // ms
		bool animating = false;
		sdlgf::ease::Fn easing = sdlgf::ease::OutCubic;
		std::function<void()> onArrive;
	};
}
