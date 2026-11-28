#include "pch.h"
#include "TextButton.h"

Demo::TextButton::TextButton(std::shared_ptr<sdlgf::TransformManager> tm,
	float x, float y, float w, float h,
	std::string txtContent, std::shared_ptr<sdlgf::Font> f,
	std::function<void(sdlgf::ITrigger*)> onClick)
	: IButton(tm, x, y, w, h, 4)
{
	this->text = txtContent;
	this->wText = sdlgf::Utils::Utf8ToWide(txtContent);
	this->fontSprite = std::make_shared<sdlgf::FontSprite>(f);

	//Color & bg init
	this->textColors =
	{
		0xFFFFFFFF, // 0: IDLE (white)
		0xFFFFFF00, // 1: HOVER (yellow)
		0xFFFF0000, // 2: CLICKED (red)
		0xFF888888  // 3: DISABLED (grey)
	};

	this->bgColors = {
		sdlgf::ColorF(0.2f, 0.2f, 0.2f, 1.0f), // 0: IDLE (dark grey)
		sdlgf::ColorF(0.4f, 0.4f, 0.4f, 1.0f), // 1: HOVER (light grey)
		sdlgf::ColorF(0.1f, 0.8f, 0.1f, 1.0f), // 2: CLICKED (green)
		sdlgf::ColorF(0.2f, 0.2f, 0.2f, 0.5f)  // 3: DISABLED (slightly transparent)
	};

	this->hasOutline = false;
	this->outlineThickness = 0.0f;
	this->paddingX = 0.0f;
	this->paddingY = 0.0f;
	this->outlineColors = { sdlgf::ColorF(0,0,0,1), sdlgf::ColorF(0,0,0,1), sdlgf::ColorF(0,0,0,1), sdlgf::ColorF(0,0,0,0.5f) };

	this->SetOnReleaseLeft(onClick);
}


Demo::TextButton* Demo::TextButton::SetText(std::string newText)
{
	this->text = newText;
	this->wText = sdlgf::Utils::Utf8ToWide(newText);
	return this;
}

Demo::TextButton* Demo::TextButton::SetBackgroundColors(sdlgf::ColorF idle, sdlgf::ColorF hover, sdlgf::ColorF click, sdlgf::ColorF disabled)
{
	bgColors[0] = idle; bgColors[1] = hover; bgColors[2] = click; bgColors[3] = disabled;
	return this;
}

Demo::TextButton* Demo::TextButton::SetTextColors(DWORD idle, DWORD hover, DWORD click, DWORD disabled)
{
	textColors[0] = idle; textColors[1] = hover; textColors[2] = click; textColors[3] = disabled;
	return this;
}

Demo::TextButton* Demo::TextButton::SetOutline(float thickness, sdlgf::ColorF idle, sdlgf::ColorF hover, sdlgf::ColorF click, sdlgf::ColorF disabled)
{
	this->hasOutline = true;
	this->outlineThickness = thickness;
	this->outlineColors[0] = idle;
	this->outlineColors[1] = hover;
	this->outlineColors[2] = click;
	this->outlineColors[3] = disabled;
	return this;
}

Demo::TextButton* Demo::TextButton::SetPadding(float px, float py)
{
	this->paddingX = px;
	this->paddingY = py;
	return this;
}

void Demo::TextButton::Init(sdlgf::Camera* cam)
{
	this->trigger = std::make_shared<sdlgf::RectangleTrigger>
		(
			this->GetTransformManager(), shared_from_this(),
			this->width + this->paddingX * 2, this->height + this->paddingY * 2, 0, 0, 0, 1, 1
		);

	//lock the trigger
	this->trigger->SetLocalPosition(0, 0);

	this->uiCamera = cam;
	this->trigger->Init(cam);
	this->trigger->SetOnReleaseLeft(this->callback);
}

void Demo::TextButton::Draw(sdlgf::GraphicsDevice* gd, unsigned long long deltaTime)
{

	if (!this->fontSprite) return;

	int stateIndex = 0; // IDLE default
	if (this->currentState == ButtonState::HOVER) stateIndex = 1;

	else if (this->currentState == ButtonState::CLICKED || this->currentState == ButtonState::LISTENING) stateIndex = 2;

	else if (this->currentState == ButtonState::DISABLED) stateIndex = 3;

	auto currX = this->GetWorldX();
	auto currY = this->GetWorldY() + GetAnimOffsetY();

	if (hasOutline && gd && uiCamera) {
		float outW = (this->width + paddingX * 2 + outlineThickness * 2) * GetWorldScaleX();
		float outH = (this->height + paddingY * 2 + outlineThickness * 2) * GetWorldScaleY();
		float offX = outlineThickness * GetWorldScaleX();
		float offY = outlineThickness * GetWorldScaleY();

		gd->DrawRectangle(
			*uiCamera,
			currX, currY, outW, outH,
			0, 1, 1, offX, offY,
			outlineColors[stateIndex],
			true
		);
	}

	//draw button's background
	if (gd && uiCamera) {
		gd->DrawRectangle(
			*uiCamera,
			currX, currY, (this->width + paddingX * 2) * GetWorldScaleX(), (this->height + paddingY * 2) * GetWorldScaleY(),
			0, 1, 1, 0, 0,
			bgColors[stateIndex],
			true
		);
	}

	//draw button's text
	if (fontSprite && uiCamera) {
		fontSprite->Begin();
		fontSprite->SetScale(GetWorldScaleX(), GetWorldScaleY());
		fontSprite->SetPosition(currX + paddingX * GetWorldScaleX(), currY + paddingY * GetWorldScaleY());
		fontSprite->SetColor(textColors[stateIndex]);
		fontSprite->SetText(std::wstring(this->wText));
		fontSprite->Draw(*uiCamera, deltaTime);
		fontSprite->End();
	}

}