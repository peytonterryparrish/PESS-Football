// v0.13 the 1998 interface kit: everything the screens are put together from. The pictures are cut from the owner's sheets by
// Tools/wc98/ui/build_ui98.py: "px" parts live on a 640x360 grid and are drawn with hard pixels (3 design units a pixel, so
// x4 at 1440p, x3 at 1080p, x2 at 720p); "ic" pictures and the painted scenes ("bg") are smooth. No words are baked in.
#include "PFFlow.h"
#include "PFCore.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"

static FString Px98(const TCHAR* N) { return FString::Printf(TEXT("GameData/UI/c98/px/%s.png"), N); }
static FString Ic98(const TCHAR* N) { return FString::Printf(TEXT("GameData/UI/c98/ic/%s.png"), N); }

// ------------------------------------------------------------------------------------------------ the pixel alphabet
float UPFFlow::CPxW(const FString& S, float Size) const { return FontPx.Tex ? FontPx.Measure(S, QScale(FontPx, Size * MU)) / FMath::Max(MU, 0.01f) : S.Len() * 14 * Size; }
void UPFFlow::CPx(UCanvas* C, const FString& S0, float X, float Y, float Size, EPFAlign Al, bool bWhite, float MaxW, float A)
{
	const FPFFont& F = bWhite ? FontPxW : FontPx;
	if (!F.Tex) return;
	const FString S = S0.ToUpper();
	float Sz = Size;
	while (MaxW > 0.f && Sz > 0.8f && CPxW(S, Sz) > MaxW) Sz -= 0.5f;
	const float K = QScale(F, Sz * MU);
	if (MaxW > 0.f && F.Measure(S, K) > MaxW * MU) { CTx(C, S, X, Y - 2, 17 * Sz * 1.1f, bWhite ? FLinearColor(1, 1, 1, A) : PFHex(0xFFD23C, A), Al, true, MaxW, 2); return; }   // too long for the pixel letters: the smooth ones squeeze
	TextFont(C, F, S, OX + X * MU, OY + (Y + 17 * (Size - Sz) * 0.5f) * MU - 6.f * K, Sz * MU, FLinearColor(1, 1, 1, A), Al);
}

// ------------------------------------------------------------------------------------------------ boxes
void UPFFlow::CNine(UCanvas* C, const TCHAR* Part, float X, float Y, float W, float H, float A, float S) { if (Nine29(C, Part, X, Y, W, H, A)) { if (UiRec && A > 0.15f) { const FVector2D R0 = DP(X, Y), R1 = DP(X + W, Y + H); UiRec->Add(FString::Printf(TEXT("n\t%.1f\t%.1f\t%.1f\t%.1f\t%s"), R0.X, R0.Y, R1.X, R1.Y, *Px98(Part))); } return; } DNine(C, Px98(Part), X, Y, W, H, S, FLinearColor(1, 1, 1, A)); }
void UPFFlow::CPart(UCanvas* C, const TCHAR* Part, float X, float Y, float S, FLinearColor Tint)
{
	const FString P = Px98(Part);
	if (UTexture2D* T = GetTex(P)) { const float Ex = S * MU, Rd = FMath::Max(1.f, FMath::RoundToFloat(Ex)), K = FMath::Abs(Rd - Ex) / Ex > 0.13f ? Ex : Rd; const FVector2D P0 = DP(X, Y); Tex(C, P, P0.X, P0.Y, T->GetSizeX() * K, T->GetSizeY() * K, Tint); }
}
void UPFFlow::CIcon(UCanvas* C, const TCHAR* Icon, float X, float Y, float W, float H, float A) { DTexFit(C, Ic98(Icon), X, Y, W, H, FLinearColor(1, 1, 1, A)); }

void UPFFlow::CWin(UCanvas* C, float X, float Y, float W, float H, const FString& Title, bool bHero, float A)
{
	DBox(C, X + 6, Y + 8, W, H, PFHex(0x020512, 0.38f * A));
	if (bHero && W < 520.f && Photo29()) { const FVector2D M29 = DP(X + W * 0.5f, Y + H * 0.5f); Glow29(C, TEXT("glow"), M29.X, M29.Y, W * MU * 1.75f, H * MU * 1.95f, FLinearColor(1.f, 0.66f, 0.18f) * (A * (0.85f + 0.15f * FMath::Sin(Time * 3.2f))), true); }   // v0.29: the one chosen stands in a warm light
	CNine(C, bHero ? TEXT("hero") : TEXT("win"), X, Y, W, H, A);
	if (Title.IsEmpty()) return;
	const float Tw = FMath::Min(W - 80.f, CPxW(Title, 1.5f) + 110.f);
	CNine(C, TEXT("tab"), X + (W - Tw) * 0.5f, Y - 18, Tw, 51, A);
	CPx(C, Title, X + W * 0.5f, Y - 5, 1.5f, EPFAlign::Center, !bHero, Tw - 70, A);
}

// the old names of v0.12 stand for the new boxes
void UPFFlow::CPan(UCanvas* C, const TCHAR* Style, float X, float Y, float W, float H, float A)
{
	const FString S(Style);
	if (S == TEXT("btn") || S == TEXT("btn_sel") || S == TEXT("sel")) CNine(C, Style, X, Y, W, H, A);
	else if (S == TEXT("pan_paper")) CNine(C, TEXT("paper"), X, Y, W, H, A);
	else CWin(C, X, Y, W, H, FString(), false, A);
}
void UPFFlow::CRow(UCanvas* C, float X, float Y, float W, float H, bool bSel, float A) { CNine(C, bSel ? TEXT("btn_sel") : TEXT("row"), X, Y, W, H, A); }

void UPFFlow::CMeter(UCanvas* C, float X, float Y, float W, float H, float F, uint32 Col)
{
	CNine(C, TEXT("track"), X, Y, W, H, 1.f, H < 20 ? 2.f : 3.f);
	const float B = H < 20 ? 4.f : 6.f, Iw = (W - 2 * B) * FMath::Clamp(F, 0.f, 1.f);
	if (Iw <= 0.f) return;
	DBox(C, X + B, Y + B, Iw, H - 2 * B, PFHex(Col)); DBox(C, X + B, Y + B, Iw, (H - 2 * B) * 0.35f, FLinearColor(1, 1, 1, 0.28f));
}

void UPFFlow::CTag(UCanvas* C, int32 Role, float X, float Y, float H)
{
	static const TCHAR* N[4] = { TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") }; static const uint32 Col[4] = { 0x2E7D3A, 0x2D5AA8, 0x9A7A12, 0xA8222E };
	Role = FMath::Clamp(Role, 0, 3); const float W = H * 1.5f;
	DBox(C, X, Y, W, H, PFHex(0x050A1E)); DBox(C, X + 2, Y + 2, W - 4, H - 4, PFHex(Col[Role])); DBox(C, X + 2, Y + 2, W - 4, (H - 4) * 0.4f, FLinearColor(1, 1, 1, 0.14f));
	CTxV(C, N[Role], X + W * 0.5f, Y, H, H * 0.78f, FLinearColor::White, EPFAlign::Center);
}

void UPFFlow::CRibbon(UCanvas* C, const FString& S, int32 Tint, float Cx, float Y, float W, float A, float Size)
{
	static const TCHAR* R[4] = { TEXT("rib_gold"), TEXT("rib_red"), TEXT("rib_blue"), TEXT("rib_grey") };
	const float Tw = FMath::Max(W, CPxW(S.ToUpper(), Size) + 170.f);
	CNine(C, R[FMath::Clamp(Tint, 0, 3)], Cx - Tw * 0.5f, Y, Tw, 90, A);
	CPx(C, S, Cx, Y + 37.5f - 8.5f * Size, Size, EPFAlign::Center, true, Tw - 150, A);
}

// ------------------------------------------------------------------------------------------------ backdrops
void UPFFlow::CBg(UCanvas* C, const FString& Scene, float Scrim)
{
	BeginLayout(C);
	if (Photo29() && Scene != TEXT("album")) { const FString Ph = PhotoOf29(Scene); if (!Ph.IsEmpty() && PhotoDraw29(C, Ph, Scene.IsEmpty() ? 0.45f : Scrim)) return; }   // v0.29
	if (Scene.IsEmpty())
	{
		// the workshop: the sheets' own blueprint grid
		Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x071030));
		const float St = 60.f * MU;
		for (float X = FMath::Fmod(OX, St); X < C->ClipX; X += St) Box(C, FMath::RoundToFloat(X), 0, FMath::Max(1.f, 2 * MU), C->ClipY, PFHex(0x1F3FB8, 0.20f));
		for (float Y = FMath::Fmod(OY, St); Y < C->ClipY; Y += St) Box(C, 0, FMath::RoundToFloat(Y), C->ClipX, FMath::Max(1.f, 2 * MU), PFHex(0x1F3FB8, 0.20f));
		return;
	}
	if (Scene.StartsWith(TEXT("ui2/")))
	{
		// v0.17 -pfui2: the owner's 1998 backgrounds at their own 640x360 pixels, whole pixels on screen (x3 at 1080p, x4 at 1440p)
		Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E));
		if (UTexture2D* T = GetTex(FString::Printf(TEXT("GameData/UI/c98/ui2/bg/%s.png#n"), *Scene.Mid(4))))
		{
			const float K = FMath::Max(C->ClipX / T->GetSizeX(), C->ClipY / T->GetSizeY());   // fills the screen; whole pixels on 16:9
			const float W = T->GetSizeX() * K, H = T->GetSizeY() * K;
			TexUV(C, T, FMath::RoundToFloat((C->ClipX - W) * 0.5f), FMath::RoundToFloat((C->ClipY - H) * 0.5f), W, H, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor::White);
			LifeDraw(C, Scene.Mid(4), FMath::RoundToFloat((C->ClipX - W) * 0.5f), FMath::RoundToFloat((C->ClipY - H) * 0.5f), K);   // v0.21.4
		}
		if (Scrim > 0.f) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, Scrim));
		return;
	}
	if (Scene == TEXT("album"))
	{
		if (!Photo29() || !PhotoDraw29(C, TEXT("shop"), 0.35f)) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x0A1230)); CNine(C, TEXT("paper"), 36, 112, 1848, 896);
		DBox(C, 958, 115, 4, 890, PFHex(0xB9AF96, 0.5f)); for (int32 i = 0; i < 10; ++i) { DBox(C, 958 - (i + 1) * 5, 115, 5, 890, PFHex(0x6E6450, 0.10f * (1 - i / 10.f))); DBox(C, 962 + i * 5, 115, 5, 890, PFHex(0x6E6450, 0.07f * (1 - i / 10.f))); }
		const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E }; for (int32 i = 0; i < 3; ++i) { DBox(C, 42 + i * 6, 118, 6, 884, PFHex(Tri[i])); DBox(C, 1860 + i * 6, 118, 6, 884, PFHex(Tri[i])); }
		return;
	}
	const FString P = FString::Printf(TEXT("GameData/UI/c98/bg/%s.jpg"), *Scene);
	// four scenes stay in memory (14 MB each); the one longest out of use goes
	if (BgUse.Num() == 0 || BgUse.Last() != P) { BgUse.Remove(P); BgUse.Add(P); while (BgUse.Num() > 4) { TexCache.Remove(BgUse[0]); BgUse.RemoveAt(0); } }
	Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E));
	if (UTexture2D* T = GetTex(P))
	{
		// 2560 x 1358: one to one at 1440p, the last 82 rows are the hint bar; other shapes of screen are filled the same way
		const float K = FMath::Max(C->ClipX / T->GetSizeX(), C->ClipY * (1360.f / 1440.f) / T->GetSizeY()), W = T->GetSizeX() * K, H = T->GetSizeY() * K;
		TexUV(C, T, FMath::RoundToFloat((C->ClipX - W) * 0.5f), 0, W, H, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor::White);
	}
	if (Scrim > 0.f) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, Scrim));
}
void UPFFlow::CBack(UCanvas* C, bool bAlbum, bool) { CBg(C, bAlbum ? TEXT("album") : TEXT("2003"), bAlbum ? 0.f : 0.5f); }

// ------------------------------------------------------------------------------------------------ kits
void UPFFlow::CKitPic(UCanvas* C, const FPFKit& K, float X, float Y, float H, float A, bool bShirt)
{
	UTexture2D* T = GetTex(Ic98(TEXT("kit_shirt"))); if (!T) return;
	const float W = H * T->GetSizeX() / T->GetSizeY();
	if (bShirt)   // v0.19.5: the shirt alone (H: its height), for a man on the tactics board
	{
		const float S = H / 146.f; const FVector2D Q0 = DP(X, Y);
		auto Q = [&](const TCHAR* N, const FLinearColor& Col) { if (UTexture2D* Tq = GetTex(Ic98(N))) TexUV(C, Tq, Q0.X, Q0.Y, 206 * S * MU, H * MU, 12, 23, 218, 169, Col); };
		Q(TEXT("kit_shirt"), PFKitCol(K.Shirt, A)); if (K.Pattern > 0) Q(K.Pattern == 1 ? TEXT("kit_stripes") : K.Pattern == 2 ? TEXT("kit_hoops") : TEXT("kit_halves"), PFKitCol(K.Trim, A));
		Q(TEXT("kit_trim"), PFKitCol(K.Trim, A)); Q(TEXT("kit_line"), FLinearColor(1, 1, 1, A));
		return;
	}
	auto P = [&](const TCHAR* N, const FLinearColor& Col) { DTex(C, Ic98(N), X, Y, W, H, PFKitCol(Col, A)); };
	P(TEXT("kit_shirt"), K.Shirt);
	if (K.Pattern > 0) P(K.Pattern == 1 ? TEXT("kit_stripes") : K.Pattern == 2 ? TEXT("kit_hoops") : TEXT("kit_halves"), K.Trim);
	P(TEXT("kit_trim"), K.Trim); P(TEXT("kit_shorts"), K.Shorts); P(TEXT("kit_socks"), K.Socks);
	DTex(C, Ic98(TEXT("kit_line")), X, Y, W, H, FLinearColor(1, 1, 1, A));
}

// the back of a shirt: name and number in the trim colour
void UPFFlow::CShirtBack(UCanvas* C, const FPFKit& K, const FString& Name, int32 No, float X, float Y, float W)
{
	UTexture2D* T = GetTex(Ic98(TEXT("kit_shirt"))); if (!T) return;
	const float Tw = T->GetSizeX(), U1 = 222.f, V1 = 176.f, H = W * V1 / U1; const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H); (void)Tw;
	auto P = [&](const TCHAR* N, const FLinearColor& Col) { if (UTexture2D* Q = GetTex(Ic98(N))) TexUV(C, Q, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, 0, 0, U1, V1, PFKitCol(Col)); };
	P(TEXT("kit_shirt"), K.Shirt); if (K.Pattern > 0) P(K.Pattern == 1 ? TEXT("kit_stripes") : K.Pattern == 2 ? TEXT("kit_hoops") : TEXT("kit_halves"), K.Trim); P(TEXT("kit_trim"), K.Trim);
	if (UTexture2D* L = GetTex(Ic98(TEXT("kit_line")))) TexUV(C, L, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, 0, 0, U1, V1, FLinearColor::White);
	const float Ls = K.Shirt.R * 0.3f + K.Shirt.G * 0.59f + K.Shirt.B * 0.11f; const FLinearColor Ink = K.Pattern == 0 && FMath::Abs(Ls - (K.Trim.R * 0.3f + K.Trim.G * 0.59f + K.Trim.B * 0.11f)) > 0.3f ? PFKitCol(K.Trim) : Ls > 0.55f ? PFHex(0x0A1230) : FLinearColor::White;
	const float Cx = X + W * 115.f / U1;
	CTxV(C, PFWorld::FitName(Name.ToUpper(), 15), Cx, Y + H * 0.30f, H * 0.15f, H * 0.15f, Ink, EPFAlign::Center, false, W * 0.40f, K.Pattern ? 2.f : 0.f);
	CTxV(C, FString::FromInt(No), Cx, Y + H * 0.47f, H * 0.36f, H * 0.46f, Ink, EPFAlign::Center, true, W * 0.40f, K.Pattern ? 3.f : 0.f);
}

// ------------------------------------------------------------------------------------------------ lists
void UPFFlow::CList(UCanvas* C, TArray<FPFMenuItem>& Items, int32* S, float X, float Y, float W, float RowH, float Gap, int32 Shown)
{
	const int32 N = Items.Num(), First = FMath::Clamp(*S - Shown / 2, 0, FMath::Max(0, N - Shown));
	for (int32 k = 0; k < Shown && First + k < N; ++k)
	{
		const int32 i = First + k; const FPFMenuItem& It = Items[i]; const bool bSel = i == *S; const float Ry = Y + k * (RowH + Gap);
		CRow(C, X, Ry, W, RowH, bSel, It.bEnabled ? 1.f : 0.45f);
		Hot(X, Ry, W, RowH, S, i, It.OnSelect ? 'A' : 0);
		const float Fs = RowH * 0.56f; float ValW = 0.f;
		if (It.Slider >= 0.f)
		{
			const float Sw = W * 0.42f, Sx = X + W - Sw - 84;
			CMeter(C, Sx, Ry + RowH * 0.5f - 10, Sw, 20, It.Slider, 0xF6B91C); CPart(C, TEXT("knob"), Sx + 4 + (Sw - 8) * FMath::Clamp(It.Slider, 0.f, 1.f) - 19, Ry + RowH * 0.5f - 17, 2.f);
			if (It.Value) CTxV(C, It.Value(), X + W - 18, Ry, RowH, Fs, FLinearColor::White, EPFAlign::Right);
			Hot(Sx - 30, Ry, 30 + Sw * 0.5f, RowH, S, i, '<'); Hot(Sx + Sw * 0.5f, Ry, Sw * 0.5f + 30, RowH, S, i, '>');
			ValW = Sw + 110;
		}
		else if (It.Value)
		{
			const FString V = It.Value(); const float Mw = W * 0.56f; ValW = FMath::Min(Mw, CMeasure(V, Fs)) + 40; float Vr = X + W - 22;
			if (It.OnChange && bSel) { CTxV(C, TEXT(">"), Vr, Ry, RowH, Fs, PFHex(0xFFD23C), EPFAlign::Right); Vr -= 30; ValW += 64; }
			CTxV(C, V, Vr, Ry, RowH, Fs, bSel ? PFHex(0xFFE680) : PFHex(0xFFD23C), EPFAlign::Right, false, Mw);
			if (It.OnChange && bSel) CTxV(C, TEXT("<"), X + W - ValW + 12, Ry, RowH, Fs, PFHex(0xFFD23C), EPFAlign::Right);
			if (It.OnChange) { Hot(X + W * 0.42f, Ry, W * 0.29f, RowH, S, i, '<'); Hot(X + W * 0.71f, Ry, W * 0.29f, RowH, S, i, '>'); }
		}
		float Lx = X + 22;
		if (!It.Icon.IsEmpty()) { if (It.Icon.StartsWith(TEXT("#"))) { DBox(C, Lx, Ry + RowH * 0.2f, RowH * 0.9f, RowH * 0.6f, FLinearColor::White); DBox(C, Lx + 2, Ry + RowH * 0.2f + 2, RowH * 0.9f - 4, RowH * 0.6f - 4, PFKitCol(PFWorld::Hex(It.Icon.Mid(1)))); Lx += RowH * 0.9f + 14; } else { const FVector2D P = DP(Lx, Ry + RowH * 0.16f); BadgeFit(C, It.Icon, P.X, P.Y, RowH * MU, RowH * 0.68f * MU); Lx += RowH + 12; } }
		CTxV(C, It.Label, Lx, Ry, RowH, Fs, FLinearColor::White, EPFAlign::Left, false, X + W - Lx - ValW - 10);
	}
	if (N > Shown) { const float Th = Shown * (RowH + Gap) - Gap; DBox(C, X + W + 6, Y, 8, Th, PFHex(0x050A1E, 0.7f)); DBox(C, X + W + 7, Y + Th * First / N, 6, Th * Shown / N, PFHex(0xF6B91C)); }
}

// ------------------------------------------------------------------------------------------------ rain, snow and fog over the match (a picture only: the ball doesn't change)
void UPFFlow::CWeather(UCanvas* C, int32 Wx)
{
	if (Wx <= 0) return;
	const float W = C->ClipX, H = C->ClipY, T = Time;
	if (Wx == 3)
	{
		for (int32 i = 0; i < 12; ++i) { const float Y = H * i / 12.f; Box(C, 0, Y, W, H / 12.f + 1, PFHex(0xC4CCD8, 0.15f + 0.07f * FMath::Sin(T * 0.25f + i * 0.9f))); }
		return;
	}
	if (Wx == 1 || Wx == 4) Box(C, 0, 0, W, H, PFHex(0x16243C, 0.16f));
	if (Wx == 4) return;
	const int32 N = Wx == 1 ? 170 : 190;
	for (int32 i = 0; i < N; ++i)
	{
		const uint32 R = GetTypeHash(i * 7919 + 13); const float Fx = (R % 10007) / 10007.f, Sp = 0.7f + ((R >> 14) % 100) / 160.f, Fy = ((R >> 8) % 9973) / 9973.f;
		if (Wx == 1)
		{
			const float Y = FMath::Frac(Fy + T * 1.9f * Sp) * 1.15f - 0.1f, X = FMath::Frac(Fx + T * 0.16f) * 1.1f, L = H * 0.035f * Sp;
			FCanvasLineItem Ln(FVector2D(X * W, Y * H), FVector2D(X * W + L * 0.22f, Y * H + L)); Ln.SetColor(PFHex(0xCFE0F4, 0.34f)); Ln.LineThickness = FMath::Max(1.f, 1.5f * U); C->DrawItem(Ln);
		}
		else
		{
			const float Y = FMath::Frac(Fy + T * 0.16f * Sp) * 1.06f - 0.03f, X = FMath::Frac(Fx + 0.012f * FMath::Sin(T * 1.1f + i) + T * 0.015f), Q = FMath::RoundToFloat((2 + (R >> 20) % 3) * 1.6f * U);
			Box(C, FMath::RoundToFloat(X * W), FMath::RoundToFloat(Y * H), Q, Q, FLinearColor(1, 1, 1, 0.85f));
		}
	}
}

// ------------------------------------------------------------------------------------------------ the host towns
const TArray<FPFVenue>& UPFFlow::Venues()
{
	static TArray<FPFVenue> V;
	if (V.Num()) return V;
	if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/c98/venues.json")))
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (J->TryGetArrayField(TEXT("venues"), A))
			for (const TSharedPtr<FJsonValue>& X : *A)
			{
				const TSharedPtr<FJsonObject>* O = nullptr; if (!X->TryGetObject(O)) continue;
				FPFVenue N; (*O)->TryGetStringField(TEXT("id"), N.Id); (*O)->TryGetStringField(TEXT("town"), N.Town);
				static const TCHAR* L[4] = { TEXT("day"), TEXT("evening"), TEXT("night"), TEXT("cloud") };
				for (int32 i = 0; i < 4; ++i) (*O)->TryGetStringArrayField(L[i], N.Scene[i]);
				if (!N.Id.IsEmpty() && N.Scene[0].Num()) V.Add(N);
			}
	}
	if (!V.Num()) { FPFVenue N; N.Id = TEXT("saint-denis"); N.Town = TEXT("SAINT-DENIS"); for (TArray<FString>& S : N.Scene) S.Add(TEXT("2005")); V.Add(N); }
	return V;
}

FString UPFFlow::VenueScene(int32 Venue, int32 Light, int32 Wx)
{
	const TArray<FPFVenue>& V = Venues(); Venue = ((Venue % V.Num()) + V.Num()) % V.Num();
	if (Photo29()) return FString::Printf(TEXT("ph/v_%s/%d/%d"), *V[Venue].Id, FMath::Clamp(Light, 0, 2), Wx);   // v0.29: the town's own ground
	// v0.20 (play test: LIGHT: AFTERNOON over a black sky and floodlights): by day, rain and snow fall on the town's own ground under cloud
	static const bool bDayWx = PF::Ship(TEXT("daywx20")); if (bDayWx && Light == 0 && (Wx == 1 || Wx == 2) && V[Venue].Scene[3].Num()) return V[Venue].Scene[3][(FriendlyHome + FriendlyAway) % V[Venue].Scene[3].Num()];
	if (Wx == 1) return V[Venue].Id == TEXT("marseille") ? TEXT("1991") : TEXT("2021");
	if (Wx == 2) return TEXT("2022");
	if (Wx == 3) return TEXT("2023");
	const TArray<FString>& S = V[Venue].Scene[Wx == 4 ? 3 : FMath::Clamp(Light, 0, 2)]; const TArray<FString>& D = V[Venue].Scene[0];
	return S.Num() ? S[(FriendlyHome + FriendlyAway) % S.Num()] : D[0];      // some grounds have several pictures for a light: the pairing picks
}

static int32 LightOf(const FString& Stage) { return Stage == TEXT("Sunset") ? 1 : Stage.StartsWith(TEXT("Floodlit")) ? 2 : 0; }
FString UPFFlow::MatchScene(const FPFMatchSetup& S) { const int32 i = Venues().IndexOfByPredicate([&S](const FPFVenue& V) { return V.Id == S.Venue; }); return VenueScene(FMath::Max(0, i), LightOf(S.Stage), S.Weather); }
FString UPFFlow::PlaceLine(const FPFMatchSetup& S)
{
	static const TCHAR* L[3] = { TEXT("AFTERNOON"), TEXT("EVENING"), TEXT("FLOODLIGHTS") }; static const TCHAR* Wn[5] = { TEXT(""), TEXT("  -  RAIN"), TEXT("  -  SNOW"), TEXT("  -  FOG"), TEXT("  -  OVERCAST") };
	return FString(L[LightOf(S.Stage)]) + Wn[FMath::Clamp(S.Weather, 0, 4)];
}

// ------------------------------------------------------------------------------------------------ typing: a keyboard on screen that also takes a real one
static const TCHAR* KeyRows[5] = { TEXT("1234567890-'"), TEXT("ABCDEFGHIJKL"), TEXT("MNOPQRSTUVWX"), TEXT("YZÉÈÊÀÂÇÔÎÛÜ"), TEXT("abcdefghijkl") };
static const FString& TypeKeys() { static const FString K = FString(TEXT("1234567890-'ABCDEFGHIJKLMNOPQRSTUVWXYZ.&ÉÈÇÑÖÜ")) + TEXT("abcdefghijklmnopqrstuvwxyz,/éèçñöü"); return K; }
void UPFFlow::AskText(const FString& Title, const FString& Now, int32 Max, TFunction<void(const FString&)> Done) { (void)KeyRows; bTyping = true; TypeTitle = Title; TypeText = Now; TypeMax = Max; TypeSel = 12; TypeDone = Done; }

void UPFFlow::TickTyping(const FPFPadState& Pad)
{
	const FString& K = TypeKeys(); const int32 N = K.Len(), Cols = 12;   // after the letters: SPACE, DELETE, CANCEL, OK
	auto Fin = [this](bool bOk) { bTyping = false; TFunction<void(const FString&)> D = TypeDone; TypeDone = nullptr; const FString T = TypeText.TrimStartAndEnd(); PlaySfx(TEXT("ui_select"), 0.6f); if (bOk && D) D(T); };
	if (Pad.Typed.Num()) { for (TCHAR Ch : Pad.Typed) if (TypeText.Len() < TypeMax && Ch >= 32) TypeText.AppendChar(Ch); PlaySfx(TEXT("ui_move"), 0.4f); return; }
	if (Pad.pBackspace) { if (TypeText.Len()) TypeText.LeftChopInline(1); return; }
	if (Pad.pEsc) { Fin(false); return; }
	if (Pad.pEnter) { Fin(true); return; }
	if (Pad.bKeyUsed && !Pad.pUp && !Pad.pDown && !Pad.pLeft && !Pad.pRight) return;
	const int32 Was = TypeSel;
	if (Pad.pRight) TypeSel = TypeSel >= N ? FMath::Min(N + 3, TypeSel + 1) : FMath::Min(N - 1, TypeSel + 1);
	if (Pad.pLeft) TypeSel = TypeSel > N ? TypeSel - 1 : TypeSel == N ? N - 1 : FMath::Max(0, TypeSel - 1);
	if (Pad.pDown && TypeSel < N) TypeSel = TypeSel + Cols < N ? TypeSel + Cols : N + FMath::Min(3, (TypeSel % Cols) / 3);
	if (Pad.pUp) TypeSel = TypeSel >= N ? FMath::Min(N - 1, (N - 1) / Cols * Cols + (TypeSel - N) * 3) : FMath::Max(TypeSel - Cols, TypeSel % Cols);
	if (TypeSel != Was) PlaySfx(TEXT("ui_move"), 0.4f);
	if (Pad.pX || (Pad.pA && TypeSel == N + 1)) { if (TypeText.Len()) TypeText.LeftChopInline(1); PlaySfx(TEXT("ui_move"), 0.4f); }
	else if (Pad.pB || (Pad.pA && TypeSel == N + 2)) Fin(false);
	else if (Pad.pStart || (Pad.pA && TypeSel == N + 3)) Fin(true);
	else if (Pad.pA && TypeText.Len() < TypeMax) { TypeText.AppendChar(TypeSel == N ? TEXT(' ') : K[FMath::Clamp(TypeSel, 0, N - 1)]); PlaySfx(TEXT("ui_move"), 0.5f); }
}

void UPFFlow::DrawTyping(UCanvas* C)
{
	Hots.Reset(); Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 0.86f));
	CWin(C, 420, 190, 1080, 744, TypeTitle, true);
	CNine(C, TEXT("slot"), 470, 250, 980, 78); CTxV(C, TypeText + (FMath::Fmod(Time, 0.8f) < 0.45f ? TEXT("_") : TEXT(" ")), 496, 250, 78, 48, FLinearColor::White, EPFAlign::Left, false, 800);
	CTxV(C, FString::Printf(TEXT("%d / %d"), TypeText.Len(), TypeMax), 1430, 250, 78, 28, PFHex(0xA9B0D0), EPFAlign::Right);
	const FString& K = TypeKeys(); const int32 N = K.Len();
	for (int32 i = 0; i < N; ++i)
	{
		const float X = 474 + (i % 12) * 81.5f, Y = 350 + (i / 12) * 60; CNine(C, i == TypeSel ? TEXT("btn_sel") : TEXT("btn"), X, Y, 76, 54); Hot(X, Y, 76, 54, &TypeSel, i);
		CTxV(C, K.Mid(i, 1), X + 38, Y, 54, 34, i == TypeSel ? FLinearColor::White : PFHex(0xF4F1E6), EPFAlign::Center);
	}
	static const TCHAR* L[4] = { TEXT("SPACE"), TEXT("DELETE"), TEXT("CANCEL"), TEXT("OK") };
	for (int32 i = 0; i < 4; ++i) { const float X = 474 + i * 245, Y = 794; CNine(C, TypeSel == N + i ? TEXT("btn_sel") : TEXT("btn"), X, Y, 236, 66); Hot(X, Y, 236, 66, &TypeSel, N + i); CTxV(C, L[i], X + 118, Y, 66, 36, TypeSel == N + i ? FLinearColor::White : PFHex(0xF4F1E6), EPFAlign::Center, true); }
	CTxV(C, TEXT("Type on the keyboard, or pick letters. Enter = OK, Esc = cancel."), 960, 872, 30, 24, PFHex(0xA9B0D0), EPFAlign::Center);
}
