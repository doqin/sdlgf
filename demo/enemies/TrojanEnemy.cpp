#include "pch.h"
#include "TrojanEnemy.h"
#include "LocalizationManager.h"
#include "RNG.h"
#include "PopUpMessage.h"

void Demo::TrojanEnemy::Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) {
	texture = graphicsDevice->GetAssets().GetTexture(L"assets/trojan.png");
	sprite = std::make_shared<sdlgf::AnimatedSprite>(texture, sdlgf::Utils::CreateRectsHorizontal(0, 0, 96, 96, 12), 12);
	sprite->SetOrigin(52, 52);
	sprite->SetScale(2.f);

	projTexture = graphicsDevice->GetAssets().GetTexture(L"assets/arrow_1.png"); //TODO: Change the projectile asset to a proper one
	projFrames = sdlgf::Utils::CreateRectsHorizontal(0, 0, 16, 16, 4);

	SetGoldReward(static_cast<int>(std::round(GetMaxHealth())));
	SetCardDropPool({ "StaticChargeCard", "WeaknessCard", "BarrageCard" }, 1, 3);
	InitCardSpawnTrigger(camera, 128.f, 128.f);

	BossMechanics::Config cfg;
	cfg.phaseThresholds = { 0.66f, 0.33f };
	cfg.signatureEvery = 3;
	cfg.signatureEveryFinal = 2;
	cfg.interruptFraction = 0.12f; // 42 of 350 HP
	cfg.damagePerPhase = 0.25f;
	cfg.speedPerPhase = 0.10f;
	cfg.enrageTurn = 8;
	cfg.signatureTiming = BossMechanics::SignatureTiming::During;
	cfg.signatureTimingFinal = BossMechanics::SignatureTiming::During;
	ConfigureBoss(cfg);
}

void Demo::TrojanEnemy::OnBossPhaseEnter(int phase)
{
	(void)phase;
	// One turn only: inverted controls during a dodge phase are harsh.
	if (auto lock = this->player.lock()) lock->AddModifier(ModifierType::InvertedControls, 1, 0.f, false, 0, this);
}

void Demo::TrojanEnemy::Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime) {
	if (sprite) {
		sprite->Begin();
		auto [x, y] = GetWorldPosition();
		sprite->SetPosition(x, y);
		sprite->Draw(*camera, deltaTime);
		sprite->End();
	}
	IEnemy::Draw(graphicsDevice, camera, deltaTime);
}

int Demo::TrojanEnemy::GetRandomPattern() {
	return RNG::Range(1, 2);
}

void Demo::TrojanEnemy::OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn) {
	this->player = player;
	BossTurnBegin(currentTurn);
	auto desperato = 1.f - (static_cast<float>(GetHealth()) / static_cast<float>(GetMaxHealth()));

	if (currentTurn % 2 == 1 || desperato > 0.6f) {
		auto ability = RNG::Range(1, 2);
		if (ability == 1) {
			// Apply Weak to player
			CastAbility([this]() {
				if (auto lock = this->player.lock()) lock->AddModifier(ModifierType::Weak, 1, 0.f, false, 0, this);
				}, popUpMessage, Tr(L"Trojan corrupts your systems!"));
		}
		else {
			// Counter physical attack
			CastAbility([this]() {
				this->AddModifier(ModifierType::BuffDefense, 2, 60.f, true);
				}, popUpMessage, Tr(L"Trojan fortifies its defenses!"));
		}
	}
}

void Demo::TrojanEnemy::StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies, std::shared_ptr<PopUpMessage> popUpMessage, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, int currentTurn) {
	this->player = player;

	RunBossAttack(
		[this, player](float scale) {   // signature: Ransomware
			PushSignatureStep([this]() { if (onRequestLockCard) onRequestLockCard(2); });
			SignatureRansomware(CalculateOutgoingDamage(3.f * scale));
		},
		[this](float scale) {
			// Phase 2 adds Backdoor, phase 3 adds Rootkit.
			auto pattern = GetSmartRandomPattern(1, 3 + (std::min)(bossPhase, 2));
			if (pattern == 1) PatternTrojanBolt(CalculateOutgoingDamage(2.f * scale));
			else if (pattern == 2) PatternVirusSpread(CalculateOutgoingDamage(3.f * scale));
			else if (pattern == 3) PatternFanning(CalculateOutgoingDamage(3.f * scale));
			else if (pattern == 4) PatternBackdoor(CalculateOutgoingDamage(3.f * scale));
			else PatternRootkit(CalculateOutgoingDamage(2.5f * scale));
		});
}

void Demo::TrojanEnemy::PatternTrojanBolt(float projDamage) {
	const int WAVES = 30;
	const int BULLET_PER_BURST = 3;
	const float BURST_DELAY = 0.04f;
	const float DELAY_BETWEEN_WAVES = 0.02f;
	const float DISTANCE_FROM_PLAYER = 300.f;
	for (int j = 0; j < WAVES; j++) {
		const int side = RNG::Range(1, 4); // 1 = top, 2 = right, 3 = bottom, 4 = left
		for (int i = 0; i < BULLET_PER_BURST; i++) {
			float x;
			float y;
			switch (side) {
			case 1:
				x = RNG::Range(-100.f, 100.f);
				y = -DISTANCE_FROM_PLAYER;
				break;
			case 2:
				x = DISTANCE_FROM_PLAYER;
				y = RNG::Range(-100.f, 100.f);
				break;
			case 3:
				x = RNG::Range(-100.f, 100.f);
				y = DISTANCE_FROM_PLAYER;
				break;
			case 4:
				x = -DISTANCE_FROM_PLAYER;
				y = RNG::Range(-100.f, 100.f);
				break;
			}
			commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, x, y](std::function<void(void)> markFinished) {
				if (auto lock = this->player.lock()) {
					auto [px, py] = lock->GetWorldPosition();
					auto desc = ProjectileDesc(projTexture, projFrames, 12, 8, 8, 16, 16, x, y)
						.SetTargetPosition(px, py)
						.SetVelocity(400.f)
						//.SetHoming(3.f)
						.SetReturnAcceleration(200.f)
						.SetDecayTime(5.f)
						.SetDamage(projDamage);
					desc.SetStatusEffect(
						ModifierType::Burn, BURN_VALUE, BURN_DURATION
					);
					projectiles.Spawn(lock, desc);
				}
				markFinished();
				}));
			commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(BURST_DELAY));
		}
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(BURST_DELAY * BULLET_PER_BURST + DELAY_BETWEEN_WAVES));
	}
}

void Demo::TrojanEnemy::PatternVirusSpread(float projDamage) {
	const int BULLET_COUNT = 8;
	const int WAVE_COUNT = 15;
	const float SPAWN_DISTANCE = 350.f;
	const float JITTER_RADIUS = 70.f;

	for (int wave = 0; wave < WAVE_COUNT; wave++) {
		float baseAngleOffset = RNG::Range(0.f, 360.f) * (3.14159265f / 180.f);
		for (int i = 0; i < BULLET_COUNT; i++) {
			float angle = baseAngleOffset + (2.0f * 3.14159265f / BULLET_COUNT) * i;
			sdlgf::Vec2 dir{ std::cos(angle), std::sin(angle) };
			float waveAmp = 4.0f;
			float waveFreq = 0.5f;

			float jitterAngle = RNG::Range(0.f, 360.f) * (3.14159265f / 180.f);
			float jitterDist = std::sqrt(RNG::Range(0.f, 1.f)) * JITTER_RADIUS;
			float jitterX = std::cos(jitterAngle) * jitterDist;
			float jitterY = std::sin(jitterAngle) * jitterDist;

			commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, dir, waveAmp, waveFreq, jitterX, jitterY, SPAWN_DISTANCE](std::function<void(void)> markFinished) {
				if (auto lock = this->player.lock()) {
					auto [px, py] = lock->GetWorldPosition();

					float spawnX = px - dir.x * SPAWN_DISTANCE + jitterX;
					float spawnY = py - dir.y * SPAWN_DISTANCE + jitterY;

					auto desc = ProjectileDesc(projTexture, projFrames, 12, 8, 8, 16, 16, spawnX, spawnY)
						.SetTrajectory(dir)
						.SetVelocity(100.f)
						.SetWave(waveAmp, waveFreq)
						.SetDecayTime(8.5f)
						.SetDamage(projDamage);
					desc.SetRandomStatusEffect(
						ModifierType::Freeze, FREEZE_VALUE, FREEZE_DURATION,
						ModifierType::Burn, BURN_VALUE, BURN_DURATION
					);
					projectiles.Spawn(lock, desc);
				}
				markFinished();
				}));
		}
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(wave == 0 ? 0.35f : 1.f));
	}
}

void Demo::TrojanEnemy::PatternFanning(float projDamage)
{
	const int WAVE_COUNT = 10;
	const int BULLET_COUNT = 10;
	const float SPAWN_DISTANCE = 400.f;
	const float SPREAD_ANGLE = 60.f * (3.14159265f / 180.f); // Convert degrees to radians
	const float BASE_ANGLE = RNG::Range(0.f, 360.f) * (3.14159265f / 180.f);
	const float ANGLE_INCREMENT = SPREAD_ANGLE / (BULLET_COUNT - 1);
	const float DELAY_BETWEEN_BULLETS = 0.01f;
	const float DELAY_BETWEEN_WAVES = 0.03f;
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
				if (auto lock = this->player.lock()) {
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
							ModifierType::Burn, BURN_VALUE, BURN_DURATION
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

// "Ransomware" - signature, runs alongside the ordinary pattern. Every round drops a cross of beams
// through wherever the player is standing right now, so the answer is to keep moving and to stay out
// of the lines the previous round is still burning.
void Demo::TrojanEnemy::SignatureRansomware(float damage)
{
	constexpr float WARN = 1.1f;
	constexpr float FIRE = 0.5f;
	constexpr float STRIDE = 0.95f;
	constexpr float LENGTH = 320.f;
	constexpr float THICKNESS = 22.f;
	const int rounds = bossPhase >= 2 ? 6 : 5;

	std::weak_ptr<Player> weakTarget = player;
	for (int r = 0; r < rounds; ++r) {
		patternBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, weakTarget, damage](std::function<void(void)> markFinished) {
			if (auto lock = weakTarget.lock()) {
				auto [px, py] = lock->GetWorldPosition();
				for (int vertical = 0; vertical < 2; ++vertical) {
					LaserDesc beam = vertical ? LaserDesc::Vertical(px, 0.f, LENGTH) : LaserDesc::Horizontal(py, 0.f, LENGTH);
					beam.SetThickness(THICKNESS).SetGlowThickness(THICKNESS).SetWarnTime(WARN).SetFireTime(FIRE).SetDamage(damage)
						.SetColors(COLOR_ARGB(150, 255, 60, 60), COLOR_ARGB(120, 255, 20, 20), 0xFFFFFFFF);
					beam.warnThickness = 6.f;
					projectiles.Spawn(lock, beam);
				}
			}
			markFinished();
			}));
		if (r + 1 < rounds) patternBuffer->PushCommand(std::make_shared<sdlgf::DelayCommand>(STRIDE));
	}
	patternBuffer->PushCommand(std::make_shared<sdlgf::DelayCommand>(WARN + FIRE + 0.2f));
}

// "Backdoor" (phase 2) - five-bullet volleys from alternating walls that fly through the arena,
// overshoot, and come back. Dodging the first pass is half of it; the return trip is the other half.
void Demo::TrojanEnemy::PatternBackdoor(float projDamage)
{
	constexpr int VOLLEYS = 18;
	constexpr int COUNT = 5;
	constexpr float STEP = 0.28f;
	constexpr float WALL_X = 320.f;

	for (int v = 0; v < VOLLEYS; v++) {
		const float side = (v % 2 == 0) ? -1.f : 1.f;
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, side](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock()) {
				auto [px, py] = lock->GetWorldPosition();
				const float x = side * WALL_X;
				const float y = RNG::Range(-90.f, 90.f);
				const float base = std::atan2(py - y, px - x);
				for (int i = 0; i < COUNT; i++) {
					const float ang = base + (i - COUNT / 2) * STEP;
					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 8, 8, 12, 12, x, y)
						.SetTargetPosition(x + std::cos(ang) * 500.f, y + std::sin(ang) * 500.f)
						.SetInitialVelocity(330.f)
						.SetReturnAcceleration(170.f)
						.SetDecayTime(7.f)
						.SetDamage(projDamage)
					);
				}
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.55f));
	}
}

// "Rootkit" (phase 3) - shells cross the arena and burst into rings at random points near the
// centre. The burst point moves every wave, so no spot stays safe.
void Demo::TrojanEnemy::PatternRootkit(float projDamage)
{
	constexpr int WAVES = 8;
	constexpr int SHELLS = 3;
	constexpr int SHARDS = 9;

	for (int w = 0; w < WAVES; w++) {
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock()) {
				for (int i = 0; i < SHELLS; i++) {
					const float spawnX = (RNG::Range(1, 2) == 1) ? -320.f : 320.f;
					const float spawnY = RNG::Range(-120.f, 120.f);
					projectiles.Spawn(
						lock,
						ProjectileDesc(projTexture, projFrames, 12, 8, 8, 12, 12, spawnX, spawnY)
						.SetSplitOnArrival(RNG::Range(-80.f, 80.f), RNG::Range(-80.f, 80.f), SHARDS, 110.f)
						.SetSplitRandomAngle()
						.SetSplitDecayTime(1.7f)
						.SetSplitDamage(projDamage * 0.7f)
						.SetVelocity(190.f)
						.SetDelay(i * 0.3f)
						.SetDecayTime(4.f)
						.SetDamage(projDamage)
						.SetStatusEffect(ModifierType::Burn, 1.f, 1)
					);
				}
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(1.2f));
	}
}
