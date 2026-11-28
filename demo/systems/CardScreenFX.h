#pragma once
#include "sdlgf.h"
#include "CardFrame.h"
#include <vector>

namespace Demo
{
	/// Full-screen effects for cards that act on no enemy. Cyan (energy) washes the screen blue and
	/// sends bright streaks rising; blue (draw) does the same with streaks falling in; steel
	/// (block) flares the screen edges; other colours pulse a tint of their own colour.
	/// Drawn in the UI layer, over the battle. Owned by the battle scene.
	class CardScreenFX
	{
	public:
		void Play(CardTemplate face, float screenW, float screenH);
		void Update(unsigned long long deltaTime);
		void Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& uiCamera);
		void Clear() { washes.clear(); streaks.clear(); }
		bool IsEmpty() const { return washes.empty() && streaks.empty(); }

	private:
		enum class Style { Tint, Edges };
		struct Wash { Style style; sdlgf::Color rgb; float peak; float age, life; };
		struct Streak { float x, y, vy, w, h, age, life; sdlgf::Color rgb; };
		std::vector<Wash> washes;
		std::vector<Streak> streaks;
		float width = 960.f, height = 720.f;
	};
}
