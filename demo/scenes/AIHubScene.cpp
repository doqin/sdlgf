#include "pch.h"
#include "SettingsManager.h"
#include "AIHubScene.h"
#include "AIHubLayout.h"
#include "AIHubPuzzleData.h"
#include "AIHubBg.h"
#include "LocalizationManager.h"
#include "CardShop.h"
#include "ItemShop.h"
#include "MainMenu.h"
#include "SaveGameState.h"
#include "TransitionCommand.h"
#include "PopupManager.h"
#include "QuestManager.h"
#include "EnemyFactory.h"
#include "EncounterGenerator.h"
#include "MapBattleScene.h"
#include <algorithm>
#include <cmath>

namespace {
	using namespace Demo;
	// Key socket colours on the Context Gate (AAP-64: cyan, amber, mint), lit once the key is carried.
	constexpr sdlgf::Color SOCKET_COLORS[3] = { 0xFF20D6C7, 0xFFF9A31B, 0xFF92DCBA };
}

void Demo::AIHubScene::OnInit()
{
	InitCore(AIHubLayout::FROM_ALLEY_X, AIHubLayout::FROM_ALLEY_Y, L"./assets/AIHub.tmx");
	{
		auto& assets = game->GetGraphicsDevice()->GetAssets();
		bgSky = assets.GetTexture(L"assets/ahbg_sky.png");
		bgSkylineA = assets.GetTexture(L"assets/ahbg_skyline_a.png");
		bgSkylineB = assets.GetTexture(L"assets/ahbg_skyline_b.png");
		bgNet = assets.GetTexture(L"assets/ahbg_net.png");
	}
	SetChapterTitle(Tr(L"CHAPTER III: THE AI HUB"), Tr(L"< Assistant District >"));

	// ------------------------------------------------------------------ portals
	RegisterPortalLayer("trigger_p_back");
	RegisterPortalLayer("trigger_p_boss");
	map->SetAreaUpdateHandler("trigger_p_back", [this](const sdlgf::Map::ObjectArea&) {
		// Back to the end of Thread Alley, two tiles off its portal
		CreatePortalTransition("ThreadAlleyScene", 1239.f, -920.f, "bgm_arcade", 0.2f);
	});
	map->SetAreaUpdateHandler("trigger_p_boss", [this](const sdlgf::Map::ObjectArea&) {
		if (!gateOpen) return;
		CreatePortalTransition("BossWorldScene", 330.f, 263.f, "bgm_bossworld", 0.3f);
	});
	// The plaza's two hatches lead down to the Training Data Archive; its single stair leads back up.
	map->SetAreaUpdateHandler("trigger_archive_in", [this](const sdlgf::Map::ObjectArea& area) {
		lastHatchEast = area.x > 75.f * 16.f;
		player->SetLocalPosition(AIHubLayout::INTO_ARCHIVE_X, AIHubLayout::INTO_ARCHIVE_Y);
	});
	map->SetAreaUpdateHandler("trigger_archive_out", [this](const sdlgf::Map::ObjectArea&) {
		if (lastHatchEast) player->SetLocalPosition(AIHubLayout::FROM_ARCHIVE_E_X, AIHubLayout::FROM_ARCHIVE_E_Y);
		else player->SetLocalPosition(AIHubLayout::FROM_ARCHIVE_W_X, AIHubLayout::FROM_ARCHIVE_W_Y);
	});

	// The enterable landmarks: a door trigger on each avenue under the facade leads into AIHubInteriorScene.
	static const char* ENTER_LAYERS[3] = { "trigger_enter_dyad", "trigger_enter_script", "trigger_enter_chat" };
	for (int i = 0; i < 3; ++i) {
		RegisterPortalLayer(ENTER_LAYERS[i]);
		map->SetAreaUpdateHandler(ENTER_LAYERS[i], [this, i](const sdlgf::Map::ObjectArea&) {
			CreatePortalTransition("AIHubInteriorScene", AIHubPuzzleData::ROOMS[i].inX, AIHubPuzzleData::ROOMS[i].inY, "bgm_aihub", 0.3f);
		});
	}

	// ------------------------------------------------------------------ the sealed Context Gate
	for (const auto& a : map->GetAreas("gate_door")) {
		auto c = std::make_shared<sdlgf::RectangleCollider>(transformManager, a.width, a.height, a.x, a.y);
		colliderManager->Add(c);
		gateColliders.push_back(c);
	}

	// ------------------------------------------------------------------ shops, saves, healing
	using namespace AIHubLayout;
	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, SHOP_CARD_X, SHOP_CARD_Y));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Card, ShopTier::PREMIUM, [](Game* g, Player* p, int w, int h) { return new CardShop(g, p, w, h, ShopTier::PREMIUM, ShopLocation::AIHub); } });
	shopPoints.back()->SetVisible(true);
	shopPoints.push_back(std::make_shared<ShopPoint>(transformManager, SHOP_ITEM_X, SHOP_ITEM_Y));
	shopPoints.back()->Init(game, game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer,
		ShopConfig{ ShopType::Item, ShopTier::HYBRID, [](Game* g, Player* p, int w, int h) { return new ItemShop(g, p, w, h, ShopTier::HYBRID, ShopLocation::AIHub); } });
	shopPoints.back()->SetVisible(true);

	for (auto [x, y] : { std::pair{ SAVE_PLAZA_X, SAVE_PLAZA_Y }, std::pair{ SAVE_DYAD_X, SAVE_DYAD_Y }, std::pair{ SAVE_SCRIPT_X, SAVE_SCRIPT_Y },
		std::pair{ SAVE_CHAT_X, SAVE_CHAT_Y }, std::pair{ SAVE_ARCH_X, SAVE_ARCH_Y } }) {
		savePoints.push_back(std::make_shared<SavePoint>(transformManager, x, y));
		savePoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, saveManager, font, drawBuffer);
		savePoints.back()->SetVisible(true);
	}
	for (auto [x, y] : { std::pair{ HEAL_PLAZA_X, HEAL_PLAZA_Y }, std::pair{ HEAL_DYAD_X, HEAL_DYAD_Y }, std::pair{ HEAL_SCRIPT_X, HEAL_SCRIPT_Y },
		std::pair{ HEAL_CHAT_X, HEAL_CHAT_Y }, std::pair{ HEAL_GARDEN_X, HEAL_GARDEN_Y } }) {
		healingPoints.push_back(std::make_shared<HealingPoint>(transformManager, x, y));
		healingPoints.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
		healingPoints.back()->SetVisible(true);
	}

	// ------------------------------------------------------------------ chests
	struct ChestDef { float x, y; std::vector<ChestReward> rewards; bool randomPick; };
	const std::vector<ChestDef> chestDefs = {
		{ CHEST_DYAD_X,     CHEST_DYAD_Y,     { ChestReward::Item(4, 1), ChestReward::Card("TwinStrikeCard") },              true },
		{ CHEST_DYAD2_X,    CHEST_DYAD2_Y,    { ChestReward::Item(3, 2), ChestReward::Card("VulnerableCard") },              true },
		{ CHEST_PIER_X,     CHEST_PIER_Y,     { ChestReward::Item(5, 2), ChestReward::Item(4, 2), ChestReward::Card("PoisonCard") }, false },
		{ CHEST_SCRIPT_X,   CHEST_SCRIPT_Y,   { ChestReward::Item(5, 1), ChestReward::Card("CleaveCard") },                  true },
		{ CHEST_SCRIPT2_X,  CHEST_SCRIPT2_Y,  { ChestReward::Item(4, 1), ChestReward::Item(3, 1) },                          true },
		{ CHEST_CHAT_X,     CHEST_CHAT_Y,     { ChestReward::Item(3, 2), ChestReward::Card("PoisonCard") },                  true },
		{ CHEST_CHAT2_X,    CHEST_CHAT2_Y,    { ChestReward::Item(5, 1), ChestReward::Item(2, 2) },                          true },
		{ CHEST_GARDEN_X,   CHEST_GARDEN_Y,   { ChestReward::Item(4, 2), ChestReward::Card("CleaveCard") },                  true },
		{ CHEST_ARCH_W_X,   CHEST_ARCH_W_Y,   { ChestReward::Item(5, 2), ChestReward::Card("TwinStrikeCard") },              true },
		{ CHEST_ARCH_E_X,   CHEST_ARCH_E_Y,   { ChestReward::Item(5, 2), ChestReward::Card("VulnerableCard"), ChestReward::Card("PoisonCard") }, true },
	};
	for (const auto& def : chestDefs) {
		treasureChests.push_back(std::make_shared<TreasureChestNPC>(transformManager, def.x, def.y, def.rewards, def.randomPick));
		treasureChests.back()->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
	}

	// ------------------------------------------------------------------ people
	const NPCConfig kako = { L"assets/kako-Sheet.png", 32, 32, 2, 3, 24.f, 8.f, 12.f };
	const NPCConfig hkhang = { L"assets/hkhang-Sheet.png", 32, 32, 2, 3, 24.f, 8.f, 12.f };
	const NPCConfig ahai = { L"assets/ahai-Sheet.png", 32, 32, 2, 3, 24.f, 8.f, 12.f };
	const NPCConfig daudau = { L"assets/daudau-Sheet.png", 32, 32, 5, 12, 24.f, 8.f, 12.f };

	auto addNpc = [&](float x, float y, const NPCConfig& cfg, const std::wstring& name) {
		auto npc = std::make_shared<NPC>(transformManager, x, y, cfg);
		npc->Init(game->GetGraphicsDevice(), &camera, player, colliderManager, font, drawBuffer);
		npc->RegisterVoice(name, "bleep12");
		mapNPCs.push_back(npc);
		return npc;
	};

	// Each landmark holds one key for the Context Gate, earned by solving the puzzle in its interior (AIHubInteriorScene).
	// The keepers only point the way; the interior hands the key over through the saved state.
	using Line = std::pair<std::wstring, std::wstring>;   // speaker, text
	const std::wstring player_ = Tr(L"Player");
	auto keeper = [&](float x, float y, const NPCConfig& cfg, const std::wstring& name, Key which,
		const std::vector<Line>& before, const std::wstring& after) {
		auto npc = addNpc(x, y, cfg, name);
		npc->SetInteractLogic([this, which, name, before, after](NPC* self) -> std::function<void()> {
			if (hasKey[which]) {
				self->AddLine(name, after);
				return nullptr;
			}
			for (const auto& line : before) self->AddLine(line.first, line.second);
			return nullptr;
		});
	};

	const std::wstring mirra = Tr(L"Mirra");
	keeper(NPC_DYAD_X, NPC_DYAD_Y, kako, mirra, KeyMirror, {
		{ mirra, Tr(L"Welcome to the Assistant District. Every question you ask echoes twice here, once from each tower.") },
		{ mirra, Tr(L"I keep the Mirror Key. It only answers to someone who can agree with their own reflection.") },
		{ player_, Tr(L"Is that a riddle?") },
		{ mirra, Tr(L"Everything here is, a little. Step through the glass arch into the Mirror Sanctum and teach your crates to live with their reflections. Three keys open the Context Gate.") },
	}, Tr(L"The towers hum louder the closer the gate is to opening. Go on."));

	const std::wstring quillon = Tr(L"Scribe Quillon");
	keeper(NPC_SCRIPT_X, NPC_SCRIPT_Y, hkhang, quillon, KeyScript, {
		{ quillon, Tr(L"Ah, a reader! Mind the margins: the Scriptorium forgets nothing, but it also remembers things that never happened.") },
		{ quillon, Tr(L"I keep the Script Key. It's filed under \"Truth, mostly\".") },
		{ player_, Tr(L"Mostly?") },
		{ quillon, Tr(L"The Reading Hall behind me holds six scrolls, each either honest or lying. Sort them out, show the ledger, and the key is yours. Three keys open the Context Gate.") },
	}, Tr(L"Careful in the cloister. Not every footnote is true."));

	const std::wstring echo = Tr(L"Echo");
	keeper(NPC_CHAT_X, NPC_CHAT_Y, ahai, echo, KeyEcho, {
		{ echo, Tr(L"Hi! Hello! Great to see you! You look wonderful, truly. Whatever you ask, the answer is yes.") },
		{ player_, Tr(L"Even if it's wrong?") },
		{ echo, Tr(L"Especially then! The Auditorium has conversations scattered over its pads. Put them back in order and the Echo Key is yours. I'd keep it, but I agree with whoever asked last.") },
	}, Tr(L"You're doing great! Everything you do is great! ...Please be careful, though."));

	auto talker = [&](float x, float y, const NPCConfig& cfg, const std::wstring& name, const std::vector<std::wstring>& lines) {
		auto npc = addNpc(x, y, cfg, name);
		npc->SetInteractLogic([name, lines](NPC* self) -> std::function<void()> {
			for (const auto& l : lines) self->AddLine(name, l);
			return nullptr;
		});
	};
	const std::wstring fable = Tr(L"Fable");
	talker(NPC_GARDEN_X, NPC_GARDEN_Y, daudau, fable, {
		Tr(L"Don't trust the hedges. I planted them straight; they keep growing the path they think you want."),
		Tr(L"Everything in the Hallucination Garden is real, once you've seen it. That's the trouble."),
	});
	const std::wstring lumen = Tr(L"Lumen");
	talker(NPC_DYAD2_X, NPC_DYAD2_Y, ahai, lumen, { Tr(L"The star deck points at nothing in particular. That's what makes it honest.") });
	const std::wstring pell = Tr(L"Clerk Pell");
	talker(NPC_SCRIPT2_X, NPC_SCRIPT2_Y, kako, pell, { Tr(L"Every house on this street cites its neighbour. Nobody has read the original.") });
	const std::wstring pip = Tr(L"Pip");
	talker(NPC_CHAT2_X, NPC_CHAT2_Y, hkhang, pip, { Tr(L"Fresh replies, three for a coin! They all say the same thing, but warmly.") });

	// ------------------------------------------------------------------ enemies
	auto bgDraw = [this](sdlgf::GraphicsDevice* gd, unsigned long long deltaTime) { DrawBackground(gd, deltaTime); };
	for (const auto& e : AIHubLayout::Enemies()) {
		SpawnMapEnemy(e.x, e.y, e.id, e.types, e.isRand, e.isGlobal, bgDraw, e.district == 4 ? 48 : 40);
	}

	player->SetBaseSurface("default");
	transformManager->RebuildHierarchy();
	drawBuffer->PushCommand(std::make_shared<TransitionCommand>(game, &this->uiCamera, 1.f, false));
}

void Demo::AIHubScene::OnUpdate(unsigned long long deltaTime)
{
	// The music is one shared base plus a layer per landmark district; the layer follows where the player stands. The
	// plaza, garden, gate and archive play the base alone. Districts are by tile column / row of the layout.
	{
		const auto [px, py] = player->GetWorldPosition();
		const float tx = px / 16.f, ty = py / 16.f;
		int layer = 0;
		if (tx < 52.f && ty < 100.f) layer = 1;                   // Dyad Observatory
		else if (tx > 98.f && ty < 100.f) layer = 2;              // Scriptorium
		else if (tx < 52.f && ty >= 100.f) layer = 3;             // Chatterhall
		if (layer != musicLayer) {
			musicLayer = layer;
			sdlgf::AudioManager::GetInstance()->SetActiveStems("bgm_aihub", layer == 0 ? std::vector<int>{ 0 } : std::vector<int>{ 0, layer }, 2.5f);
		}
	}

	// Keys earned inside a landmark are announced one at a time once the hub is back on screen (the gate last).
	if (isTransitioning || currentConversation) return;
	announceTimer = (std::max)(0.f, announceTimer - static_cast<float>(deltaTime) * 0.001f);
	if (announceTimer > 0.f || !popUpMessage) return;
	static const wchar_t* names[3] = { L"You received the Mirror Key.", L"You received the Script Key.", L"You received the Echo Key." };
	for (int i = 0; i < 3; ++i) {
		if (hasKey[i] && !announced[i]) {
			announced[i] = true;
			popUpMessage->ShowMessage(Tr(names[i]), 4.0f);
			announceTimer = 4.5f;
			return;
		}
	}
	if (gateOpen && !gateAnnounced) {
		gateAnnounced = true;
		popUpMessage->ShowMessage(Tr(L"All three keys turn. The Context Gate unseals."), 5.0f);
		announceTimer = 5.5f;
	}
}

void Demo::AIHubScene::OpenGate(bool announce)
{
	if (gateOpen) return;
	// The door stays solid (the player never walks onto the door art); an open gate is drawn with its leaves slid
	// apart, and the portal trigger sits on the steps in front of it.
	gateOpen = true;
	gateAnnounced = !announce;     // OnUpdate shows the message once the hub is on screen
}

void Demo::AIHubScene::OnDrawWorld(std::vector<DepthNode>& depthNodes, unsigned long long deltaTime)
{
	// The gate's sockets light up as keys are collected, and an open gate shows its doorway. Drawn as a depth node far
	// behind everything so it lands on the gate sprite (tile layers draw first) but under the player.
	AddDepthNode(depthNodes, -90000.f, [this]() {
		auto gd = game->GetGraphicsDevice();
		using namespace AIHubLayout;
		if (gateOpen) {
			// door interior is x 64..159, y 82..127 inside the gate sprite at tile (68, 4)
			const float dx = 68.f * 16.f + 66.f, dy = 4.f * 16.f + 83.f, dw = 91.f, dh = 44.f;
			gd->DrawRectangle(camera, dx, dy, dw, dh, 0xFF143464, true);
			gd->DrawRectangle(camera, dx + 14.f, dy, dw - 28.f, dh, 0xFF285CC4, true);
			gd->DrawRectangle(camera, dx + 30.f, dy, dw - 60.f, dh, 0xFF249FDE, true);
			gd->DrawRectangle(camera, dx + 40.f, dy, dw - 80.f, dh, 0xFFA6FCDB, true);
		}
		const float sx[3] = { SOCKET0_X, SOCKET1_X, SOCKET2_X };
		for (int i = 0; i < 3; ++i) {
			if (!hasKey[i]) continue;
			// 4x4 core with a lighter 2x2 highlight, matching the socket's flat pixel style
			gd->DrawRectangle(camera, sx[i] - 3.f, SOCKET0_Y - 3.f, 6.f, 6.f, SOCKET_COLORS[i], true);
			gd->DrawRectangle(camera, sx[i] - 3.f, SOCKET0_Y - 3.f, 2.f, 2.f, 0xFFFFFFFF, true);
		}
	});
}

std::string Demo::AIHubScene::GetSaveID() const
{
	return "AIHubScene";
}

void Demo::AIHubScene::OnGenerateSaveData(nlohmann::json& outData)
{
	outData["hub"] = {
		{ "keys", { hasKey[0], hasKey[1], hasKey[2] } },
		{ "announced", { announced[0], announced[1], announced[2] } },
		{ "gateOpen", gateOpen },
	};
}

void Demo::AIHubScene::OnRestoreSaveData(const nlohmann::json& inData)
{
	if (!inData.contains("hub")) return;
	const auto& h = inData["hub"];
	if (h.contains("keys") && h["keys"].is_array()) {
		for (int i = 0; i < 3 && i < static_cast<int>(h["keys"].size()); ++i) hasKey[i] = h["keys"][i].get<bool>();
	}
	if (h.contains("announced") && h["announced"].is_array()) {
		for (int i = 0; i < 3 && i < static_cast<int>(h["announced"].size()); ++i) announced[i] = h["announced"][i].get<bool>();
	}
	// Saves from before the interiors existed have no "announced" list; their keys were already seen.
	else for (int i = 0; i < 3; ++i) announced[i] = hasKey[i];
	if (hasKey[0] && hasKey[1] && hasKey[2]) OpenGate(!h.value("gateOpen", false));
	else if (h.value("gateOpen", false)) OpenGate(false);
}

void Demo::AIHubScene::DrawBackground(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{
	// Latent space: a flat-banded night, a net of nodes whose links carry pulses in the three district colours, and a far
	// skyline of the three landmarks (observatory, scriptorium, chat tower) whose windows blink. Same rules as Thread
	// Alley's backdrop: the world phase renders into the fixed 960x720 virtual texture, so the matrix is "origin at the
	// screen centre", and every layer is drawn at 3x on one pixel grid (art 320x240).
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
	const auto layerOffset = [&](float parallax) {
		float off = snap(std::fmod(-pos.x * parallax, 960.f)); if (off > 0.f) off -= 960.f;
		return off - sw * 0.5f;
	};

	quad(bgSky.get(), -sw * 0.5f, -sh * 0.5f, sw, sh);

	{	// neural net, with a packet travelling along every link
		const float x = layerOffset(0.03f), h = AIHubBg::NET_H * 3.f, y = -sh * 0.5f + 24.f;
		for (int i = 0; i < 3; ++i) quad(bgNet.get(), x + 960.f * i, y, 960.f, h);
		static const sdlgf::Color PULSE[3] = { 0xFFB9BFFB, 0xFFF9A31B, 0xFF92DCBA };     // violet, amber, mint
		gd->SetAlphaBlending(true);
		constexpr int N = static_cast<int>(std::size(AIHubBg::NET_SEGS));
		for (int k = 0; k < N; ++k) {
			const auto& s = AIHubBg::NET_SEGS[k];
			const float speed = 0.10f + 0.03f * static_cast<float>(k % 4);
			const float phase = static_cast<float>((static_cast<unsigned>(k) * 2654435761u >> 9) % 1000) / 1000.f;
			const float u = std::fmod(bgTime * speed + phase, 1.f);
			for (int tail = 0; tail < 3; ++tail) {
				const float ut = u - tail * 0.03f;
				if (ut < 0.f) continue;
				const float ax = s.x0 + (s.x1 - s.x0) * ut, ay = s.y0 + (s.y1 - s.y0) * ut;
				const uint32_t a = tail == 0 ? 255u : (tail == 1 ? 150u : 80u);
				const sdlgf::Color col = (PULSE[k % 3] & 0x00FFFFFF) | (a << 24);
				for (int i = 0; i < 3; ++i) {
					const float sx = snap(x + 960.f * i + ax * 3.f) + sw * 0.5f, sy = snap(y + ay * 3.f) + sh * 0.5f;
					if (sx < -8.f || sx > sw + 8.f) continue;
					gd->DrawRectangle(sx - 3.f, sy - 3.f, tail == 0 ? 6.f : 3.f, tail == 0 ? 6.f : 3.f, col, true);
				}
			}
		}
		gd->SetAlphaBlending(false);
	}
	{	// skyline: the windows swap between two frames
		const float x = layerOffset(0.08f), h = AIHubBg::SKYLINE_H * 3.f, y = sh * 0.5f - h;
		const float mix = 0.5f + 0.5f * std::sin(bgTime * 0.8f);
		for (int i = 0; i < 3; ++i) { quad(bgSkylineA.get(), x + 960.f * i, y, 960.f, h); quad(bgSkylineB.get(), x + 960.f * i, y, 960.f, h, fade(mix)); }
	}
}
