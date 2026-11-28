#include "pch.h"
#include "ScreenTransition.h"
#include "CreditsScene.h"
#include "MainFont.h"
#include "LocalizationManager.h"
#include "InputManager.h"
#include <algorithm>
#include "Keys.h"
#include "IScene.h"

namespace Demo
{
	void CreditsScene::UpdateLayout()
	{
		float sw = static_cast<float>(game->GetVirtualWidth());
		float sh = static_cast<float>(game->GetVirtualHeight());

		backButton->SetLocalPosition(-sw / 2.0f + 32.f, -sh / 2.0f + 32.f);
		float bottomY = sh / 2.0f - 64.f;
		btnPrevPage->SetLocalPosition(-160.f - 18.f, bottomY);
		btnNextPage->SetLocalPosition(160.f - 18.f, bottomY);
	}

	void CreditsScene::DrawBackground(unsigned long long deltaTime)
	{
		float sw = static_cast<float>(game->GetVirtualWidth());
		float sh = static_cast<float>(game->GetVirtualHeight());

		game->GetGraphicsDevice()->DrawRectangle(0.0f, 0.0f, sw, sh, 0xFF000000, true);

		const sdlgf::Color polyColor = 0xFF9cdb43;

		static float timeAcc = 0.0f;
		timeAcc += static_cast<float>(deltaTime) * 0.001f;

		for (int i = 0; i < 15; ++i) {
			float size = 100.0f + (i % 3) * 50.0f;
			float margin = size * 2.0f;
			float bx = std::fmod((i * 123.0f) + timeAcc * 10.0f, sw + margin * 2.0f) - margin;
			float by = std::fmod((i * 456.0f) + timeAcc * 5.0f, sh + margin * 2.0f) - margin;
			float angle = timeAcc * 0.1f + i;

			float glitchSize = size + std::sinf(timeAcc * 2.0f + i) * 5.0f;

			float prevX = bx + std::cosf(angle) * glitchSize;
			float prevY = by + std::sinf(angle) * glitchSize;

			for (int v = 1; v <= 5; ++v) {
				float vAngle = angle + (v * 72.0f * 3.14159f / 180.0f);
				float vx = bx + std::cosf(vAngle) * glitchSize;
				float vy = by + std::sinf(vAngle) * glitchSize;

				game->GetGraphicsDevice()->DrawLine(prevX, prevY, vx, vy, polyColor);
				prevX = vx;
				prevY = vy;
			}
		}
	}

	void CreditsScene::DrawOverlay(unsigned long long deltaTime)
	{
		auto gd = game->GetGraphicsDevice();
		float sw = static_cast<float>(game->GetVirtualWidth());
		float sh = static_cast<float>(game->GetVirtualHeight());

		gd->SetAlphaBlending(true);
		gd->DrawRectangle(uiCamera, -sw / 2.f, -sh / 2.f, sw, sh, COLOR_ARGB(200, 0, 0, 0), true);
		gd->SetAlphaBlending(false);
	}

	void CreditsScene::DrawCreditsText(unsigned long long deltaTime)
	{
		if (creditsPages.empty() || currentPage < 0 || currentPage >= creditsPages.size()) return;

		float sh = static_cast<float>(game->GetVirtualHeight());

		fontSprite->Begin();
		fontSprite->SetOutline(true, 0xFF000000, 2.f);

		float currentY = -sh * 0.42f; //start y
		const auto& lines = creditsPages[currentPage];

		for (size_t i = 0; i < lines.size(); i++)
		{
			if (lines[i].empty()) {
				currentY += 20.f;
				continue;
			}

			bool isTitle = (i == 0);
			float scale = isTitle ? 2.2f : 1.8f; //type font scale

			fontSprite->SetScale(scale, scale);
			fontSprite->SetText(std::wstring(lines[i]));

			float textWidth = fontSprite->GetWidth() * scale;
			float textHeight = fontSprite->GetHeight() * scale;

			float xPos = -textWidth / 2.0f;

			if (isTitle) fontSprite->SetColor(0xFFfce74c);
			else fontSprite->SetColor(0xFFFFFFFF);

			fontSprite->SetPosition(xPos, currentY);
			fontSprite->Draw(uiCamera, deltaTime);

			float padding = isTitle ? 32.f : 16.f;
			currentY += textHeight + padding;
		}
		fontSprite->End();
	}

	void CreditsScene::DrawPagination(unsigned long long deltaTime)
	{
		float sh = static_cast<float>(game->GetVirtualHeight());

		fontSprite->Begin();
		fontSprite->SetScale(1.5f, 1.5f);
		std::wstring pageText = Tr(L"Page ") + std::to_wstring(currentPage + 1) + L" / " + std::to_wstring(creditsPages.size());
		fontSprite->SetText(std::move(pageText));

		float pWidth = fontSprite->GetWidth() * 1.5f;
		float pHeight = fontSprite->GetHeight() * 1.5f;
		float bottomY = sh / 2.0f - 48.f;

		fontSprite->SetPosition(-pWidth / 2.f, bottomY - pHeight / 2.f + 16.f);
		fontSprite->Draw(uiCamera, deltaTime);
		fontSprite->End();
	}

	void CreditsScene::Init()
	{
		transformManager = std::make_shared<sdlgf::TransformManager>();
		lastScreenWidth = game->GetVirtualWidth();
		lastScreenHeight = game->GetVirtualHeight();

		// Load Assets
		font = game->GetGraphicsDevice()->GetAssets().GetFont(Demo::kMainFontName, Demo::kMainFontSize);
		fontSprite = std::make_shared<sdlgf::FontSprite>(font);
		fontSprite->SetColor(0xFFFFFFFF);

		//bgTex = std::make_shared<sdlgf::Texture>(game->GetGraphicsDevice());
		//bgTex->LoadTexture(L"assets/test-background.png");

		uiSheetTex = game->GetGraphicsDevice()->GetAssets().GetTexture(L"./assets/ui.png");

		placeholderTex = game->GetGraphicsDevice()->GetAssets().GetTexture(L"./assets/ui-pack.png");

		backButton = std::make_shared<Demo::IconButton>(transformManager, 0, 0, 96, 32, uiSheetTex, 3);
		backButton->SetSpriteRects(sdlgf::Utils::CreateRectsVertical(96, 48, 48, 16, 3));
		backButton->SetOnReleaseLeft([this](sdlgf::ITrigger*) { this->isGoingBack = true; });
		backButton->SetSpriteScale(2.f, 2.f);

		auto CreatePageBtn = [&](int srcX, int srcY, const std::function<void(sdlgf::ITrigger*)>& action) {

			auto btn = std::make_shared<Demo::IconButton>(transformManager, 0, 0, 36, 33, uiSheetTex, 3);

			btn->SetSpriteCoords(srcX, srcY, 16, 16, 0);
			btn->SetSpriteScale(3.f, 3.f);
			btn->SetOnReleaseLeft(action);
			return btn;
			};

		btnPrevPage = CreatePageBtn(240, 96, [this](sdlgf::ITrigger*) {
			if (currentPage > 0) currentPage--;
			});

		btnNextPage = CreatePageBtn(240, 112, [this](sdlgf::ITrigger*) {
			if (currentPage < creditsPages.size() - 1) currentPage++;
			});

		std::shared_ptr<Demo::IButton> buttons[] = { backButton, btnPrevPage, btnNextPage };
		for (auto& btn : buttons)
		{
			if (btn)
			{
				btn->Init(&uiCamera);
				uiButtons.push_back(btn);
			}
		}

		//check and change this if theres misconception
		creditsPages.push_back({
			Tr(L"-- GAME DESIGN & CONCEPT --"),
			L"",
			L"24520763 - Khang Tuan Nguyen",
			L"",
			L"23521334 - Quynh Pham Truc Ngoc",
			L"",
			L"25520200 - Chi Tran To Viet",
			L"",
			L"24521166 - Ngoc Tran Thi Hoai",
			L"",
			L"24520743 - Khang Le Nguyen Huu"
			});

		creditsPages.push_back({
			Tr(L"-- PROGRAMMING & ENGINEERING --"),
			L"",
			L"sdlgf Custom Engine",
			L"C++ / DirectX 9",
			L"",
			Tr(L"Lead Programmer: ") + L"Khang Tuan Nguyen",
			L"",
			Tr(L"Gameplay Mechanics:"),
			L"Quynh Pham Truc Ngoc",
			L"Chi Tran To Viet",
			L"Ngoc Tran Thi Hoai",
			L"Khang Le Nguyen Huu"
			});
		creditsPages.push_back({
			Tr(L"-- ART & VISUAL RESOURCES --"),
			L"",
			Tr(L"Tilesets & Animations: ") + L"Khang Tuan Nguyen",
			L"",
			Tr(L"UI & Icons: ") + L"Khang Tuan Nguyen",
			L"",
			Tr(L"Character Sprites: ") + L"Khang Tuan Nguyen",
			L"",
			Tr(L"Enemy Sprites: ") + L"Chi Tran To Viet",
			L"",
			L"Fonts: StatusPlz, Arcade Among 2"
			});
		creditsPages.push_back({
			Tr(L"-- AUDIO RESOURCES --"),
			L"Inventory Open: LittleRobotSoundFactory",
			L"- https://freesound.org/s/270393/",
			L"Close Bag: by TriqyStudio",
			L"- https://freesound.org/s/467605/",
			L"Character Footsteps: Nebula Audio",
			L"- https://nebula-audio.itch.io",
			L"Sounds: JDSherbert",
			L"– https://jdsherbert.itch.io",
			L"Card Deck 1: Geoff-Bremner-Audio",
			L"- https://freesound.org/s/682449/"
			});
		creditsPages.push_back({
			Tr(L"-- AUDIO RESOURCES --"),
			L"Card Deck 2: Paul Sinnett",
			L"- https://freesound.org/s/404015/",
			L"Checkpoint: by Vicces1212",
			L"- https://freesound.org/s/123751/",
			L"Arcade Music Loop: by joshuaempyre",
			L"- https://freesound.org/s/251461/",
			L"Not Jam Music Pack 1 + 2 - https://not-jam.itch.io/",
			L"Battle: BloodPixelHero",
			L"- https://freesound.org/s/724507/",
			L"Battle: levelclearer",
			L"- https://freesound.org/s/346200/"
			});
		creditsPages.push_back({
			Tr(L"-- AUDIO RESOURCES --"),
			L"Retro, Coin Collect: LilMati",
			L"- https://freesound.org/s/515736/",
			L"Coin_C: cabled_mess ",
			L"- https://freesound.org/s/350871/",
			L"Text/Dialogue Bleeps: dmochas",
			L"- https://dmochas-assets.itch.io/dmochas-bleeps-pack",
			Tr(L"Licensed under CC BY 4.0 & Public Domain")
			});
		creditsPages.push_back({
			Tr(L"-- SPECIAL THANKS --"),
			L"",
			Tr(L"Supervisor: ") + L"Hai Vu Tuan",
			L"",
			Tr(L"My eyes becuz it didn't give up at 2A.M"), //just a joke, delete this shjet if we need to
			L"",
			Tr(L"You guys, for playing this game!")
			});
		UpdateLayout();
		transformManager->RebuildHierarchy();
	}

	std::vector<KeyboardNavigator::Candidate> CreditsScene::CollectKeyboardCandidates()
	{
		std::vector<KeyboardNavigator::Candidate> candidates;
		for (auto& button : uiButtons) {
			if (!button || button->GetState() == IButton::ButtonState::DISABLED) {
				continue;
			}
			candidates.push_back({
				button,
				button->GetWorldX(),
				button->GetWorldY(),
				(float)button->GetWidth(),
				(float)button->GetHeight(),
				[button]() { button->Activate(); }
				});
		}
		return candidates;
	}

	void CreditsScene::Update(unsigned long long deltaTime)
	{
		auto inpMan = sdlgf::InputManager::GetInstance();
		inpMan->ReadMouse(deltaTime);
		inpMan->ReadKeyboard(deltaTime);

		for (auto& button : uiButtons) button->Update(deltaTime);

		keyboardNavigator.Update(deltaTime, CollectKeyboardCandidates());

		transformManager->UpdateAll();
		camera.Update();

		if (this->isGoingBack && !this->backQueued)
		{
			// Nothing below may touch `this`: the scene is deleted when the swap runs.
			auto sm = this->game->GetSceneManager();
			this->backQueued = ScreenTransition::Get().PlayQuick([sm]() {
				sm->GoToPrevious();
				sm->PopScene();
				});
			return;
		}
	}

	void CreditsScene::DrawWorld(unsigned long long deltaTime)
	{
		auto gd = game->GetGraphicsDevice();

		if (gd->BeginDraw()) {
			DrawBackground(deltaTime);
			gd->EndDraw();
		}
	}

	void CreditsScene::DrawUI(unsigned long long deltaTime)
	{
		auto gd = game->GetGraphicsDevice();

		if (gd->BeginDraw()) {
			DrawOverlay(deltaTime);

			for (auto& btn : uiButtons) btn->Draw(gd, deltaTime);

			DrawCreditsText(deltaTime);
			DrawPagination(deltaTime);

			keyboardNavigator.Draw(gd, uiCamera, CollectKeyboardCandidates());
			if (!keyboardNavigator.IsInKeyboardMode()) {
				sdlgf::InputManager::GetInstance()->DrawCursor(&this->uiCamera, deltaTime);
			}
			gd->EndDraw();
		}
	}
}