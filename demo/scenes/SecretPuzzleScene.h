#pragma once
#include "WorldSceneBase.h"
#include "CupidNPC.h"
#include "SecretPuzzles.h"

namespace Demo {
	class SecretPuzzleScene : public WorldSceneBase {
		bool isBossDead = false;
		bool hasSetInitialQuest = false;
		bool questRestoredFromSave = false;
		bool questGiven = false;

		std::shared_ptr<CupidNPC> cupidNPC;
		SecretPuzzles puzzles;
		std::shared_ptr<sdlgf::Texture> bgSky, bgHillFar, bgHillNear, bgClouds;
		float bgScrollX = 0.f, bgScrollY = 0.f;
		std::vector<sdlgf::Map::ObjectArea> mazeWalls;
		void DrawMazeWalls(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime);

		void StartCupidConversation();
		void StartCupidBattle();

	public:
		SecretPuzzleScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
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
		bool IsSubsceneModalActive() const override { return false; }
	};
}
