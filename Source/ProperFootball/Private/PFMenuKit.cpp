// Proper Football v0.11 - the ISS Deluxe style menu kit: the owner's NOV 28 UI art (GameData/UI/nov28, built by
// Tools/ui/build_menu_kit.py) drawn on the HUD canvas. 9-slice frames, the 5x7 pixel alphabet, gold title glyphs,
// cyan P1 selector, button-hint bar, ticker. Everything takes design units on a 1920x1080 grid (BeginLayout).
#include "PFFlow.h"
#include "PFCore.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"

namespace
{
	FString KitPath(const FString& Name) { return Name.Contains(TEXT("/")) ? Name : FString::Printf(TEXT("GameData/UI/nov28/%s.png"), *Name); }
	float Rn(float V) { return FMath::RoundToFloat(V); }
}

void UPFFlow::BeginLayout(UCanvas* C)
{
	MU = FMath::Min(C->ClipY / 1080.f, C->ClipX / 1920.f);
	OX = Rn((C->ClipX - 1920.f * MU) * 0.5f);
	OY = Rn((C->ClipY - 1080.f * MU) * 0.5f);
	if (!FontPix.Tex) { FontPix.Load(TEXT("pix")); if (FontPix.Tex) Keep.Add(FontPix.Tex); }
	if (!FontDisp.Tex) { FontDisp.Load(TEXT("disp")); if (FontDisp.Tex) Keep.Add(FontDisp.Tex); }
	if (!FontCond.Tex) { FontCond.Load(TEXT("cond")); if (FontCond.Tex) Keep.Add(FontCond.Tex); }
	if (!FontPx.Tex) { FontPx.Load(TEXT("px98")); if (FontPx.Tex) Keep.Add(FontPx.Tex); }
	if (!FontPxW.Tex) { FontPxW.Load(TEXT("px98w")); if (FontPxW.Tex) Keep.Add(FontPxW.Tex); }
	if (!FontGold.Tex) { FontGold.Load(TEXT("gold")); if (FontGold.Tex) Keep.Add(FontGold.Tex); }
}

const FPFNine* UPFFlow::Nine(const FString& Name)
{
	if (!bKitLoaded)
	{
		bKitLoaded = true;
		for (const TCHAR* KitFile : { TEXT("GameData/UI/nov28/kit.json"), TEXT("GameData/UI/coupe/kit.json"), TEXT("GameData/UI/c98/kit.json"), TEXT("GameData/UI/c98/ui2/kit.json") })   // v0.12: the COUPE 98 boxes are keyed by full path
		if (TSharedPtr<FJsonObject> J = PF::LoadJson(KitFile))
			for (const auto& KV : J->Values)
			{
				const TSharedPtr<FJsonObject>& O = KV.Value->AsObject();
				if (!O.IsValid()) continue;
				FPFNine N;
				const TArray<TSharedPtr<FJsonValue>>* A;
				if (O->TryGetArrayField(TEXT("m"), A) && A->Num() == 4) { N.L = (*A)[0]->AsNumber(); N.T = (*A)[1]->AsNumber(); N.R = (*A)[2]->AsNumber(); N.B = (*A)[3]->AsNumber(); }
				N.bTile = O->HasField(TEXT("tile")) && O->GetNumberField(TEXT("tile")) > 0;
				if (O->TryGetArrayField(TEXT("seg"), A) && A->Num() == 2) { N.SegA = (*A)[0]->AsNumber(); N.SegB = (*A)[1]->AsNumber(); }
				if (O->TryGetArrayField(TEXT("orn"), A) && A->Num() == 4) N.Orn = FVector4f((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber(), (*A)[3]->AsNumber());
				if (O->TryGetArrayField(TEXT("ornb"), A) && A->Num() == 4) N.OrnB = FVector4f((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber(), (*A)[3]->AsNumber());
				Nines.Add(FString(*KV.Key), N);
			}
	}
	return Nines.Find(Name);
}

// ------------------------------------------------------------------------------------------------ text
float UPFFlow::QScale(const FPFFont& F, float ScaleU) const
{
	if (F.Pixel > 0) return FMath::Max(1.f, FMath::RoundToFloat(ScaleU * F.Pixel));
	if (F.bSmooth) return ScaleU;
	return FMath::Max(1.f, FMath::RoundToFloat(ScaleU * 2.f)) / 2.f;   // half-pixel steps keep glyphs crisp
}

const FPFFont& UPFFlow::FontOf(EPFFont F) const
{
	switch (F)
	{
	case EPFFont::Gold: return FontGold.Tex ? FontGold : FontScore;
	case EPFFont::Body: return FontSquad;
	case EPFFont::Score: return FontScore;
	default: return FontPix.Tex ? FontPix : FontSquad;
	}
}

TArray<FString>* UPFFlow::UiRec = nullptr;
void UPFFlow::TextFont(UCanvas* C, const FPFFont& F, const FString& S, float X, float Y, float ScaleU, FLinearColor Col, EPFAlign Align, float Xk)
{
	if (!F.Tex) { C->SetDrawColor(Col.ToFColor(true)); C->DrawText(GEngine->GetMediumFont(), S, X, Y, ScaleU, ScaleU); return; }
	const float Sc = QScale(F, ScaleU);
	const float W = F.Measure(S, Sc) * Xk;
	float Cx = Align == EPFAlign::Center ? X - W * 0.5f : Align == EPFAlign::Right ? X - W : X;
	Cx = FMath::RoundToFloat(Cx); Y = FMath::RoundToFloat(Y);
	if (UiRec && Col.A > 0.15f && !S.TrimStartAndEnd().IsEmpty()) UiRec->Add(FString::Printf(TEXT("t\t%.1f\t%.1f\t%.1f\t%.1f\t%d\t%.2f\t%.2f\t%d\t%s"), Cx, Y + F.Line * Sc * (F.Pixel > 0 ? 0.1f : 0.19f), Cx + W, Y + F.Line * Sc * (F.Pixel > 0 ? 0.75f : 0.80f), (int32)Align, Sc / FMath::Max(0.01f, ScaleU), Xk, F.Pixel, *S));
	for (TCHAR Ch : S)
	{
		if (Ch == ' ') { Cx += F.Space * Sc * Xk; continue; }
		const FPFFont::FGlyph* G = F.Glyphs.Find((int32)Ch);
		if (!G) G = F.Glyphs.Find((int32)FChar::ToUpper(Ch));
		if (!G) { Cx += F.Space * Sc * Xk; continue; }
		FCanvasTileItem T(FVector2D(Cx - G->InkX * Sc * Xk, Y), F.Tex->GetResource(), FVector2D(G->W * Sc * Xk, G->H * Sc),
			FVector2D(G->X / F.Sheet.X, G->Y / F.Sheet.Y), FVector2D((G->X + G->W) / F.Sheet.X, (G->Y + G->H) / F.Sheet.Y), Col);
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
		Cx += (G->Adv + 1) * Sc * Xk;
	}
}

void UPFFlow::DText(UCanvas* C, const FString& S, float X, float Y, float Size, FLinearColor Col, EPFAlign Align, EPFFont F)
{
	TextFont(C, FontOf(F), S, OX + X * MU, OY + Y * MU, Size * MU, Col, Align);
}

float UPFFlow::DMeasure(const FString& S, float Size, EPFFont F) const
{
	const FPFFont& Fo = FontOf(F);
	return Fo.Measure(S, QScale(Fo, Size * MU)) / FMath::Max(MU, 0.01f);
}

float UPFFlow::DLineH(float Size, EPFFont F) const
{
	const FPFFont& Fo = FontOf(F);
	// the pixel alphabet's cell is 11 texels: 7 rows of face inside a 1-texel outline, a shadow row and a descender row
	const float Lines = Fo.Pixel > 0 ? 9.f : (float)Fo.Line;
	return Lines * QScale(Fo, Size * MU) / FMath::Max(MU, 0.01f);
}

void UPFFlow::DTextV(UCanvas* C, const FString& S, float X, float Y, float H, float Size, FLinearColor Col, EPFAlign Align, EPFFont F)
{
	DText(C, S, X, Y + (H - DLineH(Size, F)) * 0.5f, Size, Col, Align, F);
}

void UPFFlow::DTextFit(UCanvas* C, const FString& S, float X, float Y, float H, float MaxW, float Size, FLinearColor Col, EPFAlign Align, EPFFont F)
{
	float Sz = Size;
	while (Sz > 0.3f && DMeasure(S, Sz, F) > MaxW) Sz -= 0.04f;
	FString T = S;
	if (DMeasure(T, Sz, F) > MaxW)
	{
		while (T.Len() > 1 && DMeasure(T + TEXT("."), Sz, F) > MaxW) T.LeftChopInline(1);
		T += TEXT(".");
	}
	DTextV(C, T, X, Y, H, Sz, Col, Align, F);
}

int32 UPFFlow::DTextWrap(UCanvas* C, const FString& S, float X, float Y, float MaxW, float Size, FLinearColor Col, EPFAlign Align, int32 MaxLines, float LineGap)
{
	TArray<FString> Words; S.ParseIntoArray(Words, TEXT(" "));
	TArray<FString> Lines; FString Cur;
	for (const FString& W : Words)
	{
		const FString Try = Cur.IsEmpty() ? W : Cur + TEXT(" ") + W;
		if (!Cur.IsEmpty() && DMeasure(Try, Size) > MaxW) { Lines.Add(Cur); Cur = W; }
		else Cur = Try;
	}
	if (!Cur.IsEmpty()) Lines.Add(Cur);
	const float LH = DLineH(Size) * LineGap;
	int32 N = 0;
	for (int32 i = 0; i < Lines.Num() && i < MaxLines; ++i, ++N)
	{
		FString L = Lines[i];
		if (i == MaxLines - 1 && Lines.Num() > MaxLines) L += TEXT("...");
		if (DMeasure(L, Size) > MaxW) DTextFit(C, L, X, Y + i * LH, DLineH(Size), MaxW, Size, Col, Align);
		else DText(C, L, X, Y + i * LH, Size, Col, Align);
	}
	return N;
}

// ------------------------------------------------------------------------------------------------ images
void UPFFlow::DBox(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col)
{
	const FVector2D A = DP(X, Y), B = DP(X + W, Y + H);
	Box(C, A.X, A.Y, B.X - A.X, B.Y - A.Y, Col);
}

void UPFFlow::DTex(UCanvas* C, const FString& Name, float X, float Y, float W, float H, FLinearColor Tint)
{
	const FVector2D A = DP(X, Y), B = DP(X + W, Y + H);
	Tex(C, KitPath(Name), A.X, A.Y, B.X - A.X, B.Y - A.Y, Tint);
}

void UPFFlow::DTexFit(UCanvas* C, const FString& Name, float X, float Y, float W, float H, FLinearColor Tint)
{
	UTexture2D* T = GetTex(KitPath(Name));
	if (!T) return;
	const float TW = T->GetSizeX(), TH = T->GetSizeY();
	if (TW <= 0 || TH <= 0) return;
	const float Sc = FMath::Min(W / TW, H / TH);
	DTex(C, Name, X + (W - TW * Sc) * 0.5f, Y + (H - TH * Sc) * 0.5f, TW * Sc, TH * Sc, Tint);
}

void UPFFlow::TexUV(UCanvas* C, UTexture2D* T, float X, float Y, float W, float H, float U0, float V0, float U1, float V1, FLinearColor Tint)
{
	if (!T || W < 0.5f || H < 0.5f) return;
	const float TW = T->GetSizeX(), TH = T->GetSizeY();
	FCanvasTileItem It(FVector2D(X, Y), T->GetResource(), FVector2D(W, H), FVector2D(U0 / TW, V0 / TH), FVector2D(U1 / TW, V1 / TH), Tint);
	It.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(It);
}

void UPFFlow::DNine(UCanvas* C, const FString& Name, float X, float Y, float W, float H, float S, FLinearColor Tint)
{
	UTexture2D* T = GetTex(KitPath(Name));
	if (!T) return;
	if (UiRec && Tint.A > 0.15f) { const FVector2D R0 = DP(X, Y), R1 = DP(X + W, Y + H); UiRec->Add(FString::Printf(TEXT("n\t%.1f\t%.1f\t%.1f\t%.1f\t%s"), R0.X, R0.Y, R1.X, R1.Y, *Name)); }
	const FPFNine* N = Nine(Name);
	const float TW = T->GetSizeX(), TH = T->GetSizeY();
	const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H);
	const float X0 = P0.X, Y0 = P0.Y, X1 = P1.X, Y1 = P1.Y, SW = X1 - X0, SH = Y1 - Y0;
	if (!N) { TexUV(C, T, X0, Y0, SW, SH, 0, 0, TW, TH, Tint); return; }
	const float K = S * MU;   // screen pixels per texel at the frame's edges
	float l = Rn(N->L * K), r = Rn(N->R * K), t = Rn(N->T * K), b = Rn(N->B * K);
	if (l + r > SW) { const float F = SW / (l + r); l = Rn(l * F); r = SW - l; }
	if (t + b > SH) { const float F = SH / (t + b); t = Rn(t * F); b = SH - t; }
	const float ML = N->L, MR = TW - N->R, MT = N->T, MB = TH - N->B;
	// corners
	TexUV(C, T, X0, Y0, l, t, 0, 0, ML, MT, Tint);
	TexUV(C, T, X1 - r, Y0, r, t, MR, 0, TW, MT, Tint);
	TexUV(C, T, X0, Y1 - b, l, b, 0, MB, ML, TH, Tint);
	TexUV(C, T, X1 - r, Y1 - b, r, b, MR, MB, TW, TH, Tint);
	// edges: stretched, or a plain segment repeated (keeps a dithered bevel's dots square)
	const float SA = N->SegB > N->SegA ? N->SegA : ML, SB = N->SegB > N->SegA ? N->SegB : MR;
	const float SAV = N->SegB > N->SegA ? N->SegA : MT, SBV = N->SegB > N->SegA ? N->SegB : MB;
	auto HEdge = [&](float Yy, float Hh, float V0, float V1)
	{
		const float Len = (X1 - r) - (X0 + l);
		if (!N->bTile) { TexUV(C, T, X0 + l, Yy, Len, Hh, ML, V0, MR, V1, Tint); return; }
		const float Seg = FMath::Max(4.f, Rn((SB - SA) * K));
		for (float P = 0; P < Len - 0.5f; P += Seg) { const float L2 = FMath::Min(Seg, Len - P); TexUV(C, T, X0 + l + P, Yy, L2, Hh, SA, V0, SA + (SB - SA) * L2 / Seg, V1, Tint); }
	};
	auto VEdge = [&](float Xx, float Ww, float U0, float U1)
	{
		const float Len = (Y1 - b) - (Y0 + t);
		if (!N->bTile) { TexUV(C, T, Xx, Y0 + t, Ww, Len, U0, MT, U1, MB, Tint); return; }
		const float Seg = FMath::Max(4.f, Rn((SBV - SAV) * K));
		for (float P = 0; P < Len - 0.5f; P += Seg) { const float L2 = FMath::Min(Seg, Len - P); TexUV(C, T, Xx, Y0 + t + P, Ww, L2, U0, SAV, U1, SAV + (SBV - SAV) * L2 / Seg, Tint); }
	};
	HEdge(Y0, t, 0, MT); HEdge(Y1 - b, b, MB, TH);
	VEdge(X0, l, 0, ML); VEdge(X1 - r, r, MR, TW);
	TexUV(C, T, X0 + l, Y0 + t, SW - l - r, SH - t - b, ML, MT, MR, MB, Tint);
	// the hi-res frames' centred tabs, once at their own size
	auto Orn = [&](const FVector4f& O, bool bTop)
	{
		if (O.Z <= 0) return;
		const float Ow = Rn(O.Z * K), Oh = Rn(O.W * K);
		if (SW < Ow + l + r + 8) return;
		TexUV(C, T, Rn(X0 + (SW - Ow) * 0.5f), bTop ? Y0 : Y1 - Oh, Ow, Oh, O.X, O.Y, O.X + O.Z, O.Y + O.W, Tint);
	};
	Orn(N->Orn, true); Orn(N->OrnB, false);
}

// ------------------------------------------------------------------------------------------------ widgets
void UPFFlow::DPanel(UCanvas* C, const FString& Style, float X, float Y, float W, float H, const FString& Title, float A)
{
	DNine(C, TEXT("panel_") + Style, X, Y, W, H, 0.4f, FLinearColor(1, 1, 1, A));
	if (!Title.IsEmpty())
	{
		// a section header bar inside the frame, like the reference hub's "Newcastle Statistics" strips
		DNine(C, TEXT("row_header"), X + 26, Y + 26, W - 52, 38, 0.5f, FLinearColor(1, 1, 1, A));
		DTextFit(C, Title, X + 42, Y + 26, 38, W - 84, 0.75f, FLinearColor(1, 1, 1, A));
	}
}

void UPFFlow::DSelector(UCanvas* C, float X, float Y, float W, float H, bool bArrow)
{
	const float Pulse = 0.7f + 0.3f * FMath::Sin(Time * 7.f);
	DNine(C, TEXT("sel_cyan"), X - 5, Y - 5, W + 10, H + 10, 0.5f, FLinearColor(1, 1, 1, Pulse));
	if (bArrow)
	{
		const float Bob = FMath::RoundToFloat(4.f * FMath::Sin(Time * 9.f));
		DTexFit(C, TEXT("arrow_right"), X - 46 + Bob, Y + H * 0.5f - 18, 36, 36);
	}
}

void UPFFlow::DHeader(UCanvas* C, const FString& Title, const FString& Right1, const FString& Right2, const FString& Badge)
{
	DNine(C, TEXT("strip_dither"), -40, 0, 2000, 104, 0.5f);
	DBox(C, -40, 100, 2000, 3, FLinearColor(0.35f, 0.85f, 1.f, 0.9f));
	DBox(C, -40, 103, 2000, 2, FLinearColor(0.02f, 0.03f, 0.1f, 1.f));
	const float TW = FMath::Min(1100.f, DMeasure(Title, 0.5f, EPFFont::Gold) + 150.f);
	DNine(C, TEXT("banner_blue"), 20, 12, TW, 80, 0.25f);
	DTextFit(C, Title, 70, 12, 80, TW - 100, 0.5f, FLinearColor::White, EPFAlign::Left, EPFFont::Gold);
	float RX = 1880;
	if (!Badge.IsEmpty()) { Tex(C, Badge, DP(1800, 14).X, DP(1800, 14).Y, 76 * MU, 76 * MU); RX = 1786; }
	if (!Right1.IsEmpty()) DTextFit(C, Right1, RX, 16, 36, 800, 0.75f, FLinearColor::White, EPFAlign::Right);
	if (!Right2.IsEmpty()) DTextFit(C, Right2, RX, 56, 30, 800, 0.5f, FLinearColor(0.6f, 0.85f, 1.f), EPFAlign::Right);
}

void UPFFlow::DHints(UCanvas* C, const TArray<FString>& Hints)
{
	DBox(C, -40, 1018, 2000, 2, FLinearColor(0.35f, 0.85f, 1.f, 0.9f));
	DNine(C, TEXT("strip_dither"), -40, 1020, 2000, 64, 0.5f);
	float X = 60;
	for (const FString& H : Hints)
	{
		FString Key, Label;
		if (!H.Split(TEXT(":"), &Key, &Label)) { Label = H; }
		const float IY = 1028;
		if (Key == TEXT("A") || Key == TEXT("B") || Key == TEXT("X") || Key == TEXT("Y")) { DTexFit(C, TEXT("pad_") + Key.ToLower(), X, IY, 44, 44); X += 52; }
		else if (Key == TEXT("L") || Key == TEXT("R") || Key == TEXT("ST")) { DTexFit(C, TEXT("pad_") + Key.ToLower(), X, IY + 4, 66, 36); X += 74; }
		else if (Key == TEXT("LR")) { DTexFit(C, TEXT("arrow_l"), X, IY + 6, 22, 32); DTexFit(C, TEXT("arrow_r"), X + 26, IY + 6, 22, 32); X += 56; }
		else if (Key == TEXT("UD")) { DTexFit(C, TEXT("pad_dpad_up"), X, IY, 44, 44); X += 52; }
		DTextV(C, Label, X, 1020, 60, 0.75f, FLinearColor(0.92f, 0.95f, 1.f));
		X += DMeasure(Label, 0.75f) + 56;
	}
}

void UPFFlow::DBar(UCanvas* C, float X, float Y, float W, float H, float Frac, FLinearColor Col, bool bTicks)
{
	DNine(C, TEXT("bar_trough"), X, Y, W, H, FMath::Min(0.25f, H / 80.f));
	const float In = FMath::Max(3.f, H * 0.22f);
	const float IX = X + In * 1.4f, IY = Y + In, IW = W - In * 2.8f, IH = H - In * 2.f;
	DBox(C, IX, IY, IW, IH, FLinearColor(0.02f, 0.03f, 0.1f, 0.9f));
	const float F = FMath::Clamp(Frac, 0.f, 1.f);
	DBox(C, IX, IY, IW * F, IH, Col);
	DBox(C, IX, IY, IW * F, FMath::Max(1.f, IH * 0.3f), FLinearColor(1, 1, 1, 0.28f));   // a lit top edge
	if (bTicks) for (int32 i = 1; i < 10; ++i) DBox(C, IX + IW * i / 10.f - 1, IY, 2, IH, FLinearColor(0.02f, 0.03f, 0.1f, 0.75f));
}

void UPFFlow::DStars(UCanvas* C, int32 N, float X, float Y, float H)
{
	DTex(C, FString::Printf(TEXT("stars_%d"), FMath::Clamp(N, 1, 5)), X, Y, H * 4.5f, H);
}

void UPFFlow::DPos(UCanvas* C, int32 Role, float X, float Y, float H)
{
	static const TCHAR* N[] = { TEXT("pos_gk"), TEXT("pos_df"), TEXT("pos_mf"), TEXT("pos_fw") };
	DTex(C, N[FMath::Clamp(Role, 0, 3)], X, Y, H * 88.f / 72.f, H);
}

void UPFFlow::DTicker(UCanvas* C, float Y, const FString& Label, const FString& Line)
{
	DNine(C, TEXT("row_sub"), -20, Y, 1960, 44, 0.5f);
	const float P = FMath::Max(DMeasure(Line, 0.75f) + 240.f, 1960.f);
	const float Off = FMath::Fmod(Time * 110.f, P);
	DTextV(C, Line, 1920 - Off, Y, 44, 0.75f, FLinearColor(1.f, 0.92f, 0.55f));
	DTextV(C, Line, 1920 - Off - P, Y, 44, 0.75f, FLinearColor(1.f, 0.92f, 0.55f));
	const float LW = DMeasure(Label, 0.75f) + 60;
	DNine(C, TEXT("btn_selected"), -10, Y - 2, LW + 10, 48, 0.4f);
	DTextV(C, Label, 34, Y, 44, 0.75f, FLinearColor::White);
}

void UPFFlow::DrawMenu(UCanvas* C, const FString& Title, TArray<FPFMenuItem>& Items, int32 S, float X, float Y, float W, float RowH, float Gap)
{
	if (!Title.IsEmpty())
	{
		const float TW = FMath::Min(W, DMeasure(Title, 0.75f) + 90);
		DNine(C, TEXT("ribbon_gold"), X - 8, Y - 54, TW, 42, 0.5f);
		DTextV(C, Title, X + 22, Y - 54, 42, 0.75f, FLinearColor::White);
	}
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FPFMenuItem& It = Items[i];
		const float RY = Y + i * (RowH + Gap);
		const bool bSel = i == S;
		const FLinearColor Tint = It.bEnabled ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.6f, 1.f);
		DNine(C, bSel ? TEXT("btn_selected") : TEXT("btn_normal"), X, RY, W, RowH, 0.5f, Tint);
		float LX = X + 34;
		if (!It.Icon.IsEmpty()) { DTexFit(C, It.Icon, LX - 4, RY + 7, RowH - 14, RowH - 14); LX += RowH - 4; }
		const FLinearColor Col = !It.bEnabled ? FLinearColor(0.6f, 0.62f, 0.7f) : bSel ? FLinearColor::White : FLinearColor(0.86f, 0.9f, 1.f);
		const float Size = RowH >= 44 ? 0.75f : 0.6f;
		float ValW = 0;
		if (It.Slider >= 0.f)
		{
			const float SW = FMath::Min(320.f, W * 0.4f), SX = X + W - SW - 30, SY = RY + RowH * 0.5f - 12;
			DNine(C, TEXT("slider_track"), SX, SY, SW, 24, 0.4f);
			DBox(C, SX + 8, SY + 8, (SW - 16) * FMath::Clamp(It.Slider, 0.f, 1.f), 8, FLinearColor(1.f, 0.78f, 0.15f));
			DTexFit(C, TEXT("slider_knob"), SX + 8 + (SW - 16) * FMath::Clamp(It.Slider, 0.f, 1.f) - 12, RY + 6, 24, RowH - 12);
			ValW = SW + 50;
		}
		else if (It.Value)
		{
			const FString V = It.Value();
			const FLinearColor VC = bSel ? FLinearColor(1.f, 0.95f, 0.45f) : FLinearColor(1.f, 0.82f, 0.35f);
			float VX = X + W - 26;
			if (bSel && It.OnChange) { DTexFit(C, TEXT("arrow_r"), VX - 18, RY + RowH * 0.5f - 14, 18, 28); VX -= 28; }
			const float MaxV = W * 0.55f;
			const float VW = FMath::Min(MaxV, DMeasure(V, Size));
			DTextFit(C, V, VX, RY, RowH, MaxV, Size, VC, EPFAlign::Right);
			if (bSel && It.OnChange) DTexFit(C, TEXT("arrow_l"), VX - VW - 30, RY + RowH * 0.5f - 14, 18, 28);
			ValW = VW + (bSel && It.OnChange ? 70 : 30);
		}
		DTextFit(C, It.Label, LX, RY, RowH, X + W - LX - ValW - 20, Size, Col);
		if (bSel) DSelector(C, X, RY, W, RowH);
	}
}
