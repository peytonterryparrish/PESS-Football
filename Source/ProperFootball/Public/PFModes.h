// BONJOUR FOOTBALL 98 v0.35 - THE SEVEN GAME MODES: the screen they are picked on, their ladders, runs and saves, and what is drawn over their matches.
//   1 ARCADE FOOTBALL  2 BE A PRO  3 THE MANAGER  4 SCORE MATCH  5 TOP GOAL  6 TACTICIAN  7 SUPER STRIKERS
// The match's side of them is PFMode35.cpp (FPFMatch, Setup.Mode35). Saved in Saved/pf_modes.txt and Saved/pf_manager.txt.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFWorld.h"
#include "PFModes.generated.h"

class UCanvas;
class UPFFlow;
struct FPFPadState;
struct FPFPadInput;

enum class EPFModeScreen : uint8 { Pick, Nation, Tour, Result, ProNew, ProHub, ProPerk, ProOver, MgrHub, MgrSquad, MgrScout, MgrMatch, MgrNews, MgrOver };

UCLASS()
class PROPERFOOTBALL_API UPFModes : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UPFModes* Get(const UObject* Ctx);
	void Enter();
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C);
	bool MatchTick(const FPFPadState& Pad, float Dt, FPFMatch& M);                      // before the match moves: true, the mouse is this mode's own
	void MatchPad(const FPFPadState& Pad, float Dt, FPFMatch& M, FPFPadInput& In);     // the pad as this mode reads it
	void MatchDraw(UCanvas* C, const FPFMatch& M);
	void OpenMode(int32 Mode); void StartTour();
	void Test(const FString& What);          // -pfmodetest=<what>: plays by itself, never saved
	void TestPro();
	EPFModeScreen Screen = EPFModeScreen::Pick;
	int32 Sel = 0, Mode = 0;
	bool bNoSave = false;

private:
	UPFFlow* F() const;
	bool bLoaded = false; float T = 0.f;
	void Load(); void Save(); FString File() const;
	void Move(int32& S, int32 N, const FPFPadState& Pad, int32 Cols = 1); void Go(EPFModeScreen S, int32 At = 0) { Screen = S; Sel = At; T = 0.f; }
	void Button(UCanvas* C, const FString& S, float X, float Y, float W, float H, int32 Idx, bool bOn = true, float Px = 34.f); void Lines(UCanvas* C, const FString& S, float X, float Y, float W, float Px, FLinearColor Col);
	void Bar(UCanvas* C, float X, float Y, float W, float H, float V, FLinearColor Col); void Card(UCanvas* C, int32 i, float X, float Y, float W, float H, bool bS);
	void LineU(UCanvas* C, FVector2D A, FVector2D B, FLinearColor Col, float W); void Tri(UCanvas* C, FVector2D A, FVector2D B, FVector2D D, FLinearColor Col);
	// ---- the ladder that arcade, score match, top goal, tactician and super strikers share: seven nations, each better than the last, then a harder cup
	struct FTour { int32 Nat = -1, Stage = 0, Cups = 0, P = 0, W = 0, GF = 0, GA = 0, Best = 0; }; FTour Tour[8]; int32 LastRes = 0, LastFor = 0, LastAg = 0; bool bCupWon = false;
	int32 Rival(const FTour& O, int32 Stage) const; void DrawNation(UCanvas* C); void DrawTour(UCanvas* C); void DrawResult(UCanvas* C); void Play35(const FPFMatchSetup& S);
	// ---- the matches' own controls and pictures
	float HoldT = 0.f, AimX = 0.f, AimZ = 0.9f, AimT = 0.f; bool bHold = false, bShooting = false; int32 DragFrom = -1; FVector2D DragAt = FVector2D::ZeroVector, MouseG = FVector2D::ZeroVector; bool bPadAim = false; float SkipT = 0.f;
	void TopTick(const FPFPadState& Pad, float Dt, FPFMatch& M); void TacTick(const FPFPadState& Pad, float Dt, FPFMatch& M); void TopDraw(UCanvas* C, const FPFMatch& M); void TacDraw(UCanvas* C, const FPFMatch& M); void TsuDraw(UCanvas* C, const FPFMatch& M); void CutDraw(UCanvas* C, const FPFMatch& M); void ProDraw(UCanvas* C, const FPFMatch& M);
	void BigMan(UCanvas* C, const FPFTeamSetup& Side, const FPFPlayerSetup& Who, int32 Pose, float X, float Y, float K, bool bKeeper, bool bFlip = false, float A = 1.f); void Face(UCanvas* C, const FString& Key, float X, float Y, float W, float H);
	// ---- BE A PRO (PFModePro.cpp): one man, cup after cup, a card after every win; when the lives are gone the run is over and he starts again a little better
	struct FPro { bool bOn = false; int32 Nat = 0, Role = 1, Num = 10, Game = 0, Year = 1998, Lives = 2, Goals = 0, Assists = 0, P = 0, W = 0, Cups = 0, Look = 0; FString Name = TEXT("YOU"); FPFStats S; TArray<int32> Perks; } Pro;
	int32 Legacy = 0, ProRuns = 0, ProBest = 0, ProCups = 0; TArray<int32> Up = { 0, 0, 0, 0, 0, 0 }; TArray<int32> Offer = { -1, -1, -1 }; int32 OppA = -1, OppB = -1, Bet = 0; bool bLastWon = false; float LastRating = 6.f; int32 LastG = 0, LastA = 0, Earned = 0; FString ProName = TEXT("BONJOUR"); int32 ProRole = 1, ProNat = 8;
	void ProTick(const FPFPadState& Pad); void ProDrawMenu(UCanvas* C); void ProBegin(); void ProPlay(bool bHard); void ProDeal(); void ProTake(int32 i); void ProPaths(); void ProAfter(const FPFMatch& M); bool HasPerk(int32 K) const { return Pro.Perks.Contains(K); } int32 PerkN(int32 K) const { int32 N = 0; for (int32 V : Pro.Perks) N += V == K; return N; }
	// ---- THE MANAGER (PFModeMgr.cpp)
	struct FMan { FString Name, Pic; int32 Age = 20, Ovr = 60, Pot = 70, Role = 2, Caps = 0, Goals = 0, Fit = 100, Form = 0, Seen = 3, Id = 0; bool bXI = false, bIn = true; };
	struct FEvt { int32 Min = 0, Side = 0, Kind = 0; FString S; };   // 0 talk, 1 goal, 2 chance, 3 card
	struct FMgr { bool bOn = false; int32 Nat = 0, Year = 1998, Half = 1, Trust = 55, Cups = 0, Finals = 0, Points = 3, Focus = 0, Shape = 0, Mind = 1, P = 0, W = 0, D = 0, L = 0, QP = 0, QN = 0, NextId = 1000, Stage = -1; bool bQual = true; TArray<int32> Rate; TArray<FMan> Men, Kids; TArray<FString> News; } Mg;
	int32 MgBest = 0, MgOpp = 0, MgKind = 0, MgMin = 0, MgSubs = 3, SwapA = -1; TArray<int32> MgS = { 0, 0 }; TArray<int32> MgShots = { 0, 0 }; TArray<int32> MgPens = { 0, 0 }; float MgT = 0.f, MgSpeed = 1.f, MgBallX = 0.f, MgBallY = 0.f, MgBx = 0.f, MgBy = 0.f, MgShow = 0.f, MgPoss = 0.5f; bool bMgRun = false, bMgEnd = false, bMgHalf = false; TArray<FEvt> MgLog; TArray<int32> MgXI; PF::FRng Rng;
	void MgrTick(float Dt, const FPFPadState& Pad); void MgrDraw(UCanvas* C); void MgrBegin(int32 Nat); void MgrSave(); void MgrLoad(); void MgrAuto(); int32 MgrOvr() const; void MgrNextMatch(); void MgrKick(); void MgrMinute(); void MgrFinish(); void MgrYear(); void MgrScout(int32 What); void MgrTrain(); FString MgrSay(int32 Kind, int32 Side, const FString& Who); FMan MgrKid(); FString MgrOccasion() const; void MgrSort(); void MgrNote(const FString& S) { Mg.News.Insert(S, 0); if (Mg.News.Num() > 8) Mg.News.SetNum(8); }
};
