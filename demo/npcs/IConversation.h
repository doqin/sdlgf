#pragma once
#include <Extras/ICommand.h>
#include <Sprites.h>
#include <GraphicsDevice.h>
#include <Camera.h>
#include <queue>
#include "DialogueLine.h"

namespace Demo {
	class IConversation : public sdlgf::ICommand {
	private:
		std::queue<DialogueLine> dialogueQueue;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		float virtualWidth;
		float virtualHeight;
		std::wstring displayedContent;
		size_t currentCharIndex = 0;
		unsigned long long timer = 0;
		// How long the typewriter waits before the next letter: a base pace, plus a beat after
		// punctuation so sentences breathe.
		unsigned long long nextCharDelay = 30;
		bool isTyping = false;

		// --- Motion ---------------------------------------------------------------
		// The box rises into place and fades in, leaves the same way, and gives a small nudge when
		// the player advances. The speaker's nameplate pops when the speaker changes.
		float openMs = 0.0f;
		float closeMs = 0.0f;
		bool closing = false;      // the last line was dismissed; the box is on its way out
		float nudge = 0.0f;        // px the box is pushed down by an advance, decaying to 0
		float plateMs = 0.0f;      // ms since the nameplate last changed
		std::wstring plateName;    // the name the plate currently shows

		// The panel is built lazily on the first Draw, which is where a GraphicsDevice is available.
		std::shared_ptr<sdlgf::NineSliceSprite> frameSprite;
		std::shared_ptr<sdlgf::NineSliceSprite> fillSprite;
		std::shared_ptr<sdlgf::NineSliceSprite> plateFrameSprite;
		std::shared_ptr<sdlgf::NineSliceSprite> plateFillSprite;
		void EnsurePanel(sdlgf::GraphicsDevice* gd);
		// currentLine.content with some spaces swapped for '\n' so it fits the box. Same length
		// as the source, so the typewriter's character index maps straight onto it.
		std::wstring wrappedSource;
		std::wstring wrappedContent;
		void ResetAnimation();
		std::wstring WrapToWidth(const std::wstring& text, float maxWidth);
	public:
		IConversation(std::shared_ptr<sdlgf::FontSprite> fontSprite, int screenWidth, int screenHeight);

		void AddLine(const DialogueLine& line);

		void Execute(unsigned long long deltaTime) override;

		void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCamera, unsigned long long deltaTime);
	};
}

