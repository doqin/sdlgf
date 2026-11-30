#pragma once
#include "WorldSceneBase.h"

namespace Demo {
	// Chapter III: the AI Hub. Three landmark districts (Dyad / Script / Chatter) around a hub plaza, a garden, an
	// underground archive and the sealed Context Gate that leads on to the boss world. The map and every position in
	// AIHubLayout.h come from one generator, so districts mirror exactly about their own axis.
	class AIHubScene : public WorldSceneBase {
	public:
		// One key per district; all three unseal the Context Gate.
		enum Key { KeyMirror = 0, KeyScript = 1, KeyEcho = 2 };

	private:
		bool hasKey[3] = { false, false, false };
		bool gateOpen = false;
		// The plaza has two hatches down to the Training Data Archive; the way back up returns to the one used.
		bool lastHatchEast = false;
		std::vector<std::shared_ptr<sdlgf::RectangleCollider>> gateColliders;
		float bgTime = 0.f;

		void GiveKey(Key which);
		void OpenGate(bool announce);

	public:
		AIHubScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
			: WorldSceneBase(game, sm, sw, sh) {
		}
		std::string GetSaveID() const override;
		bool HasKey(Key which) const { return hasKey[which]; }
		bool IsGateOpen() const { return gateOpen; }

	protected:
		void OnInit() override;
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;
	};
}
