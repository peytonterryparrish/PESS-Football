// v0.13 COUPE: one of the 32 nations through the 1998 shape of tournament - eight groups of four, the last sixteen, quarter-finals,
// semi-finals, the final. Your matches are played; the others are worked out from the sides' ratings. Draws in the knockout
// rounds go to penalties (a small game of its own). Saved in Saved/pf_cup.txt after every round.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFWorld.h"
#include "PFCup.generated.h"

class UCanvas;
class UPFFlow;
struct FPFPadState;

enum class EPFCupScreen : uint8 { Start, Pick, Groups, Bracket, Pens, Trophy, Out };

UCLASS()
class PROPERFOOTBALL_API UPFCup : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UPFCup* Get(const UObject* Ctx);
	void Enter(bool bInternational = false);   // v0.15: the International Cup plays your My Nation side (its own save)
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C);
	void TestAt(int32 What);                 // -pfmenushots: 0 groups, 1 bracket, 2 penalties, 3 trophy (never saved)
	void SelfTest();                         // -pfcuptest: many whole cups, every table and bracket checked
	void KickBackTest();                     // v0.18 (in -pfcuptest): B / Esc on the kick-off screen goes back (friendly, Coupe, My Nation)
	EPFCupScreen Screen = EPFCupScreen::Start;
	bool bIntl = false;                      // v0.15 INTERNATIONAL CUP: My Nation's eleven in the kit nation's place, prize money
	int32 Sel = 0;

private:
	struct FGame { int32 A = -1, B = -1, Ga = -1, Gb = -1, Pa = -1, Pb = -1; bool Played() const { return Ga >= 0; } int32 Win() const { return Ga != Gb ? (Ga > Gb ? A : B) : (Pa >= Pb ? A : B); } };
	struct FRow { int32 N = 0, P = 0, W = 0, D = 0, L = 0, F = 0, Ag = 0; int32 Pts() const { return W * 3 + D; } };
	int32 You = -1, Round = 0;               // 0..2 group days, 3 last sixteen, 4 quarter-finals, 5 semi-finals, 6 final, 7 over
	TArray<FGame> G[7];                      // the games of each round
	uint64 Seed = 1;
	bool bLoaded = false, bNoSave = false, bYouOut = false;
	int64 Earned = 0;                        // v0.15: francs this cup has paid you
	FString LastPay;                         // what the last match paid, for the screens
	float ShowT = 0.f, SureT26 = -1.f; bool bPens26 = false, bLocked26 = false;   // v0.26: a shoot-out under way (saved kick by kick)

	// the shoot-out
	int32 PA = -1, PB = -1; TArray<int32> Kick[2]; int32 Turn = 0; float Bar = 0.f, BarV = 1.1f, PenT = 0.f; int32 PenState = 0, Aim = 1, Dive = 1, KeeperSide = 1, ShotSide = 1; bool bScored = false; bool bYouA = true; int32 PenScore[2] = { 0, 0 };

	UPFFlow* F() const;
	void Load(); void Save(); void New(int32 Nation);
	TArray<FRow> Table(int32 Group) const;
	void Sim(FGame& M, bool bKnock);
	void FinishRound();
	FGame* YourGame();
	void PlayYours();
	void StartPens(int32 A, int32 B); void TickPens(float Dt, const FPFPadState& Pad); void DrawPens(UCanvas* C);
	static bool Pens31(); static float PenRun31(); void DrawPens31(UCanvas* C, bool bYours, bool bOver);   // v0.31 (PFPens31.cpp)
	bool PensOver(int32& Wa, int32& Wb) const;
	FString RoundName(int32 R) const;
	FString Nm(int32 i) const;               // v0.15: a side's name (yours in the International Cup)
	FString Sh(int32 i) const;
	FString File() const;
	void Leave();                            // back to the main menu, or to My Nation from the International Cup
	void Pay(int64 F, bool bQuit, int32 For, int32 Against);
	int32 Champion() const { return G[6].Num() && G[6][0].Played() ? G[6][0].Win() : -1; }
};
