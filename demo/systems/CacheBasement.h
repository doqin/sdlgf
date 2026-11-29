#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "Player.h"
#include "AuthTerminal.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Demo {
	// The Cache Basement: a three-room puzzle wing south of Thread Alley's lower hall (ThreadAlley.tmx,
	// tiles x 58..74, y -5..33). The map holds the floors, walls, 1x1 wall blocks and static collision;
	// everything that moves or reacts lives here, positioned by tile coordinates.
	//
	//   1. Relay Hall  - push the data crates onto the pressure plates to open the firewall gate.
	//   2. Switchboard - four levers each flip a different set of the four lamps; light them all to
	//                    open the alcove that holds the third hint plaque.
	//   3. Vault door  - a 4-digit code terminal. The digits are on the four hint plaques.
	//
	// Rules this module keeps (they were bugs once):
	//  - Depth: props sort at (collider bottom - 16), because the player sorts by his centre, ~16px above
	//    his feet. Sorting at the sprite bottom makes props paint over the player's head.
	//  - Tall props (lamps, plaques, gate posts) collide with their base cell only; the upper half is
	//    drawn over the player when he walks behind it.
	//  - Interactables are spread >= 100px apart. Ours also pick the single nearest target, so one key
	//    press never triggers two of them.
	class CacheBasement {
	public:
		using DepthAdder = std::function<void(float y, std::function<void()> draw)>;
		using TextFn = std::function<void(const std::wstring& speaker, const std::vector<std::wstring>& lines)>;
		using NotifyFn = std::function<void(const std::wstring& message)>;

		void Init(Game* game, sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, sdlgf::Camera* uiCamera,
			std::shared_ptr<Player> player, std::shared_ptr<sdlgf::TransformManager> tm,
			std::shared_ptr<sdlgf::ColliderManager> cm, std::shared_ptr<sdlgf::Font> font);

		void SetShowText(TextFn fn) { showText = std::move(fn); }
		void SetNotify(NotifyFn fn) { notify = std::move(fn); }

		// canInteract is false while a dialogue, popup, menu or transition owns the input.
		void Update(unsigned long long deltaTime, bool canInteract);
		void Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime);
		void DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime);

		bool IsModalActive() const { return codeTerminal && codeTerminal->IsMenuOpen(); }

		void Save(nlohmann::json& out) const;
		void Restore(const nlohmann::json& in);

		// Vault furniture, one per corner of the 13x12 room (tile centres, world pixels). Every pair is
		// at least 128px apart, well outside the 50px interaction radius.
		static constexpr float VAULT_CHEST_A_X = 59 * 16 + 8.f, VAULT_CHEST_A_Y = 24 * 16 + 8.f;
		static constexpr float VAULT_CHEST_B_X = 69 * 16 + 8.f, VAULT_CHEST_B_Y = 24 * 16 + 8.f;
		static constexpr float VAULT_HEAL_X = 59 * 16 + 8.f, VAULT_HEAL_Y = 32 * 16 + 8.f;
		static constexpr float VAULT_SAVE_X = 69 * 16 + 8.f, VAULT_SAVE_Y = 32 * 16 + 8.f;

	private:
		static constexpr int TILE = 16;

		struct Cell { int x, y; };

		struct Block {
			Cell cell{}, start{};
			float x = 0, y = 0;                 // pixel top-left, animated while sliding
			bool moving = false;
			float t = 0, fromX = 0, fromY = 0, toX = 0, toY = 0;
			float pushMs = 0;
			std::shared_ptr<sdlgf::RectangleCollider> col;
		};
		// Two permanent emitter posts with a barrier between them. Opening removes only the barrier's
		// collider, so the posts stay solid and leave a one-tile doorway.
		struct Gate {
			Cell postA{}, beam{}, postB{};
			bool vertical = false;
			bool open = false;
			std::shared_ptr<sdlgf::RectangleCollider> colA, colB, colBeam;
		};
		struct Lever {
			Cell cell{};
			bool on = false;
			std::shared_ptr<sdlgf::RectangleCollider> col;
		};
		struct Lamp {
			Cell cell{};
			bool on = false;
			std::shared_ptr<sdlgf::RectangleCollider> col;
		};
		struct Plaque {
			Cell cell{};
			std::vector<std::wstring> lines;
			std::shared_ptr<sdlgf::RectangleCollider> col;
		};
		enum class Kind { Lever, Plaque, Reset };
		struct Target { Kind kind; size_t index; float x, y; };

		Game* game = nullptr;
		sdlgf::GraphicsDevice* gd = nullptr;
		sdlgf::Camera* worldCamera = nullptr;
		std::shared_ptr<Player> player;
		std::shared_ptr<sdlgf::TransformManager> tm;
		std::shared_ptr<sdlgf::ColliderManager> cm;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		std::shared_ptr<sdlgf::Texture> propsTex;
		std::shared_ptr<sdlgf::StaticSprite> propsSprite;

		TextFn showText;
		NotifyFn notify;

		// Relay Hall
		std::vector<Block> blocks;
		std::vector<Cell> plates;
		std::vector<bool> platePressed;
		std::vector<Cell> keepOut;          // cells crates may not enter (the drawn top half of a plaque)
		Gate gateRelay;
		Cell resetNode{};
		std::shared_ptr<sdlgf::RectangleCollider> resetCol;
		// Switchboard
		std::vector<Lever> levers;
		std::vector<Lamp> lamps;
		Gate gateAlcove;
		// Vault door
		std::shared_ptr<AuthTerminal> codeTerminal;
		Gate gateVault;
		std::vector<Plaque> plaques;

		std::vector<Target> targets;
		int nearTarget = -1;

		bool CellFree(const Cell& c, const sdlgf::RectangleCollider* ignore) const;
		bool BlockMayEnter(const Cell& c) const;
		void UpdateBlocks(unsigned long long dt, bool canInteract);
		void RefreshPlates();
		void RefreshLamps();
		void ResetBlocks();
		void SetGate(Gate& g, bool open);
		void Activate(const Target& t);
		void Say(const std::wstring& speaker, std::vector<std::wstring> lines);
		void Tell(const std::wstring& message);

		// Every prop frame is 16x32 and sits on its cell's bottom edge (a 16x16 prop uses the lower half).
		void DrawFrame(int frame, int cellX, int cellY, const sdlgf::Camera& camera, unsigned long long dt);
		void DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt);
		std::shared_ptr<sdlgf::RectangleCollider> MakeCollider(float x, float y, float w, float h);
		std::shared_ptr<sdlgf::RectangleCollider> CellCollider(const Cell& c) { return MakeCollider(static_cast<float>(c.x * TILE), static_cast<float>(c.y * TILE), 16.f, 16.f); }
		Gate MakeGate(Cell a, Cell beam, Cell b, bool vertical);
	};
}
