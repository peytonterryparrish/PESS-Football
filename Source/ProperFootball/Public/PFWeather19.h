// COUPE 98 v0.19 - weather that lives in the ground instead of on the glass (switch weather19; off: UPFFlow::CWeather as before).
//
// Under: after the stands, before anyone on the pitch: wet grass, puddles the players darken, splashes and rings; snow on the
// grass with a ridge along every line and the players' prints in it; cloud shadows; far mist. Over: after the near side,
// before the marks over the players and the HUD: rain in three depths, snowflakes in three depths, drifting fog banks.
// Everything is drawn at half a sprite pixel, locked to the world or scrolled in whole pixels. No new art file.
#pragma once

#include "CoreMinimal.h"
#include "PFCore.h"

class UCanvas;

namespace PFWeather19
{
	struct FView
	{
		UCanvas* C = nullptr;
		const FPFProjection* Pv = nullptr;       // heights already scaled
		FVector2D TL = FVector2D::ZeroVector;    // the view's top left, atlas pixels
		float Zoom = 1.f, SpriteScale = 1.f;
		int32 Weather = 0;                       // 0 dry, 1 rain, 2 snow, 3 fog, 4 overcast
		FString Stage;                           // Daylight, Sunset, Floodlit_Night
		float Time = 0.f;                        // real seconds
		TArray<FVector2D> Feet;                  // everybody on the pitch, metres, always in the same order
		FVector Ball = FVector::ZeroVector;
		float Persp = 0.f; FVector2D VC = FVector2D::ZeroVector;   // v0.31: the cameras with depth (0: none)
		bool bBoard = false;                     // v0.29: drawn on the mouse game's own ground, which has its cloud shade
	};
	bool On();
	void Under(const FView& V);
	void Over(const FView& V);
}
