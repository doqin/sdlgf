#include "pch.h"
#include "IStatementCard.h"
#include "MainFont.h"
#include "LocalizationManager.h"
#include "CardContainer.h"
#include "IBlockCard.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <vector>
namespace {
	// Hover tooltip layout: a column of lines inside a gold-framed dark panel.
	namespace CardTip {
		constexpr RECT FRAME_SRC = { 128, 128, 160, 160 };  // stepped_gold, popup-borders.png
		constexpr RECT FILL_SRC = { 0, 0, 32, 32 };         // basic_blackwhite, tinted
		constexpr sdlgf::Color DESC_FILL = 0xFF14141F;
		constexpr sdlgf::Color STATUS_FILL = 0xFF14233A;
		constexpr sdlgf::Color COLOR_TEXT = 0xFFF4F0DC;
		constexpr sdlgf::Color COLOR_LABEL = 0xFF9C98A8;
		constexpr sdlgf::Color COLOR_GOLD = 0xFFFFD700;
		constexpr sdlgf::Color COLOR_STATUS = 0xFF6FE3F0;
		constexpr sdlgf::Color COLOR_WARN = 0xFFFF9A4D;
		constexpr sdlgf::Color COLOR_SHADOW = 0xBF000000;
		constexpr sdlgf::Color COLOR_RULE = 0x55FFD700;
		constexpr float MAX_TEXT_W = 260.f;  // unscaled font pixels; long text wraps here
		constexpr float MIN_W = 200.f;
		constexpr float FRAME_SCALE = 2.f;
		constexpr float FILL_INSET = 6.f;
		constexpr float SHADOW = 2.f;
		constexpr float SLIDE = 10.f;       // px the panels travel while appearing
		constexpr float SHOW_MS = 170.f;
		constexpr float HIDE_MS = 110.f;
		constexpr float PAD_X = 18.f;
		constexpr float PAD_Y = 14.f;
		constexpr float LINE_GAP = 4.f;
		constexpr float RULE_H = 14.f;
		constexpr float LABEL_GAP = 8.f;
		constexpr float GAP = 8.f;  // between card and panel, and between the two panels

		// Scales the colour's own alpha (shadow and rule colours carry one) by the fade.
		sdlgf::Color Fade(sdlgf::Color c, float a) {
			const auto alpha = static_cast<unsigned>((c >> 24) & 0xFF);
			const auto out = static_cast<unsigned>(std::lround(static_cast<float>(alpha) * (std::max)(0.f, (std::min)(1.f, a))));
			return (out << 24) | (c & 0x00FFFFFF);
		}

		enum class Kind { Text, Stat, Rule };
		struct Line {
			Kind kind;
			std::wstring text;   // Text: the paragraph. Stat: the value.
			std::wstring label;  // Stat only
			sdlgf::Color labelColor = COLOR_LABEL;
			sdlgf::Color color = COLOR_TEXT;
		};
		struct Layout {
			float w = 0.f;
			float h = 0.f;
			std::vector<float> y;       // per line, relative to the panel's top
			std::vector<float> labelW;  // Stat lines: label width
		};

		// The font trims trailing spaces from widths, so "Cost: " is measured and drawn as "Cost:".
		std::wstring Trimmed(std::wstring s) {
			while (!s.empty() && s.back() == L' ') s.pop_back();
			return s;
		}

		Layout Measure(sdlgf::FontSprite& font, const std::vector<Line>& lines, float maxW) {
			Layout out;
			if (lines.empty()) return out;
			out.y.assign(lines.size(), 0.f);
			out.labelW.assign(lines.size(), 0.f);
			float contentW = 0.f;
			float y = 0.f;
			bool first = true;
			for (size_t i = 0; i < lines.size(); ++i) {
				const Line& l = lines[i];
				float h = 0.f;
				if (l.kind == Kind::Rule) {
					h = RULE_H;
				}
				else if (!l.text.empty() || !l.label.empty()) {
					if (l.kind == Kind::Stat) {
						font.SetMaxWidth(0.f);
						font.SetText(Trimmed(l.label));
						out.labelW[i] = static_cast<float>(font.GetWidth());
						font.SetText(l.text);
						contentW = (std::max)(contentW, out.labelW[i] + LABEL_GAP + static_cast<float>(font.GetWidth()));
					}
					else {
						font.SetMaxWidth(maxW);
						font.SetText(l.text);
						contentW = (std::max)(contentW, static_cast<float>(font.GetWidth()));
					}
					h = static_cast<float>(font.GetHeight());
				}
				else {
					continue;
				}
				// Rules carry their own spacing; text lines breathe against each other.
				if (!first && l.kind != Kind::Rule && lines[i - 1].kind != Kind::Rule) y += LINE_GAP;
				out.y[i] = y;
				y += h;
				first = false;
			}
			out.w = (std::max)(MIN_W, contentW + PAD_X * 2.f);
			out.h = y + PAD_Y * 2.f;
			return out;
		}

		void DrawPanel(sdlgf::GraphicsDevice* gd, sdlgf::Camera& camera, sdlgf::FontSprite& font,
			sdlgf::NineSliceSprite& frame, sdlgf::NineSliceSprite& fill, const Layout& lay,
			const std::vector<Line>& lines, float x, float y, sdlgf::Color fillTint, float a, unsigned long long dt) {
			// The frame sprite paints its centre too, so it goes first and the tinted fill sits inside it.
			frame.SetColor(Fade(0xFFFFFFFF, a));
			frame.SetTargetSize(lay.w, lay.h);
			frame.SetPosition(x, y);
			frame.Begin(); frame.Draw(camera, dt); frame.End();
			fill.SetColor(Fade(fillTint, a));
			fill.SetTargetSize(lay.w - FILL_INSET * 2.f, lay.h - FILL_INSET * 2.f);
			fill.SetPosition(x + FILL_INSET, y + FILL_INSET);
			fill.Begin(); fill.Draw(camera, dt); fill.End();

			font.Begin();
			font.SetScale(1.f, 1.f);
			font.SetOutline(false);
			auto put = [&](const std::wstring& t, float px, float py, sdlgf::Color c) {
				font.SetText(t);
				font.SetColor(Fade(COLOR_SHADOW, a));
				font.SetPosition(px + SHADOW, py + SHADOW);
				font.Draw(camera, dt);
				font.SetColor(Fade(c, a));
				font.SetPosition(px, py);
				font.Draw(camera, dt);
			};
			for (size_t i = 0; i < lines.size(); ++i) {
				const Line& l = lines[i];
				const float lx = x + PAD_X;
				const float ly = y + PAD_Y + lay.y[i];
				if (l.kind == Kind::Rule) {
					gd->SetAlphaBlending(true);
					gd->DrawRectangle(camera, lx, ly + std::floor(RULE_H / 2.f), lay.w - PAD_X * 2.f, 2.f, Fade(COLOR_RULE, a), true);
					continue;
				}
				if (l.text.empty() && l.label.empty()) continue;
				if (l.kind == Kind::Stat) {
					font.SetMaxWidth(0.f);
					put(Trimmed(l.label), lx, ly, l.labelColor);
					put(l.text, lx + lay.labelW[i] + LABEL_GAP, ly, l.color);
				}
				else {
					font.SetMaxWidth(MAX_TEXT_W);
					put(l.text, lx, ly, l.color);
				}
			}
			font.End();
		}
	}
}

int Demo::IStatementCard::GetStatusCoverPanelWidth() const
{
	int contentWidth = 0;
	if (!IsPersistent()) {
		contentWidth += NON_PERSISTENT_BADGE_WIDTH;
	}
	if (HasLimitedUses() && GetMaxUses() > 0) {
		if (contentWidth > 0) {
			contentWidth += USES_PIP_GAP;
		}
		const int uses = GetMaxUses();
		contentWidth += uses * USES_PIP_SIZE + (uses - 1) * USES_PIP_GAP;
	}
	if (contentWidth <= 0) {
		return 0;
	}
	return contentWidth + USES_COVER_PAD_LEFT + USES_COVER_PAD_RIGHT + USES_COVER_CAP_WIDTH;
}

void Demo::IStatementCard::Init(std::shared_ptr<DraggableManager> manager, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera)
{
	// The face is as wide as its name needs, so the drag area is sized here, before the base class
	// builds the trigger from it. The constructor's width only stands in until a device exists.
	frame = CardFrame::Get(graphicsDevice);
	dragAreaWidth = static_cast<size_t>(frame->MeasureWidth(GetDisplayName(), CardInputSignature(GetInputSlotCount(), 0)));
	IDraggable::Init(manager, graphicsDevice, camera);
	trigger->SetWidth(GetWidth());
}

size_t Demo::IStatementCard::GetStatusCoverWidth() const
{
	const int panelWidth = GetStatusCoverPanelWidth();
	if (panelWidth <= 0) {
		return 0;
	}
	// The overlapped part sits on top of the card, so it adds no width to the row.
	return static_cast<size_t>((panelWidth - USES_COVER_OVERLAP) * USES_COVER_SCALE);
}

size_t Demo::IStatementCard::GetWidth() const
{
	return IDraggable::GetWidth() + GetStatusCoverWidth();
}

void Demo::IStatementCard::DrawStatusCover(unsigned long long deltaTime)
{
	const size_t coverWidth = GetStatusCoverWidth();
	if (coverWidth == 0 || !trigger) {
		return;
	}

	if (!usesTexture) {
		usesTexture = graphicsDevice->GetAssets().GetTexture(L"assets/ui.png");
		// The panel body is a single uniform column (sheet columns 224-252 are identical), so
		// one slice stretched to any width reproduces it. Sampling from the middle keeps
		// filtering from bleeding in the transparent pixels beside the panel.
		usesCoverBody = std::make_shared<sdlgf::StaticSprite>(usesTexture);
		usesCoverBody->SetSrcRect({ .left = 236, .top = 272, .right = 237, .bottom = 288 });
		usesCoverCap = std::make_shared<sdlgf::StaticSprite>(usesTexture);
		usesCoverCap->SetSrcRect({ .left = 253, .top = 272, .right = 256, .bottom = 288 });
		usesPipFull = std::make_shared<sdlgf::StaticSprite>(usesTexture);
		usesPipFull->SetSrcRect({ .left = 277, .top = 277, .right = 283, .bottom = 283 });
		usesPipSpent = std::make_shared<sdlgf::StaticSprite>(usesTexture);
		usesPipSpent->SetSrcRect({ .left = 261, .top = 277, .right = 267, .bottom = 283 });
		nonPersistentBadge = std::make_shared<sdlgf::StaticSprite>(usesTexture);
		nonPersistentBadge->SetSrcRect({ .left = 259, .top = 290, .right = 269, .bottom = 302 });
	}

	const float scale = static_cast<float>(USES_COVER_SCALE);
	const float bodyWidth = static_cast<float>(GetStatusCoverPanelWidth() - USES_COVER_CAP_WIDTH);

	const int uses = GetMaxUses();
	const int remaining = GetRemainingUses();

	// Starts past everything else on the row - so attached enemy cards push it right rather
	// than being covered by it - then backs up over the card's right outline.
	const float panelX = trigger->GetWorldX() - trigger->GetOriginX()
		+ GetWidth() - coverWidth - USES_COVER_OVERLAP * scale;
	const float panelY = trigger->GetWorldY() - trigger->GetOriginY();

	if (isCropped) {
		graphicsDevice->SetScissorRect(scissorRect);
		graphicsDevice->SetScissorTest(true);
	}
	graphicsDevice->SetAlphaBlending(true);

	usesCoverBody->Begin();
	usesCoverBody->SetPosition(panelX, panelY);
	usesCoverBody->SetScale(bodyWidth * scale, scale);
	usesCoverBody->Draw(*camera, deltaTime);
	usesCoverBody->End();

	usesCoverCap->Begin();
	usesCoverCap->SetPosition(panelX + bodyWidth * scale, panelY);
	usesCoverCap->SetScale(scale, scale);
	usesCoverCap->Draw(*camera, deltaTime);
	usesCoverCap->End();

	// Contents run left to right: the non-persistent badge first, then one pip per use.
	int contentOffset = USES_COVER_PAD_LEFT;
	if (!IsPersistent()) {
		nonPersistentBadge->Begin();
		nonPersistentBadge->SetPosition(panelX + contentOffset * scale, panelY + NON_PERSISTENT_BADGE_TOP * scale);
		nonPersistentBadge->SetScale(scale, scale);
		nonPersistentBadge->Draw(*camera, deltaTime);
		nonPersistentBadge->End();
		contentOffset += NON_PERSISTENT_BADGE_WIDTH + USES_PIP_GAP;
	}

	const float pipY = panelY + USES_PIP_TOP * scale;
	for (int i = 0; i < uses; ++i) {
		auto& pip = (i < remaining) ? usesPipFull : usesPipSpent;
		pip->Begin();
		pip->SetPosition(panelX + (contentOffset + i * (USES_PIP_SIZE + USES_PIP_GAP)) * scale, pipY);
		pip->SetScale(scale, scale);
		pip->Draw(*camera, deltaTime);
		pip->End();
	}

	graphicsDevice->SetAlphaBlending(false);
	if (isCropped) {
		graphicsDevice->SetScissorTest(false);
	}
}

void Demo::IStatementCard::DrawCardFace(unsigned long long deltaTime)
{
	if (!frame) {
		return;
	}
	// Plain faces are queued and drawn in one batch by DraggableManager. Cards with something drawn
	// over (or under) the face right here - the lock / retained overlay, the status cover - keep
	// drawing immediately so their layering stays exactly as before.
	const bool highlighted = glow.Value() > 0.01f || pingActive;
	if (CardFrame::IsCollecting() && !IsLocked() && !IsRetained() && GetStatusCoverWidth() == 0 && !highlighted) {
		frame->Queue(*camera, GetWorldX(), GetWorldY(), GetCardTemplate(), GetDisplayName(),
			CardInputSignature(GetInputSlotCount(), GetFilledInputCount()), GetCost(),
			2.f, 0xFFFFFFFF, isCropped ? &scissorRect : nullptr);
		return;
	}
	CardFrame::FlushCollected();
	if (isCropped) {
		graphicsDevice->SetScissorRect(scissorRect);
		graphicsDevice->SetScissorTest(true);
	}
	frame->Draw(*camera, deltaTime, GetWorldX(), GetWorldY(), GetCardTemplate(), GetDisplayName(),
		CardInputSignature(GetInputSlotCount(), GetFilledInputCount()), GetCost());
	if (isCropped) {
		graphicsDevice->SetScissorTest(false);
	}
}

void Demo::IStatementCard::Draw(unsigned long long deltaTime) {
	// A ghost of the card is flying (see CardFlightFX); the card itself waits where it was.
	if (flightHidden) {
		tipT = 0.f;
		IDraggable::Draw(deltaTime);
		return;
	}
	DrawStatusCover(deltaTime);
	DrawCardFace(deltaTime);

	IDraggable::Draw(deltaTime);
	DrawHighlights(deltaTime);

	if (this->IsLocked()) {
		auto thisX = trigger->GetWorldX() - trigger->GetOriginX();
		auto thisY = trigger->GetWorldY() - trigger->GetOriginY();

		graphicsDevice->SetAlphaBlending(true);
		graphicsDevice->DrawRectangle(*camera, thisX, thisY, trigger->GetWidth(), trigger->GetHeight(), COLOR_ARGB(180, 50, 50, 50), true);
		graphicsDevice->SetAlphaBlending(false);

		if (!descFont) {
			descFont = graphicsDevice->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize);
			descFontSprite = std::make_shared<sdlgf::FontSprite>(descFont);
		}

		descFontSprite->Begin();
		descFontSprite->SetMaxWidth(0.f);
		descFontSprite->SetColor(0xFFff4444);
		descFontSprite->SetOutline(true, 0xFF000000, 2.f);
		descFontSprite->SetPosition(thisX + trigger->GetWidth() / 2 - 35, thisY + trigger->GetHeight() / 2 - 10);
		descFontSprite->SetText(Tr(L"LOCKED(") + std::to_wstring(this->GetLockedTurns()) + L")");
		descFontSprite->Draw(*camera, deltaTime);
		descFontSprite->End();
	}
	else if (this->IsRetained()) {
		auto thisX = trigger->GetWorldX() - trigger->GetOriginX();
		auto thisY = trigger->GetWorldY() - trigger->GetOriginY();

		graphicsDevice->SetAlphaBlending(true);
		graphicsDevice->DrawRectangle(*camera, thisX, thisY, trigger->GetWidth(), trigger->GetHeight(), COLOR_ARGB(180, 50, 50, 50), true);
		graphicsDevice->SetAlphaBlending(false);

		if (!descFont) {
			descFont = graphicsDevice->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize);
			descFontSprite = std::make_shared<sdlgf::FontSprite>(descFont);
		}

		descFontSprite->Begin();
		descFontSprite->SetMaxWidth(0.f);
		descFontSprite->SetColor(0xFFffd700);
		descFontSprite->SetOutline(true, 0xFF000000, 2.f);
		descFontSprite->SetPosition(thisX + trigger->GetWidth() / 2 - 35, thisY + trigger->GetHeight() / 2 - 10);
		descFontSprite->SetText(Tr(L"RETAINED"));
		descFontSprite->Draw(*camera, deltaTime);
		descFontSprite->End();
	}

	// A card being dragged shows no tooltip: it would trail behind the cursor over the board.
	if (IsDragging()) {
		tipT = 0.f;
		tipData.reset();
	}
	else {
		DrawTooltip(trigger && trigger->IsHovering(deltaTime), deltaTime);
	}
}

struct Demo::IStatementCard::TipData {
	std::vector<CardTip::Line> descLines;
	std::vector<CardTip::Line> statusLines;
};

void Demo::IStatementCard::DrawTooltip(bool hovering, unsigned long long deltaTime)
{
	using namespace CardTip;
	// Timed from SDL ticks, not the frame delta, so the fade runs at a steady speed however
	// many times a frame the scene draws.
	const unsigned long long now = SDL_GetTicks();
	float dtMs = (tipTick == 0 || now - tipTick > 100) ? 16.f : static_cast<float>(now - tipTick);
	tipTick = now;

	tipT = sdlgf::MoveToward(tipT, hovering ? 1.f : 0.f, dtMs / (hovering ? SHOW_MS : HIDE_MS));
	if (!hovering && tipT <= 0.f) {
		tipData.reset();
		return;
	}

	if (hovering) {
		if (!tipFontSprite) {
			tipFontSprite = std::make_shared<sdlgf::FontSprite>(
				graphicsDevice->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize));
			auto tex = graphicsDevice->GetAssets().GetTexture(L"assets/popup-borders.png");
			tipFrameSprite = std::make_shared<sdlgf::NineSliceSprite>(tex, FRAME_SRC, 6, 6, 6, 6);
			tipFrameSprite->SetScale(FRAME_SCALE);
			tipFillSprite = std::make_shared<sdlgf::NineSliceSprite>(tex, FILL_SRC, 2, 2, 2, 2);
			tipFillSprite->SetScale(FRAME_SCALE);
		}
		if (!tipData) tipData = std::make_shared<TipData>();
		auto& descLines = tipData->descLines;
		auto& statusLines = tipData->statusLines;
		descLines.clear();
		statusLines.clear();

		descLines.push_back({ Kind::Text, GetDescription(), L"", COLOR_TEXT, COLOR_TEXT });
		descLines.push_back({ Kind::Rule });
		descLines.push_back({ Kind::Stat, std::to_wstring(GetCost()), Tr(L"Cost: "), COLOR_LABEL, COLOR_GOLD });
		descLines.push_back({ Kind::Stat, GetInputsDescription(), Tr(L"Inputs: "), COLOR_LABEL, COLOR_TEXT });
		if (HasLimitedUses()) {
			descLines.push_back({ Kind::Stat, std::to_wstring(GetRemainingUses()) + L"/" + std::to_wstring(GetMaxUses()),
				Tr(L"Uses: "), COLOR_LABEL, COLOR_TEXT });
		}
		if (!IsPersistent()) {
			descLines.push_back({ Kind::Rule });
			descLines.push_back({ Kind::Text, Tr(L"Non-persistent: leaves the program at end of turn."), L"", COLOR_WARN, COLOR_WARN });
		}

		// Status effects get their own panel beside the description, so the card's text stays
		// short and the explanations read as a separate glossary.
		const auto effects = GetAppliedStatusEffects();
		if (!effects.empty()) {
			statusLines.push_back({ Kind::Text, Tr(L"STATUS EFFECTS"), L"", COLOR_GOLD, COLOR_GOLD });
			for (const auto& effect : effects) {
				const ModifierInfo info = GetModifierInfo(effect.type);
				statusLines.push_back({ Kind::Rule });
				statusLines.push_back({ Kind::Text, info.name, L"", COLOR_STATUS, COLOR_STATUS });
				statusLines.push_back({ Kind::Text, info.description, L"", COLOR_TEXT, COLOR_TEXT });
				statusLines.push_back({ Kind::Text, GetModifierStackingInfo(effect.stacksValue), L"", COLOR_LABEL, COLOR_LABEL });
			}
		}
	}
	if (!tipData || !tipFontSprite) return;

	auto manager = GetDraggableManager().lock();
	if (!manager) return;

	// Appear: rise into place while fading in. Disappear: the same, backwards.
	const float slide = (1.f - sdlgf::ease::OutCubic(tipT)) * SLIDE;
	const float alpha = sdlgf::ease::OutQuad(tipT);

	// The command is queued now and executed when the manager flushes its draw buffer.
	// If the card dies in between - pile-view cards are destroyed when that menu closes -
	// a captured raw 'this' would dangle, so gate the body on a weak reference.
	std::weak_ptr<sdlgf::IGameObject> self = weak_from_this();
	auto data = tipData;
	auto cmd = std::make_shared<sdlgf::CustomCommand>(
		[this, self, deltaTime, data, slide, alpha](std::function<void()> markFinished) {
		if (self.expired()) {
			markFinished();
			return;
		}
		const auto& descLines = data->descLines;
		const auto& statusLines = data->statusLines;
		const Layout descLayout = Measure(*tipFontSprite, descLines, MAX_TEXT_W);
		const Layout statusLayout = Measure(*tipFontSprite, statusLines, MAX_TEXT_W);

		// Visible world rectangle, so the panels never run off the screen.
		const auto [resW, resH] = camera->GetScreenResolution();
		const auto [viewL, viewT] = sdlgf::Utils::WindowToWorldCoords(*camera, 0.f, 0.f);
		const auto [viewR, viewB] = sdlgf::Utils::WindowToWorldCoords(*camera, static_cast<float>(resW), static_cast<float>(resH));

		const float cardX = GetWorldX();
		const float cardY = GetWorldY();
		const float cardH = static_cast<float>(GetHeight());

		// Below the card, or above it when there is no room underneath. The slide always
		// travels away from the card.
		float panelX = cardX;
		float panelY = cardY + cardH + GAP;
		float dir = -1.f;
		const float tallest = (std::max)(descLayout.h, statusLayout.h);
		if (panelY + tallest > viewB) {
			panelY = (std::max)(viewT, cardY - GAP - tallest);
			dir = 1.f;
		}
		panelY += slide * dir;
		const float totalW = descLayout.w + (statusLines.empty() ? 0.f : GAP + statusLayout.w);
		panelX = (std::max)(viewL, (std::min)(panelX, viewR - totalW));

		DrawPanel(graphicsDevice, *camera, *tipFontSprite, *tipFrameSprite, *tipFillSprite, descLayout, descLines, panelX, panelY, DESC_FILL, alpha, deltaTime);
		if (!statusLines.empty()) {
			DrawPanel(graphicsDevice, *camera, *tipFontSprite, *tipFrameSprite, *tipFillSprite, statusLayout, statusLines, panelX + descLayout.w + GAP, panelY, STATUS_FILL, alpha, deltaTime);
		}
		markFinished();
		});
	manager->QueueDraw(cmd);
}

bool Demo::IStatementCard::TryReclaim(std::weak_ptr<sdlgf::IGameObject> oldParent)
{
	auto p = oldParent.lock();
	if (!p) return false;

	auto container = std::dynamic_pointer_cast<CardContainer>(p);
	if (!container) return false;

	container->StoreCard(std::dynamic_pointer_cast<ICard>(shared_from_this()));
	return true;
}

std::shared_ptr<Demo::IBlockCard> Demo::IStatementCard::GetParentBlock() const
{
	if (auto parent = GetParent(); parent.has_value()) {
		return std::dynamic_pointer_cast<IBlockCard>(parent.value().lock());
	}
	return nullptr;
}

bool Demo::IStatementCard::IsQueuedInBlock() const
{
	return GetParentBlock() != nullptr;
}