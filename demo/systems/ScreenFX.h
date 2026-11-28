#pragma once

namespace sdlgf { class PostProcess; }

namespace Demo
{
	/// The demo's use of the engine's post-processing (sdlgf::PostProcess): a standing look
	/// (bloom, vignette, optional scanlines) chosen in SettingsManager, plus short bursts that
	/// game code fires when something gets hit. Every call is a no-op while no game is attached.
	namespace ScreenFX
	{
		/// Called by Game around the lifetime of its PostProcess.
		void Attach(sdlgf::PostProcess* postProcess);
		void Detach();
		/// Pushes the SettingsManager toggles into the PostProcess; call after changing them.
		void ApplySettings();

		/// The player lost health: colour fringing and a red flash, scaled by `damage`.
		void PlayerHurt(float damage);
		/// The player died.
		void PlayerDied();
		/// A battle was won: a warm flash.
		void Victory();
		/// An enemy was hit: a faint fringe pulse.
		void EnemyHit();
	}
}
