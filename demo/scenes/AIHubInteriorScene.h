#pragma once
#include "WorldSceneBase.h"
#include "AIHubPuzzles.h"

namespace Demo {
	// The insides of the AI Hub's three landmarks (AIHubInteriors.tmx): the Mirror Sanctum, the Reading Hall and the
	// Echo Auditorium, one puzzle each (see AIHubPuzzles.h). The hub's doors travel here and the exits travel back.
	// Solving a room hands that district's key to the hub through SaveGameState::GiveAIHubKey.
	class AIHubInteriorScene : public WorldSceneBase {
		AIHubPuzzles puzzles;
		float bgTime = 0.f;
		int musicLayer = -1;

	public:
		AIHubInteriorScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
			: WorldSceneBase(game, sm, sw, sh) {
		}
		std::string GetSaveID() const override;

	protected:
		void OnInit() override;
		void OnUpdate(unsigned long long deltaTime) override;
		bool ShowMiniMap() const override { return false; }
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnDrawUI(unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;
	};
}
