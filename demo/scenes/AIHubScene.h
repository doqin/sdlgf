#pragma once
#include "WorldSceneBase.h"

namespace Demo {
	// Chapter III: the AI Hub. Three landmark districts (Dyad / Script / Chatter) around a hub plaza, a garden, an
	// underground archive and the sealed Context Gate that leads on to the boss world. Each landmark's door leads to
	// AIHubInteriorScene, where its puzzle grants the key. The map and every position in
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
		// Latent-space backdrop: sky, a far skyline of the three landmarks (two frames), a neural-net constellation
		std::shared_ptr<sdlgf::Texture> bgSky, bgSkylineA, bgSkylineB, bgNet;
		float bgTime = 0.f;   // seconds
		int musicLayer = -1;  // stem of the music set that matches the district (0 = shared base only)
		// Keys earned in the interior scene arrive through the saved state; they are announced once the hub is on screen.
		bool announced[3] = { false, false, false };
		bool gateAnnounced = true;
		float announceTimer = 0.f;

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
		void OnUpdate(unsigned long long deltaTime) override;
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;
	};
}
