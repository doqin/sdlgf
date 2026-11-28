#include "pch.h"
#include "PostProcess.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
#include "GraphicsDevice.h"
#include "Texture.h"

namespace {
	float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

	// Everything an effect needs to know about how a texture is drawn, set right before drawing it.
	void Prepare(SDL_Texture* texture, SDL_BlendMode blend, SDL_ScaleMode scale, Uint8 colorMod = 255, Uint8 alphaMod = 255)
	{
		SDL_SetTextureBlendMode(texture, blend);
		SDL_SetTextureScaleMode(texture, scale);
		SDL_SetTextureColorMod(texture, colorMod, colorMod, colorMod);
		SDL_SetTextureAlphaMod(texture, alphaMod);
	}

	void Blit(SDL_Renderer* renderer, SDL_Texture* texture, float x, float y, float w, float h)
	{
		const SDL_FRect dst{ x, y, w, h };
		SDL_RenderTexture(renderer, texture, nullptr, &dst);
	}

	UINT Half(UINT v) { return std::max<UINT>(1, v / 2); }

	// Black with an alpha ramp: transparent in the middle, opaque in the corners.
	std::vector<std::uint32_t> VignettePixels(UINT w, UINT h)
	{
		std::vector<std::uint32_t> px(static_cast<size_t>(w) * h);
		for (UINT y = 0; y < h; ++y) {
			for (UINT x = 0; x < w; ++x) {
				const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(w) * 2.0f - 1.0f;
				const float ny = (static_cast<float>(y) + 0.5f) / static_cast<float>(h) * 2.0f - 1.0f;
				const float d = Clamp01(std::sqrt(nx * nx + ny * ny) / 1.41421356f); // 1 in the corners
				const float t = Clamp01((d - 0.35f) / 0.65f);
				const float smooth = t * t * (3.0f - 2.0f * t);
				px[static_cast<size_t>(y) * w + x] = static_cast<std::uint32_t>(smooth * 255.0f + 0.5f) << 24;
			}
		}
		return px;
	}
}

sdlgf::PostProcess::PostProcess(GraphicsDevice* device, UINT width, UINT height)
	: device(device), width(width), height(height)
{
}

sdlgf::PostProcess::~PostProcess() = default;

void sdlgf::PostProcess::SetBloom(float strength) { bloom = Clamp01(strength); }
void sdlgf::PostProcess::SetVignette(float strength) { vignette = Clamp01(strength); }
void sdlgf::PostProcess::SetScanlines(float strength) { scanlines = Clamp01(strength); }
void sdlgf::PostProcess::SetChromaticAberration(float amount) { baseAberration = std::max(0.0f, amount); }

void sdlgf::PostProcess::KickChromaticAberration(float amount, float durationMs)
{
	if (amount <= 0.0f || durationMs <= 0.0f) return;
	const float remaining = kickElapsed < kickDuration ? kickAmount * (1.0f - kickElapsed / kickDuration) * (1.0f - kickElapsed / kickDuration) : 0.0f;
	if (amount < remaining) return;
	kickAmount = amount;
	kickDuration = durationMs;
	kickElapsed = 0.0f;
}

void sdlgf::PostProcess::Flash(Color color, float durationMs)
{
	if (durationMs <= 0.0f) return;
	flashColor = color;
	flashDuration = durationMs;
	flashElapsed = 0.0f;
}

float sdlgf::PostProcess::CurrentAberration() const
{
	float amount = baseAberration;
	if (kickElapsed < kickDuration) {
		const float left = 1.0f - kickElapsed / kickDuration;
		amount += kickAmount * left * left;
	}
	return amount;
}

bool sdlgf::PostProcess::IsActive() const
{
	return bloom > 0.0f || vignette > 0.0f || scanlines > 0.0f
		|| CurrentAberration() > 0.0001f || flashElapsed < flashDuration;
}

bool sdlgf::PostProcess::EnsureScratch()
{
	if (scratch) return true;
	if (aberrationFailed) return false;
	try {
		auto tex = std::make_shared<Texture>(device);
		tex->CreateRenderTarget(outWidth, outHeight);
		scratch = std::move(tex);
		return true;
	}
	catch (const std::runtime_error&) {
		aberrationFailed = true;
		return false;
	}
}

bool sdlgf::PostProcess::EnsureBloomTargets()
{
	if (bloomHalf) return true;
	if (bloomFailed) return false;
	try {
		auto make = [this](UINT w, UINT h) {
			auto tex = std::make_shared<Texture>(device);
			tex->CreateRenderTarget(w, h);
			return tex;
		};
		const UINT w2 = Half(outWidth), h2 = Half(outHeight);
		const UINT w4 = Half(w2), h4 = Half(h2);
		const UINT w8 = Half(w4), h8 = Half(h4);
		auto half = make(w2, h2);
		auto masked = make(w2, h2);
		Level q{ make(w4, h4), make(w4, h4) };
		Level e{ make(w8, h8), make(w8, h8) };
		bloomHalf = std::move(half);
		bloomHalfMasked = std::move(masked);
		quarter = std::move(q);
		eighth = std::move(e);
		return true;
	}
	catch (const std::runtime_error&) {
		bloomFailed = true;
		return false;
	}
}

void sdlgf::PostProcess::EnsureOverlays()
{
	if (vignette > 0.0f && !vignetteTex) {
		constexpr UINT kW = 128, kH = 96; // stretched with linear filtering: a smooth ramp needs no more
		try {
			auto tex = std::make_shared<Texture>(device);
			const auto px = VignettePixels(kW, kH);
			tex->CreateFromPixels(px.data(), kW, kH);
			vignetteTex = std::move(tex);
		}
		catch (const std::runtime_error&) {
			vignette = 0.0f;
		}
	}
	if (scanlines > 0.0f && !scanlineTex) {
		try {
			// One column, one row per virtual-screen row: every third row is dark.
			std::vector<std::uint32_t> px(height);
			for (UINT y = 0; y < height; ++y) px[y] = (y % 3 == 2) ? 0xFF000000u : 0x00000000u;
			auto tex = std::make_shared<Texture>(device);
			tex->CreateFromPixels(px.data(), 1, height);
			scanlineTex = std::move(tex);
		}
		catch (const std::runtime_error&) {
			scanlines = 0.0f;
		}
	}
}

void sdlgf::PostProcess::Overlay(SDL_Texture* texture, float alpha, bool smooth)
{
	Prepare(texture, device->GetAlphaBlendMode(), smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST, 255, static_cast<Uint8>(Clamp01(alpha) * 255.0f + 0.5f));
	Blit(device->GetRenderer(), texture, 0.0f, 0.0f, static_cast<float>(outWidth), static_cast<float>(outHeight));
}

void sdlgf::PostProcess::ApplyAberration(Texture& scene, float amount)
{
	SDL_Renderer* renderer = device->GetRenderer();
	const float w = static_cast<float>(outWidth), h = static_cast<float>(outHeight);

	// Copy the screen aside, then redraw it from the copy once per colour channel.
	device->SetRenderTarget(scratch.get());
	Prepare(scene.GetSDLTexture(), SDL_BLENDMODE_NONE, SDL_SCALEMODE_NEAREST);
	Blit(renderer, scene.GetSDLTexture(), 0.0f, 0.0f, w, h);

	device->SetRenderTarget(&scene);
	device->Clear(ColorF(0.0f, 0.0f, 0.0f, 1.0f));
	SDL_Texture* source = scratch->GetSDLTexture();
	SDL_SetTextureBlendMode(source, SDL_BLENDMODE_ADD);
	SDL_SetTextureScaleMode(source, SDL_SCALEMODE_LINEAR);
	SDL_SetTextureAlphaMod(source, 255);
	// Blue stays put and red grows the most, so the fringes are widest at the edges and the
	// centre stays sharp. Every layer is at least screen-sized: no black border appears.
	const struct { Uint8 r, g, b; float scale; } channels[3] = {
		{ 255, 0, 0, 1.0f + 2.0f * amount },
		{ 0, 255, 0, 1.0f + amount },
		{ 0, 0, 255, 1.0f },
	};
	for (const auto& c : channels) {
		SDL_SetTextureColorMod(source, c.r, c.g, c.b);
		Blit(renderer, source, -w * (c.scale - 1.0f) * 0.5f, -h * (c.scale - 1.0f) * 0.5f, w * c.scale, h * c.scale);
	}
	SDL_SetTextureColorMod(source, 255, 255, 255);
}

void sdlgf::PostProcess::ApplyBloom(Texture& scene)
{
	SDL_Renderer* renderer = device->GetRenderer();
	auto sizeOf = [](Texture& t) { return std::pair<float, float>(static_cast<float>(t.GetWidth()), static_cast<float>(t.GetHeight())); };

	// dst = src stretched over dst, added `copies` times (a cheap gain) onto black.
	auto shrink = [&](Texture& src, Texture& dst, int copies) {
		device->SetRenderTarget(&dst);
		device->Clear(ColorF(0.0f, 0.0f, 0.0f, 1.0f));
		Prepare(src.GetSDLTexture(), SDL_BLENDMODE_ADD, SDL_SCALEMODE_LINEAR);
		const auto [w, h] = sizeOf(dst);
		for (int i = 0; i < copies; ++i) Blit(renderer, src.GetSDLTexture(), 0.0f, 0.0f, w, h);
	};
	// Four half-pixel-shifted copies, each linearly filtered: a 3x3 tent blur of the same size.
	auto blur = [&](Texture& src, Texture& dst) {
		device->SetRenderTarget(&dst);
		device->Clear(ColorF(0.0f, 0.0f, 0.0f, 1.0f));
		Prepare(src.GetSDLTexture(), SDL_BLENDMODE_ADD, SDL_SCALEMODE_LINEAR, 63);
		const auto [w, h] = sizeOf(dst);
		for (int i = 0; i < 4; ++i) {
			const float ox = (i & 1) ? 0.5f : -0.5f, oy = (i & 2) ? 0.5f : -0.5f;
			Blit(renderer, src.GetSDLTexture(), ox, oy, w, h);
		}
		SDL_SetTextureColorMod(src.GetSDLTexture(), 255, 255, 255);
	};

	shrink(scene, *bloomHalf, 1);

	// Bright-pass without shaders: multiplying the image with itself keeps bright pixels and
	// crushes dim ones (0.5 -> 0.06 after three rounds, 1.0 stays 1.0).
	device->SetRenderTarget(bloomHalfMasked.get());
	Prepare(bloomHalf->GetSDLTexture(), SDL_BLENDMODE_NONE, SDL_SCALEMODE_NEAREST);
	{
		const auto [w, h] = sizeOf(*bloomHalfMasked);
		Blit(renderer, bloomHalf->GetSDLTexture(), 0.0f, 0.0f, w, h);
		SDL_SetTextureBlendMode(bloomHalf->GetSDLTexture(), SDL_BLENDMODE_MOD);
		for (int i = 0; i < 3; ++i) Blit(renderer, bloomHalf->GetSDLTexture(), 0.0f, 0.0f, w, h);
	}

	shrink(*bloomHalfMasked, *quarter.a, 2);
	blur(*quarter.a, *quarter.b);
	blur(*quarter.b, *quarter.a);
	shrink(*quarter.a, *eighth.a, 1);
	blur(*eighth.a, *eighth.b);
	blur(*eighth.b, *eighth.a);

	device->SetRenderTarget(&scene);
	const Uint8 mod = static_cast<Uint8>(bloom * 255.0f + 0.5f);
	const float w = static_cast<float>(outWidth), h = static_cast<float>(outHeight);
	for (Texture* glow : { quarter.a.get(), eighth.a.get() }) {
		Prepare(glow->GetSDLTexture(), SDL_BLENDMODE_ADD, SDL_SCALEMODE_LINEAR, mod);
		Blit(renderer, glow->GetSDLTexture(), 0.0f, 0.0f, w, h);
	}
}

void sdlgf::PostProcess::Apply(Texture& scene, unsigned long long deltaTimeMs)
{
	const float dt = static_cast<float>(deltaTimeMs);
	kickElapsed += dt;
	flashElapsed += dt;
	if (!IsActive() || !scene.IsLoaded()) return;

	// The target follows the window: size-dependent buffers are rebuilt when it changes.
	if (scene.GetWidth() != outWidth || scene.GetHeight() != outHeight) {
		outWidth = scene.GetWidth();
		outHeight = scene.GetHeight();
		scratch.reset();
		bloomHalf.reset();
		bloomHalfMasked.reset();
		quarter = {};
		eighth = {};
		bloomFailed = false;
		aberrationFailed = false;
	}

	// The scissor rect is in screen coordinates; the small targets must not be clipped by it.
	const bool scissor = device->GetScissorTest();
	device->SetScissorTest(false);
	EnsureOverlays();

	// Drawing without blending (SetAlphaBlending(false)) stores the colour's alpha in the target.
	// The effects below add the scene with its own alpha as the weight, so make it opaque first
	// (the colours are left alone). A driver that cannot do this blend mode skips it.
	device->SetRenderTarget(&scene);
	{
		const SDL_BlendMode keepColourSetAlpha = SDL_ComposeCustomBlendMode(
			SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
			SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ZERO, SDL_BLENDOPERATION_ADD);
		if (SDL_SetRenderDrawBlendMode(device->GetRenderer(), keepColourSetAlpha)) {
			SDL_SetRenderDrawColorFloat(device->GetRenderer(), 0.0f, 0.0f, 0.0f, 1.0f);
			SDL_RenderFillRect(device->GetRenderer(), nullptr);
		}
	}

	bool sceneTouched = false;
	const float aberration = CurrentAberration();
	if (aberration > 0.0001f && EnsureScratch()) {
		ApplyAberration(scene, aberration);
		sceneTouched = true;
	}
	if (bloom > 0.0f && EnsureBloomTargets()) {
		ApplyBloom(scene);
		sceneTouched = true;
	}
	// The effects borrow the scene texture as a source and change how it is drawn: put it back
	// the way every sprite expects it (alpha-blended, nearest, no tint).
	if (sceneTouched) Prepare(scene.GetSDLTexture(), device->GetAlphaBlendMode(), SDL_SCALEMODE_NEAREST);

	device->SetRenderTarget(&scene);
	if (vignette > 0.0f && vignetteTex) Overlay(vignetteTex->GetSDLTexture(), vignette * 0.85f, true);
	if (scanlines > 0.0f && scanlineTex) Overlay(scanlineTex->GetSDLTexture(), scanlines * 0.55f, false);
	if (flashElapsed < flashDuration) {
		const float left = 1.0f - flashElapsed / flashDuration;
		const ColorF c(flashColor);
		SDL_SetRenderDrawBlendMode(device->GetRenderer(), device->GetAlphaBlendMode());
		SDL_SetRenderDrawColorFloat(device->GetRenderer(), c.r, c.g, c.b, c.a * left * left);
		SDL_RenderFillRect(device->GetRenderer(), nullptr);
	}
	device->SetScissorTest(scissor);
}
