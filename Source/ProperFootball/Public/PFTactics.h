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

enum class EPFRole : uint8;
struct FPFTeamSetup;

namespace PFTactics
{
	// where a man plays, from his role and his place in the formation (the match's EAtkKind follows it)
	enum EPlace : uint8 { PL_GK, PL_CB, PL_FB, PL_WB, PL_DM, PL_CM, PL_WM, PL_AM, PL_WF, PL_ST };
	constexpr int32 NumDials = 8;   // line, press, width, passing, tempo, men forward, trap, win it back
	struct FStyle { const TCHAR* Name; const TCHAR* Note; FPFTactics T; };
	struct FForm { const TCHAR* Name; TArray<FVector2D> Slots; TArray<EPFRole> Roles; };

	const TCHAR* DialName(int32 D); const TCHAR* DialWord(int32 D, int32 V); const TCHAR* DialHelp(int32 D);
	int32 DialMax(int32 D); uint8 DialGet(const FPFTactics& T, int32 D); void DialSet(FPFTactics& T, int32 D, int32 V);
	const TArray<FStyle>& Styles(); int32 StyleOf(const FPFTactics& T);          // -1: his own mix
	const TArray<FForm>& Forms(); const FForm* FindForm(const FString& Name); FString NextForm(const FString& Name, int32 D);
	EPlace PlaceOf(EPFRole Role, FVector2D Slot); const TCHAR* PlaceName(EPlace P);
	const TCHAR* AttWord(EPlace P, int32 V); const TCHAR* DefWord(EPlace P, int32 V);   // "" = not offered there
	uint8 NextOrder(EPlace P, bool bAtt, uint8 V, int32 D); FPFOrders Legal(EPlace P, FPFOrders O);
	void OfNation(const FString& Id, FPFTeamSetup& T); FString NationNote(const FString& Id); int32 NumNations();
	const TCHAR* ShapeOf(const FString& Id);   // the formation that side really used that summer (nullptr: as its squad file says)
	FString ToText(const FPFTactics& T, const FPFOrders O[11]); bool FromText(const FString& S, FPFTactics& T, FPFOrders O[11]);
	void SelfTest();
}
