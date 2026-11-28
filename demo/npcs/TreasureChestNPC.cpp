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
        StartOpenAnim();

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
    void TreasureChestNPC::StartOpenAnim() {
        openAnimMs = 0.f;
        if (!gd) return;
        if (!sparks) {
            sparkTexture = std::make_shared<sdlgf::Texture>(gd);
            sparkTexture->CreatePlainTexture(0xFFFFFFFF, 3, 3);
            sparks = std::make_unique<sdlgf::ParticleSystem>(sparkTexture, 40);
            sparks->SetOrigin(1.5f, 1.5f);
            sparks->SetLifeTime(750.f);
            sparks->SetFadeOutTime(450.f);
            sparks->SetScaleRange(1.6f, 0.4f);
            sparks->SetColorRange(0xFFFFF2A0, 0xFFFFA010);
            sparks->SetEnabled(false); // burst-only
        }
        constexpr float PI = 3.14159265f;
        for (int i = 0; i < 22; ++i) {
            const float ang = RNG::Range(-PI * 0.9f, -PI * 0.1f); // upward fan (y grows downward)
            const float speed = RNG::Range(50.f, 170.f);
            sparks->Spawn(GetWorldX() + RNG::Range(-8.f, 8.f), GetWorldY() - 2.f, ang,
                RNG::Range(0.8f, 1.5f), RNG::Range(0.8f, 1.5f), 0xFFFFFFFF,
                std::cos(ang) * speed, std::sin(ang) * speed);
        }
    }
    void TreasureChestNPC::Draw(const sdlgf::Camera& camera, unsigned long long deltaTime) {
        if (isOpened) {
            float scaleX = 1.f, scaleY = 1.f, hop = 0.f;
            if (openAnimMs >= 0.f) {
                openAnimMs += static_cast<float>(deltaTime);
                constexpr float ANIM_MS = 600.f, HOP_MS = 220.f;
                if (openAnimMs >= ANIM_MS) {
                    openAnimMs = -1.f;
                } else {
                    // squashed on landing, then springs back to size
                    const float k = sdlgf::ease::OutElastic(openAnimMs / ANIM_MS);
                    scaleY = 0.6f + 0.4f * k;
                    scaleX = 1.4f - 0.4f * k;
                    if (openAnimMs < HOP_MS) hop = -std::sin(3.14159265f * openAnimMs / HOP_MS) * 7.f;
                }
            }
            // Scaled about the centre, so shift down to keep the chest's bottom on the ground.
            openedSprite->SetScale(scaleX, scaleY);
            openedSprite->SetPosition(this->GetWorldX(), this->GetWorldY() + 16.f * (1.f - scaleY) + hop);
			openedSprite->Begin();
			openedSprite->Draw(camera, deltaTime);
			openedSprite->End();
            if (sparks) {
                sparks->Update(deltaTime, GetWorldX(), GetWorldY(), 0.f, 1.f, 1.f, 0xFFFFFFFF, false);
                if (gd) gd->SetAlphaBlending(true);
                sparks->Draw(camera, deltaTime);
                if (gd) gd->SetAlphaBlending(false);
            }
        }
        else {
            sprite->Begin();
            sprite->Draw(camera, deltaTime);
            sprite->End();
        }
        INPC::Draw(camera, deltaTime);
    }
}