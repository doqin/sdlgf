#pragma once
#include "pch.h"
#include "INPC.h"
#include "ChestOpenFX.h"

namespace Demo {
	class RustyChestNPC : public INPC {
	private:
		bool isOpened = false;
		std::shared_ptr<sdlgf::Texture> openedTexture;
		std::shared_ptr<sdlgf::AnimatedSprite> openedSprite;
		ChestOpenFX openFX;
		void MapCharacterVoices(std::unordered_map<std::wstring, std::string>& voiceMap) override {
			voiceMap[L"RustyChest"] = "bleep20";
		}
	public:
		RustyChestNPC(std::weak_ptr<sdlgf::TransformManager> tm, float x, float y);

		void Init(sdlgf::GraphicsDevice* gd, sdlgf::Camera* camera, std::shared_ptr<Player> p, std::shared_ptr<sdlgf::ColliderManager> cm, std::shared_ptr<sdlgf::Font> font, std::shared_ptr<sdlgf::CommandBuffer> drawBuffer) override;

		void Draw(const sdlgf::Camera& camera, unsigned long long deltaTime) override;

		bool CanInteract() const override { return isPlayerNear && !isOpened; }

		bool GetIsOpened() const { return isOpened; }
		// Restores the opened state silently, e.g. when a save is loaded.
		void SetOpened(bool state) { isOpened = state; }
		// The player opens it: same as SetOpened(true), plus the hop and a burst of sparks.
		void Open() {
			if (isOpened) return;
			isOpened = true;
			openFX.Start(gd, GetWorldX(), GetWorldY());
		}
	};
}