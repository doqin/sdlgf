#include "pch.h"
#include "CupidEnemy.h"
#include "LocalizationManager.h"
#include "RNG.h"
#include "PopUpMessage.h"
const float PI = 3.14159265359f;

void Demo::CupidEnemy::Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera)
{
	texture = graphicsDevice->GetAssets().GetTexture(L"assets/bubble-Sheet.png");
	sprite = std::make_shared<sdlgf::AnimatedSprite>(texture, sdlgf::Utils::CreateRectsHorizontal(0, 0, 64, 64, 11), 12);
	sprite->SetOrigin(32, 32);
	sprite->SetScale(2.f);

	heartTexture = graphicsDevice->GetAssets().GetTexture(L"assets/bubbleprojectile.png");

	arrowTexture = graphicsDevice->GetAssets().GetTexture(L"assets/bubbleprojectile.png");

	SetGoldReward(static_cast<int>(std::round(GetMaxHealth())));
	SetCardDropPool({ "ChainDetonationCard", "CruelStrikeCard", "ForesightCard" }, 1, 3);
	InitCardSpawnTrigger(camera, 128.f, 128.f);

	BossMechanics::Config cfg;
	cfg.phaseThresholds = { 0.5f };
	cfg.signatureEvery = 3;
	cfg.signatureEveryFinal = 2;
	cfg.interruptFraction = 0.12f; // 40 of 330 HP
	cfg.damagePerPhase = 0.25f;
	cfg.speedPerPhase = 0.10f;
	cfg.enrageTurn = 9;
	cfg.signatureTiming = BossMechanics::SignatureTiming::After;
	cfg.signatureTimingFinal = BossMechanics::SignatureTiming::After;
	ConfigureBoss(cfg);
}

void Demo::CupidEnemy::Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime)
{
	if (sprite) {
		sprite->Begin();
		auto [x, y] = GetWorldPosition();
		sprite->SetPosition(x, y);
		sprite->Draw(*camera, deltaTime);
		sprite->End();
	}
	IEnemy::Draw(graphicsDevice, camera, deltaTime);
}

int Demo::CupidEnemy::GetRandomPattern()
{
	return RNG::Range(1, 3);
}

// Each new phase hardens it: a shell the player's burst has to chew through before it reaches the HP.
void Demo::CupidEnemy::OnBossPhaseEnter(int phase)
{
	(void)phase;
	AddModifier(ModifierType::BuffDefense, 2, 40.f, true);
}

void Demo::CupidEnemy::OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn) {
	this->player = player;
	BossTurnBegin(currentTurn);

	int cycle = (currentTurn - 1) / 3;

	if (currentCycle != cycle) {
		currentCycle = cycle;
		if (RNG::Range(1, 100) <= 60) {
			skillTurnThisCycle = RNG::Range(1, 3);
		}
		else {
			skillTurnThisCycle = -1;
		}
	}

	int turnInCycle = (currentTurn - 1) % 3 + 1;

	if (turnInCycle == skillTurnThisCycle) {
		if (RNG::Range(1, 2) == 1) {
			CastAbility([this]() { this->Heal(15.f); }, popUpMessage, Tr(L"Pacman heals 15 HP!"));
		}
		else {
			CastAbility([this]() {
				if (auto lock = this->player.lock()) lock->AddModifier(ModifierType::Vulnerable, 2, 0.f, false, 0, this);
				}, popUpMessage, Tr(L"Pacman breaks your guard!"));
		}
	}
}

void Demo::CupidEnemy::StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies, std::shared_ptr<PopUpMessage> popUpMessage, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, int currentTurn)
{
	(void)enemies;
	(void)graphicsDevice;
	(void)camera;
	this->player = player;
	RunBossAttack(
		[this, player](float scale) {   // signature: Power Pellet
			PushSignatureStep([this]() {
				if (auto lock = this->player.lock()) lock->AddModifier(ModifierType::Vulnerable, 2, 0.f, false, 0, this);
				// The pellets power it up: a shell that has to be burned through next turn. Interrupting the
				// signature denies it.
				this->AddModifier(ModifierType::BuffDefense, 2, 30.f, true);
			});
			SignaturePowerPellet(CalculateOutgoingDamage(5.f * scale));
		},
		[this](float scale) {
			const float finalDamage = CalculateOutgoingDamage(5.f * scale);
			// Phase 2 adds Heartbreak to the shuffle bag.
			int patternId = GetSmartRandomPattern(1, bossPhase >= 1 ? 4 : 3);
			if (patternId == 1) PatternHeartWave(finalDamage);
			else if (patternId == 2) PatternHomingArrow(finalDamage);
			else if (patternId == 3) PatternHeartNova(finalDamage);
			else PatternHeartbreak(finalDamage);
		});
}

void Demo::CupidEnemy::PatternHeartWave(float projDamage)
{
	const int BULLET_COUNT = 126;
	const float SPAWN_DELAY = 0.01f;
	const float BULLET_SPEED = 300.f;
	const float START_X = -200.f;
	const float START_Y = 0.f;
	const float DECAY_TIME = 4.f;
	const float MIN_ANGLE = -PI * 0.5f;
	const float MAX_ANGLE = PI * 0.5f;
	const float MIN_STEP = PI * 0.08f;
	const float MAX_STEP = PI * 0.22f;
	float angle = MIN_ANGLE;
	float direction = 1.f;
	for (int i = 0; i < BULLET_COUNT; i++) {
		float currentAngle = angle;

		angle += direction * RNG::Range(MIN_STEP, MAX_STEP);
		if (angle > MAX_ANGLE) {
			angle = MAX_ANGLE - (angle - MAX_ANGLE);
			direction = -1.f;
		}
		else if (angle < MIN_ANGLE) {
			angle = MIN_ANGLE + (MIN_ANGLE - angle);
			direction = 1.f;
		}

		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, BULLET_SPEED, START_X, START_Y, DECAY_TIME, currentAngle](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock()) {
				sdlgf::Vec2 dir(std::cos(currentAngle), std::sin(currentAngle));

				projectiles.Spawn(
					lock,
					ProjectileDesc(heartTexture, 8, 8, 16, 16, START_X, START_Y)
					.SetTrajectory(dir)
					.SetDelay(0.f)
					.SetDecayTime(DECAY_TIME)
					.SetVelocity(BULLET_SPEED)
					.SetDamage(projDamage)
				);
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(SPAWN_DELAY));
	}
}

void Demo::CupidEnemy::PatternHomingArrow(float projDamage)
{
	const int WAVE_COUNT = 8;
	const int ARROW_COUNT = 15;
	const float SPAWN_DELAY = 0.05f;
	const float WAVE_DELAY = 0.4f;
	const float BULLET_SPEED = 600.f;
	const float TURN_SPEED = 2.f;		// sharpness of turn
	const float OFFSET_RANGE = 300.f;
	const float DROP_HEIGHT = 350.f;

	for (int wave = 0; wave < WAVE_COUNT; wave++) {
		for (int i = 0; i < ARROW_COUNT; i++) {
			float offsetX = RNG::Range(-OFFSET_RANGE, OFFSET_RANGE);

			commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, offsetX, BULLET_SPEED, TURN_SPEED, DROP_HEIGHT](std::function<void(void)> markFinished) {
				if (auto lock = this->player.lock()) {
					auto [playerX, playerY] = lock->GetWorldPosition();
					float finalX = playerX + offsetX;
					float finalY = playerY - DROP_HEIGHT;

					projectiles.Spawn(
						lock,
						ProjectileDesc(arrowTexture, 8, 8, 16, 16, finalX, finalY)
						.SetTrajectory(sdlgf::Vec2(0, 1))
						.SetHoming(TURN_SPEED)
						.SetDelay(0.f)
						.SetDecayTime(3.f)
						.SetVelocity(BULLET_SPEED)
						.SetDamage(projDamage)
						.SetStatusEffect(ModifierType::Poison, 0.f, 1)
					);
				}
				markFinished();
				}));
			commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(SPAWN_DELAY));
		}
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(WAVE_DELAY));
	}
}

void Demo::CupidEnemy::PatternHeartNova(float projDamage)
{
	const int WAVE_COUNT = 20;
	const int BURST_COUNT = 5;
	const int BULLET_PER_ARC = 7;
	const float BURST_DELAY = 0.01f;
	const float BULLET_SPEED = 250.f;
	const float SPAWN_OFFSET_Y = -200.f;
	const float DECAY_TIME = 1.5f;
	std::shared_ptr<float> angleShift = std::make_shared<float>(-PI / 2);

	for (int wave = 0; wave < WAVE_COUNT; wave++) {
		for (int burst = 0; burst < BURST_COUNT; burst++) {
			float angleOffset = (burst - (BURST_COUNT / 2)) * (PI / (BULLET_PER_ARC - 1)) * 0.25f;
			commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage, BULLET_PER_ARC, BULLET_SPEED, SPAWN_OFFSET_Y, angleOffset, DECAY_TIME, angleShift](std::function<void(void)> markFinished) {
				if (auto lock = this->player.lock()) {
					auto [playerX, playerY] = lock->GetWorldPosition();
					float originX = 0;
					float originY = SPAWN_OFFSET_Y;

					float baseAngle = std::atan2(playerY - originY, playerX - originX);
					float angleStep = PI / (BULLET_PER_ARC - 1);
					float startAngle = baseAngle - (PI * 0.5f);

					for (int i = 0; i < BULLET_PER_ARC; i++) {
						float currentAngle = startAngle + i * angleStep + angleOffset + *angleShift;
						sdlgf::Vec2 dir(std::cos(currentAngle), std::sin(currentAngle));

						projectiles.Spawn(
							lock,
							ProjectileDesc(heartTexture, 8, 8, 16, 16, originX, originY)
							.SetTrajectory(dir)
							.SetDelay(1.f)
							.SetDecayTime(DECAY_TIME + 1.f)
							.SetVelocity(BULLET_SPEED)
							.SetDamage(projDamage)
						);
					}
					*angleShift += PI / 20.f; // Increment the angle shift for the next burst
					if (*angleShift > PI / 2) {
						*angleShift = -PI / 2; // Keep the angle shift within the range of -PI/2 to PI/2
					}
				}
				markFinished();
				}));
			commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(BURST_DELAY));
		}
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.2f)); // delay between waves
	}
}

// "Power Pellet" - signature, runs after the ordinary pattern. Rings of hearts close in from outside
// the arena, each with one wedge missing. The wedge moves a long way between rings, so the player has
// to cross the arena through the shrinking gap rather than wait in one place.
void Demo::CupidEnemy::SignaturePowerPellet(float damage)
{
	constexpr int RINGS = 3;
	constexpr int HEARTS = 30;
	constexpr float RADIUS = 300.f;   // well outside the arena (corners are ~180 from the centre), so rings are seen coming
	constexpr float SPEED = 132.f;   // scaled with the radius: the rings still reach the arena at the same time
	constexpr float GAP_HALF_WIDTH = 0.36f;   // radians; 3 hearts wide at the spawn radius
	constexpr float RING_DELAY = 1.1f;

	auto gapAngle = std::make_shared<float>(RNG::Range(0.f, PI * 2.f));
	for (int r = 0; r < RINGS; ++r) {
		patternBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, damage, gapAngle](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock()) {
				for (int i = 0; i < HEARTS; ++i) {
					const float ang = i * (PI * 2.f / HEARTS);
					float diff = std::fabs(std::remainder(ang - *gapAngle, PI * 2.f));
					if (diff < GAP_HALF_WIDTH) continue;
					projectiles.Spawn(
						lock,
						ProjectileDesc(heartTexture, 8, 8, 16, 16, std::cos(ang) * RADIUS, std::sin(ang) * RADIUS)
						.SetTrajectory(sdlgf::Vec2(-std::cos(ang), -std::sin(ang)))
						.SetVelocity(SPEED)
						.SetDecayTime(3.4f)
						.SetDamage(damage)
					);
				}
				// Next wedge: at least a third of a turn away, so the previous gap is not reusable.
				*gapAngle += PI * 0.66f + RNG::Range(0.f, PI * 0.5f);
			}
			markFinished();
			}));
		if (r + 1 < RINGS) patternBuffer->PushCommand(std::make_shared<sdlgf::DelayCommand>(RING_DELAY));
	}
	patternBuffer->PushCommand(std::make_shared<sdlgf::DelayCommand>(2.4f));
}

// "Heartbreak" (phase 2) - a heart is lobbed at where the player stands and bursts into a ring when it
// gets there, so the cue is the heart's flight, not the ring.
void Demo::CupidEnemy::PatternHeartbreak(float projDamage)
{
	constexpr int VOLLEYS = 11;
	constexpr float SPEED = 180.f;
	constexpr float SPAWN_RADIUS = 220.f;

	for (int v = 0; v < VOLLEYS; ++v) {
		commandBuffer.PushCommand(std::make_shared<sdlgf::CustomCommand>([this, projDamage](std::function<void(void)> markFinished) {
			if (auto lock = this->player.lock()) {
				auto [px, py] = lock->GetWorldPosition();
				const float a = RNG::Range(0.f, PI * 2.f);
				const float sx = std::cos(a) * SPAWN_RADIUS;
				const float sy = std::sin(a) * SPAWN_RADIUS;
				const float dx = px - sx, dy = py - sy;
				const float dist = std::sqrt(dx * dx + dy * dy);
				if (dist > 1.f) {
					projectiles.Spawn(
						lock,
						ProjectileDesc(heartTexture, 8, 8, 16, 16, sx, sy)
						.SetTrajectory(sdlgf::Vec2(dx / dist, dy / dist))
						.SetVelocity(SPEED)
						.SetDecayTime(dist / SPEED)
						.SetSplitOnDecay(9, 120.f)
						.SetSplitRandomAngle()
						.SetSplitDecayTime(1.5f)
						.SetSplitDamage(projDamage * 0.7f)
						.SetDamage(projDamage)
					);
				}
			}
			markFinished();
			}));
		commandBuffer.PushCommand(std::make_shared<sdlgf::DelayCommand>(0.55f));
	}
}
