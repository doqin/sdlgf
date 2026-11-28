#pragma once
#include "sdlgf.h"
#include "CardFrame.h"
#include <array>
#include <vector>

namespace Demo
{
	namespace CardFX
	{
		/// The colour a card face is known by - used for its glow and for the effect it plays on a target.
		sdlgf::Color FaceColor(CardTemplate face);
	}

	/// Short effects played on an enemy when a card hits it, one look per card colour (type):
	/// red slashes, orange burns, green bubbles, yellow strikes with a bolt, periwinkle marks with
	/// a closing reticle, the purple/pink debuffs pull sparks inwards, anything else bursts.
	/// Owned by the battle scene; Update every frame, Draw with the battle's world camera.
	class CardImpactFX
	{
	public:
		void Spawn(CardTemplate face, float x, float y);
		/// A wide sweeping slash across [x0, x1] at height y, for cards that hit every enemy. The
		/// per-enemy effects are spawned separately with Spawn().
		void SpawnWide(CardTemplate face, float x0, float x1, float y);
		void Update(unsigned long long deltaTime);
		void Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& camera);
		void Clear() { particles.clear(); shapes.clear(); }
		bool IsEmpty() const { return particles.empty() && shapes.empty(); }

	private:
		struct Particle {
			float x, y, vx, vy, ay;      // position, velocity and vertical acceleration (px, px/s, px/s^2)
			float size0, size1;          // square side at birth / death
			float age, life;             // ms
			sdlgf::Color c0, c1;         // colour at birth / death; alpha fades out over the last stretch
		};
		struct Shape {
			enum class Kind { Slash, Bolt, Reticle, Ring } kind;
			float x, y;
			float age, life;             // age starts negative to delay a shape
			sdlgf::Color color;
			float a = 0.f, b = 0.f;      // Slash: a = direction (+1/-1), b = half length (0 = the short single-target slash). Ring: a = start radius, b = end radius
			std::array<float, 10> pts{}; // Bolt: x offsets of the zigzag
		};

		std::vector<Particle> particles;
		std::vector<Shape> shapes;

		void Burst(float x, float y, int count, float minSpeed, float maxSpeed, float gravity,
			float size0, float size1, float lifeMs, sdlgf::Color c0, sdlgf::Color c1);
	};
}
