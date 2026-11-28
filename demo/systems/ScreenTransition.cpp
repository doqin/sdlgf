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

	void ScreenTransition::Play(std::function<void()> swap, float coverSeconds, float revealSeconds)
	{
		if (animating) return;
		Cover(coverSeconds, [this, swap, revealSeconds]() {
			if (swap) swap();
			Reveal(revealSeconds);
			});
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

	void ScreenTransition::Draw(sdlgf::GraphicsDevice* graphicsDevice, const sdlgf::Camera& uiCamera)
	{
		if (!graphicsDevice || amount <= 0.0005f) return;

		// Work out how much virtual space the window actually shows. The UI camera is zoomed to
		// the letterbox scale, so dividing the output size by that zoom gives the true visible
		// half-extents - including the bars, which the curtain has to cover too.
		int outWidth = 0, outHeight = 0;
		graphicsDevice->GetOutputSize(outWidth, outHeight);
		if (outWidth <= 0 || outHeight <= 0) return;

		const float zoom = uiCamera.GetZoom() > 0.0001f ? uiCamera.GetZoom() : 1.0f;
		const float halfW = static_cast<float>(outWidth) / (2.0f * zoom) + 2.0f;
		const float halfH = static_cast<float>(outHeight) / (2.0f * zoom) + 2.0f;
		const float fullW = halfW * 2.0f;

		graphicsDevice->SetAlphaBlending(false);

		// Fully shut: one solid panel. This is the state a Cover is guaranteed to end in, and
		// the state a Reveal is guaranteed to start from, so there is never a strip left open.
		if (amount >= 0.999f) {
			graphicsDevice->DrawRectangle(uiCamera, -halfW, -halfH, fullW, halfH * 2.0f, CURTAIN_COLOR, true);
			return;
		}

		const int columns = static_cast<int>(std::ceil(fullW / COLUMN_PX));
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
				// Already sewn: a stitch lies on the closed fabric, so the thread visibly runs
				// behind the needle across everything the curtain has covered.
				graphicsDevice->DrawRectangle(uiCamera, x + ((i % 2) ? 3.0f : 0.0f),
					-1.5f, (i % 2) ? w * 0.5f : w, 3.0f, (i % 4) ? THREAD_COLOR : THREAD_DIM, true);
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
