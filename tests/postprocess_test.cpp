// PostProcess (bloom, vignette, scanlines, chromatic aberration, flash), headless on SDL's dummy
// video driver + software renderer: draws a known scene into a render target, applies one effect
// and reads the pixels back.
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "sdlgf.h"
#include "PostProcess.h"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

namespace {
	constexpr UINT W = 96, H = 72;

	struct Rgb { int r, g, b; };

	// The pixels of the current render target.
	struct Shot {
		int w = 0, h = 0;
		std::vector<std::uint32_t> px;
		Rgb At(int x, int y) const
		{
			const std::uint32_t p = px[static_cast<size_t>(y) * w + x];
			return { static_cast<int>((p >> 16) & 0xFF), static_cast<int>((p >> 8) & 0xFF), static_cast<int>(p & 0xFF) };
		}
	};

	Shot Read(sdlgf::GraphicsDevice& gd)
	{
		Shot shot;
		SDL_Surface* raw = SDL_RenderReadPixels(gd.GetRenderer(), nullptr);
		if (raw == nullptr) throw std::runtime_error(std::string("SDL_RenderReadPixels: ") + SDL_GetError());
		SDL_Surface* argb = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888);
		SDL_DestroySurface(raw);
		if (argb == nullptr) throw std::runtime_error(std::string("SDL_ConvertSurface: ") + SDL_GetError());
		shot.w = argb->w;
		shot.h = argb->h;
		shot.px.resize(static_cast<size_t>(shot.w) * shot.h);
		for (int y = 0; y < shot.h; ++y) {
			std::memcpy(&shot.px[static_cast<size_t>(y) * shot.w], static_cast<const unsigned char*>(argb->pixels) + static_cast<size_t>(y) * argb->pitch,
				static_cast<size_t>(shot.w) * 4);
		}
		SDL_DestroySurface(argb);
		return shot;
	}

	// A fresh scene: `background` everywhere plus an optional white rectangle.
	void Paint(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene, sdlgf::Color background, float x = 0, float y = 0, float w = 0, float h = 0)
	{
		gd.SetRenderTarget(&scene);
		gd.Clear(sdlgf::ColorF(background));
		if (w > 0) {
			gd.SetAlphaBlending(false);
			gd.DrawRectangle(x, y, w, h, 0xFFFFFFFF, true);
		}
	}

	void TestOffIsNoOp(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		CHECK(!post.IsActive());
		Paint(gd, scene, 0xFF404040);
		post.Apply(scene, 16);
		const Rgb p = Read(gd).At(3, 3);
		CHECK(p.r == 0x40 && p.g == 0x40 && p.b == 0x40);
	}

	void TestVignette(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		post.SetVignette(1.0f);
		CHECK(post.IsActive());
		Paint(gd, scene, 0xFF808080);
		post.Apply(scene, 16);
		const Shot shot = Read(gd);
		CHECK(shot.At(W / 2, H / 2).r == 0x80);       // the middle is untouched
		CHECK(shot.At(1, 1).r < 0x50);                // the corner is dark
		CHECK(shot.At(W / 2, 2).r > shot.At(1, 1).r); // and it ramps up towards the middle
	}

	void TestScanlines(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		post.SetScanlines(1.0f);
		Paint(gd, scene, 0xFF808080);
		post.Apply(scene, 16);
		const Shot shot = Read(gd);
		CHECK(shot.At(10, 0).r == 0x80 && shot.At(10, 1).r == 0x80);
		CHECK(shot.At(10, 2).r < 0x60);
		CHECK(shot.At(10, 3).r == 0x80);
	}

	void TestFlash(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		post.Flash(0xFFFF0000, 100.0f);
		CHECK(post.IsActive());
		Paint(gd, scene, 0xFF000000);
		post.Apply(scene, 0); // no time has passed: fully opaque
		Rgb p = Read(gd).At(5, 5);
		CHECK(p.r > 240 && p.g < 8 && p.b < 8);
		Paint(gd, scene, 0xFF000000);
		post.Apply(scene, 60); // 60% of the way: (0.4)^2 of the colour is left
		p = Read(gd).At(5, 5);
		CHECK(p.r > 20 && p.r < 60);
		Paint(gd, scene, 0xFF000000);
		post.Apply(scene, 100); // over
		CHECK(!post.IsActive());
		CHECK(Read(gd).At(5, 5).r == 0);
	}

	void TestBloom(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		post.SetBloom(1.0f);
		// a bright block on black: light spills around it, not into the far corner
		Paint(gd, scene, 0xFF000000, 40, 28, 16, 16);
		post.Apply(scene, 16);
		Shot shot = Read(gd);
	CHECK(shot.At(48, 36).r >= 250);        // the block itself stays bright
		CHECK(shot.At(58, 36).r > 6);           // just outside it glows
		CHECK(shot.At(58, 36).r < shot.At(48, 36).r);
		CHECK(shot.At(2, 2).r == 0);            // far away nothing changes
		// a dim, flat scene must not glow noticeably (the bright-pass crushes it)
		Paint(gd, scene, 0xFF404040);
		post.Apply(scene, 16);
		shot = Read(gd);
		CHECK(shot.At(W / 2, H / 2).r <= 0x40 + 6);
		// the scene texture is back in the state sprites expect
		SDL_BlendMode mode = 0;
		SDL_GetTextureBlendMode(scene.GetSDLTexture(), &mode);
		CHECK(mode == gd.GetAlphaBlendMode());
		SDL_ScaleMode scale = SDL_SCALEMODE_LINEAR;
		SDL_GetTextureScaleMode(scene.GetSDLTexture(), &scale);
		CHECK(scale == SDL_SCALEMODE_NEAREST);
		Uint8 r = 0, g = 0, b = 0;
		SDL_GetTextureColorMod(scene.GetSDLTexture(), &r, &g, &b);
		CHECK(r == 255 && g == 255 && b == 255);
	}

	// A frame drawn with blending off keeps its alpha; bloom must not read that as "dim".
	void TestTranslucentSceneKeepsColours(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		// Needs a custom blend mode (colour kept, alpha set), which the software renderer lacks.
		const SDL_BlendMode custom = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
			SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ZERO, SDL_BLENDOPERATION_ADD);
		if (!SDL_SetRenderDrawBlendMode(gd.GetRenderer(), custom)) {
			std::puts("postprocess_test: skipping the translucent-scene check (renderer has no custom blend modes)");
			return;
		}
		sdlgf::PostProcess post(&gd, W, H);
		post.SetBloom(1.0f);
		post.SetChromaticAberration(0.001f);
		gd.SetRenderTarget(&scene);
		gd.Clear(sdlgf::ColorF(0.0f, 0.0f, 0.0f, 1.0f));
		gd.SetAlphaBlending(false);
		gd.DrawRectangle(0, 0, static_cast<float>(W), static_cast<float>(H), 0x80FFFFFF, true); // white, alpha 0.5
		post.Apply(scene, 16);
		const Rgb p = Read(gd).At(W / 2, H / 2);
		CHECK(p.r > 200 && p.g > 200 && p.b > 200); // not halved by the alpha
	}

	// The effects follow the target, not the virtual grid: a target twice the size works, and
	// scanlines stay one grid row high (so two target rows).
	void TestLargerTarget(sdlgf::GraphicsDevice& gd)
	{
		sdlgf::Texture big(&gd);
		big.CreateRenderTarget(W * 2, H * 2);
		sdlgf::PostProcess post(&gd, W, H);
		post.SetVignette(1.0f);
		post.SetScanlines(1.0f);
		post.SetBloom(1.0f);
		post.SetChromaticAberration(0.01f);
		Paint(gd, big, 0xFF808080, 80, 56, 32, 32);
		gd.SetViewport(0, 0, W * 2, H * 2);
		post.Apply(big, 16);
		const Shot shot = Read(gd);
		CHECK(shot.w == static_cast<int>(W * 2) && shot.h == static_cast<int>(H * 2));
		CHECK(shot.At(10, 4).r < shot.At(10, 6).r); // grid row 2 = target rows 4 and 5
		CHECK(shot.At(10, 5).r < shot.At(10, 6).r);
		CHECK(shot.At(2, 2).r < 0x40);              // vignette in the corner
	}

	void TestAberration(sdlgf::GraphicsDevice& gd, sdlgf::Texture& scene)
	{
		sdlgf::PostProcess post(&gd, W, H);
		post.SetChromaticAberration(0.05f);
		// a white bar near the right edge: red is magnified the most, so it reaches further out
		Paint(gd, scene, 0xFF000000, 70, 0, 10, static_cast<float>(H));
		post.Apply(scene, 16);
		Shot shot = Read(gd);
		const Rgb fringe = shot.At(82, H / 2);
		CHECK(fringe.r > 100 && fringe.b < 40);
		const Rgb centre = Read(gd).At(W / 2, H / 2); // black there in the source: stays black
		CHECK(centre.r == 0 && centre.g == 0 && centre.b == 0);

		// a kick fades back to nothing, and a weaker one does not cut a stronger one short
		sdlgf::PostProcess kicked(&gd, W, H);
		CHECK(!kicked.IsActive());
		kicked.KickChromaticAberration(0.02f, 100.0f);
		CHECK(kicked.IsActive());
		kicked.KickChromaticAberration(0.001f, 10.0f);
		Paint(gd, scene, 0xFF000000);
		kicked.Apply(scene, 50);
		CHECK(kicked.IsActive());
		Paint(gd, scene, 0xFF000000);
		kicked.Apply(scene, 60);
		CHECK(!kicked.IsActive());
	}
}

int main()
{
	try {
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
		if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
		SDL_Window* window = SDL_CreateWindow("postprocess_test", 64, 64, SDL_WINDOW_HIDDEN);
		if (window == nullptr) throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
		{
			sdlgf::GraphicsDevice gd(window, "software");
			sdlgf::Texture scene(&gd);
			scene.CreateRenderTarget(W, H);
			gd.SetRenderTarget(&scene);
			gd.SetViewport(0, 0, W, H);
			TestOffIsNoOp(gd, scene);
			TestVignette(gd, scene);
			TestScanlines(gd, scene);
			TestFlash(gd, scene);
			TestBloom(gd, scene);
			TestAberration(gd, scene);
			TestTranslucentSceneKeepsColours(gd, scene);
			TestLargerTarget(gd);
		}
		SDL_DestroyWindow(window);
		SDL_Quit();
		if (g_failures == 0) std::puts("postprocess_test: all checks passed");
		return g_failures == 0 ? 0 : 1;
	}
	catch (const std::exception& e) {
		std::fprintf(stderr, "postprocess_test failed: %s\n", e.what());
		return 1;
	}
}
