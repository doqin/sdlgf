#include "pch.h"
#include "QuestPointerHUD.h"
#include "LocalizationManager.h"
#include <algorithm>
#include <cmath>

namespace {
	constexpr sdlgf::Color PANEL_BG = 0xDD141410;
	constexpr sdlgf::Color GOLD = 0xFFFFD700;
	constexpr sdlgf::Color CYAN = 0xFF4DEBFF;
	constexpr sdlgf::Color DIM = 0xFFB8B4A0;
	constexpr float PILL_H = 34.f;
	constexpr float PILL_PAD_X = 12.f;
	constexpr float EDGE_MARGIN = 34.f;  // leaves room for the arrow outside the pill
	// Keep clear of the other corner HUD (virtual 960x720): the quest panel (top-left), the minimap
	// (top-right) and the player panel (bottom-centre).
	constexpr float TOP_INSET = 70.f;
	constexpr float MINIMAP_W = 150.f, MINIMAP_H = 156.f;
	constexpr float PLAYER_HUD_HALF_W = 90.f, PLAYER_HUD_H = 190.f;
	constexpr float FADE_MS = 240.f;
	constexpr float PX_PER_UNIT = 16.f;  // one map tile

	sdlgf::Color WithAlpha(sdlgf::Color c, float a) {
		a = (std::max)(0.f, (std::min)(1.f, a));
		const unsigned alpha = static_cast<unsigned>(static_cast<float>(c >> 24) * a + 0.5f) & 0xFFu;
		return (c & 0x00FFFFFFu) | (alpha << 24);
	}
}

void Demo::QuestPointerHUD::Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCamera, const sdlgf::Camera& worldCamera,
								 float virtualW, float virtualH, float playerX, float playerY,
								 const std::vector<Target>& targets, bool visible,
								 std::shared_ptr<sdlgf::Font> font, unsigned long long deltaTime) {
	if (!gd || !uiCamera || !font) return;
	if (!fontSprite || fontOwner.get() != font.get()) {
		fontOwner = font;
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);
	}
	const float dt = static_cast<float>(deltaTime);
	clockMs += dt;

	const float halfW = virtualW / 2.f;
	const float halfH = virtualH / 2.f;
	const float zoom = worldCamera.GetZoom();
	const auto camPos = worldCamera.GetPosition();

	// Fade everything not wanted this frame, drop what has faded out
	std::map<std::string, const Target*> wanted;
	for (const auto& t : targets) {
		const float ux = (t.worldX - camPos.x) * zoom;
		const float uy = (t.worldY - camPos.y) * zoom;
		const bool onScreen = std::fabs(ux) <= halfW && std::fabs(uy) <= halfH;
		if (visible && !onScreen) wanted[t.questId] = &t;
	}
	for (auto it = appear.begin(); it != appear.end();) {
		const bool want = wanted.count(it->first) > 0;
		it->second = sdlgf::MoveToward(it->second, want ? 1.f : 0.f, dt / FADE_MS);
		if (!want && it->second <= 0.f) it = appear.erase(it);
		else ++it;
	}
	for (const auto& kv : wanted) appear.emplace(kv.first, 0.f);

	gd->SetAlphaBlending(true);
	int slot = 0;
	for (const auto& t : targets) {
		auto ap = appear.find(t.questId);
		if (ap == appear.end() || ap->second <= 0.f) continue;
		const float e = sdlgf::ease::OutCubic(ap->second);
		const float a = sdlgf::ease::OutQuad(ap->second);

		const float ux = (t.worldX - camPos.x) * zoom;
		const float uy = (t.worldY - camPos.y) * zoom;
		const float len = (std::max)(1.f, std::sqrt(ux * ux + uy * uy));
		const float dx = ux / len;
		const float dy = uy / len;

		// Text
		const std::wstring label = Tr(L"Return to ") + t.npcName;
		const float dist = std::sqrt((t.worldX - playerX) * (t.worldX - playerX) + (t.worldY - playerY) * (t.worldY - playerY)) / PX_PER_UNIT;
		const std::wstring distText = std::to_wstring(static_cast<int>(dist + 0.5f)) + L"m";

		fontSprite->Begin();
		fontSprite->SetScale(1.f);
		fontSprite->SetText(L"?");
		const float markW = fontSprite->GetWidth();
		const float textH = fontSprite->GetHeight();
		fontSprite->SetText(label);
		const float labelW = fontSprite->GetWidth();
		fontSprite->SetText(distText);
		const float distW = fontSprite->GetWidth();
		fontSprite->End();

		const float gap = 10.f;
		const float pillW = PILL_PAD_X * 2 + markW + gap + labelW + gap + distW;

		// Pill centre: where the line from screen centre to the NPC leaves the screen, kept fully inside
		const float ex = halfW - EDGE_MARGIN - pillW / 2.f;
		const float eyBottom = halfH - EDGE_MARGIN - PILL_H / 2.f;
		const float eyTop = halfH - TOP_INSET - PILL_H / 2.f;
		const float s = (std::min)(ex / (std::max)(0.001f, std::fabs(ux)), (uy < 0.f ? eyTop : eyBottom) / (std::max)(0.001f, std::fabs(uy)));
		float cx = ux * s;
		float cy = uy * s;
		cx = (std::max)(-ex, (std::min)(ex, cx));
		cy = (std::max)(-eyTop, (std::min)(eyBottom, cy));
		// Slide along the edge off the minimap / player panel
		if (cy - PILL_H / 2.f < -halfH + MINIMAP_H && cx + pillW / 2.f > halfW - MINIMAP_W) {
			cx = halfW - MINIMAP_W - pillW / 2.f;
		}
		if (cy + PILL_H / 2.f > halfH - PLAYER_HUD_H && std::fabs(cx) - pillW / 2.f < PLAYER_HUD_HALF_W) {
			cx = (cx < 0.f ? -1.f : 1.f) * (PLAYER_HUD_HALF_W + pillW / 2.f + 8.f);
		}
		cx += dx * (1.f - e) * 18.f;
		cy += dy * (1.f - e) * 18.f;

		const float x0 = cx - pillW / 2.f;
		const float y0 = cy - PILL_H / 2.f;

		// Slow pulse on the gold frame
		const float pulse = 0.65f + 0.35f * std::sin(clockMs * 0.006f + slot);
		const sdlgf::Color edge = WithAlpha(GOLD, a * pulse);

		gd->DrawRectangle(*uiCamera, x0 + 2, y0 + 3, pillW, PILL_H, WithAlpha(0xFF000000, 0.45f * a), true);  // drop shadow
		gd->DrawRectangle(*uiCamera, x0, y0, pillW, PILL_H, WithAlpha(PANEL_BG, a), true);
		gd->DrawRectangle(*uiCamera, x0, y0, pillW, 2.f, edge, true);
		gd->DrawRectangle(*uiCamera, x0, y0 + PILL_H - 2.f, pillW, 2.f, edge, true);
		gd->DrawRectangle(*uiCamera, x0, y0, 2.f, PILL_H, edge, true);
		gd->DrawRectangle(*uiCamera, x0 + pillW - 2.f, y0, 2.f, PILL_H, edge, true);

		// Arrow tip hovers just outside the pill, along the direction to the NPC, bobbing
		const float adx = (std::max)(0.001f, std::fabs(dx));
		const float ady = (std::max)(0.001f, std::fabs(dy));
		const float rim = (std::min)(pillW / 2.f / adx, PILL_H / 2.f / ady);
		const float bob = std::sin(clockMs * 0.008f + slot) * 2.5f;
		const float tipX = cx + dx * (rim + 16.f + bob);
		const float tipY = cy + dy * (rim + 16.f + bob);
		const float armLen = 13.f;
		const float ang = 0.75f;  // ~43 deg
		const float baseAng = std::atan2(dy, dx);
		const sdlgf::Color arrowDark = WithAlpha(0xFF000000, a);
		const sdlgf::Color arrowGold = WithAlpha(GOLD, a);
		for (int side = -1; side <= 1; side += 2) {
			const float ax = tipX - std::cos(baseAng + side * ang) * armLen;
			const float ay = tipY - std::sin(baseAng + side * ang) * armLen;
			gd->DrawLine(*uiCamera, tipX, tipY, ax, ay, arrowDark, 8.f);
		}
		for (int side = -1; side <= 1; side += 2) {
			const float ax = tipX - std::cos(baseAng + side * ang) * armLen;
			const float ay = tipY - std::sin(baseAng + side * ang) * armLen;
			gd->DrawLine(*uiCamera, tipX, tipY, ax, ay, arrowGold, 4.f);
		}

		// Text: cyan "?" (same as the NPC's marker), gold label, dim distance
		auto drawText = [&](const std::wstring& text, float x, sdlgf::Color color) {
			fontSprite->Begin();
			fontSprite->SetScale(1.f);
			fontSprite->SetText(text);
			fontSprite->SetOutline(true, WithAlpha(0xFF000000, a));
			fontSprite->SetColor(WithAlpha(color, a));
			fontSprite->SetPosition(x, y0 + (PILL_H - textH) / 2.f);
			fontSprite->Draw(*uiCamera, deltaTime);
			fontSprite->End();
		};
		float x = x0 + PILL_PAD_X;
		drawText(L"?", x, CYAN);
		x += markW + gap;
		drawText(label, x, GOLD);
		x += labelW + gap;
		drawText(distText, x, DIM);
		++slot;
	}
	gd->SetAlphaBlending(false);
}
