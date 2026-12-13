#pragma once
#include "CoreMinimal.h"
struct FPFSpriteSet;

// v0.21.3 (PFRun22.cpp): the strides, strikes and the steps between standing and running of the player_run22 sheet
namespace PFRun22
{
	bool Strides(); bool Shots(); bool StopGo(); bool Passes(); bool Heads(); bool Any();
	FName Cycle(const FPFSpriteSet& S, FName Nm);   // "run" -> "run22" and so on, when the sheet has it
	bool IsStrike(FName Take);
	FName Strike(const FPFSpriteSet& S, FName Take, float T, float E, bool bStand, bool& bDone);
	FName Stand(const FPFSpriteSet& S, int32 Idx, float Tm, bool bNear);   // how he stands in open play (NAME_None: as before)
	FName Trap(const FPFSpriteSet& S, float T, bool bStand);   // the first touch (NAME_None: over, or not drawn)
	float StrikeLen(float E);
	constexpr float GoLen = 0.40f, StopLen = 0.46f;
}

// v0.23 the play test of v0.22.0 (PFRun23.cpp)
namespace PFRun23 { bool KeeperOut(); bool HeadWait(); bool SpCam(); bool Icept(); float CupLevel(int32 Round); }
