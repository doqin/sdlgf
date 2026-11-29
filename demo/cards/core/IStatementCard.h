#pragma once
#include "ICard.h"
#include "IDraggable.h"
#include "GameItems.h"
#include "LocalizationManager.h"

namespace Demo {
	class VirtualBattleState;
	class EnemyCard;
	class IEnemy;
	class IBlockCard;
	class IStatementCard : public ICard, public IDraggable {
	public:
		// Stands in for the drag area until Init measures the real face width.
		static constexpr size_t PLACEHOLDER_WIDTH = 160;
		static constexpr size_t FACE_HEIGHT = 32;

		inline IStatementCard(std::weak_ptr<sdlgf::TransformManager> transformManager, CardSpec cardSpec)
			: IGameObject(transformManager), ICard(transformManager),
			IDraggable(transformManager, PLACEHOLDER_WIDTH, FACE_HEIGHT) {
			Configure(std::move(cardSpec));
		}

		// Runs one step of the card. Returns true once it has finished; false asks the block to
		// call again (multi-step cards such as Twin Strike).
		virtual bool Execute();
		virtual void ResetExecution();

		virtual std::wstring GetInputsDescription() const { return Tr(L"None"); }
		virtual bool HasRequiredTargets() const { return true; }

		// Appends what this card would do, in the order Execute would do it, for the damage readout
		// drawn on the enemies. Cards that neither deal damage nor change how much damage lands
		// leave the list alone - damage-over-time is not counted, only what resolves as the program
		// runs. The default replays the card's effects; the real numbers still come from Execute().
		//
		// Not const: reading a target means locking its EnemyCard and calling GetValue().
		virtual void CollectProjectedSteps(VirtualBattleState& state);

		// EnemyCard targeting - overridden by cards that consume enemy targets (TargetedCard) so
		// keyboard navigation can treat them uniformly as destinations.
		virtual bool CanAcceptEnemyCard() const { return false; }
		// Attaches without the position hit-test used by OnDrop. Returns false if full.
		virtual bool AttachEnemyCard(std::shared_ptr<EnemyCard> card) { return false; }
		// Empties the card's target slots, discarding the enemy cards out of the battle. Called
		// when the card goes back to the hand: the enemy cards are parented to it, so without this
		// they are dragged into the hand along with it, out of reach and still counted as targets.
		virtual void ReleaseEnemyCards() {}
		// World-space position the next attached enemy card would occupy.
		virtual std::tuple<float, float> GetEnemyCardSlotWorldPosition() const { return { GetWorldX(), GetWorldY() }; }

		// A statement card is not a generic drop target. The base IDraggable::OnDrop accepts any
		// draggable dropped onto it by position, which - reached via DraggableManager::AttachDroppable
		// on a mouse release - would nest one card inside another. The nested card stays in the hand
		// list, is billed for its energy every frame, and renders stacked on its host: the card looks
		// duplicated and its cost is counted twice. TargetedCard overrides this again with its own
		// EnemyCard-only logic.
		bool OnDrop(std::shared_ptr<IDraggable> other) override { return false; }

		bool TryReclaim(std::weak_ptr<sdlgf::IGameObject> oldParent) override;

		// Visual feedback. Both only draw rings around the card, so they never move or resize it.
		// Ping: a ring that expands off the card, played when it is placed into a block.
		void TriggerPlacedPing();
		// Glow: a bright edge and a white flash that fade, played as the block executes the card.
		void TriggerExecuteGlow();
		// True from the moment a lunge starts until Execute() has handed back its result.
		bool HasPendingStep() const { return awaitingImpact || impactResolved; }
		// While a ghost of the card is flying (lunge), the card itself is not drawn.
		void SetFlightHidden(bool hidden) { flightHidden = hidden; }
		bool IsFlightHidden() const { return flightHidden; }
	protected:
		sdlgf::Tween pingProgress; // 0 -> 1 while a ping plays
		sdlgf::Tween glow;         // 1 -> 0 while a glow plays
		bool pingActive = false;
		void DrawHighlights(unsigned long long deltaTime);
		// A targeted card does not resolve the instant it is executed: its face flies to the enemy
		// first and the effects land on arrival. Execute() returns false while that is in flight, and
		// the block keeps polling it (HasPendingStep) until it reports the step's real result.
		bool awaitingImpact = false;
		bool impactResolved = false;
		bool impactResult = false;
		int lungeSerial = 0;      // bumped by ResetExecution so a stale flight cannot resolve a later turn
		bool flightHidden = false;
		// One execution step now: glow, hit effects, the card's logic. Returns Execute()'s result.
		bool ExecuteNow(bool glowNow, bool withFX = true);
		void StartLunge(const std::vector<std::shared_ptr<IEnemy>>& hit, bool wide);
		// Living enemies this step affects, in order; `wide` is set when it is aimed at all of them.
		std::vector<std::shared_ptr<IEnemy>> EnemiesToHit(bool& wide) const;
		// Plays this card's colour effect on every enemy it is hitting.
		void PlayImpactFX(const std::vector<std::shared_ptr<IEnemy>>& hit, bool wide);
		// Just the sweeping slash a card that hits everyone draws across the whole group.
		void PlayWideSweep(const std::vector<std::shared_ptr<IEnemy>>& hit);
		bool isDone = false;
		int stepsDone = 0;

		// What a single execution step does. Defaults to applying the card's effects; cards with
		// logic effects cannot express override this instead of Execute.
		virtual void Resolve();
		// Enemies the Targets scope refers to. Empty for cards without target slots.
		virtual std::vector<std::shared_ptr<IEnemy>> GetTargetEnemies() const { return {}; }
		// Whether another step of a repeating card still has someone to act on.
		virtual bool HasEffectTarget() const { return true; }
		void ApplyEffects();
		void ProjectEffects(VirtualBattleState& state);

		// Currently placed within any IBlockCard, rather than in the hand container or floating freely.
		// Used to determine if this statement card can accept an EnemyCard (CanAcceptEnemyCard/AttachEnemyCard).
		// This is 1 of 3 places enforcing the "EnemyCards only live in blocks" rule. If this rule
		// changes, also review: IDraggable::CanBeStoredInContainer (EnemyCard override) and
		// EnemyCard::OnDropMissed (handling for being rejected everywhere).
		bool IsQueuedInBlock() const;
		std::shared_ptr<IBlockCard> GetParentBlock() const;
		std::shared_ptr<sdlgf::Font> descFont;
		std::shared_ptr<sdlgf::FontSprite> descFontSprite;

		// Hover tooltip (description panel + status-effect panel): small crisp font and the
		// gold stepped frame / tinted fill, built lazily on first hover.
		std::shared_ptr<sdlgf::FontSprite> tipFontSprite;
		std::shared_ptr<sdlgf::NineSliceSprite> tipFrameSprite;
		std::shared_ptr<sdlgf::NineSliceSprite> tipFillSprite;
		// Content kept from the last hover so the panels can fade out after the mouse leaves.
		struct TipData;
		std::shared_ptr<TipData> tipData;
		float tipT = 0.f;                 // 0 hidden .. 1 fully shown
		unsigned long long tipTick = 0;   // SDL ticks of the last tooltip update
		void DrawTooltip(bool hovering, unsigned long long deltaTime);

		// Cover panel drawn off the card's right edge, holding the non-persistent badge and one
		// pip per use. Geometry below is in ui.png pixels; cards render at USES_COVER_SCALE.
		static constexpr int USES_COVER_SCALE = 2;
		static constexpr int USES_COVER_CAP_WIDTH = 3;
		// The card art's right edge is a black outline with rounded corners, so the panel is
		// pulled back over it - otherwise the outline reads as a seam and the corners leave
		// notches of background between the two.
		static constexpr int USES_COVER_OVERLAP = 2;
		// Asymmetric because the rounded cap already supplies visual margin on the right.
		static constexpr int USES_COVER_PAD_LEFT = 5;
		static constexpr int USES_COVER_PAD_RIGHT = 2;
		static constexpr int USES_PIP_SIZE = 6;
		static constexpr int USES_PIP_GAP = 2;
		static constexpr int USES_PIP_TOP = 5;
		// Marker for non-persistent cards, drawn at the panel's left before any use pips. Taller
		// than the pips, so it gets its own top offset to sit centred in the panel.
		static constexpr int NON_PERSISTENT_BADGE_WIDTH = 10;
		static constexpr int NON_PERSISTENT_BADGE_HEIGHT = 12;
		static constexpr int NON_PERSISTENT_BADGE_TOP = 2;

		std::shared_ptr<sdlgf::Texture> usesTexture;
		std::shared_ptr<sdlgf::StaticSprite> usesCoverBody;
		std::shared_ptr<sdlgf::StaticSprite> usesCoverCap;
		std::shared_ptr<sdlgf::StaticSprite> usesPipFull;
		std::shared_ptr<sdlgf::StaticSprite> usesPipSpent;
		std::shared_ptr<sdlgf::StaticSprite> nonPersistentBadge;

		// Panel width in sheet pixels, sized to its contents so there is no dead grey space.
		int GetStatusCoverPanelWidth() const;
		void DrawStatusCover(unsigned long long deltaTime);

		// Shared renderer for the card background, name and cost; created in Init.
		std::shared_ptr<CardFrame> frame;

		// The card's face, drawn from GetCardTemplate / GetDisplayName / GetCost. Drawn after the
		// uses cover - the cover is pulled back over the card's right edge, and drawing the face
		// second is what keeps that edge visible instead of buried under the panel.
		virtual void DrawCardFace(unsigned long long deltaTime);

	public:
		virtual void Init(std::shared_ptr<DraggableManager> manager, sdlgf::GraphicsDevice* graphicsDevice, sdlgf::Camera* camera) override;
		// How far the status cover extends past the card on screen, net of its overlap, or 0 when
		// the card is persistent and unlimited. Included in GetWidth() so containers size and
		// crop to it instead of clipping it off.
		size_t GetStatusCoverWidth() const;
		size_t GetWidth() const override;
		virtual void Draw(unsigned long long deltaTime) override;
	};
}
