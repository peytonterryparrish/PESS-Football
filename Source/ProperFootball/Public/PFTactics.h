// Proper Football v0.19 - how a side plays: the team's tactics and what each man is told to do (PFTeamBrain.cpp reads them
// in the match, PFTactics.cpp has the names, the presets, the nations' styles and the save text).
#pragma once

#include "CoreMinimal.h"

// what one man is told. Two orders, each 0..3; 1 is "as the team plays" (the words are in PFTactics::AttWord / DefWord and
// depend on where he plays: a full-back's 2 is BOMB ON, a striker's is RUN IN BEHIND)
struct FPFOrders
{
	uint8 Att = 1, Def = 1;
	bool operator==(const FPFOrders& O) const { return Att == O.Att && Def == O.Def; }
};

// the team's dials: each 0..4, 2 is the middle
struct FPFTactics
{
	uint8 Style = 0;       // the preset it was set from (PFTactics::Styles), 255 = the player's own mix
	uint8 Line = 2;        // the back line: DEEP .. HIGH
	uint8 Press = 2;       // STAND OFF .. HUNT IT
	uint8 Width = 2;       // NARROW .. WIDE (on the ball)
	uint8 Direct = 2;      // SHORT .. DIRECT passing
	uint8 Tempo = 2;       // PATIENT .. QUICK
	uint8 Bodies = 2;      // men sent forward: FEW .. MANY
	bool bTrap = false;    // the line steps up together as the pass is played (offside trap)
	bool bCounterPress = false;   // the nearest men hunt the ball for four seconds after losing it
	static float K(uint8 V) { return (float(FMath::Min<uint8>(V, 4)) - 2.f) * 0.5f; }   // -1 .. 1
};
