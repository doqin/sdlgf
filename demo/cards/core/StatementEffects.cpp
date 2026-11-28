#include "pch.h"
#include "IStatementCard.h"
#include "IBattleScene.h"
#include "VirtualBattleState.h"
#include "CardImpactFX.h"
#include <algorithm>

namespace {
	// Enemies an effect applies to, in order. Dead enemies are included: a dead enemy lingers in
	// the scene's list until it is collected, so callers decide whether to skip them.
	std::vector<std::shared_ptr<Demo::IEnemy>> EnemiesFor(
		const Demo::CardEffect& effect,
		const std::vector<std::shared_ptr<Demo::IEnemy>>& targets,
		Demo::IBattleScene* scene) {
		std::vector<std::shared_ptr<Demo::IEnemy>> result;
		if (effect.scope == Demo::EffectScope::AllEnemies) {
			if (scene) {
				for (const auto& enemy : scene->GetEnemies()) {
					if (enemy) result.push_back(enemy);
				}
			}
		}
		else if (effect.scope == Demo::EffectScope::Targets) {
			result = targets;
			if (effect.maxTargets > 0 && result.size() > effect.maxTargets) {
				result.resize(effect.maxTargets);
			}
		}
		return result;
	}
}

bool Demo::IStatementCard::Execute() {
	// The flight landed and resolved the step; this is the first poll since. Checked before
	// isDone: a finished card must still clear the flag, or the block would see it as pending
	// forever and count it as done on every frame, skipping the cards behind it.
	if (impactResolved) {
		impactResolved = false;
		return impactResult;
	}
	if (isDone) return true;
	if (awaitingImpact) return false;

	if (battleScene && !flightHidden) {
		bool wide = false;
		const auto hit = EnemiesToHit(wide);
		if (!hit.empty()) {
			StartLunge(hit, wide);
			return false;
		}
	}
	return ExecuteNow(true);
}

bool Demo::IStatementCard::ExecuteNow(bool glowNow, bool withFX) {
	if (glowNow) TriggerExecuteGlow();
	bool wide = false;
	const auto hit = EnemiesToHit(wide);
	if (withFX) {
		PlayImpactFX(hit, wide);
		// Aimed at nobody (self buffs, resources, draws): the whole screen reacts instead.
		if (hit.empty() && battleScene && GetInputSlotCount() == 0 &&
			std::all_of(spec.effects.begin(), spec.effects.end(), [](const CardEffect& e) { return e.scope == EffectScope::Self; })) {
			battleScene->PlayCardScreenFX(GetCardTemplate());
		}
	}
	Resolve();
	++stepsDone;
	isDone = stepsDone >= spec.repeat || !HasEffectTarget();
	return isDone;
}

std::vector<std::shared_ptr<Demo::IEnemy>> Demo::IStatementCard::EnemiesToHit(bool& wide) const {
	wide = false;
	std::vector<std::shared_ptr<IEnemy>> hit;
	if (!battleScene) return hit;
	const auto targets = GetTargetEnemies();
	auto add = [&](const std::shared_ptr<IEnemy>& e) {
		if (e && !e->IsDead() && std::find(hit.begin(), hit.end(), e) == hit.end()) hit.push_back(e);
	};
	bool anyEnemyEffect = false;
	for (const auto& effect : spec.effects) {
		if (effect.scope == EffectScope::Self) continue;
		anyEnemyEffect = true;
		if (effect.scope == EffectScope::AllEnemies) wide = true;
		for (const auto& e : EnemiesFor(effect, targets, battleScene)) add(e);
	}
	// Cards with hand-written logic have no effect list: whoever they are aimed at gets the effect.
	if (!anyEnemyEffect && spec.effects.empty()) {
		for (const auto& e : targets) add(e);
	}
	return hit;
}

void Demo::IStatementCard::PlayImpactFX(const std::vector<std::shared_ptr<IEnemy>>& hit, bool wide) {
	if (!battleScene || hit.empty()) return;
	if (wide) PlayWideSweep(hit);
	for (const auto& e : hit) battleScene->SpawnCardImpact(GetCardTemplate(), e->GetWorldX(), e->GetWorldY());
}

void Demo::IStatementCard::PlayWideSweep(const std::vector<std::shared_ptr<IEnemy>>& hit) {
	if (!battleScene || hit.empty()) return;
	float minX = hit.front()->GetWorldX(), maxX = minX, sumY = 0.f;
	for (const auto& e : hit) {
		minX = (std::min)(minX, e->GetWorldX());
		maxX = (std::max)(maxX, e->GetWorldX());
		sumY += e->GetWorldY();
	}
	battleScene->SpawnWideCardImpact(GetCardTemplate(), minX, maxX, sumY / static_cast<float>(hit.size()));
}

void Demo::IStatementCard::StartLunge(const std::vector<std::shared_ptr<IEnemy>>& hit, bool wide) {
	if (hit.empty()) return;
	// One strike point per enemy: a card with several targets, or one that hits everyone, visits
	// each of them in turn instead of striking the first and resolving them all at once.
	std::vector<std::pair<float, float>> targets;
	targets.reserve(hit.size());
	for (const auto& e : hit) targets.emplace_back(e->GetWorldX(), e->GetWorldY());

	awaitingImpact = true;
	impactResolved = false;
	const int serial = lungeSerial;
	std::weak_ptr<IStatementCard> weak = std::dynamic_pointer_cast<IStatementCard>(sdlgf::IGameObject::shared_from_this());
	battleScene->StartCardLunge(weak, targets,
		[weak, serial, hit, wide](size_t index) { // the card reached enemy `index`
			auto self = weak.lock();
			if (!self || self->lungeSerial != serial || !self->awaitingImpact) return;
			if (index < hit.size()) {
				if (wide && index == 0) self->PlayWideSweep(hit);
				self->PlayImpactFX({ hit[index] }, false);
			}
			// The card's logic lands on the last target, so nothing dies before the ghost gets there.
			if (index + 1 >= hit.size()) {
				self->awaitingImpact = false;
				self->impactResult = self->ExecuteNow(false, false);
				self->impactResolved = true;
			}
		},
		[weak, serial]() { // back home
			auto self = weak.lock();
			if (!self) return;
			self->flightHidden = false;
			self->TriggerExecuteGlow();
		});
}

void Demo::IStatementCard::TriggerPlacedPing() {
	pingActive = true;
	pingProgress.Snap(0.f);
	pingProgress.Start(1.f, 320.f, sdlgf::ease::OutCubic);
}

void Demo::IStatementCard::TriggerExecuteGlow() {
	glow.Snap(1.f);
	glow.Start(0.f, 520.f, sdlgf::ease::OutQuad);
}

void Demo::IStatementCard::DrawHighlights(unsigned long long deltaTime) {
	pingProgress.Update(deltaTime);
	glow.Update(deltaTime);
	if (pingActive && pingProgress.IsDone()) pingActive = false;
	const bool glowing = glow.Value() > 0.01f;
	if (!pingActive && !glowing) return;
	if (!trigger) return;

	const float x = trigger->GetWorldX() - trigger->GetOriginX();
	const float y = trigger->GetWorldY() - trigger->GetOriginY();
	const float w = trigger->GetWidth(), h = trigger->GetHeight();
	const sdlgf::Color base = CardFX::FaceColor(GetCardTemplate()) & 0x00FFFFFF;
	auto ring = [&](float grow, int alpha, sdlgf::Color rgb) {
		if (alpha <= 0) return;
		const sdlgf::Color c = (rgb & 0x00FFFFFF) | (static_cast<sdlgf::Color>((std::min)(alpha, 255)) << 24);
		graphicsDevice->DrawRectangle(*camera, x - grow, y - grow, w + 2.f * grow, h + 2.f * grow, c, false);
	};

	graphicsDevice->SetAlphaBlending(true);
	if (glowing) {
		const float g = glow.Value();
		// A white wash over the face first, then the coloured edge fading outwards.
		graphicsDevice->DrawRectangle(*camera, x, y, w, h, COLOR_ARGB(static_cast<int>(110.f * g), 255, 255, 255), true);
		for (int k = 1; k <= 6; ++k) ring(static_cast<float>(k), static_cast<int>(230.f * g / k), base);
	}
	if (pingActive) {
		const float p = pingProgress.Value();
		ring(2.f + 12.f * p, static_cast<int>(200.f * (1.f - p)), base);
		ring(3.f + 12.f * p, static_cast<int>(120.f * (1.f - p)), 0xFFFFFFFF);
	}
	graphicsDevice->SetAlphaBlending(false);
}

void Demo::IStatementCard::ResetExecution() {
	isDone = false;
	stepsDone = 0;
	awaitingImpact = false;
	impactResolved = false;
	++lungeSerial;
}

void Demo::IStatementCard::Resolve() {
	ApplyEffects();
}

void Demo::IStatementCard::CollectProjectedSteps(VirtualBattleState& state) {
	for (int i = 0; i < spec.repeat; ++i) {
		ProjectEffects(state);
	}
}

void Demo::IStatementCard::ApplyEffects() {
	const auto targets = GetTargetEnemies();
	for (const auto& effect : spec.effects) {
		if (effect.scope == EffectScope::Self) {
			if (!owner || effect.kind != CardEffect::Kind::Modifier) continue;
			if (effect.stacking) owner->AddStackingModifier(effect.modifier, effect.turns, effect.value, true);
			else owner->AddModifier(effect.modifier, effect.turns, effect.value, true);
			continue;
		}
		for (const auto& enemy : EnemiesFor(effect, targets, battleScene)) {
			if (enemy->IsDead()) continue;
			if (effect.kind == CardEffect::Kind::Damage) {
				if (owner) owner->DealDamage(enemy.get(), effect.damage);
			}
			else if (effect.stacking) {
				enemy->AddStackingModifier(effect.modifier, effect.turns, effect.value, false);
			}
			else {
				enemy->AddModifier(effect.modifier, effect.turns, effect.value, false);
			}
		}
	}
}

void Demo::IStatementCard::ProjectEffects(VirtualBattleState& state) {
	const auto targets = GetTargetEnemies();
	for (const auto& effect : spec.effects) {
		if (effect.scope == EffectScope::Self) {
			// Only an attack buff changes how much damage lands on the enemies.
			if (effect.kind == CardEffect::Kind::Modifier && effect.modifier == ModifierType::BuffDamage) {
				state.player.buffDamage += effect.value;
			}
			continue;
		}
		for (const auto& enemy : EnemiesFor(effect, targets, battleScene)) {
			if (effect.scope == EffectScope::AllEnemies && enemy->IsDead()) continue;
			if (effect.kind == CardEffect::Kind::Damage) {
				state.SimulateDamage(enemy.get(), effect.damage);
			}
			else {
				state.SimulateEnemyModifier(enemy.get(), effect.modifier, effect.value, effect.turns);
			}
		}
	}
}
