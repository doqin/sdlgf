#pragma once
#include "sdlgf.h"
#include "CardFrame.h"
#include <functional>
#include <string>
#include <vector>

namespace Demo
{
	/// Draws copies ("ghosts") of card faces travelling across the battle, uncropped and above the
	/// cards themselves: a card lunging at an enemy, or a swept card flying or fading into the
	/// discard pile. The real card is hidden or already gone while its ghost plays, so nothing
	/// here touches game state - the callbacks are how a flight reports that it arrived.
	/// Everything is in battle-world space, the same as the cards. Owned by the battle scene.
	class CardFlightFX
	{
	public:
		/// One leg of a flight: move to (x, y) over durMs, easing the position and fading the ghost
		/// to `alpha` on the way. onEnd runs once, when the leg finishes.
		struct Segment {
			float x, y;
			float durMs;
			sdlgf::ease::Fn ease;
			float alpha;
			std::function<void()> onEnd;
			float rotation = 0.f;     // radians, only used when the flight has a texture
			float scale = 1.f;        // draw scale of the ghost, for punch on a strike
		};
		struct Flight {
			CardTemplate face = CardTemplate::Red;
			std::wstring name, inputs;
			size_t cost = 0;
			float x = 0.f, y = 0.f;   // top-left where the flight starts
			float delayMs = 0.f;      // the ghost does not appear until this has passed
			std::vector<Segment> segments;
			// Set when the ghost should rotate: the face pre-rendered by RenderFace(), drawn as a
			// sprite turned about its centre. Without it the face is drawn upright straight from
			// the card frame. width/height are the face's size in pixels.
			std::shared_ptr<sdlgf::Texture> texture;
			float width = 0.f, height = 0.f;
		};

		/// Renders the flight's card face into a transparent texture so it can be rotated; fills in
		/// flight.texture/width/height. Call outside the frame's drawing (from Update): it switches
		/// render targets. Leaves the flight untextured if the target cannot be made.
		static void RenderFace(sdlgf::GraphicsDevice* gd, Flight& flight);

		void Add(Flight flight);
		void Update(unsigned long long deltaTime);
		void Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& camera, unsigned long long deltaTime);
		/// Runs every remaining callback now and drops the flights - for when the scene moves on
		/// and a pending "arrived" must not be lost.
		void FinishAll();
		bool IsEmpty() const { return flights.empty(); }

	private:
		struct Active {
			Flight flight;
			size_t index = 0;          // current segment
			float legMs = 0.f;
			float fromX = 0.f, fromY = 0.f, fromAlpha = 1.f, fromRot = 0.f, fromScale = 1.f;
			float x = 0.f, y = 0.f, alpha = 1.f, rot = 0.f, scale = 1.f;
			std::shared_ptr<sdlgf::StaticSprite> sprite;
			float waitedMs = 0.f;
		};
		std::vector<Active> flights;
		std::shared_ptr<CardFrame> frame;
	};
}
