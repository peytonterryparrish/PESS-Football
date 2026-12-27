// v0.33 room33 (-pfnoroom33): THE TROPHY ROOM. Fifty pieces, each turning on its stand: eight trophies for what you have done, a model of each of the ten
// grounds for a win there, and a souvenir of each of the 32 nations for a win against it. Pictures: GameData/UI/room33 (made in 3D, brought down to the
// game's pixels by Tools/coupe/room33.py). What you have is kept in Saved/pf_room.txt, by itself: no other save knows about it.
#include "PFFlow.h"
#include "PFGame.h"
#include "PFMatch.h"
#include "PFNation.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "Engine/Canvas.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace PFRoom33
{
	struct FPiece { FString Id, Name, How; int32 Shelf; const TCHAR* Count; int64 Need; };
	static TMap<FString, int64> Kept; static bool bRead = false, bTest = false; static TArray<FString> Fresh;
	static FString File() { return FPaths::ProjectSavedDir() / TEXT("pf_room.txt"); }
	static void Read()
	{
		if (bRead) return; bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *File());
		for (const FString& S : L) { FString A, B; if (S.Split(TEXT("="), &A, &B) && !A.IsEmpty()) Kept.Add(A, FCString::Atoi64(*B)); }
	}
	static void Write()
	{
		if (bTest) return; TArray<FString> L; for (const auto& P : Kept) L.Add(P.Key + TEXT("=") + LexToString(P.Value)); L.Sort();
		const FString T = File() + TEXT(".new"); if (FFileHelper::SaveStringArrayToFile(L, *T)) IFileManager::Get().Move(*File(), *T, true);   // (never half a file)
	}
	static int64 Val(const FString& K) { const int64* V = Kept.Find(K); return V ? *V : 0; }
	static const TArray<FPiece>& All(UPFFlow& F)
	{
		static TArray<FPiece> A; if (A.Num()) return A;
		A = { { TEXT("cup"), TEXT("THE COUPE"), TEXT("Win the Coupe."), 0, nullptr, 0 }, { TEXT("cup2"), TEXT("INTERNATIONAL CUP"), TEXT("Win the International Cup with your own nation."), 0, nullptr, 0 },
			{ TEXT("t_star"), TEXT("CRYSTAL STAR"), TEXT("Win a penalty shoot-out."), 0, nullptr, 0 }, { TEXT("t_boot"), TEXT("GOLDEN BOOT"), TEXT("Score five goals in one match."), 0, nullptr, 0 },
			{ TEXT("t_glove"), TEXT("GOLDEN GLOVE"), TEXT("Win ten matches without letting a goal in."), 0, TEXT("clean"), 10 }, { TEXT("t_whistle"), TEXT("GOLDEN WHISTLE"), TEXT("Win 25 matches."), 0, TEXT("won"), 25 },
			{ TEXT("t_ball"), TEXT("GOLDEN BALL"), TEXT("Score 100 goals."), 0, TEXT("goals"), 100 }, { TEXT("t_book"), TEXT("GOLDEN ALBUM"), TEXT("Find half of the 704 players."), 0, nullptr, 0 } };
		for (const FPFVenue& V : F.Venues()) A.Add({ TEXT("g_") + V.Id, V.Town, FString::Printf(TEXT("Win a match in %s."), *V.Town), 1, nullptr, 0 });
		static const TMap<FString, FString> What = { { TEXT("argentina"), TEXT("BANDONEON") }, { TEXT("austria"), TEXT("VIOLIN") }, { TEXT("belgium"), TEXT("WAFFLE") }, { TEXT("brazil"), TEXT("SAMBA DRUM") }, { TEXT("bulgaria"), TEXT("ROSE OIL FLASK") },
			{ TEXT("cameroon"), TEXT("CARVED LION") }, { TEXT("chile"), TEXT("COPPER LLAMA") }, { TEXT("colombia"), TEXT("COUNTRY BUS") }, { TEXT("croatia"), TEXT("GINGERBREAD HEART") }, { TEXT("denmark"), TEXT("LONGSHIP") }, { TEXT("england"), TEXT("RED BUS") },
			{ TEXT("france"), TEXT("IRON TOWER") }, { TEXT("germany"), TEXT("CUCKOO CLOCK") }, { TEXT("iran"), TEXT("TURQUOISE JAR") }, { TEXT("italy"), TEXT("LEANING TOWER") }, { TEXT("jamaica"), TEXT("SOUND SYSTEM") }, { TEXT("japan"), TEXT("WHITE CASTLE") },
			{ TEXT("mexico"), TEXT("STAR PINATA") }, { TEXT("morocco"), TEXT("BRASS LANTERN") }, { TEXT("netherlands"), TEXT("WINDMILL") }, { TEXT("nigeria"), TEXT("TALKING DRUM") }, { TEXT("norway"), TEXT("FISHING CABIN") }, { TEXT("paraguay"), TEXT("FOLK HARP") },
			{ TEXT("romania"), TEXT("HILL CASTLE") }, { TEXT("saudi-arabia"), TEXT("COFFEE POT") }, { TEXT("scotland"), TEXT("BAGPIPES") }, { TEXT("south-africa"), TEXT("BEAD ELEPHANT") }, { TEXT("south-korea"), TEXT("TURTLE SHIP") }, { TEXT("spain"), TEXT("RED FAN") },
			{ TEXT("tunisia"), TEXT("BIRDCAGE") }, { TEXT("usa"), TEXT("JUKEBOX") }, { TEXT("yugoslavia"), TEXT("BRASS HORN") } };
		for (const FPFClub& N : PFWorld::Nations()) { const FString* W = What.Find(N.Id); A.Add({ TEXT("s_") + N.Id, W ? *W : N.Name.ToUpper(), FString::Printf(TEXT("Beat %s."), *N.Name), 2, nullptr, 0 }); }
		return A;
	}
	static bool Give(const FString& Id) { Read(); if (Kept.Contains(Id)) return false; Kept.Add(Id, FDateTime::Now().ToUnixTimestamp()); Fresh.Add(Id); return true; }
	static FString Pic(const FString& Id, bool bStill) { return TEXT("GameData/UI/room33/") + Id + (bStill ? TEXT("_s.png#n") : TEXT(".png#n")); }
	static void Turn(UPFFlow& F, UCanvas* C, const FString& Id, float T, float X, float Y, float S, float A = 1.f)
	{
		if (UTexture2D* Tx = F.GetTex(Pic(Id, false))) { const int32 k = ((int32(T * 9.f) % 24) + 24) % 24; const FVector2D P = F.DP(X, Y); const float W = FMath::RoundToFloat(S * F.MU); F.TexUV(C, Tx, P.X, P.Y, W, W, k % 6 * 144.f, k / 6 * 144.f, k % 6 * 144.f + 144.f, k / 6 * 144.f + 144.f, FLinearColor(1, 1, 1, A)); }
	}
}
bool UPFFlow::Room33() { static const bool b = PF::Ship(TEXT("room33")); return b; }
void UPFFlow::RoomGive33(const TCHAR* Id) { if (!Room33()) return; if (PFRoom33::Give(Id)) PFRoom33::Write(); }

// a match of yours is over
void UPFFlow::RoomMatch33(const FPFMatch& M)
{
	using namespace PFRoom33; const FPFMatchSetup& S = M.Setup; Fresh.Reset(); if (!Room33() || M.bQuit || S.bTraining) return;
	const int32 Me = S.MouseTeam >= 0 ? S.MouseTeam : S.bWatchOnly || S.Home.bHuman == S.Away.bHuman ? -1 : S.Home.bHuman ? 0 : 1; if (Me < 0) return;   // (two players, or none: nobody's win)
	Read(); const int32 G = M.Score[Me], A = M.Score[1 - Me]; Kept.FindOrAdd(TEXT("goals")) += G; if (G >= 5) Give(TEXT("t_boot"));
	if (G > A)
	{
		Kept.FindOrAdd(TEXT("won"))++; if (!A) Kept.FindOrAdd(TEXT("clean"))++;
		const FString& O = (Me ? S.Home : S.Away).Figure; if (PFWorld::Nations().ContainsByPredicate([&](const FPFClub& N) { return N.Id == O; })) Give(TEXT("s_") + O);
		if (Venues().ContainsByPredicate([&](const FPFVenue& V) { return V.Id == S.Venue; })) Give(TEXT("g_") + S.Venue);
	}
	for (const FPiece& P : All(*this)) if (P.Count && Val(P.Count) >= P.Need) Give(P.Id);
	Write();
}

// the full-time screen: what this match put in the room
void UPFFlow::RoomNews33(UCanvas* C)
{
	using namespace PFRoom33; if (!Room33() || !Fresh.Num() || ScreenT < 1.2f) return;
	const float K = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((ScreenT - 1.2f) / 0.35f, 0.f, 1.f), 3.f), W = 240, H = 392, X = 1920 - (W + 6) * K, Y = 330;   // beside the table, clear of its numbers
	const FPiece* P = All(*this).FindByPredicate([&](const FPiece& Q) { return Q.Id == Fresh[int32(FMath::Max(0.f, ScreenT - 1.2f) / 2.6f) % Fresh.Num()]; }); if (!P) return;
	CWin(C, X, Y, W, H, FString(), true); CTxV(C, TEXT("NEW IN YOUR"), X + W * 0.5f, Y + 20, 28, 23, PFHex(0xFFE680), EPFAlign::Center); CTxV(C, TEXT("TROPHY ROOM"), X + W * 0.5f, Y + 48, 28, 23, PFHex(0xFFE680), EPFAlign::Center);
	Turn(*this, C, P->Id, Time, X + 24, Y + 82, 192); CTxV(C, P->Name, X + W * 0.5f, Y + 284, 32, 27, FLinearColor::White, EPFAlign::Center, true, W - 36);
	if (Fresh.Num() > 1) CTxV(C, FString::Printf(TEXT("%d PIECES"), Fresh.Num()), X + W * 0.5f, Y + 322, 28, 23, PFHex(0xC9D2F0), EPFAlign::Center, false, W - 36);
}

void UPFFlow::RoomOpen33() { using namespace PFRoom33; Read(); Fresh.Reset(); if (UPFNation* Na = UPFNation::Get(this)) if (Na->AlbumShare() >= 0.5f) RoomGive33(TEXT("t_book")); Fresh.Reset(); Go(EPFScreen::Room); RoomShelf = RoomGot33() && !Val(TEXT("won")) ? 0 : RoomShelf; }
int32 UPFFlow::RoomGot33() { using namespace PFRoom33; Read(); int32 n = 0; for (const FPiece& P : All(*this)) n += Kept.Contains(P.Id); return n; }

static constexpr int32 RoomN[3] = { 8, 10, 32 }, RoomAt[3] = { 0, 8, 18 }, RoomCols[3] = { 4, 5, 8 };
void UPFFlow::RoomTick33(const FPFPadState& Pad)
{
	RoomShelf = FMath::Clamp(RoomShelf, 0, 2); const int32 Was = Sel, Ws = RoomShelf, N = RoomN[RoomShelf], W = RoomCols[RoomShelf]; if (Sel >= 100) { RoomShelf = FMath::Clamp(Sel - 100, 0, 2); Sel = 0; }
	if (Pad.pX || Pad.pRB) { RoomShelf = (RoomShelf + 1) % 3; Sel = 0; } else if (Pad.pLB) { RoomShelf = (RoomShelf + 2) % 3; Sel = 0; }
	else if (RoomShelf == Ws)
	{
		if (Pad.pRight) Sel = Sel % W == W - 1 ? Sel - W + 1 : FMath::Min(Sel + 1, N - 1); if (Pad.pLeft) Sel = Sel % W ? Sel - 1 : FMath::Min(Sel + W - 1, N - 1);
		if (Pad.pDown) Sel = (Sel + W) % N; if (Pad.pUp) Sel = (Sel - W + N) % N;
	}
	Sel = FMath::Clamp(Sel, 0, RoomN[RoomShelf] - 1); if (Sel != Was || RoomShelf != Ws) { PlaySfx(TEXT("ui_move"), 0.5f); RoomT = 0.f; }
	if (Pad.pB) { PlaySfx(TEXT("ui_back"), 0.6f); Go(EPFScreen::Main); Sel = 7; }
}

void UPFFlow::RoomDraw33(UCanvas* C)
{
	using namespace PFRoom33; const TArray<FPiece>& A = All(*this); if (A.Num() < 50) return; Read(); RoomShelf = FMath::Clamp(RoomShelf, 0, 2); const int32 N = RoomN[RoomShelf], W = RoomCols[RoomShelf]; const int32 Se = FMath::Clamp(Sel, 0, N - 1); RoomT += C ? FMath::Min(0.1f, float(FApp::GetDeltaTime())) : 0.f;
	CBg(C, U2(TEXT("2041"), TEXT("ui2/02_floodlight_night")), 0.62f); CHead(C, TEXT("TROPHY ROOM"), TEXT("WHAT YOU HAVE WON"), FString::Printf(TEXT("%d / 50"), RoomGot33()), TEXT("PIECES"));
	static const TCHAR* Tab[3] = { TEXT("TROPHIES"), TEXT("GROUNDS"), TEXT("SOUVENIRS") };
	for (int32 i = 0; i < 3; ++i) { const float X = 48 + i * 366; int32 n = 0; for (int32 k = 0; k < RoomN[i]; ++k) n += Kept.Contains(A[RoomAt[i] + k].Id); CNine(C, i == RoomShelf ? TEXT("btn_sel") : TEXT("btn"), X, 132, 352, 64); Hot(X, 132, 352, 64, &Sel, 100 + i); CTxV(C, FString::Printf(TEXT("%s  %d/%d"), Tab[i], n, RoomN[i]), X + 176, 132, 64, 32, i == RoomShelf ? FLinearColor::White : PFHex(0xC9D2F0), EPFAlign::Center, true, 320); }
	CWin(C, 48, 222, 1084, 744); const int32 Rows = (N + W - 1) / W; const float Cw = 1036.f / W, Ch = 696.f / Rows, Pc = Rows == 2 ? 216.f : 108.f;
	for (int32 i = 0; i < N; ++i)
	{
		const FPiece& P = A[RoomAt[RoomShelf] + i]; const bool bGot = Kept.Contains(P.Id), bS = i == Se; const float X = 72 + (i % W) * Cw, Y = 246 + (i / W) * Ch, Px = X + (Cw - Pc) * 0.5f, Py = Y + (Ch - Pc) * 0.5f - (Rows == 2 ? 16 : 17);
		Hot(X, Y, Cw, Ch, &Sel, i); DBox(C, X + 6, Y + 6, Cw - 12, Ch - 12, PFHex(bS ? 0x2B4FB8 : 0x0C1640, bS ? 0.75f : 0.6f)); DBox(C, X + 14, Py + Pc + 2, Cw - 28, 6, PFHex(0x9A6A2C)); DBox(C, X + 14, Py + Pc + 8, Cw - 28, 4, PFHex(0x4C3010));   // the shelf's edge
		if (UTexture2D* T = GetTex(Pic(P.Id, true))) { const FVector2D At = DP(Px, Py); const float Sz = FMath::RoundToFloat(Pc * MU); TexUV(C, T, At.X, At.Y, Sz, Sz, 0, 0, T->GetSizeX(), T->GetSizeY(), bGot ? FLinearColor::White : FLinearColor(0.05f, 0.085f, 0.22f, 1.f)); }
		CTxV(C, RoomShelf == 2 ? PFWorld::Nations()[i].Name.ToUpper() : P.Name, X + Cw * 0.5f, Py + Pc + 16, Rows == 2 ? 34 : 24, Rows == 2 ? 26 : 19, bGot ? FLinearColor::White : PFHex(0x8D97BE), EPFAlign::Center, false, Cw - 16);
		if (bS) CNine(C, TEXT("sel"), X + 2, Y + 2, Cw - 4, Ch - 4, 0.6f + 0.4f * FMath::Sin(Time * 7.f));
	}
	const FPiece& P = A[RoomAt[RoomShelf] + Se]; const int64 At = Val(P.Id); const bool bGot = Kept.Contains(P.Id);
	CWin(C, 1172, 150, 700, 816, bGot ? FString(Tab[RoomShelf]) : FString(TEXT("NOT YET")), true);
	if (bGot) Turn(*this, C, P.Id, RoomT + 0.25f, 1234, 186, 576); else { if (UTexture2D* T = GetTex(Pic(P.Id, false))) { const FVector2D Q = DP(1234, 186); const float Sz = FMath::RoundToFloat(576 * MU); TexUV(C, T, Q.X, Q.Y, Sz, Sz, 288, 0, 432, 144, FLinearColor(0.05f, 0.085f, 0.22f, 1.f)); } CPx(C, TEXT("?"), 1522, 420, 6.f, EPFAlign::Center); }
	if (RoomShelf == 2) CFlag(C, PFWorld::Nations()[Se].Id, 1210, 190, 108, 72, false);
	CPx(C, P.Name, 1522, 784, 2.f, EPFAlign::Center, !bGot, 620); CTxV(C, P.How, 1522, 842, 36, 30, PFHex(0xE8ECFA), EPFAlign::Center, false, 620);
	if (bGot) CTxV(C, TEXT("WON ON ") + FDateTime::FromUnixTimestamp(At).ToString(TEXT("%d.%m.%Y")), 1522, 890, 36, 26, PFHex(0xFFE680), EPFAlign::Center, false, 620);
	else if (P.Count) { const int64 H = FMath::Min(P.Need, Val(P.Count)); CMeter(C, 1272, 898, 380, 24, float(H) / P.Need, 0xF6B91C); CTxV(C, FString::Printf(TEXT("%lld / %lld"), H, P.Need), 1668, 892, 36, 28, FLinearColor::White); }
	CHints(C, { TEXT("UD:CHOOSE"), TEXT("X:NEXT SHELF"), TEXT("B:BACK") });
}
// the main menu's picture of it
void UPFFlow::RoomPeek33(UCanvas* C, float X, float Y, float W)
{
	using namespace PFRoom33; Read(); const TArray<FPiece>& A = All(*this); if (A.Num() < 50) return; TArray<int32> G; for (int32 i = 0; i < A.Num(); ++i) if (Kept.Contains(A[i].Id)) G.Add(i); const bool bAny = G.Num() > 0; if (!bAny) G = { 0, 1, 2 };
	const FPiece& P = A[G[int32(Time / 5.2f) % G.Num()]]; Turn(*this, C, P.Id, Time, X + (W - 432) * 0.5f, Y + 50, 432); CPx(C, P.Name, X + W * 0.5f, Y + 510, 1.5f, EPFAlign::Center, true, W - 70);
	CPx(C, FString::Printf(TEXT("%d / 50"), bAny ? G.Num() : 0), X + W * 0.5f, Y + 570, 2.5f, EPFAlign::Center); CTxV(C, bAny ? TEXT("PIECES WON") : TEXT("WIN MATCHES TO FILL IT"), X + W * 0.5f, Y + 630, 34, 27, PFHex(0xC9D2F0), EPFAlign::Center);
}
// test: the menu pictures (nothing is saved), and the rules (-pfroomtest)
void UPFFlow::RoomTest33(int32 What)
{
	using namespace PFRoom33; bTest = true; bRead = true; Kept.Reset(); Fresh.Reset(); const TArray<FPiece>& A = All(*this);
	if (What <= 3) { for (int32 i = 0; i < A.Num(); ++i) if (i % 5 != 3 && i % 7 != 6) Kept.Add(A[i].Id, 897000000 + i * 86400); Kept.Add(TEXT("won"), 14); Kept.Add(TEXT("clean"), 6); Kept.Add(TEXT("goals"), 61); RoomShelf = FMath::Clamp(What, 0, 2); if (What == 3) Fresh = { TEXT("s_brazil"), TEXT("g_saint-denis") }; return; }
	int32 Bad = 0; auto Check = [&](bool b, const FString& S) { UE_LOG(LogPF, Display, TEXT("%s %s"), b ? TEXT("ok  ") : TEXT("FAIL"), *S); Bad += !b; };
	Check(A.Num() == 50, FString::Printf(TEXT("fifty pieces (%d)"), A.Num())); for (const FPiece& P : A) Check(GetTex(Pic(P.Id, false)) && GetTex(Pic(P.Id, true)), P.Id + TEXT(": both pictures are there"));
	auto Play = [&](int32 G, int32 Ag, bool bAway, bool bQ, bool bTwo) { TUniquePtr<FPFMatch> M = MakeUnique<FPFMatch>(); M->Setup.Home.Figure = TEXT("france"); M->Setup.Away.Figure = TEXT("brazil"); M->Setup.Venue = TEXT("lens"); M->Setup.Home.bHuman = !bAway || bTwo; M->Setup.Away.bHuman = bAway || bTwo; M->Score[bAway] = G; M->Score[!bAway] = Ag; M->bQuit = bQ; RoomMatch33(*M); };
	Play(0, 1, false, false, false); Check(!RoomGot33(), TEXT("a defeat gives nothing")); Play(3, 0, false, true, false); Check(!RoomGot33() && !Val(TEXT("won")), TEXT("a match left gives nothing")); Play(3, 0, false, false, true); Check(!RoomGot33(), TEXT("two players: nothing"));
	Play(2, 0, false, false, false); Check(Kept.Contains(TEXT("s_brazil")) && Kept.Contains(TEXT("g_lens")) && RoomGot33() == 2 && Fresh.Num() == 2, TEXT("a win: the souvenir and the ground")); Play(1, 0, false, false, false); Check(RoomGot33() == 2 && !Fresh.Num(), TEXT("the same win again: nothing twice"));
	Play(5, 1, true, false, false); Check(Kept.Contains(TEXT("s_france")) && Kept.Contains(TEXT("t_boot")), TEXT("away, five goals: the other side's souvenir, the boot")); for (int32 i = 0; i < 8; ++i) Play(1, 0, false, false, false); Check(Kept.Contains(TEXT("t_glove")) && !Kept.Contains(TEXT("t_whistle")), TEXT("ten clean wins: the glove, not the whistle yet"));
	for (int32 i = 0; i < 14; ++i) Play(1, 0, false, false, false); Check(Kept.Contains(TEXT("t_whistle")) && Val(TEXT("won")) == 25, FString::Printf(TEXT("25 wins: the whistle (%lld)"), Val(TEXT("won"))));
	UE_LOG(LogPF, Display, TEXT("PFROOM self test: %d failed"), Bad); FPlatformMisc::RequestExit(false);
}
