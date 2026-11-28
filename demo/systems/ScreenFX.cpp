#include "pch.h"
#include "ScreenFX.h"
#include <algorithm>
#include "PostProcess.h"
#include "SettingsManager.h"

namespace {
	sdlgf::PostProcess* g_post = nullptr;

	bool HitFeedback()
	{
		return g_post != nullptr && Demo::SettingsManager::GetInstance()->GetHitFeedbackEnabled();
	}
}

void Demo::ScreenFX::Attach(sdlgf::PostProcess* postProcess)
{
	g_post = postProcess;
	ApplySettings();
}

void Demo::ScreenFX::Detach()
{
	g_post = nullptr;
}

void Demo::ScreenFX::ApplySettings()
{
	if (g_post == nullptr) return;
	auto* settings = SettingsManager::GetInstance();
	g_post->SetBloom(settings->GetBloomStrength());
	g_post->SetVignette(settings->GetVignetteStrength());
	g_post->SetScanlines(settings->GetScanlineStrength());
}

void Demo::ScreenFX::PlayerHurt(float damage)
{
	if (!HitFeedback()) return;
	const float weight = std::clamp(damage / 20.0f, 0.3f, 1.0f); // chip damage stays subtle
	g_post->KickChromaticAberration(0.004f + 0.012f * weight, 320.0f);
	g_post->Flash(static_cast<sdlgf::Color>(sdlgf::ColorF(0.9f, 0.1f, 0.1f, 0.12f + 0.28f * weight)), 260.0f);
}

void Demo::ScreenFX::PlayerDied()
{
	if (!HitFeedback()) return;
	g_post->KickChromaticAberration(0.03f, 900.0f);
	g_post->Flash(static_cast<sdlgf::Color>(sdlgf::ColorF(1.0f, 0.0f, 0.0f, 0.6f)), 800.0f);
}

void Demo::ScreenFX::Victory()
{
	if (!HitFeedback()) return;
	g_post->Flash(static_cast<sdlgf::Color>(sdlgf::ColorF(1.0f, 0.92f, 0.6f, 0.35f)), 600.0f);
}

void Demo::ScreenFX::EnemyHit()
{
	if (!HitFeedback()) return;
	g_post->KickChromaticAberration(0.003f, 140.0f);
}
