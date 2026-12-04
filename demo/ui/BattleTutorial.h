#pragma once
#include "sdlgf.h"
#include <memory>
#include <deque>
#include "TextIconButton.h" 
#include "BossMechanics.h"

namespace Demo {
	// Snapshot of battle state the tutorial inspects each frame to decide which contextual
	// panel is due next. Built by IBattleScene::Update and handed to Observe().
	struct BattleTutorialContext {
		bool inProgrammingPhase = false; // State::PlayerAttack (dragging cards / making enemy cards)
		int  currentTurn = 1;
		bool cardInBlock = false;            // >= 1 statement card queued in the main or init block
		bool enemyCardExists = false;        // an EnemyCard has been spawned this turn
		bool enemyCardTargeted = false;      // an EnemyCard is attached to a statement card
		bool inEnemyAttackPhase = false;     // State::EnemyAttack (dodging projectiles)
		bool nonPersistentCardInHand = false;
		bool limitedUseCardInHand = false;
		bool inPlanning = false;             // PlayerStandBy or PlayerAttack: the player is not dodging
		int  bossPhase = 0;
		bool bossSignatureArmed = false;
		int  bossEnrageTurn = 0;             // 0 = no boss or it never enrages
	};

	// The first-battle walkthrough. Nine pre-composed panels live stacked in assets/tutorial-notext.png;
	// this surfaces them one at a time, each at the moment its mechanic first becomes relevant,
	// and swallows battle input while one is on screen (a click / Space / Enter advances).
	class BattleTutorial {
	public:
		BattleTutorial(sdlgf::GraphicsDevice* gd, std::shared_ptr<sdlgf::Font> font);

		// Re-evaluates the triggers and queues any newly-due panel. No-op once every panel
		// has been shown.
		void Observe(const BattleTutorialContext& ctx);

		// True while a panel is on screen and battle input should be held.
		bool IsPanelVisible() const { return !queue.empty(); }

		// Consumes a click / key press to dismiss the visible panel. Call only while a panel
		// is visible.
		void Update(unsigned long long deltaTime);

		// Full-screen dim + the current panel art (3x) + a pulsing "continue" hint.
		void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera& uiCamera,
			sdlgf::FontSprite* fontSprite, float screenW, float screenH,
			unsigned long long deltaTime);

		// Queue all nine panels in teaching order (used by the Guide button). Ignores what was already shown.
		void ReplayAll(bool includeBoss = false);

		// Boss steps are off by default. `seenMask` (BossMechanics::TutorialBit) marks panels already shown.
		void EnableBossSteps(int seenMask);
		bool BossStepsEnabled() const { return bossEnabled; }
		// Which boss panels have been queued so far, as BossMechanics::TutorialBit flags.
		int GetBossSeenMask() const;
		// For a boss-only instance (no first-battle walkthrough): never queue the card-programming steps.
		void MarkBasicStepsHandled();
		// Drop every pending panel and mark all of them as handled so none reappears.
		void Skip();
	private:
		enum Step {
			STEP_DRAG_CARDS = 0, // panel 1 - drag cards into the blocks
			STEP_BLOCKS,         // panel 5 - init vs main block
			STEP_ENERGY,         // panel 7 - energy budget
			STEP_NON_PERSISTENT, // panel 8 - non-persistent cards
			STEP_USE_LIMIT,      // panel 9 - limited-use cards
			STEP_ENEMY_CARD,     // panel 2 - click an enemy for an Enemy Card
			STEP_TARGET,         // panel 3 - drag the Enemy Card onto your card
			STEP_EXECUTE,        // panel 4 - press Execute
			STEP_CYCLE,          // panel 6 - the main block's 3-turn cycle
		STEP_DODGE,          // enemy phase - dodge the projectiles (separate image)
		STEP_BOSS_PHASES,       // boss bar notches
		STEP_BOSS_SIGNATURE,    // laser lanes, find the gap
		STEP_BOSS_INTERRUPT,    // fill the meter
		STEP_BOSS_PHASE_SHIFT,  // new phase entered
		STEP_BOSS_ENRAGE,       // enrage incoming
			STEP_COUNT
		};
		// Source row of each panel in assets/tutorial-notext.png (the sheet is 192px wide). The
		// first `crop` rows are the (now blank) caption band; the caption is drawn with the
		// FontSprite so it can be translated. A panel may also carry a small inline label,
		// drawn at (labelX, labelY) in sheet pixels relative to the panel's top row.
		struct PanelRect { long top; long bottom; long crop; long labelX; long labelY; };
		struct PanelText { const wchar_t* body; const wchar_t* label; };
		static const PanelText TEXTS[STEP_COUNT];
		static const PanelRect PANELS[STEP_COUNT];

		void TryQueue(Step s, bool condition);
		void DrawBossArt(Step s, sdlgf::GraphicsDevice* gd, sdlgf::Camera& cam, sdlgf::FontSprite* fs, float top, unsigned long long deltaTime);
		bool bossEnabled = false;

		void EnsureSkipButton(sdlgf::Camera& uiCamera);

		sdlgf::GraphicsDevice* device = nullptr;
		std::shared_ptr<sdlgf::Texture> uiTex;
		std::shared_ptr<sdlgf::TransformManager> uiTransformManager;
		std::shared_ptr<sdlgf::Font> uiFont = nullptr;
		std::shared_ptr<TextIconButton> skipBtn;
		bool skipRequested = false;

		std::shared_ptr<sdlgf::Texture> sheet;
		std::shared_ptr<sdlgf::StaticSprite> sprite;
		std::shared_ptr<sdlgf::Texture> dodgeTex;   // assets/tutorial-dodge.png, used by STEP_DODGE
		std::shared_ptr<sdlgf::StaticSprite> dodgeSprite;
		bool handled[STEP_COUNT] = { false }; // shown, or currently queued
		std::deque<Step> queue;               // pending panels, front() = the visible one
		float inputCooldown = 0.f;            // debounces the action that opened the panel
		float appearElapsed = 0.f;            // drives the "continue" hint pulse
	};
}
