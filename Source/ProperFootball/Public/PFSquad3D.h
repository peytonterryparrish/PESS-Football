// v0.14 team management in 3D (the owner's pick of the 15 mock-ups: "02 behind the goal"): a pixel pitch seen from behind
// the keeper's goal, with a plain pixel stadium in the chosen nation's colours whose main stand holds up its flag. Drawn
// once on the CPU at 640x360 (the menus' pixel grid, scaled 3x with nearest filtering) and redrawn when the nation or its
// kit changes; the stickers are drawn over it at the points this camera projects. Tools/wc98/ui/squad_mockups.py draws
// the same scene for the mock-ups.
#pragma once
#include "CoreMinimal.h"

struct FPFClub;
class UTexture2D;

namespace PFSquad3D
{
	constexpr int32 W = 640, H = 360;
	// the picture: BGRA, OutW x OutH (the painted stadium in the nation's colours, else drawn on the CPU at W x H)
	void Render(const FPFClub& N, TArray<uint8>& OutBGRA, int32& OutW, int32& OutH);
	// a world point (m: x along the pitch toward the far goal, y across, z up) to design units (1920x1080) and depth;
	// false when it is behind the camera
	bool Project(const FVector& P, FVector2D& OutXY, float& OutDepth);
	// a formation spot (x 0 own goal .. 1 their goal, y -1..1 across) on this pitch
	FVector SlotWorld(const FVector2D& Slot01);
	// a cache key for a nation's picture (its id and kit colours: an edited kit redraws it)
	FString KeyOf(const FPFClub& N);
}
