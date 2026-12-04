#pragma once
#include "IEnemy.h"
namespace Demo {
	class TrojanEnemy : public EnemyBase<TrojanEnemy> {
	private:
		std::shared_ptr<sdlgf::Texture> texture;
		std::shared_ptr<sdlgf::AnimatedSprite> sprite;
		std::shared_ptr<sdlgf::Texture> projTexture;
		std::vector<RECT> projFrames;
		std::weak_ptr<Player> player;
		
		int currentCycle = -1;
		int skillTurnThisCycle = -1;
		int GetRandomPattern();
		void PatternTrojanBolt(float projDamage);
		void PatternVirusSpread(float projDamage);
		void PatternFanning(float projDamage);
		void PatternBackdoor(float projDamage);       // phase 2: volleys that fly past you, then turn around
		void PatternRootkit(float projDamage);        // phase 3: shells that burst into random rings
		void SignatureRansomware(float damage);       // tracking crosshairs, fired alongside the ordinary pattern
	protected:
		void OnBossPhaseEnter(int phase) override;
	private:

		bool hasPendingStatus = false;
		static constexpr float FREEZE_VALUE = 0.1f;
		static constexpr float BURN_VALUE = 1.f;
		static constexpr int FREEZE_DURATION = 1;
		static constexpr int BURN_DURATION = 1;
	public:
		using EnemyBase<TrojanEnemy>::EnemyBase;
		// 96px frames drawn at 2x.
		float GetBodyWidth() const override { return 192.f; }
		float GetBodyHeight() const override { return 192.f; }
		void Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera);
		void Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime) override;
		sdlgf::ISprite* GetBodySprite() override { return sprite.get(); }
		void OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn) override;
		void StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies, std::shared_ptr<PopUpMessage> popUpMessage, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, int currentTurn) override;
	};
}