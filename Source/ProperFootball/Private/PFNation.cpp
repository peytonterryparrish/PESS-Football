// v0.12 MY NATION, the packs and the sticker album (see PFNation.h). Sticker art: Tools/coupe/build_ui.py; the portraits are
// the owner's: GameData/Portraits/<nation>_<shirt>.png (or Mods/Portraits) replaces the placeholder bust as soon as it exists.
#include "PFNation.h"
#include "PFSquad3D.h"
#include "PFSprites.h"
#include "PFMatch.h"
#include "Algo/Sort.h"
#include "UnrealClient.h"
#include "PFFlow.h"
#include "PFCup.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFTactics.h"
#include "PFEdit.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#define COUPE(N) TEXT("GameData/UI/coupe/" N ".png")

static const TCHAR* TierNames[8] = { TEXT("WHITE"), TEXT("BRONZE"), TEXT("SILVER"), TEXT("GOLD"), TEXT("PLATINUM"), TEXT("SAPPHIRE"), TEXT("RUBY"), TEXT("LEGEND") };
static const int32 TierUp[8] = { 0, 2, 4, 6, 8, 11, 14, 18 };
static const uint32 TierCol[8] = { 0xFAFAFC, 0xD68C52, 0xD6DEE8, 0xFFD654, 0xB0F0F0, 0x4A88FF, 0xFF4A5C, 0xFFFFFF };
static const int32 TierSell[8] = { 10, 25, 60, 140, 300, 700, 1500, 4000 };
// v0.15 (owner: "I want 5 packs, not just 3 ... Classic, Gold, and Prestige, and then 2 other ones" and national packs):
// ROOKIE CLASSIC GOLD PRESTIGE ICON, and a nation's own pack (only that nation's men)
const int32 UPFNation::PackPrice[NumPacks] = { 250, 500, 1500, 4000, 15000, 2000, 7000 };   // v0.27: ICON was 12000, PROMO 6000 (with the odds below)
const TCHAR* UPFNation::PackName[NumPacks] = { TEXT("ROOKIE"), TEXT("CLASSIC"), TEXT("GOLD"), TEXT("PRESTIGE"), TEXT("ICON"), TEXT("NATION"), TEXT("PROMO") };
const TCHAR* UPFNation::PackLine[NumPacks] = { TEXT("FIVE STICKERS, MOSTLY WHITE AND BRONZE"), TEXT("FIVE STICKERS"), TEXT("AT LEAST ONE SILVER OR BETTER"), TEXT("AT LEAST ONE GOLD OR BETTER"), TEXT("AT LEAST ONE RUBY OR BETTER"), TEXT("FIVE MEN OF ONE NATION, ONE SILVER OR BETTER"),
	TEXT("THIS WEEK'S GROUP: ONE PROMO CARD OR MORE, FIVE A WEEK") };
static const int32 PackMin[UPFNation::NumPacks] = { 0, 0, 2, 3, 6, 2, 3 };   // the first sticker's least tier
// v0.27 (owner: "make it a little bit harder to get good players from packs so that there's a long form and long-term progression"): the tiers above
// PLATINUM come up about a quarter to a third less often in most packs (a sixth in ICON); what a pack promises (PackMin, PackLine) is as it was. Before:
// ROOKIE 70 22 6 1.5 .4 .1, CLASSIC 58 22 10 5 2.6 1.4 .7 .3, GOLD and NATION 30 28 20 12 5.5 2.8 1.2 .5, PRESTIGE - 15 27 27 16 8.5 4.5 2,
// ICON - - - 20 30 25 17 8, PROMO - 10 25 30 18 9 5 3
static const float PackOdds[UPFNation::NumPacks][8] = { { 71.2f, 22, 5.4f, 1.1f, 0.25f, 0.05f, 0, 0 }, { 60.2f, 22.4f, 9.6f, 4.2f, 1.9f, 1, 0.5f, 0.2f }, { 32.8f, 29.3f, 20.2f, 10.6f, 4.1f, 1.9f, 0.8f, 0.3f }, { 0, 18.2f, 29.5f, 27.8f, 13.4f, 6.4f, 3.3f, 1.4f },
	{ 0, 0, 0, 26.5f, 32, 23, 13, 5.5f }, { 32.8f, 29.3f, 20.2f, 10.6f, 4.1f, 1.9f, 0.8f, 0.3f }, { 0, 12.5f, 27.5f, 31.5f, 15.6f, 7, 3.8f, 2.1f } };   // per cent, per sticker
static const TCHAR* TeamNames[] = { TEXT("The Cosmopolitans"), TEXT("Union of Nations"), TEXT("World Star"), TEXT("The Travellers"), TEXT("Republic of the Ball"), TEXT("No Borders XI") };

const TCHAR* UPFNation::TierName(int32 T) { return TierNames[FMath::Clamp(T, 0, 7)]; }
int32 UPFNation::TierBoost(int32 T) { return TierUp[FMath::Clamp(T, 0, 7)]; }
UPFNation* UPFNation::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; UGameInstance* GI = W ? W->GetGameInstance() : nullptr; return GI ? GI->GetSubsystem<UPFNation>() : nullptr; }
UPFFlow* UPFNation::F() const { return UPFFlow::Get(this); }
FString UPFNation::TeamName() const { return CustomName.IsEmpty() ? FString(TeamNames[((NameIdx % 6) + 6) % 6]) : CustomName; }

// ------------------------------------------------------------------------------------------------ data
void UPFNation::Load()
{
	if (bLoaded) { if (EditVer != PFEdit::Version()) ReadPeople(); return; }
	bLoaded = true;
	Rng = PF::FRng(FPlatformTime::Cycles64());
	for (int32& K : XI) K = -1;
	ReadPeople(); ReadSave();
}

// v0.13: read again after every edit, so a new name, rating or picture is in the album, the packs and the team at once
void UPFNation::ReadPeople()
{
	EditVer = PFEdit::Version(); People.Reset();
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
			P.St = PFEdit::Sticker(N[n].Id, i + 1);
			P.Portrait = !P.St.Picture.IsEmpty() ? P.St.Picture : PFEdit::Portrait(N[n].Id, i + 1);
			FString Why; if (P.Portrait.IsEmpty() && FPaths::FileExists(Mod) && PFEdit::ValidPicture(Mod, Why)) P.Portrait = Mod;
			if (P.Portrait.IsEmpty()) P.Portrait = Own2;
			People.Add(P);
		}
	}
	if (bStarted) Fix();
}

void UPFNation::ReadSave()
{
	FString S;
	const int32 Rd = PF::LoadSafe(FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt"), S, TEXT("started="), TEXT("teamname="));   // v0.26: the copy beside it when it is gone or cut short
	if (Rd < 0) { bNoSave = bUnread26 = true; return; }
	if (Rd > 0)
	{
		TArray<FString> L; S.ParseIntoArrayLines(L);
		for (const FString& Ln : L)
		{
			FString K, V;
			if (!Ln.Split(TEXT("="), &K, &V)) continue;
			TArray<FString> Parts; V.ParseIntoArray(Parts, TEXT(","));
			if (K == TEXT("francs")) Francs = FMath::Max<int64>(0, FCString::Atoi64(*V));
			else if (K == TEXT("formation")) { if (PFTactics::FindForm(V)) Formation = V; }
			else if (K == TEXT("kit")) { if (PFWorld::FindNation(V)) KitNation = V; }
			else if (K == TEXT("name")) NameIdx = FMath::Clamp(FCString::Atoi(*V), 0, 5);
			else if (K == TEXT("teamname")) CustomName = V.TrimStartAndEnd().Left(20);
			else if (K == TEXT("record") && Parts.Num() == 3) { Won = FCString::Atoi(*Parts[0]); Drawn = FCString::Atoi(*Parts[1]); Lost = FCString::Atoi(*Parts[2]); }
			else if (K == TEXT("started")) bStarted = V == TEXT("1");
			else if (K == TEXT("grant15")) bGrant15 = V == TEXT("1");
			else if (K == TEXT("promo") && Parts.Num() == 2) { PromoWk = FCString::Atoi(*Parts[0]); PromoBought = FMath::Clamp(FCString::Atoi(*Parts[1]), 0, int32(PromoPerWeek)); }
			else if (K == TEXT("special"))
				for (const FString& P : Parts) { FString A, B; if (P.Split(TEXT(":"), &A, &B)) { const int32 Key = FCString::Atoi(*A), Cn = FCString::Atoi(*B); if (Key >= 0 && Key < People.Num() * 8 && Cn > 0) Special.Add(Key, FMath::Min(Cn, 9999)); } }
			else if (K == TEXT("played"))
				for (const FString& P : Parts) { FString A, B; if (P.Split(TEXT(":"), &A, &B)) { const int32 Pn = FCString::Atoi(*A), Cn = FCString::Atoi(*B); if (Pn >= 0 && Pn < People.Num() && Cn > 0) Played.Add(Pn, FMath::Min(Cn, 9999)); } }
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
	// v0.15 (owner: "Give My Nation 1,000,000 credits for testing"): once, with the save copied aside first
	if (bStarted && !bGrant15 && !bNoSave && !FParse::Param(FCommandLine::Get(), TEXT("pfnogrant")))
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt");
		IFileManager::Get().Copy(*(File + TEXT(".before_v015")), *File, false);
		Francs += 1000000; bGrant15 = true; Save();
		UE_LOG(LogPF, Display, TEXT("PFNATION v0.15: 1,000,000 francs given for testing (the save before is pf_mynation.txt.before_v015)"));
	}
	if (bStarted) Fix();
}

void UPFNation::Save()
{
	if (bNoSave) return;
	FString O, X;
	for (const auto& KV : Own) O += FString::Printf(TEXT("%s%d:%d"), O.IsEmpty() ? TEXT("") : TEXT(","), KV.Key, KV.Value);
	for (int32 i = 0; i < 11; ++i) X += FString::Printf(TEXT("%s%d"), i ? TEXT(",") : TEXT(""), XI[i]);
	FString Pl; for (const auto& KV : Played) Pl += FString::Printf(TEXT("%s%d:%d"), Pl.IsEmpty() ? TEXT("") : TEXT(","), KV.Key, KV.Value);
	FString Sp; for (const auto& KV : Special) Sp += FString::Printf(TEXT("%s%d:%d"), Sp.IsEmpty() ? TEXT("") : TEXT(","), KV.Key, KV.Value);
	const FString S = FString::Printf(TEXT("started=%d\nfrancs=%lld\nformation=%s\nkit=%s\nname=%d\nrecord=%d,%d,%d\nxi=%s\nown=%s\nplayed=%s\ngrant15=%d\npromo=%d,%d\nspecial=%s\nteamname=%s\n"), bStarted ? 1 : 0, Francs, *Formation, *KitNation, NameIdx, Won, Drawn, Lost, *X, *O, *Pl, bGrant15 ? 1 : 0, PromoWk, PromoBought, *Sp, *CustomName);
	const FString File = FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt");
	// written beside and moved over, so a crash half way never eats the album; v0.26: and the good one before it is kept
	PF::SaveSafe(File, S);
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

// v0.18 RATINGS (owner: "You shouldn't be pulling a base 75 overall player right away. Base players shouldn't be that high.
// The best players' base versions shouldn't be much better than the worst World Cup player's."). A card's overall is read
// from a table, not his own rating plus a flat boost. Q is where his own rating sits among the 704 (0 the worst World Cup
// man, 47; 1 the best, 88). The base (WHITE) card is 55 + 9Q, so 55..64; the LEGEND is 79 + 18Q, so 79..97; the prints in
// between climb as the old boosts did (TierUp / 18); a PROMO card is PromoBoost more. Every stat of his moves by the same
// number of points, so a fast winger stays fast and a keeper keeps his hands. The save keeps only which cards you own, so
// an old album shows the new numbers at once. -pfnoratings18: the v0.17 cards (his own stats + TierUp).
static bool Ratings18() { static const bool b = PF::Ship(TEXT("ratings18")); return b; }
static const float RateWorst = 47.f, RateBest = 88.f, BaseLo = 55.f, BaseHi = 64.f, TopLo = 79.f, TopHi = 97.f;
int32 UPFNation::CardOvr(int32 OwnOvr, int32 Tier, bool bPromo)
{
	Tier = FMath::Clamp(Tier, 0, 7);
	if (!Ratings18()) return -1;
	const float Q = FMath::Clamp((OwnOvr - RateWorst) / (RateBest - RateWorst), 0.f, 1.f), B = BaseLo + (BaseHi - BaseLo) * Q, T = TopLo + (TopHi - TopLo) * Q;
	return FMath::Clamp(FMath::RoundToInt(B + (T - B) * TierUp[Tier] / 18.f) + (bPromo ? int32(PromoBoost) : 0), 1, 99);
}
// every stat of his moved by D points (1..99)
static FPFStats ShiftStats(const FPFStats& Own, bool bKeeper, int32 D)
{
	FPFStats S = Own; auto Up = [D](uint8& V) { V = uint8(FMath::Clamp(int32(V) + D, 1, 99)); };
	Up(S.Pace); Up(S.Accel); Up(S.Agility); Up(S.Control); Up(S.Passing); Up(S.Shooting); Up(S.Heading); Up(S.Tackling); Up(S.Positioning); Up(S.Reactions); Up(S.Stamina);
	if (bKeeper) Up(S.Keeping);
	return S;
}
// his stats moved together until his overall is Want (stats stop at 1 and 99: move the rest a little further, never past it)
static FPFStats StatsAt(const FPFStats& Own, bool bKeeper, int32 Want)
{
	const int32 Have = Own.Overall(bKeeper);
	int32 D = Want - Have; FPFStats S = ShiftStats(Own, bKeeper, D);
	for (int32 k = 0; k < 4; ++k) { const int32 Got = S.Overall(bKeeper); if (Got == Want) break; D += Want - Got; S = ShiftStats(Own, bKeeper, D); }
	return S;
}
FPFStats UPFNation::CardStats(const FPFStats& Own, bool bKeeper, int32 Tier, bool bPromo)
{
	Tier = FMath::Clamp(Tier, 0, 7);
	if (!Ratings18()) return ShiftStats(Own, bKeeper, TierUp[Tier] + (bPromo ? int32(PromoBoost) : 0));
	return StatsAt(Own, bKeeper, CardOvr(Own.Overall(bKeeper), Tier, bPromo));
}

// v0.18 OPPONENTS (opp18): with the cards on the new table a fresh album's eleven is about 60, and the national elevens it
// meets in My Nation and the International Cup were still on their squad ratings (elevens of about 60 to 78). Only in those
// matches (an album team against a national eleven, MySetup) every man of the other side is put on a matching table: the
// same Q as the cards (his squad rating among the 704), his overall OppLo + (OppHi - OppLo) Q, every stat moved together.
// It is the same straight line for every man, so the nations keep their order. Set from AI v AI sims (-pfsimvs, -pfsimalbum):
// the weakest elevens (61-63) play as 58-60, so an all-base album (60) wins about a third and draws another third; the
// strongest (77-79) stay 76-79, so the owner's 76 album (78 with chemistry) wins about half. The match engine is steep (a
// few points of overall decide it), so the range stays as wide as the squads': a narrower one could not give both. A base
// album does not beat the strongest (they are 17 points better). Play Now and the Coupe (two
// national squads) are untouched. -pfnoopp18 (or -pfnoratings18): the squad ratings.
static const float OppLoDef = 42.f, OppHiDef = 89.f;
bool UPFNation::OppScaled() { static const bool b = Ratings18() && PF::Ship(TEXT("opp18")); return b; }
int32 UPFNation::OppOvr(int32 SquadOvr)
{
	static float Lo = -1.f, Hi = -1.f;
	if (Lo < 0.f)
	{
		Lo = OppLoDef; Hi = OppHiDef;
		// -pfoppmap=<lo>,<hi>: try another table (the win-rate sims)
		FString Mp, L, R; if (FParse::Value(FCommandLine::Get(), TEXT("pfoppmap="), Mp, false) && Mp.Split(TEXT(","), &L, &R)) { Lo = FCString::Atof(*L); Hi = FCString::Atof(*R); }
	}
	const float Q = FMath::Clamp((SquadOvr - RateWorst) / (RateBest - RateWorst), 0.f, 1.f);
	return FMath::Clamp(FMath::RoundToInt(Lo + (Hi - Lo) * Q), 1, 99);
}
FPFStats UPFNation::OppStats(const FPFStats& Own, bool bKeeper) { return OppScaled() ? StatsAt(Own, bKeeper, OppOvr(Own.Overall(bKeeper))) : Own; }
void UPFNation::ScaleOpponents(FPFTeamSetup& T) { if (OppScaled()) for (FPFPlayerSetup& P : T.XI) P.Stats = OppStats(P.Stats, P.Role == EPFRole::GK); }
FPFStats UPFNation::StatsOf(int32 Key) const
{
	const FPerson& P = People[Key / 8];
	return CardStats(P.P.Stats, P.P.Role == EPFRole::GK, Key % 8, Special.Contains(Key));
}
int32 UPFNation::Ovr(int32 Key) const { return Key >= 0 && People.IsValidIndex(Key / 8) ? StatsOf(Key).Overall(People[Key / 8].P.Role == EPFRole::GK) : 0; }
float UPFNation::AlbumShare() const { int32 N = 0; for (int32 p = 0; p < People.Num(); ++p) N += Best(p) >= 0; return People.Num() ? N / float(People.Num()) : 0.f; }
int32 UPFNation::TeamOvr() const { int32 S = 0; for (int32 K : XI) S += Ovr(K); return FMath::RoundToInt(S / 11.f); }

// ------------------------------------------------------------------------------------------------ v0.16 chemistry
// A link joins two neighbouring places of the formation (PFWorld::FormationSlots order: the keeper, the back line left to
// right, the midfield, the front). Green: both men of one nation; yellow: one confederation; red: neither. A man's chemistry
// (0..3) comes from how many of the eleven share his nation - 2-3 one, 4-6 two, 7 or more three - and one more for a green
// link, at most three. The team's is the sum (0..33). In a match every stat of his is ChemStat (2) higher a point.
const TArray<FIntPoint>& UPFNation::ChemLinks(const FString& Form)
{
	// 4-4-2: GK LB LCB RCB RB LM LCM RCM RM LS RS
	static const TArray<FIntPoint> L442 = { { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, { 4, 8 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 5, 9 }, { 6, 9 }, { 7, 10 }, { 8, 10 }, { 9, 10 } };
	// 4-3-3: GK LB LCB RCB RB LCM CM RCM LW ST RW
	static const TArray<FIntPoint> L433 = { { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 5 }, { 2, 6 }, { 3, 6 }, { 4, 7 }, { 5, 6 }, { 6, 7 }, { 5, 8 }, { 6, 9 }, { 7, 10 }, { 8, 9 }, { 9, 10 } };
	// 5-3-2: GK LWB LCB CB RCB RWB LCM CM RCM LS RS
	static const TArray<FIntPoint> L532 = { { 0, 2 }, { 0, 3 }, { 0, 4 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 1, 6 }, { 2, 6 }, { 3, 7 }, { 4, 8 }, { 5, 8 }, { 6, 7 }, { 7, 8 }, { 6, 9 }, { 8, 10 }, { 9, 10 } };
	// v0.19: 3-5-2 (GK LCB CB RCB LWB LCM CM RCM RWB LS RS), 4-5-1 (GK LB LCB RCB RB LM LCM CM RCM RM ST), 4-2-3-1 (GK LB LCB
	// RCB RB LH RH LM AM RM ST), 4-3-1-2 (GK LB LCB RCB RB LCM CM RCM AM LS RS), 3-4-3 (GK LCB CB RCB LWB LCM RCM RWB LW ST RW),
	// 5-4-1 (GK LWB LCB CB RCB RWB LM LCM RCM RM ST)
	static const TArray<FIntPoint> L352 = { { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 1, 4 }, { 3, 8 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 5, 9 }, { 7, 10 }, { 9, 10 } };
	static const TArray<FIntPoint> L451 = { { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 5 }, { 2, 7 }, { 3, 7 }, { 4, 9 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 8, 9 }, { 6, 10 }, { 8, 10 } };
	static const TArray<FIntPoint> L4231 = { { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 7 }, { 2, 5 }, { 3, 6 }, { 4, 9 }, { 5, 6 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 8, 9 }, { 8, 10 }, { 7, 10 }, { 9, 10 } };
	static const TArray<FIntPoint> L4312 = { { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 5 }, { 2, 6 }, { 3, 6 }, { 4, 7 }, { 5, 6 }, { 6, 7 }, { 5, 8 }, { 7, 8 }, { 8, 9 }, { 8, 10 }, { 9, 10 } };
	static const TArray<FIntPoint> L343 = { { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 2, 3 }, { 1, 4 }, { 3, 7 }, { 1, 5 }, { 3, 6 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 4, 8 }, { 7, 10 }, { 5, 9 }, { 6, 9 }, { 8, 9 }, { 9, 10 } };
	static const TArray<FIntPoint> L541 = { { 0, 2 }, { 0, 3 }, { 0, 4 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 1, 6 }, { 2, 7 }, { 4, 8 }, { 5, 9 }, { 6, 7 }, { 7, 8 }, { 8, 9 }, { 7, 10 }, { 8, 10 } };
	return Form == TEXT("4-3-3") ? L433 : Form == TEXT("5-3-2") ? L532 : Form == TEXT("3-5-2") ? L352 : Form == TEXT("4-5-1") ? L451 : Form == TEXT("4-2-3-1") ? L4231 : Form == TEXT("4-3-1-2") ? L4312 : Form == TEXT("3-4-3") ? L343 : Form == TEXT("5-4-1") ? L541 : L442;
}

int32 UPFNation::Confed(int32 Nation)
{
	// the 32 nations of 1998 (GameData/Nations/nations.json): 0 UEFA, 1 CONMEBOL, 2 CAF, 3 AFC, 4 CONCACAF
	static const TMap<FString, int32> C = {
		{ TEXT("scotland"), 0 }, { TEXT("norway"), 0 }, { TEXT("italy"), 0 }, { TEXT("austria"), 0 }, { TEXT("france"), 0 }, { TEXT("denmark"), 0 }, { TEXT("spain"), 0 }, { TEXT("bulgaria"), 0 },
		{ TEXT("netherlands"), 0 }, { TEXT("belgium"), 0 }, { TEXT("germany"), 0 }, { TEXT("yugoslavia"), 0 }, { TEXT("romania"), 0 }, { TEXT("england"), 0 }, { TEXT("croatia"), 0 },
		{ TEXT("brazil"), 1 }, { TEXT("chile"), 1 }, { TEXT("paraguay"), 1 }, { TEXT("colombia"), 1 }, { TEXT("argentina"), 1 },
		{ TEXT("morocco"), 2 }, { TEXT("cameroon"), 2 }, { TEXT("south-africa"), 2 }, { TEXT("nigeria"), 2 }, { TEXT("tunisia"), 2 },
		{ TEXT("saudi-arabia"), 3 }, { TEXT("south-korea"), 3 }, { TEXT("iran"), 3 }, { TEXT("japan"), 3 },
		{ TEXT("mexico"), 4 }, { TEXT("usa"), 4 }, { TEXT("jamaica"), 4 } };
	const TArray<FPFClub>& N = PFWorld::Nations();
	const int32* V = N.IsValidIndex(Nation) ? C.Find(N[Nation].Id) : nullptr;
	return V ? *V : -1;
}

int32 UPFNation::LinkCol(int32 A, int32 B) const
{
	if (A < 0 || B < 0 || !People.IsValidIndex(A / 8) || !People.IsValidIndex(B / 8)) return -1;
	const int32 Na = People[A / 8].Nation, Nb = People[B / 8].Nation;
	if (Na == Nb) return 2;
	const int32 Ca = Confed(Na); return Ca >= 0 && Ca == Confed(Nb) ? 1 : 0;
}

int32 UPFNation::Chem(const int32 In[11], int32 Out[11]) const
{
	int32 Team = 0;
	const TArray<FIntPoint>& Links = ChemLinks(Formation);
	for (int32 i = 0; i < 11; ++i)
	{
		Out[i] = 0;
		if (In[i] < 0 || !People.IsValidIndex(In[i] / 8)) continue;
		const int32 Nt = People[In[i] / 8].Nation; int32 Same = 0;
		for (int32 k = 0; k < 11; ++k) Same += In[k] >= 0 && People.IsValidIndex(In[k] / 8) && People[In[k] / 8].Nation == Nt;
		bool bGreen = false;
		for (const FIntPoint& Lk : Links) if ((Lk.X == i || Lk.Y == i) && LinkCol(In[Lk.X], In[Lk.Y]) == 2) bGreen = true;
		Out[i] = FMath::Min(int32(ChemMax), (Same >= 7 ? 3 : Same >= 4 ? 2 : Same >= 2 ? 1 : 0) + (bGreen ? 1 : 0));
		Team += Out[i];
	}
	return Team;
}

void UPFNation::ChemBoost(FPFStats& S, int32 Points, bool bKeeper)
{
	const int32 B = FMath::Clamp(Points, 0, int32(ChemMax)) * ChemStat; if (B <= 0) return;
	auto Up = [B](uint8& V) { V = uint8(FMath::Clamp(int32(V) + B, 1, 99)); };
	Up(S.Pace); Up(S.Accel); Up(S.Agility); Up(S.Control); Up(S.Passing); Up(S.Shooting); Up(S.Heading); Up(S.Tackling); Up(S.Positioning); Up(S.Reactions); Up(S.Stamina);
	if (bKeeper) Up(S.Keeping);
}

// ------------------------------------------------------------------------------------------------ packs
int32 UPFNation::RollTier(int32 Pack, int32 MinTier)
{
	Pack = FMath::Clamp(Pack, 0, NumPacks - 1);
	float Tot = 0; for (int32 t = MinTier; t < 8; ++t) Tot += PackOdds[Pack][t];
	float R = Rng.Unit() * Tot;
	for (int32 t = MinTier; t < 8; ++t) { R -= PackOdds[Pack][t]; if (R < 0 && PackOdds[Pack][t] > 0) return t; }
	for (int32 t = MinTier; t < 8; ++t) if (PackOdds[Pack][t] > 0) return t;
	return MinTier;
}
int32 UPFNation::RollCard(int32 Pack, int32 MinTier)
{
	int32 Person = Pack == PackNationIdx ? FMath::Clamp(PackNation, 0, 31) * 22 + Rng.Int(22) : Rng.Int(People.Num());
	if (Pack == PackPromoIdx) { const TArray<int32> Nn = PromoNations(); if (Nn.Num()) Person = Nn[Rng.Int(Nn.Num())] * 22 + Rng.Int(22); }
	return Person * 8 + RollTier(Pack, MinTier);
}

// ------------------------------------------------------------------------------------------------ the weekly promo
int32 UPFNation::WeekNow()
{
	int32 W = 0; if (FParse::Value(FCommandLine::Get(), TEXT("pfpromoweek="), W)) return W;   // a test can pick the week
	return FMath::FloorToInt((FDateTime::Now() - FDateTime(1998, 6, 8)).GetTotalDays() / 7.0);
}
TArray<int32> UPFNation::PromoNations() const
{
	TArray<int32> R; const FString G = FString::Chr(TCHAR('A' + PromoGroup()));
	const TArray<FPFClub>& N = PFWorld::Nations();
	for (int32 n = 0; n < N.Num() && n < 32; ++n) if (N[n].Group.Equals(G, ESearchCase::IgnoreCase)) R.Add(n);
	if (R.Num() == 0) for (int32 n = PromoGroup() * 4; n < PromoGroup() * 4 + 4 && n < N.Num(); ++n) R.Add(n);   // no groups in the data: four in a row
	return R;
}
bool UPFNation::IsPromoMan(int32 Person) const
{
	// the week's men: each group nation's PromoMen best by their own rating
	if (!People.IsValidIndex(Person) || !PromoNations().Contains(People[Person].Nation)) return false;
	const int32 Base = People[Person].Nation * 22; int32 Better = 0;
	for (int32 i = 0; i < 22; ++i) if (People.IsValidIndex(Base + i) && Base + i != Person && (People[Base + i].Ovr > People[Person].Ovr || (People[Base + i].Ovr == People[Person].Ovr && Base + i < Person))) ++Better;
	return Better < PromoMen;
}
void UPFNation::PromoRefresh() { const int32 W = WeekNow(); if (W != PromoWk) { PromoWk = W; PromoBought = 0; } }
int32 UPFNation::PromoLeft() { PromoRefresh(); return FMath::Max(0, int32(PromoPerWeek) - PromoBought); }

bool UPFNation::BuyPack(int32 Pack, bool bFree)
{
	Pack = FMath::Clamp(Pack, 0, NumPacks - 1);
	if (Pack == PackPromoIdx && !bFree && PromoLeft() <= 0) return false;
	if (!bFree) { if (Francs < PackPrice[Pack]) return false; Francs -= PackPrice[Pack]; }
	if (Pack == PackPromoIdx && !bFree) ++PromoBought;
	// the first sticker keeps the pack's promise; the best is turned over last
	TArray<int32> Got; TArray<bool> Spec;
	for (int32 i = 0; i < 5; ++i)
	{
		int32 K = RollCard(Pack, i == 0 ? PackMin[Pack] : 0); bool bSp = false;
		if (Pack == PackPromoIdx)
		{
			// the promo's first card is always one of the week's men in his PROMO card; any other of them is, half the time
			if (i == 0) { TArray<int32> Men; for (int32 n : PromoNations()) for (int32 j = 0; j < 22; ++j) if (IsPromoMan(n * 22 + j)) Men.Add(n * 22 + j); if (Men.Num()) K = Men[Rng.Int(Men.Num())] * 8 + K % 8; }
			bSp = IsPromoMan(K / 8) && (i == 0 || Rng.Unit() < 0.5f);
		}
		// v0.32 pack32: five different men (the same one twice in a pack looked like a fault)
		if (PF::Ship(TEXT("pack32")) && i > 0) for (int32 Try = 0; Try < 12 && Got.ContainsByPredicate([K](int32 G) { return G / 8 == K / 8; }); ++Try) { K = RollCard(Pack, 0); bSp = Pack == PackPromoIdx && IsPromoMan(K / 8) && Rng.Unit() < 0.5f; }
		Got.Add(K); Spec.Add(bSp);
	}
	TArray<int32> Ord = { 0, 1, 2, 3, 4 };
	Ord.Sort([&](int32 A, int32 B) { const int32 Ra = Got[A] % 8 * 2 + Spec[A], Rb = Got[B] % 8 * 2 + Spec[B]; return Ra < Rb; });
	for (int32 i = 0; i < 5; ++i)
	{
		const int32 K = Got[Ord[i]]; OpenCards[i] = K; OpenSpecial[i] = Spec[Ord[i]];
		OpenNew[i] = OpenSpecial[i] ? !Special.Contains(K) : !Own.Contains(K);
		Give(K); if (OpenSpecial[i]) Special.FindOrAdd(K)++;
	}
	Shown = 0; OpenT = 0.f; FlipT = -1.f; TurnT = -1.f; PickSlot = Pack;
	Save();
	return true;
}

FString UPFNation::PackArt(int32 Pack) const
{
	// v0.26: looked for on the disk once a session (the store's wall asked some 75 times a picture)
	static TMap<int32, FString> Seen; const int32 Key = FMath::Clamp(Pack, 0, NumPacks - 1) * 100 + (Pack == PackPromoIdx ? PromoGroup() : Pack == PackNationIdx ? PackNation : 0);
	if (const FString* S = Seen.Find(Key)) return *S;
	return Seen.Add(Key, PackArt0(Pack));
}

FString UPFNation::PackArt0(int32 Pack) const
{
	// the owner's chosen pack art (GameData/UI/packs/<pack>.png, a nation's own nation_<id>.png), else the v0.12 pouches
	static const TCHAR* Id[NumPacks] = { TEXT("rookie"), TEXT("classic"), TEXT("gold"), TEXT("prestige"), TEXT("icon"), TEXT("nation"), TEXT("promo") };
	const int32 Pk = FMath::Clamp(Pack, 0, NumPacks - 1);
	if (Pk == PackPromoIdx) { const FString G = FString::Printf(TEXT("GameData/UI/packs/promo_%c.png"), TCHAR('a' + PromoGroup())); if (FPaths::FileExists(PF::DataPath(G))) return G; }
	if (Pk == PackNationIdx && PFWorld::Nations().IsValidIndex(PackNation))
	{ const FString NOwn = FString::Printf(TEXT("GameData/UI/packs/nation_%s.png"), *PFWorld::Nations()[PackNation].Id); if (FPaths::FileExists(PF::DataPath(NOwn))) return NOwn; }
	const FString POwn = FString::Printf(TEXT("GameData/UI/packs/%s.png"), Id[Pk]); if (FPaths::FileExists(PF::DataPath(POwn))) return POwn;
	static const int32 Old[NumPacks] = { 0, 0, 1, 2, 2, 1, 2 };
	return FString::Printf(TEXT("GameData/UI/coupe/pochette_%d.png"), Old[Pk]);
}
FLinearColor UPFNation::PackTint(int32 Pack) const
{
	// the old pouches stand in for the new packs until their art is in: rookie greener, icon darker
	if (PackArt(Pack).Contains(TEXT("/packs/"))) return FLinearColor::White;
	return Pack == 0 ? FLinearColor(0.7f, 1.f, 0.75f) : Pack == 4 ? FLinearColor(0.75f, 0.6f, 1.f) : Pack == PackNationIdx ? FLinearColor(1.f, 0.85f, 0.7f) : FLinearColor::White;
}
FString UPFNation::PackTitle(int32 Pack) const
{
	if (Pack == PackNationIdx && PFWorld::Nations().IsValidIndex(PackNation)) return PFWorld::Nations()[PackNation].Name.ToUpper() + TEXT(" PACK");
	if (Pack == PackPromoIdx) return TEXT("PROMO PACK: ") + PromoGroupName();
	return FString(PackName[FMath::Clamp(Pack, 0, NumPacks - 1)]) + TEXT(" PACK");
}

int64 UPFNation::SellDoubles(bool bDo)
{
	int64 V = 0;
	for (auto& KV : Own) if (KV.Value > 1) { V += int64(KV.Value - 1) * TierSell[KV.Key % 8]; if (bDo) { KV.Value = 1; if (int32* Sp = Special.Find(KV.Key)) *Sp = FMath::Min(*Sp, 1); } }
	if (bDo) { Francs += V; Save(); }
	return V;
}

// ------------------------------------------------------------------------------------------------ the eleven
void UPFNation::AutoPick()
{
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	TArray<int32> Keys;
	if (PF::Ship(TEXT("team26")))   // v0.26: his best card by its rating (a PROMO of a lower print can beat a plain higher one)
	{
		TMap<int32, int32> Bk; for (const auto& KV : Own) { int32& K = Bk.FindOrAdd(KV.Key / 8, KV.Key); const int32 Oa = Ovr(KV.Key), Ob = Ovr(K); if (Oa > Ob || (Oa == Ob && KV.Key > K)) K = KV.Key; }
		for (const auto& KV : Bk) Keys.Add(KV.Value);
	}
	else for (const auto& KV : Own) if (KV.Key % 8 == Best(KV.Key / 8)) Keys.Add(KV.Key);
	Keys.Sort([this](int32 A, int32 B) { const int32 Oa = Ovr(A), Ob = Ovr(B); return Oa != Ob ? Oa > Ob : A < B; });
	for (int32 i = 0; i < 11; ++i)
	{
		XI[i] = -1;
		for (int32 k = 0; k < Keys.Num(); ++k) if (People[Keys[k] / 8].P.Role == R[i]) { XI[i] = Keys[k]; Keys.RemoveAt(k); break; }
	}
}

void UPFNation::OpenSum26()
{
	New26 = 0; Best26 = -1; for (int32 i = 0; i < 5; ++i) { New26 += OpenNew[i]; if (Best26 < 0 || Ovr(OpenCards[i]) > Ovr(Best26)) Best26 = OpenCards[i]; }
	// what BEST TEAM would be worth now, against the eleven as it stands
	int32 Was[11]; FMemory::Memcpy(Was, XI, sizeof(Was)); const int32 O0 = TeamOvr(); AutoPick(); bool bIn = false; for (int32 K : XI) for (int32 Cd : OpenCards) bIn |= K == Cd; Gain26 = bIn ? FMath::Max(0, TeamOvr() - O0) : 0; FMemory::Memcpy(XI, Was, sizeof(Was));
}
void UPFNation::Keep26() { if (PF::Ship(TEXT("team26"))) { Undo26 = TArray<int32>(XI, 11); Undo26Form = Formation; } }
void UPFNation::Place26() { UPFFlow* Fl = F(); if (Fl && !Fl->Play26(TEXT("s26_place"), 0.9f)) Fl->PlaySfx(TEXT("ui_select"), 0.6f); }

void UPFNation::Fix(bool bForm)
{
	// anything missing, doubled or out of place is filled again
	const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	static const bool bKeep = PF::Ship(TEXT("team26"));   // v0.26: a man you put in another line stays there (the cup and the next start put him back)
	TSet<int32> Used; bool bBad = false;
	for (int32 i = 0; i < 11; ++i)
	{
		const int32 K = XI[i];
		if (K < 0 || !Own.Contains(K) || ((bForm || !bKeep) && People[K / 8].P.Role != R[i]) || Used.Contains(K / 8)) { XI[i] = -1; bBad = true; } else Used.Add(K / 8);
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

// v0.18 (owner: no card or name may cover another card): with the closer camera every sticker is 178 tall, so the formation
// is laid out on the screen: where each sticker's feet stand (1920x1080 units, FormationSlots order), the rows and the men
// across far enough apart that no sticker, and no name plate (198 wide at most, PlateW), comes within 8 of another
// sticker or plate. Their spots on the grass (for the links and the shadows) are found back through the camera.
// Made with the v18 camera (GameData/UI/Squad3D/v18/camera.json): the rows stay where the formation's lines fall on the
// pitch, give or take a few metres.
static const FVector2D* TeamSpots(const FString& Form)
{
	static const FVector2D S442[11] = { {1234, 972}, {738, 764}, {1055, 790}, {1413, 790}, {1730, 764}, {840, 520}, {1091, 548}, {1377, 548}, {1628, 520}, {1129, 316}, {1339, 316} };
	static const FVector2D S433[11] = { {1234, 972}, {738, 764}, {1055, 790}, {1413, 790}, {1730, 764}, {997, 540}, {1234, 566}, {1471, 540}, {944, 318}, {1234, 310}, {1524, 318} };
	static const FVector2D S532[11] = { {1234, 972}, {704, 712}, {976, 744}, {1234, 754}, {1492, 744}, {1764, 712}, {1001, 524}, {1234, 536}, {1467, 524}, {1127, 304}, {1341, 304} };
	if (PFSquad3D::CardPx() <= 0.f) return nullptr;   // -pfnoteamcam: the v0.17 spots, in perspective
	// v0.19: the six new formations, to the same rule (no sticker or plate within 8 of another: -pfteamtest measures it)
	static const FVector2D S352[11] = { {1234, 972}, {976, 744}, {1234, 754}, {1492, 744}, {690, 540}, {958, 526}, {1234, 536}, {1510, 526}, {1778, 540}, {1129, 306}, {1339, 306} };
	static const FVector2D S451[11] = { {1234, 972}, {738, 764}, {1055, 790}, {1413, 790}, {1730, 764}, {760, 530}, {1008, 548}, {1234, 560}, {1460, 548}, {1708, 530}, {1234, 320} };
	static const FVector2D S4231[11] = { {1234, 972}, {738, 772}, {1030, 790}, {1438, 790}, {1730, 772}, {1124, 566}, {1344, 566}, {830, 520}, {1234, 340}, {1638, 520}, {1452, 300} };
	static const FVector2D S4312[11] = { {1234, 972}, {738, 764}, {1055, 790}, {1413, 790}, {1730, 764}, {900, 540}, {1234, 578}, {1568, 540}, {1234, 360}, {1010, 304}, {1458, 304} };
	static const FVector2D S343[11] = { {1234, 972}, {976, 744}, {1234, 754}, {1492, 744}, {752, 540}, {1091, 526}, {1377, 526}, {1716, 540}, {944, 308}, {1234, 304}, {1524, 308} };
	static const FVector2D S541[11] = { {1234, 972}, {704, 712}, {976, 744}, {1234, 754}, {1492, 744}, {1764, 712}, {838, 490}, {1104, 524}, {1364, 524}, {1630, 490}, {1234, 304} };
	return Form == TEXT("4-3-3") ? S433 : Form == TEXT("5-3-2") ? S532 : Form == TEXT("3-5-2") ? S352 : Form == TEXT("4-5-1") ? S451 : Form == TEXT("4-2-3-1") ? S4231 : Form == TEXT("4-3-1-2") ? S4312 : Form == TEXT("3-4-3") ? S343 : Form == TEXT("5-4-1") ? S541 : S442;
}

float UPFNation::PlateW(const FString& Name, float* OutTw)
{
	// a name plate: the name, then three chemistry diamonds; a name longer than 12 letters is squeezed into 154 (v0.17: 220)
	const float Tw = FMath::Min(Name.Len() * 11.f + 22.f, 154.f);
	if (OutTw) *OutTw = Tw;
	return Tw + 44.f;
}

FVector UPFNation::SlotGround(int32 Slot) const
{
	if (const FVector2D* Sp = TeamSpots(Formation)) return Slot >= 0 && Slot < 11 ? PFSquad3D::Unproject(Sp[Slot]) : FVector::ZeroVector;
	const TArray<FVector2D> Sl = PFWorld::FormationSlots(Formation);
	return Sl.IsValidIndex(Slot) ? PFSquad3D::SlotWorld(Sl[Slot]) : FVector::ZeroVector;
}

bool UPFNation::Slot3D(int32 Slot, float& X, float& Yb, float& Wc, float& Depth) const
{
	// v0.14: the formation spot on the 3D pitch; the sticker stands 7.5 m tall there (as in the mock-up). v0.16 (owner: "zoom
	// in more ... the player stickers will be a little bigger"): the closer camera, and 8.25 m (camera.json sticker_h_m)
	if (Slot < 0 || Slot >= 11 || PFWorld::FormationSlots(Formation).Num() != 11) return false;
	const FVector P = SlotGround(Slot); FVector2D A, B; float Dt = 0.f;
	if (!PFSquad3D::Project(P, A, Depth) || !PFSquad3D::Project(P + FVector(0, 0, PFSquad3D::StickerHeight()), B, Dt)) return false;
	X = A.X; Yb = A.Y; Wc = (A.Y - B.Y) * 0.75f;
	// v0.18 (owner: "The forwards' cards are smaller than the goalkeeper's. Make them all the same size and 15 to 20% bigger"):
	// with the closer camera every sticker is the same size on screen (178 tall: the keeper's was 151, a forward's 108), on
	// its spot (TeamSpots)
	if (const FVector2D* Sp = TeamSpots(Formation)) { X = Sp[Slot].X; Yb = Sp[Slot].Y; Wc = PFSquad3D::CardPx() * 0.75f; }
	return true;
}

void UPFNation::SlotPos(int32 Slot, float& X, float& Y) const
{
	float Yb = 0.f, Wc = 0.f, D = 0.f;
	if (Slot3D(Slot, X, Yb, Wc, D)) Y = Yb - Wc * 4.f / 3.f; else { X = 960.f; Y = 540.f; }
}

int32 UPFNation::HoverSlot() const
{
	const UPFFlow* Fl = F(); if (!Fl) return -1;
	int32 Best = -1; float Bd = 1e9f;
	for (int32 i = 0; i < 11; ++i)
	{
		float X, Yb, Wc, D; if (!Slot3D(i, X, Yb, Wc, D)) continue;
		const FVector2D M = Fl->MouseU; const float Pad = 14.f;
		if (M.X > X - Wc * 0.5f - Pad && M.X < X + Wc * 0.5f + Pad && M.Y > Yb - Wc * 4.f / 3.f - Pad && M.Y < Yb + Pad && D < Bd) { Bd = D; Best = i; }
	}
	return Best;
}

int32 UPFNation::KitIndex() { Load(); return FMath::Max(0, PFWorld::Nations().IndexOfByPredicate([this](const FPFClub& X) { return X.Id == KitNation; })); }

void UPFNation::OpenTactics(EPFNScreen From)
{
	// v0.19: the TACTICS screen for your own side: the formation picks the eleven again, the rest is kept under "my_team"
	UPFFlow* Fl = F(); if (!Fl) return; TacFrom = From; Screen = EPFNScreen::Tactics;
	const FPFClub* Kit = PFWorld::FindNation(KitNation);
	auto Names = [this](FPFTacEdit& E) { for (int32 i = 0; i < 11; ++i) if (XI[i] >= 0 && People.IsValidIndex(XI[i] / 8)) { const FPerson& P = People[XI[i] / 8]; E.Names[i] = PFWorld::ShirtName(P.P.Name, P.P.Shirt); E.Nos[i] = i + 1; E.Faces[i] = P.Portrait; } else { E.Names[i] = TEXT("NOBODY"); E.Nos[i] = i + 1; E.Faces[i].Reset(); } };
	FPFTeamSetup T; T.Formation = Formation; T.ClubSlug = KitNation; if (Kit) { T.Kit = Kit->Kits.Home; T.KeeperKit = Kit->Kits.Keeper1; }
	FString Fm; FPFOrders O[11]; if (UPFFlow::TacLoad(TEXT("my_team"), Fm, T.Tac, O)) T.XI.SetNum(11); for (int32 i = 0; i < T.XI.Num(); ++i) { if (Fm == Formation) T.XI[i].Orders = O[i]; T.XI[i].Name.Reset(); }
	Fl->TacOpen(TEXT("my_team"), TeamName(), T, [this, Names](FPFTacEdit& E) { if (Formation != E.Form) { Formation = E.Form; Fix(true); Save(); RackFor = -2; ChemShown = -1; } Names(E); }, [](FPFTacEdit&) {});
	Names(Fl->Tac);
}

bool UPFNation::MySetup(FPFMatchSetup& S, int32 OppNation, FString& Why)
{
	Load(); UPFFlow* Fl = F();
	const TArray<FPFClub>& N = PFWorld::Nations();
	const FPFClub* Kit = PFWorld::FindNation(KitNation);
	if (!Fl || !Kit || !N.IsValidIndex(OppNation)) { Why = TEXT("No opponent."); return false; }
	const FPFClub& Opp = N[OppNation];
	S.Seed = FPlatformTime::Cycles64();
	S.Home.Name = TeamName(); S.Home.Short = TEXT("YOU"); S.Home.BadgePath = COUPE("cocarde"); S.Home.Figure = KitNation; S.Home.ClubSlug = KitNation; S.Home.bHuman = true; S.Home.TacKey = TEXT("my_team"); S.Home.Formation = Formation;
	const TArray<FVector2D> Sl = PFWorld::FormationSlots(Formation); const TArray<EPFRole> R = PFWorld::FormationRoles(Formation);
	On26 = TArray<int32>(XI, 11); int32 Ch[11]; const int32 TeamChem = Chem(XI, Ch);   // v0.16: chemistry makes them play better (not their cards)
	for (int32 i = 0; i < 11; ++i)
	{
		if (XI[i] < 0) { Why = TEXT("Every place needs a sticker."); return false; }
		FPFPlayerSetup P; P.Name = People[XI[i] / 8].P.Name; P.Number = i + 1; P.Role = R[i]; P.Slot = Sl[i]; P.Stats = StatsOf(XI[i]); P.Sprite = KitNation; P.Shirt = People[XI[i] / 8].P.Shirt; P.Portrait = FString::Printf(TEXT("%s_%d"), *N[People[XI[i] / 8].Nation].Id, People[XI[i] / 8].Idx + 1);
		ChemBoost(P.Stats, Ch[i], R[i] == EPFRole::GK);
		S.Home.XI.Add(P);
	}
	UE_LOG(LogPF, Display, TEXT("PFCHEM match: team chemistry %d/33, each man +%d on every stat a point (%d %d %d %d %d %d %d %d %d %d %d)"), TeamChem, int32(ChemStat), Ch[0], Ch[1], Ch[2], Ch[3], Ch[4], Ch[5], Ch[6], Ch[7], Ch[8], Ch[9], Ch[10]);
	S.Away = PFWorld::NationTeam(Opp);
	ScaleOpponents(S.Away);   // v0.18 opp18: the national eleven on the table that matches the cards
	PFWorld::DressTeams(S, Kit->Kits, Opp.Kits);
	static const TCHAR* St[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") };
	S.Stage = St[Rng.Int(3)]; S.StadiumSlug = KitNation; S.Venue = Fl->Venues()[Rng.Int(Fl->Venues().Num())].Id;
	S.HalfSeconds = PFLen28::Secs(Fl->FriendlyLen % 4);
	return true;
}

FString UPFNation::AfterMyMatch(int32 A, int32 B, bool bQuit, int64 Reward)
{
	Load();
	if (bQuit) Lost++; else (A > B ? Won : A == B ? Drawn : Lost)++;
	Francs += Reward;
	// every man of the eleven has played one more: a year older every ten, and at 35 he hangs up his boots
	FString Gone; if (On26.Num() != 11 || !PF::Ship(TEXT("team26"))) On26 = TArray<int32>(XI, 11); const TArray<int32> Eleven = MoveTemp(On26); On26.Reset();
	for (int32 i = 0; i < 11; ++i)
	{
		if (Eleven[i] < 0) continue;
		const int32 P = Eleven[i] / 8; Played.FindOrAdd(P)++;
		if (AgeOf(P) >= RetireAge)
		{
			for (int32 t = 0; t < 8; ++t) { Own.Remove(P * 8 + t); Special.Remove(P * 8 + t); }
			Played.Remove(P);
			Gone += (Gone.IsEmpty() ? TEXT("") : TEXT(", ")) + PFWorld::ShirtName(People[P].P.Name, FString()).ToUpper();
		}
	}
	if (!Gone.IsEmpty()) Fix();
	Save();
	return Gone;
}

void UPFNation::PlayMatch()
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations();
	FPFMatchSetup S; FString Why;
	if (!Fl || !MySetup(S, Opponent, Why)) { Say(TEXT("YOUR TEAM IS NOT COMPLETE"), Why, EPFNScreen::Team); return; }
	const int32 Tier = N[Opponent].Tier; const FString OppName = N[Opponent].Name;
	Fl->StartMatch(S, [this, Tier, OppName](const FPFMatch& M)
	{
		const int32 A = M.Score[0], B = M.Score[1]; UPFFlow* Fw = F();
		const int64 Win = M.bQuit ? 0 : (A > B ? 400 + 120 * Tier : A == B ? 200 + 60 * Tier : 100) + 40 * FMath::Min(A, 5);
		const FString Head = M.bQuit ? TEXT("FORFEIT") : A > B ? TEXT("VICTORY!") : A == B ? TEXT("A DRAW") : TEXT("DEFEAT");
		const FString Gone = AfterMyMatch(A, B, M.bQuit, Win);
		UE_LOG(LogPF, Display, TEXT("PFNATION match: %s %d-%d %s, quit %d, +%lld F, purse %lld F, record %d-%d-%d"), *TeamName(), A, B, *OppName, M.bQuit ? 1 : 0, Win, Francs, Won, Drawn, Lost);
		Say(Head, (Win > 0 ? FString::Printf(TEXT("%d - %d against %s.  You earn %lld francs."), A, B, *OppName, Win) : FString(TEXT("You walked off. No francs this time."))) + (Gone.IsEmpty() ? FString() : TEXT("  Retired: ") + Gone + TEXT(".")), EPFNScreen::Hub);
		if (!Fw) return;
		if (M.bQuit) Fw->Go(EPFScreen::Nation); else { Fw->Go(EPFScreen::Result); Fw->AfterResult = [Fw]() { Fw->Go(EPFScreen::Nation); }; }
	});
}

// ------------------------------------------------------------------------------------------------ input
void UPFNation::Enter(bool bAlbum) { Load(); Start(); bFromMain = bAlbum; Sel = 0; Screen = bAlbum ? EPFNScreen::Album : EPFNScreen::Hub; Undo26.Reset(); if (bUnread26) { bUnread26 = false; Say(TEXT("YOUR ALBUM IS BUSY"), TEXT("Another program holds the file. This is a spare album and nothing is saved: close the game and start it again."), Screen); } }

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
		if (Pad.pDown) { Sel = (Sel + 1) % 6; Move(); }
		if (Pad.pUp) { Sel = (Sel + 5) % 6; Move(); }
		if (Pad.pA)
		{
			Pick();
			// v0.15: INTERNATIONAL CUP in place of the friendly (PFCup in its International mode), the CARD STORE for the packs
			if (Sel == 0) { Fix(); if (UPFCup* Cu = UPFCup::Get(this)) { Fl->Go(EPFScreen::Cup); Cu->Enter(true); } bFromMain = false; break; }
			static const EPFNScreen To[] = { EPFNScreen::Opponent, EPFNScreen::Team, EPFNScreen::Tactics, EPFNScreen::Store, EPFNScreen::Album, EPFNScreen::Club };
			if (Sel == 2) { OpenTactics(EPFNScreen::Hub); break; }   // v0.19
			Screen = To[Sel]; bFromMain = false; Sel = 0; if (Screen == EPFNScreen::Store) StoreEnter();
			if (Screen == EPFNScreen::Team) { ChemShown = -1; RackFor = -2; Undo26.Reset(); }   // v0.18: no eruption for what changed elsewhere (a man retired)
		}
		else if (Pad.pB) Fl->Go(EPFScreen::Main);
		break;
	case EPFNScreen::Tactics: if (Fl->Tac.bOpen) Fl->TacTick(Pad); else Screen = TacFrom; break;   // v0.19
	case EPFNScreen::Opponent:
		Fl->CGridMove(Sel, Pad); Opponent = Sel;
		if (Pad.pX) { Sel = Opponent = Rng.Int(32); Move(); }
		if (Pad.pA) { Pick(); PlayMatch(); }
		else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 0; }
		break;
	case EPFNScreen::Team:
	{
		{
			// v0.16: the stands roar when the team's chemistry goes up (and cheer a little at every sticker put in)
			// v0.18 (owner: "If it's an improvement to the team chemistry, it goes boom, and the whole stadium erupts ... If it's
			// negative, it doesn't do anything"): the eruption, bigger and longer the more it went up (PFSquad3D::Erupt); the
			// next press skips it (and still does what it does). -pfnoswapboom: v0.16's cheer
			static const bool bBoom = PF::Ship(TEXT("swapboom"));
			int32 Ch[11]; const int32 Tc = Chem(XI, Ch);
			if (bBoom && PFSquad3D::EruptAge() >= 0.f && (Pad.pA || Pad.pB || Pad.pX || Pad.pY || Pad.pLB || Pad.pRB || Pad.pUp || Pad.pDown || Pad.pLeft || Pad.pRight || Pad.pClick || Pad.pStart)) PFSquad3D::EruptSkip();
			if (ChemShown >= 0 && Tc > ChemShown)
			{
				ChemUpT = Fl->Time;
				const int32 Gain = Tc - ChemShown;
				if (bBoom)
				{
					PFSquad3D::Erupt(Gain);
					Fl->PlaySfx(TEXT("kick_shot"), 0.75f);                                        // the boom
					Fl->PlaySfx(TEXT("crowd_goal"), FMath::Min(1.f, 0.5f + 0.1f * Gain));         // the roar
					if (Gain >= 3) Fl->PlaySfx(TEXT("crowd_clap"), 0.55f);
				}
				else { PFSquad3D::Cheer(2.6f); Fl->PlaySfx(TEXT("crowd_goal"), 0.3f); }
			}
			ChemShown = Tc;
		}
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
		// v0.14 (owner: "move cards around"): pick a sticker up and drop it on another place - the two swap. The mouse drags
		// (or clicks one, then the other); a sticker from the rack on the left goes in where it is dropped.
		auto Drop = [&](int32 To) { if (Held >= 0 && To >= 0 && To != Held) { Keep26(); Swap(XI[Held], XI[To]); Save(); Place26(); RackFor = -2; if (!PF::Ship(TEXT("swapboom"))) PFSquad3D::Cheer(1.2f); } Held = -1; bHeldMouse = false; };
		if (RackHeld >= 0)
		{
			if (Pad.rClick || !Pad.bLMB)
			{
				const int32 To = HoverSlot();
				if (To >= 0 && RackHeldKey >= 0)
				{
					// the version dragged goes in; if that man already plays elsewhere, whoever was here takes his place
					Keep26(); const int32 K = RackHeldKey; int32 Was = -1;
					for (int32 i = 0; i < 11; ++i) if (XI[i] >= 0 && XI[i] / 8 == K / 8) Was = i;
					if (Was >= 0 && Was != To) XI[Was] = XI[To];
					XI[To] = K;
					Sel = To; Save(); Place26(); RackFor = -2; if (!PF::Ship(TEXT("swapboom"))) PFSquad3D::Cheer(1.2f);
				}
				RackHeld = -1; RackHeldKey = -1;
			}
			break;
		}
		if (Pad.pClick) for (int32 k = 0; k < RackBox.Num(); ++k) if (RackBox[k].IsInside(F()->MouseU) && Rack.IsValidIndex(k)) { RackHeld = k; RackHeldKey = Rack[k]; Held = -1; Pick(); break; }
		if (RackHeld >= 0) break;
		if (Pad.pA) { if (Held < 0) { Held = Sel; bHeldMouse = Pad.pClick; Pick(); } else Drop(Sel); }
		else if (bHeldMouse && Pad.rClick) { const int32 To = HoverSlot(); if (To >= 0 && To != Held) Drop(To); else bHeldMouse = false; }   // let go over the same place: it stays in the hand for a second click
		else if (Pad.pX) { Held = -1; Pick(); PickSlot = Sel; Candidates(Sel); Sel = FMath::Max(0, Cand.Find(XI[PickSlot])); Scroll = 0; Screen = EPFNScreen::Pick; }
		else if (Pad.pStart) { Held = -1; Pick(); OpenTactics(EPFNScreen::Team); }   // v0.19
		else if (Pad.pLB || Pad.pRB) { Formation = PFTactics::NextForm(Formation, Pad.pRB ? 1 : -1); Fix(true); Save(); Pick(); Held = -1; RackFor = -2; ChemShown = -1; }   // v0.18: a new formation is not a swap (no eruption)
		else if (Pad.pY && Undo26.Num() == 11 && Undo26Form == Formation) { for (int32 i = 0; i < 11; ++i) Swap(XI[i], Undo26[i]); Fix(); Undo26.Reset(); Save(); Pick(); Held = -1; RackFor = -2; ChemShown = -1; }   // v0.26: Y takes the last change back, then it is BEST TEAM again
		else if (Pad.pY) { AutoPick(); Undo26.Reset(); Save(); Pick(); Held = -1; RackFor = -2; }
		else if (Pad.pB) { if (Held >= 0) Held = -1; else { Screen = EPFNScreen::Hub; Sel = 1; Save(); } }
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
		if (Pad.pA && Cand.IsValidIndex(Sel)) { Keep26(); XI[PickSlot] = Cand[Sel]; Save(); Place26(); RackFor = -2; Sel = PickSlot; Screen = EPFNScreen::Team; }
		else if (Pad.pB) { Sel = PickSlot; Screen = EPFNScreen::Team; }
		break;
	}
	case EPFNScreen::Packs: StoreEnter(); Screen = EPFNScreen::Store; break;   // v0.15: the packs are sold in the CARD STORE
	case EPFNScreen::Store: StoreTick(Dt, Pad); break;
	case EPFNScreen::Open:
		OpenT += Dt; OpenSounds26(OpenT - Dt, OpenT);
		if (OpenT <= Dt * 1.5f) bTurnAll26 = false;
		if (PF::Ship(TEXT("packs26")))   // v0.26: Y turns all five; a click on the picture is A; after the fifth X opens another of the same
		{
			if (Pad.pY && Shown < 5 && OpenT > OpenReady()) bTurnAll26 = true;
			if (Shown < 5 && OpenT > OpenReady() && FlipT < 0.f && (bTurnAll26 || (Pad.pClick && !Pad.pA && !Pad.pB && !Pad.pX && !Pad.pY))) { FlipT = 0.f; if (!Fl->Play26(TEXT("s26_card_flip"), 0.9f, -0.6f + 0.3f * Shown)) Move(); break; }
			if (Shown >= 5 && Pad.pX) { if (BuyPack(PickSlot, false)) { bTurnAll26 = false; Pick(); } else Fl->PlaySfx(TEXT("ui_back"), 0.5f); break; }
		}
		if (FlipT >= 0.f)
		{
			const bool bBefore = FlipT < 0.25f; FlipT += Dt;
			if (bBefore && FlipT >= 0.25f) TurnT = OpenT;
			if (bBefore && FlipT >= 0.25f && UPFFlow::Audio26()) CardSound26(Shown); else if (bBefore && FlipT >= 0.25f) Fl->PlaySfx(OpenCards[Shown] % 8 >= 4 ? TEXT("crowd_goal") : TEXT("ui_select"), 0.8f);
			if (FlipT > 0.5f) { FlipT = -1.f; Shown++; if (Shown == 5) OpenSum26(); }
		}
		else if (StoreFxOn() && OpenT < OpenLen()) { if (OpenT > 0.3f && (Pad.pA || Pad.pStart)) { const float W26 = OpenT; OpenT = FMath::Max(OpenT, 1.75f); OpenSounds26(W26, OpenT); } }   // v0.19.5: A hurries the opening
		else if (OpenT > OpenReady() && Shown < 5 && (Pad.pA || Pad.pStart)) { FlipT = 0.f; if (!Fl->Play26(TEXT("s26_card_flip"), 0.9f, -0.6f + 0.3f * Shown)) Move(); }
		else if (Shown >= 5 && (Pad.pA || Pad.pB)) { Screen = EPFNScreen::Store; Sel = 0; }
		break;
	case EPFNScreen::Album:
		Fl->CGridMove(Sel, Pad);
		if (Pad.pA) { Pick(); PageNation = Sel; Sel = 0; Screen = EPFNScreen::Page; }
		else if (Pad.pB) { if (bFromMain) { Fl->Go(EPFScreen::Main); Fl->Sel = 3; } else { Screen = EPFNScreen::Hub; Sel = 4; } }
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
			if (Sel == 0) { if (!CustomName.IsEmpty() && PF::Ship(TEXT("team26"))) { OldName26 = CustomName; CustomName.Reset(); NameIdx = D > 0 ? 0 : 5; } else if (!OldName26.IsEmpty() && ((D > 0 && NameIdx == 5) || (D < 0 && NameIdx == 0))) { CustomName = OldName26; } else { NameIdx = (NameIdx + D + 6) % 6; CustomName.Reset(); } }   // v0.26: the name you typed is one of the ring, not lost
			else { int32 k = N.IndexOfByPredicate([this](const FPFClub& X) { return X.Id == KitNation; }); KitNation = N[(k + D + 32) % 32].Id; }
		}
		// v0.16 (owner: "allow us to add a custom name for our team"): A on the name types your own (on screen or a real keyboard)
		if (Pad.pA && Sel == 0) { Pick(); Fl->AskText(TEXT("NAME YOUR TEAM"), TeamName(), 20, [this](const FString& T) { if (T.Len()) { CustomName = T.Left(20); Save(); } }); }
		else if (Pad.pA || Pad.pB) { Save(); Screen = EPFNScreen::Hub; Sel = 5; Pick(); }
		break;
	}
	case EPFNScreen::Message:
		if (Pad.pA || Pad.pB || Pad.pStart) { Pick(); Screen = MsgNext; Sel = 0; }
		break;
	}
}

// ------------------------------------------------------------------------------------------------ the sticker
// v0.13: an album sticker, not a trading card: white paper border, the owner's portrait on a flat two-tone ground in the
// nation's colours, a printed caption. The eight versions differ in print: the caption strip and, from platinum up, the foil
// ground; only the legend gives up its white border. Ratings are not printed on it: the team screens put a price dot on (bRated).
int32 UPFNation::FindPerson(const FString& Key)
{
	Load(); FString Id, No;
	if (!Key.Split(TEXT("_"), &Id, &No, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) return -1;
	const int32 n = PFWorld::Nations().IndexOfByPredicate([&Id](const FPFClub& X) { return X.Id == Id; }), i = FCString::Atoi(*No) - 1;
	return n >= 0 && i >= 0 && i < 22 ? n * 22 + i : -1;
}

// never the shirt's own colour behind the shirt: the trim, the shorts, the socks or a quiet blue
FLinearColor UPFNation::GroundOf(const FPFClub& N)
{
	auto D = [](const FLinearColor& a, const FLinearColor& b) { return FMath::Abs(a.R - b.R) + FMath::Abs(a.G - b.G) + FMath::Abs(a.B - b.B); }; auto Lum = [](const FLinearColor& c) { return c.R * .3f + c.G * .59f + c.B * .11f; };
	const FPFKit& Kt = N.Kits.Home; for (const FLinearColor& c : { Kt.Trim, Kt.Shorts, Kt.Socks }) if (D(c, Kt.Shirt) > 0.55f && Lum(c) < 0.86f && Lum(c) > 0.12f) return c;
	return FLinearColor(0.35f, 0.55f, 0.86f);
}

// v0.18 ship states: -pfnoalbumgrey (an empty dashed place for a man not found), -pfnoalbumflags (smooth flags)
static bool AlbumGrey() { static const bool b = PF::Ship(TEXT("albumgrey")); return b; }
static bool AlbumFlags() { static const bool b = PF::Ship(TEXT("albumflags")); return b; }
static bool GGreyCard = false;   // DrawSticker draws the next card in grey (a man not found yet)

void UPFNation::DrawSticker(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A, float Sq, int32 Rated)
{
	UPFFlow* Fl = F(); Load();
	if (!Fl || !People.IsValidIndex(Person) || W < 8.f) return;
	if (const int32 Sty = StickerStyle()) { DrawSticker19(C, Person, FMath::Clamp(Tier, 0, 7), X, Y, W, A, Sq, Rated, GGreyCard, Sty); return; }   // the owner's board: the left rail (2); the other layouts by -pfsticker=N
	const FPerson& P = People[Person]; const FPFClub& N = PFWorld::Nations()[P.Nation];
	Tier = FMath::Clamp(Tier, 0, 7);
	const int32 Pr = P.St.Frame >= 0 ? P.St.Frame : Tier;          // the print he is drawn in (an edit can fix it)
	const float K = W / 300.f, H = W * 4.f / 3.f, T = Fl->Time + Person * 0.37f, Cx = X + W * 0.5f; const bool bBig = W > 240.f, bTiny = W < 120.f;
	auto Px = [&](float V) { return Cx + (V - 150.f) * K * Sq; };   // Sq squashes it round its middle (the turn-over)
	auto Bx = [&](float X0, float Y0, float W0, float H0, FLinearColor Col) { Fl->DBox(C, Px(X0), Y + Y0 * K, W0 * K * Sq, H0 * K, Col); };
	const FLinearColor Wt(1, 1, 1, A);
	// v0.18 (owner: "show all the cards, but show them grayed out until you pull"): a man not found yet (DrawSlot, the
	// close-up's prints) is the same card in grey and dimmed: no colour, no foil, his name and number still easy to read
	const bool bGrey = GGreyCard;
	auto Gc = [bGrey](const FLinearColor& c) { if (!bGrey) return c; const float L = (c.R * 0.30f + c.G * 0.59f + c.B * 0.11f) * 0.40f; return FLinearColor(L * 0.96f, L * 0.98f, L * 1.08f, c.A); };
	auto Hx = [&Gc](uint32 Hc, float Al) { return Gc(PFHex(Hc, Al)); };
	const bool bSpec = IsSpecial(Person * 8 + Tier);               // v0.15.1 his PROMO card: crimson and foil, the group on a band
	Bx(5, 7, 300, 400, Hx(0x020512, 0.35f * A));
	// the paper (gold foil for the legend)
	const uint32 Gold[3] = { 0xC98A16, 0xFFD968, 0xA8690C };
	if (bSpec) { Bx(0, 0, 300, 400, Hx(0x2A0410, A)); Bx(2, 2, 296, 396, Hx(0xFFD86A, A)); Bx(5, 5, 290, 390, Hx(0x8E0E26, A)); Bx(5, 150 + 90 * FMath::Sin(T * 0.8f), 290, 40, Gc(FLinearColor(1, 1, 1, 0.2f * A))); }
	else if (Pr == 7) { Bx(0, 0, 300, 400, Hx(Gold[2], A)); Bx(2, 2, 296, 396, Hx(Gold[1], A)); Bx(5, 5, 292, 392, Hx(0xF0B428, A)); Bx(5, 150 + 90 * FMath::Sin(T * 0.8f), 292, 40, Gc(FLinearColor(1, 1, 1, 0.25f * A))); }
	else { Bx(0, 0, 300, 400, Hx(0xCFC7B0, A)); Bx(1, 1, 297, 397, Hx(0xFBF8EE, A)); }
	const float X0 = 16, Y0 = 16, W0 = 268, H0 = 314;              // the picture
	Bx(X0 - 2, Y0 - 2, W0 + 4, H0 + 4, Hx(0x050A1E, A));
	// the ground
	FLinearColor G1 = Gc(PFKitCol(N.Kits.Home.Shirt, A)), G2 = Gc(PFKitCol(N.Kits.Home.Trim, A));
	{ FLinearColor Cc; G1 = Gc(PFKitCol(!P.St.Back.IsEmpty() && PFWorld::ParseHex(P.St.Back, Cc) ? Cc : GroundOf(N), A)); }
	G2 = FLinearColor(G1.R * 0.62f, G1.G * 0.62f, G1.B * 0.62f, A);
	static const uint32 Foil[8] = { 0, 0, 0, 0, 0xB8C4D8, 0x2456D6, 0xC4162A, 0x1F3FB8 };
	if (Pr >= 4) { G1 = Hx(Foil[Pr], A); G2 = FLinearColor(G1.R * 0.6f, G1.G * 0.6f, G1.B * 0.6f, A); }
	Bx(X0, Y0, W0, H0, G1);
	if (Sq > 0.4f)
	{
		const FVector2D a = Fl->DP(Px(X0 + W0), Y + Y0 * K), b = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K), c = Fl->DP(Px(X0), Y + (Y0 + H0) * K);
		FCanvasTriangleItem Tr(a, b, c, GWhiteTexture); Tr.SetColor(G2); Tr.BlendMode = SE_BLEND_Translucent; C->DrawItem(Tr);
		if (Pr == 4) for (int32 i = 0; i < 22; ++i) Bx(X0 + 4 + i * 12.2f, Y0, 3, H0, Gc(FLinearColor(1, 1, 1, 0.22f * A)));          // pinstripe
		if (Pr == 5 && !bTiny) for (int32 r = 0; r < 12; ++r) for (int32 q = 0; q < 10; ++q) { const float Dx = X0 + 6 + q * 27 + (r % 2) * 13, Dy = Y0 + 6 + r * 26; if (Dx < X0 + W0 - 12) Bx(Dx, Dy, 9, 9, Hx(0x8FB4FF, 0.32f * A)); }   // lattice
		if (Pr == 7) { const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E }; for (int32 i = 0; i < 3; ++i) Bx(X0 + W0 * i / 3.f, Y0, W0 / 3.f, H0, Hx(Tri[i], A)); }
	}
	auto Cut = [&](UTexture2D* Tx, float Xa, float Ya, float Wa, float Ha, FLinearColor Tint)
	{
		const float L = FMath::Max(X0, Xa), R = FMath::Min(X0 + W0, Xa + Wa), U0 = FMath::Max(Y0, Ya), B = FMath::Min(Y0 + H0, Ya + Ha);
		if (R <= L || B <= U0) return;
		const float Tw = Tx->GetSizeX(), Th = Tx->GetSizeY();
		const FVector2D P0 = Fl->DP(Px(L), Y + U0 * K), P1 = Fl->DP(Px(R), Y + B * K);
		Fl->TexUV(C, Tx, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, (L - Xa) / Wa * Tw, (U0 - Ya) / Ha * Th, (R - Xa) / Wa * Tw, (B - Ya) / Ha * Th, Tint);
	};
	if (Pr >= 6 && !bGrey) if (UTexture2D* R = Fl->GetTex(COUPE("rays"))) Cut(R, X0 - 110, Y0 - 100, 490, 490, FLinearColor(1, 1, 1, 0.30f * A));
	if ((Pr >= 4 || bSpec) && !bGrey)
	{
		// the foil: still in a page of stickers, alive in the close-up
		if (UTexture2D* Tx = Fl->GetTex(COUPE("foil"))) { const float Ft = bBig ? T : Person * 0.31f; const FVector2D P0 = Fl->DP(Px(X0), Y + Y0 * K), P1 = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K); FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(Ft * 0.06f, Ft * 0.04f), FVector2D(Ft * 0.06f + 1.2f, Ft * 0.04f + 1.35f), FLinearColor(0.16f * A, 0.16f * A, 0.16f * A, 1.f)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It); }
	}
	if (Pr >= 2 && bBig && Sq > 0.95f && !bGrey)
		if (UTexture2D* Tx = Fl->GetTex(COUPE("sheen"))) { const float U = -FMath::Fmod(T * 0.35f, 2.f) + 0.5f; const FVector2D P0 = Fl->DP(Px(X0), Y + Y0 * K), P1 = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K); FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(U, 0), FVector2D(U + 0.9f, 0.5f), FLinearColor(0.22f * A, 0.22f * A, 0.22f * A, 1.f)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It); }
	// the man: his picture fills the window from the top, so his head is whole
	UTexture2D* Po = P.Portrait.IsEmpty() ? nullptr : Fl->GetTex((W * Fl->MU > 330.f ? P.Portrait + TEXT("#n") : P.Portrait) + (bGrey ? TEXT("#g") : TEXT("")));   // blown up, the pixel art keeps hard pixels
	if (Po) { const float S = FMath::Max(W0 / Po->GetSizeX(), H0 / Po->GetSizeY()), Pw = Po->GetSizeX() * S, Ph = Po->GetSizeY() * S; Cut(Po, 150 - Pw * 0.5f, Y0 + FMath::Max(H0 - Ph, -8.f), Pw, Ph, bGrey ? FLinearColor(0.50f, 0.51f, 0.55f, A) : Wt); }
	else if (UTexture2D* Bu = Fl->GetTex(FString::Printf(TEXT("GameData/Nations/busts/%s_%s.png"), *N.Id, P.P.Role == EPFRole::GK ? TEXT("keeper") : TEXT("player")))) Cut(Bu, -15, 46, 330, 270, bGrey ? FLinearColor(0.42f, 0.42f, 0.45f, A) : Wt);
	if (bSpec)
	{
		Bx(X0, Y0 + H0 - 36, W0, 2, Hx(0xFFD86A, A)); Bx(X0, Y0 + H0 - 34, W0, 34, Hx(0x8E0E26, 0.94f * A));
		if (Sq >= 0.6f && !bTiny) Fl->CTxV(C, N.Group.IsEmpty() ? FString(TEXT("PROMO")) : TEXT("PROMO  GROUP ") + N.Group.ToUpper(), Px(150), Y + (Y0 + H0 - 34) * K, 34 * K, 26 * K, Hx(0xFFD86A, A), EPFAlign::Center, true, W0 * K * Sq);
	}
	// the caption strip
	static const uint32 Strip[8] = { 0xFBF8EE, 0xB5743A, 0xC9CEDA, 0xF6B91C, 0xE6EAF2, 0x2456D6, 0xC4162A, 0x050A1E };
	const bool bLight = Pr == 1 || Pr >= 5; const FLinearColor Ink = bGrey ? (Pr == 7 || bLight ? PFHex(0xD4D8E2, A) : PFHex(0x050A1E, A)) : Pr == 7 ? PFHex(0xFFD23C, A) : bLight ? PFHex(0xFBF8EE, A) : PFHex(0x050A1E, A);
	Bx(X0 - 2, 332, W0 + 4, 54, Hx(0x050A1E, A)); Bx(X0, 334, W0, 50, Hx(Strip[Pr], A)); if (Pr == 4) Bx(X0, 338, W0, 2, Hx(0x050A1E, A));
	if (Sq < 0.6f) return;
	const FString Cap = (P.St.Caption.IsEmpty() ? PFWorld::ShirtName(P.P.Name, FString()) : P.St.Caption).ToUpper();
	if ((AlbumFlags() || bGrey) && Sq > 0.95f) Fl->CFlagPx(C, N.Id, Px(X0 + 8), Y + 344 * K, 45 * K * Sq, 30 * K, A, bGrey); else Fl->CFlag(C, N.Id, Px(X0 + 8), Y + 344 * K, 45 * K * Sq, 30 * K, false, A);   // v0.18 hard pixels
	if (W * Fl->MU < 190.f) Fl->CTxV(C, Cap, Px(X0 + 62), Y + 334 * K, 50 * K, 40 * K, Ink, EPFAlign::Left, false, (W0 - 70) * K * Sq);
	else
	{
		Fl->CTxV(C, Cap, Px(X0 + 62), Y + 336 * K, 32 * K, 33 * K, Ink, EPFAlign::Left, false, (W0 - 70) * K * Sq);
		Fl->CTxV(C, FString::Printf(TEXT("%s"), *N.Name.ToUpper()), Px(X0 + 62), Y + 364 * K, 18 * K, 18 * K, FLinearColor(Ink.R, Ink.G, Ink.B, A * 0.75f), EPFAlign::Left, false, 120 * K * Sq);
		Fl->CTxV(C, FString::Printf(TEXT("No %d"), N.FirstSticker + P.Idx), Px(X0 + W0 - 8), Y + 364 * K, 18 * K, 18 * K, FLinearColor(Ink.R, Ink.G, Ink.B, A * 0.75f), EPFAlign::Right);
		if (bGrey && Sq > 0.95f) { Bx(X0 + 8, Y0 + 8, 128, 42, PFHex(0x050A1E, 0.86f * A)); Fl->CTxV(C, FString::Printf(TEXT("No %d"), N.FirstSticker + P.Idx), Px(X0 + 72), Y + (Y0 + 8) * K, 42 * K, 30 * K, PFHex(0xE8ECF4, A), EPFAlign::Center, true, 120 * K); }   // v0.18: not found yet, his number big
		// his shirt number in a corner of the picture
		Bx(X0 + W0 - 46, Y0 + 8, 38, 34, Hx(0x050A1E, 0.85f * A)); Fl->CTxV(C, FString::FromInt(P.P.Number), Px(X0 + W0 - 27), Y + (Y0 + 8) * K, 34 * K, 28 * K, Wt, EPFAlign::Center);
		// v0.15 (owner): his place and his age on every sticker you own (18 when first packed, a year every 10 matches);
		// in his last year before 35 a red LAST YEAR
		if (Rated == 2 && Sq > 0.6f)
		{
			// v0.16 (owner: "there should be overalls on the face of the cards when you're pulling players, so we know how
			// good they are"): his rating big in the top corner, his place under it, his age under that
			const int32 Ov = Ovr(Person * 8 + Tier); const bool bLast = LastYear(Person);
			const FLinearColor Rc = bSpec ? Hx(0xFFD86A, A) : Pr == 7 ? Hx(0xFFD23C, A) : Tier >= 3 ? Hx(TierCol[Tier], A) : Wt;
			Bx(X0 + 6, Y0 + 6, 96, 128, Hx(0x050A1E, 0.88f * A)); Bx(X0 + 6, Y0 + 6, 96, 4, Rc); Bx(X0 + 6, Y0 + 130, 96, 4, Rc);
			Fl->CTxV(C, FString::FromInt(Ov), Px(X0 + 54), Y + (Y0 + 12) * K, 76 * K, 62 * K, Rc, EPFAlign::Center, true, 90 * K * Sq);
			Fl->CTag(C, int32(P.P.Role), Px(X0 + 34), Y + (Y0 + 90) * K, 30 * K);
			Bx(X0 + 6, Y0 + 140, bLast ? 112 : 96, 30, Hx(bLast ? 0xC01828 : 0x050A1E, 0.85f * A));
			Fl->CTxV(C, bLast ? FString::Printf(TEXT("%d LAST"), AgeOf(Person)) : FString::Printf(TEXT("%d YRS"), AgeOf(Person)), Px(X0 + 12), Y + (Y0 + 140) * K, 30 * K, 22 * K, Wt, EPFAlign::Left, true);
		}
		else if (Best(Person) >= 0 && Sq > 0.95f && !bGrey)
		{
			const int32 Ag = AgeOf(Person); const bool bLast = LastYear(Person);
			Bx(X0 + 8, Y0 + 8, bLast ? 150 : 112, 34, Hx(bLast ? 0xC01828 : 0x050A1E, 0.85f * A));
			Fl->CTag(C, int32(P.P.Role), Px(X0 + 12), Y + (Y0 + 12) * K, 26 * K);
			Fl->CTxV(C, bLast ? FString::Printf(TEXT("%d LAST"), Ag) : FString::Printf(TEXT("%d YRS"), Ag), Px(X0 + 54), Y + (Y0 + 8) * K, 34 * K, 24 * K, Wt, EPFAlign::Left, true);
		}
	}
	if (Rated != 1) return;
	// the price dot: rating and place
	const float D = 92 * K, Dx = Px(150) - W * 0.5f - 8 * K, Dy = Y - 8 * K;
	Fl->DTex(C, COUPE("hex"), Dx, Dy, D, D, Hx(0x050A1E, A)); Fl->DTex(C, COUPE("hex"), Dx + 5 * K, Dy + 5 * K, D - 10 * K, D - 10 * K, Hx(0xF6B91C, A));
	Fl->CTxV(C, FString::FromInt(Ovr(Person * 8 + Tier)), Dx + D * 0.5f, Dy, D, 50 * K, Hx(0x050A1E, A), EPFAlign::Center, true);
	Fl->CTag(C, int32(P.P.Role), Dx + D * 0.5f - 30 * K, Dy + D - 6 * K, 40 * K);
	// v0.15: his age under his place (red in his last year)
	if (Best(Person) >= 0) { const float Ay = Dy + D + 36 * K; Fl->DBox(C, Dx + D * 0.5f - 30 * K, Ay, 60 * K, 34 * K, Hx(LastYear(Person) ? 0xC01828 : 0x050A1E, 0.9f * A)); Fl->CTxV(C, FString::Printf(TEXT("%dY"), AgeOf(Person)), Dx + D * 0.5f, Ay, 34 * K, 28 * K, FLinearColor(1, 1, 1, A), EPFAlign::Center, true); }
}

void UPFNation::DrawFace(UCanvas* C, const FString& Key, float X, float Y, float W, float H, float A)
{
	UPFFlow* Fl = F(); const int32 P = FindPerson(Key); if (!Fl) return;
	Fl->DBox(C, X, Y, W, H, PFHex(0x0B1638, A)); if (P < 0) return;
	UTexture2D* T = Fl->GetTex(People[P].Portrait); if (!T) return;
	// v0.15 (owner: the match HUD's faces had "their heads cut off"): the whole head and the top of the shoulders. The
	// portraits are 280 x 420, the head centred at x 140, eyes at y 165, chin at 277 (Tools/wc98/ui/portraits_px.py)
	const float Tw = T->GetSizeX(), Th = T->GetSizeY(), Sw = Tw, Sh = FMath::Min(Th, Sw * H / W), Top = FMath::Clamp(Th * 0.076f, 0.f, Th - Sh); const FVector2D P0 = Fl->DP(X, Y), P1 = Fl->DP(X + W, Y + H);
	Fl->TexUV(C, T, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, (Tw - Sw) * 0.5f, Top, (Tw + Sw) * 0.5f, Top + Sh, FLinearColor(1, 1, 1, A));
}

void UPFNation::DrawSlot(UCanvas* C, int32 Person, float X, float Y, float W)
{
	UPFFlow* Fl = F(); Load();
	if (!Fl || !People.IsValidIndex(Person)) return;
	const int32 B = Best(Person);
	if (B >= 0) { DrawSticker(C, Person, B, X, Y, W, 1.f, 1.f, 3); return; }
	// v0.18: never found: his card in grey (the WHITE print), until a version of him is pulled; then the best one you own
	if (AlbumGrey()) { GGreyCard = true; DrawSticker(C, Person, 0, X, Y, W); GGreyCard = false; return; }
	const FPerson& P = People[Person]; const float K = W / 300.f, H = W * 4 / 3;
	Fl->DBox(C, X, Y, W, H, PFHex(0xE2DBC6)); const FLinearColor Ln = PFHex(0x8A94B8, 0.8f);
	for (float t = 0; t < W - 4; t += 16 * K + 4) { const float L = FMath::Min(9 * K + 3, W - t); Fl->DBox(C, X + t, Y, L, 2, Ln); Fl->DBox(C, X + t, Y + H - 2, L, 2, Ln); }
	for (float t = 0; t < H - 4; t += 16 * K + 4) { const float L = FMath::Min(9 * K + 3, H - t); Fl->DBox(C, X, Y + t, 2, L, Ln); Fl->DBox(C, X + W - 2, Y + t, 2, L, Ln); }
	Fl->CTxV(C, FString::FromInt(PFWorld::Nations()[P.Nation].FirstSticker + P.Idx), X + W * 0.5f, Y + 110 * K, 100 * K, 84 * K, PFHex(0x2A3C80, 0.8f), EPFAlign::Center, true);
	Fl->CTxV(C, PFWorld::ShirtName(P.P.Name, FString()), X + W * 0.5f, Y + 320 * K, 46 * K, 34 * K, PFHex(0x2A3C80, 0.9f), EPFAlign::Center, false, W * 0.88f);
}

void UPFNation::DrawStats(UCanvas* C, int32 Key, float X, float Y, float W, float Step)
{
	UPFFlow* Fl = F();
	if (Key < 0) return;
	const FPFStats S = StatsOf(Key); const bool bGK = People[Key / 8].P.Role == EPFRole::GK;
	const TPair<const TCHAR*, int32> R[] = { { TEXT("PACE"), S.Pace }, { TEXT("CONTROL"), S.Control }, { TEXT("PASSING"), S.Passing }, { TEXT("SHOOTING"), S.Shooting }, { TEXT("HEADING"), S.Heading }, { TEXT("TACKLING"), S.Tackling }, { bGK ? TEXT("KEEPING") : TEXT("STAMINA"), bGK ? S.Keeping : S.Stamina } };
	for (int32 i = 0; i < 7; ++i)
	{
		const float Yy = Y + i * Step; const int32 V = R[i].Value;
		Fl->CTxV(C, R[i].Key, X, Yy, 32, 27, PFHex(0xA9B0D0));
		Fl->CMeter(C, X + 140, Yy + 5, W - 210, 22, V / 99.f, 0xF6B91C);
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
	const FLinearColor Wt = FLinearColor::White, Gold = PFHex(0xFFD23C), Soft = PFHex(0xA9B0D0);
	switch (Screen)
	{
	case EPFNScreen::Hub:
	{
		Fl->CBg(C, Fl->U2(TEXT("2038"), TEXT("ui2/08_tricolor_boulevard")), Fl->UI2() ? 0.35f : 0.55f);
		Fl->CHead(C, TEXT("MY NATION"), TEXT("YOUR OWN SQUAD"), Purse, Rec);
		static const TCHAR* L[][2] = { { TEXT("INTERNATIONAL CUP"), TEXT("GROUPS, KNOCKOUTS, PRIZE MONEY") }, { TEXT("TEAM"), TEXT("PICK YOUR ELEVEN") }, { TEXT("TACTICS"), TEXT("HOW THEY PLAY, WHAT EACH MAN IS TOLD") }, { TEXT("CARD STORE"), TEXT("PACKS FOR YOUR FRANCS") }, { TEXT("STICKER ALBUM"), TEXT("COLLECT ALL 704") }, { TEXT("NAME & KIT"), TEXT("MAKE IT YOURS") } };
		TArray<FPFMenuItem> I; I.SetNum(6); for (int32 i = 0; i < 6; ++i) { I[i].Label = L[i][0]; I[i].Icon = L[i][1]; }
		Fl->CMenu(C, I, Sel, 110, 170, 640, 110, 26);
		Fl->CWin(C, 860, 170, 1000, 790, TeamName(), true);
		Fl->CTxV(C, FString::Printf(TEXT("OVERALL %d   -   %s   -   ALBUM %d%%"), TeamOvr(), *Formation, FMath::FloorToInt(AlbumShare() * 100)), 1360, 222, 40, 34, Gold, EPFAlign::Center);
		TArray<int32> Top; for (int32 K : XI) if (K >= 0) Top.Add(K);
		Top.Sort([this](int32 A, int32 B) { return Ovr(A) > Ovr(B); });
		for (int32 i = 0; i < FMath::Min(3, Top.Num()); ++i) { static const float Xs[] = { 1220, 930, 1570 }; const float W = i == 0 ? 280 : 220; DrawSticker(C, Top[i] / 8, Top[i] % 8, Xs[i], i == 0 ? 300 : 344, W, 1.f, 1.f, true); }
		TSet<int32> Nt; for (int32 K : Top) Nt.Add(People[K / 8].Nation);
		float Fx = 1360 - Nt.Num() * 41.f; for (int32 k : Nt) { Fl->CFlag(C, N[k].Id, Fx + 5, 730, 72, 48, false); Fx += 82; }
		Fl->CTxV(C, FString::Printf(TEXT("%d NATIONS IN ONE TEAM"), Nt.Num()), 1360, 800, 40, 32, Wt, EPFAlign::Center);
		Fl->CTxV(C, TEXT("Win the International Cup for francs, buy packs, fill the album."), 1360, 856, 40, 30, Soft, EPFAlign::Center);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:MAIN MENU") });
		break;
	}
	case EPFNScreen::Tactics: Fl->TacDraw(C); break;   // v0.19
	case EPFNScreen::Opponent:
	{
		Fl->CBg(C, Fl->U2(TEXT("2026"), TEXT("ui2/13_cobalt_broadcast")), Fl->UI2() ? 0.25f : 0.55f);
		Fl->CHead(C, TEXT("CHOOSE YOUR OPPONENT"), TEXT("FRIENDLY MATCH"), Purse, TEXT("STRONGER NATIONS PAY MORE"));
		Fl->CWin(C, 40, 146, 1350, 848); Fl->CNationGrid(C, Sel, -1, -1, 60, 170, 164, 200, [](int32) { return -1.f; });
		Fl->CTeamCard(C, N[Opponent], FString::Printf(TEXT("WIN %d F"), 400 + 120 * N[Opponent].Tier), 1420, 146, 440, 848, true, false, true);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:PLAY"), TEXT("X:RANDOM"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Team:
	{
		// v0.14 (the owner's pick of 15 mock-ups, "02 behind the goal"): the pitch from behind our goal, in a pixel stadium
		// painted in the kit nation's colours, its main stand holding up the flag (PFSquad3D); the stickers stand on it
		// v0.16 (owner: "make the stadium look and feel alive ... dramatic lighting ... volumetric"): the living stadium -
		// the fans move, the floodlights' shafts breathe in the haze - and the chemistry lines glowing on the grass
		const FPFClub* Kn = PFWorld::FindNation(KitNation);
		if (Fl->OX > 2.f || Fl->OY > 2.f) Fl->CBg(C, TEXT("2068"), 0.72f);   // v0.19.3: a wider screen has the wallpaper beside the stadium, not black bars
		// v0.18 the eruption's camera: a punch in on the boom (5% at the most, about the formation's middle) and a shake that
		// dies away, the stadium and the stickers only (the panels stay still). Zoomed a touch more than it shakes, so an edge
		// never shows
		const float OX0 = Fl->OX, OY0 = Fl->OY, MU0 = Fl->MU;
		const float Ea = PFSquad3D::EruptAge(), Ek = PFSquad3D::EruptK();
		if (Ea >= 0.f && Ek > 0.f)
		{
			const float Punch = FMath::Sin(FMath::Min(Ea / 0.1f, 1.f) * HALF_PI) * FMath::Exp(-FMath::Max(0.f, Ea - 0.1f) * 2.4f);
			const float Sh = 10.f * Ek * FMath::Exp(-Ea * 4.5f), Sx = Sh * FMath::Sin(Ea * 63.f), Sy = Sh * 0.7f * FMath::Sin(Ea * 47.f + 1.3f);
			const float Zm = 1.f + 0.05f * Ek * Punch + FMath::Max(FMath::Abs(Sx) / 680.f, FMath::Abs(Sy) / 470.f);
			Fl->MU = MU0 * Zm; Fl->OX = OX0 + 1234.f * (MU0 - Fl->MU) + Sx * MU0; Fl->OY = OY0 + 600.f * (MU0 - Fl->MU) + Sy * MU0;
		}
		if (Kn) Fl->DTex(C, PFSquad3D::Live(Fl, *Kn), 0, 0, 1920, 1080);
		else Fl->CBg(C, TEXT("2038"), 0.55f);
		PFSquad3D::DrawLight(C, Fl, false);
		PFSquad3D::DrawErupt(C, Fl, 0);
		auto Surname = [this](int32 Key) { FString S = People[Key / 8].P.Name, L, R; if (S.Split(TEXT(". "), &L, &R)) S = R; return PFWorld::FitName(S.ToUpper(), 16); };
		const float Tn = Fl->Time;
		// the eleven, or as they would be if the sticker in the hand went down where it points: the chemistry shows live
		int32 Ex[11]; FMemory::Memcpy(Ex, XI, sizeof(XI)); bool bPreview = false;
		{
			const int32 To = RackHeld >= 0 || bHeldMouse ? HoverSlot() : Sel;
			if (RackHeld >= 0 && RackHeldKey >= 0 && To >= 0)
			{
				int32 Was = -1; for (int32 i = 0; i < 11; ++i) if (Ex[i] >= 0 && Ex[i] / 8 == RackHeldKey / 8) Was = i;
				if (Was >= 0 && Was != To) Ex[Was] = Ex[To];
				Ex[To] = RackHeldKey; bPreview = true;
			}
			else if (Held >= 0 && To >= 0 && To != Held) { Swap(Ex[Held], Ex[To]); bPreview = true; }
		}
		int32 Ch[11]; const int32 TeamChem = Chem(Ex, Ch);
		const TArray<FVector2D> Sl = PFWorld::FormationSlots(Formation);
		FVector Gp[11]; for (int32 i = 0; i < 11; ++i) Gp[i] = SlotGround(i);   // v0.18: where each sticker stands
		auto Wa = [](const FLinearColor& K, float A) { return FLinearColor(K.R, K.G, K.B, A); };
		// soft shadows on the grass: one from each far corner's floodlights, falling toward us either side, and a dark
		// patch under his feet; in perspective, fading away from the sticker
		for (int32 i = 0; i < 11 && Sl.Num() == 11; ++i)
		{
			if (XI[i] < 0 || i == Held) continue;
			const FVector F = Gp[i]; const float Hm = PFSquad3D::StickerHeight(), Hw = Hm * 0.34f;
			const FLinearColor Sh(0.01f, 0.03f, 0.02f, 0.3f), Sh0(0.01f, 0.03f, 0.02f, 0.f);
			for (int32 s = -1; s <= 1; s += 2)
			{
				const FVector Dir = FVector(-1.f, 0.72f * s, 0.f).GetSafeNormal() * Hm * 0.8f;
				const FVector P[4] = { F + FVector(0, -Hw, 0), F + FVector(0, Hw, 0), F + Dir + FVector(0, Hw * 0.7f, 0), F + Dir + FVector(0, -Hw * 0.7f, 0) };
				const FLinearColor K[4] = { Sh, Sh, Sh0, Sh0 };
				PFSquad3D::GroundPoly(C, Fl, MakeArrayView(P), MakeArrayView(K), false);
			}
			FVector Q[18]; FLinearColor Kq[18]; Q[0] = F; Kq[0] = FLinearColor(0.01f, 0.03f, 0.02f, 0.45f);
			for (int32 k = 0; k < 17; ++k) { const float An = k / 16.f * 2.f * PI; Q[k + 1] = F + FVector(FMath::Cos(An) * 2.2f, FMath::Sin(An) * Hw * 1.1f, 0); Kq[k + 1] = FLinearColor(0.01f, 0.03f, 0.02f, 0.f); }
			PFSquad3D::GroundPoly(C, Fl, MakeArrayView(Q), MakeArrayView(Kq), false);
		}
		// the chemistry links on the grass (owner: "3D chemistry lines that have VFX ... red, yellow and green"), drawn
		// through the stadium's camera: a soft glow, a bright core, energy running from man to man, sparkles; the
		// stickers stand on them. Under each man a pool of his own chemistry's colour.
		static const FLinearColor LinkC[4] = { FLinearColor(0.45f, 0.48f, 0.55f), FLinearColor(1.f, 0.16f, 0.1f), FLinearColor(1.f, 0.76f, 0.08f), FLinearColor(0.25f, 1.f, 0.5f) };   // empty, red, yellow, green (display colours)
		static const FLinearColor ManC[4] = { FLinearColor(1.f, 0.2f, 0.12f), FLinearColor(1.f, 0.6f, 0.08f), FLinearColor(0.75f, 1.f, 0.2f), FLinearColor(0.25f, 1.f, 0.5f) };
		auto Hot = [](const FLinearColor& K) { return FLinearColor(0.3f + K.R * 0.7f, 0.3f + K.G * 0.7f, 0.3f + K.B * 0.7f, 1.f); };   // the white-hot middle, still its colour
		const TArray<FIntPoint>& Links = ChemLinks(Formation);
		// first a dark bed under every link, so a glow reads on the bright grass (green on green above all)
		for (int32 k = 0; k < Links.Num() && Sl.Num() == 11; ++k)
			PFSquad3D::GroundRibbon(C, Fl, Gp[Links[k].X], Gp[Links[k].Y], 3.2f, FLinearColor(0.f, 0.05f, 0.03f, 0.6f), FLinearColor(0.f, 0.05f, 0.03f, 0.f), false);
		for (int32 i = 0; i < 11 && Sl.Num() == 11; ++i)
		{
			if (Ex[i] < 0) continue;
			const FVector F = Gp[i]; const FLinearColor K = ManC[FMath::Clamp(Ch[i], 0, 3)]; const float Br = 0.75f + 0.25f * FMath::Sin(Tn * 2.4f + i);
			FVector Q[18]; FLinearColor Kq[18]; Q[0] = F; Kq[0] = Wa(K, 0.55f * Br);
			for (int32 k = 0; k < 17; ++k) { const float An = k / 16.f * 2.f * PI; Q[k + 1] = F + FVector(FMath::Cos(An) * 3.4f, FMath::Sin(An) * 4.2f, 0); Kq[k + 1] = Wa(K, 0.f); }
			PFSquad3D::GroundPoly(C, Fl, MakeArrayView(Q), MakeArrayView(Kq), true);
		}
		for (int32 k = 0; k < Links.Num() && Sl.Num() == 11; ++k)
		{
			const FIntPoint Lk = Links[k]; const int32 Lc = LinkCol(Ex[Lk.X], Ex[Lk.Y]); const FLinearColor Cc = LinkC[Lc + 1], Hc = Hot(Cc);
			const FVector A = Gp[Lk.X], B = Gp[Lk.Y]; const float Len = FVector::Dist2D(A, B);
			const float Br = Lc < 0 ? 0.3f : 0.85f + 0.15f * FMath::Sin(Tn * 3.f + k * 1.3f);
			PFSquad3D::GroundRibbon(C, Fl, A, B, 3.6f, Wa(Cc, 0.22f * Br), Wa(Cc, 0.f), true);    // the wide glow
			PFSquad3D::GroundRibbon(C, Fl, A, B, 1.3f, Wa(Cc, 0.5f * Br), Wa(Cc, 0.f), true);     // the inner glow
			PFSquad3D::GroundRibbon(C, Fl, A, B, 0.5f, Wa(Hc, 0.95f * Br), Wa(Cc, 0.45f * Br), true);    // the core
			if (Lc < 0 || Len < 1.f) continue;
			// energy: comets running along the link, more and quicker the better it is, each way in turn
			const int32 Np = Lc + 1; const float Speed = 9.f + 5.f * Lc;
			for (int32 p = 0; p < Np; ++p)
			{
				float U = FMath::Frac(Tn * Speed / Len + p / float(Np) + k * 0.37f); const bool bBack = (p + k) & 1; if (bBack) U = 1.f - U;
				const float Tail = FMath::Min(4.5f, Len * 0.35f) / Len, U0 = FMath::Clamp(bBack ? U + Tail : U - Tail, 0.f, 1.f);
				const FVector H = A + (B - A) * U, Tl = A + (B - A) * U0, Nn = FVector(-(B - A).Y, (B - A).X, 0).GetSafeNormal();
				const FVector P[4] = { Tl + Nn * 0.25f, H + Nn * 0.55f, H - Nn * 0.55f, Tl - Nn * 0.25f };
				const FLinearColor K[4] = { Wa(Cc, 0.f), Wa(Hc, 1.f), Wa(Hc, 1.f), Wa(Cc, 0.f) };
				PFSquad3D::GroundPoly(C, Fl, MakeArrayView(P), MakeArrayView(K), true);
				FVector Hd[9]; FLinearColor Kh[9]; Hd[0] = H; Kh[0] = Wa(Hc, 0.6f);
				for (int32 q = 0; q < 8; ++q) { const float An = q / 7.f * 2.f * PI; Hd[q + 1] = H + FVector(FMath::Cos(An) * 1.0f, FMath::Sin(An) * 1.0f, 0); Kh[q + 1] = Wa(Cc, 0.f); }
				PFSquad3D::GroundPoly(C, Fl, MakeArrayView(Hd), MakeArrayView(Kh), true);
			}
			// sparkles: a twinkle somewhere along it every so often, a four-point star in stadium pixels
			for (int32 s = 0; s < 2; ++s)
			{
				const float Per = 0.7f + 0.2f * s, Ph = Tn / Per + k * 0.61f + s * 0.5f; const int32 Cyc = FMath::FloorToInt(Ph); const float Age = Ph - Cyc;
				const uint32 Hh = uint32(Cyc * 7919 + k * 104729 + s * 31) * 2654435761u; const float U = ((Hh >> 8) & 1023) / 1023.f;
				FVector2D Sp; float Dd; if (!PFSquad3D::Project(A + (B - A) * U, Sp, Dd)) continue;
				const float Ak = FMath::Sin(Age * PI) * (0.4f + 0.3f * Lc);
				const float Sx = FMath::RoundToFloat(Sp.X * 0.5f) * 2.f, Sy = FMath::RoundToFloat(Sp.Y * 0.5f) * 2.f;
				auto Px2 = [&](float Dx, float Dy, float M) { const FVector2D P0 = Fl->DP(Sx + Dx, Sy + Dy), P1 = Fl->DP(Sx + Dx + 2, Sy + Dy + 2); FCanvasTileItem It(P0, GWhiteTexture, P1 - P0, PFSquad3D::Glow(Hc, Ak * M)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It); };
				Px2(0, 0, 1.f); Px2(2, 0, 0.6f); Px2(-2, 0, 0.6f); Px2(0, 2, 0.6f); Px2(0, -2, 0.6f); if (Age > 0.3f && Age < 0.7f) { Px2(4, 0, 0.3f); Px2(-4, 0, 0.3f); Px2(0, 4, 0.3f); Px2(0, -4, 0.3f); }
			}
		}
		// far to near, so the near ones stand in front
		int32 Ord[11]; float Dp[11];
		for (int32 i = 0; i < 11; ++i) { float X, Yb, Wc; Ord[i] = i; if (!Slot3D(i, X, Yb, Wc, Dp[i])) Dp[i] = 0.f; }
		Algo::Sort(Ord, [&Dp](int32 A, int32 B) { return Dp[A] > Dp[B]; });
		struct FPlate { float X, Yb, Wc; int32 Slot; }; TArray<FPlate, TInlineAllocator<11>> Plates;
		for (int32 i : Ord)
		{
			float X, Yb, Wc, D; if (!Slot3D(i, X, Yb, Wc, D)) continue;
			const float Hc = Wc * 4.f / 3.f, Y = Yb - Hc;
			Fl->Hot(X - Wc * 0.5f, Y, Wc, Hc, &Sel, i);
			if (i == Held || XI[i] < 0)
			{
				// an empty place (or the one whose sticker is in the hand): a dashed gold outline
				const FLinearColor Gd = PFHex(0xF6B91C, 0.9f);
				for (float t = 0.f; t < Wc; t += 12.f) { Fl->DBox(C, X - Wc * 0.5f + t, Y, 6, 3, Gd); Fl->DBox(C, X - Wc * 0.5f + t, Yb - 3, 6, 3, Gd); }
				for (float t = 0.f; t < Hc; t += 12.f) { Fl->DBox(C, X - Wc * 0.5f, Y + t, 3, 6, Gd); Fl->DBox(C, X + Wc * 0.5f - 3, Y + t, 3, 6, Gd); }
				if (i == Sel && Held >= 0 && i != Held) Fl->DBox(C, X - Wc * 0.5f - 6, Y - 6, Wc + 12, Hc + 12, PFHex(0x3CD25A, 0.5f));
				continue;
			}
			if (i == Sel && Held < 0) Fl->DBox(C, X - Wc * 0.5f - 6, Y - 6, Wc + 12, Hc + 12, PFHex(0xF6B91C, 0.75f + 0.25f * FMath::Sin(Fl->Time * 7.f)));
			if (i == Sel && Held >= 0) Fl->DBox(C, X - Wc * 0.5f - 6, Y - 6, Wc + 12, Hc + 12, PFHex(0x3CD25A, 0.85f));   // where it would go
			if (XI[i] >= 0)
			{
				DrawSticker(C, XI[i] / 8, XI[i] % 8, X - Wc * 0.5f, Y, Wc, 1.f, 1.f, true);
				Plates.Add({ X, Yb, Wc, i });
			}
		}
		// v0.16: a chemistry diamond, two design units a pixel (lit: his chemistry's colour with a bright middle)
		auto Diamond = [&](float Cx, float Cy, bool bLit, const FLinearColor& K)
		{
			static const int32 Wr[5] = { 2, 6, 10, 6, 2 };
			const FLinearColor Ed = bLit ? PFKitCol(FLinearColor(K.R * 0.55f, K.G * 0.55f, K.B * 0.55f)) : PFHex(0x5A6490), In = bLit ? PFKitCol(K) : PFHex(0x1A2040);
			for (int32 r = 0; r < 5; ++r) Fl->DBox(C, Cx - Wr[r] * 0.5f, Cy - 5 + r * 2, Wr[r], 2, Ed);
			for (int32 r = 1; r < 4; ++r) Fl->DBox(C, Cx - (Wr[r] - 4) * 0.5f, Cy - 5 + r * 2, FMath::Max(2, Wr[r] - 4), 2, In);
			if (bLit) Fl->DBox(C, Cx - 1, Cy - 3, 2, 2, FLinearColor(1, 1, 1, 0.85f));
		};
		for (const FPlate& Pl : Plates)   // the names over everything, so a nearer sticker never hides one
		{
			// his name, and his chemistry in three diamonds beside it
			const FString Nm = Surname(XI[Pl.Slot]); float Tw = 0.f; const float Pw = PlateW(Nm, &Tw), X0 = Pl.X - Pw * 0.5f, Py = Pl.Yb + 4.f;
			Fl->DBox(C, X0, Py, Pw, 28, PFHex(0x0A0E28, 0.82f)); Fl->CTxV(C, Nm, X0 + Tw * 0.5f, Py, 28, 20, FLinearColor::White, EPFAlign::Center, false, Nm.Len() > 12 ? Tw - 10.f : 210.f);
			const int32 Cm = FMath::Clamp(Ch[Pl.Slot], 0, 3);
			for (int32 d = 0; d < 3; ++d) Diamond(X0 + Tw + 4 + d * 12.f, Py + 14, d < Cm, ManC[Cm]);
		}
		// the haze and the dust in front of the stickers, the camera flashes in the stands
		PFSquad3D::DrawLight(C, Fl, true);
		PFSquad3D::DrawFlashes(C, Fl);
		PFSquad3D::DrawErupt(C, Fl, 1);
		Fl->OX = OX0; Fl->OY = OY0; Fl->MU = MU0;
		if (Ea >= 0.f && Ek > 0.f)
		{
			// the gain, big under the chemistry meter (over the far stand, clear of the forwards): it slams in and settles
			const float Sc = 1.f + 0.45f * FMath::Exp(-Ea * 11.f), Al = FMath::Clamp(Ek * 2.f, 0.f, 1.f);
			const FString Tx = FString::Printf(TEXT("+%d CHEMISTRY"), PFSquad3D::EruptGain());
			Fl->CTxV(C, Tx, 1700.f + 4.f, 184.f + 5.f, 70.f, 48.f * Sc, PFHex(0x0A0E28, 0.85f * Al), EPFAlign::Center, true);
			Fl->CTxV(C, Tx, 1700.f, 184.f, 70.f, 48.f * Sc, FMath::Frac(Ea * 4.f) < 0.5f || Ea > 1.f ? PFHex(0xFFD86A, Al) : PFHex(0xFFFFFF, Al), EPFAlign::Center, true);
		}
		Fl->CHead(C, TEXT("TEAM MANAGEMENT"), Held >= 0 || RackHeld >= 0 ? TEXT("DROP HIM ON A PLACE") : TEXT("PICK UP A STICKER, DROP IT ON A PLACE"), Formation, FString::Printf(TEXT("OVERALL %d   CHEMISTRY %d/33"), TeamOvr(), TeamChem));
		{
			// the team's chemistry: 33 points in eleven bars of three, red to yellow to green; while a sticker is in the hand,
			// what it would be with him put down there
			const float Mx = 1574, My = 112, Mw = 330, Mh = 62;
			Fl->DBox(C, Mx, My, Mw, Mh, PFHex(0x0A0E28, 0.86f)); Fl->DBox(C, Mx, My, Mw, 3, PFHex(TeamChem >= 22 ? 0x3CE65A : TeamChem >= 11 ? 0xF6B91C : 0xE0402E, 0.9f));
			Fl->CTxV(C, TEXT("TEAM CHEMISTRY"), Mx + 14, My + 6, 24, 18, PFHex(0xA9B0D0));
			const float Up = FMath::Clamp(1.f - (Tn - ChemUpT) / 1.2f, 0.f, 1.f);
			Fl->CTxV(C, FString::Printf(TEXT("%d/33"), TeamChem), Mx + Mw - 14, My + 2, 30, 28 + 6 * Up, Up > 0.f ? PFHex(0x8CFF9C) : FLinearColor::White, EPFAlign::Right, true);
			if (bPreview && ChemShown >= 0 && TeamChem != ChemShown) Fl->CTxV(C, FString::Printf(TEXT("%+d"), TeamChem - ChemShown), Mx + 200, My + 4, 26, 22, PFHex(TeamChem > ChemShown ? 0x5CF07A : 0xFF5A4A), EPFAlign::Center, true);
			for (int32 s = 0; s < 11; ++s)
			{
				const float Bx = Mx + 14 + s * 28.f, By = My + 38, F = FMath::Clamp((TeamChem - s * 3) / 3.f, 0.f, 1.f);
				Fl->DBox(C, Bx, By, 24, 14, PFHex(0x1A2040));
				if (F > 0.f) Fl->DBox(C, Bx, By, 24 * F, 14, PFHex(s < 4 ? 0xE0402E : s < 8 ? 0xF6B91C : 0x3CE65A));
			}
		}
		// the rack: his place's other stickers from your collection, to drag on
		if (RackHeld < 0 && (RackFor != Sel || RackForm != Formation)) {   // frozen while one is dragged
			 Candidates(Sel); Rack = Cand; Rack.Remove(XI[Sel]); if (Rack.Num() > 10) Rack.SetNum(10); RackFor = Sel; RackForm = Formation; }
		// v0.15 (owner: "you can't even see the right back. the player tab is too big on the right side"): the player and the
		// rack share one narrow column on the left; the whole pitch is right of it
		const int32 Show = RackHeld >= 0 ? RackHeldKey : Held >= 0 ? XI[Held] : XI[Sel];
		Fl->CWin(C, 14, 128, 530, 548, TEXT("PLAYER"), true);
		if (Show >= 0)
		{
			const int32 Pn = Show / 8; const FPerson& Pp = People[Pn];
			DrawSticker(C, Pn, Show % 8, 34, 178, 150, 1.f, 1.f, 3);
			static const TCHAR* RoleName[4] = { TEXT("GOALKEEPER"), TEXT("DEFENDER"), TEXT("MIDFIELDER"), TEXT("FORWARD") };
			Fl->CTxV(C, Surname(Show), 200, 178, 40, 30, FLinearColor::White, EPFAlign::Left, true, 330);
			Fl->CTxV(C, PFWorld::Nations()[Pp.Nation].Name.ToUpper(), 200, 214, 30, 22, PFHex(0xA9B0D0), EPFAlign::Left, false, 330);
			Fl->CTag(C, int32(Pp.P.Role), 200, 254, 30); Fl->CTxV(C, RoleName[FMath::Clamp(int32(Pp.P.Role), 0, 3)], 250, 250, 36, 24, FLinearColor::White, EPFAlign::Left, false, 280);
			Fl->CTxV(C, FString::Printf(TEXT("AGE %d"), AgeOf(Pn)), 200, 292, 36, 28, LastYear(Pn) ? PFHex(0xFF5A5A) : FLinearColor::White, EPFAlign::Left, true);
			{
				// v0.16: his chemistry where he stands (or would stand), and what it gives him in a match
				int32 At = -1; for (int32 i = 0; i < 11; ++i) if (Ex[i] == Show) At = i;
				if (At >= 0)
				{
					// after his age on the same line: CHEM, three diamonds, "+6 IN MATCHES" (each stat), measured to fit the panel
					const int32 Cm = FMath::Clamp(Ch[At], 0, 3);
					float Cx = 200.f + Fl->CMeasure(FString::Printf(TEXT("AGE %d"), AgeOf(Pn)), 28, true) + 22.f;
					Fl->CTxV(C, TEXT("CHEM"), Cx, 292, 36, 20, PFHex(0xA9B0D0)); Cx += Fl->CMeasure(TEXT("CHEM"), 20, false) + 10.f;
					for (int32 d = 0; d < 3; ++d) Diamond(Cx + 5.f + d * 14.f, 310, d < Cm, ManC[Cm]);
					Cx += 48.f;
					Fl->CTxV(C, Cm > 0 ? FString::Printf(TEXT("+%d IN MATCHES"), Cm * int32(ChemStat)) : FString(TEXT("NO BOOST")), Cx, 292, 36, 20, Cm > 0 ? PFHex(0x5CF07A) : PFHex(0xA9B0D0), EPFAlign::Left, false, FMath::Max(40.f, 512.f - Cx));
				}
			}
			if (LastYear(Pn)) Fl->CTxV(C, TEXT("LAST YEAR - RETIRES AT 35"), 200, 324, 28, 20, PFHex(0xFF5A5A), EPFAlign::Left, false, 330);
			Fl->CTxV(C, FString::Printf(TEXT("%s  -  OVERALL %d"), TierNames[Show % 8], Ovr(Show)), 200, 350, 32, 24, Gold, EPFAlign::Left, false, 330);
			if (PF::Ship(TEXT("fit32"))) DrawStats(C, Show, 40, 388, 472, 35.f); else DrawStats(C, Show, 36, 392, 486);
		}
		Fl->CWin(C, 14, 690, 530, 304, TEXT("SWAP IN"), true); RackBox.Reset();
		if (!Rack.Num()) Fl->CTxV(C, TEXT("NO OTHER STICKERS FOR THIS PLACE"), 279, 830, 40, 22, PFHex(0xA9B0D0), EPFAlign::Center, false, 480);
		for (int32 k = 0; k < Rack.Num(); ++k)
		{
			const float Rw = 86, Rx = 34 + (k % 5) * 98, Ry = 738 + (k / 5) * 124;
			RackBox.Add(FBox2D(FVector2D(Rx, Ry), FVector2D(Rx + Rw, Ry + Rw * 4 / 3)));
			Fl->Hot(Rx, Ry, Rw, Rw * 4 / 3, &RackSel, k, 0);
			if (k == RackHeld) { Fl->DBox(C, Rx, Ry, Rw, Rw * 4 / 3, PFHex(0x050A1E, 0.6f)); continue; }
			if (k == RackSel && Fl->MouseShow > 0.f) Fl->DBox(C, Rx - 4, Ry - 4, Rw + 8, Rw * 4 / 3 + 8, PFHex(0x3CD25A, 0.8f));
			DrawSticker(C, Rack[k] / 8, Rack[k] % 8, Rx, Ry, Rw, 1.f, 1.f, true);
		}
		// the sticker in the hand: over the place it would go (pad), or under the pointer (mouse)
		const int32 InHand = RackHeld >= 0 ? RackHeldKey : Held >= 0 ? XI[Held] : -1;
		if (InHand >= 0)
		{
			float Hx = Fl->MouseU.X, Hy = Fl->MouseU.Y; const float Hw = 150;
			if (RackHeld < 0 && !bHeldMouse) { float X, Yb, Wc, D; if (Slot3D(Sel, X, Yb, Wc, D)) { Hx = X; Hy = Yb - Wc * 4.f / 3.f - 40.f + 6.f * FMath::Sin(Fl->Time * 5.f) + Hw * 4.f / 6.f; } }
			Fl->DBox(C, Hx - Hw * 0.5f + 14, Hy - Hw * 2.f / 3.f + 18, Hw, Hw * 4 / 3, PFHex(0x000000, 0.4f));
			Fl->DBox(C, Hx - Hw * 0.5f - 5, Hy - Hw * 2.f / 3.f - 5, Hw + 10, Hw * 4 / 3 + 10, PFHex(0xF6B91C));
			DrawSticker(C, InHand / 8, InHand % 8, Hx - Hw * 0.5f, Hy - Hw * 2.f / 3.f, Hw, 1.f, 1.f, true);
		}
		Fl->CHints(C, { TEXT("A:PICK UP / DROP"), TEXT("X:CHANGE PLAYER"), Undo26.Num() == 11 && Undo26Form == Formation ? TEXT("Y:UNDO") : TEXT("Y:BEST TEAM"), TEXT("LB:FORMATION"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Pick:
	{
		Fl->CBg(C, TEXT("album"));
		Fl->CHead(C, TEXT("CHOOSE A STICKER"), TEXT("WHO PLAYS HERE"), FString::Printf(TEXT("%d"), Cand.Num()), TEXT("FOR THIS POSITION"));
		const int32 Row = Sel / 5; Scroll = FMath::Clamp(Scroll, FMath::Max(0, Row - 1), Row);
		for (int32 i = 0; i < 10; ++i)
		{
			const int32 k = Scroll * 5 + i; if (!Cand.IsValidIndex(k)) break;
			const float X = 90 + (i % 5) * 228, Y = 140 + (i / 5) * 428, Ws = 200; Fl->Hot(X, Y, Ws, Ws * 4 / 3, &Sel, k);
			if (k == Sel) Fl->DBox(C, X - 9, Y - 9, Ws + 18, Ws * 4 / 3 + 18, PFHex(0x1F3FB8));
			DrawSticker(C, Cand[k] / 8, Cand[k] % 8, X, Y, Ws, 1.f, 1.f, true);
			Fl->CTxV(C, FString::Printf(TEXT("%+d"), Ovr(Cand[k]) - Ovr(XI[PickSlot])), X + Ws * 0.5f, Y + 300, 40, 38, Ovr(Cand[k]) >= Ovr(XI[PickSlot]) ? PFHex(0x1E8A3C) : PFHex(0xC01828), EPFAlign::Center, true);
		}
		Fl->CWin(C, 1270, 146, 590, 846, TEXT("PLAYER"), true);
		if (Cand.IsValidIndex(Sel)) { DrawSticker(C, Cand[Sel] / 8, Cand[Sel] % 8, 1397, 196, 336); DrawStats(C, Cand[Sel], 1305, 680, 520); }
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:PUT HIM IN"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Packs:
	case EPFNScreen::Store: StoreDraw(C); break;
	case EPFNScreen::Open:
	{
		Fl->CBg(C, TEXT("2068"), 0.62f);
		const int32 Ti = Shown < 5 && FlipT >= 0.f ? OpenCards[Shown] % 8 : Shown > 0 ? OpenCards[FMath::Min(Shown, 5) - 1] % 8 : 0;
		if (StoreFxOn() && OpenT < OpenLen()) { OpenDrawPack(C); Fl->CHead(C, PackTitle(PickSlot), TEXT("OPENING THE PACK"), Purse); break; }   // v0.19.5 the new opening (PFStore19.cpp)
		OpenDrawFx(C, false);
		if (OpenT < 1.2f)
		{
			const float P = OpenT / 1.2f, Sh = P * P * 16.f, W = 420 + 60 * P, H = W * 600 / 420.f;
			{ const FLinearColor Tn = PackTint(PickSlot); Fl->DTex(C, PackArt(PickSlot), 960 - W * 0.5f + FMath::Sin(OpenT * 70.f) * Sh, 520 - H * 0.5f, W, H, FLinearColor(Tn.R, Tn.G, Tn.B, P > 0.9f ? (1 - P) * 10.f : 1.f)); }
			Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, FMath::Clamp((P - 0.8f) * 5.f, 0.f, 1.f)));
			break;
		}
		if (FlipT >= 0.f && Ti >= 4) Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(TierCol[Ti], 0.35f * FMath::Sin(FMath::Clamp(FlipT * 2.f, 0.f, 1.f) * PI)));
		for (int32 i = 0; i < 5; ++i)
		{
			const bool bUp = i < Shown, bNow = i == Shown && FlipT >= 0.f; const float Go = OpenFly(i); if (Go <= 0.f) continue;
			const float W = 320, X = FMath::RoundToFloat(FMath::Lerp(800.f, 66.f + i * 366, Go)), Y = FMath::RoundToFloat(FMath::Lerp(307.f, 280.f, Go) - 60.f * FMath::Sin(Go * PI)) + (bNow ? -20 * FMath::Sin(FlipT * 2 * PI) : 0);
			const float Sq = bNow ? FMath::Max(0.03f, FMath::Abs(FMath::Cos(FlipT * 2.f * PI))) : 1.f;
			if (bUp || (bNow && FlipT >= 0.25f)) DrawSticker(C, OpenCards[i] / 8, OpenCards[i] % 8, X, Y, W, 1.f, Sq, 2);
			else Fl->DTex(C, COUPE("dos"), X + W * 0.5f * (1 - Sq), Y, W * Sq, W * 4 / 3);
			if (bUp) Fl->CPx(C, OpenSpecial[i] ? (OpenNew[i] ? TEXT("NEW PROMO!") : TEXT("PROMO")) : OpenNew[i] ? TEXT("NEW!") : TEXT("DOUBLE"), X + W * 0.5f, Y - 54, 2.f, EPFAlign::Center, !OpenNew[i]);
			if (bUp) Fl->CRibbon(C, TierNames[OpenCards[i] % 8], OpenCards[i] % 8 == 6 ? 1 : OpenCards[i] % 8 == 5 ? 2 : OpenCards[i] % 8 == 3 || OpenCards[i] % 8 == 7 ? 0 : 3, X + W * 0.5f, Y + 446, 216, 1.f, PF::Ship(TEXT("name32")) ? 1.22f : 1.5f);
		}
		OpenDrawFx(C, true); if (StoreFxOn()) OpenDrawBurst(C);
		else Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, FMath::Clamp(1.f - (OpenT - 1.2f) * 3.f, 0.f, 1.f)));
		Fl->CHead(C, PackTitle(PickSlot), TEXT("OPENING THE PACK"), Purse);
		if (PF::Ship(TEXT("packs26")))
		{
			if (Shown >= 5)
			{
				Fl->CWin(C, 360, 812, 1200, 130, FString(), true);
				Fl->CTxV(C, FString::Printf(TEXT("%d NEW"), New26), 510, 850, 56, 46, New26 ? PFHex(0x5CF07A) : Soft, EPFAlign::Center, true, 220);
				auto Surname = [this](int32 Key) { FString Nm = People[Key / 8].P.Name, Lf, Rt; if (Nm.Split(TEXT(". "), &Lf, &Rt)) Nm = Rt; return PFWorld::FitName(Nm.ToUpper(), 16); };
				if (Best26 >= 0) Fl->CTxV(C, FString::Printf(TEXT("BEST: %s %d"), *Surname(Best26), Ovr(Best26)), 890, 850, 56, 38, Gold, EPFAlign::Center, true, 520);
				Fl->CTxV(C, Gain26 > 0 ? FString::Printf(TEXT("+%d FOR YOUR TEAM"), Gain26) : FString(TEXT("TEAM UNCHANGED")), 1345, 850, 56, 30, Gain26 > 0 ? PFHex(0x5CF07A) : Soft, EPFAlign::Center, true, 320);
			}
			TArray<FString> Hn; if (Shown < 5) { Hn.Add(TEXT("A:TURN THE NEXT STICKER")); Hn.Add(TEXT("Y:TURN THEM ALL")); }
			else { Hn.Add(TEXT("A:STICK THEM IN THE ALBUM")); if (Francs >= PackPrice[PickSlot] && (PickSlot != PackPromoIdx || PromoLeft() > 0)) Hn.Add(FString::Printf(TEXT("X:ANOTHER ONE FOR %d F"), PackPrice[PickSlot])); }
			Fl->CHints(C, Hn); break;
		}
		Fl->CHints(C, { Shown < 5 ? TEXT("A:TURN THE NEXT STICKER") : TEXT("A:STICK THEM IN THE ALBUM") });
		break;
	}
	case EPFNScreen::Album:
		Fl->CBg(C, TEXT("2068"), 0.6f);
		Fl->CHead(C, TEXT("STICKER ALBUM"), TEXT("COLLECT THEM ALL"), FString::Printf(TEXT("%d%%"), FMath::FloorToInt(AlbumShare() * 100)), TEXT("704 PLAYERS"));
		Fl->CWin(C, 100, 130, 1720, 872); Fl->CNationGrid(C, Sel, -1, -1, 120, 146, 210, 201, [this](int32 i) { int32 Nn = 0; for (int32 k = 0; k < 22; ++k) Nn += Best(i * 22 + k) >= 0; return Nn / 22.f; });
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:OPEN THE PAGE"), TEXT("B:BACK") });
		break;
	case EPFNScreen::Page:
	{
		const FPFClub& Nt = N[PageNation];
		Fl->CBg(C, TEXT("album"));
		int32 Nn = 0; for (int32 k = 0; k < 22; ++k) Nn += Best(PageNation * 22 + k) >= 0;
		Fl->CHead(C, Nt.Name, FString::Printf(TEXT("GROUP %s"), *Nt.Group), FString::Printf(TEXT("%d / 22"), Nn), FString::Printf(TEXT("STICKERS %d - %d"), Nt.FirstSticker, Nt.FirstSticker + 21));
		for (int32 i = 0; i < 22; ++i)
		{
			const float W = 198, X = 84 + (i % 8) * 221, Y = 134 + (i / 8) * 290; Fl->Hot(X, Y, W, W * 4 / 3, &Sel, i);
			if (i == Sel) Fl->DBox(C, X - 8, Y - 8, W + 16, W * 4 / 3 + 16, PFHex(0x1F3FB8));
			DrawSlot(C, PageNation * 22 + i, X, Y, W);
		}
		if (PF::Ship(TEXT("fit32"))) { Fl->DBox(C, 1424, 716, 400, 284, PFHex(0x0E1B4A)); Fl->DBox(C, 1430, 722, 388, 272, PFHex(0x24418F)); }   // v0.32: a white band on a white page is no band: the flag flies on blue
		Fl->CFlag(C, Nt.Id, 1444, 740, 360, 236, true);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:LOOK CLOSER"), TEXT("LB:PREVIOUS"), TEXT("RB:NEXT NATION"), TEXT("B:BACK") });
		break;
	}
	case EPFNScreen::Zoom:
	{
		const FPerson& P = People[ZoomPerson]; const int32 Key = ZoomPerson * 8 + ZoomTier; const int32* Cn = Own.Find(Key);
		Fl->CBg(C, TEXT("album")); Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 0.72f));
		Fl->CHead(C, P.P.Name, N[P.Nation].Name.ToUpper(), FString::Printf(TEXT("No %d"), N[P.Nation].FirstSticker + P.Idx), TierNames[ZoomTier]);
		if (Cn) DrawSticker(C, ZoomPerson, ZoomTier, 130, 152, 600, 1.f, 1.f, 3);
		else if (AlbumGrey()) { GGreyCard = true; DrawSticker(C, ZoomPerson, ZoomTier, 130, 152, 600); GGreyCard = false; Fl->CRibbon(C, TEXT("NOT FOUND YET"), 1, 430, 470, 520, 1.f, 1.5f); }   // v0.18: the print in grey
		else { Fl->CNine(C, TEXT("paper"), 130, 152, 600, 800); Fl->CTxV(C, TEXT("NOT FOUND YET"), 430, 480, 60, 54, PFHex(0x0B1638), EPFAlign::Center, true, 540); Fl->CTxV(C, TierNames[ZoomTier], 430, 560, 50, 46, PFHex(0xC01828), EPFAlign::Center, true); }
		Fl->CWin(C, 800, 152, 1060, 420, FString::Printf(TEXT("%s - %d"), TierNames[ZoomTier], Ovr(Key)), true);
		Fl->CTag(C, int32(P.P.Role), 840, 204, 34); Fl->CTxV(C, FString::Printf(TEXT("SHIRT %d     AGE %d%s     OVERALL %d (+%d)     COPIES %d"), P.P.Number, AgeOf(ZoomPerson), LastYear(ZoomPerson) ? TEXT(" (LAST YEAR)") : TEXT(""), Ovr(Key), Ovr(Key) - Ovr(ZoomPerson * 8), Cn ? *Cn : 0), 910, 204, 34, 30, Gold);   // v0.18: what this print adds to his base card
		DrawStats(C, Key, 840, 262, 980);
		Fl->CWin(C, 800, 620, 1060, 332, TEXT("EIGHT PRINTS"));
		for (int32 t = 0; t < 8; ++t)
		{
			const float W = 112, X = 826 + t * 128, Y = 672; Fl->Hot(X, Y, W, 190, &ZoomTier, t, 0);
			if (t == ZoomTier) Fl->DBox(C, X - 7, Y - 7, W + 14, W * 4 / 3 + 14, PFHex(0xF6B91C));
			if (Own.Contains(ZoomPerson * 8 + t)) DrawSticker(C, ZoomPerson, t, X, Y, W, 1.f, 1.f, 3);
			else if (AlbumGrey()) { GGreyCard = true; DrawSticker(C, ZoomPerson, t, X, Y, W); GGreyCard = false; }   // v0.18: the prints not found, in grey
			else { Fl->DTex(C, COUPE("dos"), X, Y, W, W * 4 / 3, FLinearColor(0.35f, 0.35f, 0.45f, 0.9f)); }
			Fl->CTxV(C, TierNames[t], X + W * 0.5f, Y + 166, 30, 24, t == ZoomTier ? Gold : Wt, EPFAlign::Center, false, 122);
		}
		Fl->CHints(C, { TEXT("LR:VERSION"), TEXT("B:BACK TO THE PAGE") });
		break;
	}
	case EPFNScreen::Club:
	{
		// v0.15 (owner: "crop out the skin and just have the shorts and the jersey and the socks ... a cutout of each of the
		// jerseys in the game from that one model ... blown up as the kit selector"): the match man's kit alone, front and
		// back, in each nation's kit as it is now (an edited kit too), blown up with hard pixels; the next kits either side
		Fl->CBg(C, Fl->U2(TEXT("2038"), TEXT("ui2/20_rouge_locker")), Fl->UI2() ? 0.35f : 0.5f);
		Fl->CHead(C, TEXT("NAME & KIT"), TEXT("MAKE IT YOURS"), Purse);
		const FPFClub* K = PFWorld::FindNation(KitNation); const FString Nm = TeamName().ToUpper(), Kn = K ? K->Name.ToUpper() : FString();
		TArray<FPFMenuItem> I; I.SetNum(2); I[0].Label = TEXT("NAME"); I[0].Icon = CustomName.IsEmpty() ? TEXT("PICK ONE, OR TYPE YOURS") : TEXT("YOUR OWN NAME"); I[0].Value = [Nm]() { return Nm; }; I[0].OnChange = [](int32) {}; I[1].Label = TEXT("KIT"); I[1].Icon = TEXT("WHOSE SHIRT YOU WEAR"); I[1].Value = [Kn]() { return Kn; }; I[1].OnChange = [](int32) {};
		Fl->CMenu(C, I, Sel, 360, 134, 1200, 72, 12);
		auto KitTex = [Fl](const FPFClub& Nt, bool bAway) -> FString
		{
			const FPFKit& Kt = bAway ? Nt.Kits.Away : Nt.Kits.Home;
			// v0.18 kitcards (-pfnokitcards): an unedited kit is the nation's own strip, exactly as the match draws it
			static const bool bKits2 = PF::Ship(TEXT("kits2"));
			const bool bStrip = Fl->KitCards() && bKits2 && Fl->OwnKit(Nt.Id, Kt) == (bAway ? 2 : 1);
			const FString Key = FString::Printf(TEXT("kitcut/%s/%d/%s%s%s%s%s"), *Nt.Id, bAway ? 1 : 0, *Kt.Shirt.ToFColor(false).ToHex(), *Kt.Trim.ToFColor(false).ToHex(), *Kt.Shorts.ToFColor(false).ToHex(), *Kt.Socks.ToFColor(false).ToHex(), bStrip ? TEXT("/strip") : TEXT(""));
			if (!Fl->HasTex(Key))
			{
				TArray<uint8> Px; int32 W = 0, H = 0;
				const bool bOk = bStrip ? PFKitParts::KitModelStrip(Nt.Id, bAway ? TEXT("away") : TEXT("home"), Px, W, H) || PFKitParts::KitModel(Kt, Px, W, H) : PFKitParts::KitModel(Kt, Px, W, H);
				Fl->PutTex(Key, bOk ? PF::MakeTexture(Px, W, H, true, false, false) : nullptr);
			}
			return Key;
		};
		const int32 Ki = FMath::Max(0, N.IndexOfByPredicate([this](const FPFClub& X) { return X.Id == KitNation; }));
		Fl->CWin(C, 40, 296, 1840, 690, FString(), true);
		// the neighbours, smaller and dimmed, two each side
		for (int32 d = -2; d <= 2; ++d)
		{
			if (d == 0) continue;
			const FPFClub& Nt = N[(Ki + d + 64) % 32]; const float S = 2.f, Cx = 960 + d * 330 + (d > 0 ? 260 : -260) * (FMath::Abs(d) == 1 ? 1.f : 0.6f);
			if (Fl->UI2())
			{
				// -pfui2: the neighbours' own 2D kits
				const float Hh = FMath::Abs(d) == 1 ? 250.f : 190.f, Bw = Hh * 264 / 314.f;
				Fl->CKitArt(C, Nt.Id, Nt.Kits.Home, Cx - Bw * 0.5f, 560 - Hh * 0.5f - 10, Hh, FMath::Abs(d) == 1 ? 0.75f : 0.4f); Fl->Hot(Cx - Bw * 0.5f, 560 - Hh * 0.5f, Bw, Hh, &Sel, 1, d < 0 ? '<' : '>');
				Fl->CTxV(C, Nt.Name.ToUpper(), Cx, 690, 34, 22, FLinearColor(1, 1, 1, FMath::Abs(d) == 1 ? 0.8f : 0.45f), EPFAlign::Center, false, 300);
				continue;
			}
			const FString Key = KitTex(Nt, false); UTexture2D* T = Fl->GetTex(Key);
			if (T) { const float W = T->GetSizeX() * S, H = T->GetSizeY() * S; Fl->DTex(C, Key, FMath::RoundToFloat(Cx - W * 0.5f), 560 - H * 0.5f, W, H, FLinearColor(1, 1, 1, FMath::Abs(d) == 1 ? 0.75f : 0.4f)); Fl->Hot(Cx - W * 0.5f, 560 - H * 0.5f, W, H, &Sel, 1, d < 0 ? '<' : '>'); }
			Fl->CTxV(C, Nt.Name.ToUpper(), Cx, 690, 34, 22, FLinearColor(1, 1, 1, FMath::Abs(d) == 1 ? 0.8f : 0.45f), EPFAlign::Center, false, 300);
		}
		if (K)
		{
			// the kit picked: home big, away beside it
			const FString Kh = KitTex(*K, false), Ka = KitTex(*K, true);
			if (Fl->UI2() && Fl->CKitMock(C, K->Id, K->Kits.Home, 960 - 240 * 264 / 314.f, 330, 480, 1.f, 2)) {}   // -pfui2: the nation's own 2D kit, framed
			else if (UTexture2D* T = Fl->GetTex(Kh)) { const float S = 5.f, W = T->GetSizeX() * S, H = T->GetSizeY() * S; Fl->DBox(C, 960 - W * 0.5f - 16, 316, W + 32, H + 20, PFHex(0x050A1E, 0.45f)); Fl->DTex(C, Kh, 960 - W * 0.5f, 326, W, H); }
			Fl->CTxV(C, TEXT("HOME"), 960, 846, 30, 24, PFHex(0xA9B0D0), EPFAlign::Center);
			static const bool bK24 = PF::Ship(TEXT("kitpick24"));
			if (bK24 && Fl->UI2()) { Fl->CKitArt(C, K->Id, K->Kits.Away, 1216, 606, 220); Fl->CTxV(C, TEXT("SECOND KIT"), 1216 + 92, 838, 30, 24, PFHex(0xA9B0D0), EPFAlign::Center); }
			else if (UTexture2D* T = Fl->GetTex(Ka)) { const float W = T->GetSizeX() * 1.5f, H = T->GetSizeY() * 1.5f; Fl->DBox(C, 1236, 652, W + 8, H + 8, PFHex(0x050A1E, 0.45f)); Fl->DTex(C, Ka, 1240, 656, W, H); Fl->CTxV(C, TEXT("CHANGE KIT"), 1240 + W * 0.5f, 664 + H, 26, 20, PFHex(0xA9B0D0), EPFAlign::Center); }
			if (Fl->UI2()) { Fl->CCrest(C, K->Id, 960 - 330, 336, 140); }
			Fl->CPx(C, Kn, 960, 878, 2.f, EPFAlign::Center, false, 900);
			Fl->CTxV(C, TEXT("Your whole team wears this nation's kit. Edit a kit in the EDITOR and it shows here."), 960, 930, 32, 24, Soft, EPFAlign::Center, false, 1700);
		}
		Fl->CHints(C, { TEXT("UD:MOVE"), Sel == 0 ? TEXT("LR:A READY NAME") : TEXT("LR:CHANGE"), Sel == 0 ? TEXT("A:TYPE YOUR OWN") : TEXT("A:SAVE"), TEXT("B:SAVE") });
		break;
	}
	case EPFNScreen::Message:
		Fl->CBg(C, Fl->U2(TEXT("2039"), TEXT("ui2/12_bunting_square")), Fl->UI2() ? 0.4f : 0.5f);
		Fl->CWin(C, 360, 330, 1200, 400, FString(), true);
		Fl->CPx(C, Msg, 960, 396, 4.f, EPFAlign::Center, false, 1100);
		Fl->CTxV(C, Msg2, 960, 520, 60, 38, Wt, EPFAlign::Center, false, 1100);
		Fl->CPx(C, Purse, 960, 620, 3.f, EPFAlign::Center, true);
		Fl->CHints(C, { TEXT("A:CONTINUE") });
		break;
	}
}

// ------------------------------------------------------------------------------------------------ tests
void UPFNation::TestFill()
{
	bNoSave = true; Load();
	{ int32 Sd = 0; if (FParse::Value(FCommandLine::Get(), TEXT("pftestseed="), Sd)) Rng = PF::FRng(Sd); }   // v0.18: the same album in before / after pictures
	Start();
	for (int32 i = 0; i < 260; ++i) Give(RollCard(i % 3, 0));
	for (int32 t = 0; t < 8; ++t) Give((8 * 22 + 9) * 8 + t);
	Francs = 6400; AutoPick();
}

void UPFNation::SelfTest()
{
	{ const int32 Sb = PF::SafeTest(); UE_LOG(LogPF, Display, TEXT("PFNATION safe saves: %d %s"), Sb, Sb ? TEXT("FAIL") : TEXT("failed")); }
	bNoSave = true; Load();
	Own.Reset(); bStarted = false; Francs = 0; Start();
	int32 Bad = 0; for (int32 K : XI) Bad += K < 0;
	UE_LOG(LogPF, Display, TEXT("PFNATION people %d, start: %d stickers, %d empty places, overall %d, %lld F"), People.Num(), Own.Num(), Bad, TeamOvr(), Francs);
	if (Ratings18())
	{
		// v0.18 the rating table: every base card in 55..64, each man's prints never go down, the top card is a star's LEGEND
		int32 RFail = 0, BLo = 99, BHi = 0, LLo = 99, LHi = 0, Top = -1, TopO = 0, Worst = -1, Best = -1, Climb = 0;
		auto RCheck = [&RFail](bool bOk, const FString& What) { if (!bOk) RFail++; UE_LOG(LogPF, Display, TEXT("PFNATION ratings %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
		for (int32 p = 0; p < People.Num(); ++p)
		{
			const int32 B0 = Ovr(p * 8), L7 = Ovr(p * 8 + 7); BLo = FMath::Min(BLo, B0); BHi = FMath::Max(BHi, B0); LLo = FMath::Min(LLo, L7); LHi = FMath::Max(LHi, L7);
			for (int32 t = 1; t < 8; ++t) Climb += Ovr(p * 8 + t) < Ovr(p * 8 + t - 1);
			if (L7 > TopO) { TopO = L7; Top = p; }
			if (Worst < 0 || People[p].Ovr < People[Worst].Ovr) Worst = p;
			if (Best < 0 || People[p].Ovr > People[Best].Ovr) Best = p;
		}
		RCheck(BLo >= 55 && BHi <= 64, FString::Printf(TEXT("every base card is %d..%d (want 55..64)"), BLo, BHi));
		RCheck(Climb == 0, FString::Printf(TEXT("a better print is never a lower rating (%d places where it is)"), Climb));
		RCheck(Top >= 0 && People[Top].Ovr >= People[Best].Ovr - 3, FString::Printf(TEXT("the top card of all is %s's LEGEND, %d (his own rating %d; the best man's is %d)"), Top >= 0 ? *People[Top].P.Name : TEXT("-"), TopO, Top >= 0 ? People[Top].Ovr : 0, People[Best].Ovr));
		RCheck(Ovr(Best * 8) - Ovr(Worst * 8) <= 9, FString::Printf(TEXT("the best man's base card (%s, own %d) is %d, the worst's (%s, own %d) %d"), *People[Best].P.Name, People[Best].Ovr, Ovr(Best * 8), *People[Worst].P.Name, People[Worst].Ovr, Ovr(Worst * 8)));
		RCheck(LLo >= Ovr(Best * 8) + 10, FString::Printf(TEXT("every LEGEND (%d..%d) is well above the best base card"), LLo, LHi));
		FString Row; for (int32 t = 0; t < 8; ++t) Row += FString::Printf(TEXT("%s %d/%d  "), TierNames[t], Ovr(Worst * 8 + t), Ovr(Best * 8 + t));
		UE_LOG(LogPF, Display, TEXT("PFNATION ratings worst/best by print: %s"), *Row);
		if (OppScaled())
		{
			// v0.18 opp18: the national elevens an album team meets keep their order
			const TArray<FPFClub>& Na = PFWorld::Nations(); TArray<FIntPoint> T;   // X squad eleven, Y as an album team meets it
			for (const FPFClub& Cl : Na)
			{
				FPFTeamSetup Tm = PFWorld::NationTeam(Cl); int32 S0 = 0, S1 = 0;
				for (const FPFPlayerSetup& P : Tm.XI) S0 += P.Stats.Overall(P.Role == EPFRole::GK);
				ScaleOpponents(Tm); for (const FPFPlayerSetup& P : Tm.XI) S1 += P.Stats.Overall(P.Role == EPFRole::GK);
				const int32 Nx = FMath::Max(1, Tm.XI.Num()); T.Add(FIntPoint(FMath::RoundToInt(S0 / float(Nx)), FMath::RoundToInt(S1 / float(Nx))));
			}
			int32 Swapped = 0, Lo0 = 99, Hi0 = 0, Lo1 = 99, Hi1 = 0;
			for (int32 i = 0; i < T.Num(); ++i)
			{
				Lo0 = FMath::Min(Lo0, T[i].X); Hi0 = FMath::Max(Hi0, T[i].X); Lo1 = FMath::Min(Lo1, T[i].Y); Hi1 = FMath::Max(Hi1, T[i].Y);
				for (int32 j = 0; j < T.Num(); ++j) Swapped += T[i].X > T[j].X && T[i].Y < T[j].Y;
			}
			RCheck(Swapped == 0, FString::Printf(TEXT("opponents: national elevens %d..%d play an album team as %d..%d, order kept (%d pairs swapped)"), Lo0, Hi0, Lo1, Hi1, Swapped));
		}
		UE_LOG(LogPF, Display, TEXT("PFNATION ratings self test: %d failed"), RFail);
	}
	for (int32 p = 0; p < NumPacks; ++p)
	{
		int32 Cn[8] = {}, Least = 0, Wrong = 0; const int32 Packs = 20000; PackNation = 13;
		int64 OvSum = 0; int32 Ov70 = 0, Ov75 = 0, Ov80 = 0, Ov90 = 0, OvMax = 0;   // v0.18: what the pulls are rated
		for (int32 i = 0; i < Packs; ++i) { BuyPack(p, true); int32 Mx = 0; for (int32 k : OpenCards) { Cn[k % 8]++; Mx = FMath::Max(Mx, k % 8); Wrong += p == PackNationIdx && People[k / 8].Nation != 13; const int32 O = Ovr(k); OvSum += O; Ov70 += O >= 70; Ov75 += O >= 75; Ov80 += O >= 80; Ov90 += O >= 90; OvMax = FMath::Max(OvMax, O); } Least += Mx < PackMin[p]; }
		UE_LOG(LogPF, Display, TEXT("PFNATION %s pulls rated: mean %.1f, 70+ %.2f%%, 75+ %.2f%%, 80+ %.2f%%, 90+ %.3f%%, best %d"), PackName[p], OvSum / (Packs * 5.0), 100.f * Ov70 / (Packs * 5.f), 100.f * Ov75 / (Packs * 5.f), 100.f * Ov80 / (Packs * 5.f), 100.f * Ov90 / (Packs * 5.f), OvMax);
		if (Wrong) UE_LOG(LogPF, Display, TEXT("PFNATION national pack: %d stickers of another nation"), Wrong);
		if (p == PackPromoIdx)
		{
			// v0.15.1: every promo pack holds the week's group only, and at least one PROMO card of the week's men
			int32 Out = 0, NoSpec = 0, SpecWrong = 0; const TArray<int32> Nn = PromoNations();
			for (int32 i = 0; i < 2000; ++i)
			{
				BuyPack(p, true); int32 Sp = 0;
				for (int32 j = 0; j < 5; ++j) { Out += !Nn.Contains(People[OpenCards[j] / 8].Nation); Sp += OpenSpecial[j]; SpecWrong += OpenSpecial[j] && !IsPromoMan(OpenCards[j] / 8); }
				NoSpec += Sp == 0;
			}
			int32 Men = 0; for (int32 n : Nn) for (int32 j = 0; j < 22; ++j) Men += IsPromoMan(n * 22 + j);
			const int32 Lim0 = PromoLeft(); Francs += 100000; int32 Bought = 0; for (int32 i = 0; i < 8; ++i) Bought += BuyPack(p, false); const int32 Lim1 = PromoLeft();
			PromoWk = -1; const int32 Lim2 = PromoLeft();
			UE_LOG(LogPF, Display, TEXT("PFNATION promo %s (week %d): %d nations, %d promo men, outside the group %d, packs without a promo card %d, promo cards of other men %d; limit %d -> bought %d of 8 -> %d left, new week %d"),
				*PromoGroupName(), WeekNow(), Nn.Num(), Men, Out, NoSpec, SpecWrong, Lim0, Bought, Lim1, Lim2);
		}
		FString L; for (int32 t = 0; t < 8; ++t) L += FString::Printf(TEXT("%s %.2f%%  "), TierNames[t], 100.f * Cn[t] / (Packs * 5.f));
		UE_LOG(LogPF, Display, TEXT("PFNATION %s: %s guarantee missed %d"), PackName[p], *L, Least);
	}
	const int64 F0 = Francs, V = SellDoubles(true); int32 Left = 0; for (const auto& KV : Own) Left += KV.Value != 1;
	for (const PFTactics::FForm& Fx : PFTactics::Forms()) { const TCHAR* Fm = Fx.Name; Formation = Fm; Fix(true); TSet<int32> U; int32 B2 = 0; for (int32 K : XI) { B2 += K < 0 || U.Contains(K / 8); if (K >= 0) U.Add(K / 8); } UE_LOG(LogPF, Display, TEXT("PFNATION %s: bad places %d"), Fm, B2); }
	AutoPick();
	UE_LOG(LogPF, Display, TEXT("PFNATION doubles sold for %lld (purse ok %d), doubles left %d, album %.1f%%, best team %d"), V, Francs == F0 + V ? 1 : 0, Left, AlbumShare() * 100.f, TeamOvr());
	{
		// the save comes back as it went (the developer's own file is put back afterwards)
		const FString File = FPaths::ProjectSavedDir() / TEXT("pf_mynation.txt"); FString Old; const bool bHad = FFileHelper::LoadFileToString(Old, *File);
		Won = 3; Drawn = 2; Lost = 1; KitNation = TEXT("japan"); NameIdx = 4; CustomName = TEXT("Les Bleus de Marcel"); Formation = TEXT("4-3-3"); AutoPick(); Give(XI[3]);
		Special.Add(XI[3], 2); PromoWk = 1234; PromoBought = 3;
		const TMap<int32, int32> O0 = Own, Sp0 = Special; const int64 Fr0 = Francs; TArray<int32> X0(XI, 11);
		bNoSave = false; Save(); bNoSave = true;
		Own.Reset(); Special.Reset(); PromoWk = -1; PromoBought = 0; Francs = 0; Won = Drawn = Lost = 0; KitNation = TEXT("france"); NameIdx = 0; CustomName.Reset(); Formation = TEXT("4-4-2"); bStarted = false; People.Reset(); bLoaded = false; Load();
		const bool bOk = Own.OrderIndependentCompareEqual(O0) && Francs == Fr0 && TArray<int32>(XI, 11) == X0 && Won == 3 && Drawn == 2 && Lost == 1 && KitNation == TEXT("japan") && NameIdx == 4 && CustomName == TEXT("Les Bleus de Marcel") && Formation == TEXT("4-3-3") && bStarted && Special.OrderIndependentCompareEqual(Sp0) && PromoWk == 1234 && PromoBought == 3;
		UE_LOG(LogPF, Display, TEXT("PFNATION save and load: %s (%d stickers)"), bOk ? TEXT("identical") : TEXT("DIFFERENT"), Own.Num());
		if (bHad) FFileHelper::SaveStringToFile(Old, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); else IFileManager::Get().Delete(*File);
	}
	// every pairing of two nations must have shirts that can be told apart
	int32 Clash = 0, GkClash = 0, GkLent = 0; const TArray<FPFClub>& N = PFWorld::Nations();
	for (int32 a = 0; a < N.Num(); ++a) for (int32 b = 0; b < N.Num(); ++b) if (a != b) { FPFMatchSetup S; PFWorld::DressTeams(S, N[a].Kits, N[b].Kits); if (PFWorld::KitsClash(S.Home.Kit, S.Away.Kit)) { Clash++; UE_LOG(LogPF, Display, TEXT("PFNATION kit clash %s v %s"), *N[a].Id, *N[b].Id); } GkLent += int32(!S.Home.KeeperFigure.IsEmpty()) + int32(!S.Away.KeeperFigure.IsEmpty()); for (const FPFKit* K : { &S.Home.KeeperKit, &S.Away.KeeperKit }) if (PFWorld::KitsClash(*K, S.Home.Kit) || PFWorld::KitsClash(*K, S.Away.Kit)) { GkClash++; UE_LOG(LogPF, Display, TEXT("PFNATION keeper clash in %s v %s"), *N[a].Id, *N[b].Id); } }
	UE_LOG(LogPF, Display, TEXT("PFNATION keeper shirts: %d clashes left, %d of %d keepers in a borrowed shirt"), GkClash, GkLent, 2 * N.Num() * (N.Num() - 1));
	UE_LOG(LogPF, Display, TEXT("PFNATION kit clashes left: %d of %d"), Clash, N.Num() * (N.Num() - 1));
}

// v0.16 the chemistry self-test (-pfteamtest): every formation's links (each place has two or more), the album's eleven, and
// a made-up 4-4-2 whose numbers are known: seven Brazilians (3 each), two Argentines side by side on the left (1 + a green
// link = 2), a Frenchman and a Nigerian alone (0), so 25 of 33; and what chemistry 3 adds to a man's stats in a match
void UPFNation::ChemTest()
{
	bNoSave = true; Load();   // a test never writes the save
	int32 Fails = 0;
	auto Check = [&Fails](bool bOk, const FString& What) { if (!bOk) Fails++; UE_LOG(LogPF, Display, TEXT("PFCHEM %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
	const FString F0 = Formation; int32 X0[11]; FMemory::Memcpy(X0, XI, sizeof(XI));
	for (const PFTactics::FForm& Fx : PFTactics::Forms())
	{
		const TCHAR* Fm = Fx.Name;
		int32 Deg[11] = {}; for (const FIntPoint& L : ChemLinks(Fm)) { Deg[L.X]++; Deg[L.Y]++; }
		int32 Least = 99; FString Ds; for (int32 i = 0; i < 11; ++i) { Least = FMath::Min(Least, Deg[i]); Ds += FString::Printf(TEXT("%d "), Deg[i]); }
		Check(Least >= 2 && PFWorld::FormationSlots(Fm).Num() == 11, FString::Printf(TEXT("%s: %d links, links a place: %s"), Fm, ChemLinks(Fm).Num(), *Ds));
	}
	{
		int32 Ch[11]; const int32 Tc = Chem(XI, Ch); FString L;
		for (int32 i = 0; i < 11; ++i) L += XI[i] >= 0 ? FString::Printf(TEXT("%s %d, "), *PFWorld::Nations()[People[XI[i] / 8].Nation].Id, Ch[i]) : FString(TEXT("empty, "));
		FString Lk; for (const FIntPoint& P : ChemLinks(Formation)) Lk += FString::Printf(TEXT("%d-%d %s  "), P.X, P.Y, *FString(TEXT("-RYG")).Mid(LinkCol(XI[P.X], XI[P.Y]) + 1, 1));
		UE_LOG(LogPF, Display, TEXT("PFCHEM album eleven (%s): team chemistry %d/33: %s"), *Formation, Tc, *L);
		UE_LOG(LogPF, Display, TEXT("PFCHEM album links: %s"), *Lk);
	}
	{
		// the made-up eleven (keys of people by nation; the chemistry does not ask whether they are owned)
		const TArray<FPFClub>& N = PFWorld::Nations();
		auto Idx = [&N](const TCHAR* Id) { return N.IndexOfByPredicate([Id](const FPFClub& X) { return X.Id == Id; }); };
		const int32 Bra = Idx(TEXT("brazil")), Arg = Idx(TEXT("argentina")), Fra = Idx(TEXT("france")), Nga = Idx(TEXT("nigeria"));
		if (Bra < 0 || Arg < 0 || Fra < 0 || Nga < 0) { Check(false, TEXT("the four nations of the sample are in nations.json")); }
		else
		{
			Formation = TEXT("4-4-2");
			const int32 Nat[11] = { Bra, Arg, Bra, Bra, Fra, Arg, Bra, Bra, Nga, Bra, Bra };
			int32 Used[64] = {};
			for (int32 i = 0; i < 11; ++i) XI[i] = (Nat[i] * 22 + Used[Nat[i] % 64]++) * 8;
			int32 Ch[11]; const int32 Tc = Chem(XI, Ch);
			const int32 Want[11] = { 3, 2, 3, 3, 0, 2, 3, 3, 0, 3, 3 };
			bool bSame = true; FString Got; for (int32 i = 0; i < 11; ++i) { bSame &= Ch[i] == Want[i]; Got += FString::Printf(TEXT("%d "), Ch[i]); }
			Check(bSame && Tc == 25, FString::Printf(TEXT("sample 4-4-2 (BRA x7, ARG x2 at LB and LM, FRA RB, NGA RM): chemistry %s= %d/33 (want 3 2 3 3 0 2 3 3 0 3 3 = 25)"), *Got, Tc));
			int32 Cn[3] = {}; for (const FIntPoint& P : ChemLinks(Formation)) { const int32 Lc = LinkCol(XI[P.X], XI[P.Y]); if (Lc >= 0) Cn[Lc]++; }
			Check(Cn[2] == 10 && Cn[1] == 3 && Cn[0] == 4, FString::Printf(TEXT("sample links: %d green, %d yellow (ARG-BRA), %d red (want 10, 3, 4)"), Cn[2], Cn[1], Cn[0]));
			Check(Confed(Bra) == 1 && Confed(Fra) == 0 && Confed(Nga) == 2 && Confed(Idx(TEXT("japan"))) == 3 && Confed(Idx(TEXT("jamaica"))) == 4, TEXT("confederations: Brazil CONMEBOL, France UEFA, Nigeria CAF, Japan AFC, Jamaica CONCACAF"));
			int32 Unknown = 0; for (int32 n = 0; n < N.Num() && n < 32; ++n) Unknown += Confed(n) < 0;
			Check(Unknown == 0, FString::Printf(TEXT("every one of the 32 nations has a confederation (%d without)"), Unknown));
			FPFStats S = StatsOf(XI[2]); const FPFStats S0 = S; ChemBoost(S, Ch[2], false);
			Check(S.Pace == FMath::Min(99, S0.Pace + 6) && S.Passing == FMath::Min(99, S0.Passing + 6) && S.Tackling == FMath::Min(99, S0.Tackling + 6),
				FString::Printf(TEXT("a match adds %d a point: chemistry 3 takes pace %d -> %d, passing %d -> %d, overall %d -> %d"), int32(ChemStat), S0.Pace, S.Pace, S0.Passing, S.Passing, S0.Overall(false), S.Overall(false)));
			// and the match itself gets them so (MySetup): the keeper's keeping too, the Nigerian on his own nothing
			FPFMatchSetup Ms; FString Why;
			if (MySetup(Ms, Fra, Why) && Ms.Home.XI.Num() == 11)
			{
				const FPFStats K0 = StatsOf(XI[0]), M8 = StatsOf(XI[8]);
				Check(Ms.Home.XI[2].Stats.Pace == S.Pace && Ms.Home.XI[0].Stats.Keeping == FMath::Min(99, K0.Keeping + 6) && Ms.Home.XI[8].Stats.Pace == M8.Pace,
					FString::Printf(TEXT("the match line-up: LCB pace %d (card %d), keeper keeping %d (card %d), the lone Nigerian pace %d (card %d)"), Ms.Home.XI[2].Stats.Pace, S0.Pace, Ms.Home.XI[0].Stats.Keeping, K0.Keeping, Ms.Home.XI[8].Stats.Pace, M8.Pace));
			}
			else UE_LOG(LogPF, Display, TEXT("PFCHEM (no match line-up to check: %s)"), *Why);
		}
	}
	Formation = F0; FMemory::Memcpy(XI, X0, sizeof(XI));
	if (FParse::Param(FCommandLine::Get(), TEXT("pfchemtest")))
	{
		// headless (-pfchemtest -nullrhi): the living crowd on the CPU too; -pflivedir=<folder> keeps its frames as PNGs
		const FPFClub* Kn = PFWorld::FindNation(KitNation); if (!Kn) Kn = PFWorld::FindNation(TEXT("brazil"));
		FString Dir; FParse::Value(FCommandLine::Get(), TEXT("pflivedir="), Dir);
		if (Kn) Fails += PFSquad3D::LiveTest(*Kn, Dir);
	}
	UE_LOG(LogPF, Display, TEXT("PFCHEM self test: %d failed"), Fails);
}

// v0.14 -pfteamtest: the 3D team screen driven through UPFFlow's own input path with a synthetic pad and mouse (no OS
// input, nothing saved: TestFill): pick up / drop by pad, a mouse drag between two places, a drag from the rack
bool UPFNation::TeamTest(float T, FPFPadState& Pad)
{
	UPFFlow* Fl = F(); if (!Fl) return false;
	static int32 Step = 0, Sub = 0, Fails = 0, Before[11], A = -1, P = 5, Q = 6, Cs = -1, RackKey = -1; static float NextT = 1.5f;
	static FVector2D From, To;
	auto Shot = [](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("team_%s.png"), N), false, false); };
	auto Check = [](bool bOk, const FString& What) { if (!bOk) Fails++; UE_LOG(LogPF, Display, TEXT("PFTEAM %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
	auto Centre = [this, Fl](int32 Slot) { float X = 960, Yb = 540, Wc = 100, D; Slot3D(Slot, X, Yb, Wc, D); return FVector2D(Fl->OX + X * Fl->MU, Fl->OY + (Yb - Wc * 2.f / 3.f) * Fl->MU); };
	auto Mouse = [&Pad](FVector2D M, bool bDown) { Pad.Mouse = M; Pad.bMouse = true; Pad.bLMB = bDown; };
	if (FParse::Param(FCommandLine::Get(), TEXT("pfteamlive")))
	{
		// v0.16 -pfteamtest -pfteamlive: the living stadium in pictures (nothing saved: TestFill). A burst of frames of the
		// crowd through its show (the wave, the bounce, the roar), each formation's chemistry, a sticker held over a
		// place (the live preview), a cheer
		static int32 Ls = 0; static float LiveT = 2.f;
		if (Ls == 0) { ChemTest(); Ls = 1; LiveT = 2.f; }
		if (T < LiveT) return true;
		// the frames are taken at these seconds of the crowd's 20-second show (PFSquad3D PoseOf): the wave, the bounce, the roar
		static const float Burst[] = { 2.0f, 2.1f, 2.2f, 2.3f, 2.4f, 2.5f, 8.0f, 8.1f, 8.2f, 8.3f, 12.0f, 12.2f };
		const int32 Nb = UE_ARRAY_COUNT(Burst);
		const int32 Li = Ls - 1;
		if (Li < Nb)
		{
			const float Cy = FMath::Fmod(Fl->Time, 20.f);
			if (Cy < Burst[Li] || Cy > Burst[Li] + 0.3f) return true;
			Shot(*FString::Printf(TEXT("live_%02d"), Li)); ++Ls; LiveT = T + 0.05f; return true;
		}
		switch (Li - Nb)
		{
		case 0: Formation = TEXT("4-3-3"); Fix(); Sel = 6; ChemShown = -1; break;
		case 1: Shot(TEXT("chem_433")); break;
		case 2: Formation = TEXT("5-3-2"); Fix(); Sel = 3; ChemShown = -1; break;
		case 3: Shot(TEXT("chem_532")); break;
		case 4: Formation = TEXT("4-4-2"); Fix(); Sel = 9; ChemShown = -1; Pad.pA = true; break;   // pick up a forward (the pad goes on to Tick)
		case 5: Pad.pLeft = true; break;                                             // and hold him over his neighbour
		case 6: Shot(TEXT("chem_preview")); break;
		case 7: Pad.pB = true; PFSquad3D::Cheer(3.f); break;                         // put him back, the stands erupt
		case 8: Shot(TEXT("cheer")); break;
		default: UE_LOG(LogPF, Display, TEXT("PFTEAM live shots done")); return false;
		}
		++Ls; LiveT = T + 0.6f; return true;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("pfstorefilm")))
	{
		// v0.18 -pfteamtest -pfstorefilm (with -UseFixedTimeStep -FPS=24): the card store, nothing saved. The window on the
		// street, 12 pictures a second for 10 s (storefilm_nnn.png), then the shop at three places along it (store_n.png)
		static int32 Ss = 0, Fr = 0;
		if (Ss == 0) { if (T < 1.f) return true; Screen = EPFNScreen::Store; StoreEnter(); StoreX = 330.f; Ss = 1; Fr = 0; return true; }
		if (Ss == 1) { if (Fr == 2) StoreT = 9.f; if (Fr >= 4 && (Fr & 1) == 0) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("storefilm_%03d.png"), (Fr - 4) / 2), false, false); if (++Fr >= 244) { Ss = 2; Fr = 0; } return true; }
		if (Ss >= 2 && Ss < 5)
		{
			static const float Xs[3] = { 330.f, 1290.f, 2300.f };
			if (Fr == 0) StoreX = Xs[Ss - 2];
			if (++Fr == 12) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("store_%d.png"), Ss - 2), false, false);
			if (Fr >= 16) { ++Ss; Fr = 0; }
			return true;
		}
		UE_LOG(LogPF, Display, TEXT("PFTEAM store film done")); return false;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("pfopenfilm")))
	{
		// v0.19.5 -pfteamtest -pfopenfilm [-pfopenpack=2] (with -UseFixedTimeStep -FPS=24): a pack opened and its five stickers
		// turned, one of each good kind, 12 pictures a second (openfilm_nnn.png)
		static int32 Fr = 0; if (T < 1.f) return true;
		if (Fr == 0)
		{
			int32 Pk = 2; FParse::Value(FCommandLine::Get(), TEXT("-pfopenpack="), Pk); Francs = 100000; StoreEnter(); if (!BuyPack(Pk, false)) { UE_LOG(LogPF, Error, TEXT("PFTEAM open film: no pack")); return false; }
			static const int32 Tr[5] = { 2, 3, 5, 6, 7 }; for (int32 i = 0; i < 5; ++i) OpenCards[i] = OpenCards[i] / 8 * 8 + Tr[i];
			Screen = EPFNScreen::Open;
		}
		for (int32 i = 0; i < 5; ++i) if (Fr == 24 * 3 + i * 26) Pad.pA = true;
		if ((Fr & 1) == 0) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("openfilm_%03d.png"), Fr / 2), false, false);
		if (++Fr > 24 * 10) { UE_LOG(LogPF, Display, TEXT("PFTEAM open film done")); return false; }
		return true;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("pfswapfilm")))
	{
		// v0.18 -pfteamtest -pfswapfilm (with -UseFixedTimeStep -FPS=24: a picture every frame, swapfilm_<take>_<nnn>.png): the
		// outfield swap that lowers the chemistry most (down: nothing happens), the mildest one swapped back (up: a small
		// eruption), a big one (big), and that again with a press 0.7 s in (skip: it stops). Nothing saved (TestFill)
		static int32 Fs = 0, Fr = 0, Wi = -1, Wj = -1, Worst = 0, Wait = 0, Mi = -1, Mj = -1, Mild = 0;
		auto Film = [](const TCHAR* Tk, int32 N) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("swapfilm_%s_%03d.png"), Tk, N), false, false); };
		if (Wait > 0) { --Wait; return true; }
		switch (Fs)
		{
		case 0:
		{
			if (T < 2.f) return true;
			int32 Ch[11]; const int32 C0 = Chem(XI, Ch);
			for (int32 i = 1; i < 11; ++i) for (int32 j = i + 1; j < 11; ++j) { int32 E[11]; FMemory::Memcpy(E, XI, sizeof(XI)); Swap(E[i], E[j]); const int32 D = Chem(E, Ch) - C0; if (D < Worst) { Worst = D; Wi = i; Wj = j; } }
			// and the mildest one (a point or two): its swap back is the small show
			Mild = -99; for (int32 i = 1; i < 11; ++i) for (int32 j = i + 1; j < 11; ++j) { int32 E[11]; FMemory::Memcpy(E, XI, sizeof(XI)); Swap(E[i], E[j]); const int32 D = Chem(E, Ch) - C0; if (D < 0 && D > Mild) { Mild = D; Mi = i; Mj = j; } }
			UE_LOG(LogPF, Display, TEXT("PFTEAM swap film: chemistry %d, the worst swap %d<->%d takes it %d, the mildest %d<->%d %d"), C0, Wi, Wj, Worst, Mi, Mj, Mild);
			if (Wi < 0 || Mi < 0) return false;
			Fs = 1; return true;
		}
		case 1: Sel = Wi; Pad.pA = true; Fs = 2; return true;
		case 2: Sel = Wj; Pad.pA = true; Fs = 3; Fr = 0; return true;
		case 3: Film(TEXT("down"), Fr++); if (Fr >= 40) Fs = 4; return true;
		case 4: Swap(XI[Wi], XI[Wj]); Swap(XI[Mi], XI[Mj]); Fs = 5; Wait = 30; return true;   // back, and the mild one, quietly
		case 5: Sel = Mj; Pad.pA = true; Fs = 51; return true;
		case 51: Sel = Mi; Pad.pA = true; Fs = 6; Fr = 0; return true;
		case 6: Film(TEXT("up"), Fr++); if (Fr >= 90) { Fs = 7; Wait = 30; } return true;
		case 7:
		{
			// a big one: the team muddled by three bad swaps (straight into the eleven, no show), then the one swap that
			// mends the most
			// (every pair of outfield swaps is tried; kept: the muddle whose best single mend gains most)
			int32 Ch[11], Best[11]; FMemory::Memcpy(Best, XI, sizeof(XI)); int32 Bg = 0;
			for (int32 a = 1; a < 11; ++a) for (int32 b = a + 1; b < 11; ++b) for (int32 c = 1; c < 11; ++c) for (int32 d = c + 1; d < 11; ++d)
			{
				int32 M[11]; FMemory::Memcpy(M, XI, sizeof(XI)); Swap(M[a], M[b]); Swap(M[c], M[d]); const int32 Cm = Chem(M, Ch);
				for (int32 i = 1; i < 11; ++i) for (int32 j = i + 1; j < 11; ++j) { Swap(M[i], M[j]); const int32 G = Chem(M, Ch) - Cm; Swap(M[i], M[j]); if (G > Bg) { Bg = G; FMemory::Memcpy(Best, M, sizeof(M)); } }
			}
			FMemory::Memcpy(XI, Best, sizeof(XI));
			const int32 C0 = Chem(XI, Ch); Worst = 0; Wi = Wj = -1;
			for (int32 i = 1; i < 11; ++i) for (int32 j = i + 1; j < 11; ++j) { int32 E[11]; FMemory::Memcpy(E, XI, sizeof(XI)); Swap(E[i], E[j]); const int32 D = Chem(E, Ch) - C0; if (D > Worst) { Worst = D; Wi = i; Wj = j; } }
			UE_LOG(LogPF, Display, TEXT("PFTEAM swap film: muddled to chemistry %d, the best swap %d<->%d takes it +%d"), C0, Wi, Wj, Worst);
			if (Wi < 0) return false;
			Fs = 8; Wait = 30; return true;
		}
		case 8: Sel = Wi; Pad.pA = true; Fs = 9; return true;
		case 9: Sel = Wj; Pad.pA = true; Fs = 10; Fr = 0; return true;
		case 10: Film(TEXT("big"), Fr++); if (Fr >= 96) { Fs = 11; Wait = 10; } return true;
		case 11: Swap(XI[Wi], XI[Wj]); Fs = 12; Wait = 30; return true;   // muddled again, quietly
		case 12: Sel = Wi; Pad.pA = true; Fs = 13; return true;
		case 13: Sel = Wj; Pad.pA = true; Fs = 14; Fr = 0; return true;
		case 14: if (Fr == 17) Pad.pRight = true; Film(TEXT("skip"), Fr++); if (Fr >= 40) Fs = 15; return true;
		default: UE_LOG(LogPF, Display, TEXT("PFTEAM swap film done")); return false;
		}
	}
	if (T < NextT) { if (Step == 9 || Step == 10 || Step == 13 || Step == 14) Mouse(From + (To - From) * FMath::Min(1.f, Sub / 12.f), true); return true; }   // the button stays down until the release step
	NextT = T + 0.3f;
	switch (Step++)
	{
	case 0:
	{
		ChemTest(); Shot(TEXT("00_start")); FMemory::Memcpy(Before, XI, sizeof(XI));
		// v0.18: every sticker's size on screen (pixels at this resolution) in each formation, and that it all fits between the
		// player column, the header and the hint bar (name plates included). And (owner: no card or name may cover another
		// card) that no sticker and no name plate, at the widest a name can make it (PlateW: 198), comes within 8 of another
		// sticker or plate, the selection frame's 6 included
		const FString F0 = Formation; const float Pw = PlateW(TEXT("MMMMMMMMMMMMMMMMMMMM")), Gap = 8.f;
		auto Near = [Gap](const FBox2D& A, const FBox2D& B) { return A.Min.X < B.Max.X + Gap && B.Min.X < A.Max.X + Gap && A.Min.Y < B.Max.Y + Gap && B.Min.Y < A.Max.Y + Gap; };
		for (const PFTactics::FForm& Fx : PFTactics::Forms())
		{
			const TCHAR* Fm = Fx.Name;
			Formation = Fm; float H0 = 1e9f, H1 = 0.f, X0 = 1e9f, X1 = -1e9f, Y0 = 1e9f, Y1 = -1e9f; FString Hs;
			TArray<FBox2D> Card, Name; TArray<int32> Who;
			for (int32 i = 0; i < 11; ++i)
			{
				float X, Yb, Wc, D; if (!Slot3D(i, X, Yb, Wc, D)) continue;
				const float Hc = Wc * 4.f / 3.f; H0 = FMath::Min(H0, Hc); H1 = FMath::Max(H1, Hc); Hs += FString::Printf(TEXT("%.0f "), Hc * Fl->MU);
				Card.Add(FBox2D(FVector2D(X - Wc * 0.5f, Yb - Hc), FVector2D(X + Wc * 0.5f, Yb))); Name.Add(FBox2D(FVector2D(X - Pw * 0.5f, Yb + 4.f), FVector2D(X + Pw * 0.5f, Yb + 32.f))); Who.Add(i);
				X0 = FMath::Min(X0, X - Pw * 0.5f); X1 = FMath::Max(X1, X + Pw * 0.5f); Y0 = FMath::Min(Y0, Yb - Hc); Y1 = FMath::Max(Y1, Yb + 32.f);
			}
			int32 Ov = 0; FString Os;
			for (int32 a = 0; a < Card.Num(); ++a)
				for (int32 b = 0; b < Card.Num(); ++b)
				{
					if (a == b) continue;
					auto Note = [&](const TCHAR* What) { ++Ov; if (Os.Len() < 160) Os += FString::Printf(TEXT(" %s %d/%d"), What, Who[a], Who[b]); };
					if (a < b && Near(Card[a], Card[b])) Note(TEXT("card-card"));
					if (Near(Name[a], Card[b])) Note(TEXT("name-card"));
					if (a < b && Near(Name[a], Name[b])) Note(TEXT("name-name"));
				}
			Check(X0 >= 548.f && X1 <= 1916.f && Y0 >= 104.f && Y1 <= 1012.f, FString::Printf(TEXT("%s: card heights %s px (%.0f..%.0f design units), cards and names x %.0f..%.0f y %.0f..%.0f (inside 548..1916, 104..1012)"), Fm, *Hs, H0, H1, X0, X1, Y0, Y1));
			const FString Ot = FString::Printf(TEXT("%s: %d overlaps (cards, and names %.0f wide, within %.0f of another card or name)%s"), Fm, Ov, Pw, Gap, *Os);
			if (PFSquad3D::CardPx() > 0.f) Check(Ov == 0 && Card.Num() == 11, Ot); else UE_LOG(LogPF, Display, TEXT("PFTEAM v0.17 spots (not checked) %s"), *Ot);
		}
		Formation = F0;
		break;
	}
	case 1: Pad.pA = true; break;                                    // pad: pick up the keeper's place
	case 2: Pad.pUp = true; break;
	case 3: Check(Held == 0, FString::Printf(TEXT("A picks the sticker up (in hand: place %d)"), Held)); A = Sel; Shot(TEXT("01_held_pad")); break;
	case 4: Pad.pA = true; break;                                    // drop it on the place moved to
	case 5: Check(A != 0 && XI[0] == Before[A] && XI[A] == Before[0] && Held < 0, FString::Printf(TEXT("A drops it on place %d: the two swap"), A)); Shot(TEXT("02_swapped_pad")); FMemory::Memcpy(Before, XI, sizeof(XI)); break;
	case 6: From = Centre(P); To = Centre(Q); Mouse(From, false); break;
	case 7: Mouse(From, true); Pad.pClick = true; Sub = 0; break;   // press on place P
	case 8: Check(Held == P && bHeldMouse, FString::Printf(TEXT("a click on place %d picks it up for dragging"), P)); NextT = T; break;
	case 9: Mouse(From + (To - From) * FMath::Min(1.f, ++Sub / 12.f), true); if (Sub == 8) Shot(TEXT("03_dragging")); if (Sub < 14) { Step = 9; NextT = T + 0.04f; } break;
	case 10: Mouse(To, false); Pad.rClick = true; break;            // let go over place Q
	case 11: Check(XI[P] == Before[Q] && XI[Q] == Before[P] && Held < 0, FString::Printf(TEXT("dragged from place %d to %d: the two swap"), P, Q)); Shot(TEXT("04_dropped_mouse")); FMemory::Memcpy(Before, XI, sizeof(XI)); break;
	case 12:
		if (!RackBox.Num() || !Rack.Num()) { Check(false, TEXT("the rack has stickers")); Step = 15; break; }
		Cs = Sel; RackKey = Rack[0]; From = FVector2D(Fl->OX + RackBox[0].GetCenter().X * Fl->MU, Fl->OY + RackBox[0].GetCenter().Y * Fl->MU); To = Centre(Cs);
		Mouse(From, true); Pad.pClick = true; Sub = 0; break;
	case 13: Mouse(From + (To - From) * FMath::Min(1.f, ++Sub / 12.f), true); if (Sub == 8) Shot(TEXT("05_rack_drag")); if (Sub < 14) { Step = 13; NextT = T + 0.04f; } break;
	case 14: Mouse(To, false); Pad.rClick = true; break;
	case 15: { int32 Got = -1; for (int32 i = 0; i < 11; ++i) if (XI[i] == RackKey) Got = i; Check(Cs >= 0 && Got == Cs && RackHeld < 0, FString::Printf(TEXT("a sticker dragged from the rack onto place %d goes in (it is at %d, under the pointer %d, still held %d)"), Cs, Got, HoverSlot(), RackHeld)); } Shot(TEXT("06_rack_dropped")); break;
	default: UE_LOG(LogPF, Display, TEXT("PFTEAM self test: %d failed"), Fails); return false;
	}
	return true;
}
