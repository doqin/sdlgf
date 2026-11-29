#pragma once

namespace Demo::RootLayout {
	// Layout of The Root's puzzles, in TILE coordinates (16 px). The map generator writes the same numbers into
	// SecretPuzzle.tmx, so if you move something here, move it there too.
	//
	// Progression (the lifeline to the maze portal):
	//   spawn -> Simon pads + minefield (the two locks on gate 1) -> gate 1 -> bottom corridor -> Hanoi ante-chamber
	//   -> gate 2 (narrow NE corridor) -> NE hall -> maze portal.
	//
	// Gate 1 sits across the only neck at the foot of the left arm; gate 2 sits in the NE corridor. Both were
	// verified as real cuts of the map's collision (no walk-around) at 2 px resolution.
	struct Cell { int x, y; };

	// ---- gate 1: x -66..-58 at y = 12. Posts on the end tiles, barrier tiles between them.
	inline constexpr Cell GATE1_POST_A{ -66, 12 };
	inline constexpr Cell GATE1_POST_B{ -58, 12 };
	inline constexpr int GATE1_BEAM_X0 = -65, GATE1_BEAM_X1 = -59, GATE1_BEAM_Y = 12;
	inline constexpr Cell GATE1_LAMP_A{ -63, 12 };
	inline constexpr Cell GATE1_LAMP_B{ -61, 12 };
	inline constexpr Cell GATE1_PLAQUE{ -62, 10 };

	// ---- gate 2: across the NE corridor at y = -2, two barrier tiles between posts on the wall tiles.
	inline constexpr Cell GATE2_POST_A{ -18, -2 };
	inline constexpr Cell GATE2_POST_B{ -15, -2 };
	inline constexpr int GATE2_BEAM_X0 = -17, GATE2_BEAM_X1 = -16, GATE2_BEAM_Y = -2;
	inline constexpr Cell GATE2_PLAQUE{ -19, -4 };

	// ---- puzzle 1: Simon pads, four 2x2 tiles deep band left of the corridor
	inline constexpr int PAD_Y0 = -12, PAD_Y1 = -11;
	inline constexpr int PAD_X[4] = { -76, -71, -66, -62 };
	inline constexpr Cell SIMON_PEDESTAL{ -59, -9 };
	inline constexpr Cell SIMON_PLAQUE{ -52, -9 };

	// ---- puzzle 2: minefield, an 8x6 grid of single tiles. Row 0 (north) is the entry row and is mine-free.
	inline constexpr int MINE_X0 = -65, MINE_Y0 = 2, MINE_COLS = 8, MINE_ROWS = 6, MINE_ENTRY_COL = 4;
	// A 10-mine layout that a solver proved clearable by pure deduction from the single entry cell (no guessing).
	inline constexpr bool MINE_MAP[MINE_ROWS][MINE_COLS] = {
		{ false, false, false, false, false, false, false, false },   // entry row
		{ false, false, false, false, false, false, false, true  },
		{ false, false, false, true,  false, true,  false, false },
		{ false, true,  false, false, false, false, false, false },
		{ true,  false, true,  false, true,  false, false, false },
		{ false, true,  false, false, false, false, true,  true  },
	};
	// cones that fence the field's east side so it cannot be walked around
	inline constexpr int CONE_X = -58, CONE_Y0 = 2, CONE_Y1 = 7;
	inline constexpr Cell MINE_PLAQUE{ -56, 1 };

	// ---- puzzle 3: Tower of Hanoi, three pegs in the ante-chamber south of the NE corridor
	inline constexpr Cell PEG[3] = { { -23, 10 }, { -20, 10 }, { -17, 10 } };
	inline constexpr int HANOI_DISCS = 4;
	inline constexpr Cell HANOI_PLAQUE{ -25, 11 };
}
