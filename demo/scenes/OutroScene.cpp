#include "pch.h"
#include "ScreenTransition.h"
#include "OutroScene.h"
#include "MainFont.h"
#include "LocalizationManager.h"

void Demo::OutroScene::Init() {
    font = game->GetGraphicsDevice()->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize);
    fontSprite = std::make_shared<sdlgf::FontSprite>(font);

    float sw = game->GetVirtualWidth();
    float sh = game->GetVirtualHeight();
    conversation = std::make_shared<IConversation>(fontSprite, sw, sh);

    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"Did I... actually make it out?") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"The digital world is collapsing behind me. I can see the code breaking apart.") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"All those battles, those terminals, those glitched creatures...") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"It felt so real. But now the light is pulling me back.") });
    conversation->AddLine({ .name = Tr(L"???"), .content = Tr(L"Hey! Wake up! Are you okay?") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"I open my eyes. I'm back in my room. My phone is still on the suspicious webpage.") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"A message on the screen reads: \"Session terminated. Welcome back to reality.\"") });
    conversation->AddLine({ .name = Tr(L"Player"), .content = Tr(L"I immediately close the tab and take a deep breath. Never again.") });
}

void Demo::OutroScene::Update(unsigned long long deltaTime) {
    auto inpMan = sdlgf::InputManager::GetInstance();
    inpMan->ReadMouse(deltaTime);
    inpMan->ReadKeyboard(deltaTime);

    if (conversation) {
        conversation->Execute(deltaTime);
        if (conversation->IsFinished()) {
            conversation = nullptr;
        }
    }

    if (!conversation && !hasTransitioned) {
        // Sew the screen shut, fall back to the main menu behind it, then open onto it.
        auto sceMan = game->GetSceneManager();
        hasTransitioned = ScreenTransition::Get().Play([sceMan]() {
            sdlgf::AudioManager::GetInstance()->PlayBGM_Fade("bgm_sky", 0.9f, 1.5f);
            sceMan->GoToScene(0);
            });
    }

    this->uiCamera.Update();
}

void Demo::OutroScene::DrawWorld(unsigned long long deltaTime) {
    auto gd = game->GetGraphicsDevice();
    if (gd->BeginDraw()) {
        gd->EndDraw();
    }
}

void Demo::OutroScene::DrawUI(unsigned long long deltaTime)
{
    auto gd = game->GetGraphicsDevice();
    if (gd->BeginDraw()) {

        if (conversation) {
            conversation->Draw(gd, &this->uiCamera, deltaTime);
        }

        sdlgf::InputManager::GetInstance()->DrawCursor(&this->uiCamera, deltaTime);

        gd->EndDraw();
    }
}