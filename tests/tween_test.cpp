// Tests for Tween.h: easing endpoints, tween retargeting, shake decay.
#include "Tween.h"

#include <cmath>
#include <cstdio>

static int g_failures = 0;
#define CHECK(cond) \
	do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

using namespace sdlgf;

static bool Near(float a, float b, float tol = 1e-5f) { return std::fabs(a - b) <= tol; }

static void TestEasingEndpoints()
{
	const ease::Fn fns[] = { ease::Linear, ease::InQuad, ease::OutQuad, ease::InOutQuad,
		ease::OutCubic, ease::InOutCubic, ease::OutBack, ease::OutElastic };
	for (auto fn : fns) {
		CHECK(Near(fn(0.f), 0.f));
		CHECK(Near(fn(1.f), 1.f));
		CHECK(Near(fn(-3.f), 0.f)); // clamped
		CHECK(Near(fn(7.f), 1.f));
	}
	CHECK(Near(ease::InOutQuad(0.5f), 0.5f));
	CHECK(Near(ease::InOutCubic(0.5f), 0.5f));
	CHECK(ease::OutBack(0.7f) > 1.f);   // overshoots
	CHECK(ease::OutCubic(0.5f) > 0.5f); // fast start
}

static void TestTween()
{
	Tween t(10.f);
	CHECK(t.IsDone());
	t.Start(20.f, 100.f, ease::Linear);
	CHECK(!t.IsDone());
	t.Update(50);
	CHECK(Near(t.Value(), 15.f));
	// retarget mid-flight: starts from the current value, no jump
	t.Start(0.f, 100.f, ease::Linear);
	CHECK(Near(t.Value(), 15.f));
	t.Update(50);
	CHECK(Near(t.Value(), 7.5f));
	t.Update(500);
	CHECK(Near(t.Value(), 0.f));
	CHECK(t.IsDone());
	t.Start(5.f, 0.f);
	CHECK(Near(t.Value(), 5.f) && t.IsDone());
	t.Snap(9.f);
	CHECK(Near(t.Value(), 9.f) && t.IsDone());
}

static void TestShake()
{
	Shake s;
	CHECK(!s.IsActive());
	CHECK(Near(s.OffsetX(), 0.f) && Near(s.OffsetY(), 0.f));
	s.Trigger(4.f, 200.f);
	CHECK(s.IsActive());
	s.Update(100);
	float mid = s.Strength();
	CHECK(mid < 4.f && mid > 0.f);
	s.Trigger(1.f, 500.f); // weaker trigger is ignored
	CHECK(Near(s.Strength(), mid));
	s.Update(500);
	CHECK(!s.IsActive());
	CHECK(Near(s.OffsetX(), 0.f));
}

static void TestHelpers()
{
	CHECK(Near(MoveToward(0.f, 10.f, 3.f), 3.f));
	CHECK(Near(MoveToward(9.f, 10.f, 3.f), 10.f));
	CHECK(Near(MoveToward(0.f, -10.f, 3.f), -3.f));
	CHECK(Near(ExpApproach(0.f, 1.f, 0.f, 16.f), 1.f));
	float v = ExpApproach(0.f, 1.f, 100.f, 100.f);
	CHECK(Near(v, 1.f - std::exp(-1.f), 1e-4f));
}

int main()
{
	TestEasingEndpoints();
	TestTween();
	TestShake();
	TestHelpers();
	if (g_failures == 0) std::printf("tween_test: all checks passed\n");
	return g_failures == 0 ? 0 : 1;
}
