#pragma once
#include "WorldSceneBase.h"
#include "SpamNPC.h"

namespace Demo {
	class TutorialWorldScene : public WorldSceneBase {
	public:
		TutorialWorldScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
			: WorldSceneBase(game, sm, sw, sh) {
		}
		std::string GetSaveID() const override;
		void GiveTestItems();
	protected:
		void OnInit() override;
		void OnUpdate(unsigned long long deltaTime) override;
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnDrawUI(unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;

	private:
		std::shared_ptr<sdlgf::Texture> bgSky, bgClouds, bgFarA, bgFarB, bgNearA, bgNearB;
		float bgTime = 0.f;   // seconds, drives the cloud drift, LED blink and data streams
		bool spamBossDefeated = false;
		std::shared_ptr<SpamNPC> spamNPC;
		void StartSpamConversation();
		void StartSpamBattle();
	};
}
