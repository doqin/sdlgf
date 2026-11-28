#pragma once
// Small header-only animation helpers: easing curves, a retargetable value tween and a decaying shake.
// Everything is driven by the frame delta in milliseconds, the same unit Update/Draw receive.
#include <algorithm>
#include <cmath>

namespace sdlgf
{
	namespace ease
	{
		using Fn = float (*)(float);

		inline float Clamp01(float t) { return t < 0.f ? 0.f : (t > 1.f ? 1.f : t); }

		inline float Linear(float t) { return Clamp01(t); }
		inline float InQuad(float t) { t = Clamp01(t); return t * t; }
		inline float OutQuad(float t) { t = Clamp01(t); return 1.f - (1.f - t) * (1.f - t); }
		inline float InOutQuad(float t)
		{
			t = Clamp01(t);
			return t < 0.5f ? 2.f * t * t : 1.f - 2.f * (1.f - t) * (1.f - t);
		}
		inline float OutCubic(float t) { t = Clamp01(t); float u = 1.f - t; return 1.f - u * u * u; }
		inline float InOutCubic(float t)
		{
			t = Clamp01(t);
			if (t < 0.5f) return 4.f * t * t * t;
			float u = -2.f * t + 2.f;
			return 1.f - u * u * u / 2.f;
		}
		/// Overshoots the target by ~10% and settles back; good for pops and lifts.
		inline float OutBack(float t)
		{
			t = Clamp01(t);
			constexpr float c1 = 1.70158f, c3 = c1 + 1.f;
			float u = t - 1.f;
			return 1.f + c3 * u * u * u + c1 * u * u;
		}
		/// Springy wobble around the target.
		inline float OutElastic(float t)
		{
			t = Clamp01(t);
			if (t <= 0.f) return 0.f;
			if (t >= 1.f) return 1.f;
			constexpr float c4 = 2.f * 3.14159265358979f / 3.f;
			return std::pow(2.f, -10.f * t) * std::sin((t * 10.f - 0.75f) * c4) + 1.f;
		}
	}

	/// Steps `current` towards `target` by at most `maxDelta`, never past it.
	inline float MoveToward(float current, float target, float maxDelta)
	{
		float d = target - current;
		if (std::fabs(d) <= maxDelta) return target;
		return current + (d > 0.f ? maxDelta : -maxDelta);
	}

	/// Frame-rate independent smoothing: closes ~63% of the gap every `tauMs`.
	inline float ExpApproach(float current, float target, float tauMs, float dtMs)
	{
		if (tauMs <= 0.f) return target;
		return target + (current - target) * std::exp(-dtMs / tauMs);
	}

	/// A value that eases from one number to another. Start() again at any time to retarget:
	/// it begins from wherever the value currently is, so rapid changes never jump.
	class Tween
	{
	public:
		Tween() = default;
		explicit Tween(float value) : from(value), to(value), current(value) {}

		void Start(float target, float durationMs, ease::Fn fn = ease::OutCubic)
		{
			from = current;
			to = target;
			duration = durationMs;
			elapsed = 0.f;
			easing = fn ? fn : ease::OutCubic;
			if (durationMs <= 0.f) current = target;
		}
		/// Jumps to `value` with no animation.
		void Snap(float value) { from = to = current = value; duration = 0.f; elapsed = 0.f; }

		void Update(unsigned long long deltaMs)
		{
			if (IsDone()) return;
			elapsed += static_cast<float>(deltaMs);
			if (elapsed >= duration) { current = to; return; }
			current = from + (to - from) * easing(elapsed / duration);
		}

		float Value() const { return current; }
		float Target() const { return to; }
		bool IsDone() const { return current == to && (duration <= 0.f || elapsed >= duration); }

	private:
		float from = 0.f, to = 0.f, current = 0.f;
		float duration = 0.f, elapsed = 0.f;
		ease::Fn easing = ease::OutCubic;
	};

	/// A decaying wobble. Trigger() with a pixel amplitude, then read OffsetX()/OffsetY() each frame.
	/// A stronger trigger while one is running replaces it, a weaker one is ignored.
	class Shake
	{
	public:
		void Trigger(float amplitude, float durationMs)
		{
			if (Strength() > amplitude) return;
			amp = amplitude;
			duration = durationMs;
			elapsed = 0.f;
		}
		void Update(unsigned long long deltaMs)
		{
			if (!IsActive()) return;
			elapsed += static_cast<float>(deltaMs);
			if (elapsed >= duration) { amp = 0.f; elapsed = 0.f; duration = 0.f; }
		}
		bool IsActive() const { return amp > 0.f && duration > 0.f; }
		/// Current amplitude after decay, 0 when idle.
		float Strength() const
		{
			if (!IsActive()) return 0.f;
			float k = 1.f - elapsed / duration;
			return amp * k * k;
		}
		float OffsetX() const { return Strength() * std::sin(elapsed * 0.09f); }
		float OffsetY() const { return Strength() * std::sin(elapsed * 0.13f + 1.7f); }

	private:
		float amp = 0.f, duration = 0.f, elapsed = 0.f;
	};
}
