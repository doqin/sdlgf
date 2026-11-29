#pragma once
#include "WorldSceneBase.h"
#include "AuthTerminal.h"
#include "TrojanNPC.h"
#include "SketchyGuyNPC.h"
#include "CacheBasement.h"
#include "PackOpeningScene.h"

namespace Demo {
	class ThreadAlleyScene : public WorldSceneBase {
		std::shared_ptr<AuthTerminal> authTerminal;
		std::shared_ptr<TrojanNPC> trojanNPC;
		std::shared_ptr<SketchyGuyNPC> sketchyGuy;
		// Puzzle wing south of the lower hall (see CacheBasement.h)
		CacheBasement cacheBasement;
		std::string authPassword;
		bool authTerminalSolved = false;

		// Night background: dusk sky, far city, power-line pylons with travelling data pulses
		std::shared_ptr<sdlgf::Texture> bgSky, bgCityA, bgCityB, bgPylonA, bgPylonB;
		float bgTime = 0.f;   // seconds

		void DrawNightBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime);
		void StartTrojanConversation();
		void StartTrojanBattle();
		// After the Trojan's lines, points the player at the token terminal until it's cracked.
		void ShowTerminalDirectionHint();
		void StartSketchyGuyInteraction();

	public:
		ThreadAlleyScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
			: WorldSceneBase(game, sm, sw, sh) {
		}
		std::string GetSaveID() const override;
		void GiveTestItems();

	protected:
		void OnInit() override;
		void OnUpdate(unsigned long long deltaTime) override;
		bool IsSubsceneModalActive() const override { return (authTerminal && authTerminal->IsMenuOpen()) || cacheBasement.IsModalActive(); }
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnDrawUI(unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;
	};
}
