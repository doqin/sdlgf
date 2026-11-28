#pragma once
#include "sdlgf.h"
#include <string>
#include <vector>
#include <memory>

namespace Demo {
	// The big "chapter" card shown when a world is entered: the title is written out letter by
	// letter, a gold rule is drawn out from the centre underneath it, then the subtitle follows.
	// It holds, and leaves by drifting up and fading. Everything is by opacity and offset.
	class ChapterTitleUI {
	private:
		std::wstring mainTitle;
		std::wstring subTitle;
		float holdMs = 0.f;          // how long it stays fully written, after the enter timeline
		float elapsedMs = 0.f;       // along enter -> hold -> exit
		float enterMs = 0.f;         // length of the enter timeline, from the text lengths
		bool active = false;

		std::shared_ptr<sdlgf::FontSprite> fontSprite;

		// Per-letter layout, measured once in Show() at scale 1 (the font reports unscaled metrics).
		std::vector<float> titleX, subX;   // left edge of each letter
		std::vector<float> titleW, subW;   // width of each letter
		float titleTotalW = 0.f, subTotalW = 0.f, titleH = 0.f, subH = 0.f;

		sdlgf::Color titleColor;
		sdlgf::Color subColor;
		sdlgf::Color shadowColor;

		void Measure(const std::wstring& text, std::vector<float>& xs, std::vector<float>& ws, float& total, float& height);
		void DrawLine(sdlgf::Camera* uiCam, unsigned long long deltaTime, const std::wstring& text,
			const std::vector<float>& xs, float totalW, float y, float startMs, float perLetterMs,
			sdlgf::Color color, float exitAlpha, float exitDrift);

	public:
		ChapterTitleUI(std::shared_ptr<sdlgf::Font> font);

		void Show(const std::wstring& title, const std::wstring& sub, float duration, sdlgf::Color tColor, sdlgf::Color sColor, sdlgf::Color shColor);
		void Update(unsigned long long deltaTime);

		// `gd` draws the rule under the title; the letters go through the font sprite.
		void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCam, unsigned long long deltaTime);

		bool IsActive() const { return active; }
	};
}