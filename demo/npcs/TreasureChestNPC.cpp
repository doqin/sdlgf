#include "pch.h"
#include "TreasureChestNPC.h"
#include "GameItems.h"
#include "RNG.h"
#include <cmath>
namespace Demo {
    TreasureChestNPC::TreasureChestNPC(
        std::weak_ptr<sdlgf::TransformManager> tm, float x, float y,
        std::vector<ChestReward> rewards, bool randomPick)
        : INPC(tm, x, y), rewards(std::move(rewards)), randomPick(randomPick) {
    }
    void TreasureChestNPC::Init(
        sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, std::shared_ptr<Player> p,
        std::shared_ptr<sdlgf::ColliderManager> cm,
        std::shared_ptr<sdlgf::Font> font,
        std::shared_ptr<sdlgf::CommandBuffer> drawBuffer)
    {
        INPC::Init(gd, camera, p, cm, font, drawBuffer);

        collider = std::make_shared<sdlgf::RectangleCollider>(
            transformManager, 32.f, 8.f, this->GetWorldX(), this->GetWorldY() + 12.f);
        collider->SetOriginCenter();
        cm->Add(collider);
        spritesheet = gd->GetAssets().GetTexture(L"assets/chestclosed.png");
        sprite = std::make_shared<sdlgf::AnimatedSprite>(
            spritesheet,
            sdlgf::Utils::CreateRectsHorizontal(0, 0, 32, 32, 1),
            12, true);
        sprite->SetOrigin(16.f, 16.f);
        sprite->SetPosition(this->GetWorldX(), this->GetWorldY());
		openedTexture = gd->GetAssets().GetTexture(L"assets/chestopened.png");
		openedSprite = std::make_shared<sdlgf::AnimatedSprite>(
			openedTexture,
			sdlgf::Utils::CreateRectsHorizontal(0, 0, 32, 32, 1),
			12, true);
		openedSprite->SetOrigin(16.f, 16.f);
		openedSprite->SetPosition(this->GetWorldX(), this->GetWorldY());

    }
    std::vector<ChestReward> TreasureChestNPC::Open(Player* p) {
        if (isOpened) return {};
        isOpened = true;
        openFX.Start(gd, GetWorldX(), GetWorldY());

        std::vector<ChestReward> given;
        if (randomPick && !rewards.empty()) {
            given.push_back(rewards[rand() % rewards.size()]);
        }
        else {
            given = rewards;
        }

        for (auto& r : given) {
            if (r.type == ChestRewardType::ITEM) {
                p->GetInventoryItems().AddItem(r.itemID, r.quantity);
            }
            else if (r.type == ChestRewardType::CARD) {
                p->AddCardToInventory(r.cardSaveID);
            }
        }
        return given;
    }
    void TreasureChestNPC::Draw(const sdlgf::Camera& camera, unsigned long long deltaTime) {
        if (isOpened) {
            // Scaled about the centre, so the pose shifts it down to keep the chest's base on the ground.
            const auto pose = openFX.Pose(deltaTime, 16.f);
            openedSprite->SetScale(pose.scaleX, pose.scaleY);
            openedSprite->SetPosition(this->GetWorldX(), this->GetWorldY() + pose.offsetY);
            openedSprite->Begin();
            openedSprite->Draw(camera, deltaTime);
            openedSprite->End();
            openFX.DrawSparks(camera, deltaTime, GetWorldX(), GetWorldY());
        }
        else {
            sprite->Begin();
            sprite->Draw(camera, deltaTime);
            sprite->End();
        }
        INPC::Draw(camera, deltaTime);
    }
}