#pragma once
// Pure rules for boss fights: phases, the signature-attack countdown, interrupt, scaling, enrage.
// No SDL and no game types on purpose, so tests/boss_mechanics_test.cpp can compile it alone.
// IEnemy owns the state; this file owns the maths.
#include <algorithm>
#include <cmath>
#include <vector>

namespace Demo::BossMechanics {
	// Where the signature attack sits relative to the boss's ordinary pattern this turn.
	enum class SignatureTiming { Before, During, After };

	struct Config {
		// HP fractions, descending, e.g. {0.66f, 0.33f} = three phases. Empty = one phase.
		std::vector<float> phaseThresholds;
		int signatureEvery = 3;          // turns between signature attacks; 0 = no signature
		int signatureEveryFinal = 2;     // same, once in the last phase
		float interruptFraction = 0.12f; // of max HP, dealt in the planning phase, to cancel the signature
		float damagePerPhase = 0.25f;    // outgoing damage +25% per phase entered
		float speedPerPhase = 0.10f;     // bullet speed +10% per phase entered
		int enrageTurn = 10;             // from this turn: +1 BuffDamage per turn; 0 = never
		SignatureTiming signatureTiming = SignatureTiming::Before;
		SignatureTiming signatureTimingFinal = SignatureTiming::Before; // used once in the last phase
	};

	inline int PhaseForHealth(int hp, int maxHp, const std::vector<float>& thresholds) {
		if (maxHp <= 0) return 0;
		const float fraction = static_cast<float>(hp) / static_cast<float>(maxHp);
		int phase = 0;
		for (float t : thresholds) {
			if (fraction <= t) ++phase;
		}
		return phase;
	}

	// Phases only ever advance: a heal does not send the boss back.
	inline int NextPhase(int current, int hp, int maxHp, const std::vector<float>& thresholds) {
		return (std::max)(current, PhaseForHealth(hp, maxHp, thresholds));
	}

	inline int FinalPhase(const Config& c) { return static_cast<int>(c.phaseThresholds.size()); }

	// 0 means "this boss has no signature attack".
	inline int SignatureInterval(const Config& c, int phase) {
		const bool last = phase > 0 && phase >= FinalPhase(c);
		const int interval = last ? c.signatureEveryFinal : c.signatureEvery;
		return (std::max)(0, interval);
	}

	// Call once per turn. `countdown` starts at SignatureInterval(c, 0). True on the turn the
	// signature is armed. Entering the final phase shortens a running countdown.
	inline bool TickSignature(int& countdown, const Config& c, int phase) {
		const int interval = SignatureInterval(c, phase);
		if (interval <= 0) return false;
		countdown = (std::min)(countdown, interval);
		if (--countdown > 0) return false;
		countdown = interval;
		return true;
	}

	inline SignatureTiming SignatureTimingFor(const Config& c, int phase) {
		return (phase > 0 && phase >= FinalPhase(c)) ? c.signatureTimingFinal : c.signatureTiming;
	}

	inline int InterruptThreshold(int maxHp, float fraction) {
		return (std::max)(1, static_cast<int>(std::lround(static_cast<float>(maxHp) * fraction)));
	}

	inline bool WasInterrupted(int damageTaken, int threshold) {
		return threshold > 0 && damageTaken >= threshold;
	}

	inline float PhaseDamageScale(int phase, float perPhase) { return 1.f + perPhase * static_cast<float>(phase); }

	inline float PhaseSpeedScale(int phase, float perPhase) {
		return (std::min)(1.35f, 1.f + perPhase * static_cast<float>(phase));
	}

	inline int EnrageStacks(int turn, int enrageTurn) {
		return (enrageTurn > 0 && turn >= enrageTurn) ? turn - enrageTurn + 1 : 0;
	}

	// ---- Boss tutorial: which panels are due. One bit per panel, persisted as a mask. ----------
	enum TutorialBit : int {
		TUT_PHASES      = 1 << 0,  // boss bar notches = phases
		TUT_SIGNATURE   = 1 << 1,  // laser lanes are coming, find the gap
		TUT_INTERRUPT   = 1 << 2,  // fill the meter to cancel it
		TUT_PHASE_SHIFT = 1 << 3,  // the boss just changed phase
		TUT_ENRAGE      = 1 << 4,  // it is about to enrage
		TUT_ALL         = (1 << 5) - 1
	};

	struct TutorialInput {
		bool planning = false;        // player is building a program, not dodging
		int phase = 0;
		bool signatureArmed = false;
		int turn = 1;
		int enrageTurn = 0;           // 0 = this boss never enrages
	};

	// Bits to show now: due and not yet seen. Never while the player is dodging.
	inline int TutorialDue(const TutorialInput& in, int seenMask) {
		if (!in.planning) return 0;
		int due = TUT_PHASES;
		if (in.signatureArmed) due |= TUT_SIGNATURE | TUT_INTERRUPT;
		if (in.phase >= 1) due |= TUT_PHASE_SHIFT;
		if (in.enrageTurn > 0 && in.turn >= in.enrageTurn - 2) due |= TUT_ENRAGE;
		return due & ~seenMask;
	}
}
