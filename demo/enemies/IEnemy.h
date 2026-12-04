#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "Player.h"
#include "ProjectileSystem.h"
#include <functional>
#include <vector>
#include <deque>
#include "EnemyDialogue.h"
#include "ICombatant.h"
#include "StatusDisplay.h"
#include "BossMechanics.h"
namespace Demo {
	class PopUpMessage;

	class IEnemy : public ICombatant {
	protected:
		int goldReward = 0;
		std::vector<std::string> cardDropPool;
		int cardDropMin = 1;
		int cardDropMax = 1;
		struct DamageIndicator {
			std::wstring text;
			float offsetX = 0.f;
			float offsetY = 0.f;
			float vx = 0.f;
			float vy = 0.f;
			unsigned long long elapsed = 0;
			sdlgf::Color textColor = 0xFFFF4444;
		};
		bool isOnStandby = true;
		// "This enemy just debuffed you": a flash + ring on the enemy, an orb flying to the player,
		// an impact ring there, and the debuff's icon and name floating up above the enemy.
		struct DebuffEffect {
			RECT iconRect{ 0, 0, 0, 0 };
			std::wstring name;
			sdlgf::Color color = 0xFFFFFFFF;
			std::weak_ptr<sdlgf::IGameObject> target;
			float targetX = 0.f;
			float targetY = 0.f;
			float elapsed = 0.f;
		};
		std::vector<DebuffEffect> debuffEffects;
		void UpdateDebuffEffects(unsigned long long deltaTime);
		void DrawDebuffEffects(sdlgf::Camera* camera, unsigned long long deltaTime);
		std::function<void(int)> onRequestLockCard = nullptr;
		// Hands a newly created enemy to the battle scene instead of touching its enemy list
		// directly. Spawns run from deferred commands inside the scene's enemy update loop, so
		// inserting straight into that vector would reallocate it mid-iteration.
		std::function<void(std::shared_ptr<IEnemy>)> onRequestSpawnEnemy = nullptr;
		std::function<void(int)> onRequestVisionDebuff = nullptr;

		// ---- Boss mechanics (BossMechanics.h). All inert while isBoss == false. -------------------
		bool isBoss = false;
		BossMechanics::Config bossCfg;
		int bossPhase = 0;                 // 0-based; shown to the player as phase + 1
		int signatureCountdown = 0;
		bool signatureArmed = false;       // announced this turn, fires in StartAttack
		int interruptThreshold = 0;
		int damageTakenThisTurn = 0;       // from the player's cards since this turn began
		std::function<void(const std::wstring&, sdlgf::Color, float)> onRequestBanner = nullptr;
		void ConfigureBoss(const BossMechanics::Config& cfg);
		// Call first thing in the subclass's OnTurnBegin.
		void BossTurnBegin(int currentTurn);
		// Runs the signature (unless interrupted) and then one ordinary pattern. Both callbacks get the
		// phase damage scale: multiply it into your base damage before CalculateOutgoingDamage.
		void RunBossAttack(const std::function<void(float)>& signature, const std::function<void(float)>& ordinary);
		// Subclass hook, called once per phase entered (phase >= 1). Runs inside OnTurnBegin.
		virtual void OnBossPhaseEnter(int phase) {}

		// The shared signature shape: lanes of telegraphed laser across the 256px arena with a gap that
		// hops between rounds.
		struct BeamSweepParams {
			bool vertical = true;      // true: beams run top-bottom (player sidesteps left/right)
			int lanes = 8;
			int gapLanes = 2;          // open lanes
			int rounds = 3;
			float warn = 1.6f;         // seconds of telegraph
			float fire = 0.7f;
			float stride = 1.5f;       // seconds between rounds (rounds overlap, so the next gap is readable)
			float damage = 4.f;        // already scaled
			sdlgf::Color warnColor = COLOR_ARGB(150, 255, 170, 70);
			sdlgf::Color glowColor = COLOR_ARGB(120, 255, 120, 20);
			sdlgf::Color coreColor = 0xFFFFFFFF;
		};
		void PatternBeamSweep(const std::shared_ptr<Player>& target, const BeamSweepParams& p);
		std::shared_ptr<sdlgf::RectangleTrigger> cardSpawnTrigger;
		std::function<void(std::shared_ptr<IEnemy>)> onRequestEnemyCard = [](std::shared_ptr<IEnemy>) {};
		std::vector<DamageIndicator> damageIndicators;
		// Health readout: the number eases towards the real value instead of snapping, so a hit
		// visibly counts down, and the text flashes and jolts when it changes.
		float hpShown = 0.f;
		bool hpShownInit = false;
		int hpLastSeen = 0;
		float hpFlashMs = -1.f;      // < 0 = not flashing
		bool hpFlashHeal = false;
		sdlgf::Shake hpShake;
		std::shared_ptr<sdlgf::Font> font;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		ProjectileSystem projectiles;
		sdlgf::CommandBuffer commandBuffer;
		sdlgf::CommandBuffer animationBuffer;
		// A boss's signature attack that runs alongside its ordinary pattern. Updated with the others;
		// IsDoneAttacking waits for it.
		sdlgf::CommandBuffer signatureBuffer;
		// Where the pattern being written right now pushes its commands: commandBuffer normally,
		// signatureBuffer while a signature is scheduled to run alongside the ordinary pattern.
		// Signature code must push to *patternBuffer, never to commandBuffer directly.
		sdlgf::CommandBuffer* patternBuffer = &commandBuffer;
		// Runs `fn` when the signature actually starts (so a debuff lands with the attack, not before it).
		void PushSignatureStep(std::function<void()> fn);
		std::shared_ptr<sdlgf::Texture> uiTexture;
		std::shared_ptr<sdlgf::StaticSprite> uiSprite;
		std::shared_ptr<StatusRenderer> statusRenderer;
		std::shared_ptr<sdlgf::Texture> hitImpactTexture;
		std::vector<std::shared_ptr<sdlgf::AnimatedSprite>> hitImpactSprites;
		sdlgf::GraphicsDevice* graphicsDevice = nullptr;
		unsigned long long timeSinceStart = 0;
		// Speech bubble: lines wait in a queue and are shown one at a time next to the enemy.
		// What each enemy type says lives in EnemyDialogue.
		struct SpeechLine {
			std::wstring text;
			float delayMs = 0.f; // wait before this line shows, e.g. for the battle's transition-in
		};
		static constexpr float SPEECH_SHOW_MS = 2600.f;
		static constexpr float SPEECH_FADE_MS = 180.f;
		static constexpr float SPEECH_MAX_TEXT_W = 230.f;
		static constexpr size_t MAX_QUEUED_SPEECH = 3;
		std::deque<SpeechLine> speechQueue;
		float speechElapsed = 0.f; // how long the front line has been on screen
		bool saidHurtLine = false;
		std::shared_ptr<sdlgf::FontSprite> speechFontSprite;
		void UpdateSpeech(unsigned long long deltaTime);
		// Says the hurt line the first time this enemy drops to half health or below.
		void CheckHurtLine();
		// The speech line EnemyDialogue pairs with this ability popup text, or empty if none.
		std::wstring FindAbilitySpeech(const std::wstring& message) const;
		// Ability lines wait here from OnTurnBegin (where abilities are cast) until the battle scene
		// starts the attack countdown, so the enemy says them right before it attacks. Extra abilities
		// in the same turn only go to the battle log, so the lines fit the countdown.
		static constexpr size_t MAX_ABILITY_LINES_PER_TURN = 1;
		std::vector<std::wstring> pendingAbilityLines;
		void SetGoldReward(int reward) { goldReward = reward; }
		void SetCardDropPool(std::vector<std::string> pool, int minCount = 1, int maxCount = 1) {
			cardDropPool = std::move(pool);
			cardDropMin = minCount;
			cardDropMax = maxCount;
		}
		int lastPattern = -1;
		int streakCount = 0;
		int GetSmartRandomPattern(const int&& minPattern, const int&& maxPattern);

		// Main body sprite, tinted/scaled by the death animation. Null means particles only.
		virtual sdlgf::ISprite* GetBodySprite() { return nullptr; }

		// Programmatic death animation: red flash, fade + shrink, then a burst of particles.
		// IsDoneAttacking() stays false until it finishes so the scene waits before collecting.
		static constexpr float DEATH_FLASH_MS = 150.f;
		static constexpr float DEATH_DURATION_MS = 800.f; // burst lifetime (500ms) after the flash
		bool isDying = false;
		float deathTimer = 0.f;
		float deathBaseScale = 1.f;
		bool deathBurstSpawned = false;
		std::shared_ptr<sdlgf::Texture> deathParticleTexture;
		std::unique_ptr<sdlgf::ParticleSystem> deathParticles;
		void BeginDeath();
		void UpdateDeath(unsigned long long deltaTime);
	public:
		// Class name without namespace, e.g. "SpamEnemy" - the same names EnemyFactory uses.
		std::string GetTypeName() const;
		// This enemy's lines from EnemyDialogue, or null if it has none.
		const EnemyDialogue::Lines* GetDialogue() const;
		// Queues a line for the speech bubble.
		void Say(const std::wstring& text, float delayMs = 0.f);
		void SayIntro(float delayMs = 0.f);
		void SayTaunt();
		// Says the ability lines held since the start of the turn. Called when the attack countdown starts.
		// Says the ability lines held since the start of the turn. Called when the attack countdown
		// starts; returns true if there was anything to say.
		bool SayPendingAbilityLines();
		// A line is on screen or still waiting in the speech queue.
		bool IsSpeaking() const { return !speechQueue.empty(); }
		// Drawn by the battle scene after everything else in the battle area, so nothing covers it.
		void DrawSpeech(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime);

		IEnemy(std::weak_ptr<sdlgf::TransformManager> tm, int maxHealth) : ICombatant(tm, maxHealth) { projectiles.SetOwner(this); }

		IEnemy(std::weak_ptr<sdlgf::TransformManager> tm, int maxHealth, float x, float y, float rot = 0, float sx = 1, float sy = 1) : ICombatant(tm, maxHealth, x, y, rot, sx, sy) { projectiles.SetOwner(this); }

		IEnemy(std::weak_ptr<sdlgf::TransformManager> tm, std::weak_ptr<sdlgf::IGameObject> parent, int maxHealth, float x, float y, float rot = 0, float sx = 1, float sy = 1) : ICombatant(tm, parent, maxHealth, x, y, rot, sx, sy) { projectiles.SetOwner(this); }
		void InitCardSpawnTrigger(sdlgf::Camera* camera, float width, float height);
		void SetOnRequestEnemyCard(std::function<void(std::shared_ptr<IEnemy>)> callback);
		virtual void Update(unsigned long long deltaTime);
		virtual void Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime);
		bool TakeDamage(float damage, bool ignoreArmor = false);
		virtual void StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies = nullptr, std::shared_ptr<PopUpMessage> popUpMessage = nullptr, sdlgf::GraphicsDevice* graphicsDevice = nullptr, sdlgf::Camera* camera = nullptr, int currentTurn = 1) = 0;
		void SetState(bool isOnStandby);
		bool IsOnStandby() const { return isOnStandby; }
		bool IsDoneAttacking();
		int GetGoldReward() const { return goldReward; }
		std::vector<std::string> RollCardDrops() const;
		// On-screen size of the sprite, used by the battle scene to pack enemies without
		// overlapping them. Subclasses that draw larger art override these; the default matches
		// the common 64px frame at the 2x scale every enemy sets in Init.
		// Deliberately separate from cardSpawnTrigger, which is the click box.
		virtual float GetBodyWidth() const { return 128.f; }
		virtual float GetBodyHeight() const { return 128.f; }
		std::weak_ptr<sdlgf::RectangleTrigger> GetCardSpawnTrigger() const { return cardSpawnTrigger; }
		void SetOnRequestLockCard(std::function<void(int)> callback) { onRequestLockCard = callback; }
		void SetOnRequestSpawnEnemy(std::function<void(std::shared_ptr<IEnemy>)> callback) { onRequestSpawnEnemy = callback; }
		void SetOnRequestVisionDebuff(std::function<void(int)> callback) { onRequestVisionDebuff = callback; }
		bool IsBoss() const { return isBoss; }
		int GetBossPhase() const { return bossPhase; }
		int GetBossPhaseCount() const { return static_cast<int>(bossCfg.phaseThresholds.size()) + 1; }
		const std::vector<float>& GetBossPhaseThresholds() const { return bossCfg.phaseThresholds; }
		bool IsSignatureArmed() const { return signatureArmed; }
		int GetInterruptThreshold() const { return interruptThreshold; }
		int GetDamageTakenThisTurn() const { return damageTakenThisTurn; }
		int GetTurnsUntilSignature() const { return signatureCountdown; }
		int GetEnrageTurn() const { return bossCfg.enrageTurn; }
		void SetOnRequestBanner(std::function<void(const std::wstring&, sdlgf::Color, float)> cb) { onRequestBanner = std::move(cb); }
		virtual void OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn) {}
		virtual void OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn, std::vector<std::shared_ptr<IEnemy>>* enemies, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) {
			OnTurnBegin(player, popUpMessage, currentTurn);
		}

		void OnDebuffInflicted(ICombatant& target, ModifierType type) override;
		bool TakeIndirectDamage(float damage, DamageType type) override;
		void SpawnHealText(int actualHeal) override;
		void CastAbility(std::function<void()> effect, std::shared_ptr<PopUpMessage> popUpMessage, const std::wstring& message);

	protected:
		virtual std::vector<int>& GetPatternOrder() = 0;
		virtual size_t& GetCurrentPatternIndex() = 0;
	};

	template <typename T>
	class EnemyBase : public IEnemy {
	protected:
		std::vector<int>& GetPatternOrder() override {
			static std::vector<int> patternOrder;
			return patternOrder;
		}
		size_t& GetCurrentPatternIndex() override {
			static size_t currentIndex = 0;
			return currentIndex;
		}
	public:
		using IEnemy::IEnemy;
	};
}