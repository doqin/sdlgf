#include "pch.h"
#include "CardImpactFX.h"
#include "RNG.h"
#include <algorithm>
#include <cmath>

namespace {
	constexpr float PI = 3.14159265f;

	int A(sdlgf::Color c) { return (c >> 24) & 0xFF; }
	sdlgf::Color WithAlpha(sdlgf::Color c, float alpha01)
	{
		const int a = static_cast<int>(std::clamp(alpha01, 0.f, 1.f) * static_cast<float>(A(c)));
		return (c & 0x00FFFFFF) | (static_cast<sdlgf::Color>(a) << 24);
	}
	sdlgf::Color Lerp(sdlgf::Color a, sdlgf::Color b, float t)
	{
		auto ch = [&](int shift) {
			const float x = static_cast<float>((a >> shift) & 0xFF);
			const float y = static_cast<float>((b >> shift) & 0xFF);
			return static_cast<sdlgf::Color>(std::clamp(x + (y - x) * t, 0.f, 255.f)) << shift;
		};
		return ch(24) | ch(16) | ch(8) | ch(0);
	}

	// Pixel-snapped square centred on (x, y).
	void Square(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& cam, float x, float y, float size, sdlgf::Color color)
	{
		const float s = std::max(1.f, std::round(size));
		gd->DrawRectangle(cam, std::round(x - s / 2.f), std::round(y - s / 2.f), s, s, color, true);
	}
}

sdlgf::Color Demo::CardFX::FaceColor(CardTemplate face)
{
	switch (face) {
	case CardTemplate::Red:        return 0xFFE84040;
	case CardTemplate::Magenta:    return 0xFFD040C8;
	case CardTemplate::Rose:       return 0xFFFF7090;
	case CardTemplate::Green:      return 0xFF48D048;
	case CardTemplate::Forest:     return 0xFF2E9B5A;
	case CardTemplate::Cyan:       return 0xFF40E0F0;
	case CardTemplate::Periwinkle: return 0xFF8C8CF0;
	case CardTemplate::Steel:      return 0xFF9AA8B8;
	case CardTemplate::Blue:       return 0xFF4A70F0;
	case CardTemplate::Orange:     return 0xFFFF9A30;
	case CardTemplate::Pine:       return 0xFF1E8A62;
	case CardTemplate::Chartreuse: return 0xFFB8F030;
	case CardTemplate::Yellow:     return 0xFFFFE040;
	case CardTemplate::Aqua:       return 0xFF40F0C0;
	case CardTemplate::Sage:       return 0xFF9CC090;
	default:                       return 0xFFFFFFFF;
	}
}

void Demo::CardImpactFX::Burst(float x, float y, int count, float minSpeed, float maxSpeed, float gravity,
	float size0, float size1, float lifeMs, sdlgf::Color c0, sdlgf::Color c1)
{
	for (int i = 0; i < count; ++i) {
		const float ang = RNG::Range(0.f, 2.f * PI);
		const float speed = RNG::Range(minSpeed, maxSpeed);
		particles.push_back({ x, y, std::cos(ang) * speed, std::sin(ang) * speed, gravity,
			size0, size1, 0.f, lifeMs * RNG::Range(0.8f, 1.2f), c0, c1 });
	}
}

void Demo::CardImpactFX::Spawn(CardTemplate face, float x, float y)
{
	using Kind = Shape::Kind;
	const sdlgf::Color main = CardFX::FaceColor(face);
	switch (face) {
	case CardTemplate::Red: {
		// two crossing slashes, the second a beat later
		const float dir = RNG::Range(0.f, 1.f) < 0.5f ? 1.f : -1.f;
		shapes.push_back({ Kind::Slash, x, y, 0.f, 300.f, 0xFFFF3A3A, dir });
		shapes.push_back({ Kind::Slash, x, y, -90.f, 300.f, 0xFFFF3A3A, -dir });
		Burst(x, y, 10, 90.f, 220.f, 260.f, 4.f, 1.f, 320.f, 0xFFFFFFFF, 0xFFE02020);
		break;
	}
	case CardTemplate::Orange: {
		for (int i = 0; i < 18; ++i) {
			particles.push_back({ x + RNG::Range(-14.f, 14.f), y + RNG::Range(-6.f, 12.f),
				RNG::Range(-18.f, 18.f), RNG::Range(-130.f, -45.f), -90.f,
				RNG::Range(6.f, 9.f), 1.f, 0.f, RNG::Range(420.f, 720.f), 0xFFFFE070, 0xFFC82000 });
		}
		break;
	}
	case CardTemplate::Green: {
		for (int i = 0; i < 12; ++i) {
			particles.push_back({ x + RNG::Range(-16.f, 16.f), y + RNG::Range(-4.f, 14.f),
				RNG::Range(-10.f, 10.f), RNG::Range(-48.f, -14.f), 0.f,
				3.f, RNG::Range(7.f, 11.f), 0.f, RNG::Range(700.f, 1050.f), 0xFFA8FF90, 0xFF107020 });
		}
		for (int i = 0; i < 4; ++i) { // drips
			particles.push_back({ x + RNG::Range(-10.f, 10.f), y + RNG::Range(-2.f, 6.f),
				0.f, RNG::Range(0.f, 20.f), 170.f, 4.f, 2.f, 0.f, 520.f, 0xFF70F060, 0xFF1C8030 });
		}
		break;
	}
	case CardTemplate::Yellow: {
		Shape bolt{ Kind::Bolt, x, y, 0.f, 260.f, 0xFFFFE040 };
		for (auto& p : bolt.pts) p = RNG::Range(-13.f, 13.f);
		bolt.pts.back() = 0.f; // ends on the target
		shapes.push_back(bolt);
		Burst(x, y, 10, 60.f, 210.f, 0.f, 4.f, 1.f, 280.f, 0xFFFFFFFF, 0xFFFFC020);
		break;
	}
	case CardTemplate::Periwinkle: {
		shapes.push_back({ Kind::Reticle, x, y, 0.f, 520.f, main });
		break;
	}
	case CardTemplate::Magenta:
	case CardTemplate::Rose:
	case CardTemplate::Forest: {
		shapes.push_back({ Kind::Ring, x, y, 0.f, 420.f, main, 46.f, 6.f });
		for (int i = 0; i < 14; ++i) { // pulled in from a ring, with a slight swirl
			const float ang = RNG::Range(0.f, 2.f * PI);
			const float r = 44.f;
			const float inward = r / 0.42f;
			particles.push_back({ x + std::cos(ang) * r, y + std::sin(ang) * r,
				-std::cos(ang) * inward - std::sin(ang) * 40.f, -std::sin(ang) * inward + std::cos(ang) * 40.f, 0.f,
				5.f, 2.f, 0.f, 420.f, 0xFFFFFFFF, main });
		}
		break;
	}
	default: {
		shapes.push_back({ Kind::Ring, x, y, 0.f, 280.f, main, 6.f, 30.f });
		Burst(x, y, 10, 70.f, 190.f, 0.f, 4.f, 1.f, 320.f, 0xFFFFFFFF, main);
		break;
	}
	}
}

void Demo::CardImpactFX::SpawnWide(CardTemplate face, float x0, float x1, float y)
{
	const float cx = (x0 + x1) / 2.f;
	const float reach = (x1 - x0) / 2.f + 48.f;
	const sdlgf::Color main = CardFX::FaceColor(face);
	const float dir = RNG::Range(0.f, 1.f) < 0.5f ? 1.f : -1.f;
	shapes.push_back({ Shape::Kind::Slash, cx, y, 0.f, 380.f, main, dir, reach });
	shapes.push_back({ Shape::Kind::Slash, cx, y + 8.f, -110.f, 380.f, main, -dir, reach });
	Burst(cx, y, 18, 100.f, 300.f, 200.f, 4.f, 1.f, 380.f, 0xFFFFFFFF, main);
}

void Demo::CardImpactFX::Update(unsigned long long deltaTime)
{
	const float dt = static_cast<float>(deltaTime);
	for (auto& p : particles) {
		p.age += dt;
		p.x += p.vx * dt / 1000.f;
		p.y += p.vy * dt / 1000.f;
		p.vy += p.ay * dt / 1000.f;
	}
	particles.erase(std::remove_if(particles.begin(), particles.end(),
		[](const Particle& p) { return p.age >= p.life; }), particles.end());
	for (auto& s : shapes) s.age += dt;
	shapes.erase(std::remove_if(shapes.begin(), shapes.end(),
		[](const Shape& s) { return s.age >= s.life; }), shapes.end());
}

void Demo::CardImpactFX::Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& cam)
{
	if (IsEmpty()) return;
	gd->SetAlphaBlending(true);

	for (const auto& s : shapes) {
		if (s.age < 0.f) continue;
		const float t = s.age / s.life;
		switch (s.kind) {
		case Shape::Kind::Slash: {
			const bool wide = s.b > 0.f;
			const int STEPS = wide ? 44 : 16;
			const float REACH = wide ? s.b : 32.f;
			const float TILT = wide ? 0.16f : 0.9f;   // wide slashes sweep almost flat
			const float WEIGHT = wide ? 1.7f : 1.f;
			const float reveal = sdlgf::ease::OutCubic(std::min(1.f, t / 0.4f));
			const float fade = t > 0.4f ? 1.f - (t - 0.4f) / 0.6f : 1.f;
			for (int i = 0; i < STEPS; ++i) {
				const float u = static_cast<float>(i) / (STEPS - 1);
				if (u > reveal) break;
				const float thick = (2.f + 6.f * std::sin(PI * u)) * WEIGHT; // fat in the middle, pointed at the ends
				const float px = s.x + s.a * (-REACH + 2.f * REACH * u);
				const float py = s.y + (-REACH + 2.f * REACH * u) * TILT;
				Square(gd, cam, px, py, thick + 4.f, WithAlpha(s.color, 0.8f * fade));
			}
			for (int i = 0; i < STEPS; ++i) {
				const float u = static_cast<float>(i) / (STEPS - 1);
				if (u > reveal) break;
				const float thick = (2.f + 6.f * std::sin(PI * u)) * WEIGHT;
				const float px = s.x + s.a * (-REACH + 2.f * REACH * u);
				const float py = s.y + (-REACH + 2.f * REACH * u) * TILT;
				Square(gd, cam, px, py, thick, WithAlpha(0xFFFFFFFF, fade));
			}
			break;
		}
		case Shape::Kind::Bolt: {
			// Flickers: visible on alternating 45 ms slices, solid at the very start.
			if (s.age > 45.f && (static_cast<int>(s.age / 45.f) % 2) == 1) break;
			const float fade = 1.f - t * t;
			const int n = static_cast<int>(s.pts.size());
			constexpr float TOP = 100.f;
			for (int pass = 0; pass < 2; ++pass) {
				for (int i = 0; i + 1 < n; ++i) {
					for (int k = 0; k < 4; ++k) {
						const float u = (static_cast<float>(i) + k / 4.f) / (n - 1);
						const float px = s.x + s.pts[i] + (s.pts[i + 1] - s.pts[i]) * (k / 4.f);
						const float py = s.y - TOP + TOP * u;
						if (pass == 0) Square(gd, cam, px, py, 6.f, WithAlpha(s.color, 0.75f * fade));
						else Square(gd, cam, px, py, 2.f, WithAlpha(0xFFFFFFFF, fade));
					}
				}
			}
			break;
		}
		case Shape::Kind::Reticle: {
			const float close = sdlgf::ease::OutCubic(std::min(1.f, t / 0.65f));
			const float r = 46.f - 26.f * close;
			const bool locked = t > 0.65f;
			const float fade = t > 0.75f ? 1.f - (t - 0.75f) / 0.25f : 1.f;
			const sdlgf::Color c = WithAlpha(locked ? 0xFFFFFFFF : s.color, fade);
			constexpr float LEN = 11.f, TH = 3.f;
			for (int sx = -1; sx <= 1; sx += 2) {
				for (int sy = -1; sy <= 1; sy += 2) {
					const float cx = s.x + sx * r, cy = s.y + sy * r;
					gd->DrawRectangle(cam, std::round(sx > 0 ? cx - LEN : cx), std::round(sy > 0 ? cy - TH : cy), LEN, TH, c, true);
					gd->DrawRectangle(cam, std::round(sx > 0 ? cx - TH : cx), std::round(sy > 0 ? cy - LEN : cy), TH, LEN, c, true);
				}
			}
			break;
		}
		case Shape::Kind::Ring: {
			const float r = s.a + (s.b - s.a) * sdlgf::ease::OutCubic(t);
			const sdlgf::Color c = WithAlpha(s.color, 1.f - t);
			constexpr float TH = 2.f;
			gd->DrawRectangle(cam, std::round(s.x - r), std::round(s.y - r), r * 2.f, TH, c, true);
			gd->DrawRectangle(cam, std::round(s.x - r), std::round(s.y + r - TH), r * 2.f, TH, c, true);
			gd->DrawRectangle(cam, std::round(s.x - r), std::round(s.y - r), TH, r * 2.f, c, true);
			gd->DrawRectangle(cam, std::round(s.x + r - TH), std::round(s.y - r), TH, r * 2.f, c, true);
			break;
		}
		}
	}

	for (const auto& p : particles) {
		const float t = p.age / p.life;
		const float size = p.size0 + (p.size1 - p.size0) * t;
		const float alpha = t > 0.6f ? 1.f - (t - 0.6f) / 0.4f : 1.f;
		Square(gd, cam, p.x, p.y, size, WithAlpha(Lerp(p.c0, p.c1, t), alpha));
	}
	gd->SetAlphaBlending(false);
}
