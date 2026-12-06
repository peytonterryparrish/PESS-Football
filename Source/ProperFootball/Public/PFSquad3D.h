// v0.14 team management in 3D (the owner's pick of the 15 mock-ups: "02 behind the goal"): a pixel pitch seen from behind
// the keeper's goal, with a plain pixel stadium in the chosen nation's colours whose main stand holds up its flag. Drawn
// once on the CPU at 640x360 (the menus' pixel grid, scaled 3x with nearest filtering) and redrawn when the nation or its
// kit changes; the stickers are drawn over it at the points this camera projects. Tools/wc98/ui/squad_mockups.py draws
// the same scene for the mock-ups.
#pragma once
#include "CoreMinimal.h"

struct FPFClub;
class UTexture2D;
class UCanvas;
class UPFFlow;

namespace PFSquad3D
{
	constexpr int32 W = 640, H = 360;
	// the picture: BGRA, OutW x OutH (the painted stadium in the nation's colours, else drawn on the CPU at W x H)
	void Render(const FPFClub& N, TArray<uint8>& OutBGRA, int32& OutW, int32& OutH);
	// a world point (m: x along the pitch toward the far goal, y across, z up) to design units (1920x1080) and depth;
	// false when it is behind the camera
	bool Project(const FVector& P, FVector2D& OutXY, float& OutDepth);
	// v0.18: the point on the grass (z 0) under a screen point in design units (1920x1080); Project's inverse
	FVector Unproject(const FVector2D& XY);
	// a formation spot (x 0 own goal .. 1 their goal, y -1..1 across) on this pitch
	FVector SlotWorld(const FVector2D& Slot01);
	// v0.16: a sticker's height on the pitch in metres (camera.json sticker_h_m, else 7.5)
	float StickerHeight();
	// v0.18: every sticker this tall on screen in design units (camera.json card_h_px, the closer camera's), else 0: as tall as
	// StickerHeight() stands in perspective (v0.16, -pfnoteamcam)
	float CardPx();
	const FString& Dir();                          // v0.18: the stadium's folder (GameData/UI/Squad3D/v18/ or, -pfnoteamcam, GameData/UI/Squad3D/)
	// v0.18 the swap celebration (owner: "If it's an improvement to the team chemistry, it goes boom, and the whole stadium
	// erupts"): Gain = how many chemistry points it went up; the bigger the gain the bigger and longer the show. Skip ends it
	void Erupt(int32 Gain);
	void EruptSkip();
	float EruptK();                                // 0..1 how strong the show is now (0: none)
	float EruptAge();                              // seconds since it started (-1: none running)
	int32 EruptGain();
	// its pictures: Pass 0 behind the stickers (flares and smoke in the stands, the white flash of the boom), Pass 1 in front
	// of them (ticker tape and paper streamers falling from the stands, the kit's colours and white). The floodlights' bang and
	// the crowd on its feet are in DrawLight and the living crowd
	void DrawErupt(UCanvas* C, UPFFlow* Fl, int32 Pass);
	// a cache key for a nation's picture (its id and kit colours: an edited kit redraws it)
	FString KeyOf(const FPFClub& N);

	// ---- v0.16 the living stadium (owner: "make the crowd ... alive, like raising their hands up and then jumping and
	// cheering ... and add dramatic lighting as well, like volumetric lighting to make it feel 3D, but it's technically 2D").
	// The painted stadium in the kit's colours is graded by its floodlights (stadium_light.png) once per kit; its fans
	// (stadium_crowd.png) are moved in pixel steps into one texture ~12 times a second: a hands-up wave round the bowl,
	// then the stands bounce, then a roar, flags and scarves in the kit's colours, camera flashes.
	// The backdrop to draw at 0,0 - 1920,1080 (its texture name for UPFFlow::DTex), updated when due
	FString Live(UPFFlow* Fl, const FPFClub& N);
	// the floodlights' shafts (stadium_beams.png, three banks breathing and swaying) and the dust drifting in them;
	// additive. bFront: the thin haze and the dust in front of the stickers
	void DrawLight(UCanvas* C, UPFFlow* Fl, bool bFront);
	void DrawFlashes(UCanvas* C, UPFFlow* Fl);    // the camera flashes' glints over everything
	// an additive colour for the canvas from a display (sRGB) colour and a strength: the canvas encodes each shape's
	// linear colour to sRGB and then adds, so this adds about K x A on screen (the glows, the shafts, the sparkles)
	FLinearColor Glow(const FLinearColor& K, float A = 1.f);
	void Cheer(float Seconds);                     // the crowd erupts (a sticker dropped in, the chemistry went up)
	// the crowd on the CPU alone (-pfchemtest, -nullrhi): logs the show's moments, saves the frames to Dir if given; failures
	int32 LiveTest(const FPFClub& N, const FString& Dir);
	// a flat shape on the pitch (world points, z = 0 or near it), projected; one colour a corner (alpha = opacity)
	void GroundPoly(UCanvas* C, UPFFlow* Fl, TArrayView<const FVector> P, TArrayView<const FLinearColor> Col, bool bAdditive);
	// a ribbon on the pitch from A to B, Wm metres wide, its edges fading to Edge (a glow when additive)
	void GroundRibbon(UCanvas* C, UPFFlow* Fl, const FVector& A, const FVector& B, float Wm, const FLinearColor& Mid, const FLinearColor& Edge, bool bAdditive);
}
