#pragma once
#include "pch.h"
#include <string>

// Shared frame for the pause-menu tabs (Deck / Gear / Quest): a dark panel with a gold frame,
// rivets in the corners and a title bar, in the same language as the shop and tooltip panels.
namespace Demo::MenuPanel {
	constexpr sdlgf::Color GOLD = 0xFFD4A017;
	constexpr sdlgf::Color GOLD_BRIGHT = 0xFFFFD700;
	constexpr sdlgf::Color GOLD_DIM = 0xFF6E5A1E;
	constexpr sdlgf::Color RULE = 0xFF3A3A4E;
	constexpr sdlgf::Color CREAM = 0xFFF4F0DC;

	// Frame + fill + title bar. `y` is the top of the title bar, `headerH` its height.
	inline void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera& cam, sdlgf::FontSprite& fs,
		float x, float y, float w, float h, float headerH,
		const std::wstring& title, const std::wstring& rightText = L"", unsigned long long dt = 0)
	{
		gd->SetAlphaBlending(true);
		gd->DrawRectangle(cam, x + 5.0f, y + 6.0f, w, h, COLOR_ARGB(110, 0, 0, 0), true); // drop shadow
		gd->DrawRectangle(cam, x, y, w, h, COLOR_ARGB(238, 12, 13, 22), true);
		gd->DrawRectangle(cam, x + 3.0f, y + 3.0f, w - 6.0f, headerH - 5.0f, COLOR_ARGB(255, 30, 32, 54), true);
		gd->DrawRectangle(cam, x + 3.0f, y + 3.0f, w - 6.0f, 2.0f, COLOR_ARGB(40, 255, 255, 255), true); // bar highlight
		gd->SetAlphaBlending(false);

		// Title-bar underline (dim thick, bright thin).
		gd->DrawRectangle(cam, x + 3.0f, y + headerH - 2.0f, w - 6.0f, 2.0f, GOLD_DIM, true);
		gd->DrawRectangle(cam, x + 3.0f, y + headerH - 2.0f, w - 6.0f, 1.0f, GOLD, true);

		// Frame: dark outer line, 2 px gold.
		gd->DrawRectangle(cam, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, 0xFF000000, false);
		gd->DrawRectangle(cam, x, y, w, h, GOLD, false);
		gd->DrawRectangle(cam, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, GOLD_DIM, false);

		// Corner rivets.
		const float r = 6.0f;
		for (float cx : { x - 1.0f, x + w - r + 1.0f })
			for (float cy : { y - 1.0f, y + h - r + 1.0f }) {
				gd->DrawRectangle(cam, cx, cy, r, r, 0xFF000000, true);
				gd->DrawRectangle(cam, cx + 1.0f, cy + 1.0f, r - 2.0f, r - 2.0f, GOLD_BRIGHT, true);
			}

		// Title.
		const float scale = 1.2f;
		fs.Begin();
		fs.SetScale(scale, scale);
		fs.SetOutline(true, 0xFF000000, 3.f);
		fs.SetColor(GOLD_BRIGHT);
		fs.SetText(title);
		const float tw = fs.GetWidth() * scale;
		const float ty = y + 3.0f + (headerH - 5.0f - fs.GetHeight() * scale) / 2.0f;
		fs.SetPosition(x + (w - tw) / 2.0f, ty);
		fs.Draw(cam, dt);
		if (!rightText.empty()) {
			fs.SetScale(1.0f, 1.0f);
			fs.SetColor(0xFFB8B4A0);
			fs.SetText(rightText);
			fs.SetPosition(x + w - 16.0f - fs.GetWidth(), y + 3.0f + (headerH - 5.0f - fs.GetHeight()) / 2.0f);
			fs.Draw(cam, dt);
		}
		fs.End();
		fs.SetOutline(false);

		// Diamonds flanking the title.
		const float dy = y + 3.0f + (headerH - 5.0f) / 2.0f - 3.0f;
		for (float dx : { x + (w - tw) / 2.0f - 18.0f, x + (w + tw) / 2.0f + 12.0f }) {
			gd->DrawRectangle(cam, dx - 1.0f, dy - 1.0f, 8.0f, 8.0f, 0xFF000000, true);
			gd->DrawRectangle(cam, dx, dy, 6.0f, 6.0f, GOLD, true);
		}
	}
}
