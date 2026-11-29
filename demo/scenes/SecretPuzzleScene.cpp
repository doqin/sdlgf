#include "pch.h"
#include "SettingsManager.h"
#include "SecretPuzzleScene.h"
#include "LocalizationManager.h"
#include "CustomBattleScene.h"
#include "RandomEncounter.h"
#include "MainMenu.h"
#include "SaveGameState.h"
#include "TransitionCommand.h"
#include "PopupManager.h"
#include "QuestManager.h"
#include "MapEnemy.h"
#include "EnemyFactory.h"
#include "EncounterGenerator.h"
#include "MapBattleScene.h"
#include "Debug.h"
#include "CardShop.h"
#include "ItemShop.h"
#include "imgui.h"
#include "backends/imgui_impl_sdlrenderer3.h"

void Demo::SecretPuzzleScene::OnInit()
{
	InitCore(-84 * 16, -39 * 16, L"./assets/SecretPuzzle.tmx");

	SetChapterTitle(Tr(L"ANOMALY DETECTED: THE ROOT"), Tr(L"< Encrypted Database >"));
	RegisterPortalLayer("trigger_p_back");
	RegisterPortalLayer("trigger_p_next_world");
	RegisterPortalLayer("trigger_p_next");
	map->SetAreaUpdateHandler("trigger_p_back", [this](const sdlgf::Map::ObjectArea& area) {
		// Back out through the Cache Basement vault: two tiles north of its portal, so it does not retrigger
		CreatePortalTransition("ThreadAlleyScene", 1032.f, 470.f, "bgm_arcade", 0.2f);
	});

	map->SetAreaUpdateHandler("trigger_p_next_world", [this](const sdlgf::Map::ObjectArea& area) {
		CreatePortalTransition("ThreadAlleyScene", -417.f, 144.f, "bgm_arcade", 0.2f);
	});

	map->SetAreaUpdateHandler("trigger_p_next", [this](const sdlgf::Map::ObjectArea& area) {
		player->SetLocalPosition(31 * 16, 36 * 16);
	});

	savePoints.push_back(std::make_shared<SavePoint>(transformManager, -42.0f * 16, 23.0f * 16));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 31.0f * 16, 47.0f * 16));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);
	savePoints.push_back(std::make_shared<SavePoint>(transformManager, 86.0f * 16, 58.0f * 16));
	savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
	savePoints.back()->SetVisible(true);

	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, -58.0f * 16, -26.0f * 16));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Card, ShopTier::HYBRID, [](Game* g, Player* p, int w, int h) { return new CardShop(g, p, w, h, ShopTier::HYBRID, ShopLocation::SecretPuzzle); } }
	);
	shopPoints.back()->SetVisible(true);
	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, -40.0f * 16, -13.0f * 16));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Item, ShopTier::HYBRID, [](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::HYBRID, ShopLocation::SecretPuzzle); } }
	);
	shopPoints.back()->SetVisible(true);

	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, -71.0f * 16, -28.0f * 16));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);
	healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, 1700.0f, 860.0f));
	healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	healingPoints.back()->SetVisible(true);

	auto addChest = [&](float tx, float ty, std::vector<ChestReward> rewards, bool randomPick = false) {
		auto c = std::make_shared<TreasureChestNPC>(transformManager, tx * 16, ty * 16, rewards, randomPick);
		c->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
		treasureChests.push_back(c);
	};
	addChest(-32, 26, { ChestReward::Item(0,1), ChestReward::Item(1,1), ChestReward::Card("PoisonCard") }, true);
	addChest(-11, -31, { ChestReward::Item(2,1), ChestReward::Item(3,1), ChestReward::Card("CleaveCard") }, true);
	addChest(80, 48, { ChestReward::Item(4,1), ChestReward::Item(5,1), ChestReward::Card("TwinStrikeCard") }, true);

	auto bgDraw = [this](sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) {
		DrawBackground(gd, deltaTime);
	};

	// The Root's puzzles: Simon + minefield seal gate 1, Tower of Hanoi seals gate 2.
	puzzles.SetShowText([this](const std::wstring& speaker, const std::vector<std::wstring>& lines) {
		auto [sw, sh] = camera.GetScreenResolution();
		currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
		for (const auto& line : lines) {
			currentConversation->AddLine({ .name = speaker, .content = line, .voiceClip = std::optional<std::string>("bleep20") });
		}
	});
	puzzles.SetNotify([this](const std::wstring& message) {
		if (popUpMessage) popUpMessage->ShowMessage(message, 4.0f);
	});
	puzzles.Init(game, game->GetGraphicsDevice(), &camera, &this->uiCamera, player, transformManager, colliderManager, font);
	mazeWalls = map->GetAreas("maze_walls");
	bgSky = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/secretbg_sky.png");
	bgHillFar = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/secretbg_hill_far.png");
	bgHillNear = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/secretbg_hill_near.png");
	bgClouds = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/secretbg_clouds.png");

	auto spawnSecret = [&](float x, float y, std::string id, std::vector<std::string> types, bool isRand, bool isGlobal) {
		std::string bgm = (id == "sec_miniboss_01") ? "bgm_boss" : "battle_loop";

		auto enemy = EnemyFactory::CreateMapEnemy(
			x, y, id, types, isRand, isGlobal, bgm, bgDraw,
			transformManager, game, colliderManager.get(), player
		);

		Demo::EventType generatedEvent = Demo::EventType::None;
		if (Demo::RNG::Range(1, 100) <= 45) {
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

	spawnSecret(-1140.f, -400.f, "sec_bat_01", { "VampireBatEnemy" }, false, false);
	spawnSecret(-632.f, -136.f, "sec_eye_01", { "DemonEyeEnemy" }, false, false);
	spawnSecret(-780.f, 470.f, "sec_rand_bat_eye_01", { "VampireBatEnemy", "DemonEyeEnemy" }, true, false);
	spawnSecret(-480.f, 450.f, "sec_rand_keye_bat_01", { "KeyeEnemy", "VampireBatEnemy" }, true, false);
	spawnSecret(-280.f, 392.f, "sec_duo_bat_01", { "VampireBatEnemy", "KernelEnemy" }, false, false);
	spawnSecret(-440.f, -80.f, "sec_mimic_trap_01", { "MimicEnemy" }, false, false);
	spawnSecret(-300.f, -450.f, "sec_rand_3types_01", { "DemonEyeEnemy", "KernelEnemy", "MimicEnemy" }, true, false);
	spawnSecret(-60.f, -460.f, "sec_bat_02", { "VampireBatEnemy" }, false, false);
	spawnSecret(90.f, -340.f, "sec_rand_eye_bat_01", { "DemonEyeEnemy", "VampireBatEnemy" }, true, false);
	spawnSecret(765.f, 680.f, "sec_keye_01", { "KernelEnemy" }, false, false);
	spawnSecret(880.f, 730.f, "sec_rand_bat_mimic_01", { "VampireBatEnemy", "MimicEnemy" }, true, false);
	spawnSecret(738.f, 839.f, "sec_duo_eye_01", { "DemonEyeEnemy", "DemonEyeEnemy" }, false, false);
	spawnSecret(1135.f, 930.f, "sec_rand_keye_mimic_01", { "KeyeEnemy", "MimicEnemy" }, true, false);
	spawnSecret(1195.f, 780.f, "sec_bat_03", { "VampireBatEnemy" }, false, false);
	spawnSecret(1350.f, 785.f, "sec_rand_eye_bat_02", { "DemonEyeEnemy", "VampireBatEnemy" }, true, false);

	player->SetBaseSurface("dirt");

	transformManager->RebuildHierarchy();
	this->GiveTestItems();
	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));

	NPCConfig daudauConfig = { L"assets/daudau-Sheet.png", 32, 32, 5, 12, 24.f, 8.f, 12.f };
	NPCConfig qemConfig = { L"assets/qem-sheet.png", 32, 32, 13, 10, 24.f, 8.f, 12.f };

	auto dauDau = std::make_shared<NPC>(transformManager, 1 * 16, -31.0f * 16, daudauConfig);
	dauDau->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	dauDau->RegisterVoice(L"Dau Dau", "bleep12");
	dauDau->SetInteractLogic([](NPC* self) -> std::function<void()> {
		self->AddLine(Tr(L"Dau Dau"), Tr(L"Watch out! This portal is a one-way trip to the invisible maze! Enter if you dare!"));
		return nullptr;
	});
	mapNPCs.push_back(dauDau);

	auto qem = std::make_shared<NPC>(transformManager, -80 * 16, -37 * 16, qemConfig);
	qem->AttachQuestMarker("SecretBoss_Pacman", Demo::QuestMarkerRole::Giver);
	qem->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	qem->RegisterVoice(L"Qem", "bleep12");
	qem->SetInteractLogic([](NPC* self) -> std::function<void()> {
		auto qState = QuestManager::GetInstance()->GetQuestState("SecretBoss_Pacman");
		if (qState == Demo::QuestState::Locked) {
			self->AddLine(Tr(L"Player"), Tr(L"Is there anything special around here?"));
			self->AddLine(Tr(L"Qem"), Tr(L"Nope~ Weird, right? The map’s called The Root, but it’s completely empty."));
			self->AddLine(Tr(L"Player"), Tr(L"Really?"));
			self->AddLine(Tr(L"Qem"), Tr(L"I don’t know a thing! Go check the end of the map and see for yourself."));
			return []() {
				std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
					{ Tr(L"Yes(Y)"), []() { QuestManager::GetInstance()->AcceptQuest("SecretBoss_Pacman"); } },
					{ Tr(L"No(N)"), []() {} }
				};
				PopupManager::GetInstance()->Show("stepped_blue", Tr(L"Hidden Secret"), Tr(L"Accept this explore challenge?"), buttons);
			};
		}
		else if (qState == Demo::QuestState::Active) {
			self->AddLine(Tr(L"Qem"), Tr(L"What? You haven't found the hidden surprise yet"));
		}
		else {
			self->AddLine(Tr(L"Player"), Tr(L"There was a Pacman-like boss near the teleport point."));
			self->AddLine(Tr(L"Qem"), Tr(L"Complete bullshit. Whoever designed that was dumb as hell."));
			self->AddLine(Tr(L"Player"), Tr(L"Wait, you knew about it all along?"));
			self->AddLine(Tr(L"Qem"), Tr(L"Obviously. Read the game files, bro."));
			self->AddLine(Tr(L"Player"), Tr(L"What does that even mean?"));
		}
		return nullptr;
	});
	mapNPCs.push_back(qem);

	cupidNPC = std::make_shared<CupidNPC>(transformManager, 1671.f, 792.f);
	cupidNPC->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	cupidNPC->AddLine(Tr(L"???"), Tr(L"Oh? A visitor, all the way out here?"));
	cupidNPC->AddLine(Tr(L"???"), Tr(L"Nobody finds this dead end unless they're looking for something they shouldn't."));
	cupidNPC->AddLine(Tr(L"Pacman"), Tr(L"Fine, fine. Pacman. Not that the name means much anymore -\nthis process got repurposed long before you wandered in."));
	cupidNPC->AddLine(Tr(L"Pacman"), Tr(L"I'm what's left guarding a rusty key to a precious treasure.\nYou must know what I'm talking about, right?"));
	cupidNPC->AddLine(Tr(L"Pacman"), Tr(L"So here's the deal: beat me, take the key.\nLose, and you get to enjoy the scenic route back to the start."));
	cupidNPC->AddLine(Tr(L"Player"), Tr(L"...I've come this far. Might as well."));
	cupidNPC->AddLine(Tr(L"Pacman"), Tr(L"That's the spirit. Don't say I didn't warn you."));
}

void Demo::SecretPuzzleScene::OnUpdate(unsigned long long deltaTime)
{
	puzzles.Update(deltaTime, !currentConversation && !isTransitioning && !isGamePaused
		&& !PopupManager::GetInstance()->IsActive()
		&& !(inventoryMenu && inventoryMenu->IsOpen())
		&& game->GetSceneManager()->GetCurrentScene() == this);
	if (cupidNPC) {
		cupidNPC->Update(deltaTime);
		if (!currentConversation && cupidNPC->CanInteract() && sdlgf::InputManager::GetInstance()->KeyPress(SettingsManager::GetInstance()->GetKeybind("INTERACT"))) {
			StartCupidConversation();
		}
	}
}

void Demo::SecretPuzzleScene::OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime)
{
	puzzles.Collect([&](float y, std::function<void()> draw) { AddDepthNode(depthNodes, y, std::move(draw)); }, camera, deltaTime);
	// The blinking maze walls must be painted over the map tiles (the background is drawn before them), but under actors.
	AddDepthNode(depthNodes, -90000.f, [this, deltaTime]() { DrawMazeWalls(game->GetGraphicsDevice(), deltaTime); });
	if (cupidNPC) AddDepthNode(depthNodes, cupidNPC->GetWorldY(), [&, deltaTime]() { cupidNPC->Draw(camera, deltaTime); });
}

void Demo::SecretPuzzleScene::OnDrawUI(unsigned long long deltaTime)
{
	puzzles.DrawUI(&this->uiCamera, deltaTime);
	if (cupidNPC && cupidNPC->GetPhase() != Demo::CupidNPC::Phase::Defeated) cupidNPC->DrawUI(&this->uiCamera, deltaTime);
}

std::string Demo::SecretPuzzleScene::GetSaveID() const
{
	return "SecretPuzzleScene";
}

void Demo::SecretPuzzleScene::StartCupidConversation()
{
	auto [sw, sh] = camera.GetScreenResolution();
	currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
	for (auto& line : cupidNPC->GetDialogueLines()) {
		currentConversation->AddLine(line);
	}

	if (cupidNPC->GetPhase() == CupidNPC::Phase::Waiting) {
		onConversationEnd = [this]() { StartCupidBattle(); };
	}
}

void Demo::SecretPuzzleScene::StartCupidBattle()
{
	if (isTransitioning || isBossDead) return;
	isTransitioning = true;

	std::map<std::string, int> forcedEnemyMap = { {"CupidEnemy", 100} };

	auto demoGame = dynamic_cast<Demo::Game*>(this->game);
	auto app = sdlgf::Application::GetInstance();
	auto battleScene = new CustomBattleScene(demoGame, player, app->GetScreenWidth(), app->GetScreenHeight(), forcedEnemyMap);

	battleScene->SetOnVictoryCallback([this]() {
		this->commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
			this->isBossDead = true;
			if (this->cupidNPC) this->cupidNPC->SetPhase(CupidNPC::Phase::Defeated);

			auto result = QuestManager::GetInstance()->NotifyEvent("ENTITY_DEAD", "SecretBoss_Pacman", this->player.get());

			if (result.hasReward && this->popUpMessage) {
				this->popUpMessage->ShowMessage(L"(+) " + result.rewardMessage, 5.0f);
			}

			markFinished();
		}));
	});

	battleScene->SetCustomBackgroundDraw([this](sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) { DrawBackground(gd, deltaTime); });

	auto sceMan = this->game->GetSceneManager();
	sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);

	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
		this->isGamePaused = true;
		markFinished();
	}));

	auto transitionInCommand = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
	drawBuffer->StackCommand(transitionInCommand);

	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([sceMan, transitionInCommand, this](std::function<void()> markFinished) {
		if (!transitionInCommand->IsFinished()) {
			return;
		}
		sceMan->GoToNext();
		markFinished();
	}));

	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));

	drawBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this](std::function<void()> markFinished) {
		this->isGamePaused = false;
		this->isTransitioning = false;
		markFinished();
	}));
}

void Demo::SecretPuzzleScene::OnGenerateSaveData(nlohmann::json& outData)
{
	outData["puzzle"] = {
		{"isBossDead", isBossDead},
		{"questGiven", questGiven }
	};
	if (cupidNPC) outData["cupidNPC"] = { {"phase", static_cast<int>(cupidNPC->GetPhase())} };
	puzzles.Save(outData);
}

void Demo::SecretPuzzleScene::OnRestoreSaveData(const nlohmann::json& inData)
{
	if (inData.contains("puzzle") && inData["puzzle"].contains("isBossDead")) {
		isBossDead = inData["puzzle"]["isBossDead"];
		questGiven = inData["puzzle"].value("questGiven", false);
		questRestoredFromSave = true;
	}

	puzzles.Restore(inData);
	if (inData.contains("cupidNPC") && cupidNPC) {
		cupidNPC->SetPhase(static_cast<CupidNPC::Phase>(inData["cupidNPC"].value("phase", 0)));
	}
}

void Demo::SecretPuzzleScene::DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// Bliss: a blue sky that barely moves, far and near hills that slide at different rates, and clouds that drift
	// slowly on their own. Drawn through the UI camera (origin in the screen centre), so y = +sh/2 is the bottom edge.
	const float sw = static_cast<float>(game->GetVirtualWidth());
	const float sh = static_cast<float>(game->GetVirtualHeight());
	const auto pos = camera.GetPosition();
	// The world phase renders into the fixed 960x720 virtual texture, so the UI camera (sized to the window and
	// zoomed to the letterbox scale for the UI phase) must not be used here: centre the origin on the virtual screen.
	const sdlgf::Mat4 ui = sdlgf::Mat4::Translation(sw * 0.5f, sh * 0.5f, 0.f);
	bgScrollX += static_cast<float>(deltaTime) * 0.001f;          // seconds
	const auto quad = [&](sdlgf::Texture* t, float x, float y, float w, float h, float u0 = 0.f, float v0 = 0.f, float u1 = 1.f, float v1 = 1.f) {
		if (t) gd->DrawTexturedQuad(t, ui, x, y, w, h, u0, v0, u1, v1, 0xFFFFFFFF);
	};

	// sky: stretched over the whole screen (the gradient is smooth, so this never shows)
	quad(bgSky.get(), -sw, -sh, sw * 2.f, sh * 2.f);

	// clouds: slow drift (a few px/s) plus a little parallax, wrapped around the screen
	if (bgClouds) {
		static const struct { float x, y, w, h, v0, v1, speed; } CLOUD[4] = {
			{ -380.f, -250.f, 192.f, 80.f, 0.f / 138.f, 40.f / 138.f, 5.f },
			{ 120.f,  -210.f, 128.f, 56.f, 40.f / 138.f, 68.f / 138.f, 3.f },
			{ -60.f,  -140.f, 256.f, 96.f, 68.f / 138.f, 116.f / 138.f, 7.f },
			{ 330.f,  -280.f, 96.f,  44.f, 116.f / 138.f, 138.f / 138.f, 4.f },
		};
		const float span = sw + 640.f;
		for (const auto& c : CLOUD) {
			float x = c.x - pos.x * 0.03f + bgScrollX * c.speed + sw * 0.5f + 320.f;
			x = std::fmod(x, span); if (x < 0.f) x += span;
			x -= sw * 0.5f + 320.f;
			quad(bgClouds.get(), x, c.y - pos.y * 0.02f, c.w, c.h, 0.f, c.v0, 1.f, c.v1);
		}
	}

	// hills: sit on the bottom edge of the screen, far at 0.08, near at 0.18 of the camera's speed
	const auto hill = [&](sdlgf::Texture* t, float widthScale, float texH, float parallax, float lift) {
		if (!t) return;
		const float w = sw * widthScale, h = texH * (sh / 270.f);
		float off = std::fmod(-pos.x * parallax, w); if (off > 0.f) off -= w;
		const float x = off - sw * 0.5f, y = sh * 0.5f - h - lift;
		for (int i = 0; i < 3; ++i) quad(t, x + w * i, y, w, h);
	};
	hill(bgHillFar.get(), 1.35f, 72.f, 0.08f, 8.f);
	hill(bgHillNear.get(), 1.2f, 96.f, 0.18f, 0.f);
}

void Demo::SecretPuzzleScene::DrawMazeWalls(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// The maze's collision is invisible in the game; here every wall pulses so the labryinth flickers into view.
	// Each wall's phase depends on its position, so the maze reads as a wave rolling through it rather than
	// every wall flashing together. Pieces close to the player also stay a little brighter.
	if (mazeWalls.empty()) return;
	static float t = 0.f;
	t += static_cast<float>(deltaTime) * 0.001f;
	const auto p = player->GetWorldPosition();
	const float zoom = camera.GetZoom();
	gd->SetAlphaBlending(true);
	for (const auto& a : mazeWalls) {
		const float cx = a.x + a.width * 0.5f, cy = a.y + a.height * 0.5f;
		const float wave = 0.5f + 0.5f * std::sin(t * 2.4f - (a.x + a.y) * 0.035f);
		const float d = std::hypot(cx - std::get<0>(p), cy - std::get<1>(p));
		const float near = (std::max)(0.f, 1.f - d / 220.f);
		const float alpha = (0.10f + 0.62f * wave * wave * wave) * (0.55f + 0.45f * near);
		const auto a8 = static_cast<std::uint32_t>((std::min)(1.f, alpha) * 255.f);
		const sdlgf::Color fill = (a8 << 24) | 0x0058C8FFu;          // translucent XP blue
		const sdlgf::Color edge = (((std::min)(255u, a8 + 70u)) << 24) | 0x00BFF0FFu;
		gd->DrawRectangle(camera, a.x, a.y, a.width, a.height, fill, true);
		gd->DrawRectangle(camera, a.x, a.y, a.width, a.height, edge, false);
		// a bright scan line near the top edge sells the "screen" look
		gd->DrawRectangle(camera, a.x, a.y + 1.f, a.width, (std::max)(1.f, 2.f * zoom), (((std::min)(255u, a8 + 90u)) << 24) | 0x00FFFFFFu, true);
	}
	gd->SetAlphaBlending(false);
}

void Demo::SecretPuzzleScene::GiveTestItems()
{
	//ItemInventory& testItems = this->player->GetInventoryItems();
	//testItems.InitFixedInventory(10);
}
