#include "pch.h"
#include "CardFlightFX.h"
#include <algorithm>

void Demo::CardFlightFX::Add(Flight flight)
{
	Active a;
	a.fromX = a.x = flight.x;
	a.fromY = a.y = flight.y;
	a.flight = std::move(flight);
	flights.push_back(std::move(a));
}

void Demo::CardFlightFX::Update(unsigned long long deltaTime)
{
	const float dt = static_cast<float>(deltaTime);
	// Callbacks may Add() flights, which can reallocate: index, never hold references across them.
	for (size_t i = 0; i < flights.size(); ++i) {
		if (flights[i].waitedMs < flights[i].flight.delayMs) {
			flights[i].waitedMs += dt;
			continue;
		}
		flights[i].legMs += dt;
		while (i < flights.size() && flights[i].index < flights[i].flight.segments.size()) {
			Active& a = flights[i];
			const Segment& seg = a.flight.segments[a.index];
			const float t = seg.durMs <= 0.f ? 1.f : std::min(1.f, a.legMs / seg.durMs);
			const float e = seg.ease ? seg.ease(t) : t;
			a.x = a.fromX + (seg.x - a.fromX) * e;
			a.y = a.fromY + (seg.y - a.fromY) * e;
			a.alpha = a.fromAlpha + (seg.alpha - a.fromAlpha) * t;
			a.rot = a.fromRot + (seg.rotation - a.fromRot) * e;
			a.scale = a.fromScale + (seg.scale - a.fromScale) * e;
			if (t < 1.f) break;
			// Leg done: carry on from here, spill any leftover time into the next leg.
			const float leftover = a.legMs - seg.durMs;
			a.fromX = seg.x; a.fromY = seg.y; a.fromAlpha = seg.alpha; a.fromRot = seg.rotation; a.fromScale = seg.scale;
			a.legMs = std::max(0.f, leftover);
			auto onEnd = seg.onEnd;
			++a.index;
			if (onEnd) onEnd();
		}
	}
	flights.erase(std::remove_if(flights.begin(), flights.end(),
		[](const Active& a) { return a.index >= a.flight.segments.size(); }), flights.end());
}

void Demo::CardFlightFX::Draw(sdlgf::GraphicsDevice* gd, const sdlgf::Camera& camera, unsigned long long deltaTime)
{
	if (flights.empty()) return;
	if (!frame) frame = CardFrame::Get(gd);
	gd->SetAlphaBlending(true);
	for (auto& a : flights) {
		if (a.waitedMs < a.flight.delayMs || a.alpha <= 0.01f) continue;
		const int alpha = static_cast<int>(std::clamp(a.alpha, 0.f, 1.f) * 255.f);
		if (a.flight.texture) {
			if (!a.sprite) {
				a.sprite = std::make_shared<sdlgf::StaticSprite>(a.flight.texture);
				a.sprite->SetOrigin(a.flight.width / 2.f, a.flight.height / 2.f);
			}
			a.sprite->Begin();
			a.sprite->SetRotation(a.rot);
			a.sprite->SetScale(a.scale, a.scale);
			a.sprite->SetPosition(std::round(a.x + a.flight.width / 2.f), std::round(a.y + a.flight.height / 2.f));
			a.sprite->SetColor(COLOR_ARGB(alpha, 255, 255, 255));
			a.sprite->Draw(camera, deltaTime);
			a.sprite->End();
			continue;
		}
		frame->Draw(camera, deltaTime, std::round(a.x), std::round(a.y), a.flight.face, a.flight.name,
			a.flight.inputs, a.flight.cost, 2.f, COLOR_ARGB(alpha, 255, 255, 255));
	}
	gd->SetAlphaBlending(false);
}

void Demo::CardFlightFX::RenderFace(sdlgf::GraphicsDevice* gd, Flight& flight)
{
	try {
		auto frame = CardFrame::Get(gd);
		const float w = std::ceil(frame->MeasureWidth(flight.name, flight.inputs, 2.f));
		const float h = CardFrame::Height(2.f);
		auto tex = std::make_shared<sdlgf::Texture>(gd);
		tex->CreateRenderTarget(static_cast<UINT>(w), static_cast<UINT>(h));
		gd->SetRenderTarget(tex.get());
		gd->SetViewport(0, 0, static_cast<int>(w), static_cast<int>(h));
		gd->ResetVirtualTransform();
		gd->SetAlphaBlending(false);
		gd->SetScissorTest(false);
		gd->Clear(0x00000000);
		if (gd->BeginDraw()) {
			// A camera centred on the texture's middle puts world (0, 0) on its top-left corner.
			sdlgf::Camera cam(static_cast<int>(w), static_cast<int>(h));
			cam.SetPosition(w / 2.f, h / 2.f);
			cam.Update();
			CardFrame::FlushCollected();
			frame->Draw(cam, 0, 0.f, 0.f, flight.face, flight.name, flight.inputs, flight.cost, 2.f);
			gd->EndDraw();
		}
		gd->RestoreRenderTarget();
		flight.texture = std::move(tex);
		flight.width = w;
		flight.height = h;
	}
	catch (const std::exception&) {
		gd->RestoreRenderTarget();
		flight.texture.reset();
	}
}

void Demo::CardFlightFX::FinishAll()
{
	// Callbacks may add more flights; keep draining until nothing is left.
	for (int guard = 0; guard < 16 && !flights.empty(); ++guard) {
		auto pending = std::move(flights);
		flights.clear();
		for (auto& a : pending) {
			for (size_t i = a.index; i < a.flight.segments.size(); ++i) {
				if (a.flight.segments[i].onEnd) a.flight.segments[i].onEnd();
			}
		}
	}
	flights.clear();
}
