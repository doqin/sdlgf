#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "Player.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Demo {
	// The three enterable landmarks of the AI Hub and the puzzle inside each. The rooms are separate floors of
	// AIHub.tmx (tiles y 216..243); everything that moves or reacts lives here, positioned from AIHubPuzzleData.h,
	// which the map generator emits together with the map (so the data always matches the drawn room).
	//
	//   0. Mirror Sanctum    (Dyad Observatory) - a glass divider. Every crate you push has a twin behind the glass
	//                         that moves the mirrored way. Put the crates on the plates AND the twins on theirs.
	//   1. Reading Hall      (Scriptorium)      - six scrolls, each either truthful or lying. Mark them, show the ledger.
	//   2. Echo Auditorium   (Chatterhall)      - three chat threads scattered over four pads. Send them in order.
	//
	// Solving a room grants that district's key through the solved callback. Rules this module keeps (same as
	// CacheBasement): props sort at (collider bottom - 16); tall props collide with their base cell only; every
	// target is a single nearest-one interaction, so one key press never triggers two.
	class AIHubPuzzles {
	public:
		using DepthAdder = std::function<void(float y, std::function<void()> draw)>;
		using TextFn = std::function<void(const std::wstring& speaker, const std::vector<std::wstring>& lines)>;
		using NotifyFn = std::function<void(const std::wstring& message)>;
		using SolvedFn = std::function<void(int room)>;

		void Init(Game* game, sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, std::shared_ptr<Player> player,
			std::shared_ptr<sdlgf::TransformManager> tm, std::shared_ptr<sdlgf::ColliderManager> cm, std::shared_ptr<sdlgf::Font> font);
		void SetShowText(TextFn fn) { showText = std::move(fn); }
		void SetNotify(NotifyFn fn) { notify = std::move(fn); }
		void SetOnSolved(SolvedFn fn) { onSolved = std::move(fn); }

		// canInteract is false while a dialogue, popup, menu or transition owns the input.
		void Update(unsigned long long deltaTime, bool canInteract);
		void Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime);
		// The interact prompt over the nearest target, like every other interactable in the game.
		void DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime);

		// Restore: puts a room into its solved state without announcing it.
		void SetSolved(int room);
		bool IsSolved(int room) const { return solved[room]; }

	private:
		static constexpr int TILE = 16;
		struct Cell { int x, y; };

		struct Crate {
			Cell start{}, cell{}, off{};          // board cells (u, v); the twin sits at cell + off
			float u = 0, v = 0;                   // animated board position
			bool moving = false;
			float t = 0, fromU = 0, fromV = 0, toU = 0, toV = 0, pushMs = 0;
			std::shared_ptr<sdlgf::RectangleCollider> col;
		};
		enum class Kind { MirReset, MirPlaque, Scroll, Ledger, ReadPlaque, Pad, EchoPlaque };
		struct Target { Kind kind; int index; float x, y; };

		Game* game = nullptr;
		sdlgf::GraphicsDevice* gd = nullptr;
		sdlgf::Camera* worldCamera = nullptr;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		std::shared_ptr<Player> player;
		std::shared_ptr<sdlgf::TransformManager> tm;
		std::shared_ptr<sdlgf::ColliderManager> cm;
		std::shared_ptr<sdlgf::Texture> propsTex;
		std::shared_ptr<sdlgf::StaticSprite> propsSprite;
		TextFn showText;
		NotifyFn notify;
		SolvedFn onSolved;
		bool solved[3] = { false, false, false };

		std::vector<Target> targets;
		int nearTarget = -1;
		float pulseMs = 0.f;                    // drives the blink on the crate you are next to and its reflection
		int focusCrate = -1;                    // the crate the player stands next to, or -1
		float wrongMs = 0.f;                    // pads flash red after a wrong message
		std::vector<std::shared_ptr<sdlgf::RectangleCollider>> furniture;

		// Mirror Sanctum
		std::vector<Crate> crates;
		std::vector<Cell> plateL, plateR;
		std::vector<bool> pressedL, pressedR;
		bool MirBlocked(const Cell& c, bool twinSide, int ignore) const;
		void MirUpdate(unsigned long long dt, bool canInteract);
		void MirRefresh();
		void MirReset();
		float LeftX(float u) const;
		float RightX(float u) const;

		// Reading Hall
		int marks[6] = { 0, 0, 0, 0, 0, 0 };   // 0 unmarked, 1 truthful, 2 lying
		void AskScroll(int i);
		// Echo Auditorium
		int round = 0;
		std::vector<int> sent;                  // pads sent so far this round (in order)

		void Say(const std::wstring& speaker, std::vector<std::wstring> lines) { if (showText) showText(speaker, std::move(lines)); }
		void Tell(const std::wstring& message) { if (notify) notify(message); }
		void Solve(int room, const std::wstring& message);
		void Activate(const Target& t);
		bool CellFree(const Cell& worldCell, const sdlgf::RectangleCollider* ignore) const;
		std::shared_ptr<sdlgf::RectangleCollider> MakeCollider(float x, float y, float w, float h);
		void DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt);
		static float Depth(int cellY) { return static_cast<float>((cellY + 1) * 16) - 16.f; }
	};
}
