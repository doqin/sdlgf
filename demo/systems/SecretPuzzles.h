#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "Player.h"
#include "SecretPuzzlesLayout.h"
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Demo {
	// The Root's three puzzle gates (see SecretPuzzles.h for the tile layout):
	//   1. Simon: step on the four Windows-colour pads in the order the pedestal flashes.
	//   2. Minefield: an 8x6 field that can be cleared by logic alone; the numbers count neighbouring mines.
	//   3. Tower of Hanoi: move four discs to the third peg.
	// 1 and 2 are the two locks on gate 1 (the neck at the foot of the left arm); 3 opens gate 2, the
	// barrier in the narrow NE corridor that guards the maze portal.
	//
	// Rules this module keeps (the same ones CacheBasement learned the hard way):
	//  - props sort at collider bottom - 16, because the player sorts by his centre 16 px above his feet;
	//  - interactables pick the single nearest target, and nothing interactive sits within ~100 px of another;
	//  - the minefield is never a guess: MINE_MAP was proven solvable by a deduction solver.
	class SecretPuzzles {
	public:
		using DepthAdder = std::function<void(float y, std::function<void()> draw)>;
		using TextFn = std::function<void(const std::wstring& speaker, const std::vector<std::wstring>& lines)>;
		using NotifyFn = std::function<void(const std::wstring& message)>;

		void Init(Game* game, sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, sdlgf::Camera* uiCamera,
			std::shared_ptr<Player> player, std::shared_ptr<sdlgf::TransformManager> tm,
			std::shared_ptr<sdlgf::ColliderManager> cm, std::shared_ptr<sdlgf::Font> font);

		void SetShowText(TextFn fn) { showText = std::move(fn); }
		void SetNotify(NotifyFn fn) { notify = std::move(fn); }

		void Update(unsigned long long deltaTime, bool canInteract);
		void Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime);
		void DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime);

		void Save(nlohmann::json& out) const;
		void Restore(const nlohmann::json& in);

		// World cells a teleport would drop the player into (used by hint text), in pixel centres.
		static constexpr float MINE_ENTRY_X = (RootLayout::MINE_X0 + RootLayout::MINE_ENTRY_COL) * 16.f + 8.f;
		static constexpr float MINE_ENTRY_Y = RootLayout::MINE_Y0 * 16.f + 8.f;

	private:
		struct Gate {
			RootLayout::Cell postA{}, postB{};
			float x0 = 0, x1 = 0, y = 0;          // beam span in pixels (if horizontal)
			float vx = 0, vy0 = 0, vy1 = 0;       // beam span in pixels (if vertical)
			bool vertical = false, open = false;
			std::shared_ptr<sdlgf::RectangleCollider> colA, colB, colBeam;
		};
		enum class TargetKind { Lever, Plaque, Pedestal, Peg };
		struct Target { TargetKind kind; size_t index; float x, y; };
		struct Plaque { RootLayout::Cell cell; std::vector<std::wstring> lines; std::shared_ptr<sdlgf::RectangleCollider> col; };

		Game* game = nullptr;
		sdlgf::GraphicsDevice* gd = nullptr;
		sdlgf::Camera* worldCamera = nullptr;
		std::shared_ptr<Player> player;
		std::shared_ptr<sdlgf::TransformManager> tm;
		std::shared_ptr<sdlgf::ColliderManager> cm;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		std::shared_ptr<sdlgf::Texture> tex;
		std::shared_ptr<sdlgf::StaticSprite> sprite;

		TextFn showText;
		NotifyFn notify;

		Gate gate1, gate2;
		std::vector<Plaque> plaques;
		std::vector<Target> targets;
		int nearTarget = -1;

		// ---- Simon
		bool simonDone = false;
		bool simonArmed = false;             // the pattern starts once the player walks up to the pedestal
		std::shared_ptr<sdlgf::RectangleCollider> pedestalCol;
		int simonRound = 0;                  // 0..2
		int simonPos = 0;                    // how many correct pads this round
		bool simonShowing = false;
		float simonTimer = 0.f;
		int simonShowIdx = 0;
		int simonLit = -1;                   // pad currently flashing, -1 = none
		float simonWrongFlash = 0.f;
		int lastPad = -1;
		std::vector<int> simonSeq;

		// ---- minefield
		bool mineDone = false;
		bool mineRevealed[RootLayout::MINE_ROWS][RootLayout::MINE_COLS] = {};
		bool mineExploded[RootLayout::MINE_ROWS][RootLayout::MINE_COLS] = {};
		float mineExplodeTimer = 0.f;
		bool mineTeleportQueued = false;

		// ---- hanoi
		bool hanoiDone = false;
		std::array<std::vector<int>, 3> pegs;   // disc sizes, smallest on top (back)
		int heldDisk = 0;                        // 0 = empty hand
		int heldFrom = -1;                       // peg the held disc came from; it goes back there if dropped far away
		void ReturnHeldDisk(bool announce);
		bool AllSafeRevealed() const;

		void InitMapColliders();
		void SetGateOpen(Gate& g, bool open);
		void UpdateSimon(unsigned long long dt, bool canInteract);
		void UpdateMines(unsigned long long dt, bool canInteract);
		void UpdateHanoi(bool canInteract);
		void Activate(const Target& t);
		void StartSimonRound(int round, float leadInMs);
		void FailSimon();
		void FinishSimon();
		void RevealAt(int col, int row);
		void ResetMinefield();
		void TeleportTo(float px, float py);
		int PadUnderPlayer() const;
		int MineCellUnderPlayer(int& col, int& row) const;
		int NumberAt(int col, int row) const;
		void Say(const std::wstring& speaker, std::vector<std::wstring> lines);
		void Tell(const std::wstring& message);
		void DrawFrame(int frame, int cellX, int cellY, const sdlgf::Camera& camera, unsigned long long dt);
		void DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt);
		void DrawPads(const sdlgf::Camera& camera, unsigned long long dt);
		void DrawMinefield(const sdlgf::Camera& camera);
		void DrawPegs(const sdlgf::Camera& camera, unsigned long long dt);
		void DrawHeldDisk(float x, float y, const sdlgf::Camera& camera, unsigned long long dt);
		void DrawDigit(int value, float x, float y, sdlgf::Color colour, const sdlgf::Camera& camera, float scale);
		std::shared_ptr<sdlgf::RectangleCollider> MakeCollider(float x, float y, float w, float h);
	};
}
