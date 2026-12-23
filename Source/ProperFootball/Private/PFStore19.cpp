// Proper Football v0.19.5 - the card store's new look (on since v0.20.1; -pfno<name> turns one off):
//   -pfstoreclerk   the shopkeeper (GameData/UI/store/clerk.json): greets, talks, hands a pack over, counts the till
//   -pfstorestreet  the houses and people outside the window, one picture pixel a screen pixel (street19.json, far4s.png)
//   -pfstoreroom    the shop itself at the same fineness (room4s.png, near4s.png)
//   -pfstorepacks   the 45 packs drawn for each size they are shown at (store/packs/<size>)
//   -pfstorefx      light on the shelves and a new opening: the foil tears, light bursts out, the stickers fly to their places
// Owner: "make sure all of the pack animations look great, add VFXs ... make it more fun. Make the store clerk ... Add a little
// bit more photorealism."
#include "PFFlow.h"
#include "PFNation.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace PFStore19
{
	struct FFx { FString Tex; int32 W = 1, H = 1, N = 1, Cols = 1; float Fps = 12.f, Px = 3.f; bool bLoop = false, bAdd = true; FVector2D At = FVector2D::ZeroVector; };
	TMap<FString, FFx> All; bool bRead = false;

	const TMap<FString, FFx>& Fx()
	{
		if (bRead) return All;
		bRead = true;
		if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("PakData/fx19/fx.json")))
		{
			const TArray<TSharedPtr<FJsonValue>>* A;
			if (J->TryGetArrayField(TEXT("fx"), A)) for (const TSharedPtr<FJsonValue>& V : *A)
			{
				const TSharedPtr<FJsonObject>& O = V->AsObject(); FFx F; double N = 0; const TArray<TSharedPtr<FJsonValue>>* P;
				F.Tex = FString(TEXT("PakData/fx19/")) + O->GetStringField(TEXT("file")) + TEXT("#n");
				F.W = int32(O->GetNumberField(TEXT("w"))); F.H = int32(O->GetNumberField(TEXT("h"))); F.N = FMath::Max(1, int32(O->GetNumberField(TEXT("frames")))); F.Cols = FMath::Max(1, int32(O->GetNumberField(TEXT("cols"))));
				if (O->TryGetNumberField(TEXT("fps"), N)) F.Fps = N; if (O->TryGetNumberField(TEXT("px"), N)) F.Px = N; O->TryGetBoolField(TEXT("loop"), F.bLoop); F.bAdd = O->GetStringField(TEXT("blend")) == TEXT("add");
				F.At = FVector2D(F.W / 2, F.H / 2); if (O->TryGetArrayField(TEXT("anchor_px"), P) && P->Num() == 2) F.At = FVector2D((*P)[0]->AsNumber(), (*P)[1]->AsNumber());
				All.Add(O->GetStringField(TEXT("name")), F);
			}
		}
		UE_LOG(LogPF, Display, TEXT("PFSTORE fx19: %d effects"), All.Num());
		return All;
	}
}
using namespace PFStore19;

bool UPFNation::StoreFxOn() { static const bool b = PF::Ship(TEXT("storefx")); return b && Fx().Num() > 0; }

// an effect with its anchor at X, Y (design units), T seconds after its start; false once a one-shot is over
bool UPFNation::StoreFx(UCanvas* C, const TCHAR* Name, float X, float Y, float T, float A, float Grow)
{
	if (Shop29() && Screen == EPFNScreen::Store && Shop29Fx(C, Name, X, Y, T, A)) return true;   // v0.29 the photographed shop has soft light of its own
	UPFFlow* Fl = F(); const FFx* E = Fx().Find(Name); if (!Fl || !E || T < 0.f || A <= 0.f) return false;
	int32 Fr = FMath::FloorToInt(T * E->Fps); if (E->bLoop) Fr %= E->N; else if (Fr >= E->N) return false;
	UTexture2D* Tx = Fl->GetTex(E->Tex); if (!Tx) return false;
	const float K = E->Px * Grow; const FVector2D P0 = Fl->DP(X - E->At.X * K, Y - E->At.Y * K), P1 = Fl->DP(X + (E->W - E->At.X) * K, Y + (E->H - E->At.Y) * K);
	const float Tw = Tx->GetSizeX(), Th = Tx->GetSizeY(), U = float(Fr % E->Cols) * E->W, V = float(Fr / E->Cols) * E->H;
	FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(U / Tw, V / Th), FVector2D((U + E->W) / Tw, (V + E->H) / Th), E->bAdd ? FLinearColor(A, A, A, 1.f) : FLinearColor(1, 1, 1, A));
	It.BlendMode = E->bAdd ? SE_BLEND_Additive : SE_BLEND_Translucent; C->DrawItem(It);
	return true;
}

// the sheets are read one a frame while you walk about, so nothing stops when a pack opens
void UPFNation::StoreFxWarm()
{
	static int32 At = 0; UPFFlow* Fl = F(); if (!Fl || !StoreFxOn()) return;
	TArray<FString> K; Fx().GetKeys(K); if (At < K.Num()) Fl->GetTex(Fx()[K[At++]].Tex);
}

// the pack's picture drawn for this size ("shelf" 140x196, "wall" 88x124, "list" 37x52, "open" 420x600, "open_top", "open_body")
FString UPFNation::PackArtAt(int32 Pack, const TCHAR* Size) const
{
	static const bool bOn = PF::Ship(TEXT("storepacks"));
	const FString A = PackArt(Pack); if (!bOn || !A.Contains(TEXT("/UI/packs/"))) return A;
	static TMap<FString, FString> Seen; const FString Key = FString(Size) + TEXT("/") + FPaths::GetCleanFilename(A);
	if (const FString* S = Seen.Find(Key)) return S->IsEmpty() ? A : *S;
	{ const FString N = Shop29Tex(FString(TEXT("GameData/UI/store/packs/")) + Key); if (N.Contains(TEXT("/store29/"))) { Seen.Add(Key, N); return N; } }   // v0.29 the photographed packs
	const FString B = FString(TEXT("GameData/UI/store/packs/")) + Key; const bool bHas = FPaths::FileExists(PF::DataPath(B));
	Seen.Add(Key, bHas ? B + TEXT("#n") : FString()); return bHas ? B + TEXT("#n") : A;
}

// ---- the shopkeeper
void UPFNation::ClerkLoad()
{
	Clerk.Reset(); if (!PF::Ship(TEXT("storeclerk"))) return;
	TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/store/clerk.json")); const TSharedPtr<FJsonObject>* Cs; if (!J || !J->TryGetObjectField(TEXT("clerks"), Cs)) return;
	FString Who = TEXT("a"); FParse::Value(FCommandLine::Get(), TEXT("-pfclerk="), Who);
	const TSharedPtr<FJsonObject>* Me; if (!(*Cs)->TryGetObjectField(Who, Me) && !(*Cs)->TryGetObjectField(TEXT("a"), Me)) return;
	ClerkX = (*Me)->GetNumberField(TEXT("x")); ClerkY = (*Me)->GetNumberField(TEXT("y"));
	const TSharedPtr<FJsonObject>* Ts; if (!(*Me)->TryGetObjectField(TEXT("takes"), Ts)) return;
	for (const auto& It : (*Ts)->Values)
	{
		const TSharedPtr<FJsonObject>& O = It.Value->AsObject(); FClerkTake T; T.Tex = FString(TEXT("GameData/UI/store/")) + O->GetStringField(TEXT("tex")) + TEXT("#n");
		T.N = FMath::Max(1, int32(O->GetNumberField(TEXT("n")))); T.W = int32(O->GetNumberField(TEXT("w"))); T.H = int32(O->GetNumberField(TEXT("h"))); T.Dt = FMath::Max(0.03, O->GetNumberField(TEXT("dt")));
		Clerk.Add(FString(It.Key), T);
	}
	ClerkTake = TEXT("idle"); ClerkT = 0.f; bClerkOpen = false;
	UE_LOG(LogPF, Display, TEXT("PFSTORE clerk %s: %d takes"), *Who, Clerk.Num());
}
bool UPFNation::ClerkPlay(const TCHAR* Take) { if (!Clerk.Contains(Take)) return false; ClerkTake = Take; ClerkT = 0.f; return true; }
void UPFNation::ClerkTick(float Dt)
{
	const FClerkTake* T = Clerk.Find(ClerkTake); if (!T) return;
	ClerkT += Dt; ClerkIdle = ClerkTake == TEXT("idle") ? ClerkIdle + Dt : 0.f;
	const bool bOnce = ClerkTake == TEXT("greet") || ClerkTake == TEXT("give") || ClerkTake == TEXT("till");
	if (bOnce && ClerkT >= T->N * T->Dt + (ClerkTake == TEXT("give") ? 0.25f : 0.f)) { if (bClerkOpen) { bClerkOpen = false; Screen = EPFNScreen::Open; } ClerkPlay(TEXT("idle")); }
	else if (ClerkTake == TEXT("idle") && TalkT > 0.f) ClerkPlay(TEXT("talk"));
	else if (ClerkTake == TEXT("talk") && TalkT <= 0.f && int32(ClerkT / T->Dt) % T->N == 0) ClerkPlay(TEXT("idle"));   // he ends the word he is on
	else if (ClerkIdle > 14.f) { ClerkIdle = 0.f; ClerkPlay(TEXT("till")); }
}
void UPFNation::ClerkDraw(UCanvas* C)
{
	UPFFlow* Fl = F(); const FClerkTake* T = Clerk.Find(ClerkTake); if (!Fl || !T) return;
	UTexture2D* Tx = Fl->GetTex(T->Tex); if (!Tx) return;
	int32 Fr = int32(ClerkT / T->Dt); Fr = ClerkTake == TEXT("idle") || ClerkTake == TEXT("talk") ? Fr % T->N : FMath::Min(Fr, T->N - 1);
	const FVector2D A = Fl->DP((ClerkX - StoreCam) * 2.f, ClerkY * 2.f), B = Fl->DP((ClerkX - StoreCam) * 2.f + T->W, ClerkY * 2.f + T->H);
	Fl->TexUV(C, Tx, A.X, A.Y, B.X - A.X, B.Y - A.Y, float(Fr * T->W), 0, float((Fr + 1) * T->W), T->H, FLinearColor::White);
}

// ---- the opening: the foil glows, the top tears off, light bursts out and the stickers fly to their places
float UPFNation::OpenLen() const { return StoreFxOn() ? 2.15f : 1.2f; }
float UPFNation::OpenReady() const { return StoreFxOn() ? OpenLen() + 0.62f : 1.2f; }
void UPFNation::OpenDrawPack(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	const float T = OpenT, Cx = 960, Cy = 520, X0 = 750, Y0 = 220; const int32 Pk = PickSlot;
	const bool bIcon = Pk == 4, bPres = Pk == 3;
	const FString Whole = PackArtAt(Pk, TEXT("open")), Body = PackArtAt(Pk, TEXT("open_body")), Top = PackArtAt(Pk, TEXT("open_top")); const bool bTwo = Body.Contains(TEXT("open_body"));
	StoreFx(C, bIcon ? TEXT("glow_open_icon") : bPres ? TEXT("glow_open_holo") : TEXT("glow_open"), Cx, Cy, T, FMath::Clamp(T * 2.5f, 0.f, 1.f) * FMath::Clamp((1.9f - T) * 4.f, 0.f, 1.f));
	// it shakes harder and harder, in whole steps, and never changes size
	const float Am = T < 1.1f ? 3.f * FMath::FloorToFloat(1.f + 3.f * FMath::Square(T / 1.1f)) : 3.f, Sx = T > 0.35f && T < 1.62f ? FMath::RoundToFloat(FMath::Sin(T * 62.f) * Am / 3.f) * 3.f : 0.f;
	if (T < 1.62f || !bTwo) { if (T < 1.85f) Fl->DTex(C, Whole, X0 + Sx, Y0, 420, 600); }
	else
	{
		const float Q = T - 1.62f;
		if (Q < 0.3f) Fl->DTex(C, Body, X0, Y0 + FMath::RoundToFloat(40.f * Q), 420, 600, FLinearColor(1, 1, 1, FMath::Clamp((0.3f - Q) * 8.f, 0.f, 1.f)));
		Fl->DTex(C, Top, X0 + FMath::RoundToFloat(Q * 560.f), Y0 - FMath::RoundToFloat(Q * 1500.f - Q * Q * 1300.f), 420, 600, FLinearColor(1, 1, 1, FMath::Clamp((0.5f - Q) * 5.f, 0.f, 1.f)));
	}
	if (T > 0.25f) StoreFx(C, TEXT("glint_open"), Cx + Sx, Cy, T - 0.25f);
	if (T >= 1.1f) { const float Yy = Y0 + 0.0977f * 600.f; StoreFx(C, TEXT("tear_light"), Cx, Yy, T - 1.1f); StoreFx(C, TEXT("tear_bits"), Cx, Yy, T - 1.1f); }
	OpenDrawBurst(C);
}
void UPFNation::OpenDrawBurst(UCanvas* C)
{
	UPFFlow* Fl = F(); const float T = OpenT - 1.75f; if (!Fl || T < 0.f) return;
	const int32 Pk = PickSlot; const bool bIcon = Pk == 4, bPres = Pk == 3, bGold = Pk == 2 || Pk == PackPromoIdx || Pk == PackNationIdx;
	Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, 0.3f * FMath::Clamp(1.f - T * 4.f, 0.f, 1.f)));
	StoreFx(C, bIcon ? TEXT("burst_icon") : bPres ? TEXT("burst_prestige") : bGold ? TEXT("burst_gold") : TEXT("burst_common"), 960, 520, T);
	StoreFx(C, bIcon || bPres || bGold ? TEXT("ring_gold") : TEXT("ring_silver"), 960, 520, T);
	if (bIcon || bPres || Pk == 2) StoreFx(C, TEXT("confetti_pop"), 960, 520, T - 0.05f);
}
// behind the stickers: the turned one's rays; in front: the edge of the good ones, twinkles, a LEGEND's fire and paper
void UPFNation::OpenDrawFx(UCanvas* C, bool bFront)
{
	UPFFlow* Fl = F(); if (!Fl || !StoreFxOn()) return;
	const int32 Now = TurnT >= 0.f ? (FlipT >= 0.25f ? Shown : Shown - 1) : -1; const float Td = OpenT - TurnT;
	auto Mid = [](int32 i) { return FVector2D(66 + i * 366 + 160, 280 + 213); };
	if (!bFront)
	{
		for (int32 i = 0; i < FMath::Min(5, Shown); ++i) if (OpenCards[i] % 8 == 7) { const FVector2D M = Mid(i); StoreFx(C, TEXT("legend_fire"), M.X, M.Y, OpenT + i * 0.37f); }
		if (Now >= 0 && Now < 5 && (FlipT < 0.f || FlipT >= 0.25f))
		{
			const int32 Tr = OpenCards[Now] % 8; const bool bSp = OpenSpecial[Now]; const FVector2D M = Mid(Now); const float Al = FMath::Clamp(Td * 4.f, 0.f, 1.f);
			const TCHAR* R = Tr >= 6 ? TEXT("rays_legend") : Tr == 5 || bSp ? TEXT("rays_holo") : Tr == 3 ? TEXT("rays_gold") : Tr == 2 || Tr == 4 ? TEXT("rays_silver") : nullptr;
			if (R) StoreFx(C, R, M.X, M.Y, Td, Al * (Tr >= 5 ? 1.f : 0.75f)); if (Tr >= 4 || bSp) StoreFx(C, Tr >= 6 ? TEXT("ring_gold") : TEXT("ring_silver"), M.X, M.Y, Td);
		}
		return;
	}
	for (int32 i = 0; i < 5; ++i)
	{
		if (i >= Shown) break;
		const int32 Tr = OpenCards[i] % 8; const bool bSp = OpenSpecial[i]; const FVector2D M = Mid(i); const float Tt = OpenT + i * 0.37f;
		if (Tr == 7) StoreFx(C, TEXT("legend_embers"), M.X, M.Y, Tt, 0.7f);   // v0.19.5: the fire burns behind the sticker (below), his flag and name stay clear
		else if (Tr >= 5 || bSp) StoreFx(C, TEXT("edge_holo"), M.X, M.Y, Tt); else if (Tr == 3) StoreFx(C, TEXT("edge_gold"), M.X, M.Y, Tt);
		if (Tr >= 2)
		{
			// a twinkle goes from corner to corner, with a rest between
			const float Cy = FMath::Fmod(Tt, 1.6f); const int32 k = int32(Tt / 1.6f) + i; const float Dx = (k * 7 % 4) & 1 ? 150 : -150, Dy = (k * 5 % 4) & 2 ? 200 : -200;
			StoreFx(C, Tr >= 5 ? TEXT("twinkle_holo") : Tr == 3 ? TEXT("twinkle_gold") : TEXT("twinkle_silver"), M.X + Dx, M.Y + Dy, Cy);
		}
	}
	if (Now >= 0 && Now < 5 && OpenCards[Now] % 8 == 7 && Td < 7.f)
		for (int32 x = 0; x < 2; ++x) for (int32 y = 0; y < 2; ++y) StoreFx(C, TEXT("confetti_fall"), 480 + x * 960, 270 + y * 540, Td, FMath::Clamp((7.f - Td) * 0.8f, 0.f, 1.f));
}
// where sticker i is while they fly out of the pack (0 at the pack, 1 in its place)
float UPFNation::OpenFly(int32 i) const { if (!StoreFxOn()) return 1.f; const float P = FMath::Clamp((OpenT - OpenLen() - i * 0.06f) / 0.34f, 0.f, 1.f); return 1.f - FMath::Pow(1.f - P, 3.f); }
