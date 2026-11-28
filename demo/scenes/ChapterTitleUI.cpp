#include "pch.h"
#include "ChapterTitleUI.h"
#include <algorithm>
#include <cmath>

namespace Demo {
	namespace {
		constexpr float SCALE = 1.3f;
		constexpr float LINE_GAP = 12.0f;
		constexpr float TITLE_LETTER_MS = 30.0f;    // delay between letters of the title
		constexpr float SUB_LETTER_MS = 18.0f;
		constexpr float LETTER_IN_MS = 340.0f;      // how long one letter takes to arrive
		constexpr float LETTER_RISE_PX = 16.0f;     // letters rise this far into place
		constexpr float RULE_DELAY_MS = 260.0f;     // the rule starts once the title is under way
		constexpr float RULE_MS = 520.0f;
		constexpr float SUB_DELAY_MS = 380.0f;      // the subtitle starts this long after the title
		constexpr float EXIT_MS = 650.0f;
		constexpr float EXIT_DRIFT_PX = 14.0f;
		constexpr float RULE_H = 2.0f;
		constexpr sdlgf::Color RULE_COLOR = 0xFFFFC96B;

		// The caller's colours are RGB: the world scene passes the shadow as 0x000000, whose own
		// alpha byte is 0. Only the fade may decide the opacity, so the colour is made opaque first;
		// scaling its own alpha would make that outline invisible.
		sdlgf::Color WithAlpha(sdlgf::Color c, float a) {
			a = (std::max)(0.f, (std::min)(1.f, a));
			const unsigned alpha = static_cast<unsigned>(255.0f * a + 0.5f) & 0xFFu;
			return (c & 0x00FFFFFFu) | (alpha << 24);
		}
	}

	ChapterTitleUI::ChapterTitleUI(std::shared_ptr<sdlgf::Font> font)
		: titleColor(0xFFFFFFFF), subColor(0xFFFFFFFF), shadowColor(0xFF000000)
	{
		if (font) {
			fontSprite = std::make_shared<sdlgf::FontSprite>(font);
		}
	}

	void ChapterTitleUI::Measure(const std::wstring& text, std::vector<float>& xs, std::vector<float>& ws, float& total, float& height) {
		xs.clear();
		ws.clear();
		total = 0.f;
		height = 0.f;
		if (!fontSprite || text.empty()) return;
		fontSprite->SetText(text);
		total = static_cast<float>(fontSprite->GetWidth());
		height = static_cast<float>(fontSprite->GetHeight());
		// A letter sits where the text up to and including it ends, minus its own width. Measuring
		// the prefix that ends in the letter (never in a space) matters: the font trims trailing
		// spaces from a measured string, so a prefix ending in one would put the next word too far left.
		for (size_t i = 0; i < text.size(); ++i) {
			if (text[i] == L' ') {
				xs.push_back(0.f);
				ws.push_back(0.f);
				continue;
			}
			fontSprite->SetText(text.substr(0, i + 1));
			const float end = static_cast<float>(fontSprite->GetWidth());
			fontSprite->SetText(std::wstring(1, text[i]));
			const float w = static_cast<float>(fontSprite->GetWidth());
			xs.push_back(end - w);
			ws.push_back(w);
		}
	}

	void ChapterTitleUI::Show(const std::wstring& title, const std::wstring& sub, float duration, sdlgf::Color tColor, sdlgf::Color sColor, sdlgf::Color shColor) {
		mainTitle = title;
		subTitle = sub;
		holdMs = duration * 1000.0f;
		titleColor = tColor;
		subColor = sColor;
		shadowColor = shColor;

		Measure(mainTitle, titleX, titleW, titleTotalW, titleH);
		Measure(subTitle, subX, subW, subTotalW, subH);

		const float titleDone = static_cast<float>(mainTitle.size()) * TITLE_LETTER_MS + LETTER_IN_MS;
		const float subDone = SUB_DELAY_MS + static_cast<float>(subTitle.size()) * SUB_LETTER_MS + LETTER_IN_MS;
		enterMs = (std::max)(titleDone, subDone);

		elapsedMs = 0.0f;
		active = true;
	}

	void ChapterTitleUI::Update(unsigned long long deltaTime) {
		if (!active) return;
		elapsedMs += static_cast<float>(deltaTime);
		if (elapsedMs >= enterMs + holdMs + EXIT_MS) active = false;
	}

	void ChapterTitleUI::DrawLine(sdlgf::Camera* uiCam, unsigned long long deltaTime, const std::wstring& text,
		const std::vector<float>& xs, float totalW, float y, float startMs, float perLetterMs,
		sdlgf::Color color, float exitAlpha, float exitDrift)
	{
		const float left = -totalW * SCALE / 2.0f;
		for (size_t i = 0; i < text.size() && i < xs.size(); ++i) {
			if (text[i] == L' ') continue;
			const float p = sdlgf::ease::Clamp01((elapsedMs - startMs - static_cast<float>(i) * perLetterMs) / LETTER_IN_MS);
			if (p <= 0.f) continue;
			const float alpha = sdlgf::ease::OutQuad(p) * exitAlpha;
			const float rise = LETTER_RISE_PX * (1.0f - sdlgf::ease::OutCubic(p));
			fontSprite->SetText(std::wstring(1, text[i]));
			fontSprite->SetColor(WithAlpha(color, alpha));
			fontSprite->SetOutline(true, WithAlpha(shadowColor, alpha), 2.f);
			fontSprite->SetPosition(left + xs[i] * SCALE, y + rise - exitDrift);
			fontSprite->Draw(*uiCam, deltaTime);
		}
	}

	void ChapterTitleUI::Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCam, unsigned long long deltaTime) {
		if (!active || !fontSprite || !uiCam) return;

		// Leaving: everything drifts up and fades together.
		float exitAlpha = 1.0f, exitDrift = 0.0f;
		const float exitStart = enterMs + holdMs;
		if (elapsedMs > exitStart) {
			const float e = sdlgf::ease::Clamp01((elapsedMs - exitStart) / EXIT_MS);
			exitAlpha = 1.0f - sdlgf::ease::OutQuad(e);
			exitDrift = EXIT_DRIFT_PX * sdlgf::ease::InQuad(e);
		}
		if (exitAlpha <= 0.0f) return;

		const float th = titleH * SCALE, sh = subH * SCALE;
		const float totalH = th + LINE_GAP + sh;
		const float startY = -totalH / 2.0f;

		fontSprite->Begin();
		fontSprite->SetScale(SCALE);
		DrawLine(uiCam, deltaTime, mainTitle, titleX, titleTotalW, startY, 0.0f, TITLE_LETTER_MS,
			titleColor, exitAlpha, exitDrift);
		DrawLine(uiCam, deltaTime, subTitle, subX, subTotalW, startY + th + LINE_GAP, SUB_DELAY_MS, SUB_LETTER_MS,
			subColor, exitAlpha, exitDrift);
		fontSprite->End();
		fontSprite->SetOutline(false);

		// The rule runs out from the centre, between the two lines, as wide as the wider of them.
		const float ruleP = sdlgf::ease::OutCubic((elapsedMs - RULE_DELAY_MS) / RULE_MS);
		if (gd && ruleP > 0.f) {
			const float fullW = (std::max)(titleTotalW, subTotalW) * SCALE * 0.9f;
			const float w = fullW * ruleP;
			const float y = startY + th + (LINE_GAP - RULE_H) / 2.0f - exitDrift;
			gd->SetAlphaBlending(true);
			// A dark edge around the rule, like the letters', so it reads on any background.
			gd->DrawRectangle(*uiCam, -w / 2.0f - 2.0f, y - 2.0f, w + 4.0f, RULE_H + 4.0f, WithAlpha(shadowColor, exitAlpha), true);
			gd->DrawRectangle(*uiCam, -w / 2.0f, y, w, RULE_H, WithAlpha(RULE_COLOR, exitAlpha), true);
			gd->SetAlphaBlending(false);
		}
	}
}
