#pragma once
#include "IEnemy.h"
#include <memory>
namespace Demo {
    class KeyeproEnemy : public EnemyBase<KeyeproEnemy> {
    private:
        std::shared_ptr<sdlgf::Texture> texture;
        std::shared_ptr<sdlgf::Texture> shardTexture;
		std::vector<RECT> shardFrames;
        std::shared_ptr<sdlgf::AnimatedSprite> sprite;
        std::shared_ptr<sdlgf::Texture> projTexture;
        std::vector<RECT> projFrames;
        std::shared_ptr<sdlgf::Texture> batProjTexture;
        std::vector<RECT> batProjFrames;
        std::weak_ptr<Player> player;

        // Minions this boss has summoned, so they can be dismissed when it falls.
        std::vector<std::weak_ptr<IEnemy>> minions;

        //ability vars
        int currentCycle = -1;
        int skillTurnThisCycle = -1;

        // 1 with no minions alive, growing with each one; patterns stretch their spawn timing by it.
        float patternPace = 1.f;
        int ScaleCount(int count) const;
        // Most bullets allowed alive at once; shrinks as minions join so the screen never floods.
        size_t BulletBudget() const;
        bool HasBulletRoom(size_t incoming) const { return projectiles.Count() + incoming <= BulletBudget(); }

        int GetRandomPattern();
        void PatternTargetedSniping(float projDamage);
        void PatternEcholocation(float projDamage);
        void PatternSwoopBite(float projDamage);
        void PatternShatterVolley(float projDamage);
        void PatternFanning(float projDamage);
        void PatternBruteForce(float projDamage);     // phase 2: crossing walls of bullets with a moving gap
        void PatternKernelPanic(float projDamage);    // phase 3: four spiral arms winding inward
        void SignatureRootAccess(float damage);       // rotating laser blade(s)

        // Set when a phase begins: the next OnTurnBegin summons a minion regardless of desperation.
        bool forceMinionSpawn = false;
    protected:
        void OnBossPhaseEnter(int phase) override { (void)phase; forceMinionSpawn = true; }
    private:
    public:
        using EnemyBase<KeyeproEnemy>::EnemyBase;
        void Init(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera);
        void Draw(sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, unsigned long long deltaTime) override;
        void Update(unsigned long long deltaTime) override;
        sdlgf::ISprite* GetBodySprite() override { return sprite.get(); }

        void OnTurnBegin(std::shared_ptr<Player> player, std::shared_ptr<PopUpMessage> popUpMessage, int currentTurn, std::vector<std::shared_ptr<IEnemy>>* enemies, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) override;
        void StartAttack(std::shared_ptr<Player> player, std::vector<std::shared_ptr<IEnemy>>* enemies, std::shared_ptr<PopUpMessage> popUpMessage, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera, int currentTurn) override;

        float GetBodyHeight() const override { return 256.f; }
        float GetBodyWidth() const override { return 256.f; }
    };
}