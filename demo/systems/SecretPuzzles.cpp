#include "pch.h"
#include "SettingsManager.h"
#include "LocalizationManager.h"
#include "SecretPuzzles.h"
#include <algorithm>
#include <cmath>

namespace {
	using namespace Demo::RootLayout;
	constexpr float TILE = 16.f;
	constexpr float REACH = 34.f;
	constexpr float UNDER = -100000.f;
	constexpr float FEET = 16.f;

	// puzzleprops.png frames (16x32, 16x16 art in the lower half)
	enum Frame { CRATE = 0, CRATE_LIT, PLATE_OFF, PLATE_ON, LEVER_OFF, LEVER_ON, RESET_NODE, LAMP_OFF, LAMP_ON, PLAQUE, POST_L_ON, POST_L_OFF, POST_R_ON, POST_R_OFF, POST_T_ON, POST_T_OFF, POST_B_ON, POST_B_OFF, BEAM_H, BEAM_V, SHARD };

	// Simon: the four pads light in fixed patterns that grow each round. Pad order is the on-screen order
	// (left to right = red, green, blue, yellow), so the sequence can be read straight off the field.
	constexpr int SIMON_ROUNDS = 3;
	constexpr int SIMON_LEN[3] = { 3, 5, 7 };
	constexpr int SIMON_SHOW_MS = 420, SIMON_GAP_MS = 150;

	// minefield digits: 3x5 glyphs, one bit per pixel, most significant bit leftmost
	constexpr unsigned char GLYPH[10][5] = {
		{ 0b111, 0b101, 0b101, 0b101, 0b111 }, { 0b010, 0b110, 0b010, 0b010, 0b111 },
		{ 0b111, 0b001, 0b111, 0b100, 0b111 }, { 0b111, 0b001, 0b111, 0b001, 0b111 },
		{ 0b101, 0b101, 0b111, 0b001, 0b001 }, { 0b111, 0b100, 0b111, 0b001, 0b111 },
		{ 0b111, 0b100, 0b111, 0b101, 0b111 }, { 0b111, 0b001, 0b010, 0b010, 0b010 },
		{ 0b111, 0b101, 0b111, 0b101, 0b111 }, { 0b111, 0b101, 0b111, 0b001, 0b111 },
	};
	// classic minefield colours: 1..3 blue, 4..5 green, 6..8 red
	constexpr sdlgf::Color NUM_COLOUR[9] = { 0xFF000000, 0xFF3A5BFF, 0xFF1F8F2E, 0xFFC8322A, 0xFF1B2F9E, 0xFF8A2B1E, 0xFF0E8B8B, 0xFF000000, 0xFF5A5A5A };

	inline float CellDepth(int cy) { return static_cast<float>((cy + 1) * 16) - FEET; }
}

namespace Demo {

	std::shared_ptr<sdlgf::RectangleCollider> SecretPuzzles::MakeCollider(float x, float y, float w, float h) {
		auto c = std::make_shared<sdlgf::RectangleCollider>(tm, w, h, x, y);
		cm->Add(c);
		return c;
	}

	void SecretPuzzles::Say(const std::wstring& speaker, std::vector<std::wstring> lines) {
		if (showText) showText(speaker, lines);
	}
	void SecretPuzzles::Tell(const std::wstring& message) {
		if (notify) notify(message);
	}

	void SecretPuzzles::SetGateOpen(Gate& g, bool open) {
		if (g.open == open) return;
		g.open = open;
		if (open) cm->Remove(g.colBeam);
		else cm->Add(g.colBeam);
	}

	void SecretPuzzles::Init(Game* g, sdlgf::GraphicsDevice* device, sdlgf::Camera* camera, sdlgf::Camera* uiCamera,
		std::shared_ptr<Player> p, std::shared_ptr<sdlgf::TransformManager> transforms,
		std::shared_ptr<sdlgf::ColliderManager> colliders, std::shared_ptr<sdlgf::Font> font)
	{
		game = g; gd = device; worldCamera = camera; player = std::move(p);
		tm = std::move(transforms); cm = std::move(colliders);
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);
		tex = gd->GetAssets().GetTexture(L"assets/puzzleprops.png");
		sprite = std::make_shared<sdlgf::StaticSprite>(tex);
		sprite->SetOrigin(0.f, 0.f);
		(void)uiCamera;

		// ---- gate 1: posts on the end tiles, the barrier spans between them
		gate1.postA = GATE1_POST_A; gate1.postB = GATE1_POST_B;
		gate1.x0 = GATE1_BEAM_X0 * TILE; gate1.x1 = (GATE1_BEAM_X1 + 1) * TILE; gate1.y = GATE1_BEAM_Y * TILE;
		gate1.colA = MakeCollider(gate1.postA.x * TILE, gate1.postA.y * TILE, 16, 16);
		gate1.colB = MakeCollider(gate1.postB.x * TILE, gate1.postB.y * TILE, 16, 16);
		gate1.colBeam = MakeCollider(gate1.x0, gate1.y, gate1.x1 - gate1.x0, 16);
		// the lamps sit inside the barrier's row: no colliders of their own
		// ---- gate 2: across the NE corridor, two barrier tiles wide
		gate2.postA = GATE2_POST_A; gate2.postB = GATE2_POST_B;
		gate2.x0 = GATE2_BEAM_X0 * TILE; gate2.x1 = (GATE2_BEAM_X1 + 1) * TILE; gate2.y = GATE2_BEAM_Y * TILE;
		gate2.colA = MakeCollider(gate2.postA.x * TILE, gate2.postA.y * TILE, 16, 16);
		gate2.colB = MakeCollider(gate2.postB.x * TILE, gate2.postB.y * TILE, 16, 16);
		gate2.colBeam = MakeCollider(gate2.x0, gate2.y, gate2.x1 - gate2.x0, 16);

		auto addPlaque = [this](Cell c, std::vector<std::wstring> lines) {
			plaques.push_back({ c, std::move(lines), MakeCollider(c.x * TILE, c.y * TILE, 16, 16) });
		};
		pedestalCol = MakeCollider(SIMON_PEDESTAL.x * TILE, SIMON_PEDESTAL.y * TILE, 16, 16);
		addPlaque(GATE1_PLAQUE, {
			Tr(L"A relay lock. Both seals must be lit before the barrier drops."),
			Tr(L"The two seals answer to the colour pads in the deep band to the north, and to the minefield beside them.") });
		addPlaque(SIMON_PLAQUE, {
			Tr(L"Four colour pads. The pedestal plays a pattern; step on the pads in that order."),
			Tr(L"Each round adds two more steps. A wrong step replays the round, not your progress.") });
		addPlaque(MINE_PLAQUE, {
			Tr(L"A minefield, laid flat in the grass. A number counts the mines touching that tile."),
			Tr(L"Every field here can be solved by thought alone. Step only where the numbers prove it safe."),
			Tr(L"A mine costs you nothing but the walk back to the top row.") });
		addPlaque(HANOI_PLAQUE, {
			Tr(L"Four discs on the data pegs. Move the whole stack to the eastern peg."),
			Tr(L"One disc at a time, and never a larger disc onto a smaller one. The eastern gate answers to it.") });

		pegs[0] = { 4, 3, 2, 1 };             // back() is the top disc
		pegs[1].clear(); pegs[2].clear();

		// ---- interaction targets
		auto centre = [](Cell c) { return std::pair<float, float>{ c.x * TILE + 8.f, c.y * TILE + 8.f }; };
		auto ped = centre(SIMON_PEDESTAL); targets.push_back({ TargetKind::Pedestal, 0, ped.first, ped.second });
		for (size_t i = 0; i < 3; ++i) { auto c = centre(PEG[i]); targets.push_back({ TargetKind::Peg, i, c.first, c.second }); }
		for (size_t i = 0; i < plaques.size(); ++i) { auto c = centre(plaques[i].cell); targets.push_back({ TargetKind::Plaque, i, c.first, c.second }); }

		simonSeq.clear();
	}

	// ---- Simon -------------------------------------------------------------------------------

	void SecretPuzzles::StartSimonRound(int round, float leadInMs) {
		simonRound = round;
		simonPos = 0;
		simonSeq.clear();
		// deterministic but not the same pattern every time the scene loads: mix the round into a fixed seed
		unsigned seed = 0x9E3779B9u * static_cast<unsigned>(round + 1);
		for (int i = 0; i < SIMON_LEN[round]; ++i) {
			seed = seed * 1664525u + 1013904223u;
			simonSeq.push_back(static_cast<int>((seed >> 16) % 4u));
		}
		simonShowing = true; simonTimer = -leadInMs; simonShowIdx = 0; simonLit = -1; lastPad = -1; simonArmed = true;
	}

	int SecretPuzzles::PadUnderPlayer() const {
		const auto col = player->GetCollider().lock();
		if (!col) return -1;
		const auto a = col->GetWorldAABB();
		const float cx = (a.minX + a.maxX) * 0.5f, cy = (a.minY + a.maxY) * 0.5f;
		for (int i = 0; i < 4; ++i) {
			const float x0 = PAD_X[i] * TILE, x1 = x0 + 32.f;
			const float y0 = PAD_Y0 * TILE, y1 = (PAD_Y1 + 1) * TILE;
			if (cx >= x0 && cx < x1 && cy >= y0 + 4.f && cy < y1 + 4.f) return i;
		}
		return -1;
	}

	void SecretPuzzles::FailSimon() {
		simonWrongFlash = 0.6f;
		simonPos = 0;
		sdlgf::AudioManager::GetInstance()->Play("error", false, 0.4f);
		StartSimonRound(simonRound, 1100.f);   // longer than the 0.6 s all-pads flash, so step 1 is seen
	}

	void SecretPuzzles::FinishSimon() {
		simonDone = true;
		simonShowing = false; simonLit = -1;
		sdlgf::AudioManager::GetInstance()->Play("power_up2", false, 0.6f);
		Tell(Tr(L"Colour seal lit."));
		SetGateOpen(gate1, simonDone && mineDone);
	}

	void SecretPuzzles::UpdateSimon(unsigned long long dt, bool canInteract) {
		if (simonWrongFlash > 0.f) simonWrongFlash = (std::max)(0.f, simonWrongFlash - static_cast<float>(dt) / 1000.f);
		if (simonDone) { simonLit = -1; return; }
		if (!simonArmed) {
			// the pattern starts by itself when the player first comes close to the pedestal
			const auto [px, py] = player->GetWorldPosition();
			if (std::hypot(px - (SIMON_PEDESTAL.x * TILE + 8.f), py - (SIMON_PEDESTAL.y * TILE + 8.f)) < 120.f && canInteract)
				StartSimonRound(simonRound, 700.f);
			return;
		}
		if (simonShowing) {
			simonTimer += static_cast<float>(dt);
			if (simonTimer < 0.f) { simonLit = -1; lastPad = -1; return; }
			const float step = static_cast<float>(SIMON_SHOW_MS + SIMON_GAP_MS);
			const int idx = static_cast<int>(simonTimer / step);
			const float phase = std::fmod(simonTimer, step);
			if (idx >= static_cast<int>(simonSeq.size())) { simonShowing = false; simonLit = -1; simonTimer = 0.f; lastPad = PadUnderPlayer(); return; }
			simonLit = (phase < SIMON_SHOW_MS) ? simonSeq[idx] : -1;
			if (simonLit >= 0 && simonLit != lastPad) sdlgf::AudioManager::GetInstance()->Play("bleep" + std::to_string(3 + simonLit), false, 0.5f);
			lastPad = simonLit;
			return;
		}
		// input phase: a pad counts once when the player steps onto it
		const int pad = PadUnderPlayer();
		if (pad < 0) { lastPad = -1; return; }
		if (pad == lastPad) return;
		lastPad = pad;
		if (!canInteract) return;
		sdlgf::AudioManager::GetInstance()->Play("bleep" + std::to_string(3 + pad), false, 0.55f);
		if (pad != simonSeq[simonPos]) { FailSimon(); return; }
		++simonPos;
		if (simonPos < static_cast<int>(simonSeq.size())) return;
		if (simonRound + 1 >= SIMON_ROUNDS) { FinishSimon(); return; }
		sdlgf::AudioManager::GetInstance()->Play("power_up3", false, 0.45f);
		StartSimonRound(simonRound + 1, 800.f);
	}

	// ---- minefield ---------------------------------------------------------------------------

	int SecretPuzzles::NumberAt(int col, int row) const {
		int n = 0;
		for (int dy = -1; dy <= 1; ++dy)
			for (int dx = -1; dx <= 1; ++dx) {
				const int c = col + dx, r = row + dy;
				if ((dx || dy) && c >= 0 && c < MINE_COLS && r >= 0 && r < MINE_ROWS && MINE_MAP[r][c]) ++n;
			}
		return n;
	}

	int SecretPuzzles::MineCellUnderPlayer(int& col, int& row) const {
		const auto c = player->GetCollider().lock();
		if (!c) return -1;
		const auto a = c->GetWorldAABB();
		const float cx = (a.minX + a.maxX) * 0.5f, cy = (a.minY + a.maxY) * 0.5f;
		const float fx = (cx - MINE_X0 * TILE) / TILE, fy = (cy - MINE_Y0 * TILE) / TILE;
		col = static_cast<int>(std::floor(fx)); row = static_cast<int>(std::floor(fy));
		if (col < 0 || col >= MINE_COLS || row < 0 || row >= MINE_ROWS) return -1;
		if (std::fmod(fx, 1.f) < 0.15f || std::fmod(fx, 1.f) > 0.85f) return -1;  // only the middle of a tile counts
		if (std::fmod(fy, 1.f) < 0.15f || std::fmod(fy, 1.f) > 0.85f) return -1;
		return row * MINE_COLS + col;
	}

	void SecretPuzzles::TeleportTo(float px, float py) {
		const auto c = player->GetCollider().lock();
		if (!c) return;
		const auto [ox, oy] = player->GetWorldPosition();
		const auto a = c->GetWorldAABB();
		const float dx = px - (a.minX + a.maxX) * 0.5f, dy = py - (a.minY + a.maxY) * 0.5f;
		player->SetLocalPosition(ox + dx, oy + dy);
	}

	void SecretPuzzles::RevealAt(int col, int row) {
		if (col < 0 || col >= MINE_COLS || row < 0 || row >= MINE_ROWS) return;
		if (MINE_MAP[row][col]) {
			if (mineDone) return;
			mineExploded[row][col] = true; mineExplodeTimer = 1.6f;
			sdlgf::AudioManager::GetInstance()->Play("hurt2", false, 0.5f);
			Tell(Tr(L"A mine. Back to the top row."));
			mineTeleportQueued = true;
			return;
		}
		if (mineRevealed[row][col]) return;
		mineRevealed[row][col] = true;
		if (!mineDone) sdlgf::AudioManager::GetInstance()->Play("open_inv", false, 0.25f);
		if (!mineDone && AllSafeRevealed()) {
			mineDone = true;
			sdlgf::AudioManager::GetInstance()->Play("power_up2", false, 0.6f);
			Tell(Tr(L"Mine seal lit."));
			SetGateOpen(gate1, simonDone && mineDone);
		}
	}

	bool SecretPuzzles::AllSafeRevealed() const {
		for (int r = 0; r < MINE_ROWS; ++r)
			for (int c = 0; c < MINE_COLS; ++c)
				if (!MINE_MAP[r][c] && !mineRevealed[r][c]) return false;
		return true;
	}

	void SecretPuzzles::ResetMinefield() {
		for (int r = 0; r < MINE_ROWS; ++r)
			for (int c = 0; c < MINE_COLS; ++c) { mineRevealed[r][c] = false; mineExploded[r][c] = false; }
	}

	void SecretPuzzles::UpdateMines(unsigned long long dt, bool canInteract) {
		if (mineExplodeTimer > 0.f) mineExplodeTimer = (std::max)(0.f, mineExplodeTimer - static_cast<float>(dt) / 1000.f);
		int col = 0, row = 0;
		if (MineCellUnderPlayer(col, row) >= 0 && canInteract) RevealAt(col, row);
		if (mineTeleportQueued) {
			mineTeleportQueued = false;
			TeleportTo(MINE_ENTRY_X, MINE_ENTRY_Y - 6.f);
		}
	}

	// ---- hanoi -------------------------------------------------------------------------------

	void SecretPuzzles::ReturnHeldDisk(bool announce) {
		if (heldDisk == 0) return;
		pegs[heldFrom >= 0 ? heldFrom : 0].push_back(heldDisk);
		heldDisk = 0; heldFrom = -1;
		if (announce) {
			sdlgf::AudioManager::GetInstance()->Play("card_snap2", false, 0.4f);
			Tell(Tr(L"The disc slides back to its peg."));
		}
	}

	void SecretPuzzles::UpdateHanoi(bool canInteract) {
		(void)canInteract;
		if (heldDisk == 0) return;
		const auto [px, py] = player->GetWorldPosition();
		const float cx = PEG[1].x * TILE + 8.f, cy = PEG[1].y * TILE + 8.f;
		if (std::hypot(px - cx, py - cy) > 130.f) ReturnHeldDisk(true);
	}

	// ---- shared ------------------------------------------------------------------------------

	void SecretPuzzles::Activate(const Target& t) {
		auto* audio = sdlgf::AudioManager::GetInstance();
		switch (t.kind) {
		case TargetKind::Plaque: Say(Tr(L"Shard of Glass"), plaques[t.index].lines); break;
		case TargetKind::Pedestal:
			if (simonDone) { Say(Tr(L"Colour Seat"), { Tr(L"The seal is lit. Nothing left to play.") }); break; }
			audio->Play("btn_click", false, 0.5f);
			StartSimonRound(simonRound, 300.f);
			break;
		case TargetKind::Peg: {
			if (hanoiDone) { Say(Tr(L"Data Peg"), { Tr(L"The eastern gate is already open.") }); break; }
			auto& peg = pegs[t.index];
			if (heldDisk == 0) {
				if (peg.empty()) { audio->Play("error", false, 0.3f); break; }
				heldDisk = peg.back(); heldFrom = static_cast<int>(t.index); peg.pop_back();
				audio->Play("btn_click", false, 0.5f);
			} else {
				if (!peg.empty() && peg.back() < heldDisk) { audio->Play("error", false, 0.35f); Tell(Tr(L"A larger disc cannot rest on a smaller one.")); break; }
				peg.push_back(heldDisk); heldDisk = 0; heldFrom = -1;
				audio->Play("card_snap1", false, 0.5f);
				if (pegs[2].size() == HANOI_DISCS) {
					hanoiDone = true;
					audio->Play("power_up2", false, 0.6f);
					Tell(Tr(L"The eastern gate opens."));
					SetGateOpen(gate2, true);
				}
			}
			break;
		}
		}
	}

	void SecretPuzzles::Update(unsigned long long dt, bool canInteract) {
		UpdateSimon(dt, canInteract);
		UpdateMines(dt, canInteract);
		UpdateHanoi(canInteract);

		nearTarget = -1;
		if (!canInteract) return;
		const auto [px, py] = player->GetWorldPosition();
		float best = REACH;
		for (size_t i = 0; i < targets.size(); ++i) {
			const float d = std::hypot(px - targets[i].x, py - targets[i].y);
			if (d <= best) { best = d; nearTarget = static_cast<int>(i); }
		}
		if (nearTarget < 0) return;
		auto* in = sdlgf::InputManager::GetInstance();
		const int key = SettingsManager::GetInstance()->GetKeybind("INTERACT");
		if (in->KeyDown(key)) { in->ConsumeKey(key); Activate(targets[nearTarget]); }
	}

	// ---- drawing -----------------------------------------------------------------------------

	void SecretPuzzles::DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt) {
		sprite->SetSrcRect({ static_cast<LONG>(frame * 16), 0, static_cast<LONG>(frame * 16 + 16), 32 });
		sprite->SetPosition(x, y - 16.f);
		sprite->Begin(); sprite->Draw(camera, dt); sprite->End();
	}
	void SecretPuzzles::DrawFrame(int frame, int cellX, int cellY, const sdlgf::Camera& camera, unsigned long long dt) {
		DrawFrameAt(frame, cellX * TILE, cellY * TILE, camera, dt);
	}

	void SecretPuzzles::DrawDigit(int value, float x, float y, sdlgf::Color colour, const sdlgf::Camera& camera, float scale) {
		if (value < 0) value = 0;
		if (value > 9) value = 9;
		const float px = 2.f * scale;
		for (int row = 0; row < 5; ++row)
			for (int col = 0; col < 3; ++col)
				if (GLYPH[value][row] & (0b100 >> col))
					gd->DrawRectangle(camera, x + col * px, y + row * px, px, px, colour, true);
	}

	void SecretPuzzles::DrawPads(const sdlgf::Camera& camera, unsigned long long dt) {
		static const sdlgf::Color BASE[4] = { 0xFFC8322A, 0xFF4F9E2A, 0xFF1F6FD0, 0xFFD8A81E };   // red, green, blue, gold
		static const sdlgf::Color LIT[4] = { 0xFFFF7A62, 0xFF9CE85A, 0xFF5FB4FF, 0xFFFFE27A };
		for (int i = 0; i < 4; ++i) {
			const float x = PAD_X[i] * TILE, y = PAD_Y0 * TILE, s = 32.f;
			const bool lit = (simonLit == i) || (simonWrongFlash > 0.f) || (simonShowing && simonLit == i);
			const sdlgf::Color fill = lit ? LIT[i] : BASE[i];
			gd->DrawRectangle(camera, x + 1.f, y + 1.f, s - 2.f, s - 1.f, 0xC0000000, true);
			gd->SetAlphaBlending(true);
			gd->DrawRectangle(camera, x + 2.f, y + 2.f, s - 4.f, s - 3.f, fill, true);
			gd->SetAlphaBlending(false);
			gd->DrawRectangle(camera, x + 2.f, y + 2.f, s - 4.f, s - 3.f, lit ? 0xFFFFFFFF : 0xFF2A2A2A, false);
			// the pad sits flush on the grass: no depth node needed, it is painted with the ground
		}
	}

	void SecretPuzzles::DrawMinefield(const sdlgf::Camera& camera) {
		for (int r = 0; r < MINE_ROWS; ++r) {
			for (int c = 0; c < MINE_COLS; ++c) {
				const float x = (MINE_X0 + c) * TILE, y = (MINE_Y0 + r) * TILE;
				if (!mineRevealed[r][c] && !mineExploded[r][c]) {
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 14.f, 0xFF4E6B3A, true);
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 2.f, 0xFF6E8F52, true);
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 14.f, 0xFF2C3F22, false);
				} else if (mineExploded[r][c] && !mineDone) {
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 14.f, 0xFF7A1E14, true);
					gd->DrawRectangle(camera, x + 3.f, y + 3.f, 10.f, 10.f, 0xFFE0402A, false);
				} else {
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 14.f, 0xFF33512A, true);
					gd->DrawRectangle(camera, x + 1.f, y + 1.f, 14.f, 14.f, 0xFF22381C, false);
					const int n = NumberAt(c, r);
					if (n > 0) DrawDigit(n, x + 5.f, y + 3.f, NUM_COLOUR[n], camera, 1.f);
				}
			}
		}
	}

	void SecretPuzzles::DrawPegs(const sdlgf::Camera& camera, unsigned long long dt) {
		for (int i = 0; i < 3; ++i) {
			const float x = PEG[i].x * TILE, y = PEG[i].y * TILE;
			// pedestal + post
			gd->DrawRectangle(camera, x + 1.f, y + 8.f, 14.f, 8.f, 0xFF6E5440, true);
			gd->DrawRectangle(camera, x + 1.f, y + 8.f, 14.f, 2.f, 0xFF9C7A5C, true);
			gd->DrawRectangle(camera, x + 7.f, y - 40.f, 2.f, 48.f, 0xFF9C7A5C, true);
			// discs, widest at the bottom
			for (size_t k = 0; k < pegs[i].size(); ++k) {
				const int size = pegs[i][k];
				const float w = 6.f + size * 2.2f;
				const float dy = y + 6.f - (k + 1) * 6.f;
				gd->DrawRectangle(camera, x + 8.f - w * 0.5f, dy, w, 5.f, 0xFFB8763A, true);
				gd->DrawRectangle(camera, x + 8.f - w * 0.5f, dy, w, 1.f, 0xFFE0A868, true);
			}
		}
		(void)dt;
	}

	void SecretPuzzles::DrawHeldDisk(float x, float y, const sdlgf::Camera& camera, unsigned long long dt) {
		if (heldDisk == 0) return;
		const float w = 6.f + heldDisk * 2.2f;
		gd->DrawRectangle(camera, x - w * 0.5f, y - 18.f, w, 5.f, 0xFFB8763A, true);
		gd->DrawRectangle(camera, x - w * 0.5f, y - 18.f, w, 1.f, 0xFFE0A868, true);
		(void)dt;
	}

	void SecretPuzzles::Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime) {
		const sdlgf::Camera* cam = &camera;
		// gates
		auto gate = [&](const Gate& g, int lampFrameA, int lampFrameB) {
			const bool beam = !g.open;
			const float by = g.y, gateX0 = g.x0, gateX1 = g.x1, gateY = g.y / 16.f;
			const bool vertical = false;
			const Cell pa = g.postA, pb = g.postB;
			add(CellDepth(pa.y), [=, this]() { DrawFrame(vertical ? POST_T_ON : POST_L_ON, pa.x, pa.y, *cam, deltaTime); });
			add(CellDepth(pb.y), [=, this]() { DrawFrame(vertical ? POST_B_ON : POST_R_ON, pb.x, pb.y, *cam, deltaTime); });
			if (beam) {
				for (float x = gateX0; x < gateX1; x += TILE)
					add(CellDepth(gateY), [=, this]() { DrawFrameAt(BEAM_H, x, by, *cam, deltaTime); });
			}
		};
		gate(gate1, 0, 0);
		gate(gate2, 0, 0);
		// lock lamps on gate 1
		// (the seal lamps sit inside the barrier, so they vanish with it: an open doorway must stay clear)
		if (!gate1.open) add(CellDepth(GATE1_LAMP_A.y) + 0.5f, [=, this]() {
			DrawFrame(simonDone ? LAMP_ON : LAMP_OFF, GATE1_LAMP_A.x, GATE1_LAMP_A.y, *cam, deltaTime);
			DrawFrame(mineDone ? LAMP_ON : LAMP_OFF, GATE1_LAMP_B.x, GATE1_LAMP_B.y, *cam, deltaTime);
		});
		// plaques and pedestal
		for (const auto& p : plaques) add(CellDepth(p.cell.y), [=, this]() { DrawFrame(SHARD, p.cell.x, p.cell.y, *cam, deltaTime); });
		add(CellDepth(SIMON_PEDESTAL.y), [=, this]() { DrawFrame(simonDone ? RESET_NODE : LEVER_OFF, SIMON_PEDESTAL.x, SIMON_PEDESTAL.y, *cam, deltaTime); });
		// flat puzzle surfaces
		add(UNDER, [=, this]() { DrawPads(*cam, deltaTime); });
		add(UNDER, [=, this]() { DrawMinefield(*cam); });
		add(UNDER, [=, this]() { DrawPegs(*cam, deltaTime); });
		const auto [px, py] = player->GetWorldPosition();
		if (heldDisk != 0) add(py + 64.f, [=, this]() { DrawHeldDisk(px, py, *cam, deltaTime); });
	}

	void SecretPuzzles::DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime) {
		if (nearTarget < 0 || !uiCamera || !worldCamera) return;
		const Target& t = targets[nearTarget];
		const float zoom = worldCamera->GetZoom();
		const float uiX = (t.x - worldCamera->GetPosition().x) * zoom;
		const float uiY = (t.y - worldCamera->GetPosition().y) * zoom;
		fontSprite->Begin();
		fontSprite->SetText(SettingsManager::GetInstance()->GetKeybindDisplayName("INTERACT"));
		fontSprite->SetScale(zoom);
		fontSprite->SetColor(0xFFFFFFFF);
		fontSprite->SetOutline(true, 0xFF000000);
		fontSprite->SetPosition(uiX - fontSprite->GetWidth() * zoom / 2.f, uiY - 30.f * zoom - fontSprite->GetHeight() * zoom / 2.f);
		fontSprite->Draw(*uiCamera, deltaTime);
		fontSprite->End();
	}

	// ---- saving ------------------------------------------------------------------------------

	void SecretPuzzles::Save(nlohmann::json& out) const {
		nlohmann::json j;
		j["simonDone"] = simonDone;
		j["simonRound"] = simonRound;
		j["mineDone"] = mineDone;
		j["hanoiDone"] = hanoiDone;
		j["gate1"] = gate1.open;
		j["gate2"] = gate2.open;
		j["pegs"] = nlohmann::json::array();
		for (size_t i = 0; i < pegs.size(); ++i) {
			nlohmann::json a = nlohmann::json::array();
			for (int d : pegs[i]) a.push_back(d);
			if (heldDisk != 0 && static_cast<int>(i) == (heldFrom >= 0 ? heldFrom : 0)) a.push_back(heldDisk);   // saved as if put back
			j["pegs"].push_back(a);
		}
		j["mineRevealed"] = nlohmann::json::array();
		for (int r = 0; r < MINE_ROWS; ++r) { nlohmann::json a = nlohmann::json::array(); for (int c = 0; c < MINE_COLS; ++c) a.push_back(mineRevealed[r][c]); j["mineRevealed"].push_back(a); }
		out["secretPuzzles"] = std::move(j);
	}

	void SecretPuzzles::Restore(const nlohmann::json& in) {
		if (!in.contains("secretPuzzles")) return;
		const auto& j = in["secretPuzzles"];
		simonDone = j.value("simonDone", false);
		simonRound = j.value("simonRound", 0);
		mineDone = j.value("mineDone", false);
		hanoiDone = j.value("hanoiDone", false);
		if (j.contains("pegs") && j["pegs"].is_array()) {
			for (size_t i = 0; i < pegs.size() && i < j["pegs"].size(); ++i) {
				pegs[i].clear();
				for (const auto& d : j["pegs"][i]) pegs[i].push_back(d.get<int>());
				std::sort(pegs[i].begin(), pegs[i].end(), std::greater<int>());   // back() is the top
			}
		}
		heldDisk = 0; heldFrom = -1;
		simonArmed = false;
		if (j.contains("mineRevealed") && j["mineRevealed"].is_array()) {
			for (int r = 0; r < MINE_ROWS && r < static_cast<int>(j["mineRevealed"].size()); ++r)
				for (int c = 0; c < MINE_COLS && c < static_cast<int>(j["mineRevealed"][r].size()); ++c)
					mineRevealed[r][c] = j["mineRevealed"][r][c].get<bool>();
		}
		for (int r = 0; r < MINE_ROWS; ++r) for (int c = 0; c < MINE_COLS; ++c) mineExploded[r][c] = false;
		SetGateOpen(gate1, simonDone && mineDone);
		SetGateOpen(gate2, hanoiDone);
		if (simonDone) { simonShowing = false; simonLit = -1; }
	}
}
