#include "pch.h"
#include "SettingsManager.h"
#include "WorldSceneBase.h"
#include "MainFont.h"
#include "LocalizationManager.h"
#include "MainMenu.h"
#include "SaveGameState.h"
#include "TransitionCommand.h"
#include "ScreenTransition.h"
#include "PopupManager.h"
#include "QuestManager.h"
#include "EnemyFactory.h"
#include "MapBattleScene.h"
#include "MapView.h"
#include "RNG.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "backends/imgui_impl_sdl3.h"

namespace {
	void ShowQuestResult(Demo::PopUpMessage* popup, const Demo::QuestEventResult& r) {
		if (!popup) return;
		if (r.hasReward) popup->ShowMessage(L"(+) " + r.rewardMessage, 5.0f);
		if (!r.hintMessage.empty()) popup->ShowMessage(r.hintMessage, 5.0f);
	}
} // namespace

Demo::WorldSceneBase::WorldSceneBase(Game* game, std::shared_ptr<sdlgf::SaveManager> sm, UINT sw, UINT sh)
	: IScene(sw, sh), game(game), saveManager(sm) {
}

void Demo::WorldSceneBase::Init() {
	OnInit();
	// Every save point is a fast travel point; ids are stable because scenes add them in a fixed order
	for (size_t i = 0; i < savePoints.size(); ++i) {
		savePoints[i]->SetScreenSize(static_cast<float>(game->GetVirtualWidth()), static_cast<float>(game->GetVirtualHeight()));
		savePoints[i]->ConfigureTravel(GetSaveID() + "#" + std::to_string(i), [this]() { OpenTravelMap(); });
	}
}

void Demo::WorldSceneBase::InitCore(float playerX, float playerY, const wchar_t* mapFile) {
	camera.SetZoom(2.0f);
	transformManager = std::make_shared<sdlgf::TransformManager>();
	colliderManager = std::make_shared<sdlgf::ColliderManager>();
	player = std::make_shared<Player>(transformManager, playerX, playerY);
	camera.SetPosition(playerX, playerY);
	player->Init(game->GetGraphicsDevice(), colliderManager.get(), &camera);
	gearTex = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/12x12-gold-token.png"); // TODO: Change gears asset
	player->InitGearAnim(gearTex);
	drawBuffer = std::make_shared<sdlgf::CommandBuffer>();
	commandBuffer = std::make_shared<sdlgf::CommandBuffer>();
	popUpMessage = std::make_shared<PopUpMessage>(transformManager, game);
	popUpMessage->SetLocalPosition(0.0f, 0.0f);
	popUpMessage->Init(game->GetGraphicsDevice(), &this->uiCamera);
	map = std::make_shared<sdlgf::Map>(game->GetGraphicsDevice());
	std::wstring wMapFile(mapFile);
	std::string sMapFile = sdlgf::Utils::WideToUtf8(wMapFile);
	map->Create(transformManager, colliderManager, sMapFile);

	font = game->GetGraphicsDevice()->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize);
	chapterTitleUI = std::make_shared<ChapterTitleUI>(font);

	mapView.Init(font);
	mapView.Build(*map);
	mapView.Reveal(playerX, playerY);

	auto borderTex = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/popup-borders.png");
	auto uiTex = game->GetGraphicsDevice()->GetAssets().GetTexture(L"assets/ui.png");
	PopupManager::GetInstance()->Init(game, borderTex, uiTex, font);
	QuestManager::GetInstance()->SetVirtualResolution(game->GetVirtualWidth(), game->GetVirtualHeight());
	QuestManager::GetInstance()->Init(game->GetGraphicsDevice(), transformManager, &this->uiCamera, font);

	draggableManager = std::make_shared<Demo::DraggableManager>();
	inventoryMenu = std::make_shared<InventoryMenu>(game, player, transformManager, draggableManager, &this->uiCamera, font);
	inventoryMenu->Init();
	playerHUD = std::make_shared<PlayerHUD>(game, player, transformManager, &this->uiCamera, font);
	playerHUD->SetOnInventoryOpen([this]() {
		if (inventoryMenu && !inventoryMenu->IsOpen()) inventoryMenu->Toggle();
	});
	playerHUD->Init();

	map->SetAreaUpdateHandler("audio_zone_leaves", [this](const sdlgf::Map::ObjectArea&) {
		GetPlayer()->SetSurface("leaves");
	});
	map->SetAreaUpdateHandler("audio_zone_metal", [this](const sdlgf::Map::ObjectArea&) {
		GetPlayer()->SetSurface("metal");
	});

	ItemData::GetInstance()->LoadData();
}

void Demo::WorldSceneBase::Update(unsigned long long deltaTime) {
	PopupManager::GetInstance()->SetUICamera(&this->uiCamera);

	if (!hasSeenChapterIntro && !isTransitioning) {
		hasSeenChapterIntro = true;
		if (chapterTitleUI) {
			chapterTitleUI->Show(chapterTitle, chapterSubtitle, 4.0f, 0xFFFFFFFF, 0xFFFFF200, 0x000000);
		}
	}
	if (chapterTitleUI) {
		chapterTitleUI->Update(deltaTime);
	}

	auto OpenChestWithDialogLocal = [&](std::shared_ptr<TreasureChestNPC>& chest) {
		auto given = chest->Open(player.get());
		if (given.empty()) return;
		std::wstring msg = Tr(L"You found: ");
		for (auto& r : given) {
			if (r.type == ChestRewardType::ITEM) {
				auto* bp = ItemData::GetInstance()->GetItemBlueprint(r.itemID);
				if (bp) {
					msg += bp->GetName();
					if (r.quantity > 1) msg += L" x" + std::to_wstring(r.quantity);
					msg += L"  ";
				}
			} else if (r.type == ChestRewardType::CARD) {
				std::wstring wid = sdlgf::Utils::Utf8ToWide(r.cardSaveID);
				msg += wid + L"  ";
			}
		}
		auto [sw, sh] = camera.GetScreenResolution();
		currentConversation = std::make_shared<IConversation>(
			std::make_shared<sdlgf::FontSprite>(font), sw, sh);
		currentConversation->AddLine({.name = Tr(L"Treasure Chest"), .content = msg, .voiceClip = std::optional<std::string>("bleep20")});
	};

	auto inpMan = sdlgf::InputManager::GetInstance();
	inpMan->ReadMouse(deltaTime);
	inpMan->ReadKeyboard(deltaTime);

	QuestManager::GetInstance()->SetUICamera(&this->uiCamera);
	QuestManager::GetInstance()->SetVirtualResolution(game->GetVirtualWidth(), game->GetVirtualHeight());
	QuestManager::GetInstance()->SetVisible(!(inventoryMenu && inventoryMenu->IsOpen()) && !IsSubsceneModalActive());
	QuestManager::GetInstance()->Update(deltaTime);
	if (QuestManager::GetInstance()->ConsumeQuestMenuRequest() && inventoryMenu) {
		inventoryMenu->SetTab(Demo::InventoryMenu::Tab::QUEST);
		if (!inventoryMenu->IsOpen()) {
			inventoryMenu->Toggle();
		}
	}
	static float escCooldown = 0.0f;
	if (escCooldown > 0) escCooldown -= deltaTime;

	// Full map: the map key toggles it; the inventory key also closes it (without opening the inventory)
	bool mapClosedThisFrame = false;
	{
		auto settings = SettingsManager::GetInstance();
		if (fullMapOpen) {
			if (inpMan->KeyDown(settings->GetKeybind("OPEN_MAP")) || inpMan->KeyDown(settings->GetKeybind("OPEN_INVENTORY"))) {
				CloseFullMap();
				mapClosedThisFrame = true;
			}
		} else if (!isTransitioning && !currentConversation && !IsSubsceneModalActive() && !PopupManager::GetInstance()->IsActive() && !(inventoryMenu && inventoryMenu->IsOpen()) && inpMan->KeyDown(settings->GetKeybind("OPEN_MAP"))) {
			fullMapOpen = true;
		}
	}

	if (!fullMapOpen && !mapClosedThisFrame && !IsSubsceneModalActive() && inpMan->KeyDown(SettingsManager::GetInstance()->GetKeybind("OPEN_INVENTORY")) && escCooldown <= 0) {
		if (inventoryMenu) inventoryMenu->Toggle();
		escCooldown = 300.0f;
	}

	bool isGamePaused = this->isGamePaused || IsSubsceneModalActive() || fullMapOpen;
	if (travelMapOpen) UpdateTravelMap(deltaTime);

	// Pay out quests whose goal was already done before the player accepted them.
	if (!isTransitioning && !currentConversation && !PopupManager::GetInstance()->IsActive()) {
		auto deferred = QuestManager::GetInstance()->ResolveDeferredEvents(player.get());
		ShowQuestResult(popUpMessage.get(), deferred);
	}

	// First-gear walkthrough: one popup page at a time, after the "Gear Obtained!" popup has been dismissed.
	if (gearTutorialPage >= 0 && PlayerGlobalData::GetInstance()->GetPendingGearPopups().empty() && !isTransitioning && !currentConversation && !IsSubsceneModalActive() && !PopupManager::GetInstance()->IsActive()) {
		const std::wstring toggleKey = SettingsManager::GetInstance()->GetKeybindDisplayName("TOGGLE_GEAR");
		const std::wstring pages[] = {
			Tr(L"Gears come in two kinds. Passive gears give a permanent bonus while equipped. Active gears can be triggered during battle."),
			Tr(L"Open the inventory to equip gears. You can have one Active and one Passive gear equipped at a time."),
			Tr(L"In battle, click the gear button to use your Active gear. After use, it needs a few turns to cool down."),
			Tr(L"Equipped gears are shown around your character. Press <") + toggleKey + Tr(L"> outside the inventory to hide or show them."),
		};
		const int pageCount = static_cast<int>(sizeof(pages) / sizeof(pages[0]));
		const bool last = gearTutorialPage == pageCount - 1;
		std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {{last ? Tr(L"Got it!") : Tr(L"Next"), nullptr}};
		PopupManager::GetInstance()->Show("stepped_gold",
										  Tr(L"Gear Tutorial") + L" (" + std::to_wstring(gearTutorialPage + 1) + L"/" + std::to_wstring(pageCount) + L")",
										  pages[gearTutorialPage], buttons);
		gearTutorialPage = last ? -1 : gearTutorialPage + 1;
	}

	// Announce freshly obtained gears one at a time, once any dialogue / other popup is out of the way.
	auto& pendingGears = PlayerGlobalData::GetInstance()->GetPendingGearPopups();
	if (!pendingGears.empty() && !isTransitioning && !currentConversation && !IsSubsceneModalActive() && !PopupManager::GetInstance()->IsActive()) {
		int gearID = pendingGears.front();
		pendingGears.erase(pendingGears.begin());
		auto bp = ItemData::GetInstance()->GetGearBlueprint(gearID);
		if (bp) {
			std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {{Tr(L"OK"), nullptr}};
			if (!PlayerGlobalData::GetInstance()->HasSeenGearTutorial()) {
				PlayerGlobalData::GetInstance()->SetSeenGearTutorial(true);
				gearTutorialPage = 0;
			}
			PopupManager::GetInstance()->ShowWithIcon("stepped_gold", Tr(L"Gear Obtained!"), Tr(bp->name),
													  buttons, gearTex, bp->frames);
		}
	}

	if (PopupManager::GetInstance()->IsActive()) {
		PopupManager::GetInstance()->Update(deltaTime, &this->uiCamera);
		isGamePaused = true;
	}

	if (popUpMessage) {
		popUpMessage->Update(deltaTime);
	}

	for (auto& npc : mapNPCs) {
		npc->Update(deltaTime);

		if (!currentConversation && !IsSubsceneModalActive() && npc->CanInteract() && inpMan->KeyPress(SettingsManager::GetInstance()->GetKeybind("INTERACT"))) {
			npc->ClearLines();
			auto onEndCallback = npc->TriggerInteract();

			activeNPC = npc;
			activeNPC->SetOnDialogueEnd(onEndCallback);

			auto [sw, sh] = camera.GetScreenResolution();
			currentConversation = std::make_shared<IConversation>(std::make_shared<sdlgf::FontSprite>(font), sw, sh);
			for (auto& line : npc->GetDialogueLines()) {
				currentConversation->AddLine(line);
			}
			break;
		}
	}

	if (currentConversation) {
		isGamePaused = true;
		currentConversation->Execute(deltaTime);

		if (currentConversation->IsFinished()) {
			if (activeNPC && activeNPC->GetOnDialogueEnd()) {
				activeNPC->GetOnDialogueEnd()();
			}

			if (onConversationEnd) {
				auto callback = std::move(onConversationEnd);
				onConversationEnd = nullptr;
				callback();
			}

			currentConversation = nullptr;
			activeNPC = nullptr;
		}
	}

	if (!fullMapOpen) {
		for (auto& savePoint : savePoints) {
			savePoint->Update(deltaTime);
		}
	}
	for (auto& shopPoint : shopPoints) {
		shopPoint->Update(deltaTime);
	}
	for (auto& healingPoint : healingPoints) {
		healingPoint->Update(deltaTime);
	}

	for (auto& chest : treasureChests) {
		chest->Update(deltaTime);
		if (!currentConversation && !IsSubsceneModalActive() && chest->CanInteract() && inpMan->KeyPress(SettingsManager::GetInstance()->GetKeybind("INTERACT"))) {
			auto given = chest->Open(player.get());
			if (!given.empty()) {
				std::wstring msg = Tr(L"You found: ");
				for (auto& r : given) {
					if (r.type == ChestRewardType::ITEM) {
						auto* bp = ItemData::GetInstance()->GetItemBlueprint(r.itemID);
						if (bp) {
							msg += bp->GetName();
							if (r.quantity > 1) msg += L" x" + std::to_wstring(r.quantity);
							msg += L"  ";
						}
					} else if (r.type == ChestRewardType::CARD) {
						std::wstring wid = sdlgf::Utils::Utf8ToWide(r.cardSaveID);
						msg += wid + L"  ";
					}
				}
				auto [sw, sh] = camera.GetScreenResolution();
				currentConversation = std::make_shared<IConversation>(
					std::make_shared<sdlgf::FontSprite>(font), sw, sh);
				currentConversation->AddLine({.name = Tr(L"Treasure Chest"), .content = msg, .voiceClip = std::optional<std::string>("bleep20")});
			}
		}
	}

	if (inventoryMenu && inventoryMenu->IsOpen()) {
		isGamePaused = true;
		inventoryMenu->Update(deltaTime);
	}

	if (playerHUD && !isGamePaused) playerHUD->Update(deltaTime);

	OnUpdate(deltaTime);

	if (!isGamePaused && !isTransitioning) {
		for (auto& enemy : mapEnemies) {
			enemy->Update(deltaTime);
		}
		player->Update(deltaTime);
		camera.Update();
		mapView.Reveal(player->GetWorldX(), player->GetWorldY());
	}

	this->uiCamera.Update();
	transformManager->UpdateAll();
	if (!isGamePaused) map->UpdateAreas(player->GetCollider().lock()->GetWorldX(), player->GetCollider().lock()->GetWorldY());

	if (draggableManager && inventoryMenu && inventoryMenu->IsOpen() && !inventoryMenu->IsTutorialActive() && inventoryMenu->GetCurrentTab() == Demo::InventoryMenu::Tab::DECK) {
		draggableManager->Update(deltaTime);
	}

	if (inventoryMenu && inventoryMenu->IsPendingLeave()) {
		// Sew the screen shut, drop back to the main menu behind it, then open it again. Play
		// refuses while a transition is already running, so the flag is simply retried.
		if (!leaveQueued) {
			auto sceMan = game->GetSceneManager();
			leaveQueued = ScreenTransition::Get().Play([sceMan]() {
				sceMan->GoToScene(0);
				sdlgf::AudioManager::GetInstance()->PlayBGM_Fade("bgm_sky", 0.9f, 1.5f);
			});
		}
		return;
	}
	commandBuffer->Update(deltaTime);
}

void Demo::WorldSceneBase::DrawWorld(unsigned long long deltaTime) {
	auto gd = game->GetGraphicsDevice();
	if (gd->BeginDraw()) {

		DrawBackground(gd, deltaTime);
		map->Draw(camera);

		std::vector<DepthNode> depthNodes;

		for (auto& savePoint : savePoints) {
			depthNodes.push_back({savePoint->GetWorldY(), [&, savePoint]() { savePoint->Draw(camera, deltaTime); }});
		}
		for (auto& shopPoint : shopPoints) {
			depthNodes.push_back({shopPoint->GetWorldY(), [&, shopPoint]() { shopPoint->Draw(camera, deltaTime); }});
		}
		for (auto& healingPoint : healingPoints) {
			depthNodes.push_back({healingPoint->GetWorldY(), [&, healingPoint]() { healingPoint->Draw(camera, deltaTime); }});
		}
		for (auto& chest : treasureChests) {
			depthNodes.push_back({chest->GetWorldY(), [&, chest]() { chest->Draw(camera, deltaTime); }});
		}
		for (auto& enemy : mapEnemies) {
			depthNodes.push_back({enemy->GetWorldY(), [&, enemy]() { enemy->Draw(&camera, deltaTime); }});
		}
		for (auto& npc : mapNPCs) {
			depthNodes.push_back({npc->GetWorldY(), [&, npc]() { npc->Draw(camera, deltaTime); }});
		}
		if (player) depthNodes.push_back({player->GetWorldY(), [&]() { player->Draw(deltaTime); }});

		OnDrawWorld(depthNodes, deltaTime);

		std::sort(depthNodes.begin(), depthNodes.end());
		for (auto& node : depthNodes) {
			node.drawCall();
		}

		gd->EndDraw();
	}
}

void Demo::WorldSceneBase::DrawUI(unsigned long long deltaTime) {
#ifdef _DEBUG
	CreateImGuiDebugFrame(player, game);
#endif
	auto gd = game->GetGraphicsDevice();

	if (gd->BeginDraw()) {

		for (auto& savePoint : savePoints) savePoint->DrawUI(&this->uiCamera, deltaTime);
		for (auto& shopPoint : shopPoints) shopPoint->DrawUI(&this->uiCamera, deltaTime);
		for (auto& healingPoint : healingPoints) healingPoint->DrawUI(&this->uiCamera, deltaTime);
		for (auto& chest : treasureChests) chest->DrawUI(&this->uiCamera, deltaTime);
		for (auto& npc : mapNPCs) npc->DrawUI(&this->uiCamera, deltaTime);

		OnDrawUI(deltaTime);

		if (playerHUD) playerHUD->Draw(gd, deltaTime);
		if (ShowMiniMap() && !fullMapOpen && !(inventoryMenu && inventoryMenu->IsOpen()) && player) {
			mapView.DrawMini(gd, uiCamera, game->GetVirtualWidth(), game->GetVirtualHeight(),
							 player->GetWorldX(), player->GetWorldY(), BuildMapMarkers());
		}
		if (inventoryMenu) inventoryMenu->Draw(gd, deltaTime);
		if (draggableManager && inventoryMenu && inventoryMenu->IsOpen() && inventoryMenu->GetCurrentTab() == Demo::InventoryMenu::Tab::DECK) {
			draggableManager->Draw(deltaTime);
		}
		if (inventoryMenu) inventoryMenu->DrawKeyboardReticle(gd, deltaTime);

		if (currentConversation) {
			currentConversation->Draw(gd, &this->uiCamera, deltaTime);
		}

		QuestManager::GetInstance()->Draw(gd, &this->uiCamera, deltaTime);
		DrawQuestPointers(gd, deltaTime);

		if (fullMapOpen) {
			const auto closeKey = SettingsManager::GetInstance()->GetKeybindDisplayName("OPEN_MAP");
			if (travelMapOpen && travelTab >= 0 && travelTab < static_cast<int>(travelWorlds.size())) {
				MapView::TravelUI ui;
				for (const auto& world : travelWorlds) {
					const auto* info = SaveGameState::GetSceneInfo(world->sceneId);
					ui.tabs.push_back(info ? Tr(info->displayName) : std::wstring(L"?"));
				}
				ui.selectedTab = travelTab;
				ui.hoverId = travelHoverId;
				ui.hoverTab = travelHoverTab;
				travelHits = {};
				WorldOverview& shown = *travelWorlds[travelTab];
				shown.mapView.DrawFull(gd, uiCamera, game->GetVirtualWidth(), game->GetVirtualHeight(),
									   shown.markers, closeKey, &ui, &travelHits);
			} else {
				mapView.DrawFull(gd, uiCamera, game->GetVirtualWidth(), game->GetVirtualHeight(), BuildMapMarkers(), closeKey);
			}
		}

		if (drawBuffer) {
			drawBuffer->Update(deltaTime);
		}

		PopupManager::GetInstance()->DrawUI(deltaTime, &this->uiCamera);

		if (!(inventoryMenu && inventoryMenu->IsInKeyboardMode())) {
			sdlgf::InputManager::GetInstance()->DrawCursor(&this->uiCamera, deltaTime);
		}

		if (popUpMessage) {
			popUpMessage->Draw(deltaTime);
		}

		if (chapterTitleUI) {
			chapterTitleUI->Draw(gd, &this->uiCamera, deltaTime);
		}

#ifdef _DEBUG
		ImGui::Render();
		ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), gd->GetRenderer());
#endif
		gd->EndDraw();
	}
}

void Demo::WorldSceneBase::DrawQuestPointers(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) {
	if (!player) return;
	auto* qm = QuestManager::GetInstance();
	std::vector<QuestPointerHUD::Target> targets;
	for (auto& npc : mapNPCs) {
		auto marker = npc->GetQuestMarker();
		if (!marker) continue;
		const std::string questId = marker->GetQuestId();
		if (qm->GetQuestState(questId) != QuestState::Active || !qm->IsReadyToTurnIn(questId)) continue;
		const auto* info = qm->GetQuestInfo(questId);
		QuestPointerHUD::Target t;
		t.questId = questId;
		t.npcName = (info && !info->turnInNpc.empty()) ? info->turnInNpc : Tr(L"the quest giver");
		t.worldX = npc->GetWorldX();
		t.worldY = npc->GetWorldY();
		targets.push_back(std::move(t));
	}
	const bool visible = qm->IsVisible() && !fullMapOpen && !currentConversation && !isTransitioning &&
						 !IsSubsceneModalActive() && !PopupManager::GetInstance()->IsActive() &&
						 !(inventoryMenu && inventoryMenu->IsOpen());
	questPointerHUD.Draw(gd, &uiCamera, camera, static_cast<float>(game->GetVirtualWidth()), static_cast<float>(game->GetVirtualHeight()),
						 player->GetWorldX(), player->GetWorldY(), targets, visible, font, deltaTime);
}

void Demo::WorldSceneBase::OpenChestWithDialog(std::shared_ptr<TreasureChestNPC>& chest) {
	auto given = chest->Open(player.get());
	if (given.empty()) return;
	std::wstring msg = Tr(L"You found: ");
	for (auto& r : given) {
		if (r.type == ChestRewardType::ITEM) {
			auto* bp = ItemData::GetInstance()->GetItemBlueprint(r.itemID);
			if (bp) {
				msg += bp->GetName();
				if (r.quantity > 1) msg += L" x" + std::to_wstring(r.quantity);
				msg += L"  ";
			}
		} else if (r.type == ChestRewardType::CARD) {
			std::wstring wid = sdlgf::Utils::Utf8ToWide(r.cardSaveID);
			msg += wid + L"  ";
		}
	}
	auto [sw, sh] = camera.GetScreenResolution();
	currentConversation = std::make_shared<IConversation>(
		std::make_shared<sdlgf::FontSprite>(font), sw, sh);
	currentConversation->AddLine({.name = Tr(L"Treasure Chest"), .content = msg, .voiceClip = std::optional<std::string>("bleep20")});
}

std::vector<Demo::MapView::Marker> Demo::WorldSceneBase::BuildMapMarkers(bool includePlayer) const {
	using K = MapView::MarkerKind;
	std::vector<MapView::Marker> markers;
	for (auto& p : savePoints) markers.push_back({K::Save, p->GetWorldX(), p->GetWorldY(), !p->IsUnlocked(), p->GetId()});
	for (auto& p : shopPoints) markers.push_back({K::Shop, p->GetWorldX(), p->GetWorldY()});
	for (auto& p : healingPoints) markers.push_back({K::Heal, p->GetWorldX(), p->GetWorldY()});
	for (auto& c : treasureChests) markers.push_back({K::Chest, c->GetWorldX(), c->GetWorldY(), c->GetIsOpened()});
	for (auto& n : mapNPCs) markers.push_back({K::Npc, n->GetWorldX(), n->GetWorldY()});
	for (const auto& layer : portalLayers) {
		for (const auto& area : map->GetAreas(layer)) {
			markers.push_back({K::Portal, area.x + area.width / 2.f, area.y + area.height / 2.f});
		}
	}
	if (player && includePlayer) markers.push_back({K::Player, player->GetWorldX(), player->GetWorldY()});
	return markers;
}

void Demo::WorldSceneBase::SetChapterTitle(const std::wstring& title, const std::wstring& subtitle) {
	chapterTitle = title;
	chapterSubtitle = subtitle;
}

void Demo::WorldSceneBase::AddDepthNode(std::vector<DepthNode>& nodes, float y, std::function<void()> drawCall) {
	nodes.push_back({y, std::move(drawCall)});
}

void Demo::WorldSceneBase::CreatePortalTransition(const char* sceneId, float targetX, float targetY, const char* bgm, float bgmVol) {
	TransitionToScene(sceneId, targetX, targetY, bgm, bgmVol);
}

void Demo::WorldSceneBase::TransitionToScene(const std::string& sceneId, float targetX, float targetY, const char* bgm, float bgmVol, bool fastTravel) {
	if (isTransitioning) return;
	isTransitioning = true;

	auto transitionInCommand = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
	drawBuffer->PushCommand(transitionInCommand);
	// bgm points at a string literal, so it is safe to keep
	commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, transitionInCommand, sceneId, targetX, targetY, bgm, bgmVol, fastTravel](std::function<void(void)> markFinished) {
		if (!transitionInCommand->IsFinished()) {
			return;
		}
		// The screen is covered. Loads the target world behind the loading screen and unloads this
		// one a few frames later, so nothing here may rely on this scene surviving much longer.
		SaveGameState::Arrival arrival;
		arrival.position = std::make_pair(targetX, targetY);
		arrival.bgm = bgm;
		arrival.bgmVolume = bgmVol;
		arrival.fastTravel = fastTravel;
		const bool leavingScene = MainMenu::gameSaveState->TravelTo(sceneId, arrival);
		// Staying in this world (fast travel between its own save points): uncover the screen again
		if (!leavingScene) drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
		isTransitioning = false;
		markFinished();
	}));
}

void Demo::WorldSceneBase::OpenTravelMap() {
	if (isTransitioning) return;
	MainMenu::gameSaveState->EnsureWorldOverviews([this]() { OpenTravelMapNow(); });
}

void Demo::WorldSceneBase::OpenTravelMapNow() {
	travelWorlds.clear();
	const std::string myId = GetSaveID();
	for (auto& overview : MainMenu::gameSaveState->CollectWorldOverviews(*this)) {
		const bool visited = std::any_of(overview->savePoints.begin(), overview->savePoints.end(),
			[](const WorldOverview::SavePointInfo& sp) { return PlayerGlobalData::GetInstance()->IsSavePointUnlocked(sp.id); });
		const bool isThis = overview->sceneId == myId;
		if (isThis || visited) {
			if (isThis) travelTab = static_cast<int>(travelWorlds.size());
			travelWorlds.push_back(std::move(overview));
		}
	}
	travelHits = {};
	travelHoverId.clear();
	travelHoverTab = -1;
	travelInputGraceMs = 200.f;
	travelMapOpen = true;
	fullMapOpen = true;
}

void Demo::WorldSceneBase::CloseFullMap() {
	fullMapOpen = false;
	travelMapOpen = false;
}

void Demo::WorldSceneBase::UpdateTravelMap(unsigned long long deltaTime) {
	if (travelInputGraceMs > 0.f) travelInputGraceMs -= static_cast<float>(deltaTime);
	travelHoverTab = -1;
	if (PopupManager::GetInstance()->IsActive() || isTransitioning) return;
	const int tabCount = static_cast<int>(travelWorlds.size());
	if (travelTab < 0 || travelTab >= tabCount) return;

	auto inpMan = sdlgf::InputManager::GetInstance();
	auto settings = SettingsManager::GetInstance();
	const bool inputReady = travelInputGraceMs <= 0.f;

	auto switchTab = [&](int tab) {
		travelTab = tab;
		travelHoverId.clear();
		travelHits = {};
	};

	// Keyboard: left/right switches world, up/down steps through the unlocked save points
	if (inputReady) {
		const bool left = inpMan->KeyDown(DIK_LEFT) || inpMan->KeyDown(settings->GetKeybind("MOVE_LEFT"));
		const bool right = inpMan->KeyDown(DIK_RIGHT) || inpMan->KeyDown(settings->GetKeybind("MOVE_RIGHT"));
		if (left != right && tabCount > 1) {
			switchTab((travelTab + (right ? 1 : tabCount - 1)) % tabCount);
			return;
		}
		const bool up = inpMan->KeyDown(DIK_UP) || inpMan->KeyDown(settings->GetKeybind("MOVE_UP"));
		const bool down = inpMan->KeyDown(DIK_DOWN) || inpMan->KeyDown(settings->GetKeybind("MOVE_DOWN"));
		if (up != down) {
			std::vector<const MapView::SaveHit*> selectable;
			for (const auto& hit : travelHits.saves) {
				if (!hit.locked) selectable.push_back(&hit);
			}
			if (!selectable.empty()) {
				int current = -1;
				for (size_t i = 0; i < selectable.size(); ++i) {
					if (selectable[i]->id == travelHoverId) current = static_cast<int>(i);
				}
				const int count = static_cast<int>(selectable.size());
				const int next = current < 0 ? (down ? 0 : count - 1) : (current + (down ? 1 : count - 1)) % count;
				travelHoverId = selectable[next]->id;
			}
		}
	}

	auto [mouseX, mouseY] = inpMan->GetVirtualAbsoluteMousePos(&uiCamera);
	auto [mx, my] = sdlgf::Utils::WindowToWorldCoords(uiCamera, mouseX, mouseY);
	auto inside = [&](const MapView::Rect& r) { return mx >= r.x0 && mx <= r.x1 && my >= r.y0 && my <= r.y1; };

	for (size_t i = 0; i < travelHits.tabs.size(); ++i) {
		if (inside(travelHits.tabs[i])) {
			travelHoverTab = static_cast<int>(i);
			break;
		}
	}
	const MapView::SaveHit* hoveredSave = nullptr;
	for (const auto& hit : travelHits.saves) {
		if (!hit.locked && inside(hit.rect)) {
			hoveredSave = &hit;
			break;
		}
	}
	// Moving the mouse onto a save point selects it; otherwise the keyboard selection stays
	if (hoveredSave) travelHoverId = hoveredSave->id;

	auto travelToSelected = [&]() {
		if (travelHoverId.empty()) return;
		const WorldOverview& world = *travelWorlds[travelTab];
		if (const auto* sp = world.FindSavePoint(travelHoverId)) {
			if (PlayerGlobalData::GetInstance()->IsSavePointUnlocked(sp->id)) ConfirmTravel(world, *sp);
		}
	};

	if (!inputReady) return;
	if (inpMan->KeyDown(settings->GetKeybind("ACCEPT")) || inpMan->KeyDown(settings->GetKeybind("INTERACT"))) {
		travelToSelected();
		return;
	}
	// Clicks act on release, like the rest of the UI buttons
	if (!inpMan->MouseUp(sdlgf::InputManager::Left)) return;
	if (travelHoverTab >= 0) {
		if (travelHoverTab != travelTab) switchTab(travelHoverTab);
		return;
	}
	if (hoveredSave) travelToSelected();
}

void Demo::WorldSceneBase::RebindUiServices() {
	PopupManager::GetInstance()->SetUICamera(&this->uiCamera);
	QuestManager::GetInstance()->Init(game->GetGraphicsDevice(), transformManager, &this->uiCamera, font);
}

std::shared_ptr<Demo::WorldOverview> Demo::WorldSceneBase::CaptureOverview(bool includePlayer) const {
	auto overview = std::make_shared<WorldOverview>();
	overview->sceneId = GetSaveID();
	overview->mapView = mapView;
	overview->markers = BuildMapMarkers(includePlayer);
	for (const auto& sp : savePoints) {
		const auto spawn = sp->GetSpawnPosition();
		overview->savePoints.push_back({ sp->GetId(), sp->GetWorldX(), sp->GetWorldY(), spawn.first, spawn.second });
	}
	return overview;
}

void Demo::WorldSceneBase::ConfirmTravel(const WorldOverview& world, const WorldOverview::SavePointInfo& target) {
	const std::string sceneId = world.sceneId;
	const auto* info = SaveGameState::GetSceneInfo(sceneId);
	const std::wstring worldName = info ? Tr(info->displayName) : std::wstring(L"?");
	const auto spawn = world.FindSpawnNear(target);
	const bool sameScene = sceneId == GetSaveID();

	std::vector<std::pair<std::wstring, std::function<void()>>> buttons = {
		{Tr(L"Travel"), [this, sceneId, info, spawn, sameScene]() {
			 CloseFullMap();
			 // Don't restart the music when hopping between save points of the same world
			 TransitionToScene(sceneId, spawn.first, spawn.second,
							   (info && !sameScene) ? info->bgm : nullptr, info ? info->bgmVolume : 0.3f, true);
		 }},
		{Tr(L"Cancel"), nullptr}};
	PopupManager::GetInstance()->Show("basic_blackwhite", Tr(L"FAST TRAVEL"), Tr(L"Travel to this save point in ") + worldName + L"?", buttons);
}

void Demo::WorldSceneBase::SpawnMapEnemy(float x, float y, std::string id,
										 std::vector<std::string> types, bool isRand, bool isGlobal,
										 std::function<void(sdlgf::GraphicsDevice*, unsigned long long)> bgDraw,
										 int tokenChance, const std::string& questEvent, const std::string& questId) {
	auto enemy = EnemyFactory::CreateMapEnemy(
		x, y, id, types, isRand, isGlobal, "battle_loop", bgDraw,
		transformManager, game, colliderManager.get(), player);

	Demo::EventType generatedEvent = Demo::EventType::None;
	if (static_cast<int>(Demo::RNG::Range(1, 100)) <= tokenChance) {
		if (enemy->GetEncounterData().enemyTypes.size() >= 2) {
			generatedEvent = (Demo::RNG::Range(1, 100) <= 50) ? Demo::EventType::Gold : Demo::EventType::Energy;
		} else {
			generatedEvent = Demo::EventType::Gold;
		}
	}
	enemy->SetEventState(generatedEvent);

	enemy->SetOnEncounterTriggered([this, questEvent, questId](std::shared_ptr<MapEnemy> e) {
		if (this->isTransitioning) return;
		this->isTransitioning = true;

		auto transitionIn = std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, true);
		this->drawBuffer->PushCommand(transitionIn);

		this->commandBuffer->PushCommand(std::make_shared<sdlgf::CustomCommand>([this, transitionIn, e, questEvent, questId](std::function<void(void)> markFinished) {
			if (!transitionIn->IsFinished()) return;

			auto app = sdlgf::Application::GetInstance();
			auto sceMan = this->game->GetSceneManager();
			auto battleScene = new MapBattleScene(this->game, this->player, app->GetScreenWidth(), app->GetScreenHeight(), e->GetEncounterData());

			battleScene->SetOnVictoryCallback([e, questEvent, questId, this]() {
				e->SetDefeatedState(true, 180.f);

				auto firstEncounter = QuestManager::GetInstance()->NotifyEvent("FIRST_ENCOUNTER_DEFEATED", "", this->player.get());
				ShowQuestResult(this->popUpMessage.get(), firstEncounter);

				if (!questEvent.empty()) {
					auto result = QuestManager::GetInstance()->NotifyEvent(questEvent, questId, this->player.get());
					ShowQuestResult(this->popUpMessage.get(), result);
				}
			});

			sceMan->InsertScene(sceMan->GetIndex() + 1, battleScene);
			sceMan->GoToNext();

			this->isTransitioning = false;
			markFinished();
		}));

		this->drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
	});

	mapEnemies.push_back(enemy);
}

void Demo::WorldSceneBase::GenerateSaveData(nlohmann::json& outData) {
	player->GenerateSaveData(outData["player"]);
	auto pos = camera.GetPosition();
	outData["camera"] = {
		{"x", pos.x},
		{"y", pos.y},
		{"zoom", camera.GetZoom() / player->GetCameraZoomScale()}};   // the scene's base zoom, without the transient sprint zoom
	outData["hasSeenChapterIntro"] = hasSeenChapterIntro;
	mapView.Save(outData["mapFog"]);

	nlohmann::json chestStates = nlohmann::json::array();
	for (auto& c : treasureChests) chestStates.push_back(c->GetIsOpened());
	outData["treasureChests"] = chestStates;

	nlohmann::json enemiesState = nlohmann::json::object();
	for (auto& enemy : mapEnemies) {
		enemiesState[enemy->GetEnemyID()] = {
			{"isDefeated", enemy->IsDefeated()},
			{"respawnTimer", enemy->GetRespawnTimer()},
			{"eventType", static_cast<int>(enemy->GetEncounterData().eventType)},
			{"enemyTypes", enemy->GetEncounterData().enemyTypes},
			{"enemyHps", enemy->GetEncounterData().enemyHps}};
	}
	outData["mapEnemies"] = enemiesState;

	OnGenerateSaveData(outData);
}

void Demo::WorldSceneBase::RestoreSaveData(const nlohmann::json& inData) {
	player->RestoreSaveData(inData["player"]);
	camera.SetPosition(inData["camera"]["x"], inData["camera"]["y"]);
	// The zoom is deliberately not restored: the scene sets its own base zoom in InitCore, and older saves hold a
	// zoom that already includes the sprint multiplier, which would shrink the view a little more on every reload.
	hasSeenChapterIntro = inData.value("hasSeenChapterIntro", false);
	if (inData.contains("mapFog")) mapView.Restore(inData["mapFog"]);

	if (inData.contains("treasureChests")) {
		auto& arr = inData["treasureChests"];
		for (size_t i = 0; i < treasureChests.size() && i < arr.size(); ++i)
			treasureChests[i]->SetOpened(arr[i].get<bool>());
	}

	if (inData.contains("mapEnemies")) {
		auto& enemiesState = inData["mapEnemies"];
		for (auto& enemy : mapEnemies) {
			std::string id = enemy->GetEnemyID();
			if (enemiesState.contains(id)) {
				bool def = enemiesState[id]["isDefeated"].get<bool>();
				float timer = enemiesState[id]["respawnTimer"].get<float>();
				EventType savedEvent = static_cast<EventType>(enemiesState[id].value("eventType", 0));

				enemy->SetDefeatedState(def, timer);
				enemy->SetEventState(savedEvent);

				// Older saves have no roll; those enemies simply keep the one made when the scene was built.
				if (enemiesState[id].contains("enemyTypes") && enemiesState[id].contains("enemyHps")) {
					enemy->SetEncounterRoll(
						enemiesState[id]["enemyTypes"].get<std::vector<std::string>>(),
						enemiesState[id]["enemyHps"].get<std::vector<int>>());
				}
			}
		}
	}

	OnRestoreSaveData(inData);
}
