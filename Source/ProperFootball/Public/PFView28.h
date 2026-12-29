// COUPE 98 v0.28 - fifteen views from somewhere else (behind the goal, straight down, the corner flag, the other side ..).
// A view is its own ground projection put in FPFMatch::Proj, so the camera's follow, the stick and the drawing work in it
// unchanged, plus a perspective divide: a point p pixels under the focus is drawn at p / (1 - Persp * p), and everything
// standing there at 1 / (1 - Persp * p) of its size. Uprights stay upright (a camera with a shift lens), as the men are
// drawings that stand up. The stands are the same model, built once more for the way the view looks (FPFStadium3D::BuildView).
#pragma once

#include "CoreMinimal.h"

struct FPFView28
{
	const TCHAR* Name; const TCHAR* Say;
	uint8 Aim;        // 0 a fixed way (Yaw from +x, 90 = north), 1 turned with the way your side attacks (0 = up the screen), 2 a camera on a fixed spot that turns, 3 behind your man
	float Yaw;
	float S;          // pixels a metre at the focus, at 1080p
	float K;          // how much of a metre going away is seen: height over distance
	float D;          // metres from the focus (0: no perspective)
	float Man;        // a man's height in pixels at the focus
	float Cy;         // where the focus sits down the screen
	float LimX, LimY; // how far from the middle the focus goes (metres)
	float Lead;       // metres ahead of the ball, toward the goal attacked
	float Speed;      // the follow's spring
	float EyeX, EyeY, EyeZ;   // Aim 2
};
namespace PFView28
{
	static constexpr int32 Num = 16;      // the fifteen, and the board of the mouse game (the last)
	static constexpr int32 Mouse = 16;    // v0.29: from here on the boards of the mouse game, all of them the whole pitch
	static constexpr int32 Boards = 3, All = Mouse + Boards - 1;
	static constexpr int32 Arcade = All + 1, Pro = All + 2, Tactic = All + 3, Draw = All + 4, Max = All + 4;   // v0.35: the game modes' own
	inline bool Board(int32 N) { return N >= Mouse && N <= All; }
	const FPFView28& Get(int32 N);        // 1 .. All
}

// the view as it is this frame
struct FPFViewNow
{
	int32 N = 0;                          // 0: the game's own picture
	FVector2D H = FVector2D(0, 1);        // the way it looks, on the ground
	float Persp = 0.f;                    // per pixel at 1080p
	float Cy = 0.5f;
	float Yaw = 90.f;                     // degrees
	bool bTurn = false;                   // the stands' model is turned half round (it has no tall stand on its near side)
};
