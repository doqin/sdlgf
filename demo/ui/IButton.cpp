#include "pch.h"
#include "IButton.h"
#include "AudioManager.h"
void Demo::IButton::SetOnReleaseLeft(std::function<void(sdlgf::ITrigger*)> cb)
{
	//save the button's feature
	this->callback = cb;

	if (this->trigger && this->callback)
	{
		this->trigger->SetOnReleaseLeft(this->callback);
	}
}

//check if the cursor is hovering over the button.
void Demo::IButton::Update(unsigned long long deltaTime)
{
	if (!this->trigger)
		return;

	//update trigger
	this->trigger->Update(deltaTime);

	ButtonState oldState = this->currentState;

	if (this->currentState == ButtonState::LISTENING || this->currentState == ButtonState::DISABLED)
	{
		TickAnim(deltaTime);
		return;
	}

	//change button state
	if (this->trigger->IsHeldLeft(deltaTime)) {
		this->currentState = ButtonState::CLICKED;
	}
	else if (this->trigger->IsHovering(deltaTime))
	{
		this->currentState = ButtonState::HOVER;
	}
	else
		this->currentState = ButtonState::IDLE;

	//isolate logic between button's state / cursor's state
	if (this->trigger->IsHovering(deltaTime)) {
		if (this->trigger->IsHeldLeft(deltaTime)) {
			sdlgf::InputManager::GetInstance()->SwitchCursor(sdlgf::InputManager::CursorType::CLICK);
		}
		else {
			sdlgf::InputManager::GetInstance()->SwitchCursor(sdlgf::InputManager::CursorType::POINTER);
		}
	}

	if (oldState == ButtonState::IDLE && this->currentState == ButtonState::HOVER)
	{
		sdlgf::AudioManager::GetInstance()->Play(btnHoverSfxName);
	}

	if (oldState != ButtonState::CLICKED && this->currentState == ButtonState::CLICKED)
	{
		sdlgf::AudioManager::GetInstance()->Play(btnClickSfxName);
	}

	TickAnim(deltaTime);
}

void Demo::IButton::TickAnim(unsigned long long deltaTime)
{
	const bool hovered = this->currentState == ButtonState::HOVER || this->currentState == ButtonState::CLICKED;
	const bool pressed = this->currentState == ButtonState::CLICKED;
	const float dt = static_cast<float>(deltaTime);
	hoverT = sdlgf::MoveToward(hoverT, hovered ? 1.f : 0.f, dt / HOVER_MS);
	pressT = sdlgf::MoveToward(pressT, pressed ? 1.f : 0.f, dt / PRESS_MS);
}

float Demo::IButton::GetAnimOffsetY() const
{
	if (!animEnabled) return 0.f;
	return -HOVER_LIFT_PX * sdlgf::ease::OutBack(hoverT) + PRESS_SINK_PX * sdlgf::ease::OutQuad(pressT);
}

void Demo::IButton::PlayHoverSfx()
{
	sdlgf::AudioManager::GetInstance()->Play(btnHoverSfxName);
}

void Demo::IButton::Activate()
{
	if (this->currentState == ButtonState::LISTENING || this->currentState == ButtonState::DISABLED)
	{
		return;
	}

	sdlgf::AudioManager::GetInstance()->Play(btnClickSfxName);

	if (this->callback)
	{
		this->callback(this->trigger.get());
	}
}

