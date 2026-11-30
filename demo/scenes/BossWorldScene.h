#pragma once
#include "WorldSceneBase.h"
#include "HackTerminal.h"
#include "KeyeproNPC.h"
#include "RustyChestNPC.h"

namespace Demo {
	class BossWorldScene : public WorldSceneBase {
		std::shared_ptr<sdlgf::Texture> gateTexture;
		std::shared_ptr<sdlgf::StaticSprite> gateSprite;

		std::vector<std::shared_ptr<HackTerminal>> hackMachines;
		std::shared_ptr<HackTerminal> mainTerminal;

		int currentHackStep = 0;
		bool isBossDoorUnlocked = false;
		bool hasGottenUselessItem = false;
		bool isFinalBossDead = false;
		int currentIslandID = 1;
		void SetIsland(int islandID);

		// Backdrops, one theme per island (art 320x240, drawn at 3x): 1 the leaking heap (code rain over memory stacks), 2 the data
		// stream (waveform lanes under antenna masts), 3 the bus (circuit board under chip towers), 4 the corruption (a dead sun and
		// drifting shards). The textures are named in OnInit.
		struct BgTextures {
			std::shared_ptr<sdlgf::Texture> sky[4];
			std::shared_ptr<sdlgf::Texture> heapA, heapB, rainFar, rainMid, rainNear;
			std::shared_ptr<sdlgf::Texture> towersA, towersB, lane[3];
			std::shared_ptr<sdlgf::Texture> board, chipsA, chipsB;
			std::shared_ptr<sdlgf::Texture> core, shards[3];
		} bg;
		float bgTime = 0.f;   // seconds

		std::shared_ptr<KeyeproNPC> keyeproNPC;
		std::shared_ptr<sdlgf::RectangleCollider> bossGateCollider;
		std::shared_ptr<RustyChestNPC> rustyChest;

		void StartKeyeproConversation();
		void StartKeyeproBattle();

	public:
		BossWorldScene(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
			: WorldSceneBase(game, sm, sw, sh) {
		}
		std::string GetSaveID() const override;
		void OnTerminalHacked(int terminalID);
		void GiveTestItems();

	protected:
		void OnInit() override;
		void OnUpdate(unsigned long long deltaTime) override;
		void OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime) override;
		void OnDrawUI(unsigned long long deltaTime) override;
		void OnGenerateSaveData(nlohmann::json& outData) override;
		void OnRestoreSaveData(const nlohmann::json& inData) override;
		void OnFastTravelArrive(float x, float y) override;
		void DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) override;
	};
}
