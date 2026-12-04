// Tests for BossMechanics.h: phase selection, signature countdown, interrupt, scaling, enrage.
#include "BossMechanics.h"

#include <cstdio>

static int g_failures = 0;
#define CHECK(cond) \
	do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

using namespace Demo::BossMechanics;

static void TestPhaseForHealth()
{
	const std::vector<float> t = { 0.66f, 0.33f };
	CHECK(PhaseForHealth(100, 100, t) == 0);
	CHECK(PhaseForHealth(67, 100, t) == 0);
	CHECK(PhaseForHealth(66, 100, t) == 1);   // threshold is inclusive
	CHECK(PhaseForHealth(34, 100, t) == 1);
	CHECK(PhaseForHealth(33, 100, t) == 2);
	CHECK(PhaseForHealth(0, 100, t) == 2);
	CHECK(PhaseForHealth(50, 0, t) == 0);     // bad max HP never crashes or advances
	CHECK(PhaseForHealth(10, 100, {}) == 0);  // no thresholds = single phase
}

static void TestNextPhaseIsMonotonic()
{
	const std::vector<float> t = { 0.5f };
	CHECK(NextPhase(0, 40, 100, t) == 1);
	CHECK(NextPhase(1, 90, 100, t) == 1);     // healed back up: stays in phase 1
}

static void TestSignatureCountdown()
{
	Config c;
	c.phaseThresholds = { 0.5f };
	c.signatureEvery = 3;
	c.signatureEveryFinal = 2;
	int countdown = SignatureInterval(c, 0);
	// Phase 0: armed on every 3rd call.
	CHECK(!TickSignature(countdown, c, 0));
	CHECK(!TickSignature(countdown, c, 0));
	CHECK(TickSignature(countdown, c, 0));
	CHECK(!TickSignature(countdown, c, 0));
	CHECK(!TickSignature(countdown, c, 0));
	CHECK(TickSignature(countdown, c, 0));
	// Entering the final phase mid-countdown shortens it to the final interval.
	CHECK(!TickSignature(countdown, c, 1));
	CHECK(TickSignature(countdown, c, 1));
	CHECK(!TickSignature(countdown, c, 1));
	CHECK(TickSignature(countdown, c, 1));    // now every 2nd
	Config off;
	off.signatureEvery = 0;
	int none = 0;
	CHECK(SignatureInterval(off, 0) == 0);
	CHECK(!TickSignature(none, off, 0));      // disabled never arms
}

static void TestSignatureTiming()
{
	Config c;
	c.phaseThresholds = { 0.5f };
	c.signatureTiming = SignatureTiming::After;
	c.signatureTimingFinal = SignatureTiming::During;
	CHECK(SignatureTimingFor(c, 0) == SignatureTiming::After);
	CHECK(SignatureTimingFor(c, 1) == SignatureTiming::During);
	Config single;                                  // no thresholds: phase 0 is the only phase
	single.signatureTiming = SignatureTiming::Before;
	single.signatureTimingFinal = SignatureTiming::During;
	CHECK(SignatureTimingFor(single, 0) == SignatureTiming::Before);
}

static void TestInterrupt()
{
	CHECK(InterruptThreshold(200, 0.12f) == 24);
	CHECK(InterruptThreshold(5, 0.01f) == 1);  // never 0
	CHECK(WasInterrupted(24, 24));
	CHECK(!WasInterrupted(23, 24));
	CHECK(!WasInterrupted(999, 0));            // threshold 0 = not armed
}

static void TestScaling()
{
	CHECK(PhaseDamageScale(0, 0.25f) == 1.f);
	CHECK(PhaseDamageScale(2, 0.25f) == 1.5f);
	CHECK(PhaseSpeedScale(0, 0.1f) == 1.f);
	CHECK(PhaseSpeedScale(2, 0.1f) > 1.19f && PhaseSpeedScale(2, 0.1f) < 1.21f);
	CHECK(PhaseSpeedScale(50, 0.1f) == 1.35f); // capped so dodging stays possible
}

static void TestTutorialDue()
{
	TutorialInput in;
	in.planning = true; in.phase = 0; in.signatureArmed = false; in.turn = 1; in.enrageTurn = 10;
	// Turn 1, planning: only the phases panel.
	CHECK(TutorialDue(in, 0) == TUT_PHASES);
	// Already seen: nothing.
	CHECK(TutorialDue(in, TUT_PHASES) == 0);
	// Not planning (dodging, animations): never interrupt the player.
	TutorialInput dodging = in; dodging.planning = false;
	CHECK(TutorialDue(dodging, 0) == 0);
	// Signature armed: signature + interrupt panels together.
	TutorialInput armed = in; armed.turn = 3; armed.signatureArmed = true;
	CHECK(TutorialDue(armed, TUT_PHASES) == (TUT_SIGNATURE | TUT_INTERRUPT));
	// Phase shift only once a phase has been entered.
	TutorialInput shifted = in; shifted.phase = 1; shifted.turn = 5;
	CHECK((TutorialDue(shifted, 0) & TUT_PHASE_SHIFT) != 0);
	CHECK((TutorialDue(in, 0) & TUT_PHASE_SHIFT) == 0);
	// Enrage warning two turns ahead of enrageTurn, never when enrage is disabled.
	TutorialInput soon = in; soon.turn = 8;
	CHECK((TutorialDue(soon, 0) & TUT_ENRAGE) != 0);
	TutorialInput early = in; early.turn = 7;
	CHECK((TutorialDue(early, 0) & TUT_ENRAGE) == 0);
	TutorialInput never = in; never.turn = 50; never.enrageTurn = 0;
	CHECK((TutorialDue(never, 0) & TUT_ENRAGE) == 0);
	CHECK(TUT_ALL == 31);
}

static void TestEnrage()
{
	CHECK(EnrageStacks(9, 10) == 0);
	CHECK(EnrageStacks(10, 10) == 1);
	CHECK(EnrageStacks(13, 10) == 4);
	CHECK(EnrageStacks(99, 0) == 0);           // 0 = never
}

int main()
{
	TestPhaseForHealth();
	TestNextPhaseIsMonotonic();
	TestSignatureCountdown();
	TestSignatureTiming();
	TestInterrupt();
	TestScaling();
	TestEnrage();
	TestTutorialDue();
	if (g_failures == 0) std::printf("boss_mechanics_test: all checks passed\n");
	return g_failures == 0 ? 0 : 1;
}
