#include "pch.h"
#include "SettingsManager.h"
#include "LocalizationManager.h"
#include "AIHubPuzzles.h"
#include "AIHubPuzzleData.h"
#include "PopupManager.h"
#include <algorithm>
#include <cmath>

namespace {
	constexpr float SLIDE_MS = 170.f;      // how long a pushed crate takes to slide one tile
	constexpr float PUSH_DELAY_MS = 230.f; // lean on a crate this long before it moves
	constexpr float REACH = 34.f;          // interaction distance from the player's position
	constexpr float UNDER = -100000.f;     // depth for flat things that actors always walk over
	float Overlap(float a0, float a1, float b0, float b1) { return (std::min)(a1, b1) - (std::max)(a0, b0); }

	// aihubprops.png: 16x32 frames, 16x16 props use the lower half (same layout as puzzleprops.png)
	enum Frame {
		CRATE = 0, CRATE_TWIN, PLATE, PLATE_ON, PLATE_TWIN, PLATE_TWIN_ON, RESET_NODE, LECTERN, LECTERN_TRUE, LECTERN_FALSE,
		LEDGER_L, LEDGER_R, PAD_L, PAD_R, PAD_SENT_L, PAD_SENT_R, PAD_WRONG_L, PAD_WRONG_R, CRATE_B, CRATE_TWIN_B
	};
	using namespace Demo::AIHubPuzzleData;
}

namespace Demo {

	std::shared_ptr<sdlgf::RectangleCollider> AIHubPuzzles::MakeCollider(float x, float y, float w, float h) {
		auto c = std::make_shared<sdlgf::RectangleCollider>(tm, w, h, x, y);
		cm->Add(c);
		return c;
	}

	float AIHubPuzzles::LeftX(float u) const { return (static_cast<float>(MIR_LEFT_X0) - u) * TILE; }
	float AIHubPuzzles::RightX(float u) const { return (static_cast<float>(MIR_RIGHT_X0) + u) * TILE; }

	void AIHubPuzzles::Init(Game* g, sdlgf::GraphicsDevice* device, sdlgf::Camera* camera, std::shared_ptr<Player> p,
		std::shared_ptr<sdlgf::TransformManager> transforms, std::shared_ptr<sdlgf::ColliderManager> colliders, std::shared_ptr<sdlgf::Font> font)
	{
		game = g;
		gd = device;
		worldCamera = camera;
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);
		player = std::move(p);
		tm = std::move(transforms);
		cm = std::move(colliders);
		propsTex = gd->GetAssets().GetTexture(L"assets/aihubprops.png");
		propsSprite = std::make_shared<sdlgf::StaticSprite>(propsTex);
		propsSprite->SetOrigin(0.f, 0.f);

		auto cellColliderAt = [this](float cx, float cy, float w = 16.f) {
			furniture.push_back(MakeCollider(cx - 8.f, cy - 8.f, w, 16.f));
		};

		// ---- 0. Mirror Sanctum ---------------------------------------------------------------
		const auto& cs = MirCrates();
		const auto& os = MirTwinOffsets();
		for (size_t i = 0; i < cs.size(); ++i) {
			Crate c;
			c.start = c.cell = { cs[i].x, cs[i].y };
			c.off = { os[i].x, os[i].y };
			c.u = static_cast<float>(c.cell.x);
			c.v = static_cast<float>(c.cell.y);
			c.col = MakeCollider(LeftX(c.u), static_cast<float>((MIR_Y0 + c.cell.y) * TILE), 16.f, 16.f);
			crates.push_back(std::move(c));
		}
		for (const auto& c : MirPlatesLeft()) plateL.push_back({ c.x, c.y });
		for (const auto& c : MirPlatesRight()) plateR.push_back({ c.x, c.y });
		pressedL.assign(plateL.size(), false);
		pressedR.assign(plateR.size(), false);
		cellColliderAt(MIR_RESET_X, MIR_RESET_Y);
		cellColliderAt(MIR_PLAQUE_X, MIR_PLAQUE_Y);
		targets.push_back({ Kind::MirReset, 0, MIR_RESET_X, MIR_RESET_Y });
		targets.push_back({ Kind::MirPlaque, 0, MIR_PLAQUE_X, MIR_PLAQUE_Y });

		// ---- 1. Reading Hall -----------------------------------------------------------------
		for (int i = 0; i < 6; ++i) {
			cellColliderAt(SCROLL_X[i], SCROLL_Y);
			targets.push_back({ Kind::Scroll, i, SCROLL_X[i], SCROLL_Y });
		}
		cellColliderAt(LEDGER_X, LEDGER_Y, 32.f);
		targets.push_back({ Kind::Ledger, 0, LEDGER_X + 8.f, LEDGER_Y });
		cellColliderAt(READ_PLAQUE_X, READ_PLAQUE_Y);
		targets.push_back({ Kind::ReadPlaque, 0, READ_PLAQUE_X, READ_PLAQUE_Y });

		// ---- 2. Echo Auditorium --------------------------------------------------------------
		for (int i = 0; i < 4; ++i) targets.push_back({ Kind::Pad, i, PAD_X[i] + 8.f, PAD_Y });
		cellColliderAt(ECHO_PLAQUE_X, ECHO_PLAQUE_Y);
		targets.push_back({ Kind::EchoPlaque, 0, ECHO_PLAQUE_X, ECHO_PLAQUE_Y });

		MirRefresh();
	}

	// ---- mirror logic --------------------------------------------------------------------------

	bool AIHubPuzzles::CellFree(const Cell& c, const sdlgf::RectangleCollider* ignore) const {
		const sdlgf::ICollider::AABB cell = { c.x * TILE + 1.f, c.y * TILE + 1.f, c.x * TILE + 15.f, c.y * TILE + 15.f };
		const auto playerCol = player->GetCollider().lock();
		for (const auto& other : cm->GetAllColliders()) {
			if (other.get() == ignore || other == playerCol) continue;
			if (other->GetWorldAABB().Overlaps(cell)) return false;
		}
		return true;
	}

	// A board cell is blocked if it is off the board, holds an obstacle, or holds another crate (or twin).
	bool AIHubPuzzles::MirBlocked(const Cell& c, bool twinSide, int ignore) const {
		if (c.x < 0 || c.x >= MIR_W || c.y < 0 || c.y >= MIR_H) return true;
		for (const auto& o : twinSide ? MirRightObstacles() : MirLeftObstacles()) if (o.x == c.x && o.y == c.y) return true;
		for (size_t i = 0; i < crates.size(); ++i) {
			if (static_cast<int>(i) == ignore) continue;
			const Cell o = twinSide ? Cell{ crates[i].cell.x + crates[i].off.x, crates[i].cell.y + crates[i].off.y } : crates[i].cell;
			if (o.x == c.x && o.y == c.y) return true;
		}
		return false;
	}

	void AIHubPuzzles::MirRefresh() {
		for (size_t k = 0; k < plateL.size(); ++k) {
			bool on = false;
			for (const auto& c : crates) if (!c.moving && c.cell.x == plateL[k].x && c.cell.y == plateL[k].y) on = true;
			if (on && !pressedL[k]) sdlgf::AudioManager::GetInstance()->Play("open_inv", false, 0.35f);
			pressedL[k] = on;
		}
		for (size_t k = 0; k < plateR.size(); ++k) {
			bool on = false;
			for (const auto& c : crates) if (!c.moving && c.cell.x + c.off.x == plateR[k].x && c.cell.y + c.off.y == plateR[k].y) on = true;
			if (on && !pressedR[k]) sdlgf::AudioManager::GetInstance()->Play("open_inv", false, 0.35f);
			pressedR[k] = on;
		}
		const bool all = std::all_of(pressedL.begin(), pressedL.end(), [](bool b) { return b; })
			&& std::all_of(pressedR.begin(), pressedR.end(), [](bool b) { return b; });
		if (all && !solved[0]) Solve(0, Tr(L"Every crate and every reflection is home. The glass clears. The Mirror Key unlocks."));
	}

	void AIHubPuzzles::MirReset() {
		for (auto& c : crates) {
			c.moving = false;
			c.pushMs = 0;
			c.cell = c.start;
			c.u = static_cast<float>(c.start.x);
			c.v = static_cast<float>(c.start.y);
			c.col->SetLocalPosition(LeftX(c.u), static_cast<float>((MIR_Y0 + c.start.y) * TILE));
		}
		MirRefresh();
	}

	void AIHubPuzzles::MirUpdate(unsigned long long dt, bool canInteract) {
		auto* in = sdlgf::InputManager::GetInstance();
		auto* settings = SettingsManager::GetInstance();

		// Pushing needs a single held direction: diagonals would let a crate be shoved by grazing it.
		int dx = 0, dy = 0;
		if (canInteract && !solved[0]) {
			const int hx = (in->KeyPress(settings->GetKeybind("MOVE_RIGHT")) ? 1 : 0) - (in->KeyPress(settings->GetKeybind("MOVE_LEFT")) ? 1 : 0);
			const int hy = (in->KeyPress(settings->GetKeybind("MOVE_DOWN")) ? 1 : 0) - (in->KeyPress(settings->GetKeybind("MOVE_UP")) ? 1 : 0);
			if ((hx != 0) != (hy != 0)) { dx = hx; dy = hy; }
		}
		const auto playerCol = player->GetCollider().lock();
		const auto pa = playerCol->GetWorldAABB();
		constexpr float GAP = 2.f;

		for (size_t i = 0; i < crates.size(); ++i) {
			auto& b = crates[i];
			if (b.moving) {
				b.t = (std::min)(1.f, b.t + static_cast<float>(dt) / SLIDE_MS);
				const float k = b.t * b.t * (3.f - 2.f * b.t);
				b.u = b.fromU + (b.toU - b.fromU) * k;
				b.v = b.fromV + (b.toV - b.fromV) * k;
				b.col->SetLocalPosition(LeftX(b.u), static_cast<float>(MIR_Y0 * TILE) + b.v * TILE);
				if (b.t >= 1.f) b.moving = false;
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

			// A world push (dx, dy) is the board step (-dx, dy): the player's side is mirrored across the divider.
			const Cell next{ b.cell.x - dx, b.cell.y + dy };
			const Cell nextTwin{ next.x + b.off.x, next.y + b.off.y };
			if (MirBlocked(next, false, static_cast<int>(i)) || MirBlocked(nextTwin, true, static_cast<int>(i))) continue;
			if (!CellFree({ MIR_LEFT_X0 - next.x, MIR_Y0 + next.y }, b.col.get())) continue;
			b.moving = true;
			b.t = 0.f;
			b.fromU = b.u; b.fromV = b.v;
			b.toU = static_cast<float>(next.x); b.toV = static_cast<float>(next.y);
			b.cell = next;     // the board model switches at the start of the slide so nothing can slip into the cell
		}
		MirRefresh();
	}

	// ---- shared logic --------------------------------------------------------------------------

	void AIHubPuzzles::Solve(int room, const std::wstring& message) {
		solved[room] = true;
		sdlgf::AudioManager::GetInstance()->Play("hack_success", false, 0.5f);
		Tell(message);
		if (onSolved) onSolved(room);
	}

	void AIHubPuzzles::SetSolved(int room) {
		solved[room] = true;
		if (room == 0) {
			// Put every crate on a plate whose twin lands on a twin plate (first pairing that works).
			std::vector<size_t> perm(plateL.size());
			for (size_t i = 0; i < perm.size(); ++i) perm[i] = i;
			do {
				bool ok = perm.size() == crates.size();
				for (size_t i = 0; ok && i < crates.size(); ++i) {
					const Cell tw{ plateL[perm[i]].x + crates[i].off.x, plateL[perm[i]].y + crates[i].off.y };
					ok = std::any_of(plateR.begin(), plateR.end(), [&](const Cell& p) { return p.x == tw.x && p.y == tw.y; });
				}
				if (!ok) continue;
				for (size_t i = 0; i < crates.size(); ++i) {
					auto& c = crates[i];
					c.cell = plateL[perm[i]]; c.moving = false;
					c.u = static_cast<float>(c.cell.x); c.v = static_cast<float>(c.cell.y);
					c.col->SetLocalPosition(LeftX(c.u), static_cast<float>((MIR_Y0 + c.cell.y) * TILE));
				}
				break;
			} while (std::next_permutation(perm.begin(), perm.end()));
			MirRefresh();
		}
		else if (room == 1) {
			for (int i = 0; i < 6; ++i) marks[i] = SCROLL_TRUE[i] ? 1 : 2;
		}
		else {
			round = 3;
		}
	}

	void AIHubPuzzles::Update(unsigned long long dt, bool canInteract) {
		wrongMs = (std::max)(0.f, wrongMs - static_cast<float>(dt));
		pulseMs += static_cast<float>(dt);
		MirUpdate(dt, canInteract);

		// The crate the player stands next to, so its reflection can be pointed out on the far side of the glass
		focusCrate = -1;
		if (!solved[0]) {
			const auto [fx, fy] = player->GetWorldPosition();
			float bestD = 30.f;
			for (size_t i = 0; i < crates.size(); ++i) {
				const float d = std::hypot(fx - (LeftX(crates[i].u) + 8.f), fy - (static_cast<float>(MIR_Y0 * TILE) + crates[i].v * TILE + 8.f));
				if (d < bestD) { bestD = d; focusCrate = static_cast<int>(i); }
			}
		}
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
		if (in->KeyDown(key)) {
			in->ConsumeKey(key);
			Activate(targets[nearTarget]);
		}
	}

	void AIHubPuzzles::Activate(const Target& t) {
		auto* audio = sdlgf::AudioManager::GetInstance();
		switch (t.kind) {
		case Kind::MirReset: {
			if (solved[0]) { Say(Tr(L"Reset Node"), { Tr(L"The glass is already clear. Nothing to reset.") }); break; }
			const auto pa = player->GetCollider().lock()->GetWorldAABB();
			for (const auto& c : crates) {
				const float x = LeftX(static_cast<float>(c.start.x)), y = static_cast<float>((MIR_Y0 + c.start.y) * TILE);
				if (pa.Overlaps({ x - 4.f, y - 4.f, x + 20.f, y + 20.f })) {
					audio->Play("error", false, 0.3f);
					Say(Tr(L"Reset Node"), { Tr(L"Something is standing where a crate would land. Step aside and try again.") });
					return;
				}
			}
			MirReset();
			audio->Play("checkpoint", false, 0.4f);
			Tell(Tr(L"The crates, and their reflections, snap back to their start positions."));
			break;
		}
		case Kind::MirPlaque:
			Say(Tr(L"Etched Glass"), {
				Tr(L"Every crate on this side has a reflection on the other. Push one, and its reflection moves the mirrored way: you push left, it slides right."),
				Tr(L"Both sides must be solved at once. Park each crate on a silver plate and each reflection on a gold one."),
				Tr(L"The two sides have different obstacles. Something that looks free here may be blocked there." ),
				Tr(L"Jammed? The reset node on the near wall puts everything back.") });
			break;
		case Kind::Scroll:
			AskScroll(t.index);
			break;
		case Kind::ReadPlaque:
			Say(Tr(L"Reading Hall Notice"), {
				Tr(L"Each scroll is either truthful, and then what it says is so, or lying, and then it is not."),
				Tr(L"Walk up to a scroll and interact to read it. Then mark it truthful or lying, or cancel to leave your mark as it was."),
				Tr(L"When all six are marked, show the ledger at the centre of the hall. It only accepts a set that contradicts nothing.") });
			break;
		case Kind::Ledger: {
			if (solved[1]) { Say(Tr(L"The Ledger"), { Tr(L"Every entry agrees. The Scriptorium has nothing more to correct.") }); break; }
			if (std::any_of(std::begin(marks), std::end(marks), [](int m) { return m == 0; })) {
				audio->Play("error", false, 0.3f);
				Say(Tr(L"The Ledger"), { Tr(L"Some scrolls are still unmarked. The ledger will not file a partial reading.") });
				break;
			}
			bool ok = true;
			for (int i = 0; i < 6; ++i) ok = ok && ((marks[i] == 1) == SCROLL_TRUE[i]);
			if (ok) Solve(1, Tr(L"The ledger closes with a satisfied thud. The Script Key unlocks."));
			else {
				audio->Play("error", false, 0.3f);
				Say(Tr(L"The Ledger"), { Tr(L"Rejected. At least one verdict contradicts another. Read the scrolls again.") });
			}
			break;
		}
		case Kind::EchoPlaque:
			Say(Tr(L"Auditorium Notice"), {
				Tr(L"A conversation has been cut into four messages and scattered over the pads. Each pad holds one."),
				Tr(L"Step onto a pad and press interact to send it. Send all four in the order they were said."),
				Tr(L"Send one out of order and the thread tangles and the pads reset. Restore three threads to be heard.") });
			break;
		case Kind::Pad: {
			if (solved[2]) { Say(Tr(L"Echo Pad"), { Tr(L"Every thread is restored. The pad hums, satisfied.") }); break; }
			const int pad = t.index;
			if (std::find(sent.begin(), sent.end(), pad) != sent.end()) { Say(Tr(L"Echo Pad"), { Tr(L"This message is already sent.") }); break; }
			const int msg = PAD_PERM[round][pad];
			Say(msg % 2 == 0 ? Tr(L"Visitor") : Tr(L"Echo"), { Tr(ChatMessage(round, msg)) });
			if (msg != static_cast<int>(sent.size())) {
				audio->Play("error", false, 0.3f);
				sent.clear();
				wrongMs = 700.f;
				Tell(Tr(L"Out of order. The thread tangles and the pads reset."));
				break;
			}
			sent.push_back(pad);
			audio->Play("open_inv", false, 0.4f);
			if (sent.size() == 4) {
				sent.clear();
				++round;
				if (round >= 3) Solve(2, Tr(L"All three threads restored. The Echo Key unlocks."));
				else Tell(Tr(L"Thread restored. A new conversation scatters across the pads."));
			}
			break;
		}
		}
	}

	// Reading a scroll: its statement, your current verdict, and a choice (the same popup the save points use).
	void AIHubPuzzles::AskScroll(int i) {
		static const wchar_t* ROMAN[6] = { L"I", L"II", L"III", L"IV", L"V", L"VI" };
		const std::wstring title = Tr(L"Scroll ") + ROMAN[i];
		if (solved[1]) { Say(title, { Tr(LogicStatement(i)) }); return; }
		const std::wstring current = marks[i] == 1 ? Tr(L"Your mark: truthful") : marks[i] == 2 ? Tr(L"Your mark: lying") : Tr(L"Your mark: none yet");
		const std::wstring message = Tr(LogicStatement(i)) + L"\n\n" + current;
		auto set = [this, i](int mark) {
			marks[i] = mark;
			sdlgf::AudioManager::GetInstance()->Play("open_inv", false, 0.4f);
		};
		PopupManager::GetInstance()->Show("basic_blackwhite", title, message, {
			{ Tr(L"Truthful"), [set]() { set(1); } },
			{ Tr(L"Lying"), [set]() { set(2); } },
			{ Tr(L"Cancel"), nullptr } });
	}

	// ---- drawing -------------------------------------------------------------------------------

	void AIHubPuzzles::DrawUI(sdlgf::Camera* uiCamera, unsigned long long deltaTime) {
		if (nearTarget < 0 || !uiCamera || !worldCamera || !fontSprite) return;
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

	void AIHubPuzzles::DrawFrameAt(int frame, float x, float y, const sdlgf::Camera& camera, unsigned long long dt) {
		propsSprite->SetSrcRect({ frame * 16, 0, frame * 16 + 16, 32 });
		propsSprite->SetPosition(x, y - 16.f);    // frames are 32 tall; the prop sits in the lower half
		propsSprite->Begin();
		propsSprite->Draw(camera, dt);
		propsSprite->End();
	}

	void AIHubPuzzles::Collect(const DepthAdder& add, const sdlgf::Camera& camera, unsigned long long deltaTime) {
		const sdlgf::Camera* cam = &camera;
		auto draw = [this, cam, deltaTime](int frame, float x, float y) { DrawFrameAt(frame, x, y, *cam, deltaTime); };
		auto cellTop = [](float centre) { return centre - 8.f; };

		// Mirror Sanctum: plates under everything, crates and their twins sorted like the player
		for (size_t k = 0; k < plateL.size(); ++k) {
			const bool on = pressedL[k];
			const float x = static_cast<float>((MIR_LEFT_X0 - plateL[k].x) * TILE), y = static_cast<float>((MIR_Y0 + plateL[k].y) * TILE);
			add(UNDER, [=]() { draw(on ? PLATE_ON : PLATE, x, y); });
		}
		for (size_t k = 0; k < plateR.size(); ++k) {
			const bool on = pressedR[k];
			const float x = static_cast<float>((MIR_RIGHT_X0 + plateR[k].x) * TILE), y = static_cast<float>((MIR_Y0 + plateR[k].y) * TILE);
			add(UNDER, [=]() { draw(on ? PLATE_TWIN_ON : PLATE_TWIN, x, y); });
		}
		// Pair I wears one pip and pair II two, on the crate and on its reflection. The crate you stand next to blinks a
		// frame around itself and around its reflection, so you can see which one answers.
		const bool blink = std::fmod(pulseMs, 700.f) < 450.f;
		for (size_t i = 0; i < crates.size(); ++i) {
			const auto& c = crates[i];
			const float y = static_cast<float>(MIR_Y0 * TILE) + c.v * TILE;
			const float lx = LeftX(c.u);
			const float tx = RightX(c.u + static_cast<float>(c.off.x)), ty = static_cast<float>(MIR_Y0 * TILE) + (c.v + static_cast<float>(c.off.y)) * TILE;
			const bool second = (i % 2) == 1;
			const bool focus = blink && static_cast<int>(i) == focusCrate;
			auto ring = [this, cam, focus](float rx, float ry) {
				if (!focus) return;
				constexpr sdlgf::Color C = 0xFFFFD541;   // AAP-64 yellow
				gd->DrawRectangle(*cam, rx - 1.f, ry - 1.f, 18.f, 1.f, C, true);
				gd->DrawRectangle(*cam, rx - 1.f, ry + 16.f, 18.f, 1.f, C, true);
				gd->DrawRectangle(*cam, rx - 1.f, ry, 1.f, 16.f, C, true);
				gd->DrawRectangle(*cam, rx + 16.f, ry, 1.f, 16.f, C, true);
			};
			add(y, [=]() { draw(second ? CRATE_B : CRATE, lx, y); });
			add(y + 0.5f, [=]() { ring(lx, y); });
			add(ty, [=]() { draw(second ? CRATE_TWIN_B : CRATE_TWIN, tx, ty); });
			add(ty + 0.5f, [=]() { ring(tx, ty); });
		}
		add(MIR_RESET_Y - 8.f, [=]() { draw(RESET_NODE, cellTop(MIR_RESET_X), cellTop(MIR_RESET_Y)); });
		add(MIR_PLAQUE_Y - 8.f, [=]() { draw(LECTERN, cellTop(MIR_PLAQUE_X), cellTop(MIR_PLAQUE_Y)); });

		// Reading Hall
		for (int i = 0; i < 6; ++i) {
			const int m = marks[i];
			add(SCROLL_Y - 8.f, [=]() { draw(m == 0 ? LECTERN : m == 1 ? LECTERN_TRUE : LECTERN_FALSE, SCROLL_X[i] - 8.f, SCROLL_Y - 8.f); });
		}
		add(LEDGER_Y - 8.f, [=]() { draw(LEDGER_L, LEDGER_X - 8.f, LEDGER_Y - 8.f); draw(LEDGER_R, LEDGER_X + 8.f, LEDGER_Y - 8.f); });
		add(READ_PLAQUE_Y - 8.f, [=]() { draw(LECTERN, cellTop(READ_PLAQUE_X), cellTop(READ_PLAQUE_Y)); });

		// Echo Auditorium: pads are flat, so they sort under the player
		for (int i = 0; i < 4; ++i) {
			const bool sentNow = std::find(sent.begin(), sent.end(), i) != sent.end() || solved[2];
			const bool wrong = wrongMs > 0.f;
			add(UNDER, [=]() {
				const int f = wrong ? PAD_WRONG_L : sentNow ? PAD_SENT_L : PAD_L;
				draw(f, PAD_X[i] - 8.f, PAD_Y - 8.f);
				draw(f + 1, PAD_X[i] + 8.f, PAD_Y - 8.f);
			});
		}
		add(ECHO_PLAQUE_Y - 8.f, [=]() { draw(LECTERN, cellTop(ECHO_PLAQUE_X), cellTop(ECHO_PLAQUE_Y)); });
	}
}
