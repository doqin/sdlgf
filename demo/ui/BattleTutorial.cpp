#include "pch.h"
#include "BattleTutorial.h"
#include "LocalizationManager.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace Demo {

	// Panel rows in assets/tutorial-notext.png (192px wide sheet). Order matches the Step enum.
	// { top, bottom, crop (blank caption rows), labelX, labelY (-1 = no inline label) }
	const BattleTutorial::PanelRect BattleTutorial::PANELS[BattleTutorial::STEP_COUNT] = {
		{ 242, 322, 12, 0, -1 },   // STEP_DRAG_CARDS
		{ 558, 674, 48, 0, -1 },   // STEP_BLOCKS
		{ 799, 871, 42, 32, 15 },  // STEP_ENERGY
		{ 878, 954, 41, 0, -1 },   // STEP_NON_PERSISTENT
		{ 984, 1048, 32, 0, -1 },  // STEP_USE_LIMIT
		{ 322, 401, 12, 0, -1 },   // STEP_ENEMY_CARD
		{ 401, 498, 28, 0, -1 },   // STEP_TARGET
		{ 498, 553, 26, 0, -1 },   // STEP_EXECUTE
		{ 700, 786, 32, 31, 12 },  // STEP_CYCLE
		{ 0, 0, 0, 0, -1 },        // STEP_DODGE (drawn from tutorial-dodge.png)
		{ 0, 0, 0, 0, -1 },        // STEP_BOSS_PHASES
		{ 0, 0, 0, 0, -1 },        // STEP_BOSS_SIGNATURE
		{ 0, 0, 0, 0, -1 },        // STEP_BOSS_INTERRUPT
		{ 0, 0, 0, 0, -1 },        // STEP_BOSS_PHASE_SHIFT
		{ 0, 0, 0, 0, -1 },        // STEP_BOSS_ENRAGE
	};

	const BattleTutorial::PanelText BattleTutorial::TEXTS[BattleTutorial::STEP_COUNT] = {
		{ L"Move cards to the playing pile by dragging", nullptr },
		{ L"These are program blocks, where you drag your cards into. Use the Init block when you want to play a card without ending a turn, via the INIT button. Otherwise, you should use the main block for cards to persist", nullptr },
		{ L"You get a set amount of energy each turn. The default amount is 3. Each card costs energy, use your budget wisely.", L"3/3" },
		{ L"Some cards are Non-persistent. Which means they won't stay in the main block after it's played even if the cycle hasn't ended", nullptr },
		{ L"Some cards have a use limit. Which means it's unusable after being played a number of times", nullptr },
		{ L"Click on the enemy to get an Enemy Card", nullptr },
		{ L"Move the enemy card to your card to target the enemy", nullptr },
		{ L"Click the Execute button to initiate your attack", nullptr },
		{ L"The main block has a cycle, which is 3 turns. After a cycle, the cards inside the block is cleared to a blank slate", L"3 turns left before program clears" },
		{ L"During the enemy's attack, move around with W A S D to dodge the projectiles", nullptr },
		{ L"This is a boss. It fights in phases: the notches on its health bar mark where it becomes faster and hits harder.", nullptr },
		{ L"The boss is charging its signature attack. When your turn ends, lanes of laser sweep the arena. Find the gap and stand in it.", nullptr },
		{ L"You can cancel it. Deal enough damage this turn to fill the meter under the boss bar and the attack is interrupted.", nullptr },
		{ L"The boss entered a new phase. Its attacks are faster and stronger, it learns new patterns, and it may use its signature attack more often.", nullptr },
		{ L"Don't stall. If the fight drags on, the boss enrages and hits harder every turn.", nullptr },
	};

	namespace {
		constexpr float PANEL_SHEET_WIDTH = 192.f;
		constexpr float PANEL_SCALE = 3.f;
		constexpr float OPEN_INPUT_COOLDOWN_MS = 200.f;
		constexpr float CAPTION_GAP = 12.f;
		constexpr float CAPTION_LINE_SPACING = 4.f;

		// Greedy word-wrap of `text` (honouring newlines) to `maxWidth` using the sprite's metrics.
		std::vector<std::wstring> WrapText(sdlgf::FontSprite* fs, const std::wstring& text, float maxWidth)
		{
			std::vector<std::wstring> lines;
			size_t pos = 0;
			while (pos <= text.size()) {
				size_t nl = text.find(L'\n', pos);
				std::wstring para = text.substr(pos, nl == std::wstring::npos ? std::wstring::npos : nl - pos);
				std::wstring line;
				size_t p = 0;
				while (p < para.size()) {
					size_t sp = para.find(L' ', p);
					std::wstring word = para.substr(p, sp == std::wstring::npos ? std::wstring::npos : sp - p);
					std::wstring cand = line.empty() ? word : line + L" " + word;
					fs->SetText(cand);
					if (!line.empty() && fs->GetWidth() > maxWidth) {
						lines.push_back(line);
						line = word;
					}
					else {
						line = cand;
					}
					if (sp == std::wstring::npos) break;
					p = sp + 1;
				}
				lines.push_back(line);
				if (nl == std::wstring::npos) break;
				pos = nl + 1;
			}
			return lines;
		}

		constexpr float BOSS_ART_W = 420.f, BOSS_ART_H = 72.f;

		constexpr float SKIP_SCALE = 3.f;
		constexpr float SKIP_W = 32.f * SKIP_SCALE;
		constexpr float SKIP_H = 16.f * SKIP_SCALE;
		constexpr float SKIP_MARGIN = 24.f;
	}

	BattleTutorial::BattleTutorial(sdlgf::GraphicsDevice* gd, std::shared_ptr<sdlgf::Font> font)
		: device(gd), uiFont(font)
	{
		sheet = gd->GetAssets().GetTexture(L"assets/tutorial-notext.png");
		sprite = std::make_shared<sdlgf::StaticSprite>(sheet);
		sprite->SetScale(PANEL_SCALE, PANEL_SCALE);

		dodgeTex = gd->GetAssets().GetTexture(L"assets/tutorial-dodge.png");
		dodgeSprite = std::make_shared<sdlgf::StaticSprite>(dodgeTex);

		uiTex = gd->GetAssets().GetTexture(L"assets/ui.png");
	}

	void BattleTutorial::TryQueue(Step s, bool condition)
	{
		if (condition && !handled[s]) {
			handled[s] = true;
			queue.push_back(s);
			if (queue.size() == 1) {
				inputCooldown = OPEN_INPUT_COOLDOWN_MS;
				appearElapsed = 0.f;
			}
		}
	}

	void BattleTutorial::Observe(const BattleTutorialContext& ctx)
	{
		// The opening burst: the core of the programming loop, shown the first time the player
		// reaches the card-programming phase.
		if (ctx.inProgrammingPhase && ctx.currentTurn == 1) {
			TryQueue(STEP_DRAG_CARDS, true);
			TryQueue(STEP_BLOCKS, true);
			TryQueue(STEP_ENERGY, true);
		}

		// Contextual steps, each fired by the player getting far enough to need it.
		TryQueue(STEP_ENEMY_CARD, ctx.inProgrammingPhase && ctx.cardInBlock);
		TryQueue(STEP_TARGET, ctx.enemyCardExists);
		TryQueue(STEP_EXECUTE, ctx.enemyCardTargeted);
		TryQueue(STEP_DODGE, ctx.inEnemyAttackPhase);

		const bool onTurnTwo = ctx.inProgrammingPhase && ctx.currentTurn >= 2;
		TryQueue(STEP_CYCLE, onTurnTwo);
		// Card-lifecycle notes: shown only once such a card turns up in the player's hand.
		TryQueue(STEP_NON_PERSISTENT, ctx.nonPersistentCardInHand);
		TryQueue(STEP_USE_LIMIT, ctx.limitedUseCardInHand);
		if (bossEnabled) {
			BossMechanics::TutorialInput in;
			in.planning = ctx.inPlanning;
			in.phase = ctx.bossPhase;
			in.signatureArmed = ctx.bossSignatureArmed;
			in.turn = ctx.currentTurn;
			in.enrageTurn = ctx.bossEnrageTurn;
			const int due = BossMechanics::TutorialDue(in, GetBossSeenMask());
			// Teaching order: phases, then the signature pair, then phase shift, then enrage.
			TryQueue(STEP_BOSS_PHASES, (due & BossMechanics::TUT_PHASES) != 0);
			TryQueue(STEP_BOSS_SIGNATURE, (due & BossMechanics::TUT_SIGNATURE) != 0);
			TryQueue(STEP_BOSS_INTERRUPT, (due & BossMechanics::TUT_INTERRUPT) != 0);
			TryQueue(STEP_BOSS_PHASE_SHIFT, (due & BossMechanics::TUT_PHASE_SHIFT) != 0);
			TryQueue(STEP_BOSS_ENRAGE, (due & BossMechanics::TUT_ENRAGE) != 0);
		}
	}

	void BattleTutorial::Update(unsigned long long deltaTime)
	{
		if (queue.empty()) return;

		const float dt = static_cast<float>(deltaTime);
		appearElapsed += dt;
		if (inputCooldown > 0.f) {
			inputCooldown -= dt;
			return;
		}

		auto inp = sdlgf::InputManager::GetInstance();

		if (skipBtn) {
			skipBtn->Update(deltaTime);
			if (skipRequested) {
				skipRequested = false;
				inp->ConsumeMouseButton(sdlgf::InputManager::MouseButton::Left);
				Skip();
				return;
			}
			// Pressing on Skip must not also advance to the next panel.
			const auto st = skipBtn->GetState();
			if (st == IButton::ButtonState::HOVER || st == IButton::ButtonState::CLICKED) return;
		}

		const bool dismiss =
			inp->MouseDown(sdlgf::InputManager::MouseButton::Left) ||
			inp->KeyDown(DIK_SPACE) ||
			inp->KeyDown(DIK_RETURN);
		if (!dismiss) return;

		inp->ConsumeMouseButton(sdlgf::InputManager::MouseButton::Left);
		queue.pop_front();
		if (!queue.empty()) {
			inputCooldown = OPEN_INPUT_COOLDOWN_MS;
			appearElapsed = 0.f;
		}
	}

	void BattleTutorial::Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera& uiCamera,
		sdlgf::FontSprite* fontSprite, float screenW, float screenH,
		unsigned long long deltaTime)
	{
		if (queue.empty()) {
			return;
		}
		const PanelRect& r = PANELS[queue.front()];
		const PanelText& t = TEXTS[queue.front()];
		const bool dodge = (queue.front() == STEP_DODGE);
		const bool boss = queue.front() >= STEP_BOSS_PHASES;
		// The dodge panel uses its own (large) image, scaled down to roughly half the screen.
		const float dodgeScale = dodge ? (screenH * 0.5f) / static_cast<float>(dodgeTex->GetHeight()) : 1.f;
		const float gfxH = boss ? BOSS_ART_H : dodge ? static_cast<float>(dodgeTex->GetHeight()) * dodgeScale
			: static_cast<float>(r.bottom - r.top - r.crop) * PANEL_SCALE;
		const float panelW = boss ? PANEL_SHEET_WIDTH * PANEL_SCALE : dodge ? static_cast<float>(dodgeTex->GetWidth()) * dodgeScale
			: PANEL_SHEET_WIDTH * PANEL_SCALE;
		const float wrapW = (std::max)(panelW, PANEL_SHEET_WIDTH * PANEL_SCALE);

		gd->SetAlphaBlending(true);
		gd->DrawRectangle(uiCamera, -screenW / 2.f, -screenH / 2.f, screenW, screenH,
			COLOR_ARGB(190, 0, 0, 0), true);

		// Caption (translated), wrapped to the panel width and centred above the artwork.
		fontSprite->SetScale(1.f, 1.f);
		const std::vector<std::wstring> lines = WrapText(fontSprite, Tr(t.body), wrapW);
		const float lineH = static_cast<float>(fontSprite->GetHeight()) + CAPTION_LINE_SPACING;
		const float captionH = lineH * static_cast<float>(lines.size());
		const float totalH = captionH + CAPTION_GAP + gfxH;
		const float top = -18.f - totalH / 2.f;
		const float gfxTop = top + captionH + CAPTION_GAP;

		fontSprite->SetColor(0xFFFFFFFF);
		fontSprite->SetOutline(true, 0xFF000000, 2.f);
		for (size_t i = 0; i < lines.size(); ++i) {
			fontSprite->SetText(lines[i]);
			fontSprite->SetPosition(-fontSprite->GetWidth() / 2.f, top + lineH * static_cast<float>(i));
			fontSprite->Begin();
			fontSprite->Draw(uiCamera, deltaTime);
			fontSprite->End();
		}

		if (boss) {
			DrawBossArt(queue.front(), gd, uiCamera, fontSprite, gfxTop, deltaTime);
		}
		else if (dodge) {
			dodgeSprite->SetScale(dodgeScale, dodgeScale);
			dodgeSprite->SetOrigin(static_cast<float>(dodgeTex->GetWidth()) / 2.f, 0.f);
			dodgeSprite->SetPosition(0.f, gfxTop);
			dodgeSprite->Begin();
			dodgeSprite->Draw(uiCamera, deltaTime);
			dodgeSprite->End();
		}
		else {
			sprite->SetSrcRect(RECT{ 0, r.top + r.crop, static_cast<LONG>(PANEL_SHEET_WIDTH), r.bottom });
			sprite->SetOrigin(PANEL_SHEET_WIDTH / 2.f, 0.f);
			sprite->SetPosition(0.f, gfxTop);
			sprite->Begin();
			sprite->Draw(uiCamera, deltaTime);
			sprite->End();
		}

		// Inline label next to an icon in the artwork (e.g. the energy / cycle counters).
		if (t.label && r.labelY >= 0) {
			fontSprite->SetText(Tr(t.label));
			fontSprite->SetPosition(-panelW / 2.f + static_cast<float>(r.labelX) * PANEL_SCALE,
				gfxTop + static_cast<float>(r.labelY) * PANEL_SCALE - fontSprite->GetHeight() / 2.f);
			fontSprite->Begin();
			fontSprite->Draw(uiCamera, deltaTime);
			fontSprite->End();
		}

		// Pulsing "click to continue" hint below the panel.
		const int hintAlpha = 150 + static_cast<int>(90.0 * (0.5 + 0.5 * std::sin(appearElapsed * 0.006)));
		fontSprite->SetScale(1.f, 1.f);
		fontSprite->SetText(Tr(L"Click / Space to continue"));
		fontSprite->SetColor(COLOR_ARGB((std::min)(255, hintAlpha), 255, 255, 255));
		fontSprite->SetOutline(true, 0xFF000000, 2.f);
		fontSprite->SetPosition(-fontSprite->GetWidth() / 2.f, gfxTop + gfxH + 18.f);
		fontSprite->Begin();
		fontSprite->Draw(uiCamera, deltaTime);
		fontSprite->End();
		fontSprite->SetOutline(false);
		fontSprite->SetColor(0xFFFFFFFF);

		// Skip button, bottom-centre.
		EnsureSkipButton(uiCamera);
		skipBtn->SetLocalPosition(-SKIP_W / 2.f, screenH / 2.f - SKIP_H - SKIP_MARGIN);
		uiTransformManager->UpdateAll();
		skipBtn->Draw(gd, deltaTime);

		gd->SetAlphaBlending(false);
	}

	void BattleTutorial::ReplayAll(bool includeBoss)
	{
		// Teaching order, not enum order: the lifecycle notes come last.
		static const Step order[] = {
			STEP_DRAG_CARDS, STEP_BLOCKS, STEP_ENERGY,
			STEP_ENEMY_CARD, STEP_TARGET, STEP_EXECUTE, STEP_DODGE, STEP_CYCLE,
			STEP_NON_PERSISTENT, STEP_USE_LIMIT
		};
		static const Step bossOrder[] = {
			STEP_BOSS_PHASES, STEP_BOSS_SIGNATURE, STEP_BOSS_INTERRUPT, STEP_BOSS_PHASE_SHIFT, STEP_BOSS_ENRAGE
		};
		queue.clear();
		for (Step s : order) {
			handled[s] = true;
			queue.push_back(s);
		}
		if (includeBoss) {
			for (Step s : bossOrder) {
				handled[s] = true;
				queue.push_back(s);
			}
		}
		inputCooldown = OPEN_INPUT_COOLDOWN_MS;
		appearElapsed = 0.f;
	}

	void BattleTutorial::Skip()
	{
		queue.clear();
		for (bool& h : handled) h = true;
	}


	void BattleTutorial::EnableBossSteps(int seenMask)
	{
		bossEnabled = true;
		const std::pair<int, Step> bits[] = {
			{ BossMechanics::TUT_PHASES, STEP_BOSS_PHASES }, { BossMechanics::TUT_SIGNATURE, STEP_BOSS_SIGNATURE },
			{ BossMechanics::TUT_INTERRUPT, STEP_BOSS_INTERRUPT }, { BossMechanics::TUT_PHASE_SHIFT, STEP_BOSS_PHASE_SHIFT },
			{ BossMechanics::TUT_ENRAGE, STEP_BOSS_ENRAGE } };
		for (const auto& [bit, step] : bits) {
			if (seenMask & bit) handled[step] = true;
		}
	}

	int BattleTutorial::GetBossSeenMask() const
	{
		int mask = 0;
		if (handled[STEP_BOSS_PHASES]) mask |= BossMechanics::TUT_PHASES;
		if (handled[STEP_BOSS_SIGNATURE]) mask |= BossMechanics::TUT_SIGNATURE;
		if (handled[STEP_BOSS_INTERRUPT]) mask |= BossMechanics::TUT_INTERRUPT;
		if (handled[STEP_BOSS_PHASE_SHIFT]) mask |= BossMechanics::TUT_PHASE_SHIFT;
		if (handled[STEP_BOSS_ENRAGE]) mask |= BossMechanics::TUT_ENRAGE;
		return mask;
	}

	void BattleTutorial::MarkBasicStepsHandled()
	{
		for (int s = 0; s <= STEP_DODGE; ++s) handled[s] = true;
	}

	void BattleTutorial::DrawBossArt(Step s, sdlgf::GraphicsDevice* gd, sdlgf::Camera& cam, sdlgf::FontSprite* fs, float top, unsigned long long deltaTime)
	{
		constexpr sdlgf::Color OUTLINE_C = 0xFF141410, BACK_C = 0xFF3A1C1C, FILL_C = 0xFFD8402C, NOTCH_C = 0xFFF0EEDA;
		const float x0 = -BOSS_ART_W / 2.f;
		const float pulse = 0.5f + 0.5f * std::sin(appearElapsed * 0.006f);

		auto bar = [&](float y, float h, float fill, sdlgf::Color backC, sdlgf::Color fillC) {
			gd->DrawRectangle(cam, x0 - 2.f, y - 2.f, BOSS_ART_W + 4.f, h + 4.f, OUTLINE_C, true);
			gd->DrawRectangle(cam, x0, y, BOSS_ART_W, h, backC, true);
			gd->DrawRectangle(cam, x0, y, BOSS_ART_W * fill, h, fillC, true);
		};
		auto notch = [&](float y, float h, float at, sdlgf::Color c, float extra) {
			gd->DrawRectangle(cam, x0 + BOSS_ART_W * at - 1.f, y - 4.f - extra, 2.f, h + 8.f + 2.f * extra, c, true);
		};

		switch (s) {
		case STEP_BOSS_PHASES:
			bar(top + 24.f, 14.f, 1.f, BACK_C, FILL_C);
			notch(top + 24.f, 14.f, 0.66f, NOTCH_C, 2.f * pulse);
			notch(top + 24.f, 14.f, 0.33f, NOTCH_C, 2.f * pulse);
			break;
		case STEP_BOSS_PHASE_SHIFT:
			bar(top + 24.f, 14.f, 0.32f, BACK_C, FILL_C);
			notch(top + 24.f, 14.f, 0.66f, 0xFF808080, 0.f);
			notch(top + 24.f, 14.f, 0.33f, NOTCH_C, 6.f * pulse);   // the one just crossed
			break;
		case STEP_BOSS_SIGNATURE: {
			constexpr int LANES = 8;
			constexpr float LANE_W = 40.f, GAP_A = 3, GAP_B = 4;
			const float lx = -LANES * LANE_W / 2.f;
			for (int i = 0; i < LANES; ++i) {
				const bool gap = (i == GAP_A || i == GAP_B);
				const sdlgf::Color c = gap ? 0xFF1A1A22 : COLOR_ARGB(110 + static_cast<int>(90.f * pulse), 255, 170, 70);
				gd->DrawRectangle(cam, lx + i * LANE_W + 1.f, top, LANE_W - 2.f, BOSS_ART_H, c, true);
			}
			gd->DrawRectangle(cam, lx + GAP_A * LANE_W + LANE_W - 5.f, top + BOSS_ART_H - 18.f, 10.f, 10.f, 0xFF9AE6FF, true); // the player, in the gap
			break;
		}
		case STEP_BOSS_INTERRUPT:
			bar(top + 18.f, 10.f, 0.58f, 0xFF1C2A3A, 0xFF9AE6FF);
			fs->SetText(L"14 / 24");
			fs->SetColor(0xFFFFFFFF);
			fs->SetOutline(true, 0xFF000000, 2.f);
			fs->SetPosition(-fs->GetWidth() / 2.f, top + 38.f);
			fs->Begin(); fs->Draw(cam, deltaTime); fs->End();
			fs->SetOutline(false);
			break;
		case STEP_BOSS_ENRAGE:
			for (int i = 0; i < 6; ++i) {
				const float h = 12.f + 10.f * i;
				gd->DrawRectangle(cam, -105.f + i * 36.f, top + BOSS_ART_H - h, 28.f, h, COLOR_ARGB(255, 255, 200 - 30 * i, 60 - 8 * i), true);
			}
			break;
		default: break;
		}
	}

	void BattleTutorial::EnsureSkipButton(sdlgf::Camera& uiCamera)
	{
		if (skipBtn) return;
		uiTransformManager = std::make_shared<sdlgf::TransformManager>();
		skipBtn = std::make_shared<TextIconButton>(uiTransformManager, 0.f, 0.f,
			static_cast<int>(SKIP_W), static_cast<int>(SKIP_H), uiTex, uiFont, L"Skip>>", 4);
		skipBtn->SetSpriteRects({ { 16, 0, 48, 16 }, { 16, 16, 48, 32 }, { 16, 32, 48, 48 }, { 304, 48, 336, 64 } });
		skipBtn->SetSpriteScale(SKIP_SCALE, SKIP_SCALE);
		skipBtn->SetTextScale(1.f, 1.f);
		skipBtn->SetTextColor(0xFF000000);
		skipBtn->SetDynamicTextGetter([]() { return Tr(L"Skip >>"); });
		skipBtn->SetOnReleaseLeft([this](sdlgf::ITrigger*) { skipRequested = true; });
		skipBtn->Init(&uiCamera);
		uiTransformManager->RebuildHierarchy();
	}
}
