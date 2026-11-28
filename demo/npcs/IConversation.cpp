#include "pch.h"
#include "IConversation.h"
#include <InputManager.h>
#include <Application.h>
#include "AudioManager.h"
#include "SettingsManager.h"
#include <cmath>
#include <algorithm>

namespace {
	// --- Look ----------------------------------------------------------------------
	// Same language as the shop panels: a gold stepped frame around a dark fill. Text is cream on
	// dark, which reads on every background the box can sit over (the old grey box did not).
	constexpr RECT FRAME_SRC = { 128, 128, 160, 160 };  // stepped_gold, popup-borders.png
	constexpr RECT FILL_SRC = { 0, 0, 32, 32 };         // basic_blackwhite, tinted
	constexpr float FRAME_SCALE = 2.0f;
	constexpr float FILL_INSET = 6.0f;
	constexpr sdlgf::Color FILL_TINT = 0xFF1B1B29;
	constexpr sdlgf::Color PLATE_FILL_TINT = 0xFF2A2740;
	constexpr sdlgf::Color TEXT_COLOR = 0xFFF4F0DC;
	constexpr sdlgf::Color TEXT_SHADOW = 0xFF000000;
	constexpr sdlgf::Color NAME_COLOR = 0xFFFFD36B;
	constexpr sdlgf::Color NAME_OUTLINE = 0xFF000000;
	constexpr sdlgf::Color ARROW_COLOR = 0xFFFFD36B;

	constexpr float BOX_MARGIN = 20.0f;
	constexpr float TEXT_PAD_X = 30.0f;
	constexpr float CONTENT_TOP_PLATE = 26.0f;   // the plate only dips into the box by its own frame
	constexpr float CONTENT_TOP_PLAIN = 20.0f;
	constexpr float CONTENT_BOTTOM_PAD = 26.0f;  // leaves room for the advance arrow
	constexpr float MIN_BOX_H = 96.0f;
	// The plate's frame is FRAME_PX thick on every side, so the name needs that much plus real
	// breathing room inside it, or the letters touch the gold. Its height follows the name's.
	constexpr float FRAME_PX = 6.0f * FRAME_SCALE;
	constexpr float PLATE_PAD_X = FRAME_PX + 12.0f;
	constexpr float PLATE_PAD_Y = FRAME_PX + 5.0f;
	constexpr float PLATE_OVERLAP = FRAME_PX;    // the plate's bottom frame merges into the box's top frame
	constexpr float PLATE_INDENT = 24.0f;
	constexpr float NAME_SCALE = 1.5f;           // whole multiple of the pixel font, so strokes stay even

	// --- Motion ----------------------------------------------------------------------
	constexpr float OPEN_MS = 260.0f;
	constexpr float CLOSE_MS = 170.0f;
	constexpr float RISE_PX = 28.0f;
	constexpr float SINK_PX = 14.0f;
	constexpr float NUDGE_PX = 4.0f;
	constexpr float NUDGE_TAU_MS = 70.0f;
	constexpr float PLATE_POP_MS = 220.0f;

	sdlgf::Color WithAlpha(sdlgf::Color c, float a) {
		a = (std::max)(0.0f, (std::min)(1.0f, a));
		const unsigned alpha = static_cast<unsigned>(static_cast<float>(c >> 24) * a + 0.5f) & 0xFFu;
		return (c & 0x00FFFFFFu) | (alpha << 24);
	}

	bool IsSentenceEnd(wchar_t c) { return c == L'.' || c == L'!' || c == L'?' || c == L'\u2026'; }
	bool IsClauseEnd(wchar_t c) { return c == L',' || c == L';' || c == L':'; }

	// How long to wait after revealing the letter at `index`. Runs of dots ("...") get a short beat
	// per dot and a longer one after the last, so an ellipsis trails off instead of stuttering.
	unsigned long long DelayAfter(const std::wstring& text, size_t index) {
		constexpr unsigned long long BASE = 30;
		if (index + 1 >= text.size()) return BASE;
		const wchar_t c = text[index];
		const wchar_t next = text[index + 1];
		if (IsSentenceEnd(c)) return IsSentenceEnd(next) ? BASE + 110 : BASE + 260;
		if (IsClauseEnd(c)) return BASE + 120;
		return BASE;
	}
}

Demo::IConversation::IConversation(std::shared_ptr<sdlgf::FontSprite> fontSprite, int screenWidth, int screenHeight)
	: fontSprite(fontSprite), virtualWidth((float)screenWidth), virtualHeight((float)screenHeight)
{
}

void Demo::IConversation::AddLine(const DialogueLine& line)
{
	if (dialogueQueue.empty()) {
		isTyping = true;
		nextCharDelay = 30;
	}
	dialogueQueue.push(line);
}

void Demo::IConversation::Execute(unsigned long long deltaTime)
{
	if (dialogueQueue.empty()) {
		MarkFinished();
		return;
	}

	const float dt = static_cast<float>(deltaTime);
	openMs += dt;
	plateMs += dt;
	nudge = sdlgf::ExpApproach(nudge, 0.0f, NUDGE_TAU_MS, dt);

	// The last line has been dismissed: let the box leave, then finish. Input is ignored meanwhile.
	if (closing) {
		closeMs += dt;
		if (closeMs >= CLOSE_MS) MarkFinished();
		return;
	}

	const auto& currentLine = dialogueQueue.front();

	if (isTyping) {
		timer += deltaTime;
		if (timer >= nextCharDelay) {
			timer = 0;
			if (currentCharIndex < currentLine.content.length()) {
				currentCharIndex++;
				displayedContent = currentLine.content.substr(0, currentCharIndex);
				const wchar_t revealed = currentLine.content[currentCharIndex - 1];
				nextCharDelay = DelayAfter(currentLine.content, currentCharIndex - 1);
				// A blip per letter; spaces and punctuation stay silent, which also makes the pauses audible.
				if (revealed != L' ' && !IsSentenceEnd(revealed) && !IsClauseEnd(revealed)) {
					sdlgf::AudioManager::GetInstance()->Play(currentLine.voiceClip.has_value() ? currentLine.voiceClip.value() : "bleep5");
				}
			}
			else {
				isTyping = false;
			}
		}
	}

	auto input = sdlgf::InputManager::GetInstance();
	const int keyAccept = SettingsManager::GetInstance()->GetKeybind("ACCEPT");
	bool advance = false;
	if (input->MouseDown(sdlgf::InputManager::MouseButton::Left)) {
		input->ConsumeMouseButton(sdlgf::InputManager::MouseButton::Left);
		advance = true;
	}
	else if (input->KeyDown(keyAccept)) {
		input->ConsumeKey(keyAccept);
		advance = true;
	}
	if (advance) {
		nudge = NUDGE_PX;
		if (isTyping) {
			displayedContent = currentLine.content;
			currentCharIndex = currentLine.content.length();
			isTyping = false;
		}
		else if (dialogueQueue.size() == 1) {
			// Keep the line in the queue so the box can still draw it while it leaves.
			closing = true;
			closeMs = 0.0f;
		}
		else {
			dialogueQueue.pop();
			ResetAnimation();
		}
	}
}

void Demo::IConversation::EnsurePanel(sdlgf::GraphicsDevice* gd)
{
	if (frameSprite) return;
	auto tex = gd->GetAssets().GetTexture(L"assets/popup-borders.png");
	auto make = [&](RECT src, int margin, float scale, sdlgf::Color tint) {
		auto s = std::make_shared<sdlgf::NineSliceSprite>(tex, src, margin, margin, margin, margin);
		s->SetScale(scale);
		s->SetColor(tint);
		return s;
	};
	frameSprite = make(FRAME_SRC, 6, FRAME_SCALE, 0xFFFFFFFF);
	fillSprite = make(FILL_SRC, 2, FRAME_SCALE, FILL_TINT);
	plateFrameSprite = make(FRAME_SRC, 6, FRAME_SCALE, 0xFFFFFFFF);
	plateFillSprite = make(FILL_SRC, 2, FRAME_SCALE, PLATE_FILL_TINT);
}

void Demo::IConversation::Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCamera, unsigned long long deltaTime)
{
	if (dialogueQueue.empty() || IsFinished() || !gd || !uiCamera) return;

	const auto& currentLine = dialogueQueue.front();
	EnsurePanel(gd);

	// The speaker changed: the nameplate pops again.
	if (plateName != currentLine.name) {
		plateName = currentLine.name;
		plateMs = 0.0f;
	}

	// Overall presence: rises in with a little overshoot, fades out on the way out.
	float alpha = sdlgf::ease::OutQuad(openMs / OPEN_MS);
	float slide = RISE_PX * (1.0f - sdlgf::ease::OutBack(openMs / OPEN_MS));
	if (closing) {
		const float c = sdlgf::ease::Clamp01(closeMs / CLOSE_MS);
		alpha *= 1.0f - c;
		slide += SINK_PX * sdlgf::ease::InQuad(c);
	}
	slide += nudge;
	if (alpha <= 0.0f) return;

	float leftEdge = -virtualWidth / 2.0f;
	float rightEdge = virtualWidth / 2.0f;
	float bottomEdge = virtualHeight / 2.0f;

	auto drawPortrait = [&](const std::optional<std::shared_ptr<sdlgf::ISprite>>& portrait, float x) {
		if (!portrait.has_value() || !portrait.value()) return;
		auto sprite = portrait.value();
		const sdlgf::Color tint = sprite->GetColor();
		sprite->SetColor(WithAlpha(tint, alpha));
		sprite->SetPosition(x, bottomEdge - 180.0f + slide);
		sprite->Begin();
		sprite->Draw(*uiCamera, deltaTime);
		sprite->End();
		sprite->SetColor(tint);
	};
	drawPortrait(currentLine.left, leftEdge + 100.0f);
	drawPortrait(currentLine.right, rightEdge - 100.0f);

	const bool hasName = !currentLine.name.empty();
	const float boxWidth = virtualWidth - 2.0f * BOX_MARGIN;
	const float contentTop = hasName ? CONTENT_TOP_PLATE : CONTENT_TOP_PLAIN;

	float contentHeight = 0.0f;
	if (fontSprite) {
		fontSprite->SetScale(1.f, 1.f);
		if (wrappedSource != currentLine.content) {
			wrappedSource = currentLine.content;
			wrappedContent = WrapToWidth(currentLine.content, boxWidth - TEXT_PAD_X * 2.0f);
		}
		// Sized from the whole line, not the typed-so-far part, so the box doesn't grow mid-line.
		fontSprite->SetText(wrappedContent);
		contentHeight = static_cast<float>(fontSprite->GetHeight());
	}

	const float boxHeight = (std::max)(MIN_BOX_H, contentTop + contentHeight + CONTENT_BOTTOM_PAD);
	const float boxX = leftEdge + BOX_MARGIN;
	const float boxY = bottomEdge - boxHeight - BOX_MARGIN + slide;

	// --- Panel: gold frame, dark fill inset inside it ---------------------------------
	frameSprite->SetColor(WithAlpha(0xFFFFFFFF, alpha));
	frameSprite->SetTargetSize(boxWidth, boxHeight);
	frameSprite->SetPosition(boxX, boxY);
	frameSprite->Begin(); frameSprite->Draw(*uiCamera, deltaTime); frameSprite->End();

	fillSprite->SetColor(WithAlpha(FILL_TINT, alpha));
	fillSprite->SetTargetSize(boxWidth - FILL_INSET * 2.0f, boxHeight - FILL_INSET * 2.0f);
	fillSprite->SetPosition(boxX + FILL_INSET, boxY + FILL_INSET);
	fillSprite->Begin(); fillSprite->Draw(*uiCamera, deltaTime); fillSprite->End();

	// --- Nameplate: a tab overlapping the top edge, pops when the speaker changes ------
	float plateX = 0.0f, plateY = 0.0f, plateW = 0.0f, plateH = 0.0f;
	float nameW = 0.0f, nameH = 0.0f;
	if (hasName && fontSprite) {
		fontSprite->SetScale(NAME_SCALE, NAME_SCALE);
		fontSprite->SetText(std::wstring(currentLine.name));
		nameW = static_cast<float>(fontSprite->GetWidth()) * NAME_SCALE;
		nameH = static_cast<float>(fontSprite->GetHeight()) * NAME_SCALE;
		fontSprite->SetScale(1.f, 1.f);

		const float pop = sdlgf::ease::Clamp01(plateMs / PLATE_POP_MS);
		const float plateAlpha = alpha * sdlgf::ease::OutQuad(pop);
		const float plateLift = 6.0f * (1.0f - sdlgf::ease::OutBack(pop));  // starts a little low, settles up
		plateW = nameW + PLATE_PAD_X * 2.0f;
		plateH = nameH + PLATE_PAD_Y * 2.0f;
		plateX = boxX + PLATE_INDENT;
		plateY = boxY - plateH + PLATE_OVERLAP + plateLift;

		plateFrameSprite->SetColor(WithAlpha(0xFFFFFFFF, plateAlpha));
		plateFrameSprite->SetTargetSize(plateW, plateH);
		plateFrameSprite->SetPosition(plateX, plateY);
		plateFrameSprite->Begin(); plateFrameSprite->Draw(*uiCamera, deltaTime); plateFrameSprite->End();

		plateFillSprite->SetColor(WithAlpha(PLATE_FILL_TINT, plateAlpha));
		plateFillSprite->SetTargetSize(plateW - FILL_INSET * 2.0f, plateH - FILL_INSET * 2.0f);
		plateFillSprite->SetPosition(plateX + FILL_INSET, plateY + FILL_INSET);
		plateFillSprite->Begin(); plateFillSprite->Draw(*uiCamera, deltaTime); plateFillSprite->End();
	}

	// --- Advance arrow: bottom-right, gold with a dark edge, bobbing once the line is complete ----
	if (!isTyping && !closing) {
		const float triangleWidth = 16.0f;
		const float triangleHeight = 10.0f;
		const float bounce = std::sin(static_cast<float>(sdlgf::Platform::GetTicksMs()) * 0.006f) * 3.0f;
		const float cx = boxX + boxWidth - 34.0f;
		const float topY = boxY + boxHeight - triangleHeight - 16.0f + bounce;
		gd->SetAlphaBlending(true);
		gd->DrawTriangle(*uiCamera, cx, topY - 2.0f, triangleWidth + 6.0f, triangleHeight + 5.0f, WithAlpha(0xFF000000, alpha), true);
		gd->DrawTriangle(*uiCamera, cx, topY, triangleWidth, triangleHeight, WithAlpha(ARROW_COLOR, alpha), true);
		gd->SetAlphaBlending(false);
	}

	if (fontSprite) {
		fontSprite->Begin();

		if (hasName) {
			const float pop = sdlgf::ease::Clamp01(plateMs / PLATE_POP_MS);
			const float plateAlpha = alpha * sdlgf::ease::OutQuad(pop);
			fontSprite->SetScale(NAME_SCALE, NAME_SCALE);
			fontSprite->SetPosition(plateX + PLATE_PAD_X, plateY + (plateH - nameH) / 2.0f);
			fontSprite->SetColor(WithAlpha(NAME_COLOR, plateAlpha));
			fontSprite->SetOutline(true, WithAlpha(NAME_OUTLINE, plateAlpha), 2.f);
			fontSprite->SetText(std::wstring(currentLine.name));
			fontSprite->Draw(*uiCamera, deltaTime);
		}

		// Body text: cream with a 1px drop shadow, which keeps the pixel strokes crisp.
		fontSprite->SetOutline(false);
		fontSprite->SetScale(1.f, 1.f);
		const std::wstring typed = wrappedContent.substr(0, (std::min)(displayedContent.size(), wrappedContent.size()));
		fontSprite->SetText(typed);
		const float textX = boxX + TEXT_PAD_X;
		const float textY = boxY + contentTop;
		fontSprite->SetColor(WithAlpha(TEXT_SHADOW, alpha * 0.75f));
		fontSprite->SetPosition(textX + 1.0f, textY + 1.0f);
		fontSprite->Draw(*uiCamera, deltaTime);
		fontSprite->SetColor(WithAlpha(TEXT_COLOR, alpha));
		fontSprite->SetPosition(textX, textY);
		fontSprite->Draw(*uiCamera, deltaTime);

		fontSprite->End();
	}
}

std::wstring Demo::IConversation::WrapToWidth(const std::wstring& text, float maxWidth)
{
	std::wstring out = text;
	size_t lineStart = 0;
	size_t lastSpace = std::wstring::npos;
	for (size_t i = 0; i <= out.size(); ++i) {
		const wchar_t c = i == out.size() ? L'\n' : out[i];
		if (c != L' ' && c != L'\n') continue;

		fontSprite->SetText(out.substr(lineStart, i - lineStart));
		if (fontSprite->GetWidth() > maxWidth && lastSpace != std::wstring::npos) {
			out[lastSpace] = L'\n';
			lineStart = lastSpace + 1;
		}

		if (c == L'\n') {
			lineStart = i + 1;
			lastSpace = std::wstring::npos;
		}
		else {
			lastSpace = i;
		}
	}
	return out;
}

void Demo::IConversation::ResetAnimation() {
	displayedContent = L"";
	currentCharIndex = 0;
	timer = 0;
	nextCharDelay = 30;
	isTyping = true;
}
