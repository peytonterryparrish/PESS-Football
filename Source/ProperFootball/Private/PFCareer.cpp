#include "PFCareer.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor Gold(1, 0.85f, 0.3f), Pale(0.75f, 0.8f, 0.95f), Dim(0.45f, 0.48f, 0.6f), Good(0.45f, 1.f, 0.55f), Bad(1.f, 0.4f, 0.35f), Blue(0.15f, 0.3f, 0.9f);
	const TCHAR* RoleShort(EPFRole R) { return R == EPFRole::GK ? TEXT("GK") : R == EPFRole::DEF ? TEXT("DF") : R == EPFRole::MID ? TEXT("MF") : TEXT("FW"); }
	const TCHAR* SLOT = TEXT("career");
}

UPFCareer* UPFCareer::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UPFCareer>() : nullptr;
}

UPFFlow* UPFCareer::F() const { return UPFFlow::Get(this); }

void UPFCareer::Enter() { Back.Reset(); Screen = EPFCScreen::Entry; Sel = 0; bConfirmNew = false; }

void UPFCareer::Go(EPFCScreen S, bool bPush)
{
	if (bPush && S != Screen) Back.Add(Screen);
	Screen = S; Sel = 0; Scroll = 0;
}

void UPFCareer::Pop()
{
	if (Back.Num()) { Screen = Back.Pop(); Sel = 0; Scroll = 0; }
	else if (UPFFlow* Fl = F()) Fl->Go(EPFScreen::Main);
}

void UPFCareer::Msg(const FString& Text, EPFCScreen Then) { Message = Text; AfterMessage = Then; Screen = EPFCScreen::Message; }

FString UPFCareer::Money(int64 V) const { return FPFCareerSim::Money(V); }   // v0.9.4: one formatter, shared with the sim's news and bid notes

FString UPFCareer::Stars(int32 Ovr) const
{
	const int32 N = FMath::Clamp((Ovr - 30) / 12 + 1, 1, 5);
	FString S; for (int32 i = 0; i < 5; ++i) S += i < N ? TEXT("*") : TEXT("-");
	return S;
}

TArray<FString> UPFCareer::HubItems() const
{
	return { TEXT("NEXT MATCH"), TEXT("SQUAD"), TEXT("TACTICS"), TEXT("LEAGUE TABLES"), TEXT("FIXTURES"), TEXT("TRANSFERS"), TEXT("YOUTH ACADEMY"), TEXT("SCOUTING"), TEXT("CLUB & BOARD"), TEXT("CAREER HISTORY"), TEXT("SAVE GAME"), TEXT("QUIT TO MENU") };
}

TArray<int32> UPFCareer::SquadList(bool bAcademy) const
{
	if (Sim.S.UserClub < 0) return {};
	TArray<int32> L = bAcademy ? Sim.S.Clubs[Sim.S.UserClub].Academy : Sim.S.Clubs[Sim.S.UserClub].Squad;
	L.Sort([this](int32 A, int32 B) { const FPFPerson* X = Sim.Person(A); const FPFPerson* Y = Sim.Person(B); if (X->Role != Y->Role) return X->Role < Y->Role; return X->Ovr() > Y->Ovr(); });
	return L;
}

TArray<int32> UPFCareer::PickList() const
{
	const TArray<FPFClub>& W = PFWorld::Clubs();
	TArray<int32> L;
	for (int32 i = 0; i < W.Num(); ++i) if (FMath::Clamp(W[i].League - 1, 0, PF_NUM_DIVS - 1) == PickLeague) L.Add(i);
	L.Sort([&W](int32 A, int32 B) { return W[A].Name < W[B].Name; });
	return L;
}

TArray<TPair<TCHAR, FString>> UPFCareer::FormOf(int32 Club, int32 N) const
{
	TArray<const FPFFixture*> F;
	for (const FPFFixture& Fx : Sim.S.Fixtures) if (Fx.Played() && (Fx.Home == Club || Fx.Away == Club)) F.Add(&Fx);
	F.StableSort([](const FPFFixture& A, const FPFFixture& B) { return A.Matchday < B.Matchday; });
	TArray<TPair<TCHAR, FString>> Out;
	for (int32 i = FMath::Max(0, F.Num() - N); i < F.Num(); ++i)
	{
		const FPFFixture& Fx = *F[i];
		const bool bHome = Fx.Home == Club;
		const int32 GF = bHome ? Fx.HG : Fx.AG, GA = bHome ? Fx.AG : Fx.HG;
		const TCHAR R = (GF > GA || (Fx.bPens && Fx.PenWinner == Club)) ? 'W' : (GF < GA || Fx.bPens) ? 'L' : 'D';
		Out.Add(TPair<TCHAR, FString>(R, FString::Printf(TEXT("%d-%d"), GF, GA)));
	}
	return Out;
}

FString UPFCareer::Ordinal(int32 N) const
{
	const TCHAR* Suf = (N % 100 >= 11 && N % 100 <= 13) ? TEXT("TH") : N % 10 == 1 ? TEXT("ST") : N % 10 == 2 ? TEXT("ND") : N % 10 == 3 ? TEXT("RD") : TEXT("TH");
	return FString::Printf(TEXT("%d%s"), N, Suf);
}

TArray<int32> UPFCareer::TransferList() const
{
	TArray<int32> L;
	for (int32 i = 0; i < Sim.S.Clubs.Num(); ++i)
	{
		if (i == Sim.S.UserClub || Sim.S.Clubs[i].Division != TransferDiv) continue;
		for (int32 Id : Sim.S.Clubs[i].Squad) { const FPFPerson* P = Sim.Person(Id); if (P && (TransferRole == 0 || (int32)P->Role == TransferRole - 1)) L.Add(Id); }
	}
	if (TransferDiv == PF_NUM_DIVS)   // free agents
		for (const FPFPerson& P : Sim.S.People) if (P.Club < 0 && !P.bScoutedOnly && (TransferRole == 0 || (int32)P.Role == TransferRole - 1)) L.Add(P.Id);
	L.Sort([this](int32 A, int32 B) { const FPFPerson* X = Sim.Person(A); const FPFPerson* Y = Sim.Person(B);
		if (TransferSort == 1) return X->Age < Y->Age; if (TransferSort == 2) return Sim.Value(*X) < Sim.Value(*Y); return X->Ovr() > Y->Ovr(); });
	if (L.Num() > 120) L.SetNum(120);
	return L;
}

// ------------------------------------------------------------------------------------------------ matches
void UPFCareer::PlayUserMatch(int32 Mode)
{
	const int32 Fi = Sim.UserFixture();
	if (Fi < 0) { AdvanceDay(); return; }
	PendingFixture = Fi;
	if (Mode == 2)
	{
		Sim.LastUserResult.Reset();
		Sim.QuickSim(Sim.S.Fixtures[Fi]);
		AdvanceDay();
		// v0.9.4: show the score before carrying on to wherever the day ended up (hub, or the summer/offers screen)
		if (!Sim.LastUserResult.IsEmpty()) Msg(Sim.LastUserResult, Screen);
		return;
	}
	FPFMatchSetup Setup = Sim.MatchSetup(Sim.S.Fixtures[Fi], Mode == 0);
	static const float Len[] = { 90.f, 150.f, 240.f, 300.f };
	Setup.HalfSeconds = Mode == 0 ? Len[HalfLenSetting % 4] : 240.f;
	bManage = Mode == 1; bYouthMatch = false;
	if (UPFFlow* Fl = F())
	{
		Fl->bManageView = bManage;
		Fl->StartMatch(Setup, [this](const FPFMatch& M) { OnMatchDone(M, false); });
	}
}

void UPFCareer::OnMatchDone(const FPFMatch& M, bool bYouth)
{
	UPFFlow* Fl = F();
	if (Fl) { Fl->bManageView = false; Fl->Go(EPFScreen::Career); }
	if (bYouth)
	{
		Screen = EPFCScreen::Prospects; Sel = 0;
		Message = TEXT("Every kid from that match is on your list. Sign the ones who stood out.");
		return;
	}
	if (Sim.S.Fixtures.IsValidIndex(PendingFixture) && !Sim.S.Fixtures[PendingFixture].Played())
	{
		FPFFixture& Fx = Sim.S.Fixtures[PendingFixture];
		int32 HG = M.Score[0], AG = M.Score[1];
		if (M.bQuit)
		{
			// the remaining minutes are simulated: about 1.3 goals per side per 90
			const float Left = FMath::Clamp(1.f - M.MatchClock / 90.f, 0.f, 1.f);
			auto Poisson = [this](float L) { int32 K = 0; float Pp = FMath::Exp(-L), Cum = Pp; const float U = Sim.Rng.Unit(); while (U > Cum && K < 9) { ++K; Pp *= L / K; Cum += Pp; } return K; };
			HG += Poisson(1.4f * Left); AG += Poisson(1.2f * Left);
		}
		int32 PW = -1;
		if (Fx.Comp >= 10 && HG == AG) PW = Sim.Rng.Unit() < 0.5f ? Fx.Home : Fx.Away;   // shoot-out (simulated)
		Sim.ApplyResult(Fx, HG, AG, PW);
	}
	AdvanceDay();
}

void UPFCareer::AdvanceDay()
{
	// the user has another match today (a cup tie on a league matchday): play it before the day moves on
	if (Sim.UserFixture() >= 0) { Sim.Save(SLOT); Screen = EPFCScreen::Hub; Back.Reset(); Sel = 0; return; }
	const int32 Before = Sim.S.Season;
	const bool bWasEmployed = !Sim.S.bUnemployed;
	Sim.PlayMatchday();
	Sim.Save(SLOT);
	if (Sim.S.Season != Before)
	{
		Screen = EPFCScreen::Offers; Back.Reset(); Sel = 0;
		return;
	}
	if (bWasEmployed && Sim.S.bUnemployed) { Screen = EPFCScreen::Offers; Back.Reset(); Sel = 0; return; }
	Screen = EPFCScreen::Hub; Back.Reset(); Sel = 0;
}

// ------------------------------------------------------------------------------------------------ input
void UPFCareer::Tick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F();
	if (!Fl) return;
	auto Nav = [&](int32 N) { if (N <= 0) return; if (Pad.pDown) { Sel = (Sel + 1) % N; Fl->PlaySfx(TEXT("ui_move"), 0.5f); } if (Pad.pUp) { Sel = (Sel - 1 + N) % N; Fl->PlaySfx(TEXT("ui_move"), 0.5f); } };
	if (Pad.pA) Fl->PlaySfx(TEXT("ui_select"), 0.6f);
	if (Pad.pB) Fl->PlaySfx(TEXT("ui_back"), 0.6f);
	FPFCareerState& S = Sim.S;
	switch (Screen)
	{
	case EPFCScreen::Entry:
	{
		const bool bHasSave = FPFCareerSim::SaveExists(SLOT);
		const int32 N = bHasSave ? 3 : 2;
		Nav(N);
		if (Pad.pUp || Pad.pDown) bConfirmNew = false;
		if (Pad.pB) { bConfirmNew = false; Fl->Go(EPFScreen::Main); return; }
		if (Pad.pA)
		{
			const int32 Choice = bHasSave ? Sel : Sel + 1;
			if (Choice == 0)
			{
				// v0.9.4: say so when the save is unreadable instead of doing nothing
				if (Sim.Load(SLOT)) { bLoaded = true; Back.Reset(); Screen = S.Phase == TEXT("Offers") || S.bUnemployed ? EPFCScreen::Offers : EPFCScreen::Hub; Sel = 0; }
				else Msg(TEXT("Save could not be loaded."), EPFCScreen::Entry);
			}
			else if (Choice == 1 && bHasSave && !bConfirmNew) bConfirmNew = true;   // v0.9.4: a second A is needed to overwrite a save
			else if (Choice == 1)
			{
				bConfirmNew = false;
				Screen = EPFCScreen::NewMode; Sel = 0;   // v0.11: starting squads or random regens
			}
			else if (Choice == 2) Fl->Go(EPFScreen::Main);
		}
		return;
	}
	case EPFCScreen::NewMode:
	{
		// v0.11: how the new career's players are made (owner: "two options when starting career")
		Nav(3);
		if (Pad.pB || (Pad.pA && Sel == 2)) { Screen = EPFCScreen::Entry; Sel = 0; return; }
		if (Pad.pA) { bPickSquads = Sel == 0; PickLeague = 3; Screen = EPFCScreen::PickClub; Sel = 0; Scroll = 0; }   // v0.11: then pick the club
		return;
	}
	case EPFCScreen::PickClub:
	{
		// v0.11: the 92 clubs in their four leagues (LEFT/RIGHT or LB/RB change league); row 0 is a random club of that league
		const TArray<int32> L = PickList();
		Nav(L.Num() + 1);
		if (Pad.pLeft || Pad.pLB) { PickLeague = (PickLeague + PF_NUM_DIVS - 1) % PF_NUM_DIVS; Sel = 0; Scroll = 0; Fl->PlaySfx(TEXT("ui_move"), 0.5f); }
		if (Pad.pRight || Pad.pRB) { PickLeague = (PickLeague + 1) % PF_NUM_DIVS; Sel = 0; Scroll = 0; Fl->PlaySfx(TEXT("ui_move"), 0.5f); }
		if (Pad.pB) { Screen = EPFCScreen::NewMode; Sel = bPickSquads ? 0 : 1; return; }
		if (Pad.pA)
		{
			const TArray<FPFClub>& W = PFWorld::Clubs();
			const FString Id = Sel > 0 && L.IsValidIndex(Sel - 1) ? W[L[Sel - 1]].Id : FString();
			Sim.NewCareer(FPlatformTime::Cycles64(), PFWorld::RandomName(Sim.Rng, true), bPickSquads, PickLeague, Id);
			bLoaded = true; Back.Reset(); Screen = EPFCScreen::Appointed; Sel = 0; Sim.Save(SLOT);
		}
		return;
	}
	case EPFCScreen::Appointed:
		if (Pad.pA || Pad.pStart) { Screen = EPFCScreen::Hub; Sel = 0; }
		return;
	case EPFCScreen::Message:
		if (Pad.pA || Pad.pB) { Screen = AfterMessage; Sel = 0; Message.Reset(); }   // v0.9.4: don't leave it to reappear as the Prospects title
		return;
	case EPFCScreen::Hub:
	{
		const TArray<FString> Items = HubItems();
		Nav(Items.Num());
		if (Pad.pB) return;
		if (!Pad.pA) return;
		switch (Sel)
		{
		case 0: if (S.bUnemployed) Go(EPFCScreen::Offers); else if (Sim.UserFixture() < 0) { AdvanceDay(); } else Go(EPFCScreen::MatchChoice); break;
		case 1: Go(EPFCScreen::Squad); break;
		case 2: Go(EPFCScreen::Tactics); break;
		case 3: TableDiv = S.bUnemployed ? 3 : S.Clubs[S.UserClub].Division; Go(EPFCScreen::Table); break;
		case 4: Go(EPFCScreen::Fixtures); break;
		case 5: TransferDiv = FMath::Min(PF_NUM_DIVS - 1, S.Clubs[S.UserClub].Division + 1); Go(EPFCScreen::Transfers); break;
		case 6: Go(EPFCScreen::Academy); break;
		case 7: Go(EPFCScreen::Scouting); break;
		case 8: Go(EPFCScreen::Club); break;
		case 9: Go(EPFCScreen::History); break;
		case 10: Msg(Sim.Save(SLOT) ? TEXT("Career saved.") : TEXT("Could not save.")); break;
		case 11: Sim.Save(SLOT); Fl->Go(EPFScreen::Main); break;
		}
		return;
	}
	case EPFCScreen::MatchChoice:
		Nav(4);
		if (Pad.pLeft || Pad.pRight) HalfLenSetting = (HalfLenSetting + (Pad.pLeft ? 3 : 1)) % 4;
		if (Pad.pB) { Pop(); return; }
		if (Pad.pA) { if (Sel == 3) Pop(); else PlayUserMatch(Sel); }
		return;
	case EPFCScreen::Squad: case EPFCScreen::Academy:
	{
		const TArray<int32> L = SquadList(Screen == EPFCScreen::Academy);
		Nav(L.Num());
		if (Pad.pB) { Pop(); return; }
		if (Pad.pA && L.IsValidIndex(Sel)) { SelPerson = L[Sel]; Go(EPFCScreen::PlayerCard); }
		return;
	}
	case EPFCScreen::PlayerCard:
	{
		FPFPerson* P = Sim.Person(SelPerson);
		if (!P) { Pop(); return; }
		TArray<FString> Acts;
		if (P->bAcademy) { Acts = { TEXT("PROMOTE TO FIRST TEAM"), TEXT("RELEASE"), TEXT("BACK") }; }
		else { Acts = { P->bDropped ? TEXT("PUT BACK IN CONTENTION") : TEXT("DROP FROM THE XI"), TEXT("OFFER NEW CONTRACT"), P->bListed ? TEXT("TAKE OFF TRANSFER LIST") : TEXT("TRANSFER LIST"), TEXT("ACCEPT BEST OFFER"), TEXT("RELEASE"), TEXT("BACK") }; }
		Nav(Acts.Num());
		if (Pad.pB) { Pop(); return; }
		if (!Pad.pA) return;
		const FString A = Acts[Sel];
		if (A == TEXT("BACK")) Pop();
		else if (A == TEXT("PROMOTE TO FIRST TEAM")) { Sim.PromoteYouth(P->Id); Msg(FString::Printf(TEXT("%s moves up to the first team."), *P->Name), EPFCScreen::Academy); Back.Pop(); }
		else if (A == TEXT("RELEASE"))
		{
			// v0.9.4: the sim refuses if it would leave under 16 players or under two keepers
			const FString N = P->Name; const FString Why = Sim.ReleasePlayer(P->Id);
			if (!Why.IsEmpty()) Msg(Why, EPFCScreen::PlayerCard);
			else { Msg(FString::Printf(TEXT("%s has been released."), *N), EPFCScreen::Hub); Back.Reset(); }
		}
		else if (A.Contains(TEXT("TRANSFER LIST"))) { P->bListed = !P->bListed; }
		else if (A == TEXT("DROP FROM THE XI") || A == TEXT("PUT BACK IN CONTENTION")) { P->bDropped = !P->bDropped; }
		else if (A == TEXT("OFFER NEW CONTRACT")) { Msg(Sim.OfferContract(P->Id), EPFCScreen::PlayerCard); }
		else if (A == TEXT("ACCEPT BEST OFFER"))
		{
			bool bAny = false; for (const FPFBid& B : S.Bids) if (B.Person == P->Id && B.Status == 0 && !B.bByUser) bAny = true;
			if (!bAny) Msg(TEXT("No offers for him yet. Put him on the transfer list."), EPFCScreen::PlayerCard);
			else
			{
				// v0.9.4: refused when the window is shut, the buyer can't pay, or the squad would be too thin
				const FString Why = Sim.SellToBest(P->Id);
				if (!Why.IsEmpty()) Msg(Why, EPFCScreen::PlayerCard);
				else { Msg(TEXT("Deal done."), EPFCScreen::Hub); Back.Reset(); }
			}
		}
		return;
	}
	case EPFCScreen::Tactics:
	{
		Nav(3);
		if (Pad.pB) { Pop(); return; }
		FPFCareerClub& U = Sim.UserClub();
		static const TCHAR* Forms[] = { TEXT("4-4-2"), TEXT("4-3-3"), TEXT("5-3-2") };
		static const TCHAR* Train[] = { TEXT("Balanced"), TEXT("Youth"), TEXT("Fitness") };
		auto Cycle = [](const FString& Cur, const TCHAR* const* Arr, int32 N, int32 D) { int32 I = 0; for (int32 i = 0; i < N; ++i) if (Cur == Arr[i]) I = i; return FString(Arr[(I + D + N) % N]); };
		const int32 D = Pad.pLeft ? -1 : (Pad.pRight || Pad.pA) ? 1 : 0;
		if (D == 0) return;
		if (Sel == 0) U.Formation = Cycle(U.Formation, Forms, 3, D);
		if (Sel == 1) S.Training = Cycle(S.Training, Train, 3, D);
		if (Sel == 2) HalfLenSetting = (HalfLenSetting + D + 4) % 4;
		return;
	}
	case EPFCScreen::Table:
		if (Pad.pLeft) TableDiv = (TableDiv + PF_NUM_DIVS - 1) % PF_NUM_DIVS;
		if (Pad.pRight) TableDiv = (TableDiv + 1) % PF_NUM_DIVS;
		if (Pad.pDown) Scroll = FMath::Min(Scroll + 1, 10);
		if (Pad.pUp) Scroll = FMath::Max(Scroll - 1, 0);
		if (Pad.pB || Pad.pA) Pop();
		return;
	case EPFCScreen::Fixtures: case EPFCScreen::Club: case EPFCScreen::History:
		if (Pad.pDown) Scroll++;
		if (Pad.pUp) Scroll = FMath::Max(0, Scroll - 1);
		if (Pad.pB || Pad.pA) Pop();
		return;
	case EPFCScreen::Transfers:
	{
		const TArray<int32> L = TransferList();
		Nav(L.Num());
		if (Pad.pLeft) { TransferDiv = (TransferDiv + PF_NUM_DIVS) % (PF_NUM_DIVS + 1); Sel = 0; }
		if (Pad.pRight) { TransferDiv = (TransferDiv + 1) % (PF_NUM_DIVS + 1); Sel = 0; }
		if (Pad.pY) { TransferRole = (TransferRole + 1) % 5; Sel = 0; }
		if (Pad.pX) { TransferSort = (TransferSort + 1) % 3; Sel = 0; }
		if (Pad.pB) { Pop(); return; }
		if (Pad.pA && L.IsValidIndex(Sel)) { SelPerson = L[Sel]; BidFeeStep = 0; BidWageStep = 0; Go(EPFCScreen::TransferTarget); }
		return;
	}
	case EPFCScreen::TransferTarget:
	{
		FPFPerson* P = Sim.Person(SelPerson);
		if (!P) { Pop(); return; }
		Nav(3);
		if (Pad.pB) { Pop(); return; }
		if (Sel == 0 && (Pad.pLeft || Pad.pRight)) BidFeeStep += Pad.pLeft ? -1 : 1;
		if (Sel == 1 && (Pad.pLeft || Pad.pRight)) BidWageStep += Pad.pLeft ? -1 : 1;
		if (Pad.pA && Sel == 2)
		{
			const int64 Fee = P->Club < 0 ? 0 : FMath::Max<int64>(0, int64(Sim.Value(*P) * (1.f + 0.1f * BidFeeStep)));
			const int32 Wage = FMath::Max(100, int32(Sim.WageDemand(*P, S.UserClub) * (1.f + 0.1f * BidWageStep)));
			Msg(Sim.MakeBid(P->Id, Fee, Wage), EPFCScreen::Transfers);
			Back.Pop();
		}
		return;
	}
	case EPFCScreen::Scouting:
	{
		const int32 N = S.Scouts.Num() + 3;   // scouts, region picker, hire, prospects
		Nav(N);
		if (Pad.pB) { Pop(); return; }
		if (Sel == S.Scouts.Num() && (Pad.pLeft || Pad.pRight)) RegionSel = (RegionSel + (Pad.pLeft ? -1 : 1) + (int32)EPFRegion::Count) % (int32)EPFRegion::Count;
		if (!Pad.pA) return;
		if (Sel < S.Scouts.Num()) { Sim.SendScout(Sel, (EPFRegion)RegionSel); Msg(FString::Printf(TEXT("%s is off to %s for four weeks."), *S.Scouts[Sel].Name, PFRegionName((EPFRegion)RegionSel)), EPFCScreen::Scouting); Back.Pop(); }
		else if (Sel == S.Scouts.Num())
		{
			// watch a youth match in the selected region: every kid in it can be signed afterwards
			TArray<int32> Kids;
			FPFMatchSetup M = Sim.YouthMatchSetup((EPFRegion)RegionSel, FPlatformTime::Cycles64(), &Kids);
			for (int32 Id : Kids) if (const FPFPerson* P = Sim.Person(Id)) if (P->Club < 0 && !S.Prospects.Contains(Id)) S.Prospects.Add(Id);
			bYouthMatch = true;
			Fl->bManageView = false;
			Fl->StartMatch(M, [this](const FPFMatch& Mm) { OnMatchDone(Mm, true); });
		}
		else if (Sel == S.Scouts.Num() + 1) { if (S.Scouts.Num() < 4) { Sim.HireScout(); Msg(FString::Printf(TEXT("%s joins as a scout."), *S.Scouts.Last().Name), EPFCScreen::Scouting); Back.Pop(); } }
		else Go(EPFCScreen::Prospects);
		return;
	}
	case EPFCScreen::Prospects:
	{
		TArray<int32> L; for (int32 Id : S.Prospects) if (const FPFPerson* P = Sim.Person(Id)) if (P->Club < 0) L.Add(Id);
		Nav(L.Num());
		if (Pad.pB) { Message.Reset(); Pop(); return; }
		if (Pad.pA && L.IsValidIndex(Sel)) { Msg(Sim.SignProspect(L[Sel]), EPFCScreen::Prospects); }
		return;
	}
	case EPFCScreen::Offers:
	{
		const int32 N = S.Offers.Num() + (S.bUnemployed ? 0 : 1);
		Nav(FMath::Max(1, N));
		if (!Pad.pA) return;
		const bool bStay = !S.bUnemployed && (Sel >= S.Offers.Num() || (S.Offers.IsValidIndex(Sel) && S.Offers[Sel].Club == S.UserClub));
		if (Sel < S.Offers.Num()) Sim.AcceptOffer(Sel);
		else Sim.AcceptOffer(-1);   // stay
		if (S.bUnemployed && !S.Offers.Num()) return;
		Sim.Save(SLOT);
		Back.Reset();
		// v0.9.4: staying is not a new appointment
		if (bStay) Msg(FString::Printf(TEXT("You stay at %s for another season."), *Sim.UserClub().Name), EPFCScreen::Hub);
		else { Screen = EPFCScreen::Appointed; Sel = 0; }
		return;
	}
	default: if (Pad.pB) Pop(); return;
	}
}

// ------------------------------------------------------------------------------------------------ drawing
// v0.11: every career screen rebuilt with the ISS Deluxe menu kit (PFMenuKit.cpp) on the 1920x1080 design grid; the hub
// takes its information design from the owner's manager-hub references (menu column, next fixture, team strength,
// form, inbox, results ticker, button hints) - only the owner's art is drawn
namespace
{
	const FLinearColor Wt(1, 1, 1), Cy(0.55f, 0.9f, 1.f);
	const TCHAR* RowStyleOf(EPFRole R) { return R == EPFRole::GK ? TEXT("row_gk") : R == EPFRole::DEF ? TEXT("row_df") : R == EPFRole::MID ? TEXT("row_mf") : TEXT("row_fw"); }
	int32 StarsN(float Ovr) { return FMath::Clamp(int32((Ovr - 30) / 12) + 1, 1, 5); }
	FLinearColor StatCol(float T) { return FLinearColor::LerpUsingHSV(FLinearColor(1, 0.25f, 0.2f), FLinearColor(0.3f, 1, 0.4f), FMath::Clamp(T, 0.f, 1.f)); }
}

void UPFCareer::DrawHeader(UCanvas* C, const FString& Title)
{
	UPFFlow* Fl = F();
	if (Sim.S.UserClub >= 0 && !Sim.S.bUnemployed)
	{
		const FPFCareerClub& Cl = Sim.UserClub();
		Fl->DHeader(C, Title, Cl.Name.ToUpper(), FString::Printf(TEXT("%s  -  SEASON %d/%02d  -  WEEK %d"), *Sim.DivisionName(Cl.Division).ToUpper(), Sim.S.Season, (Sim.S.Season + 1) % 100, Sim.S.Matchday + 1), Cl.Badge);
	}
	else Fl->DHeader(C, Title, FString::Printf(TEXT("%s - OUT OF WORK"), *Sim.S.ManagerName.ToUpper()), FString::Printf(TEXT("SEASON %d/%02d"), Sim.S.Season, (Sim.S.Season + 1) % 100));
}

void UPFCareer::DrawList(UCanvas* C, const FString& Title, const TArray<FString>& Head, const TArray<float>& Cols, const TArray<TArray<FString>>& Rows, const TArray<FLinearColor>& RowCol, float Top, const TArray<FString>* RowStyle, float RowH, bool bSelect, float X, float W)
{
	UPFFlow* Fl = F();
	const float Gap = 3.f, Bottom = 994.f;
	const int32 Visible = FMath::Max(3, int32((Bottom - Top) / (RowH + Gap)));
	if (bSelect) { if (Sel >= 0 && Sel < Scroll) Scroll = Sel; if (Sel >= Scroll + Visible) Scroll = Sel - Visible + 1; }
	Scroll = FMath::Clamp(Scroll, 0, FMath::Max(0, Rows.Num() - Visible));
	const float PTop = Title.IsEmpty() ? Top - 64 : Top - 112;
	Fl->DPanel(C, TEXT("royal"), X - 40, PTop, W + 80, 1010 - PTop);
	if (!Title.IsEmpty())
	{
		const float TW = FMath::Min(W, Fl->DMeasure(Title, 0.75f) + 90);
		Fl->DNine(C, TEXT("ribbon_gold"), X - 6, Top - 96, TW, 42, 0.5f);
		Fl->DTextFit(C, Title, X + 24, Top - 96, 42, TW - 50, 0.75f, Wt);
	}
	auto ColW = [&](int32 c) { return (c + 1 < Cols.Num() ? Cols[c + 1] : W) - Cols[c]; };
	Fl->DNine(C, TEXT("row_header"), X, Top - 44, W, 36, 0.5f);
	for (int32 c = 0; c < Head.Num() && c < Cols.Num(); ++c) Fl->DTextFit(C, Head[c], X + Cols[c] + 10, Top - 44, 36, ColW(c) - 14, 0.5f, Wt);
	const float Size = RowH >= 28 ? 0.75f : 0.5f;
	for (int32 r = Scroll; r < Rows.Num() && r < Scroll + Visible; ++r)
	{
		const float RY = Top + (r - Scroll) * (RowH + Gap);
		const FString Style = RowStyle && RowStyle->IsValidIndex(r) && !(*RowStyle)[r].IsEmpty() ? (*RowStyle)[r] : FString(r % 2 ? TEXT("row_sub") : TEXT("row_home"));
		Fl->DNine(C, Style, X, RY, W, RowH, 0.4f);
		const FLinearColor Col = RowCol.IsValidIndex(r) ? RowCol[r] : Wt;
		for (int32 c = 0; c < Rows[r].Num() && c < Cols.Num(); ++c)
		{
			const FString& Cell = Rows[r][c];
			const float CX = X + Cols[c] + 10;
			if (Cell.StartsWith(TEXT("@pos:"))) Fl->DPos(C, FCString::Atoi(*Cell.Mid(5)), CX, RY + 3, RowH - 6);
			else if (Cell.StartsWith(TEXT("@stars:"))) Fl->DStars(C, FCString::Atoi(*Cell.Mid(7)), CX, RY + 5, RowH - 10);
			else if (Cell.StartsWith(TEXT("@badge:"))) { const FString P = Cell.Mid(7); if (!P.IsEmpty()) { const FVector2D A = Fl->DP(CX, RY + 2); Fl->Tex(C, P, A.X, A.Y, (RowH - 4) * Fl->MU, (RowH - 4) * Fl->MU); } }
			else if (Cell.StartsWith(TEXT("@form:"))) { const TCHAR R = Cell.Len() > 6 ? Cell[6] : 'D'; Fl->DTexFit(C, R == 'W' ? TEXT("form_w") : R == 'L' ? TEXT("form_l") : TEXT("form_d"), CX, RY + 3, RowH - 6, RowH - 6); }
			else if (Cell == TEXT("@up")) Fl->DTexFit(C, TEXT("ico_sub_in"), CX, RY + 4, RowH - 8, RowH - 8);
			else if (Cell == TEXT("@down")) Fl->DTexFit(C, TEXT("ico_sub_out"), CX, RY + 4, RowH - 8, RowH - 8);
			else Fl->DTextFit(C, Cell, CX, RY, RowH, ColW(c) - 14, Size, Col);
		}
		if (bSelect && r == Sel) Fl->DSelector(C, X, RY, W, RowH);
	}
	if (!Rows.Num()) Fl->DTextV(C, TEXT("NOTHING HERE YET"), X + 20, Top, 50, 0.75f, Pale);
	if (Rows.Num() > Visible)
	{
		const float TH = Visible * (RowH + Gap) - Gap;
		Fl->DBox(C, X + W + 14, Top, 10, TH, FLinearColor(0.02f, 0.03f, 0.1f, 0.9f));
		Fl->DBox(C, X + W + 14, Top + TH * Scroll / Rows.Num(), 10, FMath::Max(16.f, TH * Visible / Rows.Num()), FLinearColor(0.35f, 0.85f, 1.f, 1));
	}
}

void UPFCareer::DrawPersonCard(UCanvas* C, const FPFPerson& P, bool bHidden, float X, float Y, float W, float H)
{
	UPFFlow* Fl = F();
	Fl->DPanel(C, TEXT("silver"), X, Y, W, H);
	// portrait: the shirt number in gold in the pixel frame, his position tag under it
	Fl->DTex(C, TEXT("portrait_frame"), X + 40, Y + 40, 190, 217);
	Fl->DText(C, P.Number > 0 ? FString::FromInt(P.Number) : TEXT("0"), X + 135, Y + 78, 1.1f, Wt, EPFAlign::Center, EPFFont::Gold);
	Fl->DPos(C, (int32)P.Role, X + 108, Y + 196, 44);
	Fl->DTextFit(C, P.Name.ToUpper(), X + 260, Y + 44, 52, W - 300, 1.f, FLinearColor(1.f, 0.92f, 0.45f));
	Fl->DTextFit(C, FString::Printf(TEXT("AGE %d  -  %s"), P.Age, PFRegionName(P.Region)).ToUpper(), X + 260, Y + 100, 34, W - 300, 0.5f, Cy);
	if (bHidden)
	{
		Fl->DTextV(C, TEXT("STATS UNKNOWN"), X + 260, Y + 150, 50, 1.f, Gold);
		Fl->DTextWrap(C, TEXT("WATCH HIM PLAY TO JUDGE HIS TALENT."), X + 40, Y + 300, W - 80, 0.75f, Pale);
		return;
	}
	Fl->DText(C, FString::FromInt(P.Ovr()), X + 260, Y + 140, 0.9f, Wt, EPFAlign::Left, EPFFont::Gold);
	Fl->DTextV(C, TEXT("OVR"), X + 260 + Fl->DMeasure(FString::FromInt(P.Ovr()), 0.9f, EPFFont::Gold) + 14, Y + 160, 40, 0.75f, Cy);
	Fl->DStars(C, StarsN(P.Ovr()), X + 470, Y + 160, 40);
	const FPFStats& St = P.Stats;
	const TPair<const TCHAR*, int32> Rows[] = { {TEXT("PACE"), St.Pace}, {TEXT("ACCELERATION"), St.Accel}, {TEXT("AGILITY"), St.Agility}, {TEXT("BALL CONTROL"), St.Control},
		{TEXT("PASSING"), St.Passing}, {TEXT("SHOOTING"), St.Shooting}, {TEXT("HEADING"), St.Heading}, {TEXT("TACKLING"), St.Tackling}, {TEXT("REACTIONS"), St.Reactions}, {TEXT("KEEPING"), St.Keeping} };
	const float RH = FMath::Min(46.f, (H - 400) / 10.f);
	for (int32 i = 0; i < 10; ++i)
	{
		const float RY = Y + 290 + i * RH;
		Fl->DTextV(C, Rows[i].Key, X + 44, RY, RH - 8, 0.5f, Pale);
		Fl->DBar(C, X + 300, RY + 2, W - 430, RH - 12, Rows[i].Value / 99.f, StatCol(Rows[i].Value / 99.f));
		Fl->DTextV(C, FString::FromInt(Rows[i].Value), X + W - 50, RY, RH - 8, 0.75f, Wt, EPFAlign::Right);
	}
	Fl->DTextFit(C, FString::Printf(TEXT("VALUE %s   WAGE %s/WK   CONTRACT %dY"), *Money(Sim.Value(P)), *Money(P.Wage), P.ContractYears), X + 44, Y + H - 76, 40, W - 88, 0.75f, Gold);
}

void UPFCareer::DrawFixtureCard(UCanvas* C, int32 Fi, float X, float Y, float W, float H)
{
	UPFFlow* Fl = F();
	const FPFCareerState& S = Sim.S;
	Fl->DPanel(C, TEXT("gold"), X, Y, W, H);
	Fl->DNine(C, TEXT("row_header"), X + 26, Y + 26, W - 52, 38, 0.5f);
	if (!S.Fixtures.IsValidIndex(Fi))
	{
		Fl->DTextV(C, TEXT("NEXT MATCH"), X + W * 0.5f, Y + 26, 38, 0.75f, Wt, EPFAlign::Center);
		Fl->DTexFit(C, TEXT("ico_calendar_hd"), X + W * 0.5f - 70, Y + 90, 140, 150);
		Fl->DTextFit(C, S.bUnemployed ? TEXT("YOU NEED A CLUB - SEE THE JOB OFFERS") : TEXT("NO MATCH THIS WEEK - PICK NEXT MATCH TO CARRY ON"), X + W * 0.5f, Y + H - 90, 44, W - 100, 0.75f, Pale, EPFAlign::Center);
		return;
	}
	const FPFFixture& Fx = S.Fixtures[Fi];
	const FPFCareerClub& Hc = S.Clubs[Fx.Home]; const FPFCareerClub& Ac = S.Clubs[Fx.Away];
	Fl->DTextFit(C, FString::Printf(TEXT("NEXT MATCH  -  %s  -  WEEK %d"), *Sim.CompName(Fx.Comp).ToUpper(), Fx.Matchday + 1), X + W * 0.5f, Y + 26, 38, W - 100, 0.75f, Wt, EPFAlign::Center);
	const float B = FMath::Max(80.f, H - 192);
	auto Side = [&](const FPFCareerClub& K, int32 Idx, float BX, bool bHome)
	{
		if (!K.Badge.IsEmpty()) { const FVector2D A = Fl->DP(BX, Y + 74); Fl->Tex(C, K.Badge, A.X, A.Y, B * Fl->MU, B * Fl->MU); }
		Fl->DStars(C, StarsN(K.Strength), BX + B * 0.5f - 63, Y + 80 + B, 28);
		FString Pos;
		const TArray<FPFTableRow> T = Sim.Table(K.Division);
		for (int32 i = 0; i < T.Num(); ++i) if (T[i].Club == Idx) Pos = FString::Printf(TEXT("%s - %d PTS"), *Ordinal(i + 1), T[i].Pts);
		Fl->DTextFit(C, Pos, BX + B * 0.5f, Y + 114 + B, 34, B + 120, 0.5f, Cy, EPFAlign::Center);
	};
	Side(Hc, Fx.Home, X + 70, true);
	Side(Ac, Fx.Away, X + W - 70 - B, false);
	const float MX = X + 70 + B + 30, MW = W - 2 * (70 + B + 30);
	Fl->DTextFit(C, Hc.Name.ToUpper(), X + W * 0.5f, Y + 92, 48, MW, 1.f, Fx.Home == S.UserClub ? Gold : Wt, EPFAlign::Center);
	Fl->DTexFit(C, TEXT("vs"), X + W * 0.5f - 75, Y + 150, 150, 92);
	Fl->DTextFit(C, Ac.Name.ToUpper(), X + W * 0.5f, Y + 252, 48, MW, 1.f, Fx.Away == S.UserClub ? Gold : Wt, EPFAlign::Center);
	(void)MX;
}

void UPFCareer::DrawHub(UCanvas* C)
{
	UPFFlow* Fl = F();
	const FPFCareerState& S = Sim.S;
	DrawHeader(C, TEXT("MANAGER MODE"));
	// left: the menu column, each with its club-sim icon
	static const TCHAR* Icons[] = { TEXT("ico_ticket2"), TEXT("ico_squad"), TEXT("ico_tactics"), TEXT("ico_cup"), TEXT("ico_calendar"), TEXT("ico_transfers"), TEXT("ico_cone2"), TEXT("ico_scout"), TEXT("ico_finance"), TEXT("ico_trophy"), TEXT("ico_floppy"), TEXT("ico_home") };
	const TArray<FString> Items = HubItems();
	TArray<FPFMenuItem> MI;
	for (int32 i = 0; i < Items.Num(); ++i) { MI.Add({ Items[i] }); if (i < (int32)UE_ARRAY_COUNT(Icons)) MI.Last().Icon = Icons[i]; }
	Fl->DrawMenu(C, FString(), MI, Sel, 70, 124, 570, 46, 5);
	// the manager: budget, reputation, board, wage bill
	Fl->DPanel(C, TEXT("silver"), 36, 746, 634, 214);
	const bool bClub = S.UserClub >= 0 && !S.bUnemployed;
	Fl->DTexFit(C, TEXT("ico_briefcase"), 70, 772, 46, 40);
	Fl->DTextFit(C, bClub ? FString::Printf(TEXT("BUDGET %s"), *Money(S.Clubs[S.UserClub].TransferBudget)) : TEXT("NO CLUB"), 126, 772, 40, 300, 0.75f, Gold);
	Fl->DTextFit(C, S.ManagerName.ToUpper(), 640, 772, 40, 210, 0.5f, Wt, EPFAlign::Right);
	auto BarRow = [&](float RY, const FString& L, float V, FLinearColor Col)
	{
		Fl->DTextV(C, L, 70, RY, 30, 0.5f, Pale);
		Fl->DBar(C, 250, RY + 1, 390, 28, V, Col);
	};
	BarRow(822, TEXT("REPUTATION"), S.Reputation / 100.f, FLinearColor(0.35f, 0.75f, 1.f));
	BarRow(860, TEXT("BOARD"), S.BoardConfidence / 100.f, StatCol(S.BoardConfidence / 100.f));
	if (bClub) BarRow(898, TEXT("WAGE BILL"), Sim.SquadWages(S.UserClub) / FMath::Max(1.f, (float)S.Clubs[S.UserClub].WageBudget), FLinearColor(1.f, 0.7f, 0.2f));
	// right: the next fixture
	const int32 Fi = Sim.UserFixture();
	DrawFixtureCard(C, Fi, 690, 118, 1194, 352);
	const int32 Opp = S.Fixtures.IsValidIndex(Fi) ? (S.Fixtures[Fi].Home == S.UserClub ? S.Fixtures[Fi].Away : S.Fixtures[Fi].Home) : -1;
	// team strength by line: attack, midfield, defence (the best XI's average overall)
	Fl->DPanel(C, TEXT("royal"), 690, 480, 586, 258, TEXT("TEAM STRENGTH"));
	auto Lines = [&](int32 Club, float Out[3])
	{
		float Sum[3] = { 0, 0, 0 }; int32 N[3] = { 0, 0, 0 };
		for (int32 Id : Sim.BestXI(Club)) if (const FPFPerson* P = Sim.Person(Id)) { const int32 k = P->Role == EPFRole::FWD ? 0 : P->Role == EPFRole::MID ? 1 : 2; Sum[k] += P->Ovr(); N[k]++; }
		for (int32 k = 0; k < 3; ++k) Out[k] = N[k] ? Sum[k] / N[k] : 0.f;
	};
	if (bClub)
	{
		float Us[3], Them[3] = { 0, 0, 0 };
		Lines(S.UserClub, Us);
		if (Opp >= 0) Lines(Opp, Them);
		Fl->DTextFit(C, S.Clubs[S.UserClub].Short, 900, 548, 30, 160, 0.5f, Cy, EPFAlign::Center);
		if (Opp >= 0) Fl->DTextFit(C, S.Clubs[Opp].Short, 1120, 548, 30, 160, 0.5f, FLinearColor(1.f, 0.5f, 0.45f), EPFAlign::Center);
		static const TCHAR* LN[] = { TEXT("ATT"), TEXT("MID"), TEXT("DEF") };
		for (int32 k = 0; k < 3; ++k)
		{
			const float RY = 584 + k * 46;
			Fl->DTextV(C, LN[k], 724, RY, 36, 0.75f, Wt);
			Fl->DBar(C, 800, RY + 4, 170, 28, Us[k] / 99.f, FLinearColor(0.3f, 0.8f, 1.f), false);
			Fl->DTextV(C, FString::FromInt(FMath::RoundToInt(Us[k])), 976, RY, 36, 0.75f, Wt);
			if (Opp >= 0)
			{
				Fl->DBar(C, 1030, RY + 4, 170, 28, Them[k] / 99.f, FLinearColor(1.f, 0.4f, 0.35f), false);
				Fl->DTextV(C, FString::FromInt(FMath::RoundToInt(Them[k])), 1206, RY, 36, 0.75f, Wt);
			}
		}
	}
	// form: the last five results of both sides
	Fl->DPanel(C, TEXT("royal"), 1296, 480, 588, 258, TEXT("LAST 5 MATCHES"));
	auto FormRow = [&](int32 Club, float RY)
	{
		if (Club < 0) return;
		const FPFCareerClub& K = S.Clubs[Club];
		if (!K.Badge.IsEmpty()) { const FVector2D A = Fl->DP(1330, RY); Fl->Tex(C, K.Badge, A.X, A.Y, 60 * Fl->MU, 60 * Fl->MU); }
		const TArray<TPair<TCHAR, FString>> Fm = FormOf(Club, 5);
		if (!Fm.Num()) Fl->DTextV(C, TEXT("NO GAMES YET"), 1410, RY, 60, 0.5f, Pale);
		for (int32 i = 0; i < Fm.Num(); ++i)
		{
			const float PX = 1410 + i * 88;
			Fl->DTexFit(C, Fm[i].Key == 'W' ? TEXT("form_w") : Fm[i].Key == 'L' ? TEXT("form_l") : TEXT("form_d"), PX, RY, 44, 44);
			Fl->DTextV(C, Fm[i].Value, PX + 22, RY + 44, 24, 0.5f, Wt, EPFAlign::Center);
		}
	};
	if (bClub) FormRow(S.UserClub, 556);
	FormRow(Opp, 646);
	// inbox
	Fl->DPanel(C, TEXT("royal"), 690, 746, 1194, 214, TEXT("INBOX"));
	for (int32 i = 0; i < S.News.Num() && i < 4; ++i)
	{
		const float RY = 806 + i * 36;
		Fl->DTexFit(C, i == 0 ? TEXT("inbox_unread") : TEXT("ico_mail"), 724, RY + 3, 34, 28);
		Fl->DTextFit(C, S.News[i].Text.ToUpper(), 772, RY, 34, 1080, 0.5f, i == 0 ? Wt : Pale);
	}
	// the results ticker: the latest matchday in the user's division, then the headlines
	FString Tick;
	const int32 Div = bClub ? S.Clubs[S.UserClub].Division : 3;
	int32 LastMd = -1;
	for (const FPFFixture& Fx : S.Fixtures) if (Fx.Played() && Fx.Comp == Div) LastMd = FMath::Max(LastMd, Fx.Matchday);
	if (LastMd >= 0)
	{
		Tick = Sim.DivisionName(Div).ToUpper() + TEXT(":   ");
		for (const FPFFixture& Fx : S.Fixtures) if (Fx.Played() && Fx.Comp == Div && Fx.Matchday == LastMd)
			Tick += FString::Printf(TEXT("%s %d-%d %s      "), *S.Clubs[Fx.Home].Name.ToUpper(), Fx.HG, Fx.AG, *S.Clubs[Fx.Away].Name.ToUpper());
	}
	for (int32 i = 0; i < S.News.Num() && i < 3; ++i) Tick += TEXT("*   ") + S.News[i].Text.ToUpper() + TEXT("      ");
	Fl->DTicker(C, 968, TEXT("LATEST"), Tick);
	Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT") });
}

void UPFCareer::Draw(UCanvas* C, UMaterialInterface* SpriteMat)
{
	UPFFlow* Fl = F();
	if (!Fl) return;
	const FPFCareerState& S = Sim.S;
	Fl->DrawBackground(C);
	static const TCHAR* LenL[] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") };
	auto Tabs = [&](int32 Cur, float Y)
	{
		// the four leagues as tabs, emblem and name; the current one gold
		const TArray<FPFLeague>& Lg = PFWorld::Leagues();
		for (int32 d = 0; d < PF_NUM_DIVS; ++d)
		{
			const float TX = 80 + d * 444;
			Fl->DNine(C, d == Cur ? TEXT("btn_selected") : TEXT("btn_normal"), TX, Y, 428, 50, 0.4f);
			if (Lg.IsValidIndex(d)) { const FVector2D A = Fl->DP(TX + 40, Y + 5); Fl->Tex(C, Lg[d].Emblem, A.X, A.Y, 40 * Fl->MU, 40 * Fl->MU); }
			Fl->DTextFit(C, Sim.DivisionName(d).ToUpper(), TX + 92, Y, 50, 320, 0.75f, d == Cur ? Wt : Pale);
		}
	};
	switch (Screen)
	{
	case EPFCScreen::Entry:
	{
		Fl->DHeader(C, TEXT("MANAGER MODE"), TEXT("CAREER"), TEXT("LOAD OR START"));
		const bool bSave = FPFCareerSim::SaveExists(SLOT);
		TArray<FPFMenuItem> MI;
		if (bSave) { MI.Add({ TEXT("CONTINUE CAREER") }); MI.Last().Icon = TEXT("ico_floppy"); }
		MI.Add({ TEXT("NEW CAREER") }); MI.Last().Icon = TEXT("medal_star");
		MI.Add({ TEXT("BACK") }); MI.Last().Icon = TEXT("ico_home");
		Fl->DrawMenu(C, FString(), MI, Sel, 120, 300, 720, 86, 22);
		Fl->DPanel(C, TEXT("royal"), 960, 150, 860, 760, TEXT("THE PYRAMID"));
		Fl->DTexFit(C, TEXT("medal_trophy"), 1270, 240, 240, 240);
		Fl->DTextWrap(C, TEXT("92 CLUBS IN FOUR DIVISIONS. PICK YOUR CLUB, OR LET THE DRAW PICK ONE FOR YOU. GET RELEGATED AND YOU ARE OUT."), 1020, 520, 740, 0.75f, FLinearColor(0.9f, 0.94f, 1.f), EPFAlign::Left, 6, 1.6f);
		Fl->DTextWrap(C, bSave ? TEXT("A SAVED CAREER IS WAITING.") : TEXT("NO SAVED CAREER YET."), 1020, 780, 740, 0.75f, Gold);
		if (bConfirmNew)   // v0.9.4
		{
			Fl->DPanel(C, TEXT("crimson"), 460, 420, 1000, 240);
			Fl->DTextWrap(C, TEXT("PRESS A AGAIN TO OVERWRITE YOUR SAVED CAREER"), 960, 500, 860, 0.75f, Wt, EPFAlign::Center);
		}
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::NewMode:
	{
		Fl->DHeader(C, TEXT("NEW CAREER"), TEXT("STEP 1 OF 2"), TEXT("THE PLAYERS"));
		static const TCHAR* Ttl[] = { TEXT("STARTING SQUADS"), TEXT("RANDOM REGENS"), TEXT("BACK") };
		static const TCHAR* Ico[] = { TEXT("ico_squad"), TEXT("ico_dice"), TEXT("ico_home") };
		static const TCHAR* Why[] = { TEXT("EVERY CLUB STARTS WITH ITS OWN SQUAD (EDITABLE IN MODS/SQUADS)."), TEXT("EVERY PLAYER IS A RANDOM REGEN WITH RANDOM RATINGS."), TEXT("") };
		for (int32 i = 0; i < 3; ++i)
		{
			const bool bS = i == Sel;
			const float RY = i < 2 ? 190 + i * 250 : 720, RH = i < 2 ? 210 : 80;
			Fl->DNine(C, bS ? TEXT("btn_selected") : TEXT("btn_normal"), 300, RY, 1320, RH, 0.6f);
			Fl->DTexFit(C, Ico[i], 380, RY + 14, RH - 28, RH - 28);
			Fl->DTextV(C, Ttl[i], 380 + RH, RY + (i < 2 ? 30 : 0), i < 2 ? 60 : RH, 1.f, bS ? Wt : FLinearColor(0.86f, 0.9f, 1.f));
			if (i < 2) Fl->DTextWrap(C, Why[i], 380 + RH, RY + 110, 1180 - RH, 0.75f, bS ? FLinearColor(1.f, 0.95f, 0.7f) : Pale, EPFAlign::Left, 2);
			if (bS) Fl->DSelector(C, 300, RY, 1320, RH);
		}
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::PickClub:
	{
		Fl->DHeader(C, TEXT("CHOOSE YOUR CLUB"), TEXT("STEP 2 OF 2"), bPickSquads ? TEXT("STARTING SQUADS") : TEXT("RANDOM REGENS"));
		Tabs(PickLeague, 118);
		const TArray<FPFClub>& W = PFWorld::Clubs();
		const TArray<int32> L = PickList();
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col;
		Rows.Add({ TEXT(""), TEXT("RANDOM CLUB"), TEXT("THE DRAW DECIDES") }); Col.Add(Gold);
		for (int32 i : L) { Rows.Add({ TEXT("@badge:") + (W[i].BadgeSmall.IsEmpty() ? W[i].Badge : W[i].BadgeSmall), W[i].Name.ToUpper(), W[i].City.ToUpper() }); Col.Add(Wt); }
		DrawList(C, FString(), { TEXT(""), TEXT("CLUB"), TEXT("CITY") }, { 0, 60, 560 }, Rows, Col, 262, nullptr, 30, true, 80, 900);
		// the highlighted club
		Fl->DPanel(C, TEXT("gold"), 1060, 198, 824, 812);
		if (Sel <= 0 || !L.IsValidIndex(Sel - 1))
		{
			Fl->DTexFit(C, TEXT("ico_dice"), 1342, 280, 260, 260);
			Fl->DTextFit(C, TEXT("RANDOM CLUB"), 1472, 600, 60, 720, 1.f, Gold, EPFAlign::Center);
			Fl->DTextWrap(C, FString::Printf(TEXT("THE DRAW PICKS ONE OF THE %s CLUBS FOR YOU."), *Sim.DivisionName(PickLeague).ToUpper()), 1110, 690, 724, 0.75f, Wt, EPFAlign::Left, 4, 1.6f);
		}
		else
		{
			const FPFClub& K = W[L[Sel - 1]];
			{ const FVector2D A = Fl->DP(1342, 250); Fl->Tex(C, K.Badge, A.X, A.Y, 260 * Fl->MU, 260 * Fl->MU); }
			Fl->DTextFit(C, K.Name.ToUpper(), 1472, 540, 60, 740, 1.f, Gold, EPFAlign::Center);
			Fl->DStars(C, K.Tier, 1382, 610, 40);
			const TPair<const TCHAR*, FString> Info[] = { { TEXT("CITY"), K.City.ToUpper() }, { TEXT("GROUND"), K.StadiumName.ToUpper() }, { TEXT("DIVISION"), Sim.DivisionName(PickLeague).ToUpper() } };
			for (int32 i = 0; i < 3; ++i)
			{
				Fl->DTextV(C, Info[i].Key, 1110, 680 + i * 52, 40, 0.5f, Cy);
				Fl->DTextFit(C, Info[i].Value, 1300, 680 + i * 52, 40, 540, 0.75f, Wt);
			}
			const FPFKit& Kt = K.Kits.Home;
			Fl->DBox(C, 1107, 847, 66, 108, FLinearColor(0.02f, 0.03f, 0.1f, 1));
			Fl->DBox(C, 1110, 850, 60, 54, Kt.Shirt); Fl->DBox(C, 1110, 904, 60, 30, Kt.Shorts); Fl->DBox(C, 1110, 934, 60, 18, Kt.Socks);
			const FPFKit& Ka = K.Kits.Away;
			Fl->DBox(C, 1197, 847, 66, 108, FLinearColor(0.02f, 0.03f, 0.1f, 1));
			Fl->DBox(C, 1200, 850, 60, 54, Ka.Shirt); Fl->DBox(C, 1200, 904, 60, 30, Ka.Shorts); Fl->DBox(C, 1200, 934, 60, 18, Ka.Socks);
			Fl->DTextV(C, TEXT("HOME AND AWAY KITS"), 1290, 880, 40, 0.5f, Pale);
		}
		Fl->DHints(C, { TEXT("LR:LEAGUE"), TEXT("UD:MOVE"), TEXT("A:TAKE CHARGE"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Appointed:
	{
		const FPFCareerClub& Cl = Sim.UserClub();
		Fl->DPanel(C, TEXT("gold"), 360, 100, 1200, 860);
		Fl->DNine(C, TEXT("ribbon_blue"), 660, 136, 600, 64, 0.5f);
		Fl->DTextFit(C, TEXT("NEW MANAGER"), 960, 136, 64, 560, 0.55f, Wt, EPFAlign::Center, EPFFont::Gold);
		Fl->DTex(C, TEXT("vfx_starburst"), 700, 190, 520, 520, FLinearColor(1, 1, 1, 0.55f));
		if (!Cl.Badge.IsEmpty()) { const FVector2D A = Fl->DP(820, 310); Fl->Tex(C, Cl.Badge, A.X, A.Y, 280 * Fl->MU, 280 * Fl->MU); }
		Fl->DTextFit(C, Cl.Name.ToUpper(), 960, 620, 80, 1080, 0.7f, Wt, EPFAlign::Center, EPFFont::Gold);
		Fl->DTextFit(C, FString::Printf(TEXT("%s  -  %s TAKES CHARGE"), *Sim.DivisionName(Cl.Division).ToUpper(), *S.ManagerName.ToUpper()), 960, 712, 44, 1080, 0.75f, Cy, EPFAlign::Center);
		Fl->DTextFit(C, FString::Printf(TEXT("THE BOARD EXPECT A FINISH AROUND %s. STAY UP AT ALL COSTS."), *Ordinal(Sim.Expectation(S.UserClub))), 960, 764, 44, 1080, 0.75f, Pale, EPFAlign::Center);
		if (FMath::Fmod(Fl->Time, 1.f) < 0.7f)
		{
			const float W = Fl->DMeasure(TEXT("PRESS A"), 1.f) + 60;
			Fl->DTexFit(C, TEXT("pad_a"), 960 - W * 0.5f, 850, 48, 48);
			Fl->DTextV(C, TEXT("PRESS A"), 960 - W * 0.5f + 60, 850, 48, 1.f, Gold);
		}
		break;
	}
	case EPFCScreen::Message:
	{
		Fl->DPanel(C, TEXT("cyan"), 360, 330, 1200, 380);
		Fl->DTexFit(C, TEXT("ico_whistle_hd"), 420, 380, 110, 90);
		const int32 NL = FMath::Max(1, Fl->DTextWrap(C, Message.ToUpper(), 560, 400, 940, 0.75f, Wt, EPFAlign::Left, 5, 1.6f));
		(void)NL;
		Fl->DTexFit(C, TEXT("pad_a"), 1380, 630, 44, 44);
		Fl->DTextV(C, TEXT("OK"), 1434, 630, 44, 0.75f, Gold);
		Fl->DHints(C, { TEXT("A:OK") });
		break;
	}
	case EPFCScreen::Hub: DrawHub(C); break;
	case EPFCScreen::MatchChoice:
	{
		DrawHeader(C, TEXT("MATCH DAY"));
		TArray<FPFMenuItem> MI;
		MI.Add({ TEXT("PLAY IT"), [this]() { static const TCHAR* LL[] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") }; return FString::Printf(TEXT("HALVES %s"), LL[HalfLenSetting % 4]); }, [](int32) {} });
		MI.Add({ TEXT("MANAGE IT") }); MI.Add({ TEXT("INSTANT RESULT") }); MI.Add({ TEXT("BACK") });
		MI[0].Icon = TEXT("medal_ball"); MI[1].Icon = TEXT("ico_clipboard"); MI[2].Icon = TEXT("ico_bolt"); MI[3].Icon = TEXT("ico_home");
		Fl->DrawMenu(C, TEXT("HOW DO YOU WANT IT?"), MI, Sel, 80, 220, 760, 76, 18);
		DrawFixtureCard(C, Sim.UserFixture(), 900, 118, 984, 380);
		static const TCHAR* Why[] = { TEXT("YOU ARE ON THE PITCH: PLAY THE WHOLE MATCH WITH THE PAD. LEFT / RIGHT CHANGES THE HALF LENGTH."),
			TEXT("WATCH IT AT SPEED FROM THE DUGOUT: THE BIG MOMENTS ARE SHOWN AS HIGHLIGHTS."),
			TEXT("SKIP STRAIGHT TO THE FINAL SCORE."), TEXT("BACK TO THE OFFICE.") };
		Fl->DPanel(C, TEXT("royal"), 900, 520, 984, 300, TEXT("MATCH DAY"));
		Fl->DTextWrap(C, Why[FMath::Clamp(Sel, 0, 3)], 950, 600, 880, 0.75f, FLinearColor(0.9f, 0.94f, 1.f), EPFAlign::Left, 5, 1.6f);
		(void)LenL;
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("LR:HALF LENGTH"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Squad: case EPFCScreen::Academy:
	{
		const bool bAc = Screen == EPFCScreen::Academy;
		DrawHeader(C, bAc ? TEXT("YOUTH ACADEMY") : TEXT("SQUAD"));
		const TArray<int32> L = SquadList(bAc);
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col; TArray<FString> Style;
		const TArray<int32> XI = bAc ? TArray<int32>() : Sim.BestXI(S.UserClub);
		for (int32 Id : L)
		{
			const FPFPerson* P = Sim.Person(Id);
			Rows.Add({ FString::FromInt(P->Number), FString::Printf(TEXT("@pos:%d"), (int32)P->Role), P->Name.ToUpper(), FString::FromInt(P->Age), FString::FromInt(P->Ovr()), FString::Printf(TEXT("@stars:%d"), StarsN(P->Ovr())), Money(Sim.Value(*P)),
				FString::Printf(TEXT("%d/%d"), P->SeasonApps, P->SeasonGoals), P->InjuryWeeks > 0 ? FString::Printf(TEXT("INJ %dW"), P->InjuryWeeks) : P->bDropped ? TEXT("DROPPED") : P->ContractYears <= 1 && !bAc ? TEXT("CONTRACT ENDS") : (P->bListed ? TEXT("LISTED") : TEXT("")) });
			Col.Add(P->InjuryWeeks > 0 ? FLinearColor(1.f, 0.6f, 0.55f) : Wt);
			Style.Add(bAc || XI.Contains(Id) ? RowStyleOf(P->Role) : TEXT("row_sub"));
		}
		DrawList(C, bAc ? FString::Printf(TEXT("ACADEMY  -  %d PLAYERS"), L.Num()) : FString::Printf(TEXT("FIRST TEAM  -  %d PLAYERS  -  COLOURED ROWS ARE THE STARTING XI"), L.Num()),
			{ TEXT("NO"), TEXT("POS"), TEXT("NAME"), TEXT("AGE"), TEXT("OVR"), TEXT("RATING"), TEXT("VALUE"), TEXT("APP/GLS"), TEXT("") },
			{ 0, 70, 160, 640, 740, 840, 1080, 1280, 1440 }, Rows, Col, 236, &Style, 34);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:PLAYER"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::PlayerCard:
	{
		const FPFPerson* P = Sim.Person(SelPerson);
		DrawHeader(C, TEXT("PLAYER"));
		if (!P) break;
		DrawPersonCard(C, *P, false, 60, 118, 860, 892);
		TArray<FPFMenuItem> MI;
		if (P->bAcademy) { MI.Add({ TEXT("PROMOTE TO FIRST TEAM") }); MI.Add({ TEXT("RELEASE") }); MI.Add({ TEXT("BACK") }); }
		else { MI.Add({ P->bDropped ? TEXT("PUT BACK IN CONTENTION") : TEXT("DROP FROM THE XI") }); MI.Add({ TEXT("OFFER NEW CONTRACT") }); MI.Add({ P->bListed ? TEXT("TAKE OFF TRANSFER LIST") : TEXT("TRANSFER LIST") }); MI.Add({ TEXT("ACCEPT BEST OFFER") }); MI.Add({ TEXT("RELEASE") }); MI.Add({ TEXT("BACK") }); }
		Fl->DrawMenu(C, TEXT("OPTIONS"), MI, Sel, 1020, 200, 840, 60, 12);
		Fl->DPanel(C, TEXT("royal"), 980, 660, 904, 350, TEXT("OFFERS FOR HIM"));
		float Y = 730; int32 NOff = 0;
		for (const FPFBid& B : S.Bids) if (B.Person == P->Id && B.Status == 0 && !B.bByUser && Y < 960)
		{
			Fl->DTexFit(C, TEXT("ico_coins"), 1020, Y + 2, 36, 36);
			Fl->DTextFit(C, FString::Printf(TEXT("%s OFFER %s"), *S.Clubs[B.FromClub].Name.ToUpper(), *Money(B.Fee)), 1070, Y, 40, 780, 0.75f, Gold);
			Y += 48; NOff++;
		}
		if (!NOff) Fl->DTextWrap(C, P->bListed ? TEXT("NO OFFERS YET.") : TEXT("NO OFFERS. TRANSFER LIST HIM TO INVITE BIDS."), 1020, 740, 820, 0.75f, Pale);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Tactics:
	{
		DrawHeader(C, TEXT("TACTICS"));
		const FString Form = Sim.UserClub().Formation, Train = S.Training, Len = LenL[HalfLenSetting % 4];
		TArray<FPFMenuItem> MI;
		MI.Add({ TEXT("FORMATION"), [Form]() { return Form; }, [](int32) {} }); MI.Last().Icon = TEXT("ico_tactics");
		MI.Add({ TEXT("TRAINING FOCUS"), [Train]() { return Train.ToUpper(); }, [](int32) {} }); MI.Last().Icon = TEXT("ico_cone2");
		MI.Add({ TEXT("HALF LENGTH (PLAY)"), [Len]() { return Len; }, [](int32) {} }); MI.Last().Icon = TEXT("ico_bolt");
		Fl->DrawMenu(C, TEXT("SET UP"), MI, Sel, 80, 220, 780, 76, 18);
		Fl->DPanel(C, TEXT("royal"), 60, 540, 820, 300, TEXT("THE COACH SAYS"));
		Fl->DTextWrap(C, TEXT("YOUTH FOCUS GROWS THE ACADEMY FASTER. FITNESS KEEPS THE SQUAD FRESH. THE BEST XI IS PICKED FOR YOU FROM WHO IS FIT AND IN CONTENTION."), 100, 620, 740, 0.75f, FLinearColor(0.9f, 0.94f, 1.f), EPFAlign::Left, 6, 1.6f);
		// the formation board with the club's shirts
		Fl->DPanel(C, TEXT("silver"), 910, 118, 974, 892);
		const float BX = 960, BY = 180, BW = 874, BH = 770;
		for (int32 s = 0; s < 10; ++s) Fl->DBox(C, BX + s * BW / 10.f, BY, BW / 10.f, BH, s % 2 ? FLinearColor(0.09f, 0.42f, 0.12f, 1) : FLinearColor(0.11f, 0.5f, 0.15f, 1));
		const FLinearColor Ln(1, 1, 1, 0.7f);
		Fl->DBox(C, BX, BY, BW, 3, Ln); Fl->DBox(C, BX, BY + BH - 3, BW, 3, Ln); Fl->DBox(C, BX, BY, 3, BH, Ln); Fl->DBox(C, BX + BW - 3, BY, 3, BH, Ln); Fl->DBox(C, BX + BW * 0.5f - 1, BY, 3, BH, Ln);
		const float PBW = BW * 16.5f / 105.f, PBH = BH * 40.3f / 68.f;
		Fl->DBox(C, BX, BY + (BH - PBH) * 0.5f, PBW, 3, Ln); Fl->DBox(C, BX, BY + (BH + PBH) * 0.5f, PBW, 3, Ln); Fl->DBox(C, BX + PBW, BY + (BH - PBH) * 0.5f, 3, PBH, Ln);
		Fl->DBox(C, BX + BW - PBW, BY + (BH - PBH) * 0.5f, PBW, 3, Ln); Fl->DBox(C, BX + BW - PBW, BY + (BH + PBH) * 0.5f, PBW, 3, Ln); Fl->DBox(C, BX + BW - PBW, BY + (BH - PBH) * 0.5f, 3, PBH, Ln);
		const TArray<FVector2D> Slots = PFWorld::FormationSlots(Form);
		const TArray<int32> XI = Sim.BestXI(S.UserClub);
		const FPFClub* WClub = PFWorld::FindClub(Sim.UserClub().ClubId);   // v0.11: the 92 clubs have no jersey art (the kit colour is drawn)
		const FString Jersey = WClub && !WClub->JerseyHome.IsEmpty() ? WClub->JerseyHome : FString();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const float PX = BX + 60 + FMath::Min(1.f, Slots[i].X / 0.78f) * (BW - 120), PY = BY + BH * 0.5f + Slots[i].Y * (BH * 0.42f);
			if (!Jersey.IsEmpty()) { const FVector2D A = Fl->DP(PX - 36, PY - 32); Fl->Tex(C, i == 0 ? FString::Printf(TEXT("GameData/Jerseys/%s_keeper1.png"), *Sim.UserClub().ClubId) : Jersey, A.X, A.Y, 72 * Fl->MU, 64 * Fl->MU); }
			else
			{
				const FPFKit& K = i == 0 ? Sim.UserClub().Kits.Keeper1 : Sim.UserClub().Kits.Home;
				Fl->DBox(C, PX - 22, PY - 26, 44, 44, FLinearColor(0.02f, 0.03f, 0.1f, 1));
				Fl->DBox(C, PX - 19, PY - 23, 38, 26, K.Shirt); Fl->DBox(C, PX - 19, PY + 3, 38, 12, K.Shorts);
			}
			if (XI.IsValidIndex(i)) Fl->DTextFit(C, Sim.Person(XI[i])->Name.ToUpper(), PX, PY + 22, 26, 170, 0.5f, Wt, EPFAlign::Center);
		}
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Table:
	{
		DrawHeader(C, TEXT("LEAGUE TABLES"));
		Tabs(TableDiv, 118);
		const TArray<FPFTableRow> T = Sim.Table(TableDiv);
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col; TArray<FString> Style;
		const int32 N = T.Num();
		for (int32 i = 0; i < N; ++i)
		{
			const FPFTableRow& R = T[i];
			const FPFCareerClub& K = S.Clubs[R.Club];
			const bool bUp = TableDiv > 0 && i < (TableDiv == 3 ? 4 : 3);   // v0.11: 3 / 3 / 4 up, League Two is the floor
			const bool bDown = TableDiv < PF_NUM_DIVS - 1 && i >= N - (TableDiv == 2 ? 4 : 3);
			const TArray<TPair<TCHAR, FString>> Fm = FormOf(R.Club, 1);
			Rows.Add({ FString::FromInt(i + 1), TEXT("@badge:") + K.Badge, K.Name.ToUpper(), FString::FromInt(R.P), FString::FromInt(R.W), FString::FromInt(R.D), FString::FromInt(R.L), FString::FromInt(R.GF), FString::FromInt(R.GA), FString::FromInt(R.GD()), FString::FromInt(R.Pts),
				bUp ? TEXT("@up") : bDown ? TEXT("@down") : TEXT("") });
			Col.Add(R.Club == S.UserClub ? FLinearColor(1.f, 0.95f, 0.5f) : Wt);
			Style.Add(R.Club == S.UserClub ? TEXT("row_mf") : bUp ? TEXT("row_df") : bDown ? TEXT("row_fw") : FString());
		}
		const int32 KeepSel = Sel; Sel = -1;
		DrawList(C, FString(), { TEXT("POS"), TEXT(""), TEXT("CLUB"), TEXT("P"), TEXT("W"), TEXT("D"), TEXT("L"), TEXT("F"), TEXT("A"), TEXT("GD"), TEXT("PTS"), TEXT("") },
			{ 0, 70, 120, 900, 1000, 1100, 1200, 1300, 1400, 1500, 1610, 1700 }, Rows, Col, 236, &Style, 28, false);
		Sel = KeepSel;
		Fl->DHints(C, { TEXT("LR:LEAGUE"), TEXT("UD:SCROLL"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Fixtures:
	{
		DrawHeader(C, TEXT("FIXTURES"));
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col; TArray<int32> Md;
		for (const FPFFixture& Fx : S.Fixtures)
		{
			if (Fx.Home != S.UserClub && Fx.Away != S.UserClub) continue;
			const bool bHome = Fx.Home == S.UserClub;
			FString Res = TEXT("-"), Pill;
			FLinearColor RC = Pale;
			if (Fx.Played())
			{
				Res = FString::Printf(TEXT("%d - %d%s"), Fx.HG, Fx.AG, Fx.bPens ? TEXT(" P") : TEXT(""));
				const int32 GF = bHome ? Fx.HG : Fx.AG, GA = bHome ? Fx.AG : Fx.HG;
				const bool bW = GF > GA || (Fx.bPens && Fx.PenWinner == S.UserClub), bL = !bW && (GF < GA || Fx.bPens);
				RC = bW ? Good : bL ? Bad : Wt;
				Pill = bW ? TEXT("@form:W") : bL ? TEXT("@form:L") : TEXT("@form:D");
			}
			const FPFCareerClub& O = S.Clubs[bHome ? Fx.Away : Fx.Home];
			Rows.Add({ FString::FromInt(Fx.Matchday + 1), Sim.CompName(Fx.Comp).ToUpper(), bHome ? TEXT("HOME") : TEXT("AWAY"), TEXT("@badge:") + O.Badge, O.Name.ToUpper(), Res, Pill });
			Col.Add(RC); Md.Add(Fx.Matchday);
		}
		{
			TArray<int32> Ord; for (int32 i = 0; i < Rows.Num(); ++i) Ord.Add(i);
			Ord.StableSort([&Md](int32 A, int32 B) { return Md[A] < Md[B]; });
			TArray<TArray<FString>> R2; TArray<FLinearColor> C2;
			for (int32 i : Ord) { R2.Add(Rows[i]); C2.Add(Col[i]); }
			Rows = MoveTemp(R2); Col = MoveTemp(C2);
		}
		DrawList(C, TEXT("YOUR SEASON"), { TEXT("WK"), TEXT("COMPETITION"), TEXT(""), TEXT(""), TEXT("OPPONENT"), TEXT("RESULT"), TEXT("") }, { 0, 90, 560, 700, 760, 1380, 1580 }, Rows, Col, 236, nullptr, 34, false);
		Fl->DHints(C, { TEXT("UD:SCROLL"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Transfers:
	{
		DrawHeader(C, TEXT("TRANSFER MARKET"));
		const TArray<int32> L = TransferList();
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col;
		for (int32 Id : L)
		{
			const FPFPerson* P = Sim.Person(Id);
			Rows.Add({ P->Name.ToUpper(), FString::Printf(TEXT("@pos:%d"), (int32)P->Role), FString::FromInt(P->Age), FString::FromInt(P->Ovr()), FString::Printf(TEXT("@stars:%d"), StarsN(P->Ovr())),
				P->Club >= 0 ? TEXT("@badge:") + S.Clubs[P->Club].Badge : FString(), P->Club >= 0 ? S.Clubs[P->Club].Name.ToUpper() : TEXT("FREE AGENT"), Money(Sim.Value(*P)), P->bListed ? TEXT("LISTED") : TEXT("") });
			Col.Add(P->bListed ? Good : Wt);
		}
		static const TCHAR* Roles[] = { TEXT("ALL"), TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") };
		static const TCHAR* Sorts[] = { TEXT("RATING"), TEXT("AGE"), TEXT("VALUE") };
		const FString Src = TransferDiv == PF_NUM_DIVS ? TEXT("FREE AGENTS") : Sim.DivisionName(TransferDiv).ToUpper();
		// the filter strip: source (left / right), position (Y), sort (X), window, budget
		Fl->DNine(C, TEXT("btn_selected"), 80, 118, 560, 50, 0.4f);
		Fl->DTexFit(C, TEXT("arrow_l"), 136, 128, 20, 30); Fl->DTexFit(C, TEXT("arrow_r"), 604, 128, 20, 30);
		Fl->DTextFit(C, Src, 380, 118, 50, 420, 0.75f, Wt, EPFAlign::Center);
		Fl->DNine(C, TEXT("btn_normal"), 660, 118, 270, 50, 0.4f); Fl->DTexFit(C, TEXT("pad_y"), 672, 124, 38, 38); Fl->DTextV(C, FString::Printf(TEXT("POS %s"), Roles[TransferRole]), 720, 118, 50, 0.75f, Wt);
		Fl->DNine(C, TEXT("btn_normal"), 946, 118, 330, 50, 0.4f); Fl->DTexFit(C, TEXT("pad_x"), 958, 124, 38, 38); Fl->DTextV(C, FString::Printf(TEXT("SORT %s"), Sorts[TransferSort]), 1006, 118, 50, 0.75f, Wt);
		Fl->DNine(C, S.bWindowOpen ? TEXT("row_df") : TEXT("row_fw"), 1292, 122, 250, 42, 0.4f);
		Fl->DTextV(C, S.bWindowOpen ? TEXT("WINDOW OPEN") : TEXT("WINDOW SHUT"), 1417, 122, 42, 0.75f, Wt, EPFAlign::Center);
		Fl->DTexFit(C, TEXT("ico_gbp"), 1560, 120, 40, 46);
		Fl->DTextFit(C, Money(Sim.UserClub().TransferBudget), 1610, 118, 50, 230, 0.75f, Gold);
		DrawList(C, FString(), { TEXT("NAME"), TEXT("POS"), TEXT("AGE"), TEXT("OVR"), TEXT("RATING"), TEXT(""), TEXT("CLUB"), TEXT("VALUE"), TEXT("") }, { 0, 420, 520, 610, 700, 930, 980, 1450, 1630 }, Rows, Col, 276, nullptr, 34);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("LR:LEAGUE"), TEXT("Y:POSITION"), TEXT("X:SORT"), TEXT("A:BID"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::TransferTarget:
	{
		const FPFPerson* P = Sim.Person(SelPerson);
		DrawHeader(C, TEXT("MAKE A BID"));
		if (!P) break;
		DrawPersonCard(C, *P, false, 60, 118, 860, 892);
		const int64 Fee = P->Club < 0 ? 0 : FMath::Max<int64>(0, int64(Sim.Value(*P) * (1.f + 0.1f * BidFeeStep)));
		const int32 Wage = FMath::Max(100, int32(Sim.WageDemand(*P, S.UserClub) * (1.f + 0.1f * BidWageStep)));
		Fl->DPanel(C, TEXT("gold"), 980, 118, 904, 520, P->Club >= 0 ? FString::Printf(TEXT("BID TO %s"), *S.Clubs[P->Club].Name.ToUpper()) : TEXT("FREE AGENT"));
		if (P->Club >= 0 && !S.Clubs[P->Club].Badge.IsEmpty()) { const FVector2D A = Fl->DP(1780, 190); Fl->Tex(C, S.Clubs[P->Club].Badge, A.X, A.Y, 70 * Fl->MU, 70 * Fl->MU); }
		TArray<FPFMenuItem> MI;
		const FString FS = Money(Fee), WS = Money(Wage) + TEXT("/WK");
		MI.Add({ TEXT("FEE"), [FS]() { return FS; }, [](int32) {} }); MI.Last().Icon = TEXT("ico_gbp");
		MI.Add({ TEXT("WAGE"), [WS]() { return WS; }, [](int32) {} }); MI.Last().Icon = TEXT("ico_wage");
		MI.Add({ TEXT("SUBMIT BID") }); MI.Last().Icon = TEXT("ico_contract");
		Fl->DrawMenu(C, FString(), MI, Sel, 1060, 280, 760, 66, 16);
		Fl->DTextFit(C, FString::Printf(TEXT("YOUR BUDGET %s"), *Money(Sim.UserClub().TransferBudget)), 1030, 540, 40, 800, 0.75f, Gold);
		Fl->DTextFit(C, FString::Printf(TEXT("WAGES %s / %s A WEEK"), *Money(Sim.SquadWages(S.UserClub)), *Money(Sim.UserClub().WageBudget)), 1030, 580, 40, 800, 0.5f, Pale);
		Fl->DPanel(C, TEXT("royal"), 980, 656, 904, 354, TEXT("YOUR BIDS FOR HIM"));
		float Y = 730; int32 NB = 0;
		for (const FPFBid& B : S.Bids) if (B.Person == P->Id && B.bByUser && Y < 960) { Fl->DTextFit(C, (B.Note.IsEmpty() ? FString(TEXT("BID PENDING")) : B.Note).ToUpper(), 1020, Y, 40, 820, 0.5f, Pale); Y += 44; NB++; }
		if (!NB) Fl->DTextWrap(C, TEXT("NONE YET. SET THE FEE AND WAGE WITH LEFT / RIGHT, THEN SUBMIT."), 1020, 740, 820, 0.75f, Pale);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SUBMIT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Scouting:
	{
		DrawHeader(C, TEXT("SCOUTING"));
		TArray<FPFMenuItem> MI;
		for (const FPFScout& Sc : S.Scouts)
		{
			const FString V = Sc.WeeksLeft > 0 ? FString::Printf(TEXT("%s  %dW"), PFRegionName(Sc.Region), Sc.WeeksLeft).ToUpper() : FString(TEXT("IDLE - SEND"));
			MI.Add({ FString::Printf(TEXT("%s %s"), *Sc.Name.ToUpper(), *FString::ChrN(Sc.Quality, '*')), [V]() { return V; } });
			MI.Last().Icon = TEXT("ico_scout");
		}
		const FString Reg = FString(PFRegionName((EPFRegion)RegionSel)).ToUpper();
		MI.Add({ TEXT("WATCH YOUTH MATCH"), [Reg]() { return Reg; }, [](int32) {} }); MI.Last().Icon = TEXT("medal_ball");
		MI.Add({ S.Scouts.Num() < 4 ? TEXT("HIRE A SCOUT") : TEXT("SCOUT TEAM FULL") }); MI.Last().Icon = TEXT("ico_contract");
		int32 NP = 0; for (int32 Id : S.Prospects) if (const FPFPerson* P = Sim.Person(Id)) if (P->Club < 0) NP++;
		MI.Add({ FString::Printf(TEXT("PROSPECTS (%d)"), NP) }); MI.Last().Icon = TEXT("ico_star5");
		Fl->DrawMenu(C, TEXT("SCOUT NETWORK"), MI, Sel, 80, 220, 1000, 64, 14);
		Fl->DPanel(C, TEXT("royal"), 1140, 118, 744, 892, TEXT("WORLD SCOUTING"));
		Fl->DTexFit(C, TEXT("ico_globe"), 1362, 200, 300, 300);
		Fl->DTexFit(C, TEXT("arrow_l"), 1190, 540, 30, 44); Fl->DTexFit(C, TEXT("arrow_r"), 1804, 540, 30, 44);
		Fl->DTextFit(C, Reg, 1512, 532, 60, 560, 1.f, Gold, EPFAlign::Center);
		Fl->DTextWrap(C, TEXT("THE REGION FOR SCOUTS AND YOUTH MATCHES: LEFT / RIGHT ON WATCH YOUTH MATCH."), 1190, 630, 650, 0.5f, Cy, EPFAlign::Left, 3, 1.6f);
		Fl->DTextWrap(C, TEXT("YOU NEVER SEE A KID'S STATS. WATCH THE MATCH: THE TALENTED ONES ARE FASTER, SHARPER AND CLEANER ON THE BALL."), 1190, 760, 650, 0.75f, FLinearColor(0.9f, 0.94f, 1.f), EPFAlign::Left, 6, 1.6f);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("LR:REGION"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Prospects:
	{
		DrawHeader(C, TEXT("PROSPECTS"));
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col;
		for (int32 Id : S.Prospects) if (const FPFPerson* P = Sim.Person(Id)) if (P->Club < 0)
		{ Rows.Add({ P->Name.ToUpper(), FString::Printf(TEXT("@pos:%d"), (int32)P->Role), FString::FromInt(P->Age), FString(PFRegionName(P->Region)).ToUpper(), TEXT("? ? ?") }); Col.Add(Wt); }
		DrawList(C, Message.IsEmpty() ? TEXT("A: SIGN FOR THE ACADEMY") : Message.ToUpper(), { TEXT("NAME"), TEXT("POS"), TEXT("AGE"), TEXT("REGION"), TEXT("ABILITY") }, { 0, 520, 640, 760, 1300 }, Rows, Col, 236, nullptr, 36);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SIGN"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Club:
	{
		DrawHeader(C, TEXT("OFFICE"));
		if (S.UserClub < 0) break;
		const FPFCareerClub& Uc = S.Clubs[S.UserClub];
		auto Line = [&](float X, float Y, const FString& K, const FString& V, FLinearColor VC)
		{
			Fl->DTextV(C, K, X, Y, 42, 0.5f, Cy);
			Fl->DTextFit(C, V, X + 300, Y, 42, 500, 0.75f, VC);
		};
		Fl->DPanel(C, TEXT("royal"), 60, 118, 890, 440, TEXT("THE CLUB"));
		if (!Uc.Badge.IsEmpty()) { const FVector2D A = Fl->DP(100, 200); Fl->Tex(C, Uc.Badge, A.X, A.Y, 180 * Fl->MU, 180 * Fl->MU); }
		Fl->DTextFit(C, Uc.Name.ToUpper(), 310, 200, 50, 600, 1.f, Gold);
		Fl->DStars(C, StarsN(30 + Uc.Prestige * 12), 310, 262, 36);
		Line(310, 310, TEXT("CITY"), Uc.City.ToUpper(), Wt);
		Line(310, 356, TEXT("GROUND"), Uc.StadiumName.ToUpper(), Wt);
		Line(100, 430, TEXT("ACADEMY"), FString::Printf(TEXT("LEVEL %d  -  %d PLAYERS"), Uc.FacilityLevel, Uc.Academy.Num()), Wt);
		Line(100, 476, TEXT("DIVISION"), Sim.DivisionName(Uc.Division).ToUpper(), Wt);
		Fl->DPanel(C, TEXT("gold"), 970, 118, 914, 440, TEXT("FINANCES"));
		Fl->DTexFit(C, TEXT("ico_briefcase"), 1010, 200, 120, 100);
		Line(1160, 200, TEXT("BANK"), Money(Uc.Balance), Uc.Balance < 0 ? Bad : Gold);
		Line(1160, 250, TEXT("TRANSFER BUDGET"), Money(Uc.TransferBudget), Gold);
		Line(1010, 330, TEXT("WAGE BILL"), FString::Printf(TEXT("%s / %s"), *Money(Sim.SquadWages(S.UserClub)), *Money(Uc.WageBudget)), Wt);
		Fl->DBar(C, 1010, 390, 830, 36, Sim.SquadWages(S.UserClub) / FMath::Max(1.f, (float)Uc.WageBudget), FLinearColor(1.f, 0.7f, 0.2f));
		Fl->DTextV(C, TEXT("WAGE BILL AGAINST THE WEEKLY BUDGET"), 1010, 436, 40, 0.5f, Pale);
		Fl->DPanel(C, TEXT("royal"), 60, 574, 890, 436, TEXT("THE BOARD"));
		Line(100, 650, TEXT("BOARD EXPECTS"), FString::Printf(TEXT("FINISH AROUND %s"), *Ordinal(Sim.Expectation(S.UserClub))), Wt);
		Fl->DTextV(C, TEXT("CONFIDENCE"), 100, 720, 42, 0.5f, Cy);
		Fl->DBar(C, 100, 770, 800, 40, S.BoardConfidence / 100.f, StatCol(S.BoardConfidence / 100.f));
		Fl->DTextV(C, FString::Printf(TEXT("%d / 100"), S.BoardConfidence), 900, 820, 40, 0.75f, Wt, EPFAlign::Right);
		Fl->DPanel(C, TEXT("royal"), 970, 574, 914, 436, TEXT("THE MANAGER"));
		Line(1010, 650, TEXT("MANAGER"), S.ManagerName.ToUpper(), Gold);
		Line(1010, 700, TEXT("SEASONS AT CLUB"), FString::FromInt(S.SeasonsAtClub), Wt);
		Line(1010, 750, TEXT("TROPHIES"), FString::FromInt(S.Trophies), Wt);
		Fl->DTextV(C, TEXT("REPUTATION"), 1010, 810, 42, 0.5f, Cy);
		Fl->DBar(C, 1010, 860, 830, 40, S.Reputation / 100.f, FLinearColor(0.35f, 0.75f, 1.f));
		Fl->DTextV(C, FString::Printf(TEXT("%d / 100"), S.Reputation), 1840, 910, 40, 0.75f, Wt, EPFAlign::Right);
		Fl->DHints(C, { TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::History:
	{
		DrawHeader(C, TEXT("CAREER HISTORY"));
		TArray<TArray<FString>> Rows; TArray<FLinearColor> Col;
		for (const FString& H : S.History) { Rows.Add({ H.ToUpper() }); Col.Add(Wt); }
		DrawList(C, TEXT("SEASON BY SEASON"), { TEXT("") }, { 0 }, Rows, Col, 236, nullptr, 40, false);
		Fl->DHints(C, { TEXT("UD:SCROLL"), TEXT("B:BACK") });
		break;
	}
	case EPFCScreen::Offers:
	{
		Fl->DPanel(C, S.bUnemployed ? TEXT("crimson") : TEXT("gold"), 200, 60, 1520, 940);
		Fl->DTextFit(C, S.bUnemployed ? TEXT("OUT OF WORK") : TEXT("THE SUMMER"), 960, 100, 90, 1200, 0.9f, Wt, EPFAlign::Center, EPFFont::Gold);
		if (S.History.Num()) Fl->DTextFit(C, S.History.Last().ToUpper(), 960, 200, 44, 1360, 0.75f, Wt, EPFAlign::Center);
		for (int32 i = 0; i < 3 && i < S.News.Num(); ++i) Fl->DTextFit(C, S.News[i].Text.ToUpper(), 960, 256 + i * 40, 36, 1360, 0.5f, Pale, EPFAlign::Center);
		TArray<FPFMenuItem> MI;
		for (const FPFOffer& O : S.Offers)
		{
			const FPFCareerClub& Oc = S.Clubs[O.Club];
			const FString V = Sim.DivisionName(Oc.Division).ToUpper();
			MI.Add({ FString::Printf(TEXT("JOIN %s"), *Oc.Name.ToUpper()), [V]() { return V; } });
			MI.Last().Icon = Oc.Badge;
		}
		if (!S.bUnemployed) { MI.Add({ FString::Printf(TEXT("STAY AT %s"), *Sim.UserClub().Name.ToUpper()) }); MI.Last().Icon = Sim.UserClub().Badge; }
		Fl->DrawMenu(C, S.Offers.Num() ? TEXT("JOB OFFERS") : TEXT("NO OFFERS - CARRY ON"), MI, Sel, 400, 480, 1120, 64, 14);
		Fl->DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT") });
		break;
	}
	default: break;
	}
}
