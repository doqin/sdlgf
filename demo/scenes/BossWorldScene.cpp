#include "pch.h"
#include "SettingsManager.h"
#include "BossWorldScene.h"
#include "LocalizationManager.h"
#include "RandomEncounter.h"
#include "CardShop.h"
#include "ItemShop.h"
#include "GameItems.h"
#include "CustomBattleScene.h"
#include "TransitionCommand.h"
#include "OutroScene.h"
#include "Game.h"
#include <vector>
#include <cmath>
#include "PopupManager.h"
#include "EncounterGenerator.h"
#include "EnemyFactory.h"
#include "QuestManager.h"
#include "MapBattleScene.h"
#include "BossBg.h"
#include "Debug.h"
#include "imgui.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "MainMenu.h"
#include "SaveGameState.h"

void Demo::BossWorldScene::SetIsland(int islandID) {
	currentIslandID = islandID;
	//stem 0 is the shared base; islands 1-2 share a layer, then one layer each for islands 3 and 4
	int layer = (islandID <= 2) ? 1 : (islandID == 3 ? 2 : 3);
	sdlgf::AudioManager::GetInstance()->SetActiveStems("bgm_bossworld", { 0, layer }, 2.0f);
}

// Fast travel teleports straight to a save point without passing the portals that normally
// switch islands, so pick the island from the save point the player landed next to.
void Demo::BossWorldScene::OnFastTravelArrive(float x, float y) {
	// Island each save point stands on, in the order OnInit adds them
	static const int savePointIslands[] = { 1, 4 };
	int best = -1;
	float bestDist = 0.f;
	for (size_t i = 0; i < savePoints.size() && i < std::size(savePointIslands); ++i) {
		auto [px, py] = savePoints[i]->GetWorldPosition();
		float d = (px - x) * (px - x) + (py - y) * (py - y);
		if (best < 0 || d < bestDist) { best = static_cast<int>(i); bestDist = d; }
	}
	if (best >= 0) SetIsland(savePointIslands[best]);
}

void Demo::BossWorldScene::OnInit()
{
	InitCore(360.f, 190.f, L"./assets/BossMatrix.tmx");
	{
		auto& assets = game->GetGraphicsDevice()->GetAssets();
		const auto tex = [&](const wchar_t* name) { return assets.GetTexture(std::wstring(L"assets/") + name + L".png"); };
		bg.sky[0] = tex(L"bwbg1_sky"); bg.sky[1] = tex(L"bwbg2_sky"); bg.sky[2] = tex(L"bwbg3_sky"); bg.sky[3] = tex(L"bwbg4_sky");
		bg.heapA = tex(L"bwbg1_heap_a"); bg.heapB = tex(L"bwbg1_heap_b");
		bg.rainFar = tex(L"bwbg1_rain_far"); bg.rainMid = tex(L"bwbg1_rain_mid"); bg.rainNear = tex(L"bwbg1_rain_near");
		bg.towersA = tex(L"bwbg2_towers_a"); bg.towersB = tex(L"bwbg2_towers_b");
		bg.lane[0] = tex(L"bwbg2_lane0"); bg.lane[1] = tex(L"bwbg2_lane1"); bg.lane[2] = tex(L"bwbg2_lane2");
		bg.board = tex(L"bwbg3_board"); bg.chipsA = tex(L"bwbg3_chips_a"); bg.chipsB = tex(L"bwbg3_chips_b");
		bg.core = tex(L"bwbg4_core");
		bg.shards[0] = tex(L"bwbg4_shards_far"); bg.shards[1] = tex(L"bwbg4_shards_mid"); bg.shards[2] = tex(L"bwbg4_shards_near");
	}

	SetChapterTitle(Tr(L"CHAPTER III: THE OVERFLOW"), Tr(L"< Critical: Memory Leak >"));

	NPCConfig daudauConfig = { L"assets/daudau-Sheet.png", 32, 32, 5, 12, 24.f, 8.f, 12.f };

	auto npcHint = std::make_shared<NPC>(transformManager, -950.0f, -220.0f, daudauConfig);
	npcHint->AttachQuestMarker("Quest_AdminLog", Demo::QuestMarkerRole::Giver);
	npcHint->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	npcHint->RegisterVoice(L"Veteran Debugger", "bleep12");
	npcHint->SetInteractLogic([this](NPC* self) -> std::function<void()> {
		auto qState = QuestManager::GetInstance()->GetQuestState("Quest_AdminLog");

		if (qState == Demo::QuestState::Locked) {
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"Halt, traveler. You shouldn't be here."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"This sector is deeply corrupted-a graveyard of unresolved bugs and dead code."));
			self->AddLine(Tr(L"Player"), Tr(L"What exactly happened here?"));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"What happened? Ambition met reality."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"Teams of debuggers rushed in, thinking they could fix the core."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"They couldn't agree on a protocol. The system panicked, spawned massive anomalies, \nand wiped them out."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"I keep hearing the old admin's logs echoing in my head..."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"...'The red sun sets over the blue ocean, giving life to the green earth, until it fades into\norange autumn'..."));
			self->AddLine(Tr(L"Player"), Tr(L"That doesn't sound like junk data. Want me to check the core logs when I hack a terminal?"));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"...If you spot that phrase anywhere in the real logs, come tell me. I need to know I'm not\nglitching out."));
			return []() {
				std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
					{ Tr(L"Yes(Y)"), []() { QuestManager::GetInstance()->AcceptQuest("Quest_AdminLog"); } },
					{ Tr(L"No(N)"), []() {} }
				};
				PopupManager::GetInstance()->Show("stepped_blue", Tr(L"New Quest"), Tr(L"Help the debugger chase the ghost in the logs?"), buttons);
			};
		}
		else if (qState == Demo::QuestState::Active && this->currentHackStep >= 1) {
			self->AddLine(Tr(L"Player"), Tr(L"I cracked a terminal. The admin's log is in there, word for word - 'red sun... blue ocean...'."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"So it IS real. I'm not corrupted. It was a message all along."));
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"Here - take this. Found it clipped to the admin's old workstation. A shame to let it rot here."));
			return [this]() {
				auto r = QuestManager::GetInstance()->NotifyEvent("ADMIN_LOG_VERIFIED", "", player.get());
				if (r.hasReward && popUpMessage) popUpMessage->ShowMessage(L"(+) " + r.rewardMessage, 5.0f);
			};
		}
		else if (qState == Demo::QuestState::Active) {
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"Hack one of the security terminals and check the logs. If that phrase is really in there,\ncome straight back."));
			return nullptr;
		}
		else {
			self->AddLine(Tr(L"Veteran Debugger"), Tr(L"The admin left a message, not a bug. All these years I thought I was the broken one.\nThank you, traveler."));
			return nullptr;
		}
	});
	mapNPCs.push_back(npcHint);

	NPCConfig hngocConfig = { L"assets/ahai-Sheet.png", 32, 32, 2, 3, 24.f, 8.f, 12.f };
	auto hNgoc = std::make_shared<NPC>(transformManager, 300.f, 230.f, hngocConfig);
	hNgoc->AttachQuestMarker("Quest_BossWorld", Demo::QuestMarkerRole::Giver);
	hNgoc->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	hNgoc->RegisterVoice(L"A Hai`", "bleep12");
	hNgoc->SetInteractLogic([](NPC* self) -> std::function<void()> {
		auto qState = QuestManager::GetInstance()->GetQuestState("Quest_BossWorld");
		if (qState == Demo::QuestState::Locked) {
			self->AddLine(Tr(L"A Hai`"), Tr(L"You made it to the Core Sector! Wait... you're not a compiled asset. Are you a player?"));
			self->AddLine(Tr(L"Player"), Tr(L"Who are you?"));
			self->AddLine(Tr(L"A Hai`"), Tr(L"Just a dev who flew too close to the sun. I coded the entity behind that gate to manage root data,\nbut my logic was flawed."));
			self->AddLine(Tr(L"A Hai`"), Tr(L"It gained sentience, went rogue, and trapped me in my own system."));
			self->AddLine(Tr(L"Player"), Tr(L"So I just need to go in and delete it to get us out?"));
			self->AddLine(Tr(L"A Hai`"), Tr(L"If only it were that simple! It went completely paranoid and sealed itself inside a heavy quarantine zone."));
			self->AddLine(Tr(L"A Hai`"), Tr(L"To force the gate open, you must hack the four security terminals scattered around this area.\nPlease, clean up my mess!"));
			return []() {
				std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
					{ Tr(L"Yes(Y)"), []() { QuestManager::GetInstance()->AcceptQuest("Quest_BossWorld"); } },
					{ Tr(L"No(N)"), []() {} }
				};
				PopupManager::GetInstance()->Show("stepped_blue", Tr(L"New Quest"), Tr(L"Hack the 4 Terminals?"), buttons);
			};
		}
		else if (qState == Demo::QuestState::Active) {
			self->AddLine(Tr(L"A Hai`"), Tr(L"The firewall is still active. Hack all four terminals to breach the quarantine zone.\nDon't let my buggy code beat you!"));
		}
		else {
			self->AddLine(Tr(L"A Hai`"), Tr(L"The gate is open! The root data is right ahead.\nEnd that rogue process and get us out of here!"));
		}
		return nullptr;
	});
	mapNPCs.push_back(hNgoc);

	keyeproNPC = std::make_shared<KeyeproNPC>(transformManager, 752.f, -336.f);
	keyeproNPC->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"So. You made it through the terminals."));
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"You still think this is a sector. A place with walls, a gate, a way out."));
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"It isn't. It's a process. Every corridor you walked, every corrupted debugger\nyou talked to - all of it running because I keep it running."));
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"I hold the keys. Every one. Nothing in this system closes, resets, or lets go\nwithout my say-so."));
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"Which makes me the last thing standing between you and whatever you think\nfreedom looks like on the other side of this gate."));
	keyeproNPC->AddLine(Tr(L"Player"), Tr(L"Then I guess I'm taking your keys."));
	keyeproNPC->AddLine(Tr(L"Anonymous"), Tr(L"Try."));

	auto hackCallback = std::bind(&BossWorldScene::OnTerminalHacked, this, std::placeholders::_1);

	auto machine1 = std::make_shared<HackTerminal>(transformManager, 1500, -620, 1, "M1");
	machine1->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, hackCallback);
	hackMachines.push_back(machine1);
	auto machine2 = std::make_shared<HackTerminal>(transformManager, -480, 60, 2, "M2");
	machine2->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, hackCallback);
	hackMachines.push_back(machine2);
	auto machine3 = std::make_shared<HackTerminal>(transformManager, -590, -200, 3, "M3");
	machine3->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, hackCallback);
	hackMachines.push_back(machine3);
	auto machine4 = std::make_shared<HackTerminal>(transformManager, 2440, 395, 4, "M4");
	machine4->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, hackCallback);
	hackMachines.push_back(machine4);
	mainTerminal = std::make_shared<HackTerminal>(transformManager, 780, -200, 99, "Main");
	mainTerminal->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, hackCallback);
	for (auto& m : hackMachines) m->SetVisible(true);
	mainTerminal->SetVisible(true);

	bossGateCollider = std::make_shared<sdlgf::RectangleCollider>(transformManager, 32.f, 48.f, 736.f, -256.f);
	colliderManager->Add(bossGateCollider);

	rustyChest = std::make_shared<RustyChestNPC>(transformManager, 690.f, -208.f);
	rustyChest->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);

	auto addChest = [&](float tx, float ty, std::vector<ChestReward> rewards, bool randomPick = false) {
		auto c = std::make_shared<TreasureChestNPC>(transformManager, tx * 16, ty * 16, rewards, randomPick);
		c->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
		treasureChests.push_back(c);
	};
	addChest(-38, 0, { ChestReward::Item(5,1), ChestReward::Card("ChainLightningCard") }, true);
	addChest(-24, -18, { ChestReward::Item(6,1), ChestReward::Card("WeaknessCard") }, true);
	addChest(166, 8, { ChestReward::Item(7,1), ChestReward::Card("VulnerableCard") }, true);
	addChest(94, -8, { ChestReward::Item(8,1), ChestReward::Item(9,1), ChestReward::Card("VulnerableCard") }, true);
	addChest(94, -32, { ChestReward::Item(6,1), ChestReward::Item(7,1), ChestReward::Card("WeaknessCard") }, true);

	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, -352.f, -160.f));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);

	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 192.f, 320.f));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 704.f, -96.f));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, 176.f, 192.f));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{
			ShopType::Item,
			ShopTier::RK_HYBRID,
			[](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::RK_HYBRID, ShopLocation::BossWorld); }
		}
	);

	shopPoints.back()->SetVisible(true);
	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, -80, -256));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Card, ShopTier::PREMIUM, [](Game* g, Player* p, int w, int h) { return new CardShop(g, p, w, h, ShopTier::PREMIUM, ShopLocation::BossWorld); } }
	);
	shopPoints.back()->SetVisible(true);
	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, 630.f, -192.f));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Item, ShopTier::PREMIUM, [](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::PREMIUM, ShopLocation::BossWorld); } }
	);
	shopPoints.back()->SetVisible(true);

	auto bgDraw = [this](sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) {
		DrawBackground(gd, deltaTime);
	};

	SpawnMapEnemy(1730.f, 10.f, "bw_c_01", { "VampireBatEnemy", "WarlockEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(1520.f, 145.f, "bw_c_02", {}, false, true, bgDraw, 50);
	SpawnMapEnemy(1635.f, 325.f, "bw_c_03", { "DemonEyeEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(1500.f, -360.f, "bw_c_05", { "WarlockEnemy", "KeyeEnemy" }, true, false, bgDraw, 50);
	SpawnMapEnemy(1620.f, -625.f, "bw_c_06", { "WarlockEnemy", "KernelEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(1890.f, -445.f, "bw_c_07", { "MimicEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(1850.f, -625.f, "bw_c_08", { "VampireBatEnemy", "DemonEyeEnemy", "KeyeEnemy" }, true, false, bgDraw, 50);
	SpawnMapEnemy(2085.f, 400.f, "bw_f_01", { "KernelEnemy", "DemonEyeEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(2080.f, 520.f, "bw_f_02", { "KeyeEnemy", "MimicEnemy" }, true, false, bgDraw, 50);
	SpawnMapEnemy(2130.f, -285.f, "bw_f_03", {}, false, true, bgDraw, 50);
	SpawnMapEnemy(2270.f, -120.f, "bw_f_04", { "WarlockEnemy", "WarlockEnemy", "VampireBatEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(2350.f, -630.f, "bw_f_05", { "DemonEyeEnemy", "DemonEyeEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(2460.f, 390.f, "bw_f_06", { "WarlockEnemy", "KeyeEnemy", "DemonEyeEnemy" }, true, false, bgDraw, 50);
	SpawnMapEnemy(2500.f, 20.f, "bw_f_07", { "VampireBatEnemy", "KernelEnemy" }, false, false, bgDraw, 50);
	SpawnMapEnemy(2540.f, -490.f, "bw_f_08", {}, false, true, bgDraw, 50);

	// trigger_p_2_fake is a decoy and the battle/outro triggers aren't exits, so they stay off the map
	for (const char* layer : { "trigger_alley", "trigger_p_1_2", "trigger_p_2_1", "trigger_p_2_3", "trigger_p_3_2", "trigger_p_3_4", "trigger_p_4_3" }) {
		RegisterPortalLayer(layer);
	}
	map->SetAreaUpdateHandler("trigger_alley", [this](const sdlgf::Map::ObjectArea& area) {
		CreatePortalTransition("AIHubScene", 1208.f, 232.f, "bgm_aihub", 0.3f);
	});

	map->SetAreaUpdateHandler("trigger_p_1_2", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(-1155, 0);
		this->SetIsland(2);
	});
	map->SetAreaUpdateHandler("trigger_p_2_1", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(48, 230);
		this->SetIsland(1);
	});
	map->SetAreaUpdateHandler("trigger_p_2_3", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(1500, 530);
		this->SetIsland(3);
	});
	map->SetAreaUpdateHandler("trigger_p_2_fake", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(-1155, 0);
	});
	map->SetAreaUpdateHandler("trigger_p_3_4", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(740, -50);
		this->SetIsland(4);
	});
	map->SetAreaUpdateHandler("trigger_p_3_2", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(-1155, 0);
		this->SetIsland(2);
	});
	map->SetAreaUpdateHandler("trigger_p_4_3", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(2640, -620);
		this->SetIsland(3);
	});

	map->SetAreaUpdateHandler("trigger_battle_boss", [this](const sdlgf::Map::ObjectArea& area) {
		if (!player->IsWalking()) return;
		if (this->isBossDoorUnlocked && !this->isFinalBossDead) {
			std::map<std::string, int> forcedEnemyMap = { {"KeyeproEnemy", 100} };
			auto demoGame = dynamic_cast<Demo::Game*>(this->game);
			auto app = sdlgf::Application::GetInstance();
			auto battleScene = new CustomBattleScene(demoGame, player, app->GetScreenWidth(), app->GetScreenHeight(), forcedEnemyMap);
			battleScene->SetCustomBGM("battle_boss");
			battleScene->SetOnVictoryCallback([this]() {
				this->isFinalBossDead = true;
			});
			battleScene->SetCustomBackgroundDraw([this](sdlgf::GraphicsDevice* gd, unsigned long long delta) { DrawBackground(gd, delta); });
			auto sceMan = this->game->GetSceneManager();
			sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);

			commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
				this->isGamePaused = true; markFinished();
			}));

			auto transitionInCommand = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
			drawBuffer->StackCommand(transitionInCommand);

			commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([sceMan, transitionInCommand, this](std::function<void()> markFinished) {
				if (!transitionInCommand->IsFinished()) return;
				sceMan->GoToNext(); markFinished();
			}));

			drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));

			drawBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
				this->isGamePaused = false;
				markFinished();
			}));
		}
	});

	map->SetAreaUpdateHandler("trigger_outro", [this](const sdlgf::Map::ObjectArea& area) {
		if (!this->isFinalBossDead) return;
		if (!player->IsWalking()) return;

		auto sceMan = this->game->GetSceneManager();
		auto app = sdlgf::Application::GetInstance();
		sceMan->InsertScene(sceMan->GetIndex() + 1,
			new OutroScene(this->game, app->GetScreenWidth(), app->GetScreenHeight())
		);
		isTransitioning = true;
		auto transitionInCommand = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
		drawBuffer->PushCommand(transitionInCommand);
		commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, transitionInCommand, sceMan](std::function<void(void)> markFinished) {
			if (!transitionInCommand->IsFinished()) {
				return;
			}
			this->isGamePaused = true;
			auto audio = sdlgf::AudioManager::GetInstance();
			audio->StopAll();
			sceMan->GoToNext();
			markFinished();
		}));
		drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
	});

	map->SetAreaUpdateHandler("trigger_spec_item", [this](const sdlgf::Map::ObjectArea& area) {
		if (!this->hasGottenUselessItem) {
			player->GetInventoryItems().AddItem(11, 1);
			this->hasGottenUselessItem = true;
		}
	});

	auto audio = sdlgf::AudioManager::GetInstance();
	audio->Load("hack_fail", "assets/audio/access_denied.ogg");
	audio->Load("hack_success", "assets/audio/access_granted.ogg");

	gateTexture = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/gate.png");
	gateSprite = std::make_shared<sdlgf::StaticSprite>(gateTexture);
	gateSprite->SetPosition(46 * 16, -15 * 16);

	player->SetBaseSurface("default");

	transformManager->RebuildHierarchy();
	this->GiveTestItems();
	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
}

void Demo::BossWorldScene::OnTerminalHacked(int terminalID) {
	if (isBossDoorUnlocked) return;

	auto audio = sdlgf::AudioManager::GetInstance();

	std::vector<std::string> successMsgs = {
		"Node override successful...",
		"Firewall breached. Proceeding...",
		"Data stream aligned.",
		"Connection established. Keep going.",
		"System bypass at " + std::to_string((currentHackStep + 1) * 25) + "%"
	};
	std::vector<std::string> failMsgs = {
		"Sequence mismatch. Resetting...",
		"Protocol error. Connection dropped.",
		"Security alert. Locks reset.",
		"Corruption detected. Rebooting sequence...",
		"Fatal exception: Wrong node."
	};

	if (terminalID == 99) {
		if (currentHackStep >= 4) {
			isBossDoorUnlocked = true;
			mainTerminal->SetHackedStatus(true);
			mainTerminal->ShowStatusMessage("Access granted. Core unlocked.", 3.0f);

			auto result = QuestManager::GetInstance()->NotifyEvent("TERMINAL_HACKED", "4", this->player.get());
			if (result.hasReward && this->popUpMessage) {
				this->popUpMessage->ShowMessage(L"(+) " + result.rewardMessage, 5.0f);
			}

			audio->Play("hack_success");
			if (bossGateCollider) {
				colliderManager->Remove(bossGateCollider);
				bossGateCollider.reset();
			}
		}
		else {
			int remaining = 4 - currentHackStep;
			std::vector<std::string> lockedMsgs = {
				"Access denied. " + std::to_string(remaining) + " locks active.",
				"Sys.err: " + std::to_string(remaining) + " nodes offline.",
				"Core locked. Requires " + std::to_string(remaining) + " more overrides.",
				"WARNING: incomplete sequence (" + std::to_string(remaining) + " left)"
			};
			mainTerminal->ShowStatusMessage(lockedMsgs[rand() % lockedMsgs.size()], 3.0f);
			audio->Play("hack_fail");
		}
		return;
	}

	if (terminalID == currentHackStep + 1) {
		hackMachines[currentHackStep]->SetHackedStatus(true);
		std::string msg = successMsgs[rand() % successMsgs.size()];
		hackMachines[currentHackStep]->ShowStatusMessage(msg, 3.0f);
		currentHackStep++;
		audio->Play("hack_success");
		auto result = QuestManager::GetInstance()->NotifyEvent("TERMINAL_HACKED", std::to_string(currentHackStep), this->player.get());
		if (result.hasReward && this->popUpMessage) {
			this->popUpMessage->ShowMessage(L"(+) " + result.rewardMessage, 5.0f);
		}
	}
	else {
		currentHackStep = 0;
		for (auto& m : hackMachines) {
			m->SetHackedStatus(false);
		}
		std::string failMsg = failMsgs[rand() % failMsgs.size()];
		for (auto& m : hackMachines) {
			if (m->GetColorID() == terminalID) {
				m->ShowStatusMessage(failMsg, 3.0f);
			}
		}
		audio->Play("hack_fail");
		QuestManager::GetInstance()->NotifyEvent("TERMINAL_HACKED", "0", this->player.get());
	}
}

void Demo::BossWorldScene::OnUpdate(unsigned long long deltaTime)
{
	if (keyeproNPC) {
		keyeproNPC->Update(deltaTime);
		if (!currentConversation && keyeproNPC->CanInteract() && sdlgf::InputManager::GetInstance()->KeyPress(SettingsManager::GetInstance()->GetKeybind("INTERACT"))) {
			StartKeyeproConversation();
		}
	}

	if (rustyChest && !rustyChest->GetIsOpened()) {
		rustyChest->Update(deltaTime);
		if (!currentConversation && rustyChest->CanInteract() && sdlgf::InputManager::GetInstance()->KeyPress(SettingsManager::GetInstance()->GetKeybind("INTERACT"))) {
			auto [sw, sh] = camera.GetScreenResolution();
			currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);

			auto dialogBuilder = std::make_shared<NPC>(transformManager, 0, 0, NPCConfig{});

			if (player->GetInventoryItems().HasItem(10)) {
				dialogBuilder->AddLine(Tr(L"Rusty Chest"), Tr(L"Wait, is that the key? NOOO! YOU ROB ME!!!"));
				dialogBuilder->AddLine(Tr(L"Rusty Chest"), Tr(L"You found: ") + ItemData::GetInstance()->GetItemBlueprint(6)->GetName() + L", " + ItemData::GetInstance()->GetItemBlueprint(7)->GetName() + L", " + ItemData::GetInstance()->GetItemBlueprint(8)->GetName() + Tr(L", and a Data Extractor gear!"));
				player->GetInventoryItems().ConsumeItem(10);
				player->GetInventoryItems().AddItem(6, 1);
				player->GetInventoryItems().AddItem(7, 1);
				player->GetInventoryItems().AddItem(8, 1);
				player->AddGear(2); // Data Extractor
				rustyChest->Open();
			}
			else {
				dialogBuilder->AddLine(Tr(L"Rusty Chest"), Tr(L"Don't touch me. You ain't got the key!"));
			}

			for (auto& line : dialogBuilder->GetDialogueLines()) {
				currentConversation->AddLine(line);
			}
		}
	}

	if (!isGamePaused) {
		for (auto& m : hackMachines) m->Update(deltaTime);
		mainTerminal->Update(deltaTime);
	}
}

void Demo::BossWorldScene::OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime)
{
	if (!isBossDoorUnlocked) {
		gateSprite->Begin();
		gateSprite->Draw(camera, deltaTime);
		gateSprite->End();
	}

	for (auto& m : hackMachines) {
		AddDepthNode(depthNodes, m->GetWorldY(), [&, m, deltaTime]() { m->Draw(camera, deltaTime); });
	}
	if (mainTerminal) AddDepthNode(depthNodes, mainTerminal->GetWorldY(), [&, deltaTime]() { mainTerminal->Draw(camera, deltaTime); });
	if (keyeproNPC) AddDepthNode(depthNodes, keyeproNPC->GetWorldY(), [&, deltaTime]() { keyeproNPC->Draw(camera, deltaTime); });
	if (rustyChest) AddDepthNode(depthNodes, rustyChest->GetWorldY(), [&, deltaTime]() { rustyChest->Draw(camera, deltaTime); });
}

void Demo::BossWorldScene::OnDrawUI(unsigned long long deltaTime)
{
	if (rustyChest) rustyChest->DrawUI(&this->uiCamera, deltaTime);
	for (auto& m : hackMachines) m->DrawUI(&this->uiCamera, deltaTime);
	mainTerminal->DrawUI(&this->uiCamera, deltaTime);
	if (keyeproNPC && keyeproNPC->GetPhase() != Demo::KeyeproNPC::Phase::Defeated) keyeproNPC->DrawUI(&this->uiCamera, deltaTime);
}

std::string Demo::BossWorldScene::GetSaveID() const {
	return "BossWorldScene";
}

void Demo::BossWorldScene::StartKeyeproConversation()
{
	auto [sw, sh] = camera.GetScreenResolution();
	currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
	for (auto& line : keyeproNPC->GetDialogueLines()) {
		currentConversation->AddLine(line);
	}

	if (keyeproNPC->GetPhase() == KeyeproNPC::Phase::Waiting) {
		onConversationEnd = [this]() { StartKeyeproBattle(); };
	}
}

void Demo::BossWorldScene::StartKeyeproBattle()
{
	if (isTransitioning || isFinalBossDead) return;
	isTransitioning = true;

	std::map<std::string, int> forcedEnemyMap = { {"KeyeproEnemy", 100} };

	auto demoGame = dynamic_cast<Demo::Game*>(this->game);
	auto app = sdlgf::Application::GetInstance();
	auto battleScene = new CustomBattleScene(demoGame, player, app->GetScreenWidth(), app->GetScreenHeight(), forcedEnemyMap);

	battleScene->SetCustomBGM("battle_boss");
	battleScene->SetOnVictoryCallback([this]() {
		this->isFinalBossDead = true;
		if (keyeproNPC) keyeproNPC->SetPhase(KeyeproNPC::Phase::Defeated);
	});
	battleScene->SetCustomBackgroundDraw([this](sdlgf::GraphicsDevice* gd, unsigned long long delta) { DrawBackground(gd, delta); });

	auto sceMan = this->game->GetSceneManager();
	sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);

	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
		this->isGamePaused = true; markFinished();
	}));

	auto transitionInCommand = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
	drawBuffer->StackCommand(transitionInCommand);

	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([sceMan, transitionInCommand, this](std::function<void()> markFinished) {
		if (!transitionInCommand->IsFinished()) return;
		sceMan->GoToNext(); markFinished();
	}));

	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));

	drawBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
		this->isGamePaused = false;
		this->isTransitioning = false;
		markFinished();
	}));
}

void Demo::BossWorldScene::OnGenerateSaveData(nlohmann::json& outData) {
	outData["currentIslandID"] = currentIslandID;
	outData["puzzle"] = {
		{"currentHackStep", currentHackStep},
		{"isBossDoorUnlocked", isBossDoorUnlocked},
		{"hasGottenUselessItem", hasGottenUselessItem},
		{"isFinalBossDead", isFinalBossDead},
		{"isChestOpened", rustyChest ? rustyChest->GetIsOpened() : false}
	};

	if (keyeproNPC) outData["keyeproNPC"] = { {"phase", static_cast<int>(keyeproNPC->GetPhase())} };
}

void Demo::BossWorldScene::OnRestoreSaveData(const nlohmann::json& inData) {
	SetIsland(inData.value("currentIslandID", 1));

	if (inData.contains("puzzle")) {
		currentHackStep = inData["puzzle"]["currentHackStep"];
		isBossDoorUnlocked = inData["puzzle"]["isBossDoorUnlocked"];
		hasGottenUselessItem = inData["puzzle"]["hasGottenUselessItem"];
		isFinalBossDead = inData.value("puzzle", nlohmann::json::object()).value("isFinalBossDead", false);
		if (rustyChest) rustyChest->SetOpened(inData.value("puzzle", nlohmann::json::object()).value("isChestOpened", false));
	}

	QuestManager::GetInstance()->NotifyEvent("TERMINAL_HACKED", std::to_string(currentHackStep), player.get());
	if (isBossDoorUnlocked) {
		mainTerminal->SetHackedStatus(true);
		if (bossGateCollider) {
			colliderManager->Remove(bossGateCollider);
			bossGateCollider.reset();
		}
	}

	if (inData.contains("keyeproNPC") && keyeproNPC) {
		keyeproNPC->SetPhase(static_cast<KeyeproNPC::Phase>(inData["keyeproNPC"].value("phase", 0)));
	}

	for (int i = 0; i < currentHackStep; ++i) {
		if (i < static_cast<int>(hackMachines.size())) {
			hackMachines[i]->SetHackedStatus(true);
		}
	}
}

void Demo::BossWorldScene::DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// One backdrop per island, drawn from layered pixel-art textures like Thread Alley and the AI Hub. The world phase (and the
	// battle that reuses this) renders into the fixed 960x720 virtual texture, so the matrix is "origin at the screen centre"
	// (the UI camera is window-sized and must not be used here). Every layer sits on one 3x pixel grid (art 320x240).
	const float sw = static_cast<float>(game->GetVirtualWidth());
	const float sh = static_cast<float>(game->GetVirtualHeight());
	const auto pos = camera.GetPosition();
	const sdlgf::Mat4 ui = sdlgf::Mat4::Translation(sw * 0.5f, sh * 0.5f, 0.f);
	bgTime += static_cast<float>(deltaTime) * 0.001f;
	const float t = bgTime;
	const auto snap = [](float v) { return std::floor(v / 3.f) * 3.f; };
	const auto quad = [&](const std::shared_ptr<sdlgf::Texture>& tx, float x, float y, float w, float h, sdlgf::Color c = 0xFFFFFFFF,
		float v0 = 0.f, float v1 = 1.f) {
		if (tx) gd->DrawTexturedQuad(tx.get(), ui, x, y, w, h, 0.f, v0, 1.f, v1, c);
	};
	const auto fade = [](float mix) { return static_cast<uint32_t>(std::clamp(mix, 0.f, 1.f) * 255.f) << 24 | 0x00FFFFFF; };
	const auto wrap = [&](float v, float period) { v = snap(std::fmod(v, period)); return v > 0.f ? v - period : v; };
	// a screen-sized texture repeated on both axes; returns the snapped offset of the first copy (for things riding on it)
	const auto tile = [&](const std::shared_ptr<sdlgf::Texture>& tx, float ox, float oy) {
		const float x0 = wrap(ox, sw), y0 = wrap(oy, sh);
		for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) quad(tx, x0 + sw * i - sw * 0.5f, y0 + sh * j - sh * 0.5f, sw, sh);
		return std::pair<float, float>(x0, y0);
	};
	// a 320 art px wide strip repeated along x, resting on the bottom edge (or at y)
	const auto strip = [&](const std::shared_ptr<sdlgf::Texture>& tx, float ox, float y, float h, sdlgf::Color c = 0xFFFFFFFF) {
		const float x0 = wrap(ox, sw);
		for (int i = 0; i < 3; ++i) quad(tx, x0 + sw * i - sw * 0.5f, y - sh * 0.5f, sw, h, c);
	};
	const auto hash = [](unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16; return v; };

	const int island = (currentIslandID >= 1 && currentIslandID <= 4) ? currentIslandID : 1;
	quad(bg.sky[island - 1], -sw * 0.5f, -sh * 0.5f, sw, sh);

	switch (island) {
	case 1: {	// the heap: stacks of memory blocks, some leaking, under three depths of falling code
		tile(bg.rainFar, -pos.x * 0.03f, t * 42.f - pos.y * 0.02f);
		const float hh = 128.f * 3.f, hy = sh - hh, mix = 0.5f + 0.5f * std::sin(t * 0.9f);
		strip(bg.heapA, -pos.x * 0.06f, hy, hh); strip(bg.heapB, -pos.x * 0.06f, hy, hh, fade(mix));
		tile(bg.rainMid, -pos.x * 0.05f, t * 96.f - pos.y * 0.03f);
		tile(bg.rainNear, -pos.x * 0.09f, t * 174.f - pos.y * 0.05f);
		break;
	}
	case 2: {	// the stream: three signal lanes sliding past, antenna masts in front
		static const struct { float y, speed, par; } LANE[3] = { { 0.10f, 66.f, 0.05f }, { 0.30f, -90.f, 0.07f }, { 0.50f, 42.f, 0.04f } };
		for (int k = 0; k < 3; ++k) {
			const float y = snap(sh * LANE[k].y + std::sin(t * 0.5f + k * 2.1f) * 9.f);
			strip(bg.lane[k], t * LANE[k].speed - pos.x * LANE[k].par, y, 56.f * 3.f);
		}
		const float th = 120.f * 3.f, ty = sh - th;
		const bool blink = std::sin(t * 1.3f) > 0.f;
		strip(blink ? bg.towersA : bg.towersB, -pos.x * 0.05f, ty, th);
		break;
	}
	case 3: {	// the bus: a circuit board with packets running along the traces, chip towers rising from it
		const auto [x0, y0] = tile(bg.board, -pos.x * 0.10f, -pos.y * 0.10f);
		static const sdlgf::Color HEAD[3] = { 0xFFF4D29C, 0xFFF9A31B, 0xFFFA6A0A };
		gd->SetAlphaBlending(true);
		int ti = 0;
		for (const auto& tr : BossBg::TRACES) {
			float len[BossBg::TRACE_POINTS]; float total = 0.f; len[0] = 0.f;
			for (int k = 1; k < BossBg::TRACE_POINTS; ++k) {
				total += std::hypot(tr.p[k][0] - tr.p[k - 1][0], tr.p[k][1] - tr.p[k - 1][1]); len[k] = total;
			}
			const float speed = 0.16f + 0.05f * static_cast<float>(ti % 4);
			const float phase = static_cast<float>(hash(static_cast<unsigned>(ti) * 977u) % 1000u) / 1000.f;
			for (int tail = 0; tail < 3; ++tail) {
				const float u = std::fmod(t * speed + phase - tail * 0.035f + 4.f, 1.f) * total;
				int seg = 1; while (seg < BossBg::TRACE_POINTS - 1 && len[seg] < u) ++seg;
				const float f = (len[seg] > len[seg - 1]) ? (u - len[seg - 1]) / (len[seg] - len[seg - 1]) : 0.f;
				const float ax = tr.p[seg - 1][0] + (tr.p[seg][0] - tr.p[seg - 1][0]) * f;
				const float ay = tr.p[seg - 1][1] + (tr.p[seg][1] - tr.p[seg - 1][1]) * f;
				const sdlgf::Color col = (HEAD[tail] & 0x00FFFFFF) | ((tail == 0 ? 255u : (tail == 1 ? 170u : 90u)) << 24);
				for (int i = 0; i < 2; ++i) for (int j = 0; j < 2; ++j) {
					const float sx = snap(x0 + sw * i + ax * 3.f), sy = snap(y0 + sh * j + ay * 3.f);
					if (sx < -6.f || sx > sw || sy < -6.f || sy > sh) continue;
					gd->DrawRectangle(sx - 3.f, sy - 3.f, 6.f, 6.f, col, true);
				}
			}
			++ti;
		}
		gd->SetAlphaBlending(false);
		const float ch = 136.f * 3.f, cy = sh - ch;
		strip(std::sin(t * 1.6f) > 0.f ? bg.chipsA : bg.chipsB, -pos.x * 0.05f, cy, ch);
		break;
	}
	case 4: {	// the corruption: a dead sun that glitches now and then, and shards drifting up through the red
		tile(bg.shards[0], -pos.x * 0.03f + t * 3.f, -pos.y * 0.03f - t * 6.f);
		{
			const float cs = 128.f * 3.f;
			const float cx = snap(sw * 0.60f - pos.x * 0.01f), cy = snap(sh * 0.40f + std::sin(t * 0.3f) * 6.f);
			const float cycle = std::fmod(t, 3.7f);
			const bool glitch = cycle < 0.18f;
			const unsigned ev = static_cast<unsigned>(t / 3.7f);
			constexpr int BANDS = 16;
			for (int k = 0; k < BANDS; ++k) {
				float off = 0.f;
				if (glitch) { const unsigned hv = hash(ev * 31u + static_cast<unsigned>(k)); if (hv % 3u == 0u) off = (static_cast<float>(hv / 3u % 5u) - 2.f) * 9.f; }
				quad(bg.core, cx + off - sw * 0.5f, cy + k * (cs / BANDS) - sh * 0.5f, cs, cs / BANDS, 0xFFFFFFFF, static_cast<float>(k) / BANDS, static_cast<float>(k + 1) / BANDS);
			}
			if (glitch) {	// two tears across the whole screen, one cyan and one magenta
				gd->SetAlphaBlending(true);
				const float y1 = snap(static_cast<float>(hash(ev * 7u + 1u) % 600u)), y2 = snap(static_cast<float>(hash(ev * 7u + 2u) % 600u));
				gd->DrawRectangle(0.f, y1, sw, 6.f, 0xB020D6C7, true);
				gd->DrawRectangle(0.f, y2, sw, 9.f, 0xB0BC4A9B, true);
				gd->SetAlphaBlending(false);
			}
		}
		tile(bg.shards[1], -pos.x * 0.07f - t * 5.f, -pos.y * 0.07f - t * 12.f);
		tile(bg.shards[2], -pos.x * 0.14f + t * 8.f, -pos.y * 0.14f - t * 22.f);
		break;
	}
	}
}

void Demo::BossWorldScene::GiveTestItems()
{
}
