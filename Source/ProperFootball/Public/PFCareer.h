// Proper Football - career mode screens (endless English pyramid). The model and simulation live in PFCareerData.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFCareerData.h"
#include "PFCareer.generated.h"

class UCanvas;
class UMaterialInterface;
class UPFFlow;
struct FPFPadState;

UENUM()
enum class EPFCScreen : uint8 { Entry, Appointed, Hub, MatchChoice, Squad, PlayerCard, Tactics, Table, Fixtures, Transfers, TransferTarget, Academy, Scouting, Prospects, Club, Offers, Message, History, NewMode, PickClub };

UCLASS()
class PROPERFOOTBALL_API UPFCareer : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UPFCareer* Get(const UObject* Ctx);
	void Enter();
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C, UMaterialInterface* SpriteMat);
	// called by the flow when a career match ends
	void OnMatchDone(const FPFMatch& M, bool bYouth);

	FPFCareerSim Sim;
	bool bLoaded = false;
	EPFCScreen Screen = EPFCScreen::Entry;
	TArray<EPFCScreen> Back;
	int32 Sel = 0, Scroll = 0;
	int32 TableDiv = -1;
	int32 SelPerson = -1;
	int32 TransferDiv = 2, TransferRole = 0, TransferSort = 0;
	int32 BidFeeStep = 0, BidWageStep = 0;
	int32 ScoutSel = 0, RegionSel = 0;
	FString Message;
	EPFCScreen AfterMessage = EPFCScreen::Hub;
	int32 PendingFixture = -1;
	bool bManage = false;
	bool bYouthMatch = false;
	int32 HalfLenSetting = 1;
	int32 ListCount = 0;   // rows on the current list screen (input clamps to it)
	bool bConfirmNew = false;   // v0.9.4: NEW CAREER pressed once over an existing save
	int32 PickLeague = 3;       // v0.11: the career-start club picker's league tab (0 Premier .. 3 League Two)
	bool bPickSquads = true;    // v0.11: the NEW CAREER players choice carried into the club picker
	TArray<int32> PickList() const;   // world club indices of the picker's league, by name

private:
	UPFFlow* F() const;
	void Go(EPFCScreen S, bool bPush = true);
	void Pop();
	void Msg(const FString& Text, EPFCScreen Then = EPFCScreen::Hub);
	void PlayUserMatch(int32 Mode);   // 0 play, 1 manage (watch), 2 instant
	void AdvanceDay();
	void DrawHeader(UCanvas* C, const FString& Title);
	void DrawHub(UCanvas* C);
	// v0.11: cells may carry markup: @pos:N (position tag), @stars:N, @badge:<path>, @form:W|D|L, @up, @down
	void DrawList(UCanvas* C, const FString& Title, const TArray<FString>& Head, const TArray<float>& Cols, const TArray<TArray<FString>>& Rows, const TArray<FLinearColor>& RowCol, float Top = 230.f, const TArray<FString>* RowStyle = nullptr, float RowH = 40.f, bool bSelect = true, float X = 80.f, float W = 1760.f);
	void DrawFixtureCard(UCanvas* C, int32 Fixture, float X, float Y, float W, float H);
	TArray<TPair<TCHAR, FString>> FormOf(int32 Club, int32 N) const;   // last N results: W/D/L and the score
	FString Ordinal(int32 N) const;
	TArray<int32> TransferList() const;
	TArray<int32> SquadList(bool bAcademy) const;
	FString Money(int64 V) const;
	FString Stars(int32 Ovr) const;
	void DrawPersonCard(UCanvas* C, const FPFPerson& P, bool bHidden, float X, float Y, float W = 800.f, float H = 820.f);
	TArray<FString> HubItems() const;
};
