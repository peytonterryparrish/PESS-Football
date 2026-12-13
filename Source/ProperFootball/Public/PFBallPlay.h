// Proper Football v0.18 match-ball (PFBallPlay.cpp): the ball in the net, short taps, strikes that meet the ball on the
// drawn contact frame, and crosses met by a header. Each is a ship-state feature (on; -pfno<name> turns it off, -pfv016 all).
#pragma once

#include "CoreMinimal.h"

namespace PFBallPlay
{
	bool NetKeep();       // -pfnonetkeep: after a goal the ball stays in the net (the back, roof and side netting soak it up)
	bool TapPass();       // -pfnotappass: a tap of A finds the close team-mate the stick points at
	bool StrikeSync();    // -pfnostrikesync: every kick leaves the boot (head) on its drawn contact frame; first-time strikes are timed to the ball
	bool CrossHead();     // -pfnocrosshead: the man a cross is for attacks it at head height; B heads it at goal first time, A heads it on
	bool CrossDirect();   // -pfnocrossdirect: crosses are lower and quicker, aimed between the six-yard box and the penalty spot
}

void PFTapPassTests();    // -pfpasstest part F: taps to a team-mate 5, 8 and 12 m away (PFTAP lines)
void PFHandsOffTests();   // -pfhandsofftest: no button pressed, the pad's side strikes nothing (PFHANDS lines, PFControl.cpp)
void PF24Tests(const FString& Which);   // -pf24test=onevone|cross|aim|loose|all: the keeper off his line and on crosses, aimed shots, loose balls (PF24 lines, PFTest24.cpp)
void PFSyncTests();       // -pfsynctest: the gap between each kick's drawn contact frame and the ball leaving, in ms (PFSYNC lines)
void PFCrossTests(bool bSetPieces);   // -pfattacktest / -pfsetpiecetest: crosses into the box - met by a head or a foot, headers on target, goals (PFXSTAT)
int32 PFNetTests();       // -pfballtest: shots into the net stay there, shots off the woodwork come back out (PFBALL lines; returns failures)
void PFBallPlayReport(const TCHAR* Tag);
void PFBallPlayRun(const FString& Which);   // -pfballplay=tap|sync|cross|setpiece|net: one part on its own   // the kick-timing, net and cross tallies so far (then cleared)
