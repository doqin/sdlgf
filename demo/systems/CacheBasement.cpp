#include "pch.h"
#include "SettingsManager.h"
#include "LocalizationManager.h"
#include "CacheBasement.h"
#include <algorithm>
#include <cmath>

namespace {
	constexpr float SLIDE_MS = 170.f;      // how long a pushed crate takes to slide one tile
	constexpr float PUSH_DELAY_MS = 230.f; // lean on a crate this long before it moves
	constexpr float REACH = 34.f;          // interaction distance from the player's position
	constexpr float UNDER = -100000.f;     // depth for flat things that actors always walk over
	constexpr float FEET = 16.f;           // the player sorts by his centre, this far above his feet

	// Crates may not be shoved out of the Relay Hall into the corridors.
	constexpr int HALL_X0 = 58, HALL_X1 = 70, HALL_Y0 = 0, HALL_Y1 = 7;

	// LEVER_FLIPS[lever][lamp]: which lamps a lever flips. Four levers, four lamps, exactly one
	// combination lights them all: levers 1, 3 and 4 (any order).
	constexpr bool LEVER_FLIPS[4][4] = {
		{ false, true,  false, false },
		{ true,  false, false, true  },
		{ false, true,  true,  true  },
		{ true,  true,  false, false },
	};
	const char* CODE = "4183";

	float Overlap(float a0, float a1, float b0, float b1) { return (std::min)(a1, b1) - (std::max)(a0, b0); }

	// puzzleprops.png: 16x32 frames, 16x16 props use the lower half
	enum Frame { CRATE = 0, CRATE_LIT, PLATE_OFF, PLATE_ON, LEVER_OFF, LEVER_ON, RESET_NODE, LAMP_OFF, LAMP_ON, PLAQUE, POST_L_ON, POST_L_OFF, POST_R_ON, POST_R_OFF, POST_T_ON, POST_T_OFF, POST_B_ON, POST_B_OFF, BEAM_H, BEAM_V };

	// Depth key of a prop whose collider bottom edge sits at the bottom of cell row cy
	constexpr float CellDepth(int cy) { return static_cast<float>((cy + 1) * 16) - FEET; }
}

namespace Demo {

	std::shared_ptr<sdlgf::RectangleCollider> CacheBasement::MakeCollider(float x, float y, float w, float h) {
		auto c = std::make_shared<sdlgf::RectangleCollider>(tm, w, h, x, y);
		cm->Add(c);
		return c;
	}

	CacheBasement::Gate CacheBasement::MakeGate(Cell a, Cell beam, Cell b, bool vertical) {
		Gate g;
		g.postA = a;
		g.beam = beam;
		g.postB = b;
		g.vertical = vertical;
		g.colA = CellCollider(a);
		g.colB = CellCollider(b);
		g.colBeam = CellCollider(beam);
		return g;
	}

	void CacheBasement::SetGate(Gate& g, bool open) {
		if (g.open == open) return;
		g.open = open;
		if (open) cm->Remove(g.colBeam);
		else cm->Add(g.colBeam);
	}

	void CacheBasement::Say(const std::wstring& speaker, std::vector<std::wstring> lines) {
		if (showText) showText(speaker, lines);
	}

	void CacheBasement::Tell(const std::wstring& message) {
		if (notify) notify(message);
	}

	void CacheBasement::Init(Game* g, sdlgf::GraphicsDevice* device, sdlgf::Camera* camera, sdlgf::Camera* uiCamera,
		std::shared_ptr<Player> p, std::shared_ptr<sdlgf::TransformManager> transforms,
		std::shared_ptr<sdlgf::ColliderManager> colliders, std::shared_ptr<sdlgf::Font> font)
	{
		game = g;
		gd = device;
		worldCamera = camera;
		player = std::move(p);
		tm = std::move(transforms);
		cm = std::move(colliders);
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);

		propsTex = gd->GetAssets().GetTexture(L"assets/puzzleprops.png");
		propsSprite = std::make_shared<sdlgf::StaticSprite>(propsTex);
		propsSprite->SetOrigin(0.f, 0.f);

		// ---- 1. Relay Hall -------------------------------------------------------------------
		plates = { { 60, 2 }, { 61, 2 } };
		platePressed.assign(plates.size(), false);
		for (Cell start : { Cell{ 64, 5 }, Cell{ 62, 4 } }) {
			Block b;
			b.cell = b.start = start;
			b.x = static_cast<float>(start.x * TILE);
			b.y = static_cast<float>(start.y * TILE);
			b.col = MakeCollider(b.x, b.y, 16.f, 16.f);
			blocks.push_back(std::move(b));
		}
		gateRelay = MakeGate({ 63, 9 }, { 64, 9 }, { 65, 9 }, false);
		resetNode = { 70, 0 };
		resetCol = CellCollider(resetNode);

		auto addPlaque = [this](int cx, int cy, std::vector<std::wstring> lines) {
			Plaque pl;
			pl.cell = { cx, cy };
			pl.lines = std::move(lines);
			pl.col = CellCollider(pl.cell);
			plaques.push_back(std::move(pl));
			keepOut.push_back({ cx, cy - 1 });   // its drawn upper half
		};
		addPlaque(59, 1, {
			Tr(L"PLAQUE 1/4 - Key fragments are filed in reading order. Fragment 1 = 4."),
			Tr(L"The firewall gate to the south only opens while every pressure plate carries a data crate. Walk into a crate and keep pushing."),
			Tr(L"Jammed a crate against a wall? The reset node by the north wall puts them all back.") });
		addPlaque(69, 6, {
			Tr(L"PLAQUE 2/4 - Fragment 2 = 1."),
			Tr(L"Crates only slide one way: forward. Think before you push them against a wall.") });

		// ---- 2. Switchboard ------------------------------------------------------------------
		for (int x : { 60, 62, 66, 68 }) {
			Lamp l;
			l.cell = { x, 14 };
			l.col = CellCollider(l.cell);
			lamps.push_back(std::move(l));
		}
		for (int x : { 59, 62, 66, 69 }) {
			Lever l;
			l.cell = { x, 12 };
			l.col = CellCollider(l.cell);
			levers.push_back(std::move(l));
		}
		gateAlcove = MakeGate({ 71, 13 }, { 71, 14 }, { 71, 15 }, true);
		addPlaque(60, 17, {
			Tr(L"PLAQUE 4/4 - The last fragment is the sum of the first three, wrapped to a single digit."),
			Tr(L"Four relays feed four lamps, and every lever flips a different set of them. Light all four lamps and the alcove gate opens."),
			Tr(L"The vault terminal in the south-east corner wants the whole four-digit code, in order.") });
		addPlaque(73, 14, { Tr(L"PLAQUE 3/4 - Fragment 3 = 8.") });

		// ---- 3. Vault door ---------------------------------------------------------------------
		gateVault = MakeGate({ 63, 20 }, { 64, 20 }, { 65, 20 }, false);
		codeTerminal = std::make_shared<AuthTerminal>(tm, 1096.f, 288.f);
		codeTerminal->Init(game, gd, camera, uiCamera, player, cm, font);
		codeTerminal->SetPassword(sdlgf::Utils::Utf8ToWide(CODE));
		codeTerminal->SetVisible(true);
		codeTerminal->SetOnSolved([this]() {
			SetGate(gateVault, true);
			sdlgf::AudioManager::GetInstance()->Play("hack_success", false, 0.5f);
			Tell(Tr(L"The vault door unlocks."));
		});

		// ---- interaction targets (tile centres) ----------------------------------------------
		auto centre = [](const Cell& c) { return std::pair<float, float>{ c.x * 16.f + 8.f, c.y * 16.f + 8.f }; };
		for (size_t i = 0; i < levers.size(); ++i) { auto [x, y] = centre(levers[i].cell); targets.push_back({ Kind::Lever, i, x, y }); }
		for (size_t i = 0; i < plaques.size(); ++i) { auto [x, y] = centre(plaques[i].cell); targets.push_back({ Kind::Plaque, i, x, y }); }
		{ auto [x, y] = centre(resetNode); targets.push_back({ Kind::Reset, 0, x, y }); }

		RefreshLamps();
	}

	// ---- logic ---------------------------------------------------------------------------------

	bool CacheBasement::BlockMayEnter(const Cell& c) const {
		if (c.x < HALL_X0 || c.x > HALL_X1 || c.y < HALL_Y0 || c.y > HALL_Y1) return false;
		for (const auto& k : keepOut) if (k.x == c.x && k.y == c.y) return false;
		return true;
	}

	bool CacheBasement::CellFree(const Cell& c, const sdlgf::RectangleCollider* ignore) const {
		const sdlgf::ICollider::AABB cell = { c.x * TILE + 1.f, c.y * TILE + 1.f, c.x * TILE + 15.f, c.y * TILE + 15.f };
		const auto playerCol = player->GetCollider().lock();
		for (const auto& other : cm->GetAllColliders()) {
			if (other.get() == ignore || other == playerCol) continue;
			if (other->GetWorldAABB().Overlaps(cell)) return false;
		}
		return true;
	}

	void CacheBasement::RefreshPlates() {
		bool all = true;
		for (size_t i = 0; i < plates.size(); ++i) {
			bool pressed = false;
			for (const auto& b : blocks)
				if (!b.moving && b.cell.x == plates[i].x && b.cell.y == plates[i].y) pressed = true;
			if (pressed && !platePressed[i]) sdlgf::AudioManager::GetInstance()->Play("open_inv", false, 0.35f);
			platePressed[i] = pressed;
			all = all && pressed;
		}
		if (all && !gateRelay.open) {
			SetGate(gateRelay, true);
			sdlgf::AudioManager::GetInstance()->Play("hack_success", false, 0.5f);
			Tell(Tr(L"The firewall gate opens."));
		}
	}

	void CacheBasement::RefreshLamps() {
		for (size_t lamp = 0; lamp < lamps.size(); ++lamp) {
			bool on = false;
			for (size_t lever = 0; lever < levers.size(); ++lever)
				if (levers[lever].on && LEVER_FLIPS[lever][lamp]) on = !on;
			lamps[lamp].on = on;
		}
	}

	void CacheBasement::ResetBlocks() {
		for (auto& b : blocks) {
			b.moving = false;
			b.pushMs = 0;
			b.cell = b.start;
			b.x = static_cast<float>(b.start.x * TILE);
			b.y = static_cast<float>(b.start.y * TILE);
			b.col->SetLocalPosition(b.x, b.y);
		}
		RefreshPlates();
	}

	void CacheBasement::UpdateBlocks(unsigned long long dt, bool canInteract) {
		auto* in = sdlgf::InputManager::GetInstance();
		auto* settings = SettingsManager::GetInstance();

		// Pushing needs a single held direction: diagonals would let a crate be shoved by grazing it.
		int dx = 0, dy = 0;
		if (canInteract) {
			const int hx = (in->KeyPress(settings->GetKeybind("MOVE_RIGHT")) ? 1 : 0) - (in->KeyPress(settings->GetKeybind("MOVE_LEFT")) ? 1 : 0);
			const int hy = (in->KeyPress(settings->GetKeybind("MOVE_DOWN")) ? 1 : 0) - (in->KeyPress(settings->GetKeybind("MOVE_UP")) ? 1 : 0);
			if ((hx != 0) != (hy != 0)) { dx = hx; dy = hy; }
		}
		const auto playerCol = player->GetCollider().lock();
		const auto pa = playerCol->GetWorldAABB();
		constexpr float GAP = 2.f;

		for (auto& b : blocks) {
			if (b.moving) {
				b.t = (std::min)(1.f, b.t + static_cast<float>(dt) / SLIDE_MS);
				const float k = b.t * b.t * (3.f - 2.f * b.t);
				b.x = b.fromX + (b.toX - b.fromX) * k;
				b.y = b.fromY + (b.toY - b.fromY) * k;
				b.col->SetLocalPosition(b.x, b.y);
				if (b.t >= 1.f) {
					b.moving = false;
					b.cell = { static_cast<int>(std::lround(b.toX)) / TILE, static_cast<int>(std::lround(b.toY)) / TILE };
				}
				continue;
			}
			if (dx == 0 && dy == 0) { b.pushMs = 0; continue; }

			const auto ba = b.col->GetWorldAABB();
			bool touching = false;
			if (dx == 1)       touching = (ba.minX - pa.maxX) >= -0.5f && (ba.minX - pa.maxX) <= GAP && Overlap(pa.minY, pa.maxY, ba.minY, ba.maxY) >= 2.f;
			else if (dx == -1) touching = (pa.minX - ba.maxX) >= -0.5f && (pa.minX - ba.maxX) <= GAP && Overlap(pa.minY, pa.maxY, ba.minY, ba.maxY) >= 2.f;
			else if (dy == 1)  touching = (ba.minY - pa.maxY) >= -0.5f && (ba.minY - pa.maxY) <= GAP && Overlap(pa.minX, pa.maxX, ba.minX, ba.maxX) >= 4.f;
			else if (dy == -1) touching = (pa.minY - ba.maxY) >= -0.5f && (pa.minY - ba.maxY) <= GAP && Overlap(pa.minX, pa.maxX, ba.minX, ba.maxX) >= 4.f;
			if (!touching) { b.pushMs = 0; continue; }

			b.pushMs += static_cast<float>(dt);
			if (b.pushMs < PUSH_DELAY_MS) continue;
			b.pushMs = 0;
			const Cell next{ b.cell.x + dx, b.cell.y + dy };
			if (!BlockMayEnter(next) || !CellFree(next, b.col.get())) continue;
			b.moving = true;
			b.t = 0.f;
			b.fromX = b.x;
			b.fromY = b.y;
			b.toX = static_cast<float>(next.x * TILE);
			b.toY = static_cast<float>(next.y * TILE);
		}
		RefreshPlates();
	}

	void CacheBasement::Update(unsigned long long dt, bool canInteract) {
		// The terminal runs first so it gets the interact key before the levers and plaques do.
		if (codeTerminal && (codeTerminal->IsMenuOpen() || canInteract)) codeTerminal->Update(dt);
		const bool free = canInteract && !IsModalActive();
		UpdateBlocks(dt, free);

		nearTarget = -1;
		if (!free) return;
		const auto [px, py] = player->GetWorldPosition();
		float best = REACH;
		for (size_t i = 0; i < targets.size(); ++i) {
			const float d = std::hypot(px - targets[i].x, py - targets[i].y);
			if (d <= best) { best = d; nearTarget = static_cast<int>(i); }
		}
		if (nearTarget < 0) return;
		auto* in = sdlgf::InputManager::GetInstance();
		const int key = SettingsManager::GetInstance()->GetKeybind("INTERACT");
		if (in->KeyDown(key)) {
			in->ConsumeKey(key);
			Activate(targets[nearTarget]);
		}
	}

	void CacheBasement::Activate(const Target& t) {
		auto* audio = sdlgf::AudioManager::GetInstance();
		switch (t.kind) {
		case Kind::Lever: {
			Lever& l = levers[t.index];
			l.on = !l.on;
			audio->Play("open_inv", false, 0.5f);
			RefreshLamps();
			const bool allOn = std::all_of(lamps.begin(), lamps.end(), [](const Lamp& m) { return m.on; });
			if (allOn && !gateAlcove.open) {
				SetGate(gateAlcove, true);
				audio->Play("hack_success", false, 0.5f);
				Tell(Tr(L"All relays lit. The alcove gate opens."));
			}
			break;
		}
		case Kind::Plaque:
			Say(Tr(L"Hint Plaque"), plaques[t.index].lines);
			break;
		case Kind::Reset: {
			if (gateRelay.open) {
				Say(Tr(L"Reset Node"), { Tr(L"The relay gate is already open. Nothing to reset.") });
				break;
			}
			const auto pa = player->GetCollider().lock()->GetWorldAABB();
			for (const auto& b : blocks) {
				const sdlgf::ICollider::AABB s = { b.start.x * TILE - 4.f, b.start.y * TILE - 4.f, b.start.x * TILE + 20.f, b.start.y * TILE + 20.f };
				if (pa.Overlaps(s)) {
					audio->Play("error", false, 0.3f);
					Say(Tr(L"Reset Node"), { Tr(L"Something is standing where a crate would land. Step aside and try again.") });
					return;
				}
			}
			ResetBlocks();
			audio->Play("checkpoint", false, 0.4f);
			Tell(Tr(L"The crates snap back to their start positions."));
			break;
		}
		}
	}

	// ---- drawing -------------------------------------------------------------------------------

	void CacheBasement::DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt) {
		propsSprite->SetSrcRect({ frame * 16, 0, frame * 16 + 16, 32 });
		propsSprite->SetPosition(x, y - 16.f);    // frames are 32 tall; the prop sits in the lower half
		propsSprite->Begin();
		propsSprite->Draw(camera, dt);
		propsSprite->End();
	}

	void CacheBasement::DrawFrame(int frame, int cellX, int cellY, const sdlgf::Camera& camera, unsigned long long dt) {
		DrawFrameAt(frame, static_cast<float>(cellX * TILE), static_cast<float>(cellY * TILE), camera, dt);
	}

	void CacheBasement::Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime) {
		const sdlgf::Camera* cam = &camera;
		auto draw = [this, cam, deltaTime](int frame, int cx, int cy) { DrawFrame(frame, cx, cy, *cam, deltaTime); };

		for (size_t i = 0; i < plates.size(); ++i) {
			const bool on = platePressed[i];
			const Cell c = plates[i];
			add(UNDER, [=]() { draw(on ? PLATE_ON : PLATE_OFF, c.x, c.y); });
		}
		for (const Gate* g : { &gateRelay, &gateAlcove, &gateVault }) {
			const Gate gate = *g;
			// Each post's arms reach toward the barrier: A is left/top, B is right/bottom
			const int fa = (gate.vertical ? POST_T_ON : POST_L_ON) + (gate.open ? 1 : 0);
			const int fb = (gate.vertical ? POST_B_ON : POST_R_ON) + (gate.open ? 1 : 0);
			add(CellDepth(gate.postA.y), [=]() { draw(fa, gate.postA.x, gate.postA.y); });
			add(CellDepth(gate.postB.y), [=]() { draw(fb, gate.postB.x, gate.postB.y); });
			if (!gate.open) add(CellDepth(gate.beam.y), [=]() { draw(gate.vertical ? BEAM_V : BEAM_H, gate.beam.x, gate.beam.y); });
		}
		add(CellDepth(resetNode.y), [=, this]() { draw(RESET_NODE, resetNode.x, resetNode.y); });
		for (const auto& l : levers) {
			const bool on = l.on;
			const Cell c = l.cell;
			add(CellDepth(c.y), [=]() { draw(on ? LEVER_ON : LEVER_OFF, c.x, c.y); });
		}
		for (const auto& l : lamps) {
			const bool on = l.on;
			const Cell c = l.cell;
			add(CellDepth(c.y), [=]() { draw(on ? LAMP_ON : LAMP_OFF, c.x, c.y); });
		}
		for (const auto& pl : plaques) {
			const Cell c = pl.cell;
			add(CellDepth(c.y), [=]() { draw(PLAQUE, c.x, c.y); });
		}
		for (const auto& b : blocks) {
			bool lit = false;
			if (!b.moving) for (const auto& p : plates) lit = lit || (p.x == b.cell.x && p.y == b.cell.y);
			const float x = b.x, y = b.y;
			// a crate's collider is its own cell, so its depth is the cell bottom minus FEET = y
			add(y, [=, this]() { DrawFrameAt(lit ? CRATE_LIT : CRATE, x, y, *cam, deltaTime); });
		}
		if (codeTerminal) add(codeTerminal->GetWorldY(), [this, cam, deltaTime]() { codeTerminal->Draw(*cam, deltaTime); });
	}

	void CacheBasement::DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime) {
		if (codeTerminal) codeTerminal->DrawUI(uiCamera, deltaTime);
		if (nearTarget < 0 || IsModalActive() || !uiCamera || !worldCamera) return;

		const Target& t = targets[nearTarget];
		const float zoom = worldCamera->GetZoom();
		const float uiX = (t.x - worldCamera->GetPosition().x) * zoom;
		const float uiY = (t.y - worldCamera->GetPosition().y) * zoom;
		const float scale = 1.0f * zoom;
		fontSprite->Begin();
		fontSprite->SetText(SettingsManager::GetInstance()->GetKeybindDisplayName("INTERACT"));
		fontSprite->SetScale(scale);
		fontSprite->SetColor(0xFFFFFFFF);
		const float w = fontSprite->GetWidth() * scale;
		const float h = fontSprite->GetHeight() * scale;
		fontSprite->SetPosition(uiX - w / 2.f, uiY - 30.f * zoom - h / 2.f);
		fontSprite->SetOutline(true, 0xFF000000);
		fontSprite->Draw(*uiCamera, deltaTime);
		fontSprite->End();
	}

	// ---- saving --------------------------------------------------------------------------------

	void CacheBasement::Save(nlohmann::json& out) const {
		nlohmann::json j;
		j["blocks"] = nlohmann::json::array();
		for (const auto& b : blocks) {
			// A crate caught mid-slide is saved at its destination
			const int cx = b.moving ? static_cast<int>(std::lround(b.toX)) / TILE : b.cell.x;
			const int cy = b.moving ? static_cast<int>(std::lround(b.toY)) / TILE : b.cell.y;
			j["blocks"].push_back({ cx, cy });
		}
		j["relayOpen"] = gateRelay.open;
		j["levers"] = nlohmann::json::array();
		for (const auto& l : levers) j["levers"].push_back(l.on);
		j["alcoveOpen"] = gateAlcove.open;
		j["vaultOpen"] = gateVault.open;
		out["cacheBasement"] = std::move(j);
	}

	void CacheBasement::Restore(const nlohmann::json& in) {
		if (!in.contains("cacheBasement")) return;
		const auto& j = in["cacheBasement"];
		if (j.contains("blocks") && j["blocks"].is_array()) {
			for (size_t i = 0; i < blocks.size() && i < j["blocks"].size(); ++i) {
				const int cx = j["blocks"][i][0].get<int>();
				const int cy = j["blocks"][i][1].get<int>();
				if (!BlockMayEnter({ cx, cy })) continue;
				auto& b = blocks[i];
				b.moving = false;
				b.cell = { cx, cy };
				b.x = static_cast<float>(cx * TILE);
				b.y = static_cast<float>(cy * TILE);
				b.col->SetLocalPosition(b.x, b.y);
			}
		}
		if (j.contains("levers") && j["levers"].is_array()) {
			for (size_t i = 0; i < levers.size() && i < j["levers"].size(); ++i) levers[i].on = j["levers"][i].get<bool>();
			RefreshLamps();
		}
		SetGate(gateRelay, j.value("relayOpen", false));
		SetGate(gateAlcove, j.value("alcoveOpen", false));
		const bool vault = j.value("vaultOpen", false);
		SetGate(gateVault, vault);
		if (codeTerminal) codeTerminal->SetSolved(vault);
		// Re-sync plate lights without re-announcing a gate that is already open
		for (size_t i = 0; i < plates.size(); ++i) {
			platePressed[i] = false;
			for (const auto& b : blocks)
				if (b.cell.x == plates[i].x && b.cell.y == plates[i].y) platePressed[i] = true;
		}
	}
}
