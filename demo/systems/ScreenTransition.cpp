#include "pch.h"
#include "ScreenTransition.h"

namespace Demo {
	namespace {
		// --- Look ------------------------------------------------------------------
		// The curtain is near-black with a faint violet cast so it still reads as a surface
		// against the game's black backgrounds, and the thread is the UI's gold trim colour.
		constexpr sdlgf::Color CURTAIN_COLOR = 0xFF0C0A14;
		constexpr sdlgf::Color CURTAIN_LIP = 0xFF241C36;   // the turned edge of the fabric
		constexpr sdlgf::Color CURTAIN_LIP_LIGHT = 0xFF221B33;
		constexpr sdlgf::Color THREAD_COLOR = 0xFFFFC96B;
		constexpr sdlgf::Color THREAD_DIM = 0xFF8A6631;
		constexpr sdlgf::Color KNOT_COLOR = 0xFFFFEBB8;

		constexpr float COLUMN_PX = 14.0f;   // one fabric panel strip
		constexpr float LAG = 0.32f;         // how far the right edge trails the left
		constexpr float SEAM_WOBBLE = 5.0f;  // the seam is hand-sewn, not ruler-straight
		constexpr float LIP_PX = 3.0f;
		constexpr float SEAM_STITCH_PX = 90.0f; // the thread bridges the gap once it is this narrow
	}

	ScreenTransition& ScreenTransition::Get()
	{
		static ScreenTransition instance;
		return instance;
	}

	void ScreenTransition::AnimateTo(float target, float seconds, sdlgf::ease::Fn fn, std::function<void()> onArrive)
	{
		// Re-targeting mid-flight would fight whatever is already animating (a reveal started
		// while a cover is still running, say), so the running gesture wins.
		if (animating) return;
		fromAmount = amount;
		toAmount = target;
		elapsed = 0.0f;
		duration = (std::max)(0.0f, seconds) * 1000.0f;
		easing = fn ? fn : sdlgf::ease::OutCubic;
		this->onArrive = std::move(onArrive);
		if (duration <= 0.0f) {
			amount = target;
			animating = false;
			if (this->onArrive) { auto cb = std::move(this->onArrive); this->onArrive = nullptr; cb(); }
			return;
		}
		animating = true;
	}

	void ScreenTransition::Cover(float seconds, std::function<void()> onCovered)
	{
		AnimateTo(1.0f, seconds, sdlgf::ease::OutCubic, std::move(onCovered));
	}

	void ScreenTransition::Reveal(float seconds, std::function<void()> onRevealed)
	{
		// Already open: nothing to reveal. Without this the caller would sit and wait for an
		// animation that has nowhere to go.
		if (amount <= 0.0005f) {
			if (onRevealed) onRevealed();
			return;
		}
		AnimateTo(0.0f, seconds, sdlgf::ease::InOutCubic, std::move(onRevealed));
	}

	bool ScreenTransition::Play(std::function<void()> swap, float coverSeconds, float revealSeconds)
	{
		if (animating) return false;
		Cover(coverSeconds, [this, swap, revealSeconds]() {
			if (swap) swap();
			Reveal(revealSeconds);
			});
		return true;
	}

	void ScreenTransition::WatchScene(const void* currentScene, bool loading, unsigned long long deltaTime)
	{
		// Only a cover that has finished and is simply being held is watched. A cover or reveal
		// still running, or a screen that is open, resets the watch.
		if (animating || amount < 0.999f) {
			watching = false;
			sceneChanged = false;
			holdMs = 0.0f;
			return;
		}
		if (!watching) {
			watching = true;
			watchedScene = currentScene;
			sceneChanged = false;
			holdMs = 0.0f;
			return;
		}
		// A loading screen counts as a change even if the same scene is on screen again
		// afterwards, and the screen stays shut for as long as it runs.
		if (loading) { sceneChanged = true; holdMs = 0.0f; return; }
		if (currentScene != watchedScene) sceneChanged = true;
		if (!sceneChanged) return;

		// Give the new scene a beat to put its own reveal in first; whichever comes first wins.
		holdMs += static_cast<float>(deltaTime);
		if (holdMs >= 140.0f) {
			watching = false;
			Reveal(0.5f);
		}
	}

	void ScreenTransition::SnapCovered()
	{
		animating = false;
		amount = fromAmount = toAmount = 1.0f;
		onArrive = nullptr;
	}

	void ScreenTransition::SnapClear()
	{
		animating = false;
		amount = fromAmount = toAmount = 0.0f;
		onArrive = nullptr;
	}

	void ScreenTransition::Update(unsigned long long deltaTime)
	{
		clock += static_cast<float>(deltaTime);
		if (!animating) return;
		elapsed += static_cast<float>(deltaTime);
		if (elapsed >= duration) {
			amount = toAmount;
			animating = false;
			if (onArrive) {
				auto cb = std::move(onArrive);
				onArrive = nullptr;
				cb();
			}
			return;
		}
		amount = fromAmount + (toAmount - fromAmount) * easing(elapsed / duration);
	}

	namespace {
		sdlgf::Color Mix(sdlgf::Color a, sdlgf::Color b, float t)
		{
			t = sdlgf::ease::Clamp01(t);
			auto ch = [&](int shift) {
				const float ca = static_cast<float>((a >> shift) & 0xFF);
				const float cb = static_cast<float>((b >> shift) & 0xFF);
				return static_cast<unsigned>(ca + (cb - ca) * t + 0.5f) & 0xFFu;
			};
			return 0xFF000000u | (ch(16) << 16) | (ch(8) << 8) | ch(0);
		}
	}

	void ScreenTransition::Draw(sdlgf::GraphicsDevice* graphicsDevice, const sdlgf::Camera& uiCamera,
		float virtualWidth, float virtualHeight)
	{
		if (!graphicsDevice || amount <= 0.0005f) return;

		// The play area only. The window's letterbox bars are outside it and stay untouched.
		const float halfW = virtualWidth * 0.5f;
		const float halfH = virtualHeight * 0.5f;
		const float fullW = virtualWidth;

		graphicsDevice->SetAlphaBlending(false);

		const int columns = static_cast<int>(std::ceil(fullW / COLUMN_PX));

		// A highlight that runs along the finished seam, so a screen held shut - a loading
		// screen, say - still looks like cloth with a live thread in it rather than a dead fill.
		const float pulseSpan = fullW + 260.0f;
		const float pulseX = -halfW - 130.0f + std::fmod(clock * 0.32f, pulseSpan);
		auto drawSeamStitch = [&](int i, float x, float w) {
			const float shimmer = 1.0f - sdlgf::ease::Clamp01(std::fabs(x + w * 0.5f - pulseX) / 120.0f);
			const sdlgf::Color base = (i % 4) ? THREAD_COLOR : THREAD_DIM;
			const sdlgf::Color lit = Mix(base, KNOT_COLOR, shimmer);
			graphicsDevice->DrawRectangle(uiCamera, x + ((i % 2) ? 3.0f : 0.0f), -1.5f,
				(i % 2) ? w * 0.5f : w, 3.0f, lit, true);
		};

		// Fully shut: one solid panel with the seam across its middle. A Cover always ends in
		// this state and a Reveal always starts from it, so nothing is ever left open and the
		// seam is continuous with the cover that closed it and the reveal that will open it.
		if (amount >= 0.999f) {
			graphicsDevice->DrawRectangle(uiCamera, -halfW, -halfH, fullW, virtualHeight, CURTAIN_COLOR, true);
			graphicsDevice->DrawRectangle(uiCamera, -halfW, -LIP_PX - 1.5f, fullW, LIP_PX, CURTAIN_LIP, true);
			graphicsDevice->DrawRectangle(uiCamera, -halfW, 1.5f, fullW, LIP_PX, CURTAIN_LIP, true);
			for (int i = 0; i < columns; ++i) {
				const float x = -halfW + static_cast<float>(i) * COLUMN_PX;
				drawSeamStitch(i, x, (std::min)(COLUMN_PX + 1.0f, -halfW + fullW - x));
			}
			return;
		}

		float closingEdgeX = -halfW;
		float closingEdgeY = 0.0f;
		bool foundEdge = false;

		for (int i = 0; i < columns; ++i) {
			const float x = -halfW + static_cast<float>(i) * COLUMN_PX;
			const float w = (std::min)(COLUMN_PX + 1.0f, -halfW + fullW - x);
			const float xn = (static_cast<float>(i) + 0.5f) / static_cast<float>(columns);
			// Each column trails the one before it, so the screen is sewn shut from left to
			// right rather than all at once.
			const float local = sdlgf::ease::Clamp01((amount - xn * LAG) / (1.0f - LAG));
			if (local <= 0.0f) continue;

			// Both halves close towards the middle of the screen and meet there.
			const float wobble = std::sin(xn * 7.0f) * SEAM_WOBBLE * local;
			const float topH = (std::max)(0.0f, halfH * local + wobble);
			const float bottomH = (std::max)(0.0f, halfH * local - wobble);

			graphicsDevice->DrawRectangle(uiCamera, x, -halfH, w, topH, CURTAIN_COLOR, true);
			graphicsDevice->DrawRectangle(uiCamera, x, halfH - bottomH, w, bottomH, CURTAIN_COLOR, true);

			const float seamTopY = -halfH + topH;
			const float seamBottomY = halfH - bottomH;
			const float gap = seamBottomY - seamTopY;

			// The turned edge of the fabric, so the curtain reads as cloth and not as a mask.
			if (topH > LIP_PX) {
				graphicsDevice->DrawRectangle(uiCamera, x, seamTopY - LIP_PX, w, LIP_PX, CURTAIN_LIP, true);
			}
			if (bottomH > LIP_PX) {
				graphicsDevice->DrawRectangle(uiCamera, x, seamBottomY, w, LIP_PX, CURTAIN_LIP, true);
			}

			if (local >= 0.995f) {
				// Already sewn: the stitch lies on the closed fabric behind the needle.
				drawSeamStitch(i, x, w);
			}
			else if (gap > 0.0f && gap < SEAM_STITCH_PX) {
				// Still open, but close enough that the thread spans the gap.
				const float threadY = seamTopY + gap * 0.5f;
				graphicsDevice->DrawRectangle(uiCamera, x, threadY - 1.0f, w, 2.0f,
					(i % 2) ? THREAD_DIM : THREAD_COLOR, true);
			}

			if (!foundEdge && local < 0.995f) {
				closingEdgeX = x;
				closingEdgeY = (seamTopY + seamBottomY) * 0.5f;
				foundEdge = true;
			}
		}

		// The needle sits at the point the seam is currently being stitched.
		if (foundEdge) {
			graphicsDevice->DrawRectangle(uiCamera, closingEdgeX - 2.0f, closingEdgeY - 9.0f,
				4.0f, 18.0f, THREAD_COLOR, true);
			graphicsDevice->DrawRectangle(uiCamera, closingEdgeX - 1.0f, closingEdgeY - 7.0f,
				2.0f, 4.0f, KNOT_COLOR, true);
		}
	}
}
