#include "pch.h"
#include "KeyeproEnemy.h"
#include "LocalizationManager.h"
#include "KeyeEnemy.h"
#include "PopUpMessage.h"
#include "RNG.h"
#include <algorithm>
#include <utility>

void Demo::KeyeproEnemy::Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) {
	texture = graphicsDevice->GetAssets().GetTexture(L"assets/boss-Sheet.png");
	sprite = std::make_shared<sdlgf::AnimatedSprite>(texture, sdlgf::Utils::CreateRectsHorizontal(0, 0, 128, 128, 29), 6);
	sprite->SetOrigin(64, 64);
	sprite->SetScale(2.f);

	projTexture = graphicsDevice->GetAssets().GetTexture(L"assets/bossprojectile-Sheet.png");
	projFrames = sdlgf::Utils::CreateRectsHorizontal(0, 0, 32, 32, 5);
	shardTexture = graphicsDevice->GetAssets().GetTexture(L"assets/bossshard-Sheet.png");
	shardFrames = sdlgf::Utils::CreateRectsHorizontal(0, 0, 16, 16, 6);

	SetGoldReward(static_cast<int>(std::round(GetMaxHealth())));
	InitCardSpawnTrigger(camera, 128.f, 128.f);

	BossMechanics::Config cfg;
	cfg.phaseThresholds = { 0.66f, 0.33f };
	cfg.signatureEvery = 3;
	cfg.signatureEveryFinal = 2;
	cfg.interruptFraction = 0.10f; // 60 of 600 HP
	cfg.damagePerPhase = 0.20f;
	cfg.speedPerPhase = 0.08f;
	cfg.enrageTurn = 8;
	cfg.signatureTiming = BossMechanics::SignatureTiming::Before;
	cfg.signatureTimingFinal = BossMechanics::SignatureTiming::During;   // the last phase layers it over a pattern
	ConfigureBoss(cfg);
}

void Demo::KeyeproEnemy::Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime) {
	if (sprite) {
		sprite->Begin();
		auto [x, y] = GetWorldPosition();
		sprite->SetPosition(x, y);
		sprite->Draw(*camera, deltaTime);
		sprite->End();
	}
	IEnemy::Draw(graphicsDevice, camera, deltaTime);
}

int Demo::KeyeproEnemy::ScaleCount(int count) const {
	return (std::max)(1, static_cast<int>(std::round(count / patternPace)));
}

size_t Demo::KeyeproEnemy::BulletBudget() const {
	constexpr float BASE_BUDGET = 100.f;
	return static_cast<size_t>(BASE_BUDGET / patternPace);
}

void Demo::KeyeproEnemy::Update(unsigned long long deltaTime) {
	IEnemy::Update(deltaTime);
	// The minions serve the boss, so they go down with it.
	if (IsDead() && !minions.empty()) {
		for (const auto& weakMinion : minions) {
			if (auto minion = weakMinion.lock(); minion && !minion->IsDead()) minion->TakeDamage(999999.f, true);
		}
		minions.clear();
	}
}

int Demo::KeyeproEnemy::GetRandomPattern() {
	return RNG::Range(1, 6);
}

void Demo::KeyeproEnemy::OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn, std::vector<std::shared_ptr<IEnemy>>* enemies, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) {
	this->player = player;
	BossTurnBegin(currentTurn);

	float desperato = 1.f - static_cast<float>(this->GetHealth()) / static_cast<float>(this->GetMaxHealth()); // Desperation factor, ranges from 0 to 1 as health decreases

	if (enemies != nullptr && graphicsDevice != nullptr && camera != nullptr) {
		// The boss only calls for help once it is at half health or lower, and ever more
		// readily as it gets closer to death.
		constexpr float MINION_PHASE_DESPERATION = 0.5f;
		const bool forced = std::exchange(forceMinionSpawn, false);   // a phase change always calls for help
		if (forced || (desperato >= MINION_PHASE_DESPERATION && RNG::Range(0.f, 1.f) <= desperato)) {
			size_t keyeCount = 0;
			for (const auto& enemy : *enemies) {
				if (!enemy || enemy->IsDead())
				{
					continue;
				}
				if (std::dynamic_pointer_cast<KeyeEnemy>(enemy))
				{
					++keyeCount;
				}
			}

			constexpr size_t MAX_KEYE_ENEMIES = 4;
			const size_t spawnCount = (keyeCount < MAX_KEYE_ENEMIES)
				? (std::min)(static_cast<size_t>(1), MAX_KEYE_ENEMIES - keyeCount)
				: 0;

			if (spawnCount > 0 && onRequestSpawnEnemy) {
				// This runs as a deferred command, which the scene drains from inside its loop over
				// the enemy list. Hand the minion to the scene instead of appending to that list
				// here: a push_back would reallocate the vector the loop is iterating and leave it
				// reading freed memory. The scene inserts the minion once the loop has finished.
				CastAbility([this, spawnCount, graphicsDevice, camera]() {
					for (size_t i = 0; i < spawnCount; ++i) {
						float spawnX = 1200;
						float spawnY = 0;
						auto minion = std::make_shared<KeyeEnemy>(this->transformManager, 40.0f, spawnX, spawnY);
						minion->Init(graphicsDevice, camera);
						minion->SetOnRequestEnemyCard(this->onRequestEnemyCard);
						this->minions.push_back(minion);
						this->onRequestSpawnEnemy(minion);
					}
				}, popUpMessage, Tr(L"The boss spawned a minion!"));
			}
		}
	}

	constexpr float LOCK_CHANCE = 0.4f;
	if (RNG::Range(0.f, 1.f) <= std::max(LOCK_CHANCE, desperato)) {
		CastAbility([this]() {
			if (this->onRequestLockCard) this->onRequestLockCard(2);
			}, popUpMessage, Tr(L"Boss locks your mind!"));
	}

	// Squared so a high-HP boss almost never heals; it only becomes likely when close to death.
	if (RNG::Range(0.f, 1.f) <= desperato * desperato) {
		CastAbility([this]() {
			this->Heal(30.f);
			}, popUpMessage, Tr(L"Boss regenerates 30HP!"));
	}

	if (RNG::Range(0.f, 1.f) <= desperato) {
		CastAbility([this]() { 
			this->AddModifier(ModifierType::BuffDefense, 2, 30.0f, true); 
			}, popUpMessage, Tr(L"Boss fortifies itself with 30DEF!"));
	}

	if (currentTurn % 2 == 1 || desperato > 0.6f) {
		auto abilityRoll = RNG::Range(1, 3);
		if (abilityRoll == 1) {
			CastAbility([this]() { this->player.lock()->AddModifier(ModifierType::Vulnerable, 1, 5.0f, false, 0, this); }, popUpMessage, Tr(L"Boss lowers your defenses!"));
		}
		else if (abilityRoll == 2) {
			CastAbility([this]() { this->player.lock()->AddModifier(ModifierType::Weak, 2, 5.0f, false, 0, this); }, popUpMessage, Tr(L"Boss weakens your attacks!"));
		}
		else {
			CastAbility([this]() { this->AddModifier(ModifierType::BuffDamage, 2, 3.0f, true); }, popUpMessage, Tr(L"Boss enters a frenzy!"));
		}
	}
}

void Demo::KeyeproEnemy::StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies, std::shared_ptr<PopUpMessage> popUpMessage, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, int currentTurn) {
	this->player = player;

	float baseDamage = 5.f;

	// Every living minion shares the player's attention, so the boss's own patterns thin out
	// to compensate: slower spawns, and fewer of them so the phase lasts about as long.
	size_t minionCount = 0;
	if (enemies != nullptr) {
		for (const auto& enemy : *enemies) {
			if (enemy && !enemy->IsDead() && std::dynamic_pointer_cast<KeyeEnemy>(enemy)) ++minionCount;
		}
	}
	constexpr float PACE_PER_MINION = 0.2f;
	constexpr size_t MAX_EASED_MINIONS = 4;
	patternPace = 1.f + PACE_PER_MINION * (std::min)(minionCount, MAX_EASED_MINIONS);

	if (enemies != nullptr && graphicsDevice != nullptr && camera != nullptr) {
		RunBossAttack(
			[this, player](float scale) {   // signature: Root Access
				PushSignatureStep([this]() {
					if (onRequestLockCard) onRequestLockCard(3);
					if (auto lock = this->player.lock()) lock->AddModifier(ModifierType::EnergyDrain, 2, 1.0f, false, 0, this);
				});
				SignatureRootAccess(CalculateOutgoingDamage(5.f * scale));
			},
			[this, baseDamage](float scale) {
				const float scaledBase = baseDamage * scale;
				// Phase 2 adds Brute Force, phase 3 adds Kernel Panic.
				int patternId = GetSmartRandomPattern(1, 5 + (std::min)(bossPhase, 2));
				// Patterns that fire a bullet every few frames would drone on if each one pinged,
				// so they play their spawn sounds quietly or not at all.
				constexpr float SFX_BY_PATTERN[] = { 0.f, 0.3f, 0.5f, 0.5f, 0.6f, 0.f, 0.4f, 0.3f };
				projectiles.SetSfxScale(SFX_BY_PATTERN[patternId]);
				if (patternId == 1) PatternTargetedSniping(scaledBase);
				else if (patternId == 2) PatternEcholocation(scaledBase);
				else if (patternId == 3) PatternSwoopBite(scaledBase);
				else if (patternId == 4) PatternShatterVolley(scaledBase);
				else if (patternId == 5) PatternFanning(CalculateOutgoingDamage(1.f * scale));
				else if (patternId == 6) PatternBruteForce(scaledBase);
				else PatternKernelPanic(scaledBase);
			});
	}
}

void Demo::KeyeproEnemy::PatternTargetedSniping(float baseDamage) {
	auto currentPosition = std::make_shared<int>(0);

	for (int i = 0; i < ScaleCount(100); i++) {
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, baseDamage, currentPosition](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock(); lock && this->HasBulletRoom(1)) {
				float finalDamage = this->CalculateOutgoingDamage(baseDamage);
				*currentPosition = *currentPosition % 4 + 1; // Cycle through positions 1 to 4
				float x, y;
				switch (*currentPosition) {
				case 1: // Top
					x = 0;
					y = -350.f;
					break;
				case 2: // Bottom
					x = 0;
					y = 350.f;
					break;
				case 3: // Left
					x = -350.f;
					y = 0;
					break;
				case 4: // Right
					x = 350.f;
					y = 0;
					break;
				}

				projectiles.Spawn(
					lock,
					ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, x, y)
					.SetTargetPosition(lock->GetCollider().lock()->GetWorldX(), lock->GetCollider().lock()->GetWorldY())
					.SetVelocity(200.f)
					.SetDelay(0.f)
					.SetDecayTime(4.f)
					.SetDamage(finalDamage)
					.SetStatusEffect(ModifierType::Poison, 0.f, 1)
				);
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.1f * patternPace));
	}
}

void Demo::KeyeproEnemy::PatternEcholocation(float baseDamage) {
	const int BULLETS = (std::max)(5, ScaleCount(10));
	const int VELOCITY = 180;
	const int SPACING = 96;
	std::shared_ptr<int> yOffset = std::make_shared<int>(0);
	auto rightAttack = std::make_shared<sdlgf::CustomCommand>([this, baseDamage, yOffset, SPACING, BULLETS](std::function<void(void)> markFinished) {
		if (!this->HasBulletRoom(BULLETS)) { markFinished(); return; }
		float finalDamage = this->CalculateOutgoingDamage(baseDamage);
		for (int i = 0; i < BULLETS; i++) {
			if (auto lock = this->player.lock()) {
				float startY = (i - BULLETS / 2.f) * SPACING + *yOffset;
				projectiles.Spawn(
					lock,
					ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, 320, startY)
					.SetTrajectory(sdlgf::Vec2(-1, 0))
					.SetWave(50.f, 4.f)
					.SetDelay(i * 0.1f * patternPace)
					.SetDecayTime(4.f)
					.SetVelocity(VELOCITY)
					.SetDamage(finalDamage)
					.SetGhostSprite(projTexture, projFrames.front(), 16, 16)
					.SetStatusEffect(ModifierType::Freeze, 0.05f, 1)
				);
			}
		}
		*yOffset += 16;
		*yOffset %= SPACING;
		markFinished();
		});
	auto leftAttack = std::make_shared<sdlgf::CustomCommand>([this, baseDamage, yOffset, BULLETS](std::function<void(void)> markFinished) {
		if (!this->HasBulletRoom(BULLETS)) { markFinished(); return; }
		float finalDamage = this->CalculateOutgoingDamage(baseDamage);
		for (int i = 0; i < BULLETS; i++) {
			if (auto lock = this->player.lock()) {
				float startY = (i - BULLETS / 2.f) * SPACING + *yOffset;
				projectiles.Spawn(
					lock,
					ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, -320, startY)
					.SetTrajectory(sdlgf::Vec2(1, 0))
					.SetWave(50.f, 4.f)
					.SetDelay(i * 0.1f * patternPace)
					.SetDecayTime(4.f)
					.SetVelocity(VELOCITY)
					.SetDamage(finalDamage)
					.SetGhostSprite(projTexture, projFrames.front(), 16, 16)
				);
			}
		}
		*yOffset += 16;
		*yOffset %= SPACING;
		markFinished();
		});
	for (int i = 0; i < ScaleCount(40); i++) {
		if (RNG::Range(1, 2) == 1) commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>(*leftAttack));
		else commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>(*rightAttack));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.5f * patternPace));
	}
}

void Demo::KeyeproEnemy::PatternSwoopBite(float baseDamage) {
	const int BULLET_COUNT = (std::max)(4, ScaleCount(8));
	const float ANGLE_STEP = 0.3f * 8.f / BULLET_COUNT; // keep the fan as wide as the full one
	const float INITIAL_VELOCITY = 370.f;
	auto rightAttack = std::make_shared<sdlgf::CustomCommand>([this, baseDamage, BULLET_COUNT, ANGLE_STEP, INITIAL_VELOCITY](std::function<void(void)> markFinished) {
		if (auto lock = this->player.lock(); lock && this->HasBulletRoom(BULLET_COUNT)) {
			float finalDamage = this->CalculateOutgoingDamage(baseDamage);
			auto [px, py] = lock->GetCollider().lock()->GetWorldPosition();
            float x = 320.f;
            float y = 0;
            float dx = px - x;
            float dy = py - y;
			float baseAngle = std::atan2(dy, dx);

			for (int i = 0; i < BULLET_COUNT; i++) {
				float offsetAngle = (i - (BULLET_COUNT / 2)) * ANGLE_STEP;
				float finalAngle = baseAngle + offsetAngle;
				float targetX = x + std::cos(finalAngle) * 500.f;
				float targetY = y + std::sin(finalAngle) * 500.f;
				float spawnX = x + (i - (BULLET_COUNT / 2)) * 15.f;
				float spawnY = y - 10.f;

				projectiles.Spawn(
					lock,
					ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, spawnX, spawnY)
					.SetTargetPosition(targetX, targetY)
					.SetInitialVelocity(INITIAL_VELOCITY)
					.SetReturnAcceleration(180.f)
					.SetDelay(i * 0.05f * patternPace)
					.SetDecayTime(8.f)
					.SetDamage(finalDamage)
				);
			}
		}
		markFinished();
		});
	auto leftAttack = std::make_shared<sdlgf::CustomCommand>([this, baseDamage, BULLET_COUNT, ANGLE_STEP, INITIAL_VELOCITY](std::function<void(void)> markFinished) {
		if (auto lock = this->player.lock(); lock && this->HasBulletRoom(BULLET_COUNT)) {
			float finalDamage = this->CalculateOutgoingDamage(baseDamage);
			auto [px, py] = lock->GetCollider().lock()->GetWorldPosition();
            float x = -320.f;
            float y = 0;
            float dx = px - x;
            float dy = py - y;
			float baseAngle = std::atan2(dy, dx);

			for (int i = 0; i < BULLET_COUNT; i++) {
				float offsetAngle = (i - (BULLET_COUNT / 2)) * ANGLE_STEP;
				float finalAngle = baseAngle + offsetAngle;
				float targetX = x + std::cos(finalAngle) * 500.f;
				float targetY = y + std::sin(finalAngle) * 500.f;
				float spawnX = x + (i - (BULLET_COUNT / 2)) * 15.f;
				float spawnY = y - 10.f;

				projectiles.Spawn(
					lock,
					ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, spawnX, spawnY)
					.SetTargetPosition(targetX, targetY)
					.SetInitialVelocity(INITIAL_VELOCITY)
					.SetReturnAcceleration(180.f)
					.SetDelay(i * 0.05f * patternPace)
					.SetDecayTime(8.f)
					.SetDamage(finalDamage)
				);
			}
		}
		markFinished();
		});

	int dist = RNG::Range(30, 40);
	for (int i = 0; i < ScaleCount(dist); i++) {
		if (RNG::Range(1, 2) == 1) commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>(*leftAttack));
		else commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>(*rightAttack));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.5f * patternPace));
	}
}

// Shells cross the arena from one side and burst at a random point near its centre,
// throwing a ring of shards outward. The burst point moves every wave, so no corner
// stays safe and the player has to keep reading the incoming shell instead of settling.
void Demo::KeyeproEnemy::PatternShatterVolley(float baseDamage) {
	const int SHELLS_PER_WAVE = (std::max)(2, ScaleCount(3));
	// Wide enough that the three shells in a wave land as three separate pops the
	// player can read one at a time, rather than one wall of shards.
	constexpr float SHELL_STAGGER = 0.35f;
	constexpr float WAVE_GAP = 1.3f;
	constexpr float SHELL_VELOCITY = 180.f;
	constexpr float SPAWN_X = 320.f;
	constexpr float SPAWN_Y_RANGE = 120.f;
	// The battle box is 256px square around the origin. Keeping burst points well
	// inside it means the shards sweep across the arena rather than off its edge.
	constexpr float BURST_RANGE = 90.f;
	const int SHARDS = (std::max)(5, ScaleCount(8));
	constexpr float SHARD_VELOCITY = 100.f;
	// Shards clear the 256px box roughly 0.7s after a centre burst; 1.6s carries them
	// past the visible border without leaving dead sprites padding the phase out.
	constexpr float SHARD_DECAY = 1.6f;
	constexpr float SHARD_DAMAGE_SCALE = 0.6f;

	// Only the wave gap costs command time - the shells inside a wave are staggered by
	// their own spawn delay - so the barrage runs waves * WAVE_GAP, about 10.5-12s.
	// The last wave then needs its stagger, ~1s of shell flight and the shard decay to
	// play out: ~3.3s more, for 14-15s under fire. Enough that the player runs out of
	// easy dodges, and short of the 20s Echolocation spends, which is the point where
	// the pressure starts reading as a slog instead.
	const int waves = ScaleCount(RNG::Range(8, 9));
	for (int w = 0; w < waves; w++) {
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, baseDamage, SHELLS_PER_WAVE, SHARDS](std::function<void(void)> markFinished) {
			// A shell bursts into SHARDS more, so count them together against the budget.
			if (auto lock = this->player.lock(); lock && this->HasBulletRoom(static_cast<size_t>(SHELLS_PER_WAVE) * (1 + SHARDS))) {
				const float shellDamage = this->CalculateOutgoingDamage(baseDamage);
				const float shardDamage = this->CalculateOutgoingDamage(baseDamage * SHARD_DAMAGE_SCALE);
				for (int i = 0; i < SHELLS_PER_WAVE; i++) {
					const float spawnX = (RNG::Range(1, 2) == 1) ? -SPAWN_X : SPAWN_X;
					const float spawnY = RNG::Range(-SPAWN_Y_RANGE, SPAWN_Y_RANGE);
					const float burstX = RNG::Range(-BURST_RANGE, BURST_RANGE);
					const float burstY = RNG::Range(-BURST_RANGE, BURST_RANGE);

					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, spawnX, spawnY)
						.SetSplitOnArrival(burstX, burstY, SHARDS, SHARD_VELOCITY)
						.SetSplitRandomAngle()
						.SetSplitDecayTime(SHARD_DECAY)
						.SetSplitDamage(shardDamage)
						.SetShardTexture(shardTexture, shardFrames, 12, 8, 8, 4, 4)
						.SetVelocity(SHELL_VELOCITY)
						.SetDelay(i * SHELL_STAGGER * patternPace)
						.SetDecayTime(4.f)
						.SetDamage(shellDamage)
						.SetGhostSprite(projTexture, projFrames.front(), 16, 16)
						.SetStatusEffect(ModifierType::Burn, 1.f, 1)
					);
				}
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(WAVE_GAP * patternPace));
	}
}

void Demo::KeyeproEnemy::PatternFanning(float projDamage)
{
	const int WAVE_COUNT = ScaleCount(15);
	const int BULLET_COUNT = (std::max)(5, ScaleCount(10));
	const float SPAWN_DISTANCE = 400.f;
	const float SPREAD_ANGLE = 60.f * (3.14159265f / 180.f); // Convert degrees to radians
	const float BASE_ANGLE = RNG::Range(0.f, 360.f) * (3.14159265f / 180.f);
	const float ANGLE_INCREMENT = SPREAD_ANGLE / (BULLET_COUNT - 1);
	const float DELAY_BETWEEN_BULLETS = 0.01f * patternPace;
	const float DELAY_BETWEEN_WAVES = 0.03f * patternPace;
	const float JITTER_RADIUS = 250.f;
	for (int wave = 0; wave < WAVE_COUNT; wave++) {
		for (int i = 0; i < BULLET_COUNT; i++) {
			float angle = BASE_ANGLE - SPREAD_ANGLE / 2 + ANGLE_INCREMENT * i;
			sdlgf::Vec2 dir{ std::cos(angle), std::sin(angle) };
			float jitterAngle = RNG::Range(0.f, 360.f) * (3.14159265f / 180.f);
			float jitterDist = std::sqrt(RNG::Range(0.f, 1.f)) * JITTER_RADIUS;
			float jitterX = std::cos(jitterAngle) * jitterDist;
			float jitterY = std::sin(jitterAngle) * jitterDist;
			commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, dir, SPAWN_DISTANCE, jitterX, jitterY](std::function<void(void)> markFinished) {
				if (auto lock = this->player.lock(); lock && this->HasBulletRoom(1)) {
					auto [px, py] = lock->GetWorldPosition();
					float spawnX = px - dir.x * SPAWN_DISTANCE + jitterX;
					float spawnY = py - dir.y * SPAWN_DISTANCE + jitterY;
					auto desc = ProjectileDesc(projTexture, projFrames, 12, 8, 8, 16, 16, spawnX, spawnY)
						.SetTrajectory(dir)
						.SetVelocity(100.f)
						.SetDecayTime(8.f)
						.SetReturnAcceleration(200.f)
						.SetWave(100.f, 0.5f)
						.SetDamage(projDamage)
						.SetStatusEffect(
							ModifierType::Burn, 1.f, 1
						);
					projectiles.Spawn(lock, desc);
				}
				markFinished();
				}));
			commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(DELAY_BETWEEN_BULLETS));
		}
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(DELAY_BETWEEN_WAVES));
	}

}

namespace {
	constexpr float KEYEPRO_PI = 3.14159265359f;
}

// "Root Access" - signature. A blade of laser sweeps around the arena centre, one telegraphed step after
// another, so the safe spot is always just ahead of it. In the last phase a second blade trails it at
// right angles.
void Demo::KeyeproEnemy::SignatureRootAccess(float damage)
{
	constexpr int STEPS = 14;
	constexpr float STEP_ANGLE = 0.23f;
	constexpr float STEP_DELAY = 0.26f;
	constexpr float WARN = 0.8f;
	constexpr float FIRE = 0.3f;
	constexpr float LENGTH = 560.f;
	constexpr float THICKNESS = 20.f;
	const bool twoBlades = bossPhase >= 2;
	const float start = RNG::Range(0.f, KEYEPRO_PI);
	const float direction = (RNG::Range(1, 2) == 1) ? 1.f : -1.f;

	std::weak_ptr<Player> weakTarget = player;
	patternBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, weakTarget, damage, twoBlades, start, direction](std::function<void(void)> markFinished) {
		if (auto lock = weakTarget.lock()) {
			for (int i = 0; i < STEPS; ++i) {
				for (int blade = 0; blade < (twoBlades ? 2 : 1); ++blade) {
					const float angle = start + direction * i * STEP_ANGLE + blade * (KEYEPRO_PI * 0.5f);
					LaserDesc beam(0.f, 0.f, angle, LENGTH);
					beam.SetThickness(THICKNESS).SetGlowThickness(THICKNESS).SetDelay(i * STEP_DELAY + blade * STEP_DELAY * 0.5f)
						.SetWarnTime(WARN).SetFireTime(FIRE).SetDamage(damage)
						.SetColors(COLOR_ARGB(150, 200, 80, 255), COLOR_ARGB(120, 140, 40, 255), 0xFFFFFFFF);
					beam.warnThickness = 6.f;
					projectiles.Spawn(lock, beam);
				}
			}
		}
		markFinished();
		}));
	patternBuffer->PushCommand(std::make_shared<sdlgf::DelayCommand>((STEPS - 1) * STEP_DELAY + STEP_DELAY * 0.5f + WARN + FIRE + 0.2f));
}

// "Brute Force" (phase 2) - walls of bullets alternate between falling and sliding in, each with a
// three-lane gap that hops. The player has to read which axis is coming next.
void Demo::KeyeproEnemy::PatternBruteForce(float projDamage)
{
	constexpr int LANES = 12;
	constexpr int GAP = 3;
	constexpr float SPAN = 256.f;
	constexpr float STEP = SPAN / (LANES - 1);
	constexpr float SPAWN = 270.f;
	constexpr float SPEED = 200.f;
	const int waves = ScaleCount(12);

	int gap = RNG::Range(0, LANES - GAP);
	for (int w = 0; w < waves; ++w) {
		const bool vertical = (w % 2 == 0);
		const int thisGap = gap;
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, vertical, thisGap](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock(); lock && this->HasBulletRoom(LANES)) {
				for (int c = 0; c < LANES; ++c) {
					if (c >= thisGap && c < thisGap + GAP) continue;
					const float lane = -SPAN * 0.5f + c * STEP;
					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, vertical ? lane : -SPAWN, vertical ? -SPAWN : lane)
						.SetTrajectory(vertical ? sdlgf::Vec2(0.f, 1.f) : sdlgf::Vec2(1.f, 0.f))
						.SetVelocity(SPEED)
						.SetDecayTime(3.2f)
						.SetDamage(projDamage)
					);
				}
			}
			markFinished();
			}));
		gap = std::clamp(gap + RNG::Range(-4, 4), 0, LANES - GAP);
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.8f * patternPace));
	}
}

// "Kernel Panic" (phase 3) - four arms of bullets wind inward from outside the arena in a slow spiral,
// with an aimed bullet thrown in now and then to punish drifting along the spiral.
void Demo::KeyeproEnemy::PatternKernelPanic(float projDamage)
{
	constexpr int ARMS = 4;
	constexpr float RADIUS = 175.f;
	constexpr float SWIRL = 0.55f;          // how far each bullet's heading is rotated off straight-in
	constexpr float SPEED = 135.f;
	const int ticks = ScaleCount(50);

	auto angle = std::make_shared<float>(RNG::Range(0.f, KEYEPRO_PI * 2.f));
	for (int t = 0; t < ticks; ++t) {
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, angle, t](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock(); lock && this->HasBulletRoom(ARMS + 1)) {
				for (int arm = 0; arm < ARMS; ++arm) {
					const float a = *angle + arm * (KEYEPRO_PI * 2.f / ARMS);
					const float inX = -std::cos(a), inY = -std::sin(a);
					const sdlgf::Vec2 dir(inX * std::cos(SWIRL) - inY * std::sin(SWIRL), inX * std::sin(SWIRL) + inY * std::cos(SWIRL));
					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, std::cos(a) * RADIUS, std::sin(a) * RADIUS)
						.SetTrajectory(dir)
						.SetVelocity(SPEED)
						.SetDecayTime(2.0f)
						.SetDamage(projDamage)
					);
				}
				if (t % 10 == 9) {
					auto [px, py] = lock->GetWorldPosition();
					const float sx = std::cos(*angle) * RADIUS, sy = std::sin(*angle) * RADIUS;
					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 16, 16, 16, 16, sx, sy)
						.SetTargetPosition(px, py)
						.SetVelocity(270.f)
						.SetDecayTime(2.5f)
						.SetDamage(projDamage)
					);
				}
				*angle += 0.42f;
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.12f * patternPace));
	}
}
