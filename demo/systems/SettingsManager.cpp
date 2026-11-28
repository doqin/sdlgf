#include "pch.h"
#include "SettingsManager.h"
#include <fstream>
#include <cctype> 
#include "AudioManager.h"

namespace Demo
{
	namespace {
		// A malformed value keeps the current setting instead of aborting the whole load.
		float ParseFloat(const std::string& text, float fallback)
		{
			try { return std::stof(text); }
			catch (const std::exception&) { return fallback; }
		}
	}

	SettingsManager* SettingsManager::instance = nullptr;
	SettingsManager::SettingsManager() {
		supportedResolutions = {
			{ 800, 600, "800x600" },
			{ 960, 720, "960x720 (Native)" },
			{ 1024, 768, "1024x768" },
			{ 1280, 960, "1280x960" },
			{ 1440, 1080, "1440x1080" }
		};
		currentResIndex = 1;
	}

	void SettingsManager::SetDefaultSettings()
	{
		this->SetMusicVolume(1.0f);
		this->SetSfxVolume(1.0f);
		this->SetMasterVolume(1.0f);
		this->SetFullscreen(false);
		this->currentLanguage = Language::EN;
		this->rendererBackend.clear();
		this->vsync = true;
		this->fxBloom = 0.1f;
		this->fxVignette = 0.25f;
		this->fxScanlines = 0.5f;
		this->fxHitFeedback = true;
		this->movementStyle = MovementStyle::ShiftToSprint;

		keybinds["MOVE_LEFT"] = DIK_A;
		keybinds["MOVE_UP"] = DIK_W;
		keybinds["MOVE_RIGHT"] = DIK_D;
		keybinds["MOVE_DOWN"] = DIK_S;
		keybinds["ACCEPT"] = DIK_RETURN;
		keybinds["OPEN_INVENTORY"] = DIK_ESCAPE;
		keybinds["INTERACT"] = DIK_E;
		keybinds["SPRINT"] = DIK_LSHIFT;
		keybinds["TOGGLE_LOG"] = DIK_L;
		keybinds["TOGGLE_GEAR"] = DIK_H;
		keybinds["OPEN_MAP"] = DIK_M;
	}

	bool SettingsManager::LoadSettings()
	{
		// Seed defaults first so actions missing from an older config.ini keep
		// their default binds instead of GetKeybind falling through to 0.
		this->SetDefaultSettings();

		std::ifstream fileInput("config.ini");

		if (!fileInput.is_open())
		{
			this->SaveSettings();
			return true;
		}

		std::string line;

		while (std::getline(fileInput, line))
		{
			//skip empty line
			if (line.empty())
				continue;

			//find '=' to split string
			size_t delimiterPos = line.find('=');
			if (delimiterPos == std::string::npos) continue;

			std::string key = line.substr(0, delimiterPos);
			std::string value = line.substr(delimiterPos + 1);

			//classify data
			if (key == "MASTER_VOL") this->SetMasterVolume(std::stof(value));
			else if (key == "MUSIC_VOL") this->SetMusicVolume(std::stof(value));
			else if (key == "SFX_VOL") this->SetSfxVolume(std::stof(value));
			else if (key == "FULLSCREEN") this->SetFullscreen(std::stoi(value));
			else if (key == "RESOLUTION_INDEX") this->SetResolutionIndex(std::stoi(value));
			else if (key == "LANGUAGE") this->currentLanguage = (value == "VI") ? Language::VI : Language::EN;
			else if (key == "MOVEMENT_STYLE") this->movementStyle = (value == "SHIFT_TO_SLOW") ? MovementStyle::ShiftToSlow : MovementStyle::ShiftToSprint;
			else if (key == "RENDERER") this->rendererBackend = (value == "AUTO") ? "" : value;
			else if (key == "VSYNC") this->vsync = (value != "0");
			else if (key == "FX_BLOOM_STRENGTH") this->SetBloomStrength(ParseFloat(value, this->fxBloom));
			else if (key == "FX_VIGNETTE_STRENGTH") this->SetVignetteStrength(ParseFloat(value, this->fxVignette));
			else if (key == "FX_SCANLINE_STRENGTH") this->SetScanlineStrength(ParseFloat(value, this->fxScanlines));
			else if (key == "FX_BLOOM" || key == "FX_VIGNETTE" || key == "FX_SCANLINES") {} // on/off flags of an earlier version
			else if (key == "FX_HIT_FEEDBACK") this->fxHitFeedback = (value != "0");
			else this->keybinds[key] = std::stoi(value);
		}

		fileInput.close();
		return true;
	}

	bool SettingsManager::SaveSettings()
	{
		std::ofstream file("config.ini");
		if (!file.is_open()) return false;

		file << "MASTER_VOL=" << masterVolume << "\n";
		file << "MUSIC_VOL=" << musicVolume << "\n";
		file << "SFX_VOL=" << sfxVolume << "\n";
		file << "FULLSCREEN=" << isFullscreen << "\n";
		file << "RESOLUTION_INDEX=" << currentResIndex << "\n";
		file << "LANGUAGE=" << (currentLanguage == Language::VI ? "VI" : "EN") << "\n";
		file << "MOVEMENT_STYLE=" << (movementStyle == MovementStyle::ShiftToSlow ? "SHIFT_TO_SLOW" : "SHIFT_TO_SPRINT") << "\n";
		file << "RENDERER=" << (rendererBackend.empty() ? "AUTO" : rendererBackend) << "\n";
		file << "VSYNC=" << (vsync ? 1 : 0) << "\n";
		file << "FX_BLOOM_STRENGTH=" << fxBloom << "\n";
		file << "FX_VIGNETTE_STRENGTH=" << fxVignette << "\n";
		file << "FX_SCANLINE_STRENGTH=" << fxScanlines << "\n";
		file << "FX_HIT_FEEDBACK=" << (fxHitFeedback ? 1 : 0) << "\n";
		for (const auto& pair : keybinds)
		{
			file << pair.first << "=" << pair.second << "\n";
		}

		file.close();
		return true;
	}

	void SettingsManager::SetMusicVolume(float vol)
	{
		this->musicVolume = vol;
		sdlgf::AudioManager::GetInstance()->SetMusicVolume(vol); //connect to AudioManager and push vol
	}

	void SettingsManager::SetMasterVolume(float vol)
	{
		this->masterVolume = vol;
		sdlgf::AudioManager::GetInstance()->SetMasterVolume(vol);
	}

	void SettingsManager::SetSfxVolume(float vol)
	{
		this->sfxVolume = vol;
		sdlgf::AudioManager::GetInstance()->SetSfxVolume(vol);
	}

	void SettingsManager::SetKeybind(std::string actionName, int keyCode)
	{
		this->keybinds[actionName] = keyCode;
	}

	int SettingsManager::GetKeybind(std::string actionName)
	{
		// find actionName in keybinds map
		auto it = keybinds.find(actionName);
		if (it != keybinds.end())
		{
			return it->second;
		}
		return 0;
	}

	void SettingsManager::SetFullscreen(bool fs)
	{
		this->isFullscreen = fs;
		auto app = sdlgf::Application::GetInstance();
		if (app && app->GetWindow()) {
			app->SetFullscreen(fs);
		}
	}

	void SettingsManager::SetResolutionIndex(int index) {
		if (index >= 0 && index < supportedResolutions.size()) {
			currentResIndex = index;
		}
	}

	void SettingsManager::ApplyResolution() {
		auto app = sdlgf::Application::GetInstance();
		if (!app || !app->GetWindow()) return;

		if (isFullscreen) {
			app->SetFullscreen(true);
			this->SetFullscreen(true);
		}
		else {
			auto res = supportedResolutions[currentResIndex];
			app->SetFullscreen(false);
			this->SetFullscreen(false);

			// Sizes the client area and centers the window on its display
			app->SetWindowedSize(res.width, res.height);
		}
	}

	std::wstring SettingsManager::GetKeybindDisplayName(std::string actionName)
	{
		int code = GetKeybind(actionName);

		static const std::map<int, std::wstring> displayNames = {
			{ DIK_A, L"A" }, { DIK_B, L"B" }, { DIK_C, L"C" }, { DIK_D, L"D" },
			{ DIK_E, L"E" }, { DIK_F, L"F" }, { DIK_G, L"G" }, { DIK_H, L"H" },
			{ DIK_I, L"I" }, { DIK_J, L"J" }, { DIK_K, L"K" }, { DIK_L, L"L" },
			{ DIK_M, L"M" }, { DIK_N, L"N" }, { DIK_O, L"O" }, { DIK_P, L"P" },
			{ DIK_Q, L"Q" }, { DIK_R, L"R" }, { DIK_S, L"S" }, { DIK_T, L"T" },
			{ DIK_U, L"U" }, { DIK_V, L"V" }, { DIK_W, L"W" }, { DIK_X, L"X" },
			{ DIK_Y, L"Y" }, { DIK_Z, L"Z" },
			{ DIK_RETURN, L"Enter" }, { DIK_ESCAPE, L"Esc" },
			{ DIK_LSHIFT, L"Shift" }, { DIK_RSHIFT, L"Shift" },
			{ DIK_SPACE, L"Space" }, { DIK_TAB, L"Tab" },
			{ DIK_LCONTROL, L"Ctrl" }, { DIK_RCONTROL, L"Ctrl" },
		};

		auto it = displayNames.find(code);
		if (it != displayNames.end()) {
			return it->second;
		}
		return L"?";
	}
}