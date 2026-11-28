#pragma once
#include "pch.h"
#include "INPC.h"
#include <vector>
namespace Demo {
    enum class ChestRewardType { ITEM, CARD };

    struct ChestReward {
        ChestRewardType type = ChestRewardType::ITEM;
        int itemID = -1;
        std::string cardSaveID;
        int quantity = 1;

        static ChestReward Item(int id, int qty = 1) {
            return { ChestRewardType::ITEM, id, "", qty };
        }
        static ChestReward Card(const std::string& saveID) {
            return { ChestRewardType::CARD, -1, saveID, 1 };
        }
    };
    class TreasureChestNPC : public INPC {
    private:
        bool isOpened = false;
        bool randomPick = false;
        std::vector<ChestReward> rewards;
		std::shared_ptr<sdlgf::Texture> openedTexture;
		std::shared_ptr<sdlgf::AnimatedSprite> openedSprite;
		// Opening flourish: the chest hops and squashes, then a burst of gold sparks flies out.
		float openAnimMs = -1.f; // < 0 = not playing
		std::shared_ptr<sdlgf::Texture> sparkTexture;
		std::unique_ptr<sdlgf::ParticleSystem> sparks;
		void StartOpenAnim();
		void MapCharacterVoices(std::unordered_map<std::wstring, std::string>& voiceMap) override {
			voiceMap[L"Treasure Chest"] = "bleep20";
		}
    public:
        TreasureChestNPC(std::weak_ptr<sdlgf::TransformManager> tm, float x, float y,
            std::vector<ChestReward> rewards, bool randomPick = false);
        void Init(sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, std::shared_ptr<Player> p, std::shared_ptr<sdlgf::ColliderManager> cm, std::shared_ptr<sdlgf::Font> font, std::shared_ptr<sdlgf::CommandBuffer> drawBuffer) override;
        void Draw(const sdlgf::Camera& camera, unsigned long long deltaTime) override;
        std::vector<ChestReward> Open(Player* p);
        bool CanInteract()  const override { return isPlayerNear && !isOpened; }
        bool GetIsOpened()  const { return isOpened; }
        void SetOpened(bool state) { isOpened = state; }
    };
}