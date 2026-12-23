// COUPE 98 v0.28 - what a match is made of, counted (FPFMatch::Life28), for the question of what would make it more fun
#pragma once
#include "CoreMinimal.h"
#include "PFMatch.h"

struct FPFMatch::FLife28
{
	double Ph[8] = {}, Opening = 0, Real = 0;           // real seconds: by phase, the walk-out, all of it
	double Mine = 0, Theirs = 0, Loose = 0, OnMe = 0;   // open play: who has it; the pad's man himself
	int64 Spells = 0, Pressed = 0, Kicked = 0, Lost = 0, Short = 0; double SpellT = 0, RoomIn = 0;   // the pad's man with it: how often, an opponent within 3 m as he gets it, how it ends, spells under 0.6 s
	int64 Turn = 0, Switches = 0, Passes = 0, PassOK = 0, Tackled = 0, Nicked = 0, Beat = 0, ShotsMe = 0, ShotsTh = 0, GoalsMe = 0, GoalsTh = 0; double Box = 0, Third = 0;
	double GapT = 0; int64 Gaps = 0, LongGaps = 0; double GapSum = 0;   // seconds between his spells on the ball
	int32 PrevOwner = -1, PrevTeam = -1, PrevHuman = -1; double Now = 0; bool bIn = false;
};
