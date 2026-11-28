#pragma once
#include <memory>
#include "MathTypes.h"
#include "Platform.h"

struct SDL_Texture;

namespace sdlgf {
	class GraphicsDevice;
	class Texture;

	/// Full-screen effects applied to a finished frame (see IGame::Draw: the letterboxed world
	/// plus the UI, drawn into a window-sized render target before it is presented). The target
	/// may be any size and may change between frames.
	///
	/// SDL_Renderer has no custom shaders, so every effect is built from what it does have:
	/// render targets, linear filtering, colour modulation and the standard blend modes. That
	/// keeps one code path for every render driver, the software one included.
	///
	///   - Chromatic aberration: the screen is drawn three times (R, G, B) with additive
	///     blending at slightly different scales, so colour fringes grow towards the edges.
	///   - Bloom: the screen is shrunk, its dim pixels are pushed towards black by multiplying
	///     the image with itself, the result is blurred at two sizes and added back on top.
	///   - Vignette, scanlines: small pre-baked black textures with an alpha pattern.
	///   - Flash: a full-screen colour whose alpha fades out.
	///
	/// With every effect off Apply() does nothing and costs nothing.
	class PostProcess final {
	private:
		struct Level {
			std::shared_ptr<Texture> a, b;
		};

		GraphicsDevice* device;
		UINT width, height;        // the pixel grid the scanlines follow (the virtual screen)
		UINT outWidth = 0, outHeight = 0; // size of the target the last Apply() worked on

		float bloom = 0.0f;
		float vignette = 0.0f;
		float scanlines = 0.0f;
		float baseAberration = 0.0f;

		float kickAmount = 0.0f, kickDuration = 1.0f, kickElapsed = 1.0f;
		sdlgf::Color flashColor = 0;
		float flashDuration = 1.0f, flashElapsed = 1.0f;

		std::shared_ptr<Texture> vignetteTex, scanlineTex, scratch;
		std::shared_ptr<Texture> bloomHalf, bloomHalfMasked; // 1/2 size: shrunk screen and its thresholded copy
		Level quarter, eighth;
		bool bloomFailed = false;
		bool aberrationFailed = false;

		float CurrentAberration() const;
		bool EnsureBloomTargets();
		bool EnsureScratch();
		void EnsureOverlays();
		void ApplyAberration(Texture& scene, float amount);
		void ApplyBloom(Texture& scene);
		void Overlay(SDL_Texture* texture, float alpha, bool smooth);
	public:
		/// `width` x `height` is the virtual screen: scanlines are one grid row high there and
		/// scale up with the target.
		PostProcess(GraphicsDevice* device, UINT width, UINT height);
		~PostProcess();
		PostProcess(const PostProcess&) = delete;
		PostProcess& operator=(const PostProcess&) = delete;

		/// Strength of each effect, 0 = off, 1 = full. Values are clamped to [0, 1].
		void SetBloom(float strength);
		void SetVignette(float strength);
		void SetScanlines(float strength);
		float GetBloom() const { return bloom; }
		float GetVignette() const { return vignette; }
		float GetScanlines() const { return scanlines; }

		/// Constant colour fringing, as a fraction of the screen width (0.004 is subtle).
		void SetChromaticAberration(float amount);
		/// A burst of colour fringing that eases out to the constant value over `durationMs`.
		/// A weaker kick never cuts short a stronger one that is still running.
		void KickChromaticAberration(float amount, float durationMs);

		/// Covers the screen with `color` (its alpha is the opacity) and fades it out over `durationMs`.
		void Flash(sdlgf::Color color, float durationMs);

		/// True when Apply() would draw anything.
		bool IsActive() const;

		/// Advances the timed effects by `deltaTimeMs`, then applies every active effect to `scene`
		/// (a render-target texture of any size). Leaves `scene` as the current render target.
		void Apply(Texture& scene, unsigned long long deltaTimeMs);
	};
}
