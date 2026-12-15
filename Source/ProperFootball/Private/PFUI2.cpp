// v0.17 APPROVAL CANDIDATE, drawn only with -pfui2 (off by default: without it every screen is as before).
// The owner's second 1998 drop (ArtSource/Owner_1998_2nd), cut by Tools/ui2/build_ui2.py into GameData/UI/c98/ui2:
// backgrounds at their true 640x360 pixel grid, each nation's 2D kit (shirt, shorts, socks; the sheets' tournament text and
// emblem left behind), the crests, two 1998-style balls and the pack's frame plates. Everything is drawn with hard pixels:
// pictures are taken to their exact size on screen, nearest pixel, once, and kept.
#include "PFFlow.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "PFEdit.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"

#define UI2P(N) TEXT("GameData/UI/c98/ui2/" N)

bool UPFFlow::UI2()
{
	static const bool bOn = PF::Ship(TEXT("ui2"));   // v0.17 ship state: on (-pfnoui2: the old screens)
	return bOn;
}

UTexture2D* UPFFlow::NearestAt(const FString& Path, int32 W, int32 H)
{
	W = FMath::Clamp(W, 1, 4096); H = FMath::Clamp(H, 1, 4096);
	const FString Key = FString::Printf(TEXT("ui2near/%s/%dx%d"), *Path, W, H);
	if (!HasTex(Key))
	{
		TArray<uint8> Raw, Lo; int32 Rw = 0, Rh = 0; UTexture2D* Made = nullptr;
		if (PF::LoadPngRaw(Path, Raw, Rw, Rh) && Rw > 0 && Rh > 0)
		{
			Lo.SetNumUninitialized(W * H * 4);
			for (int32 y = 0; y < H; ++y)
			{
				const int32 Sy = FMath::Min(Rh - 1, int32((y + 0.5f) * Rh / H));
				for (int32 x = 0; x < W; ++x)
				{
					const int32 Sx = FMath::Min(Rw - 1, int32((x + 0.5f) * Rw / W));
					FMemory::Memcpy(&Lo[(y * W + x) * 4], &Raw[(Sy * Rw + Sx) * 4], 4);
				}
			}
			Made = PF::MakeTexture(Lo, W, H, true, false, false);
		}
		PutTex(Key, Made);
	}
	return GetTex(Key);
}

// the nations whose sheet is in: their first kit as the sheet shows it (an edited kit, or the second kit, keeps CKitPic)
static const TMap<FString, FPFKit>& MockKits()
{
	static TMap<FString, FPFKit> M; static bool bRead = false;
	if (bRead) return M;
	bRead = true;
	if (TSharedPtr<FJsonObject> J = PF::LoadJson(UI2P("ui2.json")))
	{
		const TSharedPtr<FJsonObject>* K = nullptr;
		if (J->TryGetObjectField(TEXT("kits"), K))
			for (const auto& KV : (*K)->Values)
			{
				const TSharedPtr<FJsonObject> O = KV.Value->AsObject(); if (!O.IsValid()) continue;
				FPFKit Kt; Kt.Shirt = PFWorld::Hex(O->GetStringField(TEXT("shirt"))); Kt.Trim = PFWorld::Hex(O->GetStringField(TEXT("trim")));
				Kt.Shorts = PFWorld::Hex(O->GetStringField(TEXT("shorts"))); Kt.Socks = PFWorld::Hex(O->GetStringField(TEXT("socks")));
				M.Add(FString(*KV.Key), Kt);
			}
	}
	return M;
}

static bool SameKit(const FPFKit& A, const FPFKit& B)
{
	auto Eq = [](const FLinearColor& P, const FLinearColor& Q) { return FMath::Abs(P.R - Q.R) + FMath::Abs(P.G - Q.G) + FMath::Abs(P.B - Q.B) < 4.f / 255.f; };
	return Eq(A.Shirt, B.Shirt) && Eq(A.Trim, B.Trim) && Eq(A.Shorts, B.Shorts) && Eq(A.Socks, B.Socks);
}

// v0.18 kitcards (owner, after v0.17: "Belgium has the old kits ... where's the kits that I gave you for these teams?"):
// the mock-up was shown only while the kit's colours were the ones its sheet was cut with (ui2.json), and v0.17's match
// kits (kits2) moved 16 nations' colours (his 12 among them), so their cards fell back to the old drawn kit; Denmark never
// had one (its sheet's chevrons are hummel's mark). Now a nation's own first kit always shows its sheet (Denmark's with the
// chevrons painted out, Tools/kits3/denmark_mock.py), and a second kit (no sheet) the match man in its own strip.
// An edited kit still gets CKitPic, which draws the edit's colours.
bool UPFFlow::KitCards()
{
	static const bool bOn = PF::Ship(TEXT("kitcards"));   // v0.18 ship state: on (-pfnokitcards: v0.17's cards)
	return bOn;
}

int32 UPFFlow::OwnKit(const FString& Nation, const FPFKit& K) const
{
	const FPFClub* N = PFWorld::FindNation(Nation);
	if (!N) return 0;
	if (SameKit(N->Kits.Home, K)) return PFEdit::KitEdited(Nation, false) ? 0 : 1;
	if (SameKit(N->Kits.Away, K)) return PFEdit::KitEdited(Nation, true) ? 0 : 2;
	return 0;
}

// v0.21.1 tacshirts22 (owner, 2026-12-12: "the high resolution shirts I gave you ... from the back for the tactics"): his 32 shirts
// seen from behind (Tools/wc98/shirt_backs.py, shirt_backs_bake.py -> ui2/kit_back), the man's own number in the colour it has
// on the front. A second kit, an edited one and every keeper: a blank shirt in the same hand, cloth and trim in the kit's colours.
// Cx: the middle of the shirt, Bottom: its hem, W: its width (design units). False: no pictures (the drawn kit).
bool UPFFlow::CTacShirt(UCanvas* C, const FString& Nation, const FPFKit& K, bool bKeeper, int32 No, float Cx, float Bottom, float W)
{
	static const bool bOn = PF::Ship(TEXT("tacshirts22")); if (!bOn) return false;
	static TMap<FString, FLinearColor> Ink; static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/c98/ui2/kit_back/backs.json"))) for (const auto& KV : J->Values) Ink.Add(FString(*KV.Key), FLinearColor::FromSRGBColor(FColor::FromHex(KV.Value->AsString())));
	}
	const bool bOwn = !bKeeper && OwnKit(Nation, K) == 1 && Ink.Contains(Nation);
	if (Ink.Num() == 0) return false;
	auto Tex = [&](const FString& N) { return GetTex(TEXT("GameData/UI/c98/ui2/kit_back/") + N + TEXT(".png")); };
	const FString B = bKeeper ? TEXT("keeper") : TEXT("blank"); UTexture2D* T = Tex(bOwn ? Nation : B + TEXT("_cloth")); if (!T) return false;
	const float H = W * T->GetSizeY() / T->GetSizeX(); const FVector2D P0 = DP(Cx - W * 0.5f, Bottom - H), P1 = DP(Cx + W * 0.5f, Bottom);
	auto Put = [&](UTexture2D* Q, const FLinearColor& Col) { if (Q) TexUV(C, Q, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, 0, 0, Q->GetSizeX(), Q->GetSizeY(), Col); };
	Put(T, bOwn ? FLinearColor::White : PFKitCol(K.Shirt)); if (!bOwn) { if (K.Pattern > 0) Put(Tex(B + FString::Printf(TEXT("_p%d"), FMath::Min(K.Pattern, 3))), PFKitCol(K.Trim)); Put(Tex(B + TEXT("_trim")), PFKitCol(K.Trim)); }
	const float Ls = K.Shirt.R * 0.3f + K.Shirt.G * 0.59f + K.Shirt.B * 0.11f;
	const FLinearColor Col = bOwn ? Ink[Nation] : Ls > 0.45f ? PFHex(0x0A1230) : FLinearColor::White;
	if (No > 0) CTxV(C, FString::FromInt(No), Cx, Bottom - H * 0.74f, H * 0.56f, H * 0.50f, Col, EPFAlign::Center, true, W * 0.42f, K.Pattern ? 2.f : 0.f);
	return true;
}

bool UPFFlow::CKitStrip(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A, int32 Frame)
{
	static const bool bKits2 = PF::Ship(TEXT("kits2"));
	if (!KitCards() || !bKits2) return false;   // without kits2 the match draws the old kits, and so do the menus
	const int32 Own = OwnKit(Nation, K); if (!Own) return false;
	const FString Key = FString::Printf(TEXT("kitstrip/%s/%s"), *Nation, Own == 1 ? TEXT("home") : TEXT("away"));
	if (!HasTex(Key))
	{
		TArray<uint8> Px; int32 W = 0, Hh = 0;
		// the whole man (head, arms, boots): the kit alone, without them, reads as scraps at card size
		PutTex(Key, PFKitParts::KitModelStrip(Nation, Own == 1 ? TEXT("home") : TEXT("away"), Px, W, Hh, true, false) ? PF::MakeTexture(Px, W, Hh, true, false, false) : nullptr);
	}
	UTexture2D* T = GetTex(Key); if (!T) return false;
	// the man as large as the box allows (inside the frame when framed), in whole pixels unless that costs more than a
	// fifth of his size, centred; the frame hugs him
	const float BoxW = H * 264.f / 314.f, Pad = Frame ? 26.f : 0.f, Ih = FMath::Max(10.f, H - 2.f * Pad);
	const int32 Tw = T->GetSizeX(), Th = T->GetSizeY();
	const float Fit = FMath::Min(Ih * 0.96f * MU / Th, (BoxW - 2.f * Pad) * MU / Tw), S = FMath::FloorToFloat(Fit) >= 0.8f * Fit ? FMath::FloorToFloat(Fit) : Fit;
	const int32 Wp = FMath::Max(1, FMath::RoundToInt(Tw * S)), Hp = FMath::Max(1, FMath::RoundToInt(Th * S));
	if (Frame)
	{
		const float Ww = Wp / MU, Fx = X + BoxW * 0.5f - Ww * 0.5f - Pad, Fw = Ww + 2.f * Pad;
		DBox(C, Fx + 8, Y + 8, Fw - 16, H - 16, PFHex(0x050A1E, 0.6f * A));
		CPlate(C, Frame == 2 ? TEXT("portrait_window_focused") : TEXT("portrait_window_default"), Fx, Y, Fw, H, A);
	}
	const FVector2D C0 = DP(X + BoxW * 0.5f, Y + H * 0.5f);
	TexUV(C, T, FMath::RoundToFloat(C0.X - Wp * 0.5f), FMath::RoundToFloat(C0.Y - Hp * 0.5f), Wp, Hp, 0, 0, Tw, Th, FLinearColor(1, 1, 1, A));
	return true;
}

bool UPFFlow::CKitMock(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A, int32 Frame)
{
	// flat2 (v0.25.1, the owner's yes of 14 Dec 2026, "Yes, all of them"; -pfnoflat2 turns it off): the second kit laid flat as well, from the owner's
	// away sheets (Tools/ui2/build_kit2.py); Iran has none
	static const bool bFlat2 = PF::Ship(TEXT("flat2"));
	const int32 Which = KitCards() ? OwnKit(Nation, K) : 1;
	if (KitCards()) { if (Which != 1 && !(bFlat2 && Which == 2 && FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/UI/c98/ui2/kit_away/%s.png"), *Nation))))) return false; }
	else { const FPFKit* Own = MockKits().Find(Nation); if (!Own || !SameKit(*Own, K)) return false; }
	const FString P = FString::Printf(TEXT("GameData/UI/c98/ui2/%s/%s.png"), Which == 2 ? TEXT("kit_away") : TEXT("kit"), *Nation);
	UTexture2D* Src = GetTex(P + TEXT("#n")); if (!Src) return false;
	// the kit fills the box's height (inside the frame when framed), centred across it; the frame hugs the kit
	const float BoxW = H * 264.f / 314.f, Pad = Frame ? 26.f : 0.f, Hh = FMath::Max(10.f, H - 2.f * Pad), Ww = Hh * Src->GetSizeX() / float(Src->GetSizeY());
	if (Frame)
	{
		const float Fx = X + BoxW * 0.5f - Ww * 0.5f - Pad, Fw = Ww + 2.f * Pad;
		DBox(C, Fx + 8, Y + 8, Fw - 16, H - 16, PFHex(0x050A1E, 0.6f * A));
		CPlate(C, Frame == 2 ? TEXT("portrait_window_focused") : TEXT("portrait_window_default"), Fx, Y, Fw, H, A);
	}
	const int32 Hp = FMath::RoundToInt(Hh * MU), Wp = FMath::RoundToInt(Hp * Src->GetSizeX() / float(Src->GetSizeY()));
	UTexture2D* T = NearestAt(P, Wp, Hp); if (!T) return false;
	const FVector2D C0 = DP(X + BoxW * 0.5f, Y + Pad);
	TexUV(C, T, FMath::RoundToFloat(C0.X - Wp * 0.5f), C0.Y, Wp, Hp, 0, 0, Wp, Hp, FLinearColor(1, 1, 1, A));
	return true;
}

void UPFFlow::CKitArt(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A, int32 Frame)
{
	if (UI2() && CKitMock(C, Nation, K, X, Y, H, A, Frame)) return;
	if (CKitStrip(C, Nation, K, X, Y, H, A, Frame)) return;
	CKitPic(C, K, X, Y, H, A);
}

bool UPFFlow::CCrest(UCanvas* C, const FString& Nation, float X, float Y, float S, float A)
{
	const FString P = FString::Printf(TEXT("GameData/UI/c98/ui2/crest/%s.png"), *Nation);
	UTexture2D* Src = GetTex(P + TEXT("#n")); if (!Src) return false;
	const float K = FMath::Min(S / Src->GetSizeX(), S / Src->GetSizeY());
	const int32 Wp = FMath::RoundToInt(Src->GetSizeX() * K * MU), Hp = FMath::RoundToInt(Src->GetSizeY() * K * MU);
	UTexture2D* T = NearestAt(P, Wp, Hp); if (!T) return false;
	const FVector2D C0 = DP(X + S * 0.5f, Y + S * 0.5f);
	TexUV(C, T, FMath::RoundToFloat(C0.X - Wp * 0.5f), FMath::RoundToFloat(C0.Y - Hp * 0.5f), Wp, Hp, 0, 0, Wp, Hp, FLinearColor(1, 1, 1, A));
	return true;
}

void UPFFlow::CBall2(UCanvas* C, bool bGold, float X, float Y, float S, FLinearColor Tint)
{
	const FString P = bGold ? FString(UI2P("ball/gold.png")) : FString(UI2P("ball/white.png"));
	const int32 Sp = FMath::Max(4, FMath::RoundToInt(S * MU));
	if (UTexture2D* T = NearestAt(P, Sp, Sp)) { const FVector2D P0 = DP(X, Y); TexUV(C, T, P0.X, P0.Y, Sp, Sp, 0, 0, Sp, Sp, Tint); }
}

void UPFFlow::CPlate(UCanvas* C, const TCHAR* Plate, float X, float Y, float W, float H, float A)
{
	DNine(C, FString::Printf(TEXT("GameData/UI/c98/ui2/frame/%s.png#n"), Plate), X, Y, W, H, 3.f, FLinearColor(1, 1, 1, A));
}
