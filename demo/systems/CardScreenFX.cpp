#include "pch.h"
#include "CardScreenFX.h"
#include "CardImpactFX.h"
#include "RNG.h"
#include <algorithm>
#include <cmath>

namespace {
	sdlgf::Color Argb(float alpha01, sdlgf::Color rgb)
	{
		const int a = static_cast<int>(std::clamp(alpha01, 0.f, 1.f) * 255.f);
		return (rgb & 0x00FFFFFF) | (static_cast<sdlgf::Color>(a) << 24);
	}
}

void Demo::CardScreenFX::Play(CardTemplate face, float screenW, float screenH)
{
	width = screenW;
	height = screenH;
	auto streakBurst = [&](int count, bool rising, sdlgf::Color rgb) {
		for (int i = 0; i < count; ++i) {
			const float h = RNG::Range(30.f, 100.f);
			const float speed = RNG::Range(500.f, 950.f);
			streaks.push_back({ RNG::Range(-screenW / 2.f, screenW / 2.f),
				rising ? screenH / 2.f + h : -screenH / 2.f - h,
				rising ? -speed : speed, RNG::Range(2.f, 4.f), h, -RNG::Range(0.f, 220.f), RNG::Range(650.f, 950.f), rgb });
		}
	};
	switch (face) {
	case CardTemplate::Cyan:
		washes.push_back({ Style::Tint, 0x2878FF, 0.34f, 0.f, 750.f });
		washes.push_back({ Style::Edges, 0x80E8FF, 0.55f, 0.f, 600.f });
		streakBurst(34, true, 0xA8F0FF);
		break;
	case CardTemplate::Blue:
		washes.push_back({ Style::Tint, 0x3048E0, 0.28f, 0.f, 700.f });
		streakBurst(26, false, 0x9CB0FF);
		break;
	case CardTemplate::Steel:
		washes.push_back({ Style::Edges, 0xD8E4F0, 0.75f, 0.f, 650.f });
		washes.push_back({ Style::Tint, 0x8898B0, 0.16f, 0.f, 500.f });
		break;
	default:
		washes.push_back({ Style::Tint, CardFX::FaceColor(face) & 0x00FFFFFF, 0.24f, 0.f, 600.f });
		streakBurst(12, true, CardFX::FaceColor(face));
		break;
	}
}

void Demo::CardScreenFX::Update(unsigned long long deltaTime)
{
	const float dt = static_cast<float>(deltaTime);
	for (auto& w : washes) w.age += dt;
	washes.erase(std::remove_if(washes.begin(), washes.end(), [](const Wash& w) { return w.age >= w.life; }), washes.end());
	for (auto& s : streaks) {
		s.age += dt;
		if (s.age > 0.f) s.y += s.vy * dt / 1000.f;
	}
	streaks.erase(std::remove_if(streaks.begin(), streaks.end(), [](const Streak& s) { return s.age >= s.life; }), streaks.end());
}

void Demo::CardScreenFX::Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& cam)
{
	if (washes.empty() && streaks.empty()) return;
	gd->SetAlphaBlending(true);
	const float x0 = -width / 2.f, y0 = -height / 2.f;
	for (const auto& w : washes) {
		// quick rise, slow fall
		const float t = w.age / w.life;
		const float level = t < 0.18f ? sdlgf::ease::OutQuad(t / 0.18f) : 1.f - sdlgf::ease::InOutQuad((t - 0.18f) / 0.82f);
		if (w.style == Style::Tint) {
			gd->DrawRectangle(cam, x0, y0, width, height, Argb(w.peak * level, w.rgb), true);
		}
		else {
			// a frame of nested 1px rings, brightest at the very edge
			constexpr int RINGS = 22;
			for (int k = 0; k < RINGS; ++k) {
				const float fall = 1.f - static_cast<float>(k) / RINGS;
				gd->DrawRectangle(cam, x0 + k, y0 + k, width - 2.f * k, height - 2.f * k,
					Argb(w.peak * level * fall * fall, w.rgb), false);
			}
		}
	}
	for (const auto& s : streaks) {
		if (s.age < 0.f) continue;
		const float t = s.age / s.life;
		const float a = (t < 0.15f ? t / 0.15f : 1.f - (t - 0.15f) / 0.85f) * 0.9f;
		gd->DrawRectangle(cam, std::round(s.x), std::round(s.y), s.w, s.h, Argb(a, s.rgb), true);
	}
	gd->SetAlphaBlending(false);
}
