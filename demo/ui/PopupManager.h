#pragma once
#include "sdlgf.h"
#include "Sprites.h"
#include "Font.h"
#include "Texture.h"
#include "IconButton.h"
#include "KeyboardNavigator.h"
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <map>

namespace Demo {
    class Game;
    class PopupDynamicButton {
    public:
        std::shared_ptr<IconButton> backgroundBtn;
        std::wstring label;
        std::function<void()> onClick;

        PopupDynamicButton(std::shared_ptr<IconButton> btn, const std::wstring& text, std::function<void()> callback)
            : backgroundBtn(btn), label(text), onClick(callback) {
        }
    };

    struct PopupStyle {
        RECT bgSrcRect;
        int marginL, marginT, marginR, marginB;
        sdlgf::Color titleColor;
        sdlgf::Color msgColor;
        bool hasOutline;
        sdlgf::Color outlineColor;
    };

    class PopupManager {
    private:
        static PopupManager* instance;

        Game* game = nullptr;
        sdlgf::Camera* uiCamera = nullptr;

        std::shared_ptr<sdlgf::Texture> uiSheetTex;
        std::shared_ptr<sdlgf::Texture> borderSheetTex;
        std::shared_ptr<sdlgf::Font> font;
        std::shared_ptr<sdlgf::FontSprite> fontSprite;
        std::shared_ptr<sdlgf::NineSliceSprite> backgroundSprite;
        std::shared_ptr<sdlgf::TransformManager> internalTm;

        bool isActive = false;
        std::wstring currentTitle;
        std::wstring currentMessage;
        // Set only when the message was too wide for one line; Draw then renders these instead.
        std::vector<std::wstring> messageLines;
        float messageLineH = 0.0f;
        std::vector<std::shared_ptr<PopupDynamicButton>> activeButtons;

        std::vector<RECT> btnRectsSmall;
        std::vector<RECT> btnRectsMed;
        std::vector<RECT> btnRectsLarge;

        // Optional animated icon drawn between the title and the message (e.g. an obtained gear).
        std::shared_ptr<sdlgf::Texture> iconTexture; // keeps the texture iconSprite points at alive
        std::shared_ptr<sdlgf::AnimatedSprite> iconSprite;
        float iconSize = 0.0f;

        // Set by ShowWithSideIcon: the icon then sits left of the message instead of above it, so a
        // long message doesn't grow taller. Show() consumes pendingSideIconSize, so plain popups get 0.
        float pendingSideIconSize = 0.0f;
        float sideIconSize = 0.0f;
        // Size of the laid-out message block (all wrapped lines), used to centre it next to the icon.
        float messageW = 0.0f;
        float messageH = 0.0f;

        // Narration popups (ShowNarration): no title, and the message is justified - every line but
        // the last is stretched to the block's width. Show() consumes pendingJustify.
        bool pendingJustify = false;
        bool justifyMessage = false;
        void DrawJustifiedLine(const std::wstring& line, float x, float y, float width, unsigned long long deltaTime);

        // Open / close motion. The popup rises into place with a small overshoot while it fades in
        // and the backdrop dims; closing sinks and fades. Everything is by offset and opacity,
        // never scale, so the nine-slice frame and the buttons keep their pixel-exact size.
        // Timed from the wall clock rather than the frame delta: several scenes in the stack each
        // call DrawUI in the same frame, and a delta-driven clock would run once per call.
        float openMs = 1e6f;       // ms since Show()
        float closeMs = 0.0f;      // ms since Close()
        unsigned long long openStartTick = 0;
        unsigned long long closeStartTick = 0;
        bool closing = false;      // a closed popup is still being faded out
        float CurrentAlpha() const;
        float CurrentSlide() const;  // vertical offset in pixels, + is downwards

        float popupWidth = 400.0f;
        float popupHeight = 200.0f;
        float popupX = 0.0f;
        float popupY = 0.0f;

        PopupManager();
        ~PopupManager() = default;

        void LayoutButtons();
        KeyboardNavigator keyboardNavigator;
        std::vector<KeyboardNavigator::Candidate> CollectKeyboardCandidates();

    public:
        std::map<std::string, PopupStyle> styles;
        std::string currentStyle;

        static PopupManager* GetInstance();

        void Init(Game* game, std::shared_ptr<sdlgf::Texture> borderTex, std::shared_ptr<sdlgf::Texture> uiTex, std::shared_ptr<sdlgf::Font> popupFont);

        void SetUICamera(sdlgf::Camera* camera) { this->uiCamera = camera; }

        void RegisterStyle(const std::string& styleName, const PopupStyle& style);

        void Show(const std::string& styleName, const std::wstring& title, const std::wstring& message,
            const std::vector<std::pair<std::wstring, std::function<void()>>>& buttons);

        // Same as Show, with an animated icon (frames cut from iconTex) shown under the title,
        // scaled so its first frame is iconSize pixels tall.
        void ShowWithIcon(const std::string& styleName, const std::wstring& title, const std::wstring& message,
            const std::vector<std::pair<std::wstring, std::function<void()>>>& buttons,
            std::shared_ptr<sdlgf::Texture> iconTex, const std::vector<RECT>& iconFrames, float iconSize = 96.0f);

        // Same as ShowWithIcon, but the icon sits left of the message, vertically centred with it.
        // Used for long messages, where an icon above them would push the popup off a small screen.
        void ShowWithSideIcon(const std::string& styleName, const std::wstring& title, const std::wstring& message,
            const std::vector<std::pair<std::wstring, std::function<void()>>>& buttons,
            std::shared_ptr<sdlgf::Texture> iconTex, const std::vector<RECT>& iconFrames, float iconSize = 96.0f);

        // A narrator's note: no title, justified message, centred on screen like any popup.
        void ShowNarration(const std::string& styleName, const std::wstring& message,
            const std::vector<std::pair<std::wstring, std::function<void()>>>& buttons);

        void Close();
        bool IsActive() const { return isActive; }
        bool IsKeyboardNavigating() const { return isActive && keyboardNavigator.IsInKeyboardMode(); }

        void Update(unsigned long long deltaTime, sdlgf::Camera* uiCamera);
        void DrawUI(unsigned long long deltaTime, sdlgf::Camera* uiCamera);
    };
}