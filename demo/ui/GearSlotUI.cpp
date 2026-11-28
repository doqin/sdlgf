#include "pch.h"
#include "GearSlotUI.h"
#include "GameItems.h"
namespace Demo {
	GearSlotUI::GearSlotUI(std::shared_ptr<sdlgf::TransformManager> tm, sdlgf::Camera* cam,
		std::shared_ptr<sdlgf::Texture> uiTex,
		std::shared_ptr<sdlgf::Texture> flameTex,
		std::shared_ptr<sdlgf::Texture> gearTex,
		bool coreSlot, float uiScale)
	{
		this->isCore = coreSlot;
		this->scale = uiScale;
		float size = 16.0f * scale;

		button = std::make_shared<IconButton>(tm, 0.0f, 0.0f, static_cast<int>(size), static_cast<int>(size), uiTex);
		button->SetSpriteRects({ {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0} });
		button->Init(cam);

		frameSprite = std::make_shared<sdlgf::StaticSprite>(uiTex);
		if (isCore) frameSprite->SetSrcRect({ 192, 144, 208, 160 });
		else frameSprite->SetSrcRect({ 208, 144, 224, 160 });
		frameSprite->SetScale(scale, scale);

		glowSprite = std::make_shared<sdlgf::StaticSprite>(uiTex);
		glowSprite->SetSrcRect({ 224, 144, 240, 160 });
		glowSprite->SetScale(scale, scale);

		gearSprite = std::make_shared<sdlgf::StaticSprite>(gearTex);
		gearSprite->SetSrcRect({ 7, 7, 19, 19 });
		gearSprite->SetScale(scale, scale);

		std::vector<RECT> flameFrames = {
			{0, 0, 16, 16}, {16, 0, 32, 16}, {32, 0, 48, 16}, {48, 0, 64, 16}
		};
		flameAnim = std::make_shared<sdlgf::AnimatedSprite>(flameTex, flameFrames);
		flameAnim->SetFrameRate(10);
		flameAnim->SetScale(scale, scale);
	}

	void GearSlotUI::SetLocalPosition(float newX, float newY) {
		x = newX;
		y = newY;
		button->SetLocalPosition(x, y);
	}

	void GearSlotUI::SetGearID(int id) {
		if (idSet && id != gearID && id != -1) popMs = 0.0f;
		idSet = true;
		gearID = id;
		if (gearID != -1) {
			auto blueprint = Demo::ItemData::GetInstance()->GetGearBlueprint(gearID);
			if (blueprint && !blueprint->frames.empty()) {
				gearSprite->SetSrcRect(blueprint->frames[0]);
			}
		}
	}

	void GearSlotUI::Update(unsigned long long deltaTime) {
		if (popMs < 1e5f) popMs += static_cast<float>(deltaTime);
		button->Update(deltaTime);
	}

	void GearSlotUI::Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* cam, unsigned long long deltaTime) {
		button->Draw(gd, deltaTime);

		if (gearID == -1) {
			frameSprite->SetPosition(x, y);
			frameSprite->Begin(); frameSprite->Draw(*cam, deltaTime); frameSprite->End();
		}
		else {
			Demo::IButton::ButtonState state = button->GetState();

			if (isCore || state == Demo::IButton::ButtonState::HOVER) {
				flameAnim->SetPosition(x, y);
				flameAnim->Begin(); flameAnim->Draw(*cam, deltaTime); flameAnim->End();
			}
			else {
				glowSprite->SetPosition(x, y);
				glowSprite->Begin(); glowSprite->Draw(*cam, deltaTime); glowSprite->End();
			}

			// The gear grows from 55% to full size with an overshoot, about its own centre.
			constexpr float POP_MS = 320.0f;
			const float popT = sdlgf::ease::Clamp01(popMs / POP_MS);
			const float k = 0.55f + 0.45f * sdlgf::ease::OutBack(popT);
			const float s = scale * k;
			const float centre = 2.0f * scale + 6.0f * scale; // 2px inset + half of the 12px icon
			gearSprite->SetScale(s, s);
			gearSprite->SetPosition(x + centre - 6.0f * s, y + centre - 6.0f * s);
			gearSprite->Begin(); gearSprite->Draw(*cam, deltaTime); gearSprite->End();

			// A bright ring that expands and fades as it lands.
			if (popT < 1.0f) {
				const float a = (1.0f - popT) * (1.0f - popT);
				const float r = 8.0f * scale * (0.8f + 0.9f * sdlgf::ease::OutCubic(popT));
				gd->SetAlphaBlending(true);
				// DrawEllipse takes the ellipse's centre, not its top-left corner.
				gd->DrawEllipse(*cam, x + 8.0f * scale, y + 8.0f * scale, r * 2.0f, r * 2.0f,
					COLOR_ARGB(static_cast<int>(200.0f * a), 255, 230, 140), false);
				gd->SetAlphaBlending(false);
			}
		}
	}
}