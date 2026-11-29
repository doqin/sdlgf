#pragma once
#include "sdlgf.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Demo {
	// Edge-of-screen pointer for "go back to this NPC": shown while a quest is ready to turn in and
	// the NPC is outside the visible area. On screen the NPC's own quest marker takes over.
	class QuestPointerHUD {
	public:
		struct Target {
			std::string questId;   // keys the fade, so every quest fades on its own
			std::wstring npcName;  // "Return to <npcName>"
			float worldX = 0.f;
			float worldY = 0.f;
		};

		// `visible` = false (menus, dialogue, ...) fades every pointer out. Ticks the animation, so call
		// it exactly once per frame. Positions are UI space (origin at screen centre), like INPC::DrawUI.
		void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCamera, const sdlgf::Camera& worldCamera,
				  float virtualW, float virtualH, float playerX, float playerY,
				  const std::vector<Target>& targets, bool visible,
				  std::shared_ptr<sdlgf::Font> font, unsigned long long deltaTime);

	private:
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		std::shared_ptr<sdlgf::Font> fontOwner;
		std::map<std::string, float> appear;  // questId -> 0..1
		float clockMs = 0.f;
	};
}
