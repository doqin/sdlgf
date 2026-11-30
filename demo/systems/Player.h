#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "ICard.h"
#include "GameItems.h"
#include "DamageTextManager.h"
#include "PlayerGlobalData.h"
#include <memory>
#include "ICombatant.h"
namespace Demo {
	class IEnemy;
	class Player : public ICombatant, public sdlgf::ISaveable {
	private:
		enum class State {
			Left,
			Right,
			Up,
			Down,
			UpLeft,
			UpRight,
			DownLeft,
			DownRight
		};
		// Constants
		float VELOCITY = 85;
		const float SPRINT_MULTIPLIER = 1.5f;
		const float CAMERA_VELOCITY = 25;
		const float CAMERA_ACCELERATION = 50;
		const float CAMERA_SNAP_MARGIN = 1.f;
		const float INVINCIBILITY_DURATION = 1.f;
		const float BLINKING_DURATION = 0.1f;
		// States
		State state = State::Down;
		bool isWalking = false;
		bool isBattling = false;
		bool isFocused = false; // moving at normal speed (not sprinting); shows the hitbox in battle
		float cameraDeltaTime = 0;
		bool cameraTrackInit = false;
		sdlgf::Vec2 cameraLastPlayerPos{ 0.f, 0.f };
		sdlgf::Vec2 cameraLookOffset{ 0.f, 0.f };
		float cameraZoomScale = 1.f;
		bool cameraAnchored = false;                // a scene may pin the camera to a point instead of following the player
		sdlgf::Vec2 cameraAnchor{ 0.f, 0.f };
		bool followCamera = true;
		bool isInvincible = false;
		float timeSinceTurnedInvincible = 0.f;
		// Sprites
		std::shared_ptr<sdlgf::Texture> spritesheet;
		std::shared_ptr<sdlgf::StaticSprite> idleDown;
		std::shared_ptr<sdlgf::StaticSprite> idleUp;
		std::shared_ptr<sdlgf::StaticSprite> idleRight;
		std::shared_ptr<sdlgf::StaticSprite> idleLeft;
		std::shared_ptr<sdlgf::StaticSprite> idleDownLeft;
		std::shared_ptr<sdlgf::StaticSprite> idleDownRight;
		std::shared_ptr<sdlgf::StaticSprite> idleUpLeft;
		std::shared_ptr<sdlgf::StaticSprite> idleUpRight;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingDownLeft;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingDownRight;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingUpLeft;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingUpRight;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingDown;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingUp;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingRight;
		std::shared_ptr<sdlgf::AnimatedSprite> walkingLeft;
		// Gear Drone
		std::shared_ptr<sdlgf::Texture> gearTex;
		std::shared_ptr<sdlgf::AnimatedSprite> activeGearAnim;
		std::shared_ptr<sdlgf::AnimatedSprite> passiveGearAnim;
		int lastActiveGearID = -2;
		int lastPassiveGearID = -2;
		float gearAnimTimer = 0.0f;
		// 0..1 per drone: they unfold into their orbit when equipped or shown (H) and fold away when hidden
		float activeGearAppear = 0.0f;
		float passiveGearAppear = 0.0f;
		// Particles
		const float FOOTPRINT_OFFSET = 3.f;
		std::shared_ptr<sdlgf::Texture> footprintTexture;
		std::unique_ptr<sdlgf::ParticleSystem> footprintEmitter;
		bool footprintsEnabled = true;
		bool nextFootLeft = true;
		// Colliders
		std::shared_ptr<sdlgf::RectangleCollider> collider;
		// Externals
		sdlgf::GraphicsDevice* graphicsDevice = nullptr;
		sdlgf::ColliderManager* colliderManager = nullptr;
		sdlgf::Camera* camera = nullptr;

		//for audio
		float stepTimer = 0.0f;
		std::string baseSurface = "default";
		std::string currentSurface = "default";
		float surfaceTimeout = 0.0f;
	public:
		static bool ignoreCollisions; // For debugging purposes
		// In battle, projectiles and beams hit a circle of this radius centred on the collider
		static constexpr float BATTLE_HITBOX_RADIUS = 3.f;
		Player(std::weak_ptr<sdlgf::TransformManager> tm) : ICombatant(tm, 50.0) {}
		Player(std::weak_ptr<sdlgf::TransformManager> tm,
			float x, float y, float rot = 0, float sx = 1, float sy = 1)
			: ICombatant(tm, 50.f, x, y, rot, sx, sy) {
		}
		Player(std::weak_ptr<sdlgf::TransformManager> tm,
			std::weak_ptr<sdlgf::IGameObject> parent, float x, float y, float rot = 0, float sx = 1, float sy = 1)
			: ICombatant(tm, parent, 50.f, x, y, rot, sx, sy) {
		}
		~Player();
		void Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::ColliderManager* colliderManager, sdlgf::Camera* camera, bool isBattling = false);
		void Update(unsigned long long deltaTime);
		void Draw(unsigned long long deltaTime);
		void SetFollowCamera(bool followCamera);
		// The sprint-zoom multiplier currently applied on top of the scene's base camera zoom (1 = none).
		float GetCameraZoomScale() const { return cameraZoomScale; }
		// Pins the camera to a world point (a room that should be seen whole) until ClearCameraAnchor.
		void SetCameraAnchor(float x, float y) { cameraAnchored = true; cameraAnchor = { x, y }; }
		void ClearCameraAnchor() { cameraAnchored = false; }
		float GetVelocity() const;
		float SetVelocity(float velocity);
		bool TakeDamage(float damage, bool ignoreArmor = false) override;
		void DealDamage(IEnemy* target, float cardBaseDamage, bool ignoreArmor = false);
		std::weak_ptr<sdlgf::RectangleCollider> GetCollider();

		int GetHealth() const { return PlayerGlobalData::GetInstance()->GetHealth(); }
		int GetMaxHealth() const { return PlayerGlobalData::GetInstance()->GetMaxHealth(); }
		void SetHealth(int hp) { PlayerGlobalData::GetInstance()->SetHealth(hp); }
		bool IsDead() const { return PlayerGlobalData::GetInstance()->IsDead(); }
		void Heal(int value) override;

		int GetGold() const { return PlayerGlobalData::GetInstance()->GetGold(); }
		void SetGold(int amount) { PlayerGlobalData::GetInstance()->SetGold(amount); }
		void AddGold(int amount) { PlayerGlobalData::GetInstance()->AddGold(amount); }
		void AddCardToDeck(const std::string& card) { PlayerGlobalData::GetInstance()->AddCardToDeck(card); } // Should probably validate that the card exists in the game, but for now we just add it
		const std::vector<std::string>& GetDeck() const { return PlayerGlobalData::GetInstance()->GetDeck(); }
		void ClearDeck() { PlayerGlobalData::GetInstance()->ClearDeck(); }
		const std::vector<std::string>& GetInventoryCards() const { return PlayerGlobalData::GetInstance()->GetInventoryCards(); }
		ItemInventory& GetInventoryItems() { return PlayerGlobalData::GetInstance()->GetInventoryItems(); }
		void AddCardToInventory(const std::string& card) { PlayerGlobalData::GetInstance()->AddCardToInventory(card); }
		bool RemoveCardFromInventory(const std::string& card) { return PlayerGlobalData::GetInstance()->RemoveCardFromInventory(card); }
		void ClearInventory() { PlayerGlobalData::GetInstance()->ClearInventory(); }
		const std::vector<int>& GetInventoryGears() const { return PlayerGlobalData::GetInstance()->GetInventoryGears(); }
		int GetEquippedActiveGearID() const { return PlayerGlobalData::GetInstance()->GetEquippedActiveGearID(); }
		int GetEquippedPassiveGearID() const { return PlayerGlobalData::GetInstance()->GetEquippedPassiveGearID(); }
		bool HasGearEquipped(int id) const { return PlayerGlobalData::GetInstance()->HasGearEquipped(id); }
		void EquipGear(int id) { PlayerGlobalData::GetInstance()->EquipGear(id); }
		void UnequipGear(int id) { PlayerGlobalData::GetInstance()->UnequipGear(id); }
		void AddGear(int id) { PlayerGlobalData::GetInstance()->AddGear(id); }
		virtual std::string GetSaveID() const override;
		virtual void GenerateSaveData(nlohmann::json& outData) override;
		virtual void RestoreSaveData(const nlohmann::json& inData) override;

		bool IsWalking() const { return isWalking; }

		void SetFootprintsEnabled(bool enabled);
		void SetSurface(std::string surface);
		void SetBaseSurface(std::string surface) {
			this->baseSurface = surface;
			this->currentSurface = surface;
		}

		bool TakeIndirectDamage(float damage, DamageType type) override;
		void InitGearAnim(std::shared_ptr<sdlgf::Texture> tex);
	};
}