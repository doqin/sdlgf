#pragma once
#include "sdlgf.h"
#include <algorithm>

namespace Demo {
	struct Resolution {
		int width;
		int height;
		std::string label;
	};

	enum class Language {
		EN,
		VI
	};

	enum class MovementStyle {
		ShiftToSprint,
		ShiftToSlow
	};

	class SettingsManager {
	  private:
		static SettingsManager* instance;
		SettingsManager();

		float masterVolume;
		float musicVolume;
		float sfxVolume;

		std::map<std::string, int> keybinds;

		std::string configFilePath;
		bool isFullscreen = true;

		std::vector<Resolution> supportedResolutions;
		int currentResIndex;

		std::string rendererBackend;		 // SDL render driver name; empty = Auto
		std::string launchedRendererBackend; // what the running renderer was created with
		bool vsync = true;

		// Post-processing (see ScreenFX); all apply live
		float fxBloom = 0.1f; // strengths, 0 = off .. 1 = full
		float fxVignette = 0.35f;
		float fxScanlines = 0.15f;
		bool fxHitFeedback = true;

		Language currentLanguage;
		MovementStyle movementStyle = MovementStyle::ShiftToSprint;

	  public:
		static SettingsManager* GetInstance() {
			if (!instance) {
				instance = new SettingsManager();
				instance->LoadSettings();
			}
			return instance;
		}

		void SetDefaultSettings();

		bool LoadSettings();
		bool SaveSettings();

		void SetMusicVolume(float vol);
		float GetMusicVolume() { return musicVolume; }

		void SetMasterVolume(float vol);
		float GetMasterVolume() { return masterVolume; }

		void SetSfxVolume(float vol);
		float GetSfxVolume() { return sfxVolume; }

		void SetKeybind(std::string actionName, int keyCode);
		int GetKeybind(std::string actionName);

		void SetFullscreen(bool fs);
		bool GetFullscreen() { return isFullscreen; }

		const std::vector<Resolution>& GetSupportedResolutions() const { return supportedResolutions; }
		int GetCurrentResolutionIndex() const { return currentResIndex; }
		void SetResolutionIndex(int index);

		std::wstring GetKeybindDisplayName(std::string actionName);

		// Helper function to apply immediately
		void ApplyResolution();

		// Render driver ("" = Auto). Only read when the renderer is created, so a change applies on the next launch.
		void SetRendererBackend(const std::string& name) { this->rendererBackend = name; }
		const std::string& GetRendererBackend() const { return this->rendererBackend; }

		void SetLaunchedRendererBackend(const std::string& name) { this->launchedRendererBackend = name; }
		// True when the saved backend differs from the one the running renderer uses.
		bool IsRendererRestartPending() const { return rendererBackend != launchedRendererBackend; }

		// Stored only; the caller pushes it to the GraphicsDevice so it applies immediately.
		void SetVSync(bool enabled) { this->vsync = enabled; }
		bool GetVSync() const { return this->vsync; }

		// Strength of each effect, clamped to [0, 1]; 0 turns it off.
		void SetBloomStrength(float strength) { this->fxBloom = std::clamp(strength, 0.0f, 1.0f); }
		float GetBloomStrength() const { return this->fxBloom; }
		void SetVignetteStrength(float strength) { this->fxVignette = std::clamp(strength, 0.0f, 1.0f); }
		float GetVignetteStrength() const { return this->fxVignette; }
		void SetScanlineStrength(float strength) { this->fxScanlines = std::clamp(strength, 0.0f, 1.0f); }
		float GetScanlineStrength() const { return this->fxScanlines; }
		// Colour fringing and screen flashes when something gets hit
		void SetHitFeedbackEnabled(bool enabled) { this->fxHitFeedback = enabled; }
		bool GetHitFeedbackEnabled() const { return this->fxHitFeedback; }

		void SetLanguage(Language lang) { this->currentLanguage = lang; }
		Language GetLanguage() const { return this->currentLanguage; }

		void SetMovementStyle(MovementStyle style) { this->movementStyle = style; }
		MovementStyle GetMovementStyle() const { return this->movementStyle; }
	};
} // namespace Demo
