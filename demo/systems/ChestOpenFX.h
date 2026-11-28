#pragma once
#include "sdlgf.h"
#include "RNG.h"
#include <cmath>
#include <memory>

namespace Demo {
	// The flourish a chest plays when the player opens it: it hops, lands squashed and springs back
	// to size, and a fan of gold sparks bursts out of it. Shared by every chest NPC so they stay in
	// step. The owner calls Start() once when it is opened by the player (never when a save is
	// restored), Pose() every frame to size its sprite, and DrawSparks() after drawing the sprite.
	class ChestOpenFX {
	public:
		struct PoseValues {
			float scaleX = 1.f;
			float scaleY = 1.f;
			float offsetY = 0.f;   // already includes the shift that keeps the chest's base on the ground
		};

		void Start(sdlgf::GraphicsDevice* gd, float x, float y) {
			elapsedMs = 0.f;
			if (!gd) return;
			this->gd = gd;
			if (!sparks) {
				sparkTexture = std::make_shared<sdlgf::Texture>(gd);
				sparkTexture->CreatePlainTexture(0xFFFFFFFF, 3, 3);
				sparks = std::make_unique<sdlgf::ParticleSystem>(sparkTexture, 40);
				sparks->SetOrigin(1.5f, 1.5f);
				sparks->SetLifeTime(750.f);
				sparks->SetFadeOutTime(450.f);
				sparks->SetScaleRange(1.6f, 0.4f);
				sparks->SetColorRange(0xFFFFF2A0, 0xFFFFA010);
				sparks->SetEnabled(false); // burst-only
			}
			constexpr float PI = 3.14159265f;
			for (int i = 0; i < 22; ++i) {
				const float ang = RNG::Range(-PI * 0.9f, -PI * 0.1f); // upward fan (y grows downward)
				const float speed = RNG::Range(50.f, 170.f);
				sparks->Spawn(x + RNG::Range(-8.f, 8.f), y - 2.f, ang,
					RNG::Range(0.8f, 1.5f), RNG::Range(0.8f, 1.5f), 0xFFFFFFFF,
					std::cos(ang) * speed, std::sin(ang) * speed);
			}
		}

		// Advances the hop/squash by one frame. `halfHeight` is half the sprite's height, used to
		// keep its base planted while it is scaled about its centre.
		PoseValues Pose(unsigned long long deltaTime, float halfHeight) {
			PoseValues p;
			if (elapsedMs >= 0.f) {
				elapsedMs += static_cast<float>(deltaTime);
				constexpr float ANIM_MS = 600.f, HOP_MS = 220.f;
				if (elapsedMs >= ANIM_MS) {
					elapsedMs = -1.f;
				}
				else {
					// squashed on landing, then springs back to size
					const float k = sdlgf::ease::OutElastic(elapsedMs / ANIM_MS);
					p.scaleY = 0.6f + 0.4f * k;
					p.scaleX = 1.4f - 0.4f * k;
					if (elapsedMs < HOP_MS) p.offsetY = -std::sin(3.14159265f * elapsedMs / HOP_MS) * 7.f;
				}
			}
			p.offsetY += halfHeight * (1.f - p.scaleY);
			return p;
		}

		void DrawSparks(const sdlgf::Camera& camera, unsigned long long deltaTime, float x, float y) {
			if (!sparks) return;
			sparks->Update(deltaTime, x, y, 0.f, 1.f, 1.f, 0xFFFFFFFF, false);
			if (gd) gd->SetAlphaBlending(true);
			sparks->Draw(camera, deltaTime);
			if (gd) gd->SetAlphaBlending(false);
		}

	private:
		float elapsedMs = -1.f; // < 0 = not playing
		sdlgf::GraphicsDevice* gd = nullptr;
		std::shared_ptr<sdlgf::Texture> sparkTexture;
		std::unique_ptr<sdlgf::ParticleSystem> sparks;
	};
}
