#include "pch.h"
#include "Player.h"
#include "DamageTextManager.h"
#include "SettingsManager.h"
#include "ScreenFX.h"
#include "IDraggable.h"
#include "IEnemy.h"

bool Demo::Player::ignoreCollisions = false;

std::string Demo::Player::GetSaveID() const {
	return "Player_Data";
}

void Demo::Player::GenerateSaveData(nlohmann::json& outData) {
	auto [x, y] = GetLocalPosition();

	outData["x"] = x;
	outData["y"] = y;
}

void Demo::Player::RestoreSaveData(const nlohmann::json& inData) {
	auto [currentX, currentY] = GetLocalPosition();
	float savedX = currentX, savedY = currentY;

	if (inData.contains("x")) savedX = inData["x"];
	if (inData.contains("y")) savedY = inData["y"];

	SetLocalPosition(savedX, savedY);
}

Demo::Player::~Player() {
	colliderManager->Remove(collider);
}

void Demo::Player::Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::ColliderManager* colliderManager, sdlgf::Camera* camera, bool isBattling) {
	// External components
	this->graphicsDevice = graphicsDevice;
	this->colliderManager = colliderManager;
	this->camera = camera;
	// Create texture
	spritesheet = graphicsDevice->GetAssets().GetTexture(L"assets/uiter-Sheet.png");
	// Create sprites
	idleDown = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleDown->SetSrcRect({ .left = 0, .top = 0, .right = 32, .bottom = 32 });
	idleUp = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleUp->SetSrcRect({ .left = 0, .top = 32, .right = 32, .bottom = 64 });
	idleRight = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleRight->SetSrcRect({ .left = 0, .top = 64, .right = 32, .bottom = 96 });
	idleLeft = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleLeft->SetSrcRect({ .left = 0, .top = 96, .right = 32, .bottom = 128 });
	idleDownRight = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleDownRight->SetSrcRect({ .left = 0, .top = 128, .right = 32, .bottom = 160 });
	idleUpRight = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleUpRight->SetSrcRect({ .left = 0, .top = 160, .right = 32, .bottom = 192 });
	idleDownLeft = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleDownLeft->SetSrcRect({ .left = 0, .top = 192, .right = 32, .bottom = 224 });
	idleUpLeft = std::make_shared<sdlgf::StaticSprite>(spritesheet);
	idleUpLeft->SetSrcRect({ .left = 0, .top = 224, .right = 32, .bottom = 256 });
	walkingDown = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 0));
	walkingUp = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 4));
	walkingRight = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 8));
	walkingLeft = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 12));
	walkingDownRight = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 16));
	walkingUpRight = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 20));
	walkingDownLeft = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 24));
	walkingUpLeft = std::make_shared<sdlgf::AnimatedSprite>(spritesheet, sdlgf::Utils::CreateFrames(128, 128, 32, 32, 4, 28));
	// Align sprites
	idleDown->SetOrigin(16, 16);
	idleUp->SetOrigin(16, 16);
	idleRight->SetOrigin(16, 16);
	idleLeft->SetOrigin(16, 16);
	idleDownRight->SetOrigin(16, 16);
	idleUpRight->SetOrigin(16, 16);
	idleDownLeft->SetOrigin(16, 16);
	idleUpLeft->SetOrigin(16, 16);
	walkingDown->SetOrigin(16, 16);
	walkingUp->SetOrigin(16, 16);
	walkingRight->SetOrigin(16, 16);
	walkingLeft->SetOrigin(16, 16);
	walkingDownRight->SetOrigin(16, 16);
	walkingUpRight->SetOrigin(16, 16);
	walkingDownLeft->SetOrigin(16, 16);
	walkingUpLeft->SetOrigin(16, 16);
	// Set framerate
	walkingDown->SetFrameRate(12);
	walkingUp->SetFrameRate(12);
	walkingRight->SetFrameRate(12);
	walkingLeft->SetFrameRate(12);
	walkingDownRight->SetFrameRate(12);
	walkingUpRight->SetFrameRate(12);
	walkingDownLeft->SetFrameRate(12);
	walkingUpLeft->SetFrameRate(12);
	this->isBattling = isBattling;
	// Create collider
	collider = std::make_shared<sdlgf::RectangleCollider>(transformManager, shared_from_this(), 8, 4, 0, isBattling ? 6 : 14);
	collider->SetOriginCenter();
	// Create footprint particle emitter
	footprintTexture = std::make_shared<sdlgf::Texture>(graphicsDevice);
	footprintTexture->CreatePlainTexture(COLOR_ARGB(160, 90, 70, 50), 4, 4);
	footprintEmitter = std::make_unique<sdlgf::ParticleSystem>(footprintTexture, 32);
	footprintEmitter->SetOrigin(2, 2);
	sdlgf::ConfigureFootprintEmitter(*footprintEmitter);
	footprintsEnabled = !isBattling;
	footprintEmitter->SetEnabled(footprintsEnabled);
	this->colliderManager->Add(collider);
}

void Demo::Player::Update(unsigned long long deltaTime) {
	auto inpMan = sdlgf::InputManager::GetInstance();
	auto sm = Demo::SettingsManager::GetInstance();
	int keyUp = sm->GetKeybind("MOVE_UP");
	int keyDown = sm->GetKeybind("MOVE_DOWN");
	int keyLeft = sm->GetKeybind("MOVE_LEFT");
	int keyRight = sm->GetKeybind("MOVE_RIGHT");
	// Movement
	sdlgf::Vec2 dir{ 0, 0 };
	if (inpMan->KeyPress(keyRight)) dir.x += 1;
	if (inpMan->KeyPress(keyLeft))  dir.x -= 1;
	if (inpMan->KeyPress(keyDown))  dir.y += 1;
	if (inpMan->KeyPress(keyUp))    dir.y -= 1;
	if (HasModifier(ModifierType::InvertedControls)) {
		dir.x = -dir.x;
		dir.y = -dir.y;
	}
	if (dir.x == 1) state = State::Right;
	if (dir.x == -1) state = State::Left;
	if (dir.y == 1) state = State::Down;
	if (dir.y == -1) state = State::Up;
	if (dir.x == 1 && dir.y == 1) state = State::DownRight;
	if (dir.x == 1 && dir.y == -1) state = State::UpRight;
	if (dir.x == -1 && dir.y == 1) state = State::DownLeft;
	if (dir.x == -1 && dir.y == -1) state = State::UpLeft;
	sdlgf::Vec2 dirNorm;
	dirNorm = sdlgf::Normalize(dir);
	sdlgf::Vec2 moveDir = dirNorm; // unscaled direction, used for footprint placement
	bool isRunning = false;
	// "Shift to sprint": holding the key speeds up. "Shift to slow": sprint speed is the default and holding the key slows to normal.
	const bool shiftHeld = inpMan->KeyPress(SettingsManager::GetInstance()->GetKeybind("SPRINT"));
	const bool fast = (SettingsManager::GetInstance()->GetMovementStyle() == MovementStyle::ShiftToSlow) ? !shiftHeld : shiftHeld;
	isFocused = !fast;
	if (fast) {
		isRunning = true;
		dirNorm.x *= SPRINT_MULTIPLIER;
		dirNorm.y *= SPRINT_MULTIPLIER;
		walkingDown->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingUp->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingRight->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingLeft->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingDownRight->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingUpRight->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingDownLeft->SetFrameRate(12 * SPRINT_MULTIPLIER);
		walkingUpLeft->SetFrameRate(12 * SPRINT_MULTIPLIER);
	}
	else {
		walkingDown->SetFrameRate(12);
		walkingUp->SetFrameRate(12);
		walkingRight->SetFrameRate(12);
		walkingLeft->SetFrameRate(12);
		walkingDownRight->SetFrameRate(12);
		walkingUpRight->SetFrameRate(12);
		walkingDownLeft->SetFrameRate(12);
		walkingUpLeft->SetFrameRate(12);
	}
	if (dirNorm.x != 0 || dirNorm.y != 0) isWalking = true;
	else {
		isWalking = false;
		walkingDown->SetFrame(0);
		walkingUp->SetFrame(0);
		walkingRight->SetFrame(0);
		walkingLeft->SetFrame(0);
		walkingDownRight->SetFrame(0);
		walkingUpRight->SetFrame(0);
		walkingDownLeft->SetFrame(0);
		walkingUpLeft->SetFrame(0);
	}
	if (currentSurface != baseSurface) {
		surfaceTimeout -= deltaTime / 1000.0f;
		if (surfaceTimeout <= 0) {
			currentSurface = baseSurface;
		}
	}

	if (isWalking) {
		float stepInterval = isRunning ? 0.25f : 0.4f;
		stepTimer -= deltaTime / 1000.0f;

		if (stepTimer <= 0) {
			std::string bankName = "step_" + currentSurface;
			sdlgf::AudioManager::GetInstance()->PlayRandom(bankName, 0.5f);
			stepTimer = stepInterval;
		}
	}
	else {
		stepTimer = 0.0f;
	}
	// if (dirNorm.x == 0 && dirNorm.y == 0) return;
	float speedMultiplier = 1.f - GetModifierValue(ModifierType::Freeze);
	speedMultiplier = (std::max)(0.f, speedMultiplier);
	float dX = dirNorm.x * VELOCITY * speedMultiplier * deltaTime / 1000.f;
	float dY = dirNorm.y * VELOCITY * speedMultiplier * deltaTime / 1000.f;
	auto [currentX, currentY] = GetLocalPosition();
	if (ignoreCollisions) {
		SetLocalPosition(currentX + dX, currentY + dY);
	}
	else {
		auto [finalDX, finalDY] = colliderManager->GetSlidingDeltas(collider, dX, dY);
		SetLocalPosition(currentX + finalDX, currentY + finalDY);
	}
	// Footprint particles, spawned at the collider (feet) position, alternating left/right
	auto [colliderX, colliderY] = collider->GetWorldPosition();
	sdlgf::Vec2 perp{ -moveDir.y, moveDir.x };
	float footSign = nextFootLeft ? -1.f : 1.f;
	float footX = colliderX + perp.x * FOOTPRINT_OFFSET * footSign;
	float footY = colliderY + perp.y * FOOTPRINT_OFFSET * footSign;
	if (footprintEmitter->Update(deltaTime, footX, footY, 0.f, 1.f, 1.f, 0xFFFFFFFF, isWalking && footprintsEnabled)) {
		nextFootLeft = !nextFootLeft;
	}
	// Camera movement: frame-rate independent damping toward the player, led ahead of their
	// actual velocity (so walking into a wall does not drift it) and eased out slightly while sprinting.
	if (followCamera) {
		const float dt = static_cast<float>(deltaTime) / 1000.f;
		const float CAMERA_FOLLOW_RATE = 7.f;      // 1/s; higher = tighter
		const float CAMERA_LOOK_AHEAD = 36.f;      // world px of lead at full sprint speed
		const float CAMERA_LOOK_RATE = 4.f;        // 1/s; how fast the lead builds and relaxes
		const float CAMERA_SPRINT_ZOOM = 0.95f;    // zoom multiplier while sprinting
		const float CAMERA_ZOOM_RATE = 3.f;        // 1/s
		const float TELEPORT_SPEED = VELOCITY * SPRINT_MULTIPLIER * 4.f;
		auto damp = [](float rate, float dtSec) { return 1.f - std::exp(-rate * dtSec); };

		auto [playerPosX, playerPosY] = GetLocalPosition();
		sdlgf::Vec2 velocity{ 0.f, 0.f };
		if (cameraTrackInit && dt > 0.f) {
			velocity = { (playerPosX - cameraLastPlayerPos.x) / dt, (playerPosY - cameraLastPlayerPos.y) / dt };
			const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
			if (speed > TELEPORT_SPEED) velocity = { 0.f, 0.f }; // portal / respawn, not movement
		}
		cameraLastPlayerPos = { playerPosX, playerPosY };
		cameraTrackInit = true;

		const float fullSpeed = VELOCITY * SPRINT_MULTIPLIER;
		const float lookK = damp(CAMERA_LOOK_RATE, dt);
		cameraLookOffset.x += (velocity.x / fullSpeed * CAMERA_LOOK_AHEAD - cameraLookOffset.x) * lookK;
		cameraLookOffset.y += (velocity.y / fullSpeed * CAMERA_LOOK_AHEAD - cameraLookOffset.y) * lookK;

		auto cameraPos = camera->GetPosition();
		const sdlgf::Vec2 focus = cameraAnchored ? cameraAnchor : sdlgf::Vec2{ playerPosX + cameraLookOffset.x, playerPosY + cameraLookOffset.y };
		sdlgf::Vec2 vec{ focus.x - cameraPos.x, focus.y - cameraPos.y };
		const float distance = std::sqrt(vec.x * vec.x + vec.y * vec.y);
		if (distance <= CAMERA_SNAP_MARGIN * 0.05f) {
			camera->SetPosition(focus.x, focus.y);
		}
		else {
			const float k = damp(CAMERA_FOLLOW_RATE, dt);
			camera->SetPosition(cameraPos.x + vec.x * k, cameraPos.y + vec.y * k);
		}

		// Zoom is a multiplier on whatever base zoom the scene set, so external SetZoom calls still work.
		const float baseZoom = camera->GetZoom() / cameraZoomScale;
		const float zoomTarget = (isRunning && isWalking) ? CAMERA_SPRINT_ZOOM : 1.f;
		cameraZoomScale += (zoomTarget - cameraZoomScale) * damp(CAMERA_ZOOM_RATE, dt);
		camera->SetZoom(baseZoom * cameraZoomScale);
	}

	static float toggleCooldown = 0.0f;
	if (toggleCooldown > 0) toggleCooldown -= deltaTime;
	if (inpMan->KeyPress(SettingsManager::GetInstance()->GetKeybind("TOGGLE_GEAR")) && toggleCooldown <= 0) {
		PlayerGlobalData::GetInstance()->ToggleShowGearOnMap();
		toggleCooldown = 300.0f;
	}

	auto setupGearAnim = [&](int currentID, int& lastID, std::shared_ptr<sdlgf::AnimatedSprite>& animPtr, float& appear) {
		if (currentID != lastID) {
			lastID = currentID;
			appear = 0.0f; // a newly equipped gear unfolds into its orbit
			if (currentID != -1 && gearTex) {
				auto bp = Demo::ItemData::GetInstance()->GetGearBlueprint(currentID);
				if (bp && !bp->frames.empty()) {
					animPtr = std::make_shared<sdlgf::AnimatedSprite>(gearTex, bp->frames);
					animPtr->SetFrameRate(12);
					return;
				}
			}
			animPtr = nullptr;
		}
		};

	setupGearAnim(PlayerGlobalData::GetInstance()->GetEquippedActiveGearID(), lastActiveGearID, activeGearAnim, activeGearAppear);
	setupGearAnim(PlayerGlobalData::GetInstance()->GetEquippedPassiveGearID(), lastPassiveGearID, passiveGearAnim, passiveGearAppear);

	// Toggling the map visuals (or dying) folds the drones in and out instead of cutting them.
	{
		const float target = (PlayerGlobalData::GetInstance()->GetShowGearOnMap() && !IsDead()) ? 1.0f : 0.0f;
		const float step = static_cast<float>(deltaTime) / 380.0f;
		activeGearAppear = sdlgf::MoveToward(activeGearAppear, target, step);
		passiveGearAppear = sdlgf::MoveToward(passiveGearAppear, target, step);
	}

	if (activeGearAnim || passiveGearAnim) {
		gearAnimTimer += deltaTime;
	}

	if (isInvincible) {
		if (timeSinceTurnedInvincible > INVINCIBILITY_DURATION) {
			isInvincible = false;
		}
		else {
			timeSinceTurnedInvincible += deltaTime / 1000.f;
		}
	}
}

void Demo::Player::Draw(unsigned long long deltaTime) {
	footprintEmitter->Draw(*camera, deltaTime);

	// Each drone unfolds: it grows with a little overshoot, spreads out to its full orbit and fades in.
	auto drawDrone = [&](std::shared_ptr<sdlgf::AnimatedSprite> anim, float appear, float phaseOffset, bool drawBehind) {
		if (!anim || appear <= 0.01f) return;
		auto [px, py] = GetWorldPosition();
		const float grow = sdlgf::ease::OutBack(appear);
		const float gearScale = 0.75f * grow;
		float angle = gearAnimTimer * 0.002f + phaseOffset;

		bool isBehind = std::sin(angle) < 0;
		if (isBehind == drawBehind) {
			const float orbit = sdlgf::ease::OutCubic(appear);
			float cx = px + std::cos(angle) * 25.0f * orbit;
			float cy = py + 4.0f + std::sin(angle) * 6.0f * orbit;
			anim->SetColor(COLOR_ARGB(static_cast<int>(255.0f * sdlgf::ease::OutQuad(appear)), 255, 255, 255));
			anim->SetScale(gearScale, gearScale);
			anim->SetPosition(cx - (12.0f * gearScale / 2.0f), cy - (12.0f * gearScale / 2.0f));
			anim->Begin();
			anim->Draw(*camera, deltaTime);
			anim->End();
		}
		};

	drawDrone(activeGearAnim, activeGearAppear, 0.0f, true);
	drawDrone(passiveGearAnim, passiveGearAppear, sdlgf::Pi, true);

	if (!isInvincible || static_cast<int>(timeSinceTurnedInvincible / BLINKING_DURATION) % 2) {
		switch (state) {
		case State::Down: {
			if (isWalking) {
				walkingDown->Begin();
				auto [x, y] = GetWorldPosition();
				walkingDown->SetPosition(x, y);
				walkingDown->Draw(*camera, deltaTime);
				walkingDown->End();
			}
			else {
				idleDown->Begin();
				auto [x, y] = GetWorldPosition();
				idleDown->SetPosition(x, y);
				idleDown->Draw(*camera, deltaTime);
				idleDown->End();
			}
		}
						break;
		case State::Up: {
			if (isWalking) {
				walkingUp->Begin();
				auto [x, y] = GetWorldPosition();
				walkingUp->SetPosition(x, y);
				walkingUp->Draw(*camera, deltaTime);
				walkingUp->End();
			}
			else {
				idleUp->Begin();
				auto [x, y] = GetWorldPosition();
				idleUp->SetPosition(x, y);
				idleUp->Draw(*camera, deltaTime);
				idleUp->End();
			}
		}
					  break;
		case State::Right: {
			if (isWalking) {
				walkingRight->Begin();
				auto [x, y] = GetWorldPosition();
				walkingRight->SetPosition(x, y);
				walkingRight->Draw(*camera, deltaTime);
				walkingRight->End();
			}
			else {
				idleRight->Begin();
				auto [x, y] = GetWorldPosition();
				idleRight->SetPosition(x, y);
				idleRight->Draw(*camera, deltaTime);
				idleRight->End();
			}
		}
						 break;
		case State::Left: {
			if (isWalking) {
				walkingLeft->Begin();
				auto [x, y] = GetWorldPosition();
				walkingLeft->SetPosition(x, y);
				walkingLeft->Draw(*camera, deltaTime);
				walkingLeft->End();
			}
			else {
				idleLeft->Begin();
				auto [x, y] = GetWorldPosition();
				idleLeft->SetPosition(x, y);
				idleLeft->Draw(*camera, deltaTime);
				idleLeft->End();
			}
		}
						break;
		case State::DownRight: {
			if (isWalking) {
				walkingDownRight->Begin();
				auto [x, y] = GetWorldPosition();
				walkingDownRight->SetPosition(x, y);
				walkingDownRight->Draw(*camera, deltaTime);
				walkingDownRight->End();
			}
			else {
				idleDownRight->Begin();
				auto [x, y] = GetWorldPosition();
				idleDownRight->SetPosition(x, y);
				idleDownRight->Draw(*camera, deltaTime);
				idleDownRight->End();
			}
		}
							 break;
		case State::UpRight: {
			if (isWalking) {
				walkingUpRight->Begin();
				auto [x, y] = GetWorldPosition();
				walkingUpRight->SetPosition(x, y);
				walkingUpRight->Draw(*camera, deltaTime);
				walkingUpRight->End();
			}
			else {
				idleUpRight->Begin();
				auto [x, y] = GetWorldPosition();
				idleUpRight->SetPosition(x, y);
				idleUpRight->Draw(*camera, deltaTime);
				idleUpRight->End();
			}
		}
						   break;
		case State::DownLeft: {
			if (isWalking) {
				walkingDownLeft->Begin();
				auto [x, y] = GetWorldPosition();
				walkingDownLeft->SetPosition(x, y);
				walkingDownLeft->Draw(*camera, deltaTime);
				walkingDownLeft->End();
			}
			else {
				idleDownLeft->Begin();
				auto [x, y] = GetWorldPosition();
				idleDownLeft->SetPosition(x, y);
				idleDownLeft->Draw(*camera, deltaTime);
				idleDownLeft->End();
			}
		}
							break;
		case State::UpLeft: {
			if (isWalking) {
				walkingUpLeft->Begin();
				auto [x, y] = GetWorldPosition();
				walkingUpLeft->SetPosition(x, y);
				walkingUpLeft->Draw(*camera, deltaTime);
				walkingUpLeft->End();
			}
			else {
				idleUpLeft->Begin();
				auto [x, y] = GetWorldPosition();
				idleUpLeft->SetPosition(x, y);
				idleUpLeft->Draw(*camera, deltaTime);
				idleUpLeft->End();
			}
		}
						  break;
		default:
			break;
		}
	}

	// The half of each orbit that passes in front of the player.
	drawDrone(activeGearAnim, activeGearAppear, 0.0f, false);
	drawDrone(passiveGearAnim, passiveGearAppear, sdlgf::Pi, false);

	collider->Draw(graphicsDevice, *camera);

	if (isBattling && isFocused && !IsDead()) {
		auto [hx, hy] = collider->GetWorldPosition();
		const float d = BATTLE_HITBOX_RADIUS * 2.f;
		const float haloD = d + 8.f;
		graphicsDevice->SetAlphaBlending(true);
		// soft red halo and a bright ring around the exact hitbox so it reads against the sprite
		graphicsDevice->DrawEllipse(*camera, hx, hy, haloD, haloD, COLOR_ARGB(110, 255, 40, 40), true);
		graphicsDevice->DrawEllipse(*camera, hx, hy, haloD, haloD, COLOR_ARGB(255, 255, 255, 255), false);
		// the hitbox itself: solid white core with a red edge
		graphicsDevice->DrawEllipse(*camera, hx, hy, d, d, COLOR_ARGB(255, 255, 255, 255), true);
		graphicsDevice->DrawEllipse(*camera, hx, hy, d + 1.f, d + 1.f, COLOR_ARGB(255, 255, 0, 0), false);
		graphicsDevice->SetAlphaBlending(false);
	}
}

void Demo::Player::SetFollowCamera(bool followCamera)
{
	this->followCamera = followCamera;
}

float Demo::Player::GetVelocity() const
{
	return VELOCITY;
}

float Demo::Player::SetVelocity(float velocity)
{
	return this->VELOCITY = velocity;
}

bool Demo::Player::TakeDamage(float damage, bool ignoreArmor) {
	if (isInvincible) return IsDead();

	float actualDamage = CalculateActualDamage(damage, ignoreArmor);
	auto* globalData = PlayerGlobalData::GetInstance();
	float healthBefore = globalData->GetHealth();
	float healthAfter = healthBefore - actualDamage;
	globalData->SetHealth(healthAfter);

	isInvincible = true;
	timeSinceTurnedInvincible = 0.f;

	if (healthAfter <= 0 && healthBefore > 0) sdlgf::AudioManager::GetInstance()->Play("player_dead", false, 0.3f);
	if (actualDamage > 0) sdlgf::AudioManager::GetInstance()->PlayRandom("take_dmg", 0.8f);
	if (healthAfter <= 0 && healthBefore > 0) Demo::ScreenFX::PlayerDied();
	else if (actualDamage > 0) Demo::ScreenFX::PlayerHurt(actualDamage);

	auto [x, y] = GetWorldPosition();
	Demo::DamageTextManager::GetInstance()->Spawn(actualDamage, x, y - 16.0f, Demo::TextType::TakeDamage);
	return IsDead();
}

bool Demo::Player::TakeIndirectDamage(float damage, DamageType type) {
	auto* globalData = PlayerGlobalData::GetInstance();
	float healthBefore = globalData->GetHealth();
	float healthAfter = healthBefore - damage;
	globalData->SetHealth(healthAfter);

	if (healthAfter < 0 && healthBefore > 0) sdlgf::AudioManager::GetInstance()->Play("player_dead", false, 0.3f);

	if (damage > 0) {
		if (type == DamageType::Poison) {
			sdlgf::AudioManager::GetInstance()->PlayRandom("take_dmg", 0.4f);
		}
		else if (type == DamageType::Burn) {
			sdlgf::AudioManager::GetInstance()->PlayRandom("take_dmg", 0.4f);
		}
		else {
			sdlgf::AudioManager::GetInstance()->PlayRandom("take_dmg", 0.4f);
		}
	}


	auto [x, y] = GetWorldPosition();
	Demo::DamageTextManager::GetInstance()->Spawn(damage, x, y - 16.0f, Demo::TextType::TakeDamage);

	return IsDead();
}

void Demo::Player::Heal(int value) {
	int actualHeal = PlayerGlobalData::GetInstance()->Heal(value);
	if (actualHeal > 0) SpawnHealText(actualHeal);
}

void Demo::Player::DealDamage(IEnemy* target, float cardBaseDamage, bool ignoreArmor) {
	if (!target) return;
	float finalDamage = CalculateOutgoingDamage(cardBaseDamage);
	target->TakeDamage(finalDamage, ignoreArmor);
}

std::weak_ptr<sdlgf::RectangleCollider> Demo::Player::GetCollider()
{
	return collider;
}

void Demo::Player::SetSurface(std::string surface)
{
	this->currentSurface = surface;
	this->surfaceTimeout = 0.1f;
}

void Demo::Player::SetFootprintsEnabled(bool enabled)
{
	this->footprintsEnabled = enabled;
	footprintEmitter->SetEnabled(enabled);
}

void Demo::Player::InitGearAnim(std::shared_ptr<sdlgf::Texture> tex) {
	this->gearTex = tex;
}