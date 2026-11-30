#include "Debug.h"
#include "MainFont.h"
#include "MapEnemy.h"
#include "MainMenu.h"
#include "SaveGameState.h"
#include "PlayerGlobalData.h"
#include "WorldSceneBase.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include "pch.h"
#include <string>

bool Demo::Pointable::isDrawing = false;
std::shared_ptr<sdlgf::Font> Demo::Pointable::font = nullptr;
std::shared_ptr<sdlgf::FontSprite> Demo::Pointable::fontSprite = nullptr;

void Demo::CreateImGuiDebugFrame(std::shared_ptr<Player> player, Game* game) {
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
	ImGui::Begin("Debug Info");
	ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
	auto [playerCurrentX, playerCurrentY] = player->GetLocalPosition();
	ImGui::Text("Player Position: (%.1f, %.1f)", playerCurrentX, playerCurrentY);
	ImGui::End();
	ImGui::Begin("Cheats");
	// Only one world is in memory at a time, so "go to" travels through the save state like a portal does: it
	// unloads this world, builds the target (restoring its cached state) and arrives where its save data says
	// (the map's start point the first time).
	ImGui::Text("Go To World");
	if (MainMenu::gameSaveState) {
		static const std::vector<std::string> worldIds = MainMenu::gameSaveState->WorldIds();
		static int worldIndex = 0;
		for (size_t i = 0; i < worldIds.size(); ++i) {
			if (ImGui::RadioButton(worldIds[i].c_str(), worldIndex == static_cast<int>(i))) worldIndex = static_cast<int>(i);
		}
		if (ImGui::Button("Travel") && worldIndex >= 0 && worldIndex < static_cast<int>(worldIds.size())) {
			const std::string& id = worldIds[worldIndex];
			SaveGameState::Arrival arrival;
			if (const auto* info = SaveGameState::GetSceneInfo(id)) {
				arrival.bgm = info->bgm;
				arrival.bgmVolume = info->bgmVolume;
			}
			MainMenu::gameSaveState->TravelTo(id, arrival);
		}
	}
	ImGui::Text("Set Player Position");
	static float playerX = playerCurrentX, playerY = playerCurrentY;
	ImGui::InputFloat("X", &playerX);
	ImGui::InputFloat("Y", &playerY);
	if (ImGui::Button("Set Position")) {
		player->SetLocalPosition(playerX, playerY);
	}
	ImGui::Text("Set Player Velocity");
	static float playerVelocity = player->GetVelocity();
	ImGui::InputFloat("Velocity", &playerVelocity);
	if (ImGui::Button("Set Velocity")) {
		player->SetVelocity(playerVelocity);
	}
	ImGui::Text("Set Player Health");
	static float playerHealth = player->GetHealth();
	ImGui::InputFloat("Health", &playerHealth);
	if (ImGui::Button("Set Health")) {
		player->SetHealth(playerHealth);
	}
	ImGui::Text("Set Player Gold");
	static int playerGold = player->GetGold();
	ImGui::InputInt("Gold", &playerGold);
	if (ImGui::Button("Set Gold")) {
		player->SetGold(playerGold);
	}
	ImGui::Text("Give Player Card");
	static std::string cardToGive = "StrikeCard";
	ImGui::InputText("Card ID", &cardToGive);
	if (ImGui::Button("Give Card")) {
		player->AddCardToDeck(cardToGive);
	}
	ImGui::Text("Give Player Item");
	static int itemToGive = 0;
	ImGui::InputInt("Item ID", &itemToGive);
	static int itemQuantity = 1;
	ImGui::InputInt("Quantity", &itemQuantity);
	if (ImGui::Button("Give Item")) {
		player->GetInventoryItems().AddItem(itemToGive, itemQuantity);
	}

	ImGui::Text("Give Player Gear");
	static int gearToGive = 0;
	ImGui::InputInt("Gear ID", &gearToGive);
	if (ImGui::Button("Give Gear")) {
		player->AddGear(gearToGive);
	}

	ImGui::Text("Fast Travel (save points)");
	if (ImGui::Button("Unlock All Save Points") && MainMenu::gameSaveState) {
		MainMenu::gameSaveState->UnlockAllFastTravel();
	}
	if (ImGui::Button("Lock All Save Points")) {
		PlayerGlobalData::GetInstance()->ClearUnlockedSavePoints();
	}

	ImGui::Text("Toggleables");
	if (ImGui::Button("Enable All")) {
		MapEnemy::isDisabled = true;
		player->ignoreCollisions = true;
		Demo::Pointable::isDrawing = true;
	}
	if (ImGui::Button("Disable All")) {
		MapEnemy::isDisabled = false;
		player->ignoreCollisions = false;
		Demo::Pointable::isDrawing = false;
	}
	ImGui::Checkbox("Enemy AI disabled", &MapEnemy::isDisabled);
	ImGui::Checkbox("Ignore Collision", &player->ignoreCollisions);
	ImGui::Checkbox("Draw World Position", &Demo::Pointable::isDrawing);
	ImGui::End();
	ImGui::EndFrame();
}

void Demo::CreateImGuiBattleDebugFrame(
	const std::function<void()>& onKillAllEnemies) {
	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
	ImGui::Begin("Battle Debug");
	ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
	if (ImGui::Button("Kill All Enemies") && onKillAllEnemies) {
		onKillAllEnemies();
	}
	ImGui::End();
	ImGui::EndFrame();
}

void Demo::Pointable::DrawPosition(unsigned long long deltaTime,
								   sdlgf::GraphicsDevice* gd,
								   const sdlgf::Camera& camera) const {
	if (!isDrawing)
		return;
	if (!font) {
		font = gd->GetAssets().GetFont(Demo::kMainFontName,
											 Demo::kMainFontSize);
	}
	if (!fontSprite) {
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);
	}
	auto [worldX, worldY] = GetPoint();
	fontSprite->SetPosition(worldX, worldY);
	fontSprite->SetText(std::format(L"({:.1f}, {:.1f})", worldX, worldY));
	fontSprite->SetScale(0.5f, 0.5f);
	fontSprite->SetOutline(true, 0xFF000000, 1.0f);
	fontSprite->Begin();
	fontSprite->Draw(camera, deltaTime);
	fontSprite->End();
}
