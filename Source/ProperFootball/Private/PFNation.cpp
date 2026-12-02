// v0.12 MY NATION, the packs and the sticker album (see PFNation.h). Sticker art: Tools/coupe/build_ui.py; the portraits are
// the owner's: GameData/Portraits/<nation>_<shirt>.png (or Mods/Portraits) replaces the placeholder bust as soon as it exists.
#include "PFNation.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#define COUPE(N) TEXT("GameData/UI/coupe/" N ".png")

static const TCHAR* TierNames[8] = { TEXT("BLANC"), TEXT("BRONZE"), TEXT("ARGENT"), TEXT("OR"), TEXT("PLATINE"), TEXT("SAPHIR"), TEXT("RUBIS"), TEXT("LÉGENDE") };
static const int32 TierUp[8] = { 0, 2, 4, 6, 8, 11, 14, 18 };
static const uint32 TierCol[8] = { 0xFAFAFC, 0xD68C52, 0xD6DEE8, 0xFFD654, 0xB0F0F0, 0x4A88FF, 0xFF4A5C, 0xFFFFFF };
static const int32 TierSell[8] = { 10, 25, 60, 140, 300, 700, 1500, 4000 };
static const int32 PackPrice[3] = { 500, 1500, 4000 };
static const TCHAR* PackName[3] = { TEXT("CLASSIQUE"), TEXT("OR"), TEXT("PRESTIGE") };
static const float PackOdds[3][8] = { { 58, 22, 10, 5, 2.6f, 1.4f, 0.7f, 0.3f }, { 30, 28, 20, 12, 5.5f, 2.8f, 1.2f, 0.5f }, { 0, 15, 27, 27, 16, 8.5f, 4.5f, 2 } };   // per cent, per sticker
static const TCHAR* TeamNames[] = { TEXT("Les Cosmopolites"), TEXT("Union des Nations"), TEXT("Étoile Mondiale"), TEXT("Les Voyageurs"), TEXT("République du Ballon"), TEXT("Les Sans Frontières") };

const TCHAR* UPFNation::TierName(int32 T) { return TierNames[FMath::Clamp(T, 0, 7)]; }
int32 UPFNation::TierBoost(int32 T) { return TierUp[FMath::Clamp(T, 0, 7)]; }
UPFNation* UPFNation::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; UGameInstance* GI = W ? W->GetGameInstance() : nullptr; return GI ? GI->GetSubsystem<UPFNation>() : nullptr; }
UPFFlow* UPFNation::F() const { return UPFFlow::Get(this); }
FString UPFNation::TeamName() const { return TeamNames[((NameIdx % 6) + 6) % 6]; }

// ------------------------------------------------------------------------------------------------ data
void UPFNation::Load()
{
	if (bLoaded) return;
	bLoaded = true;
	Rng = PF::FRng(FPlatformTime::Cycles64());
	for (int32& K : XI) K = -1;
	const TArray<FPFClub>& N = PFWorld::Nations();
	for (int32 n = 0; n < N.Num(); ++n)
	{
		FPFSquadFile Sq;
		PFWorld::LoadNationSquad(N[n].Id, Sq);
		// the album has exactly 22 places a nation, whatever a modded squad file holds
		for (int32 i = 0; i < 22; ++i)
		{
			FPerson P; P.Nation = n; P.Idx = i;
			if (Sq.Players.IsValidIndex(i)) P.P = Sq.Players[i]; else if (Sq.Players.Num()) P.P = Sq.Players[i % Sq.Players.Num()];
			P.Ovr = P.P.Stats.Overall(P.P.Role == EPFRole::GK);
			const FString File = FString::Printf(TEXT("%s_%d.png"), *N[n].Id, i + 1);
			const FString Mod = PFWorld::ModsDir() / TEXT("Portraits") / File, Own2 = TEXT("GameData/Portraits/") + File;
			P.Portrait = FPaths::FileExists(Mod) ? Mod : FPaths::FileExists(PF::DataPath(Own2)) ? Own2 : FString();
			People.Add(P);
		}
	}
	FString S;
	if (FFileHelper::LoadFileToString(S, *(FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt"))))
	{
		TArray<FString> L; S.ParseIntoArrayLines(L);
		for (const FString& Ln : L)
		{
			FString K, V;
			if (!Ln.Split(TEXT("="), &K, &V)) continue;
			TArray<FString> Parts; V.ParseIntoArray(Parts, TEXT(","));
			if (K == TEXT("francs")) Francs = FMath::Max<int64>(0, FCString::Atoi64(*V));
			else if (K == TEXT("formation")) { if (V == TEXT("4-4-2") || V == TEXT("4-3-3") || V == TEXT("5-3-2")) Formation = V; }
			else if (K == TEXT("kit")) { if (PFWorld::FindNation(V)) KitNation = V; }
			else if (K == TEXT("name")) NameIdx = FMath::Clamp(FCString::Atoi(*V), 0, 5);
			else if (K == TEXT("record") && Parts.Num() == 3) { Won = FCString::Atoi(*Parts[0]); Drawn = FCString::Atoi(*Parts[1]); Lost = FCString::Atoi(*Parts[2]); }
			else if (K == TEXT("started")) bStarted = V == TEXT("1");
			else if (K == TEXT("xi")) { for (int32 i = 0; i < 11 && i < Parts.Num(); ++i) XI[i] = FCString::Atoi(*Parts[i]); }
			else if (K == TEXT("own"))
				for (const FString& P : Parts)
				{
					FString A, B;
					if (!P.Split(TEXT(":"), &A, &B)) continue;
					const int32 Key = FCString::Atoi(*A), Cn = FCString::Atoi(*B);
					if (Key >= 0 && Key < People.Num() * 8 && Cn > 0) Own.Add(Key, FMath::Min(Cn, 9999));
				}
		}
	}
	if (bStarted) Fix();
}

void UPFNation::Save()
{
	if (bNoSave) return;
	FString O, X;
	for (const auto& KV : Own) O += FString::Printf(TEXT("%s%d:%d"), O.IsEmpty() ? TEXT("") : TEXT(","), KV.Key, KV.Value);
	for (int32 i = 0; i < 11; ++i) X += FString::Printf(TEXT("%s%d"), i ? TEXT(",") : TEXT(""), XI[i]);
	const FString S = FString::Printf(TEXT("started=%d\nfrancs=%lld\nformation=%s\nkit=%s\nname=%d\nrecord=%d,%d,%d\nxi=%s\nown=%s\n"), bStarted ? 1 : 0, Francs, *Formation, *KitNation, NameIdx, Won, Drawn, Lost, *X, *O);
	const FString File = FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt");
	// written beside and moved over, so a crash half way never eats the album
	if (FFileHelper::SaveStringToFile(S, *(File + TEXT(".tmp")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) IFileManager::Get().Move(*File, *(File + TEXT(".tmp")), true, true);
}

// a new album: enough men for any formation, from nations all over, and 500 francs
void UPFNation::Start()
{
	if (bStarted || People.Num() < 704) return;
	bStarted = true; Francs = 500;
	const int32 Want[4] = { 2, 6, 6, 4 };
	for (int32 r = 0; r < 4; ++r)
		for (int32 k = 0, Guard = 0; k < Want[r] && Guard < 20000; ++Guard)
		{
			const int32 P = Rng.Int(People.Num());
			if (int32(People[P].P.Role) != r || PFWorld::Nations()[People[P].Nation].Tier > 3 || Best(P) >= 0) continue;
			Give(P * 8 + (r > 0 && k == 0 ? 1 : 0)); ++k;
		}
	AutoPick();
	Save();
}

int32 UPFNation::Best(int32 P) const { for (int32 t = 7; t >= 0; --t) if (Own.Contains(P * 8 + t)) return t; return -1; }
FPFStats UPFNation::StatsOf(int32 Key) const
{
	const FPerson& P = People[Key / 8]; FPFStats S = P.P.Stats; const int32 B = TierUp[Key % 8];
	auto Up = [B](uint8& V) { V = uint8(FMath::Clamp(int32(V) + B, 1, 99)); };
	Up(S.Pace); Up(S.Accel); Up(S.Agility); Up(S.Control); Up(S.Passing); Up(S.Shooting); Up(S.Heading); Up(S.Tackling); Up(S.Positioning); Up(S.Reactions); Up(S.Stamina);
	if (P.P.Role == EPFRole::GK) Up(S.Keeping);
	return S;
}
int32 UPFNation::Ovr(int32 Key) const { return Key >= 0 && People.IsValidIndex(Key / 8) ? StatsOf(Key).Overall(People[Key / 8].P.Role == EPFRole::GK) : 0; }
float UPFNation::AlbumShare() const { int32 N = 0; for (int32 p = 0; p < People.Num(); ++p) N += Best(p) >= 0; return People.Num() ? N / float(People.Num()) : 0.f; }
int32 UPFNation::TeamOvr() const { int32 S = 0; for (int32 K : XI) S += Ovr(K); return FMath::RoundToInt(S / 11.f); }

// ------------------------------------------------------------------------------------------------ packs
int32 UPFNation::RollTier(int32 Pack, int32 MinTier)
{
	float Tot = 0; for (int32 t = MinTier; t < 8; ++t) Tot += PackOdds[Pack][t];
	float R = Rng.Unit() * Tot;
	for (int32 t = MinTier; t < 8; ++t) { R -= PackOdds[Pack][t]; if (R < 0 && PackOdds[Pack][t] > 0) return t; }
	return FMath::Max(MinTier, Pack == 2 ? 1 : 0);
}
int32 UPFNation::RollCard(int32 Pack, int32 MinTier) { return Rng.Int(People.Num()) * 8 + RollTier(Pack, MinTier); }

bool UPFNation::BuyPack(int32 Pack, bool bFree)
{
	if (!bFree) { if (Francs < PackPrice[Pack]) return false; Francs -= PackPrice[Pack]; }
	// the OR packet always holds an ARGENT or better, PRESTIGE an OR or better; the best is turned over last
	TArray<int32> Got;
	for (int32 i = 0; i < 5; ++i) Got.Add(RollCard(Pack, i == 0 ? (Pack == 1 ? 2 : Pack == 2 ? 3 : 0) : 0));
	Got.Sort([](int32 A, int32 B) { return A % 8 < B % 8; });
	for (int32 i = 0; i < 5; ++i) { OpenCards[i] = Got[i]; OpenNew[i] = Give(Got[i]); }
	Shown = 0; OpenT = 0.f; FlipT = -1.f;
	Save();
	return true;
}

int64 UPFNation::SellDoubles(bool bDo)
{
	int64 V = 0;
	for (auto& KV : Own) if (KV.Value > 1) { V += int64(KV.Value - 1) * TierSell[KV.Key % 8]; if (bDo) KV.Value = 1; }
	if (bDo) { Francs += V; Save(); }
	return V;
}

// ------------------------------------------------------------------------------------------------ the eleven
void UPFNation::AutoPick()
{
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	TArray<int32> Keys;
	for (const auto& KV : Own) if (KV.Key % 8 == Best(KV.Key / 8)) Keys.Add(KV.Key);
	Keys.Sort([this](int32 A, int32 B) { const int32 Oa = Ovr(A), Ob = Ovr(B); return Oa != Ob ? Oa > Ob : A < B; });
	for (int32 i = 0; i < 11; ++i)
	{
		XI[i] = -1;
		for (int32 k = 0; k < Keys.Num(); ++k) if (People[Keys[k] / 8].P.Role == R[i]) { XI[i] = Keys[k]; Keys.RemoveAt(k); break; }
	}
}

void UPFNation::Fix()
{
	// anything missing, doubled or out of place is filled again
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	TSet<int32> Used; bool bBad = false;
	for (int32 i = 0; i < 11; ++i)
	{
		const int32 K = XI[i];
		if (K < 0 || !Own.Contains(K) || People[K / 8].P.Role != R[i] || Used.Contains(K / 8)) { XI[i] = -1; bBad = true; } else Used.Add(K / 8);
	}
	if (!bBad) return;
	for (int32 i = 0; i < 11; ++i)
		if (XI[i] < 0)
		{
			int32 B = -1;
			for (const auto& KV : Own) if (People[KV.Key / 8].P.Role == R[i] && !Used.Contains(KV.Key / 8) && (B < 0 || Ovr(KV.Key) > Ovr(B))) B = KV.Key;
			XI[i] = B; if (B >= 0) Used.Add(B / 8);
		}
}

void UPFNation::Candidates(int32 Slot)
{
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	Cand.Reset();
	TSet<int32> Busy; for (int32 i = 0; i < 11; ++i) if (i != Slot && XI[i] >= 0) Busy.Add(XI[i] / 8);
	for (const auto& KV : Own) if (People[KV.Key / 8].P.Role == R[Slot] && !Busy.Contains(KV.Key / 8)) Cand.Add(KV.Key);
	Cand.Sort([this](int32 A, int32 B) { const int32 Oa = Ovr(A), Ob = Ovr(B); return Oa != Ob ? Oa > Ob : A < B; });
}

void UPFNation::SlotPos(int32 Slot, float& X, float& Y) const
{
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	int32 N = 0, K = 0;
	for (int32 i = 0; i < 11; ++i) if (R[i] == R[Slot]) { if (i == Slot) K = N; ++N; }
	const float Sp = FMath::Min(232.f, 1130.f / N);
	X = 620 + (K - (N - 1) * 0.5f) * Sp; Y = 1010 - 214 * (int32(R[Slot]) + 1) + 4;
}

void UPFNation::PlayMatch()
{
	UPFFlow* Fl = F();
	const TArray<FPFClub>& N = PFWorld::Nations();
	const FPFClub* Kit = PFWorld::FindNation(KitNation);
	if (!Fl || !Kit || !N.IsValidIndex(Opponent)) return;
	const FPFClub& Opp = N[Opponent];
	FPFMatchSetup S;
	S.Seed = FPlatformTime::Cycles64();
	S.Home.Name = TeamName(); S.Home.Short = TEXT("MOI"); S.Home.BadgePath = COUPE("cocarde"); S.Home.Figure = KitNation; S.Home.ClubSlug = KitNation; S.Home.bHuman = true;
	const TArray<FVector2D> Sl = PFWorld::FormationSlots(Formation); const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	for (int32 i = 0; i < 11; ++i)
	{
		if (XI[i] < 0) { Say(TEXT("YOUR TEAM IS NOT COMPLETE"), TEXT("Every place needs a sticker."), EPFNScreen::Team); return; }
		FPFPlayerSetup P; P.Name = People[XI[i] / 8].P.Name; P.Number = i + 1; P.Role = R[i]; P.Slot = Sl[i]; P.Stats = StatsOf(XI[i]); P.Sprite = KitNation;
		S.Home.XI.Add(P);
	}
	S.Away = PFWorld::NationTeam(Opp);
	PFWorld::DressTeams(S, Kit->Kits, Opp.Kits);
	static const TCHAR* St[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") };
	S.Stage = St[Rng.Int(3)]; S.StadiumSlug = KitNation;
	static const float Len[] = { 90.f, 150.f, 240.f, 300.f };
	S.HalfSeconds = Len[Fl->FriendlyLen % 4];
	const int32 Tier = Opp.Tier; const FString OppName = Opp.Name;
	Fl->StartMatch(S, [this, Tier, OppName](const FPFMatch& M)
	{
		const int32 A = M.Score[0], B = M.Score[1]; UPFFlow* Fw = F();
		int64 Win = 0; FString Head;
		if (M.bQuit) { Lost++; Head = TEXT("FORFAIT"); }
		else
		{
			Win = (A > B ? 400 + 120 * Tier : A == B ? 200 + 60 * Tier : 100) + 40 * FMath::Min(A, 5);
			(A > B ? Won : A == B ? Drawn : Lost)++;
			Head = A > B ? TEXT("VICTOIRE!") : A == B ? TEXT("MATCH NUL") : TEXT("DÉFAITE");
		}
		Francs += Win; Save();
		UE_LOG(LogPF, Display, TEXT("PFNATION match: %s %d-%d %s, quit %d, +%lld F, purse %lld F, record %d-%d-%d"), *TeamName(), A, B, *OppName, M.bQuit ? 1 : 0, Win, Francs, Won, Drawn, Lost);
		Say(Head, Win > 0 ? FString::Printf(TEXT("%d - %d against %s.  You earn %lld francs."), A, B, *OppName, Win) : FString(TEXT("You walked off. No francs this time.")), EPFNScreen::Hub);
		if (!Fw) return;
		if (M.bQuit) Fw->Go(EPFScreen::Nation); else { Fw->Go(EPFScreen::Result); Fw->AfterResult = [Fw]() { Fw->Go(EPFScreen::Nation); }; }
	});
}

// ------------------------------------------------------------------------------------------------ input
void UPFNation::Enter(bool bAlbum) { Load(); Start(); bFromMain = bAlbum; Sel = 0; Screen = bAlbum ? EPFNScreen::Album : EPFNScreen::Hub; }

void UPFNation::Tick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F();
	if (!Fl) return;
	const TArray<FPFClub>& N = PFWorld::Nations();
	if (N.Num() < 32 || People.Num() < 704) { if (Pad.pB) Fl->Go(EPFScreen::Main); return; }
	auto Move = [Fl]() { Fl->PlaySfx(TEXT("ui_move"), 0.5f); };
	auto Pick = [Fl]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); };
	switch (Screen)
	{
	case EPFNScreen::Hub:
		if (Pad.pDown) { Sel = (Sel + 1) % 5; Move(); }
		if (Pad.pUp) { Sel = (Sel + 4) % 5; Move(); }
		if (Pad.pA)
		{
			Pick();
			static const EPFNScreen To[] = { EPFNScreen::Opponent, EPFNScreen::Team, EPFNScreen::Packs, EPFNScreen::Album, EPFNScreen::Club };
			Screen = To[Sel]; bFromMain = false; Sel = Screen == EPFNScreen::Opponent ? Opponent : 0;
		}
		else if (Pad.pB) Fl->Go(EPFScreen::Main);
		break;
	case EPFNScreen::Opponent:
		Fl->CGridMove(Sel, Pad); Opponent = Sel;
		if (Pad.pX) { Sel = Opponent = Rng.Int(32); Move(); }
		if (Pad.pA) { Pick(); PlayMatch(); }
		else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 0; }
		break;
	case EPFNScreen::Team:
	{
		FVector2D D((Pad.pRight ? 1 : 0) - (Pad.pLeft ? 1 : 0), (Pad.pDown ? 1 : 0) - (Pad.pUp ? 1 : 0));
		if (!D.IsNearlyZero())
		{
			float X0, Y0; SlotPos(Sel, X0, Y0); int32 B = -1; float Bd = 1e9f;
			for (int32 i = 0; i < 11; ++i)
			{
				float X, Y; SlotPos(i, X, Y); const FVector2D V(X - X0, Y - Y0); const float Al = V.X * D.X + V.Y * D.Y, Ac = FMath::Abs(V.X * D.Y) + FMath::Abs(V.Y * D.X);
				if (Al > 20.f && Al + Ac * 2.2f < Bd && (D.X == 0.f || Ac < 60.f)) { Bd = Al + Ac * 2.2f; B = i; }
			}
			if (B >= 0) { Sel = B; Move(); }
		}
		if (Pad.pA) { Pick(); PickSlot = Sel; Candidates(Sel); Sel = FMath::Max(0, Cand.Find(XI[PickSlot])); Scroll = 0; Screen = EPFNScreen::Pick; }
		else if (Pad.pX) { Formation = Formation == TEXT("4-4-2") ? TEXT("4-3-3") : Formation == TEXT("4-3-3") ? TEXT("5-3-2") : TEXT("4-4-2"); Fix(); Save(); Pick(); }
		else if (Pad.pY) { AutoPick(); Save(); Pick(); }
		else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 1; Save(); }
		break;
	}
	case EPFNScreen::Pick:
	{
		const int32 Cn = Cand.Num(), Was = Sel;
		if (Pad.pRight && Sel + 1 < Cn) Sel++;
		if (Pad.pLeft && Sel > 0) Sel--;
		if (Pad.pDown) Sel = FMath::Min(Cn - 1, Sel + 5);
		if (Pad.pUp && Sel >= 5) Sel -= 5;
		Sel = FMath::Max(0, Sel);
		if (Sel != Was) Move();
		if (Pad.pA && Cand.IsValidIndex(Sel)) { XI[PickSlot] = Cand[Sel]; Save(); Pick(); Sel = PickSlot; Screen = EPFNScreen::Team; }
		else if (Pad.pB) { Sel = PickSlot; Screen = EPFNScreen::Team; }
		break;
	}
	case EPFNScreen::Packs:
		if (Pad.pRight) { Sel = (Sel + 1) % 3; Move(); }
		if (Pad.pLeft) { Sel = (Sel + 2) % 3; Move(); }
		if (Pad.pA) { if (BuyPack(Sel, false)) { Pick(); PickSlot = Sel; Screen = EPFNScreen::Open; } else Say(TEXT("NOT ENOUGH FRANCS"), TEXT("Win matches, or sell your doubles with Y."), EPFNScreen::Packs); }
		else if (Pad.pY) { const int64 V = SellDoubles(true); Pick(); Say(V > 0 ? TEXT("DOUBLES SOLD") : TEXT("NO DOUBLES"), V > 0 ? FString::Printf(TEXT("You get %lld francs. One copy of each sticker stays in the album."), V) : FString(TEXT("You have one copy of everything.")), EPFNScreen::Packs); }
		else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 2; }
		break;
	case EPFNScreen::Open:
		OpenT += Dt;
		if (FlipT >= 0.f)
		{
			const bool bBefore = FlipT < 0.25f; FlipT += Dt;
			if (bBefore && FlipT >= 0.25f) Fl->PlaySfx(OpenCards[Shown] % 8 >= 4 ? TEXT("crowd_goal") : TEXT("ui_select"), 0.8f);
			if (FlipT > 0.5f) { FlipT = -1.f; Shown++; }
		}
		else if (OpenT > 1.2f && Shown < 5 && (Pad.pA || Pad.pStart)) { FlipT = 0.f; Move(); }
		else if (Shown >= 5 && (Pad.pA || Pad.pB)) { Screen = EPFNScreen::Packs; Sel = PickSlot; }
		break;
	case EPFNScreen::Album:
		Fl->CGridMove(Sel, Pad);
		if (Pad.pA) { Pick(); PageNation = Sel; Sel = 0; Screen = EPFNScreen::Page; }
		else if (Pad.pB) { if (bFromMain) { Fl->Go(EPFScreen::Main); Fl->Sel = 2; } else { Screen = EPFNScreen::Hub; Sel = 3; } }
		break;
	case EPFNScreen::Page:
	{
		const int32 Was = Sel;
		if (Pad.pRight) Sel = Sel < 21 ? Sel + 1 : 21;
		if (Pad.pLeft) Sel = FMath::Max(0, Sel - 1);
		if (Pad.pDown && Sel + 8 < 22) Sel += 8;
		if (Pad.pUp && Sel >= 8) Sel -= 8;
		if (Pad.pRB) { PageNation = (PageNation + 1) % 32; Move(); }
		if (Pad.pLB) { PageNation = (PageNation + 31) % 32; Move(); }
		if (Sel != Was) Move();
		if (Pad.pA) { ZoomPerson = PageNation * 22 + Sel; ZoomTier = FMath::Max(0, Best(ZoomPerson)); Pick(); Screen = EPFNScreen::Zoom; }
		else if (Pad.pB) { Sel = PageNation; Screen = EPFNScreen::Album; }
		break;
	}
	case EPFNScreen::Zoom:
		if (Pad.pRight) { ZoomTier = (ZoomTier + 1) % 8; Move(); }
		if (Pad.pLeft) { ZoomTier = (ZoomTier + 7) % 8; Move(); }
		if (Pad.pB || Pad.pA) Screen = EPFNScreen::Page;
		break;
	case EPFNScreen::Club:
	{
		if (Pad.pDown || Pad.pUp) { Sel = 1 - Sel; Move(); }
		const int32 D = (Pad.pRight ? 1 : 0) - (Pad.pLeft ? 1 : 0);
		if (D != 0)
		{
			Move();
			if (Sel == 0) NameIdx = (NameIdx + D + 6) % 6;
			else { int32 k = N.IndexOfByPredicate([this](const FPFClub& X) { return X.Id == KitNation; }); KitNation = N[(k + D + 32) % 32].Id; }
		}
		if (Pad.pA || Pad.pB) { Save(); Screen = EPFNScreen::Hub; Sel = 4; Pick(); }
		break;
	}
	case EPFNScreen::Message:
		if (Pad.pA || Pad.pB || Pad.pStart) { Pick(); Screen = MsgNext; Sel = 0; }
		break;
	}
}

// ------------------------------------------------------------------------------------------------ the sticker
void UPFNation::DrawSticker(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A, float Sq)
{
	UPFFlow* Fl = F(); Load();
	if (!Fl || !People.IsValidIndex(Person)) return;
	const FPerson& P = People[Person]; const FPFClub& N = PFWorld::Nations()[P.Nation];
	Tier = FMath::Clamp(Tier, 0, 7);
	const float K = W / 300.f, H = W * 4.f / 3.f, T = Fl->Time + Person * 0.37f, Cx = X + W * 0.5f;
	auto Px = [&](float V) { return Cx + (V - 150.f) * K * Sq; };   // Sq squashes it round its middle (the turn-over)
	const FLinearColor Wt(1, 1, 1, A);
	// behind it: the legend's turning rays, a glow for ruby and sapphire
	if (Tier >= 5 && W > 120 && Sq > 0.95f)
		if (UTexture2D* R = Fl->GetTex(COUPE("rays")))
		{
			const float Rs = W * (Tier == 7 ? 2.0f : 1.6f);
			const FLinearColor Rc = Tier == 7 ? FLinearColor::MakeFromHSV8(uint8(FMath::Fmod(T * 40.f, 255.f)), 130, 255) : PFHex(TierCol[Tier]);
			FCanvasTileItem It(Fl->DP(Cx - Rs * 0.5f, Y + H * 0.5f - Rs * 0.5f), R->GetResource(), FVector2D(Rs, Rs) * Fl->MU, FLinearColor(Rc.R, Rc.G, Rc.B, A * (Tier == 7 ? 0.6f : 0.35f)));
			It.Rotation = FRotator(0, T * 14.f, 0); It.PivotPoint = FVector2D(0.5f, 0.5f); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
		}
	Fl->DTex(C, FString::Printf(TEXT("GameData/UI/coupe/back_%s.png"), *N.Id), Px(0), Y, W * Sq, H, Wt);
	// the man, cut to the picture window (17..283 x 17..316)
	auto Cut = [&](UTexture2D* Tx, float X0, float Y0, float W0, float H0)
	{
		const float L = FMath::Max(17.f, X0), R = FMath::Min(283.f, X0 + W0), U0 = FMath::Max(17.f, Y0), B = FMath::Min(316.f, Y0 + H0);
		if (R <= L || B <= U0) return;
		const float Tw = Tx->GetSizeX(), Th = Tx->GetSizeY();
		const FVector2D P0 = Fl->DP(Px(L), Y + U0 * K), P1 = Fl->DP(Px(R), Y + B * K);
		Fl->TexUV(C, Tx, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, (L - X0) / W0 * Tw, (U0 - Y0) / H0 * Th, (R - X0) / W0 * Tw, (B - Y0) / H0 * Th, Wt);
	};
	UTexture2D* Po = P.Portrait.IsEmpty() ? nullptr : Fl->GetTex(P.Portrait);
	if (Po) { const float S = FMath::Max(266.f / Po->GetSizeX(), 299.f / Po->GetSizeY()), Pw = Po->GetSizeX() * S, Ph = Po->GetSizeY() * S; Cut(Po, 150 - Pw * 0.5f, 316 - Ph, Pw, Ph); }
	else if (UTexture2D* Bu = Fl->GetTex(FString::Printf(TEXT("GameData/Nations/busts/%s_%s.png"), *N.Id, P.P.Role == EPFRole::GK ? TEXT("keeper") : TEXT("player")))) Cut(Bu, -15, 46, 330, 270);
	// the print effects: a sheen from silver up, hologram foil from platinum, the full rainbow on a legend
	auto Film = [&](const TCHAR* Nm, float U0, float V0, float Us, float Vs, float S, FLinearColor Col)
	{
		UTexture2D* Tx = Fl->GetTex(Nm); if (!Tx) return;
		const FVector2D P0 = Fl->DP(Px(17), Y + 17 * K), P1 = Fl->DP(Px(283), Y + 313 * K);
		FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(U0, V0), FVector2D(U0 + Us, V0 + Vs), FLinearColor(Col.R * S * A, Col.G * S * A, Col.B * S * A, 1.f));
		It.BlendMode = SE_BLEND_Additive; C->DrawItem(It);
	};
	if (Tier >= 4) Film(COUPE("foil"), T * 0.07f, T * 0.05f, 1.2f, 1.35f, Tier == 7 ? 0.27f : Tier == 4 ? 0.08f : 0.12f, Tier == 5 ? PFHex(0x80A8FF) : Tier == 6 ? PFHex(0xFF90A0) : FLinearColor::White);
	if (Tier >= 2) Film(COUPE("sheen"), -FMath::Fmod(T * (Tier == 7 ? 0.55f : 0.35f), 2.f) + 0.5f, 0.f, 0.9f, 0.5f, 0.08f + 0.04f * Tier, PFHex(TierCol[Tier]));
	const FLinearColor Fr = Tier == 7 ? FLinearColor::LerpUsingHSV(FLinearColor::White, FLinearColor::MakeFromHSV8(uint8(FMath::Fmod(T * 60.f, 255.f)), 110, 255), 0.7f) : FLinearColor::White;
	Fl->DTex(C, FString::Printf(TEXT("GameData/UI/coupe/frame_%d.png"), Tier), Px(0), Y, W * Sq, H, FLinearColor(Fr.R, Fr.G, Fr.B, A));
	if (Sq < 0.6f) return;
	// rating in a hexagon, position under it, flag opposite, name plate
	const FLinearColor Ink = PFHex(0x0A1650, A);
	Fl->DTex(C, COUPE("hex"), Px(10), Y + 8 * K, 84 * K * Sq, 84 * K, Ink); Fl->DTex(C, COUPE("hex"), Px(14), Y + 12 * K, 76 * K * Sq, 76 * K, PFHex(TierCol[Tier], A));
	Fl->CTxV(C, FString::FromInt(Ovr(Person * 8 + Tier)), Px(51), Y + 12 * K, 76 * K, 48 * K, Ink, EPFAlign::Center, true);
	static const TCHAR* Ro[4] = { TEXT("GK"), TEXT("DEF"), TEXT("MID"), TEXT("ATT") };
	Fl->DBox(C, Px(24), Y + 92 * K, 56 * K * Sq, 26 * K, PFHex(0xDC202E, A)); Fl->CTxV(C, Ro[int32(P.P.Role)], Px(52), Y + 92 * K, 26 * K, 24 * K, Wt, EPFAlign::Center);
	Fl->CFlag(C, N.Id, Px(206), Y + 28 * K, 66 * K * Sq, 44 * K, false, A);
	Fl->CTxV(C, P.P.Name.ToUpper(), Px(150), Y + 318 * K, 34 * K, 33 * K, Ink, EPFAlign::Center, true, 252 * K * Sq);
	Fl->CTxV(C, FString::Printf(TEXT("%s  ·  %s  ·  %d"), *N.Short, TierNames[Tier], N.FirstSticker + P.Idx), Px(150), Y + 350 * K, 22 * K, 20 * K, PFHex(0x5A6CA8, A), EPFAlign::Center, false, 250 * K * Sq);
	// sparks run round the best ones
	if (Tier >= 5 && W > 120)
		for (int32 i = 0; i < (Tier == 7 ? 9 : 4); ++i)
		{
			const float Ph = FMath::Frac(T * 0.45f + i * 0.271f), Sz = W * 0.15f * FMath::Sin(Ph * PI); const uint32 Hh = GetTypeHash(i * 7919 + int32(T * 0.45f + i * 0.271f) * 104729 + Person);
			Fl->DTex(C, COUPE("spark"), X + W * ((Hh % 1000) / 1000.f) - Sz * 0.5f, Y + H * (((Hh / 1000) % 1000) / 1000.f) - Sz * 0.5f, Sz, Sz, FLinearColor(1, 1, Tier == 7 ? 0.75f : 1.f, A));
		}
}

void UPFNation::DrawSlot(UCanvas* C, int32 Person, float X, float Y, float W)
{
	UPFFlow* Fl = F(); Load();
	if (!Fl || !People.IsValidIndex(Person)) return;
	const int32 B = Best(Person);
	if (B >= 0) { DrawSticker(C, Person, B, X, Y, W); return; }
	const FPerson& P = People[Person]; const float K = W / 300.f;
	Fl->DTex(C, COUPE("slot"), X, Y, W, W * 4 / 3);
	Fl->CTxV(C, FString::FromInt(PFWorld::Nations()[P.Nation].FirstSticker + P.Idx), X + W * 0.5f, Y + 120 * K, 100 * K, 76 * K, PFHex(0x1E3CA0, 0.75f), EPFAlign::Center, true);
	Fl->CTxV(C, P.P.Name.ToUpper(), X + W * 0.5f, Y + 320 * K, 40 * K, 30 * K, PFHex(0x1E3CA0, 0.85f), EPFAlign::Center, false, W * 0.88f);
}

void UPFNation::DrawStats(UCanvas* C, int32 Key, float X, float Y, float W)
{
	UPFFlow* Fl = F();
	if (Key < 0) return;
	const FPFStats S = StatsOf(Key); const bool bGK = People[Key / 8].P.Role == EPFRole::GK;
	const TPair<const TCHAR*, int32> R[] = { { TEXT("PACE"), S.Pace }, { TEXT("CONTROL"), S.Control }, { TEXT("PASSING"), S.Passing }, { TEXT("SHOOTING"), S.Shooting }, { TEXT("HEADING"), S.Heading }, { TEXT("TACKLING"), S.Tackling }, { bGK ? TEXT("KEEPING") : TEXT("STAMINA"), bGK ? S.Keeping : S.Stamina } };
	for (int32 i = 0; i < 7; ++i)
	{
		const float Yy = Y + i * 38; const int32 V = R[i].Value;
		Fl->CTxV(C, R[i].Key, X, Yy, 32, 27, PFHex(0xA8C4FF)); Fl->DBox(C, X + 150, Yy + 8, W - 220, 16, PFHex(0x040A34));
		Fl->DBox(C, X + 150, Yy + 8, (W - 220) * V / 99.f, 16, V >= 80 ? PFHex(0xFFD63C) : V >= 65 ? PFHex(0xFAFAFC) : PFHex(0xDC202E));
		Fl->CTxV(C, FString::FromInt(V), X + W, Yy, 32, 32, FLinearColor::White, EPFAlign::Right, true);
	}
}

// ------------------------------------------------------------------------------------------------ screens
void UPFNation::Draw(UCanvas* C)
{
	UPFFlow* Fl = F(); Load();
	const TArray<FPFClub>& N = PFWorld::Nations();
	if (!Fl || N.Num() < 32 || People.Num() < 704) return;
	const FString Purse = FString::Printf(TEXT("%lld F"), Francs);
	const FString Rec = FString::Printf(TEXT("WON %d   DRAWN %d   LOST %d"), Won, Drawn, Lost);
	const FLinearColor Wt = FLinearColor::White, Navy = PFHex(0x0E2270), Gold = PFHex(0xFFD63C);
	switch (Screen)
	{
	case EPFNScreen::Hub:
	{
		Fl->CBack(C);
		Fl->CHead(C, TEXT("MY NATION"), TEXT("MA SÉLECTION"), Purse, Rec);
		static const TCHAR* L[][2] = { { TEXT("PLAY MATCH"), TEXT("JOUER UN MATCH") }, { TEXT("TEAM"), TEXT("LA SÉLECTION") }, { TEXT("OPEN PACKS"), TEXT("LES POCHETTES") }, { TEXT("STICKER ALBUM"), TEXT("L'ALBUM") }, { TEXT("NAME & KIT"), TEXT("NOM ET MAILLOT") } };
		TArray<FPFMenuItem> I; I.SetNum(5); for (int32 i = 0; i < 5; ++i) { I[i].Label = L[i][0]; I[i].Icon = L[i][1]; }
		Fl->CMenu(C, I, Sel, 110, 170, 640, 132, 26);
		Fl->CPan(C, TEXT("pan_navy"), 880, 170, 960, 766);
		Fl->CTxV(C, TeamName().ToUpper(), 1360, 196, 60, 56, Wt, EPFAlign::Center, true, 880, 4);
		Fl->CTxV(C, FString::Printf(TEXT("OVERALL %d   -   %s   -   ALBUM %d%%"), TeamOvr(), *Formation, FMath::FloorToInt(AlbumShare() * 100)), 1360, 262, 40, 34, Gold, EPFAlign::Center);
		TArray<int32> Top; for (int32 K : XI) if (K >= 0) Top.Add(K);
		Top.Sort([this](int32 A, int32 B) { return Ovr(A) > Ovr(B); });
		for (int32 i = 0; i < FMath::Min(3, Top.Num()); ++i) { static const float Xs[] = { 1250, 950, 1590 }; const float W = i == 0 ? 280 : 220; DrawSticker(C, Top[i] / 8, Top[i] % 8, i == 0 ? 1220 : Xs[i], i == 0 ? 320 : 370, W); }
		TSet<int32> Nt; for (int32 K : Top) Nt.Add(People[K / 8].Nation);
		float Fx = 1360 - Nt.Num() * 41.f; for (int32 k : Nt) { Fl->CFlag(C, N[k].Id, Fx + 5, 736, 72, 48, false); Fx += 82; }
		Fl->CTxV(C, FString::Printf(TEXT("%d NATIONS IN ONE TEAM"), Nt.Num()), 1360, 806, 40, 32, PFHex(0xDCE6FF), EPFAlign::Center);
		Fl->CTxV(C, TEXT("Win matches for francs, open packs, fill the album."), 1360, 860, 40, 30, PFHex(0xA8C4FF), EPFAlign::Center);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:MAIN MENU") });
		break;
	}
	case EPFNScreen::Opponent:
	{
		Fl->CBack(C, false, false);
		Fl->CHead(C, TEXT("CHOOSE YOUR OPPONENT"), TEXT("L'ADVERSAIRE"), Purse, TEXT("STRONGER NATIONS PAY MORE"));
		Fl->CPan(C, TEXT("pan_plain"), 40, 128, 1350, 878); Fl->CNationGrid(C, Sel, -1, -1, 60, 140, 164, 208, [](int32) { return -1.f; });
		Fl->CTeamCard(C, N[Opponent], FString::Printf(TEXT("A WIN PAYS %d F"), 400 + 120 * N[Opponent].Tier), 1420, 140, 440, 866, true, false);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:PLAY"), TEXT("X:RANDOM"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Team:
	{
		Fl->CBack(C, false, false);
		Fl->CHead(C, TEXT("TEAM MANAGEMENT"), TEXT("LA SÉLECTION"), Formation, FString::Printf(TEXT("OVERALL %d"), TeamOvr()));
		// the pitch, as a printed page
		Fl->DBox(C, 36, 130, 1168, 886, PFHex(0xFAFAFC)); for (int32 i = 0; i < 8; ++i) Fl->DBox(C, 42, 136 + i * 109.25f, 1156, 109.5f, PFHex(i % 2 ? 0x2E8A48 : 0x37994F));
		const FLinearColor Ln = PFHex(0xFFFFFF, 0.6f); Fl->DBox(C, 42, 571, 1156, 4, Ln); Fl->DBox(C, 340, 136, 4, 130, Ln); Fl->DBox(C, 896, 136, 4, 130, Ln); Fl->DBox(C, 340, 266, 560, 4, Ln); Fl->DBox(C, 340, 880, 4, 130, Ln); Fl->DBox(C, 896, 880, 4, 130, Ln); Fl->DBox(C, 340, 876, 560, 4, Ln);
		for (int32 i = 0; i < 11; ++i)
		{
			float X, Y; SlotPos(i, X, Y); const float W = 152;
			if (i == Sel) Fl->CPan(C, TEXT("sel"), X - W * 0.5f - 7, Y - 7, W + 14, W * 4 / 3 + 14, 0.75f + 0.25f * FMath::Sin(Fl->Time * 7.f));
			if (XI[i] >= 0) DrawSticker(C, XI[i] / 8, XI[i] % 8, X - W * 0.5f, Y, W); else Fl->DTex(C, COUPE("slot"), X - W * 0.5f, Y, W, W * 4 / 3);
		}
		Fl->CPan(C, TEXT("pan_navy"), 1240, 136, 640, 874);
		if (XI[Sel] >= 0) { DrawSticker(C, XI[Sel] / 8, XI[Sel] % 8, 1380, 166, 360); DrawStats(C, XI[Sel], 1280, 690, 560); }
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:CHANGE PLAYER"), TEXT("X:FORMATION"), TEXT("Y:BEST TEAM"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Pick:
	{
		Fl->CBack(C, true);
		Fl->CHead(C, TEXT("CHOOSE A STICKER"), TEXT("CHOISIR UNE VIGNETTE"), FString::Printf(TEXT("%d"), Cand.Num()), TEXT("FOR THIS POSITION"));
		const int32 Row = Sel / 5; Scroll = FMath::Clamp(Scroll, FMath::Max(0, Row - 1), Row);
		for (int32 i = 0; i < 10; ++i)
		{
			const int32 k = Scroll * 5 + i; if (!Cand.IsValidIndex(k)) break;
			const float W = 290, X = 70 + (i % 5) * 240, Y = 140 + (i / 5) * 436, Ws = 216; (void)W;
			if (k == Sel) Fl->CPan(C, TEXT("btn_sel"), X - 12, Y - 12, Ws + 24, Ws * 4 / 3 + 24);
			DrawSticker(C, Cand[k] / 8, Cand[k] % 8, X, Y, Ws);
			Fl->CTxV(C, FString::Printf(TEXT("%+d"), Ovr(Cand[k]) - Ovr(XI[PickSlot])), X + Ws * 0.5f, Y + 306, 40, 38, Ovr(Cand[k]) >= Ovr(XI[PickSlot]) ? PFHex(0x1E8A3C) : PFHex(0xC01828), EPFAlign::Center, true);
		}
		Fl->CPan(C, TEXT("pan_navy"), 1290, 136, 590, 874);
		if (Cand.IsValidIndex(Sel)) { DrawSticker(C, Cand[Sel] / 8, Cand[Sel] % 8, 1405, 166, 360); DrawStats(C, Cand[Sel], 1325, 690, 520); }
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:PUT HIM IN"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Packs:
	{
		Fl->CBack(C);
		Fl->CHead(C, TEXT("PACKS"), TEXT("LES POCHETTES"), Purse, TEXT("FRANCS ARE WON ON THE PITCH"));
		for (int32 i = 0; i < 3; ++i)
		{
			const bool bS = i == Sel; const float W = bS ? 360 : 300, H = W * 600 / 420.f, X = 250 + i * 400 - W * 0.5f, Y = 410 - H * 0.5f + (bS ? 8 * FMath::Sin(Fl->Time * 3.f) : 0);
			Fl->DTex(C, FString::Printf(TEXT("GameData/UI/coupe/pochette_%d.png"), i), X + 10, Y + 14, W, H, FLinearColor(0, 0, 0, 0.35f));
			Fl->DTex(C, FString::Printf(TEXT("GameData/UI/coupe/pochette_%d.png"), i), X, Y, W, H, bS ? Wt : FLinearColor(0.55f, 0.55f, 0.6f, 1));
			Fl->CPan(C, bS ? TEXT("btn_sel") : TEXT("btn"), 250 + i * 400 - 130, 710, 260, 70);
			Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[i]), 250 + i * 400, 710, 70, 44, bS ? Wt : Navy, EPFAlign::Center, true);
		}
		Fl->CPan(C, TEXT("pan_navy"), 1300, 150, 560, 700);
		Fl->CTxV(C, PackName[Sel], 1580, 176, 50, 48, Wt, EPFAlign::Center, true, 500, 3);
		Fl->CTxV(C, TEXT("CHANCE PER STICKER"), 1580, 232, 32, 26, PFHex(0xA8C4FF), EPFAlign::Center);
		for (int32 t = 0; t < 8; ++t)
		{
			const float Y = 280 + t * 60; Fl->DTex(C, COUPE("hex"), 1330, Y, 46, 46, PFHex(TierCol[t]));
			Fl->CTxV(C, TierNames[t], 1392, Y, 46, 36, t == 7 ? FLinearColor::MakeFromHSV8(uint8(FMath::Fmod(Fl->Time * 60.f, 255.f)), 120, 255) : Wt, EPFAlign::Left, true);
			Fl->CTxV(C, FString::Printf(TEXT("+%d"), TierUp[t]), 1690, Y, 46, 28, PFHex(0xA8C4FF), EPFAlign::Right);
			Fl->CTxV(C, FString::Printf(TEXT("%.1f%%"), PackOdds[Sel][t]), 1830, Y, 46, 34, Gold, EPFAlign::Right);
		}
		static const TCHAR* Gu[] = { TEXT("FIVE STICKERS"), TEXT("AT LEAST ONE ARGENT OR BETTER"), TEXT("AT LEAST ONE OR (GOLD) OR BETTER") };
		Fl->CTxV(C, Gu[Sel], 1580, 776, 44, 28, Wt, EPFAlign::Center, false, 520);
		Fl->CTxV(C, FString::Printf(TEXT("YOUR DOUBLES ARE WORTH %lld F"), SellDoubles(false)), 650, 830, 40, 34, Wt, EPFAlign::Center, false, 900, 3);
		Fl->CHints(C, { TEXT("LR:CHOOSE"), TEXT("A:BUY AND OPEN"), TEXT("Y:SELL DOUBLES"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Open:
	{
		Fl->CBack(C, false, false);
		const int32 Ti = Shown < 5 && FlipT >= 0.f ? OpenCards[Shown] % 8 : Shown > 0 ? OpenCards[FMath::Min(Shown, 5) - 1] % 8 : 0;
		if (OpenT < 1.2f)
		{
			const float P = OpenT / 1.2f, Sh = P * P * 16.f, W = 420 + 60 * P, H = W * 600 / 420.f;
			Fl->DTex(C, FString::Printf(TEXT("GameData/UI/coupe/pochette_%d.png"), FMath::Clamp(PickSlot, 0, 2)), 960 - W * 0.5f + FMath::Sin(OpenT * 70.f) * Sh, 520 - H * 0.5f, W, H, FLinearColor(1, 1, 1, P > 0.9f ? (1 - P) * 10.f : 1.f));
			Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, FMath::Clamp((P - 0.8f) * 5.f, 0.f, 1.f)));
			break;
		}
		if (FlipT >= 0.f && Ti >= 4) Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(TierCol[Ti], 0.35f * FMath::Sin(FMath::Clamp(FlipT * 2.f, 0.f, 1.f) * PI)));
		for (int32 i = 0; i < 5; ++i)
		{
			const bool bUp = i < Shown, bNow = i == Shown && FlipT >= 0.f; const float W = 320, X = 66 + i * 366, Y = 300 + (bNow ? -20 * FMath::Sin(FlipT * 2 * PI) : 0);
			const float Sq = bNow ? FMath::Max(0.03f, FMath::Abs(FMath::Cos(FlipT * 2.f * PI))) : 1.f;
			if (bUp || (bNow && FlipT >= 0.25f)) DrawSticker(C, OpenCards[i] / 8, OpenCards[i] % 8, X, Y, W, 1.f, Sq);
			else Fl->DTex(C, COUPE("dos"), X + W * 0.5f * (1 - Sq), Y, W * Sq, W * 4 / 3);
			if (bUp) Fl->CTxV(C, OpenNew[i] ? TEXT("NEW!") : TEXT("DOUBLE"), X + W * 0.5f, Y - 62, 46, 42, OpenNew[i] ? Gold : PFHex(0xA8C4FF), EPFAlign::Center, true, 0, 3);
			if (bUp) Fl->CPan(C, TEXT("pan_navy"), X + 30, Y + 440, W - 60, 64);
			if (bUp) Fl->CTxV(C, TierNames[OpenCards[i] % 8], X + W * 0.5f, Y + 448, 52, 42, PFHex(TierCol[OpenCards[i] % 8]), EPFAlign::Center, true, 0, 3);
		}
		Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, FMath::Clamp(1.f - (OpenT - 1.2f) * 3.f, 0.f, 1.f)));
		Fl->CHead(C, PackName[FMath::Clamp(PickSlot, 0, 2)], TEXT("OUVERTURE DE LA POCHETTE"), Purse);
		Fl->CHints(C, { Shown < 5 ? TEXT("A:TURN THE NEXT STICKER") : TEXT("A:STICK THEM IN THE ALBUM") });
		break;
	}
	case EPFNScreen::Album:
		Fl->CBack(C, false, false);
		Fl->CHead(C, TEXT("STICKER ALBUM"), TEXT("L'ALBUM DES VIGNETTES"), FString::Printf(TEXT("%d%%"), FMath::FloorToInt(AlbumShare() * 100)), TEXT("704 PLAYERS"));
		Fl->CPan(C, TEXT("pan_plain"), 100, 128, 1720, 884); Fl->CNationGrid(C, Sel, -1, -1, 120, 140, 210, 214, [this](int32 i) { int32 Nn = 0; for (int32 k = 0; k < 22; ++k) Nn += Best(i * 22 + k) >= 0; return Nn / 22.f; });
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:OPEN THE PAGE"), TEXT("B:BACK") });
		break;
	case EPFNScreen::Page:
	{
		const FPFClub& Nt = N[PageNation];
		Fl->CBack(C, true);
		int32 Nn = 0; for (int32 k = 0; k < 22; ++k) Nn += Best(PageNation * 22 + k) >= 0;
		Fl->CHead(C, Nt.Name.ToUpper(), FString::Printf(TEXT("GROUPE %s"), *Nt.Group), FString::Printf(TEXT("%d / 22"), Nn), FString::Printf(TEXT("STICKERS %d - %d"), Nt.FirstSticker, Nt.FirstSticker + 21));
		for (int32 i = 0; i < 22; ++i)
		{
			const float W = 200, X = 62 + (i % 8) * 226, Y = 138 + (i / 8) * 294;
			if (i == Sel) Fl->CPan(C, TEXT("btn_sel"), X - 9, Y - 9, W + 18, W * 4 / 3 + 18);
			if (i == Sel && Best(PageNation * 22 + i) < 0) Fl->DBox(C, X, Y, W, W * 4 / 3, PFHex(0xF4EEDE));
			DrawSlot(C, PageNation * 22 + i, X, Y, W);
		}
		Fl->CFlag(C, Nt.Id, 1444, 744, 390, 250, true);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:LOOK CLOSER"), TEXT("LB:PREVIOUS"), TEXT("RB:NEXT NATION"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Zoom:
	{
		const FPerson& P = People[ZoomPerson]; const int32 Key = ZoomPerson * 8 + ZoomTier; const int32* Cn = Own.Find(Key);
		Fl->CBack(C, false, false);
		Fl->CHead(C, P.P.Name.ToUpper(), N[P.Nation].Name.ToUpper(), FString::Printf(TEXT("No %d"), N[P.Nation].FirstSticker + P.Idx), TierNames[ZoomTier]);
		if (Cn) DrawSticker(C, ZoomPerson, ZoomTier, 170, 160, 510); else { Fl->CPan(C, TEXT("pan_paper"), 170, 160, 510, 680); Fl->CTxV(C, TEXT("NOT FOUND YET"), 425, 440, 60, 50, Navy, EPFAlign::Center, true, 460); Fl->CTxV(C, TierNames[ZoomTier], 425, 510, 50, 44, PFHex(0xC01828), EPFAlign::Center, true); }
		Fl->CPan(C, TEXT("pan_navy"), 800, 160, 1040, 400);
		Fl->CTxV(C, FString::Printf(TEXT("%s VERSION   OVERALL %d   (+%d)"), TierNames[ZoomTier], Ovr(Key), TierUp[ZoomTier]), 840, 186, 44, 38, Gold, EPFAlign::Left, true, 960);
		DrawStats(C, Key, 840, 250, 960);
		Fl->CTxV(C, Cn ? FString::Printf(TEXT("COPIES: %d"), *Cn) : FString(TEXT("COPIES: 0")), 1800, 520, 30, 28, Wt, EPFAlign::Right);
		Fl->CPan(C, TEXT("pan_navy"), 776, 580, 1088, 270);
		Fl->CTxV(C, TEXT("EIGHT VERSIONS OF EVERY PLAYER"), 1320, 592, 40, 34, Wt, EPFAlign::Center, false, 0, 3);
		for (int32 t = 0; t < 8; ++t)
		{
			const float W = 118, X = 800 + t * 132, Y = 640;
			if (t == ZoomTier) Fl->CPan(C, TEXT("btn_sel"), X - 7, Y - 7, W + 14, W * 4 / 3 + 14);
			if (Own.Contains(ZoomPerson * 8 + t)) DrawSticker(C, ZoomPerson, t, X, Y, W);
			else { Fl->DTex(C, COUPE("dos"), X, Y, W, W * 4 / 3, FLinearColor(0.35f, 0.35f, 0.45f, 0.9f)); }
			Fl->CTxV(C, TierNames[t], X + W * 0.5f, Y + 172, 30, 24, PFHex(TierCol[t]), EPFAlign::Center, true, 122, 2);
		}
		Fl->CHints(C, { TEXT("LR:VERSION"), TEXT("B:BACK TO THE PAGE") });
		break;
	}
	case EPFNScreen::Club:
	{
		Fl->CBack(C);
		Fl->CHead(C, TEXT("NAME & KIT"), TEXT("NOM ET MAILLOT"), Purse);
		const FPFClub* K = PFWorld::FindNation(KitNation); const FString Nm = TeamName().ToUpper(), Kn = K ? K->Name.ToUpper() : FString();
		TArray<FPFMenuItem> I; I.SetNum(2); I[0].Label = TEXT("NAME"); I[0].Icon = TEXT("LE NOM"); I[0].Value = [Nm]() { return Nm; }; I[0].OnChange = [](int32) {}; I[1].Label = TEXT("KIT"); I[1].Icon = TEXT("LE MAILLOT"); I[1].Value = [Kn]() { return Kn; }; I[1].OnChange = [](int32) {};
		Fl->CMenu(C, I, Sel, 110, 220, 900, 130, 30);
		Fl->CPan(C, TEXT("pan_navy"), 1120, 160, 700, 800);
		Fl->DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_player.png"), *KitNation), 1150, 190, 640, 592);
		Fl->CTxV(C, TEXT("Your whole team wears this nation's shirt."), 1470, 850, 40, 32, PFHex(0xDCE6FF), EPFAlign::Center);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SAVE") });
		break;
	}
	case EPFNScreen::Message:
		Fl->CBack(C);
		Fl->CPan(C, TEXT("pan_navy"), 360, 330, 1200, 380);
		Fl->CTxV(C, Msg, 960, 390, 110, 92, Wt, EPFAlign::Center, true, 1100, 6);
		Fl->CTxV(C, Msg2, 960, 540, 60, 38, Gold, EPFAlign::Center, false, 1100);
		Fl->CTxV(C, Purse, 960, 620, 50, 40, Wt, EPFAlign::Center, true);
		Fl->CHints(C, { TEXT("A:CONTINUE") });
		break;
	}
}

// ------------------------------------------------------------------------------------------------ tests
void UPFNation::TestFill()
{
	bNoSave = true; Load(); Start();
	for (int32 i = 0; i < 260; ++i) Give(RollCard(i % 3, 0));
	for (int32 t = 0; t < 8; ++t) Give((8 * 22 + 9) * 8 + t);
	Francs = 6400; AutoPick();
}

void UPFNation::SelfTest()
{
	bNoSave = true; Load();
	Own.Reset(); bStarted = false; Francs = 0; Start();
	int32 Bad = 0; for (int32 K : XI) Bad += K < 0;
	UE_LOG(LogPF, Display, TEXT("PFNATION people %d, start: %d stickers, %d empty places, overall %d, %lld F"), People.Num(), Own.Num(), Bad, TeamOvr(), Francs);
	for (int32 p = 0; p < 3; ++p)
	{
		int32 Cn[8] = {}, Least = 0; const int32 Packs = 20000;
		for (int32 i = 0; i < Packs; ++i) { BuyPack(p, true); int32 Mx = 0; for (int32 k : OpenCards) { Cn[k % 8]++; Mx = FMath::Max(Mx, k % 8); } Least += Mx < (p == 1 ? 2 : p == 2 ? 3 : 0); }
		FString L; for (int32 t = 0; t < 8; ++t) L += FString::Printf(TEXT("%s %.2f%%  "), TierNames[t], 100.f * Cn[t] / (Packs * 5.f));
		UE_LOG(LogPF, Display, TEXT("PFNATION %s: %s guarantee missed %d"), PackName[p], *L, Least);
	}
	const int64 F0 = Francs, V = SellDoubles(true); int32 Left = 0; for (const auto& KV : Own) Left += KV.Value != 1;
	for (const TCHAR* Fm : { TEXT("4-3-3"), TEXT("5-3-2"), TEXT("4-4-2") }) { Formation = Fm; Fix(); TSet<int32> U; int32 B2 = 0; for (int32 K : XI) { B2 += K < 0 || U.Contains(K / 8); if (K >= 0) U.Add(K / 8); } UE_LOG(LogPF, Display, TEXT("PFNATION %s: bad places %d"), Fm, B2); }
	AutoPick();
	UE_LOG(LogPF, Display, TEXT("PFNATION doubles sold for %lld (purse ok %d), doubles left %d, album %.1f%%, best team %d"), V, Francs == F0 + V ? 1 : 0, Left, AlbumShare() * 100.f, TeamOvr());
	{
		// the save comes back as it went (the developer's own file is put back afterwards)
		const FString File = FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt"); FString Old; const bool bHad = FFileHelper::LoadFileToString(Old, *File);
		Won = 3; Drawn = 2; Lost = 1; KitNation = TEXT("japan"); NameIdx = 4; Formation = TEXT("4-3-3"); AutoPick(); Give(XI[3]);
		const TMap<int32, int32> O0 = Own; const int64 Fr0 = Francs; TArray<int32> X0(XI, 11);
		bNoSave = false; Save(); bNoSave = true;
		Own.Reset(); Francs = 0; Won = Drawn = Lost = 0; KitNation = TEXT("france"); NameIdx = 0; Formation = TEXT("4-4-2"); bStarted = false; People.Reset(); bLoaded = false; Load();
		const bool bOk = Own.OrderIndependentCompareEqual(O0) && Francs == Fr0 && TArray<int32>(XI, 11) == X0 && Won == 3 && Drawn == 2 && Lost == 1 && KitNation == TEXT("japan") && NameIdx == 4 && Formation == TEXT("4-3-3") && bStarted;
		UE_LOG(LogPF, Display, TEXT("PFNATION save and load: %s (%d stickers)"), bOk ? TEXT("identical") : TEXT("DIFFERENT"), Own.Num());
		if (bHad) FFileHelper::SaveStringToFile(Old, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); else IFileManager::Get().Delete(*File);
	}
	// every pairing of two nations must have shirts that can be told apart
	int32 Clash = 0; const TArray<FPFClub>& N = PFWorld::Nations();
	for (int32 a = 0; a < N.Num(); ++a) for (int32 b = 0; b < N.Num(); ++b) if (a != b) { FPFMatchSetup S; PFWorld::DressTeams(S, N[a].Kits, N[b].Kits); if (PFWorld::KitsClash(S.Home.Kit, S.Away.Kit)) { Clash++; UE_LOG(LogPF, Display, TEXT("PFNATION kit clash %s v %s"), *N[a].Id, *N[b].Id); } }
	UE_LOG(LogPF, Display, TEXT("PFNATION kit clashes left: %d of %d"), Clash, N.Num() * (N.Num() - 1));
}
