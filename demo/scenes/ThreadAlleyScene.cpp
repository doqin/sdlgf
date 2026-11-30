#include "pch.h"
#include "SettingsManager.h"
#include "ThreadAlleyScene.h"
#include "RandomEncounter.h"
#include "LocalizationManager.h"
#include "CardShop.h"
#include "ItemShop.h"
#include <cmath>
#include <cstdio>
#include "MainMenu.h"
#include "SaveGameState.h"
#include "TransitionCommand.h"
#include "ScreenTransition.h"
#include "PopupManager.h"
#include "EncounterGenerator.h"
#include "EnemyFactory.h"
#include "QuestManager.h"
#include "MapBattleScene.h"
#include "CustomBattleScene.h"
#include "SketchyGuyGlobalData.h"
#include "CacheBasement.h"
#include "CardCatalog.h"
#include "Debug.h"
#include "imgui.h"
#include "backends/imgui_impl_sdlrenderer3.h"

void Demo::ThreadAlleyScene::OnInit()
{
	InitCore(-544.5f, 128.5f, L"./assets/ThreadAlley.tmx");
	{
		auto& assets = game->GetGraphicsDevice()->GetAssets();
		bgSky = assets.GetTexture(L"assets/tabg_sky.png");
		bgCityA = assets.GetTexture(L"assets/tabg_city_a.png");
		bgCityB = assets.GetTexture(L"assets/tabg_city_b.png");
		bgPylonA = assets.GetTexture(L"assets/tabg_pylon_a.png");
		bgPylonB = assets.GetTexture(L"assets/tabg_pylon_b.png");
	}
	SetChapterTitle(Tr(L"CHAPTER II: THREAD ALLEY"), Tr(L"< Data Transit Zone >"));

	RegisterPortalLayer("trigger_p");
	RegisterPortalLayer("trigger_tutorial");
	map->SetAreaUpdateHandler("trigger_p", [this](const sdlgf::Map::ObjectArea& area) {
		// The way on now runs through the AI Hub (its Context Gate leads to the boss world)
		CreatePortalTransition("AIHubScene", 1208.f, 2440.f, "bgm_aihub", 0.3f);
	});
	map->SetAreaUpdateHandler("trigger_tutorial", [this](const sdlgf::Map::ObjectArea& area) {
		CreatePortalTransition("TutorialWorldScene", 840.f, -1144.f, "bgm_tutorial", 0.5f);
	});
	// The portal at the south end of the Cache Basement vault. It is left off the minimap on purpose
	// (not registered with RegisterPortalLayer): the secret world should stay a discovery.
	map->SetAreaUpdateHandler("trigger_secret", [this](const sdlgf::Map::ObjectArea& area) {
		CreatePortalTransition("SecretPuzzleScene", -84 * 16, -39 * 16, "bgm_secret", 0.3f);
	});

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, -606, -548));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Card, ShopTier::HYBRID, [](Game* g, Player* p, int w, int h) { return new CardShop(g, p, w, h, ShopTier::HYBRID, ShopLocation::ThreadAlley); } }
	);
	shopPoints.back()->SetVisible(true);

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, -449, -1293));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Item, ShopTier::HYBRID, [](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::HYBRID, ShopLocation::ThreadAlley); } }
	);
	shopPoints.back()->SetVisible(true);

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, 35, -1413));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Card, ShopTier::BASIC, [](Game* g, Player* p, int w, int h) { return new CardShop(g, p, w, h, ShopTier::BASIC, ShopLocation::ThreadAlley); } }
	);
	shopPoints.back()->SetVisible(true);

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, 400, -594));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Item, ShopTier::BASIC, [](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::BASIC, ShopLocation::ThreadAlley); } }
	);
	shopPoints.back()->SetVisible(true);

	NPCConfig hkhangConfig = { L"assets/hkhang-Sheet.png", 32, 32, 2, 3, 24.f, 8.f, 12.f };

	auto hKhang = std::make_shared<NPC>(transformManager, -580.f, 100.f, hkhangConfig);
	hKhang->AttachQuestMarker("Quest_ThreadAlley_Start", Demo::QuestMarkerRole::Giver);
	hKhang->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	hKhang->RegisterVoice(L"Huu Khang", "bleep12");
	hKhang->SetInteractLogic([](NPC* self) -> std::function<void()> {
		auto qState = QuestManager::GetInstance()->GetQuestState("Quest_ThreadAlley_Start");
		if (qState == Demo::QuestState::Locked) {
			self->AddLine(Tr(L"Huu Khang"), Tr(L"Hey, keep your firewall up if you're heading down Thread Alley."));
			self->AddLine(Tr(L"Huu Khang"), Tr(L"I wrote the routing logic for this sector. It was supposed to be a clean shortcut\nfor background processes, but lately... things go in and don't come out."));
			self->AddLine(Tr(L"Player"), Tr(L"Malware?"));
			self->AddLine(Tr(L"Huu Khang"), Tr(L"Worse. The sneaky kind. It mimics friendly data to bypass the very antivirus protocols\nI implemented."));
			self->AddLine(Tr(L"Huu Khang"), Tr(L"My admin privileges are locked out until the zone is cleared. If you're heading that way,\nmaybe you can flush the corruption out for me?"));
			return []() {
				std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
					{ Tr(L"Yes(Y)"), []() { QuestManager::GetInstance()->AcceptQuest("Quest_ThreadAlley_Start"); } },
					{ Tr(L"No(N)"), []() {} }
				};
				PopupManager::GetInstance()->Show("stepped_blue", Tr(L"New Quest"), Tr(L"Investigate Thread Alley?"), buttons);
			};
		}
		else if (qState == Demo::QuestState::Active) {
			self->AddLine(Tr(L"Huu Khang"), Tr(L"Watch your back in there. Malware down here doesn't always look like a monster..."));
			self->AddLine(Tr(L"Huu Khang"), Tr(L"Sometimes it uses the exact same asset ID as a friend in need. Trust no one's metadata."));
		}
		else {
			self->AddLine(Tr(L"Huu Khang"), Tr(L"You actually deleted it? And your registry is still intact?"));
			self->AddLine(Tr(L"Huu Khang"), Tr(L"Not bad! My admin dashboard just lit back up. Thread Alley is finally safe to route\ndata through again. I owe you a code review sometime."));
		}
		return nullptr;
	});
	mapNPCs.push_back(hKhang);

	{
		char codeBuf[8];
		std::snprintf(codeBuf, sizeof(codeBuf), "%04d", RNG::Range(0, 9999));
		authPassword = codeBuf;
	}

	authTerminal = std::make_shared<AuthTerminal>(transformManager, 1128.f, -280.f);
	authTerminal->Init(game, game->GetGraphicsDevice(), &camera, &this->uiCamera, player, colliderManager, font);
	authTerminal->SetPassword(sdlgf::Utils::Utf8ToWide(authPassword));
	authTerminal->SetVisible(true);
	authTerminal->SetOnSolved([this]() {
		authTerminalSolved = true;
		player->GetInventoryItems().AddItem(ITEM_AUTH_TOKEN, 1);
		QuestManager::GetInstance()->NotifyEvent("TROJAN_HAS_TOKEN", "", player.get());
		if (trojanNPC && trojanNPC->GetQuestMarker()) {
			trojanNPC->GetQuestMarker()->SetConditionMet(true);
		}
		auto [sw, sh] = camera.GetScreenResolution();
		currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
		currentConversation->AddLine({ .name = Tr(L"Terminal"), .content = Tr(L"ACCESS GRANTED.\nYou obtained the Authentication Token.") });
	});

	trojanNPC = std::make_shared<TrojanNPC>(transformManager, 224.f, -832.f);
	trojanNPC->AttachQuestMarker("Quest_ThreadAlley_Start", Demo::QuestMarkerRole::Receiver);
	trojanNPC->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);

	trojanNPC->AddFriendlyLine(Tr(L"???"), Tr(L"Oh thank the kernel, a live process!\nI was starting to think nobody came down this alley any more."));
	trojanNPC->AddFriendlyLine(Tr(L"???"), Tr(L"I'm a maintenance job. Was, anyway.\nMy session expired halfway through a patch and now the gate won't read me."));
	trojanNPC->AddFriendlyLine(Tr(L"???"), Tr(L"There's a terminal down at the bottom of the alley, over on the east side.\nIt still hands out authentication tokens. Four digits, old-style."));
	trojanNPC->AddFriendlyLine(Tr(L"???"), Tr(L"Bring one back to me and I'll be out of your way.\nYou'd be doing the whole sector a favour, honestly."));
	trojanNPC->AddFriendlyLine(Tr(L"Player"), Tr(L"...Alright. I'll see what I can find."));

	trojanNPC->AddWaitingLine(Tr(L"???"), Tr(L"Still looking for that token?\nTake your time. It's not like I'm going anywhere."));
	trojanNPC->AddWaitingLine(Tr(L"???"), Tr(L"Four digits. The terminal tells you which ones you got right.\nYou'll get there."));

	trojanNPC->AddRevealLine(Tr(L"???"), Tr(L"You actually brought it."));
	trojanNPC->AddRevealLine(Tr(L"???"), Tr(L"...Honestly? I didn't think that would work."));
	trojanNPC->AddRevealLine(Tr(L"Trojan"), Tr(L"Let me walk you through what just happened.\nThat token was never mine. It was yours."));
	trojanNPC->AddRevealLine(Tr(L"Trojan"), Tr(L"I didn't break a single lock. I didn't have to.\nI asked nicely, and you handed me the keys to your own system."));
	trojanNPC->AddRevealLine(Tr(L"Trojan"), Tr(L"That's all I am. A friendly face wrapped around something\nyou would never have let through the door."));
	trojanNPC->AddRevealLine(Tr(L"Player"), Tr(L"...No."));
	trojanNPC->AddRevealLine(Tr(L"Player"), Tr(L"You didn't trick me into anything.\nI'm taking it back - and I'm deleting you with it."));
	trojanNPC->AddRevealLine(Tr(L"Trojan"), Tr(L"Ha! Then stop talking and try."));

	sketchyGuy = std::make_shared<SketchyGuyNPC>(transformManager, 1024.f, -416.f);
	sketchyGuy->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);

	savePoints.push_back(std::make_shared<SavePoint>(transformManager, -488, -140));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 134, -1129));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 230, -392));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);

	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, -328, -537));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);
	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, -230, -1148));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);

	struct ChestDef {
		std::pair<float, float> pos;
		std::vector<ChestReward> rewards;
		bool randomPick = false;
	};
	const std::vector<ChestDef> chestDefs = {
		{{-474.f, -921.f}, { ChestReward::Item(2,1), ChestReward::Item(3,1) },                           true},
		{{1016.f, -246.f}, { ChestReward::Item(3,1), ChestReward::Card("CleaveCard") },                  true},
		{{ 624.f, -442.f}, { ChestReward::Item(4,1), ChestReward::Card("TwinStrikeCard") },              true},
		{{1096.f,  -90.f}, { ChestReward::Item(4,1), ChestReward::Item(5,1) },                           true},
		{{1152.f, -906.f}, { ChestReward::Item(3,1), ChestReward::Card("PoisonCard") },                  true},
		{{ 983.f, -841.f}, { ChestReward::Item(2,1), ChestReward::Item(3,1), ChestReward::Card("CleaveCard") }, true},
		{{ 992.f,-1060.f}, { ChestReward::Item(4,1), ChestReward::Card("VulnerableCard") },              true},
		{{ -69.f, -978.f}, { ChestReward::Item(5,1), ChestReward::Card("PoisonCard") },                  true},
		{{ 418.f,-1208.f}, { ChestReward::Item(3,1), ChestReward::Card("CleaveCard") },                  true},
	};
	for (auto& def : chestDefs) {
		treasureChests.push_back(std::make_shared<TreasureChestNPC>(
			transformManager, def.pos.first, def.pos.second,
			def.rewards, def.randomPick));
		treasureChests.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	}

	// The Cache Basement: a puzzle wing south of the lower hall. Everything below is appended after the
	// existing chests / save points, because their save slots are indexed by creation order.
	cacheBasement.SetShowText([this](const std::wstring& speaker, const std::vector<std::wstring>& lines) {
		auto [sw, sh] = camera.GetScreenResolution();
		currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
		for (const auto& line : lines) {
			currentConversation->AddLine({ .name = speaker, .content = line, .voiceClip = std::optional<std::string>("bleep20") });
		}
	});
	cacheBasement.SetNotify([this](const std::wstring& message) {
		if (popUpMessage) popUpMessage->ShowMessage(message, 4.0f);
	});
	cacheBasement.Init(game, game->GetGraphicsDevice(), &camera, &this->uiCamera, player, transformManager, colliderManager, font);

	savePoints.push_back(std::make_shared<SavePoint>(transformManager, CacheBasement::VAULT_SAVE_X, CacheBasement::VAULT_SAVE_Y));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, CacheBasement::VAULT_HEAL_X, CacheBasement::VAULT_HEAL_Y));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);

	treasureChests.push_back(std::make_shared<TreasureChestNPC>(transformManager, CacheBasement::VAULT_CHEST_A_X, CacheBasement::VAULT_CHEST_A_Y,
		std::vector<ChestReward>{ ChestReward::Item(5, 2), ChestReward::Item(4, 2), ChestReward::Card("TwinStrikeCard") }, false));
	treasureChests.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	treasureChests.push_back(std::make_shared<TreasureChestNPC>(transformManager, CacheBasement::VAULT_CHEST_B_X, CacheBasement::VAULT_CHEST_B_Y,
		std::vector<ChestReward>{ ChestReward::Card("PoisonCard"), ChestReward::Card("VulnerableCard"), ChestReward::Card("CleaveCard") }, true));
	treasureChests.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);

	auto bgDraw = [this](sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) {
		DrawNightBackground(gd, deltaTime);
	};

	auto spawnThreadAlley = [&](float x, float y, std::string id, std::vector<std::string> types, bool isRand, bool isGlobal) {
		std::string bgm = (id == "sec_miniboss_01") ? "bgm_boss" : "battle_loop";

		auto enemy = EnemyFactory::CreateMapEnemy(
			x, y, id, types, isRand, isGlobal, bgm, bgDraw,
			transformManager, game, colliderManager.get(), player
		);

		Demo::EventType generatedEvent = Demo::EventType::None;
		if (Demo::RNG::Range(1, 100) <= 38) {
			if (enemy->GetEncounterData().enemyTypes.size() >= 2) {
				generatedEvent = (Demo::RNG::Range(1, 100) <= 50) ? Demo::EventType::Gold : Demo::EventType::Energy;
			}
			else {
				generatedEvent = Demo::EventType::Gold;
			}
		}
		enemy->SetEventState(generatedEvent);

		enemy->SetOnEncounterTriggered([this](std::shared_ptr<MapEnemy> e) {
			if (this->isTransitioning) return;
			this->isTransitioning = true;

			auto transitionIn = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
			this->drawBuffer->PushCommand(transitionIn);

			this->commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, transitionIn, e](std::function<void(void)> markFinished) {
				if (!transitionIn->IsFinished()) return;

				auto app = sdlgf::Application::GetInstance();
				auto sceMan = this->game->GetSceneManager();
				auto battleScene = new MapBattleScene(this->game, this->player, app->GetScreenWidth(), app->GetScreenHeight(), e->GetEncounterData());

				battleScene->SetOnVictoryCallback([e]() {
					e->SetDefeatedState(true, 180.f);
				});

				sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);
				sceMan->GoToNext();

				this->isTransitioning = false;
				markFinished();
			}));

			this->drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
		});

		mapEnemies.push_back(enemy);
	};

	spawnThreadAlley(-735.f, -160.f, "th_intro_02", { "VampireBatEnemy" }, false, false);
	spawnThreadAlley(-210.f, -180.f, "th_intro_03", { "DemonEyeEnemy" }, false, false);
	spawnThreadAlley(-57.f, -219.f, "th_intro_04", { "KeyeEnemy", "KernelEnemy" }, true, false);
	spawnThreadAlley(-572.f, -316.f, "th_mid_01", { "VampireBatEnemy", "VampireBatEnemy" }, false, false);
	spawnThreadAlley(-330.f, -400.f, "th_mid_02", { "MimicEnemy" }, false, false);
	spawnThreadAlley(-18.f, -536.f, "th_mid_03", { "KernelEnemy", "VampireBatEnemy" }, true, false);
	spawnThreadAlley(-230.f, -550.f, "th_mid_04", { "DemonEyeEnemy", "DemonEyeEnemy" }, false, false);
	spawnThreadAlley(200.f, -560.f, "th_mid_05", {}, false, true);
	spawnThreadAlley(-610.f, -726.f, "th_dark_01", { "WarlockEnemy" }, false, false);
	spawnThreadAlley(925.f, -605.f, "th_dark_02", { "WarlockEnemy", "KernelEnemy" }, false, false);
	spawnThreadAlley(-370.f, -910.f, "th_dark_03", { "DemonEyeEnemy", "WarlockEnemy" }, true, false);
	spawnThreadAlley(580.f, -910.f, "th_dark_04", { "KernelEnemy", "VampireBatEnemy" }, false, false);
	spawnThreadAlley(920.f, -950.f, "th_dark_05", { "WarlockEnemy", "WarlockEnemy" }, false, false);
	spawnThreadAlley(-552.f, -1024.f, "th_dark_06", {}, false, true);
	spawnThreadAlley(-10.f, -1055.f, "th_deep_01", { "KeyeEnemy", "KernelEnemy" }, true, false);
	spawnThreadAlley(358.f, -1043.f, "th_deep_02", { "DemonEyeEnemy", "MimicEnemy" }, true, false);
	spawnThreadAlley(-480.f, -1110.f, "th_deep_03", { "VampireBatEnemy" }, false, false);
	spawnThreadAlley(-10.f, -1200.f, "th_deep_04", { "MimicEnemy" }, false, false);
	spawnThreadAlley(590.f, -1250.f, "th_deep_05", { "WarlockEnemy", "MimicEnemy" }, true, false);
	spawnThreadAlley(1150.f, -1280.f, "th_deep_06", { "KeyeEnemy", "DemonEyeEnemy", "KernelEnemy" }, true, false);
	spawnThreadAlley(-183.f, -1465.f, "th_end_01", { "WarlockEnemy", "DemonEyeEnemy" }, false, false);
	spawnThreadAlley(920.f, -1380.f, "th_end_02", {}, false, true);
	spawnThreadAlley(-700.f, -1430.f, "th_end_03", { "VampireBatEnemy", "VampireBatEnemy", "VampireBatEnemy" }, false, false);
	spawnThreadAlley(-410.f, -1500.f, "th_end_04", { "WarlockEnemy", "KernelEnemy", "DemonEyeEnemy" }, false, false);
	spawnThreadAlley(620.f, -165.f, "th_extra_01", { "KeyeEnemy" }, false, false);
	spawnThreadAlley(1024.f, -120.f, "th_extra_03", { "KernelEnemy" }, false, false);
	spawnThreadAlley(1135.f, -525.f, "th_extra_04", {}, false, true);

	player->SetBaseSurface("default");

	transformManager->RebuildHierarchy();
	this->GiveTestItems();
	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
}

void Demo::ThreadAlleyScene::OnUpdate(unsigned long long deltaTime)
{
	auto inpMan = sdlgf::InputManager::GetInstance();
	auto* settings = SettingsManager::GetInstance();

	// The auth terminal owns its own modal PasswordMenu. Pump it while the menu is
	// open, or while the player is free to open it (no dialogue / popup in the way).
	// IsSubsceneModalActive() reports the menu state back to WorldSceneBase::Update
	// so the shared world/input handling freezes while it is up.
	bool terminalMenuOpen = authTerminal && authTerminal->IsMenuOpen();
	if (authTerminal && (terminalMenuOpen
		|| (!currentConversation && !PopupManager::GetInstance()->IsActive()))) {
		authTerminal->Update(deltaTime);
	}
	terminalMenuOpen = authTerminal && authTerminal->IsMenuOpen();

	// Cache Basement puzzles. Same input gate as the NPC interactions below.
	cacheBasement.Update(deltaTime, !currentConversation && !terminalMenuOpen && !isTransitioning
		&& !fullMapOpen && !travelMapOpen
		&& !PopupManager::GetInstance()->IsActive()
		&& !(inventoryMenu && inventoryMenu->IsOpen())
		&& game->GetSceneManager()->GetCurrentScene() == this);

	if (trojanNPC) {
		trojanNPC->Update(deltaTime);
		if (!currentConversation && !terminalMenuOpen && trojanNPC->CanInteract()
			&& inpMan->KeyPress(settings->GetKeybind("INTERACT"))) {
			StartTrojanConversation();
		}
	}

	if (sketchyGuy) {
		sketchyGuy->Update(deltaTime);
		if (!currentConversation && !terminalMenuOpen
			&& !PopupManager::GetInstance()->IsActive()
			&& !(inventoryMenu && inventoryMenu->IsOpen())
			&& game->GetSceneManager()->GetCurrentScene() == this
			&& sketchyGuy->CanInteract()
			&& inpMan->KeyPress(settings->GetKeybind("INTERACT"))) {
			StartSketchyGuyInteraction();
		}
	}
}

void Demo::ThreadAlleyScene::OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime)
{
	if (authTerminal) AddDepthNode(depthNodes, authTerminal->GetWorldY(), [&, deltaTime]() { authTerminal->Draw(camera, deltaTime); });
	if (trojanNPC) AddDepthNode(depthNodes, trojanNPC->GetWorldY(), [&, deltaTime]() { trojanNPC->Draw(camera, deltaTime); });
	if (sketchyGuy) AddDepthNode(depthNodes, sketchyGuy->GetWorldY(), [&, deltaTime]() { sketchyGuy->Draw(camera, deltaTime); });
	cacheBasement.Collect([&](float y, std::function<void()> draw) { AddDepthNode(depthNodes, y, std::move(draw)); }, camera, deltaTime);
}

void Demo::ThreadAlleyScene::OnDrawUI(unsigned long long deltaTime)
{
	if (trojanNPC && trojanNPC->GetPhase() != Demo::TrojanNPC::Phase::Defeated) trojanNPC->DrawUI(&this->uiCamera, deltaTime);
	if (sketchyGuy) sketchyGuy->DrawUI(&this->uiCamera, deltaTime);
	if (authTerminal) authTerminal->DrawUI(&this->uiCamera, deltaTime);
	cacheBasement.DrawUI(&this->uiCamera, deltaTime);
}

std::string Demo::ThreadAlleyScene::GetSaveID() const
{
	return "ThreadAlleyScene";
}

void Demo::ThreadAlleyScene::OnGenerateSaveData(nlohmann::json& outData)
{
	outData["authTerminal"] = {
		{"password", authPassword},
		{"solved", authTerminalSolved}
	};
	if (trojanNPC) outData["trojanNPC"] = { {"phase", static_cast<int>(trojanNPC->GetPhase())} };
	cacheBasement.Save(outData);
}

void Demo::ThreadAlleyScene::OnRestoreSaveData(const nlohmann::json& inData)
{
	cacheBasement.Restore(inData);
	if (inData.contains("authTerminal")) {
		authPassword = inData["authTerminal"].value("password", authPassword);
		authTerminalSolved = inData["authTerminal"].value("solved", false);
		if (authTerminal) {
			authTerminal->SetPassword(sdlgf::Utils::Utf8ToWide(authPassword));
			authTerminal->SetSolved(authTerminalSolved);
		}
	}
	if (inData.contains("trojanNPC") && trojanNPC) {
		auto savedPhase = static_cast<TrojanNPC::Phase>(inData["trojanNPC"].value("phase", 0));
		trojanNPC->SetPhase(savedPhase);

		if (savedPhase == TrojanNPC::Phase::AwaitingToken) {
			if (player->GetInventoryItems().HasItem(ITEM_AUTH_TOKEN)) {
				QuestManager::GetInstance()->NotifyEvent("TROJAN_HAS_TOKEN", "", player.get());
				if (trojanNPC && trojanNPC->GetQuestMarker()) trojanNPC->GetQuestMarker()->SetConditionMet(true);
			}
			else {
				QuestManager::GetInstance()->NotifyEvent("TROJAN_TALKED", "", player.get());
			}
		}
		else if (savedPhase == TrojanNPC::Phase::Revealed) {
			QuestManager::GetInstance()->NotifyEvent("TROJAN_REVEALED", "", player.get());
		}
	}
}

void Demo::ThreadAlleyScene::GiveTestItems()
{
}

void Demo::ThreadAlleyScene::StartTrojanConversation()
{
	auto phase = trojanNPC->GetPhase();

	if (phase == TrojanNPC::Phase::AwaitingToken && player->GetInventoryItems().HasItem(ITEM_AUTH_TOKEN)) {
		player->GetInventoryItems().ConsumeItem(ITEM_AUTH_TOKEN);
		trojanNPC->SetPhase(TrojanNPC::Phase::Revealed);
		phase = TrojanNPC::Phase::Revealed;
	}

	auto [sw, sh] = camera.GetScreenResolution();
	currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
	for (auto& line : trojanNPC->GetDialogueLines()) {
		currentConversation->AddLine(line);
	}

	switch (phase) {
	case TrojanNPC::Phase::Friendly:
		onConversationEnd = [this]() {
			trojanNPC->SetPhase(TrojanNPC::Phase::AwaitingToken);
			};
		QuestManager::GetInstance()->NotifyEvent("TROJAN_TALKED", "", player.get());
		break;
	case TrojanNPC::Phase::AwaitingToken:
		onConversationEnd = [this]() { ShowTerminalDirectionHint(); };
		break;
	case TrojanNPC::Phase::Revealed:
		onConversationEnd = [this]() {
			StartTrojanBattle();
			QuestManager::GetInstance()->NotifyEvent("TROJAN_REVEALED", "", player.get());
			};
		break;
	default:
		onConversationEnd = nullptr;
		break;
	}
}


void Demo::ThreadAlleyScene::ShowTerminalDirectionHint()
{
	if (authTerminalSolved) return;
	std::vector<std::pair<std::wstring, std::function<void()>>> buttons = { { Tr(L"OK"), nullptr } };
	PopupManager::GetInstance()->ShowNarration("stepped_blue",
		Tr(L"Head down to the bottom-right corner of the alley to find the terminal that hands out auth tokens. It stands right next to the shady guy selling card packs."),
		buttons);
}

void Demo::ThreadAlleyScene::StartTrojanBattle()
{
	if (isTransitioning) return;
	isTransitioning = true;

	auto transitionIn = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
	drawBuffer->PushCommand(transitionIn);

	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, transitionIn](std::function<void(void)> markFinished) {
		if (!transitionIn->IsFinished()) return;

		auto app = sdlgf::Application::GetInstance();
		auto sceMan = game->GetSceneManager();
		auto battleScene = new CustomBattleScene(game, player, app->GetScreenWidth(), app->GetScreenHeight(),
			std::map<std::string, int>{ { "TrojanEnemy", 100 } });
		battleScene->SetCustomBGM("battle_boss");
		battleScene->SetCustomBackgroundDraw([this](sdlgf::GraphicsDevice* gd, unsigned long long dt) {
			DrawNightBackground(gd, dt);
		});
		battleScene->SetOnVictoryCallback([this]() {
			this->commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
				this->trojanNPC->SetPhase(TrojanNPC::Phase::Defeated);
				auto result = QuestManager::GetInstance()->NotifyEvent("TROJAN_DEFEATED", "", this->player.get());
				if (result.hasReward && this->popUpMessage) {
					this->popUpMessage->ShowMessage(L"(+) " + result.rewardMessage, 5.0f);
				}
				markFinished();
			}));
		});

		sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);
		sceMan->GoToNext();

		isTransitioning = false;
		markFinished();
	}));

	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
}

void Demo::ThreadAlleyScene::StartSketchyGuyInteraction()
{
	auto* npcData = SketchyGuyGlobalData::GetInstance();

	if (!npcData->HasMet()) {
		auto [sw, sh] = camera.GetScreenResolution();
		currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
		for (auto& line : sketchyGuy->GetDialogueLines()) {
			currentConversation->AddLine(line);
		}
		onConversationEnd = [this, npcData]() {
			npcData->SetMet(true);
			StartSketchyGuyInteraction();
		};
		return;
	}

	const int cost = npcData->PackCost();
	std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
		{ sketchyGuy->GetBuyConfirmLabel(cost), [this, cost]() {
			if (player->GetGold() < cost) {
				sdlgf::AudioManager::GetInstance()->Play("error", false, 0.3f);
				return;
			}
			player->AddGold(-cost);
			SketchyGuyGlobalData::GetInstance()->SetBoughtPack(true);

			auto pulled = CardCatalog::RollPack(5);
			for (auto& id : pulled) {
				player->AddCardToInventory(id);
			}
			sdlgf::AudioManager::GetInstance()->Play("shop_buy", false, 0.8f);

			ScreenTransition::Get().PlayQuick([this, pulled]() {
				auto app = sdlgf::Application::GetInstance();
				auto sceMan = game->GetSceneManager();
				auto* packScene = new PackOpeningScene(game, app->GetScreenWidth(), app->GetScreenHeight(), pulled);
				sceMan->InsertScene(sceMan->GetIndex() + 1, packScene);
				sceMan->GoToNext();
				});
		}},
		{ Tr(L"No(N)"), nullptr }
	};
	PopupManager::GetInstance()->Show("stepped_gold",
		sketchyGuy->GetBuyPromptTitle(), sketchyGuy->GetBuyPromptText(cost), buttons);
}

void Demo::ThreadAlleyScene::DrawNightBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// A dusk sky over a far data-centre city and a line of transmission pylons whose cables carry travelling data pulses.
	// The world phase renders into the fixed 960x720 virtual texture, so the matrix is just "origin at the screen centre"
	// (the UI camera is sized to the window and must not be used here). Every layer is drawn at 3x on one pixel grid.
	const float sw = static_cast<float>(game->GetVirtualWidth());
	const float sh = static_cast<float>(game->GetVirtualHeight());
	const auto pos = camera.GetPosition();
	const sdlgf::Mat4 ui = sdlgf::Mat4::Translation(sw * 0.5f, sh * 0.5f, 0.f);
	bgTime += static_cast<float>(deltaTime) * 0.001f;
	const auto snap = [](float v) { return std::floor(v / 3.f) * 3.f; };
	const auto quad = [&](sdlgf::Texture* t, float x, float y, float w, float h, sdlgf::Color c = 0xFFFFFFFF) {
		if (t) gd->DrawTexturedQuad(t, ui, x, y, w, h, 0.f, 0.f, 1.f, 1.f, c);
	};
	const auto fade = [](float mix) { return static_cast<uint32_t>(std::clamp(mix, 0.f, 1.f) * 255.f) << 24 | 0x00FFFFFF; };

	quad(bgSky.get(), -sw * 0.5f, -sh * 0.5f, sw, sh);

	// a 320 px (art) wide layer, tiled three times, scrolled by a fraction of the camera
	const auto layerOffset = [&](float parallax) {
		float off = snap(std::fmod(-pos.x * parallax, 960.f)); if (off > 0.f) off -= 960.f;
		return off - sw * 0.5f;
	};
	{	// city: windows swap and the roof beacons blink, cross-faded
		const float x = layerOffset(0.04f), h = 56.f * 3.f, y = sh * 0.5f - h;
		const float mix = 0.5f + 0.5f * std::sin(bgTime * 0.9f);
		for (int i = 0; i < 3; ++i) { quad(bgCityA.get(), x + 960.f * i, y, 960.f, h); quad(bgCityB.get(), x + 960.f * i, y, 960.f, h, fade(mix)); }
	}
	const float px = layerOffset(0.10f), pyH = 168.f * 3.f, pyY = sh * 0.5f - pyH;
	{	// pylons: beacons on/off
		const float mix = std::sin(bgTime * 2.2f) > 0.f ? 1.f : 0.f;
		for (int i = 0; i < 3; ++i) { quad(bgPylonA.get(), px + 960.f * i, pyY, 960.f, pyH); quad(bgPylonB.get(), px + 960.f * i, pyY, 960.f, pyH, fade(1.f - mix)); }
	}

	// data pulses: bright packets sliding along the three cables of every span (the cable curve is the one baked into the
	// texture: arms at y 34/50/66 + 4, sag 14/12/10, spans of 160 art px starting at tower + arm half length)
	{
		static const struct { float armY, half, sag, speed, dir; sdlgf::Color color; } CABLE[3] = {
			{ 34.f, 12.f, 14.f, 0.22f,  1.f, 0xFF6EF0FF },
			{ 50.f, 15.f, 12.f, 0.30f, -1.f, 0xFFFF6EC8 },
			{ 66.f, 15.f, 10.f, 0.17f,  1.f, 0xFFFFDC6E },
		};
		const float spanArt = 160.f;
		for (int c = 0; c < 3; ++c) {
			const auto& cb = CABLE[c];
			const float len = spanArt - 2.f * cb.half;
			for (int k = -1; k < 6; ++k) {                    // spans cover the 3 tiled textures, plus the one wrapping in from the left
				for (int n = 0; n < 2; ++n) {                   // up to two packets per span, not in every span
					const unsigned seed = static_cast<unsigned>(c * 131 + (k + 1) * 17 + n * 53);
					if ((seed * 2654435761u >> 7) % 3 == 0) continue;
					const float phase = static_cast<float>((seed * 40503u) % 1000) / 1000.f;
					float u = std::fmod(bgTime * cb.speed + phase, 1.f);
					if (cb.dir < 0.f) u = 1.f - u;
					for (int tail = 0; tail < 4; ++tail) {
						float ut = u - cb.dir * tail * 0.018f;
						if (ut < 0.f || ut > 1.f) continue;
						const float ax = 80.f + cb.half + ut * len + spanArt * k;
						const float ay = cb.armY + 4.f + cb.sag * 4.f * ut * (1.f - ut);
						const float a = tail == 0 ? 1.f : (0.55f - 0.15f * tail);
						sdlgf::Color col = (cb.color & 0x00FFFFFF) | (static_cast<uint32_t>(a * 255.f) << 24);
						const float sx = snap(px + ax * 3.f) + sw * 0.5f, sy = snap(pyY + ay * 3.f) + sh * 0.5f;
						if (sx < -8.f || sx > sw + 8.f) continue;
						gd->SetAlphaBlending(true);
						gd->DrawRectangle(sx, sy - 3.f, tail == 0 ? 6.f : 3.f, tail == 0 ? 6.f : 3.f, col, true);
						gd->SetAlphaBlending(false);
					}
				}
			}
		}
	}
}

void Demo::ThreadAlleyScene::DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	DrawNightBackground(gd, deltaTime);
}
