#include "pch.h"
#include "SettingsManager.h"
#include "AIHubInteriorScene.h"
#include "AIHubPuzzleData.h"
#include "LocalizationManager.h"
#include "MainMenu.h"
#include "SaveGameState.h"
#include "TransitionCommand.h"
#include "PopupManager.h"
#include "IConversation.h"
#include <algorithm>
#include <tuple>

namespace {
	// Rooms sit side by side at the same rows; the Mirror Sanctum is the western one (x < 30 tiles).
	constexpr float MIRROR_ROOM_MAX_X = 30.f * 16.f;
	constexpr float MIRROR_ZOOM = 1.35f;
	// Centre of the Mirror Sanctum (the divider axis, the middle row of the floor): the camera is pinned here so both
	// halves, the crates and their reflections, are on screen whichever side the player stands on.
	constexpr float MIRROR_CENTER_X = -32.f, MIRROR_CENTER_Y = 3688.f;
}

void Demo::AIHubInteriorScene::OnInit()
{
	// Arrive in the Mirror Sanctum by default; every real arrival comes with its own position.
	InitCore(AIHubPuzzleData::ROOMS[0].inX, AIHubPuzzleData::ROOMS[0].inY, L"./assets/AIHubInteriors.tmx");

	static const char* EXIT_LAYERS[3] = { "trigger_exit_dyad", "trigger_exit_script", "trigger_exit_chat" };
	for (int i = 0; i < 3; ++i) {
		RegisterPortalLayer(EXIT_LAYERS[i]);
		map->SetAreaUpdateHandler(EXIT_LAYERS[i], [this, i](const sdlgf::Map::ObjectArea&) {
			// Out onto the avenue in front of the door, two tiles off the hub's trigger
			CreatePortalTransition("AIHubScene", AIHubPuzzleData::ROOMS[i].outX, AIHubPuzzleData::ROOMS[i].outY, "bgm_aihub", 0.3f);
		});
	}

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
	// The key goes straight into the hub's saved state, so the hub has it the moment it is rebuilt.
	puzzles.SetOnSolved([](int room) { MainMenu::gameSaveState->GiveAIHubKey(room); });
	puzzles.Init(game, game->GetGraphicsDevice(), &camera, player, transformManager, colliderManager, font);

	player->SetBaseSurface("default");
	transformManager->RebuildHierarchy();
	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
}

void Demo::AIHubInteriorScene::OnUpdate(unsigned long long deltaTime)
{
	// The Mirror Sanctum is 40 tiles wide with a divider down the middle; pin the camera on it and zoom out so both sides
	// are on screen at once.
	// The zoom is a base the player's sprint zoom multiplies, so only the base is eased here.
	// Each room plays its landmark's layer of the hub theme (the rooms are, west to east, Dyad / Script / Chat).
	{
		const float x = std::get<0>(player->GetWorldPosition());
		const int layer = x < 30.f * 16.f ? 1 : (x < 120.f * 16.f ? 2 : 3);
		if (layer != musicLayer) {
			musicLayer = layer;
			sdlgf::AudioManager::GetInstance()->SetActiveStems("bgm_aihub", { 0, layer }, 1.5f);
		}
	}
	const bool inMirrorRoom = std::get<0>(player->GetWorldPosition()) < MIRROR_ROOM_MAX_X;
	if (inMirrorRoom) player->SetCameraAnchor(MIRROR_CENTER_X, MIRROR_CENTER_Y);
	else player->ClearCameraAnchor();
	const float targetBase = inMirrorRoom ? MIRROR_ZOOM : 2.0f;
	const float scale = player->GetCameraZoomScale();
	float base = camera.GetZoom() / scale;
	base += (targetBase - base) * (std::min)(1.f, static_cast<float>(deltaTime) * 0.006f);
	camera.SetZoom(base * scale);

	// Same input gate as the NPC interactions: nothing owns the keyboard right now.
	puzzles.Update(deltaTime, !currentConversation && !isTransitioning && !fullMapOpen && !travelMapOpen
		&& !PopupManager::GetInstance()->IsActive()
		&& !(inventoryMenu && inventoryMenu->IsOpen())
		&& game->GetSceneManager()->GetCurrentScene() == this);
}

void Demo::AIHubInteriorScene::OnDrawUI(unsigned long long deltaTime)
{
	puzzles.DrawUI(&this->uiCamera, deltaTime);
}

void Demo::AIHubInteriorScene::OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime)
{
	puzzles.Collect([&](float y, std::function<void()> draw) { AddDepthNode(depthNodes, y, std::move(draw)); }, camera, deltaTime);
}

std::string Demo::AIHubInteriorScene::GetSaveID() const
{
	return "AIHubInteriorScene";
}

void Demo::AIHubInteriorScene::OnGenerateSaveData(nlohmann::json& outData)
{
	outData["solved"] = { puzzles.IsSolved(0), puzzles.IsSolved(1), puzzles.IsSolved(2) };
}

void Demo::AIHubInteriorScene::OnRestoreSaveData(const nlohmann::json& inData)
{
	if (!inData.contains("solved") || !inData["solved"].is_array()) return;
	const auto& s = inData["solved"];
	for (int i = 0; i < 3 && i < static_cast<int>(s.size()); ++i) if (s[i].get<bool>()) puzzles.SetSolved(i);
}

void Demo::AIHubInteriorScene::DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// The rooms fill the view; behind them is just the night of the hub (flat AAP-64, no gradient).
	const float sw = static_cast<float>(game->GetVirtualWidth());
	const float sh = static_cast<float>(game->GetVirtualHeight());
	gd->DrawRectangle(0.f, 0.f, sw, sh, 0xFF141013, true);
}
