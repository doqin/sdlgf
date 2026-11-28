#pragma once
#include "sdlgf.h"
#include "Extras.h"
#include "IconButton.h"
#include "Player.h"
#include "GameItems.h"
#include "LocalizationManager.h"
#include <nlohmann/json.hpp>
#include <string>
#include <map>
#include <set>
#include <vector>

namespace Demo {
	enum class QuestState { Locked, Active, Completed };

	struct QuestEventResult {
		bool hasReward = false;
		std::wstring rewardMessage = L"";
		// Shown without the "(+)" prefix, e.g. "Return to Kako"
		std::wstring hintMessage = L"";
	};

	struct QuestInfo {
		std::string id;
		std::wstring title;
		std::wstring description;
		std::wstring currentObjective;
		std::wstring rewardText;
		std::wstring turnInNpc; // empty = completes automatically
	};

	class QuestManager {
	private:
		std::wstring questText = Tr(L"Quest: ???");
		bool questMenuRequested = false;
		bool isExpanded = true;
		bool isVisible = true;
		std::shared_ptr<sdlgf::Font> font;
		std::shared_ptr<sdlgf::FontSprite> fontSprite;
		std::shared_ptr<sdlgf::Texture> uiTex;
		std::shared_ptr<IconButton> btnToggle;

		sdlgf::Camera* cachedUICamera = nullptr;
		float virtualWidth = 0.0f;
		float virtualHeight = 0.0f;
		std::shared_ptr<sdlgf::TransformManager> uiTransformManager;

		std::map<std::string, QuestState> questStates;
		std::string currentTrackedQuest;
		// Completion events that fired before their quest was accepted ("event|target" keys).
		// Replayed by ResolveDeferredEvents once the quest becomes active.
		std::set<std::string> earlyEvents;

		std::map<std::string, QuestInfo> questDatabase;

		//UI anim
		// A new quest or a new objective pings the panel (gold edge + a wash) and rolls the text
		// in; the panel opens when a quest is tracked and closes once it is completed.
		std::wstring shownText;        // the text the panel last showed, to spot a change
		float pingMs = -1.0f;          // < 0 = no ping running
		float textInMs = 1e6f;         // ms since the text last changed
		float panelShowT = 1.0f;       // 0 = closed, 1 = open
		bool panelShowInit = false;    // the first Update snaps instead of animating
		float animProgress = 1.0f;
		float textScrollOffset = 0.0f;
		float textScrollWaitTimer = 0.0f;
		const float MAX_PANEL_W = 260.0f;

		QuestManager() { InitQuestDatabase(); }
		void SetQuest(const std::wstring& text) { questText = text; }
		void InitQuestDatabase();
		// The panel is hidden once the tracked quest is completed, until a new quest is accepted.
		// An empty tracked id still shows the "Quest: ???" placeholder.
		bool IsPanelVisible() const {
			return currentTrackedQuest.empty() || GetQuestState(currentTrackedQuest) != QuestState::Completed;
		}
		// Original event logic. The public NotifyEvent wraps it and re-syncs the tracked quest.
		QuestEventResult HandleEvent(const std::string& eventType, const std::string& targetId, Player* player);
		// Keeps the panel on an unfinished quest and switches to another active one when needed.
		void SyncTrackedQuest();

		// Quests whose goal is reached but whose reward is not claimed yet. They stay Active.
		std::set<std::string> readyQuests;
		QuestEventResult MarkReadyToTurnIn(const std::string& questId);

	public:
		static QuestManager* GetInstance() {
			static QuestManager instance;
			return &instance;
		}

		void Reset() {
			questStates.clear();
			readyQuests.clear();
			currentTrackedQuest = "";
			earlyEvents.clear();
			questText = Tr(L"Quest: ???");
			isExpanded = true;
			animProgress = 1.0f;
			shownText.clear();
			pingMs = -1.0f;
			panelShowInit = false;
			questMenuRequested = false;
			InitQuestDatabase();
		}

		void Init(sdlgf::GraphicsDevice* gd, std::shared_ptr<sdlgf::TransformManager> tm, sdlgf::Camera* uiCamera, std::shared_ptr<sdlgf::Font> font);

		const std::wstring& GetQuestText() const { return questText; }

		std::vector<QuestInfo> GetActiveQuests() const;
		std::vector<QuestInfo> GetCompletedQuests() const;
		QuestInfo* GetQuestInfo(const std::string& questId);

		void SetVisible(bool v) { isVisible = v; }
		bool IsVisible() const { return isVisible; }

		void Update(unsigned long long deltaTime);
		void Draw(sdlgf::GraphicsDevice* gd, sdlgf::Camera* uiCamera, unsigned long long deltaTime);

		void SetVirtualResolution(float w, float h) {
			virtualWidth = w;
			virtualHeight = h;
		}
		void SetUICamera(sdlgf::Camera* cam) {
			if (cachedUICamera == cam) return;
			cachedUICamera = cam;
			if (btnToggle) btnToggle->Init(cam);
		}

		void AcceptQuest(const std::string& questId);
		QuestEventResult NotifyEvent(const std::string& eventType, const std::string& targetId, Player* player);
		// Completes quests whose goal was already achieved before they were accepted (e.g. the
		// boss was beaten first). Call every frame from the world scene; returns the reward, if any.
		QuestEventResult ResolveDeferredEvents(Player* player);

		void GenerateSaveData(nlohmann::json& outData);
		void RestoreSaveData(const nlohmann::json& inData);

		bool IsQuestCompleted(const std::string& questId) {
			return questStates.find(questId) != questStates.end() && questStates[questId] == QuestState::Completed;
		}

		QuestState GetQuestState(const std::string& questId) const {
			auto it = questStates.find(questId);
			if (it != questStates.end()) return it->second;
			return QuestState::Locked;
		}

		bool ConsumeQuestMenuRequest() {
			bool requested = questMenuRequested;
			questMenuRequested = false;
			return requested;
		}
		bool IsReadyToTurnIn(const std::string& questId) const { return readyQuests.count(questId) > 0; }
		// The quest shown on the HUD panel. Only an active quest can be tracked; returns false otherwise.
		bool SetTrackedQuest(const std::string& questId);
		const std::string& GetTrackedQuest() const { return currentTrackedQuest; }
		bool IsTracked(const std::string& questId) const {
			return currentTrackedQuest == questId && GetQuestState(questId) == QuestState::Active;
		}
		QuestEventResult TurnInQuest(const std::string& questId, Player* player);
	};
}