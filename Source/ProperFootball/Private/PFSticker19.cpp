// v0.19 the sticker's ten layouts for the owner's board (owner: "the cards, the overalls, and their age and position and
// their nationality flags need to be better placed on the card ... It needs to fit better on the stickers and their heads
// and all that. All has to work geometrically"). He marked 2, the left rail, BEST (2026-12-11), with changes: it is the game's
// sticker from v0.18.4. -pfsticker=1..10 picks another (0 is the v0.18 sticker in PFNation.cpp). Every layout is a table of boxes on the sticker's own grid (300 x 400 units, a 4-unit step, a 16-unit
// paper border), and the same table is drawn and checked: -pfstickertest puts every box that lies over the picture against
// every man's head (the opaque pixels of his portrait above the neck) and counts the heads touched and the heads cut.
//
// Where the heads are (all 704 portraits, 280 x 420, drawn at 0.957 a pixel from row 8 as on the v0.18 sticker): hair top
// at sticker y 41 or lower for 95 of 100 men (61 for half), the face's sides between x 45 and 254 (69 and 230 for half),
// eyes at y 166, the neck at 247 (266 for 95 of 100). So the head-free room on the picture is a band 16..40 along the top,
// the two top corners (x + y < 140 on the left, (300 - x) + y < 140 on the right) and the shirt below y 280.
#include "PFNation.h"
#include "PFFlow.h"
#include "PFCore.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"

#define COUPE(N) TEXT("GameData/UI/coupe/" N ".png")

namespace
{
	int32 GStyle = -1;
	const uint32 TierColS[8] = { 0xFAFAFC, 0xD68C52, 0xD6DEE8, 0xFFD654, 0xB0F0F0, 0x4A88FF, 0xFF4A5C, 0xFFD23C };
	const uint32 RoleCol[4] = { 0x2E7D3A, 0x2D5AA8, 0x9A7A12, 0xA8222E };       // GK DF MF FW (as CTag)
	const TCHAR* RoleName[4] = { TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") };
	const uint32 Strip[8] = { 0xFBF8EE, 0xB5743A, 0xC9CEDA, 0xF6B91C, 0xE6EAF2, 0x2456D6, 0xC4162A, 0x050A1E };

	// a box on the sticker, in sticker units (300 x 400)
	struct FR
	{
		float X0 = 0, Y0 = 0, X1 = -1, Y1 = -1;
		FR() {}
		FR(float a, float b, float c, float d) : X0(a), Y0(b), X1(c), Y1(d) {}
		bool Ok() const { return X1 > X0 && Y1 > Y0; }
		float W() const { return X1 - X0; } float H() const { return Y1 - Y0; } float Cx() const { return (X0 + X1) * 0.5f; }
		bool Hits(const FR& o) const { return Ok() && o.Ok() && X0 < o.X1 && o.X0 < X1 && Y0 < o.Y1 && o.Y0 < Y1; }
		bool In(float x, float y) const { return x >= X0 && x < X1 && y >= Y0 && y < Y1; }
	};
	enum EDeco : uint8 { DPanel, DPlate, DRule, DRole, DInk, DTierFill, DRim, DSeal, DPromo };
	struct FDeco { FR R; EDeco K; };
	// one layout: the picture window and how the portrait sits in it, the caption strips, where each thing goes, what is
	// drawn under the things (panels, rules, the seal, the pennants) and, for the head check, everything over the picture
	struct FLay
	{
		FR Pic; float Sc = 268.f / 280.f, TopV = 8.f, Cx = 150.f;      // sticker units a portrait pixel; the portrait row at the window's top; where its middle (x 140) goes
		FR Cap, Cap2, CapTop;                                          // the print-coloured caption (under), a dark second row, a caption on top
		FR Ovr, Pos, Age, AgeL, Flag, Name, Nat, No, NoL, Shirt;       // the things (NoL: the word over the album number, on a rail)
		TArray<FDeco> Deco; TArray<FR> Over;
		bool bOvrInk = false, bPosText = false, bAgeNum = false, bOutline = false, bTable = false, bLabels = true;
		float OvrPx = 48.f, AgePx = 28.f, NamePx = 0.f;          // type sizes (sticker units); NamePx 0: 32, or one big line
		bool bAgeOnPaper = false;
		bool bInkMid = false;                                        // numbers centred on what is seen of them, not on the font's spacing
		void D(const FR& R, EDeco K) { Deco.Add({ R, K }); if (R.Hits(Pic)) Over.Add(R); }
		void O(const FR& R) { if (R.Hits(Pic)) Over.Add(R); }
	};
	// the v0.18 caption: flag left, his name, the nation and the album number under it
	void CapStd(FLay& L, bool bFlag, bool bSmall)
	{
		L.Cap = FR(16, 334, 284, 384);
		const float Nx = bFlag ? 78.f : 24.f;
		if (bFlag) L.Flag = FR(24, 344, 69, 374);
		if (bSmall) { L.Name = FR(Nx, 334, 276, 384); return; }
		L.Name = FR(Nx, 336, 276, 364); L.Nat = FR(Nx, 364, 200, 382); L.No = FR(200, 364, 276, 382);
	}
	// a disc on the 4-unit grid (rows 4 tall), for the seal
	void Disc(FLay& L, float Cx, float Cy, float R, EDeco K)
	{
		for (float y = Cy - R; y < Cy + R - 0.5f; y += 4.f)
		{
			const float M = y + 2.f - Cy, Hw = FMath::Min(FMath::FloorToFloat(FMath::Sqrt(FMath::Max(0.f, R * R - M * M)) / 4.f + 0.5f), FMath::FloorToFloat(R / 4.f)) * 4.f;   // never wider than R: no notch at the sides
			if (Hw > 0.f) L.D(FR(Cx - Hw, y, Cx + Hw, y + 4.f), K);
		}
	}
	// a stepped corner pennant (8-unit steps, legs Legs long) in the top left (x + y < 16 + Legs + 16) or right corner, with a dark edge
	void Pennant(FLay& L, bool bRight, float Legs, EDeco Fill)
	{
		for (int32 Pass = 0; Pass < 2; ++Pass)
			for (int32 i = 0; i < 16; ++i)
			{
				const float Y0 = 16.f + 8.f * i, Wd = Legs - 8.f * i + (Pass == 0 ? 4.f : 0.f), Hd = Pass == 0 ? 12.f : 8.f;
				if (Wd <= 0.f) continue;
				L.D(bRight ? FR(284.f - Wd, Y0, 284.f, Y0 + Hd) : FR(16.f, Y0, 16.f + Wd, Y0 + Hd), Pass == 0 ? DInk : Fill);
			}
	}

	// the ten layouts. bRated: a number in the rating's place (his rating; else his shirt number); bInfo: his place and age;
	// bSmall: one line of caption (the sticker under 190 screen pixels); bTiny: no place or age (under 120); bRated: his rating
	// is shown (else the rating's place holds his shirt number, so there is no separate shirt-number chip)
	FLay Lay(int32 S, bool bInfo, bool bSmall, bool bTiny, bool bRated = true)
	{
		FLay L; L.Pic = FR(16, 16, 284, 330);
		if (bTiny) bInfo = false;
		// the smallest sticker that shows everything is the team screen's (about 130 screen pixels wide, 0.44 a unit): the
		// rating is at least 46 units (20 pixels there, as the v0.18 price dot's), a place tag 32 tall, the age 28
		switch (S)
		{
		case 1:   // CAPTION DECK: nothing on the picture; one deep caption under it, the rating in a block at its end
			L.Pic = FR(16, 16, 284, 292);
			L.Cap = FR(16, 296, 284, 384);
			L.D(FR(204, 296, 284, 384), DPanel); L.Ovr = FR(204, 296, 284, 384); L.OvrPx = 62.f;
			L.Flag = FR(24, 302, 72, 334); L.Name = FR(80, 296, 200, 338); L.NamePx = 34.f;
			if (bInfo) { L.Pos = FR(24, 346, 72, 378); L.Age = FR(80, 340, 200, 384); L.AgePx = 30.f; L.bAgeOnPaper = true; }   // no album number: his age needs the room
			else if (!bSmall) { L.Nat = FR(24, 340, 140, 384); L.No = FR(140, 340, 200, 384); }
			break;
		case 2:   // LEFT RAIL, as the owner marked it (BEST, with a note: "make the overall show like 04 Medal, and make sure the
			      // information on the left rail is a bit smaller and perfectly centered on that left rail ... the numbers look heavier
			      // on the right side of the rail. move the flag to the bottom right and a bit bigger and then make the No. of the
			      // card where the flag used to be and fill that area more with the No."): a dark rail down the left, 48 wide about x 40
			      // with the same ink line each side; the medal at its head, the place and age under it, the album number at its foot;
			      // the flag at the caption's right end. The picture beside it has the portrait at 0.78, so the widest hair fits
			L.Pic = FR(70, 16, 284, 330); L.Sc = 0.78f; L.TopV = 0.f; L.Cx = 177.f; L.bInkMid = true;
			L.D(FR(14, 14, 70, 332), DInk); L.D(FR(16, 16, 64, 330), DPanel); L.D(FR(66, 16, 70, 330), DRule);
			{ const float Rd = bSmall ? 44.f : 36.f; Disc(L, 40, 40, Rd, DInk); Disc(L, 40, 40, Rd - 4, DRim); Disc(L, 40, 40, Rd - 10, DSeal); }   // on a small sticker the medal comes out over the paper's corner, so its number reads
			L.Ovr = FR(14, 20, 66, 60); L.OvrPx = bSmall ? 50.f : 38.f;
			if (!bTiny) L.Pos = bSmall ? FR(16, 92, 64, 120) : FR(16, 88, 64, 116);
			if (bInfo) { L.Age = bSmall ? FR(16, 128, 64, 158) : FR(16, 126, 64, 152); L.AgePx = bSmall ? 36.f : 34.f; L.bAgeNum = true; if (!bSmall) L.AgeL = FR(16, 154, 64, 168); }
			L.NoL = FR(16, 268, 64, 290); L.No = FR(16, 290, 64, 326);
			L.Cap = FR(16, 334, 284, 384); L.Flag = FR(219, 339, 279, 379);
			if (bSmall) L.Name = FR(24, 334, 209, 384); else { L.Name = FR(24, 336, 209, 364); L.Nat = FR(24, 364, 209, 382); }
			break;
		case 3:   // TOP BAR: one dark bar over the picture holds the rating, the place, the age and the flag
			L.Pic = FR(16, 64, 284, 330); L.TopV = 16.f;
			L.D(FR(16, 16, 284, 60), DPanel); L.D(FR(16, 56, 284, 60), DRule);
			L.Ovr = FR(20, 16, 76, 56); L.OvrPx = 46.f;
			if (bInfo) { L.Pos = FR(84, 20, 132, 52); L.Age = FR(140, 16, 224, 56); L.AgePx = 30.f; }
			L.Flag = FR(234, 22, 276, 50);
			CapStd(L, false, bSmall);
			break;
		case 4:   // MEDAL: the rating in a round seal on the shoulder; the place, age and flag in the caption beside it
			Disc(L, 56, 332, 40, DInk); Disc(L, 56, 332, 36, DRim); Disc(L, 56, 332, 30, DSeal);
			L.Ovr = FR(26, 312, 86, 352); L.OvrPx = 46.f;
			if (!bSmall && bRated) { L.D(FR(252, 20, 280, 44), DPanel); L.Shirt = FR(252, 20, 280, 44); }
			if (bSmall && bInfo) { L.Pos = FR(236, 16, 284, 48); L.O(L.Pos); }   // the team screen: his place tag in the head-free top right
			L.Cap = FR(16, 334, 284, 384);
			if (bSmall) { L.Name = FR(104, 334, 240, 384); L.Flag = FR(244, 346, 276, 368); }
			else
			{
				L.Name = FR(104, 336, 232, 362); L.NamePx = 30.f; L.Flag = FR(240, 340, 276, 364);
				if (bInfo) { L.Pos = FR(104, 364, 131, 382); L.Age = FR(136, 362, 200, 384); L.AgePx = 20.f; L.bAgeOnPaper = true; }
				L.No = FR(200, 364, 276, 382);
			}
			break;
		case 5:   // SPLIT: the name and flag on top, a four-box table at the foot (rating, place, age, number)
			L.CapTop = FR(16, 16, 284, 56); L.Flag = FR(24, 22, 66, 50); L.Name = FR(74, 16, 276, 56);
			L.Pic = FR(16, 60, 284, 324); L.TopV = 20.f;
			L.bTable = true; L.bLabels = !bSmall; L.Cap2 = FR(16, 328, 284, 384); L.OvrPx = bSmall ? 50.f : 42.f; L.AgePx = L.OvrPx;
			L.Ovr = FR(16, 328, 83, 384); if (bInfo) { L.Pos = FR(83, 328, 150, 384); L.Age = FR(150, 328, 217, 384); } L.No = FR(217, 328, 284, 384);
			break;
		case 6:   // SHOULDER PLATE: one plate across the shirt holds the rating, the place, the age and the flag
			L.TopV = 20.f;
			L.D(FR(16, 280, 284, 330), DPlate); L.D(FR(16, 280, 284, 284), DRule);
			L.Ovr = FR(20, 284, 76, 330); L.OvrPx = 50.f;
			if (bInfo) { L.Pos = FR(84, 290, 132, 322); L.Age = FR(140, 284, 224, 330); L.AgePx = 32.f; }
			L.Flag = FR(230, 292, 272, 320);
			if (!bSmall && bRated) { L.D(FR(252, 20, 280, 44), DPanel); L.Shirt = FR(252, 20, 280, 44); }
			CapStd(L, false, bSmall);
			break;
		case 7:   // CORNER PENNANTS: the rating in the top left corner, the place in the top right, clear of the head
			Pennant(L, false, 80.f, DTierFill); L.Ovr = FR(18, 18, 66, 54); L.OvrPx = 40.f; L.bOvrInk = true;
			if (bInfo) { Pennant(L, true, 72.f, DRole); L.Pos = FR(236, 18, 282, 46); L.bPosText = true; }
			L.Cap = FR(16, 334, 284, 384); L.Flag = FR(24, 344, 69, 374);
			if (bSmall) L.Name = FR(78, 334, 276, 384);
			else { L.Name = FR(78, 336, 276, 364); if (bInfo) { L.Age = FR(78, 364, 170, 382); L.AgePx = 18.f; L.bAgeOnPaper = true; } else L.Nat = FR(78, 364, 200, 382); L.No = FR(200, 364, 276, 382); }
			break;
		case 8:   // PAPER COLUMN: the picture narrower, the rating, place and age printed on the paper beside it
			L.Pic = FR(16, 16, 232, 330); L.Sc = 0.78f; L.TopV = 0.f; L.Cx = 124.f;
			L.Ovr = FR(236, 20, 284, 64); L.OvrPx = 48.f; L.bOvrInk = true; L.D(FR(242, 68, 278, 72), DRule);
			if (bInfo) { L.Pos = FR(236, 80, 284, 112); L.Age = FR(236, 120, 284, 156); L.AgePx = 40.f; L.bAgeNum = true; if (!bSmall) L.AgeL = FR(236, 156, 284, 170); }
			if (!bSmall) L.Shirt = FR(236, 178, 284, 200);
			L.Flag = FR(239, 296, 281, 324);
			CapStd(L, false, bSmall);
			break;
		case 9:   // CLEAN LINE: no boxes; the rating and place top left (a short rule in the place's colour under it), the age top
			      // right, white letters with a dark edge
			L.Ovr = FR(20, 16, 66, 46); L.O(L.Ovr); L.OvrPx = 34.f; L.bOutline = true;
			if (bInfo) { L.Pos = FR(68, 16, 100, 46); L.O(L.Pos); L.bPosText = true; L.D(FR(70, 42, 96, 45), DInk); L.D(FR(70, 42, 96, 44), DRole); L.Age = FR(204, 16, 280, 46); L.O(L.Age); L.AgePx = 28.f; }
			CapStd(L, true, bSmall);
			break;
		default:  // 10 TIDY: today's look made tidy: the rating box in the head-free top left corner, the place tag in the
			      // top right, the age in the caption
			L.D(FR(16, 16, 64, 64), DPanel); L.D(FR(16, 60, 64, 64), DRule); L.Ovr = FR(16, 16, 64, 60); L.OvrPx = 46.f;
			if (bInfo) { L.Pos = FR(236, 16, 284, 48); L.O(L.Pos); }
			L.Cap = FR(16, 334, 284, 384); L.Flag = FR(24, 344, 69, 374);
			if (bSmall) L.Name = FR(78, 334, 276, 384);
			else
			{
				L.Name = FR(78, 336, 276, 364);
				if (bInfo) { L.Age = FR(78, 364, 170, 382); L.AgePx = 18.f; L.bAgeOnPaper = true; } else L.Nat = FR(78, 364, 200, 382);
				L.No = FR(200, 364, 276, 382);
			}
			break;
		}
		return L;
	}
	// the v0.18 sticker's boxes over the picture, for the "before" line of the test: Rated 2 (a pulled card) and Rated 1 (the team screens)
	FLay LayV18(int32 Rated)
	{
		FLay L; L.Pic = FR(16, 16, 284, 330);
		L.O(FR(238, 24, 276, 58));   // the shirt number
		if (Rated == 2) { L.O(FR(22, 22, 118, 150)); L.O(FR(22, 156, 118, 186)); }
		else { L.O(FR(-8, -8, 84, 84)); L.O(FR(8, 78, 68, 118)); L.O(FR(8, 120, 68, 154)); L.O(FR(24, 24, 136, 58)); }
		return L;
	}
	// what is seen of a line of text, from its pen start, in the font's own texels (FPFFont's InkL..InkR). The font's digits
	// lean, so their spacing is not their middle: "18" sits 7% of its size right of it
	bool InkSpan(const FPFFont& Fo, const FString& S, float& Lo, float& Hi)
	{
		float Pen = 0.f; bool bAny = false;
		for (TCHAR Ch : S)
		{
			const FPFFont::FGlyph* G = Fo.Glyphs.Find(int32(Ch)); if (!G) G = Fo.Glyphs.Find(int32(FChar::ToUpper(Ch)));
			if (Ch == ' ' || !G) { Pen += Fo.Space; continue; }
			if (G->InkR > G->InkL) { const float a = Pen + G->InkL - G->InkX, b = Pen + G->InkR - G->InkX; Lo = bAny ? FMath::Min(Lo, a) : a; Hi = bAny ? FMath::Max(Hi, b) : b; bAny = true; }
			Pen += G->Adv + 1;
		}
		return bAny;
	}
}

int32 UPFNation::StickerStyle()
{
	// v0.18.4 (the owner's board: 2. Left rail BEST, with his note): the sticker of the game. -pfnosticker19 or -pfsticker=0: v0.18's
	if (GStyle < 0) { int32 S = PF::Ship(TEXT("sticker19")) ? 2 : 0; FParse::Value(FCommandLine::Get(), TEXT("pfsticker="), S); GStyle = FMath::Clamp(S, 0, 10); }
	return GStyle;
}
void UPFNation::SetStickerStyle(int32 S) { GStyle = FMath::Clamp(S, 0, 10); }

void UPFNation::DrawSticker19(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A, float Sq, int32 Rated, bool bGrey, int32 Style)
{
	UPFFlow* Fl = F();
	const FPerson& P = People[Person]; const FPFClub& N = PFWorld::Nations()[P.Nation];
	const int32 Pr = P.St.Frame >= 0 ? P.St.Frame : Tier;
	const float K = W / 300.f, T = Fl->Time + Person * 0.37f, Cx = X + W * 0.5f, Ws = W * Fl->MU; const bool bBig = W > 240.f;
	const bool bTiny = Ws < (Style == 2 ? 100.f : 120.f), bSmall = Ws < 190.f;   // the rail is read down to 100 pixels: the team screen on a 1707 x 1067 screen is 118
	const bool bSpec = IsSpecial(Person * 8 + Tier);
	const bool bRec = Rated == 5;   // v0.20: the editor: the man himself, his own overall and age, as the boxes beside him say
	const bool bRated = !bGrey && (Rated == 1 || Rated == 2 || bRec || (Rated == 3 && Style == 2));   // 3: one of your own (the album, the close-up, the team screen's panel)
	const bool bInfo = !bGrey && (Rated == 2 || bRec || Best(Person) >= 0);
	FLay L = Lay(Style, bInfo, bSmall, bTiny, bRated); if (bGrey) L.Pos = FR();   // not found yet: no place, no age
	if (Rated == 4) { L.Age = FR(); L.AgeL = FR(); }   // v0.19.5: before a kick-off, nobody's age (only your own men have one)
	auto Px = [&](float V) { return Cx + (V - 150.f) * K * Sq; };
	auto Gc = [bGrey](const FLinearColor& c) { if (!bGrey) return c; const float Lm = (c.R * 0.30f + c.G * 0.59f + c.B * 0.11f) * 0.40f; return FLinearColor(Lm * 0.96f, Lm * 0.98f, Lm * 1.08f, c.A); };
	auto Hx = [&Gc](uint32 Hc, float Al) { return Gc(PFHex(Hc, Al)); };
	auto Bx = [&](float X0, float Y0, float W0, float H0, FLinearColor Col) { Fl->DBox(C, Px(X0), Y + Y0 * K, W0 * K * Sq, H0 * K, Col); };
	auto Br = [&](const FR& R, FLinearColor Col) { if (R.Ok()) Bx(R.X0, R.Y0, R.W(), R.H(), Col); };
	const FLinearColor Wt(1, 1, 1, A), Ink = Hx(0x050A1E, A);
	const int32 Role = FMath::Clamp(int32(P.P.Role), 0, 3);
	// the rating's colour on dark (as v0.18), the rule's (his print's own colour)
	const FLinearColor Rc = bSpec ? Hx(0xFFD86A, A) : Pr == 7 ? Hx(0xFFD23C, A) : Tier >= 3 ? Hx(TierColS[Tier], A) : Wt;
	const FLinearColor Rule = bSpec ? Hx(0xFFD86A, A) : Hx(TierColS[Tier], A);
	auto Lum = [](const FLinearColor& c) { return c.R * 0.30f + c.G * 0.59f + c.B * 0.11f; };

	// ---- the paper (gold foil for the legend, crimson for a PROMO), as v0.18
	Bx(5, 7, 300, 400, Hx(0x020512, 0.35f * A));
	if (bSpec) { Bx(0, 0, 300, 400, Hx(0x2A0410, A)); Bx(2, 2, 296, 396, Hx(0xFFD86A, A)); Bx(5, 5, 290, 390, Hx(0x8E0E26, A)); }
	else if (Pr == 7) { Bx(0, 0, 300, 400, Hx(0xA8690C, A)); Bx(2, 2, 296, 396, Hx(0xFFD968, A)); Bx(5, 5, 292, 392, Hx(0xF0B428, A)); Bx(5, 150 + 90 * FMath::Sin(T * 0.8f), 292, 40, Gc(FLinearColor(1, 1, 1, 0.25f * A))); }
	else { Bx(0, 0, 300, 400, Hx(0xCFC7B0, A)); Bx(1, 1, 297, 397, Hx(0xFBF8EE, A)); }
	const bool bPaperDark = bSpec;   // the PROMO's paper is crimson: ink on it is light

	// ---- the picture: the ground in the nation's colours (or the print's foil), the man
	const float X0 = L.Pic.X0, Y0 = L.Pic.Y0, W0 = L.Pic.W(), H0 = L.Pic.H();
	Bx(X0 - 2, Y0 - 2, W0 + 4, H0 + 4, Ink);
	FLinearColor G1;
	{ FLinearColor Cc; G1 = Gc(PFKitCol(!P.St.Back.IsEmpty() && PFWorld::ParseHex(P.St.Back, Cc) ? Cc : GroundOf(N), A)); }
	FLinearColor G2(G1.R * 0.62f, G1.G * 0.62f, G1.B * 0.62f, A);
	static const uint32 Foil[8] = { 0, 0, 0, 0, 0xB8C4D8, 0x2456D6, 0xC4162A, 0x1F3FB8 };
	if (Pr >= 4) { G1 = Hx(Foil[Pr], A); G2 = FLinearColor(G1.R * 0.6f, G1.G * 0.6f, G1.B * 0.6f, A); }
	Bx(X0, Y0, W0, H0, G1);
	if (Sq > 0.4f)
	{
		const FVector2D a = Fl->DP(Px(X0 + W0), Y + Y0 * K), b = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K), c = Fl->DP(Px(X0), Y + (Y0 + H0) * K);
		FCanvasTriangleItem Tr(a, b, c, GWhiteTexture); Tr.SetColor(G2); Tr.BlendMode = SE_BLEND_Translucent; C->DrawItem(Tr);
		if (Pr == 4) for (float x = X0 + 4; x < X0 + W0 - 3; x += 12.2f) Bx(x, Y0, 3, H0, Gc(FLinearColor(1, 1, 1, 0.22f * A)));
		if (Pr == 5 && !bTiny) for (int32 r = 0; r < 13; ++r) for (int32 q = 0; q < 11; ++q) { const float Dx = X0 + 6 + q * 27 + (r % 2) * 13, Dy = Y0 + 6 + r * 26; if (Dx < X0 + W0 - 12 && Dy < Y0 + H0 - 12) Bx(Dx, Dy, 9, 9, Hx(0x8FB4FF, 0.32f * A)); }
		if (Pr == 7) { const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E }; for (int32 i = 0; i < 3; ++i) Bx(X0 + W0 * i / 3.f, Y0, W0 / 3.f, H0, Hx(Tri[i], A)); }
	}
	auto Cut = [&](UTexture2D* Tx, float Xa, float Ya, float Wa, float Ha, FLinearColor Tint)
	{
		const float Lx = FMath::Max(X0, Xa), Rx = FMath::Min(X0 + W0, Xa + Wa), U0 = FMath::Max(Y0, Ya), Bt = FMath::Min(Y0 + H0, Ya + Ha);
		if (Rx <= Lx || Bt <= U0) return;
		const float Tw = Tx->GetSizeX(), Th = Tx->GetSizeY();
		const FVector2D P0 = Fl->DP(Px(Lx), Y + U0 * K), P1 = Fl->DP(Px(Rx), Y + Bt * K);
		Fl->TexUV(C, Tx, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, (Lx - Xa) / Wa * Tw, (U0 - Ya) / Ha * Th, (Rx - Xa) / Wa * Tw, (Bt - Ya) / Ha * Th, Tint);
	};
	if (Pr >= 6 && !bGrey) if (UTexture2D* R = Fl->GetTex(COUPE("rays"))) Cut(R, X0 + W0 * 0.5f - 245, Y0 + H0 * 0.5f - 245, 490, 490, FLinearColor(1, 1, 1, 0.30f * A));
	if ((Pr >= 4 || bSpec) && !bGrey)
		if (UTexture2D* Tx = Fl->GetTex(COUPE("foil"))) { const float Ft = bBig ? T : Person * 0.31f; const FVector2D P0 = Fl->DP(Px(X0), Y + Y0 * K), P1 = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K); FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(Ft * 0.06f, Ft * 0.04f), FVector2D(Ft * 0.06f + 1.2f, Ft * 0.04f + 1.35f), FLinearColor(0.16f * A, 0.16f * A, 0.16f * A, 1.f)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It); }
	if (Pr >= 2 && bBig && Sq > 0.95f && !bGrey)
		if (UTexture2D* Tx = Fl->GetTex(COUPE("sheen"))) { const float U = -FMath::Fmod(T * 0.35f, 2.f) + 0.5f; const FVector2D P0 = Fl->DP(Px(X0), Y + Y0 * K), P1 = Fl->DP(Px(X0 + W0), Y + (Y0 + H0) * K); FCanvasTileItem It(P0, Tx->GetResource(), P1 - P0, FVector2D(U, 0), FVector2D(U + 0.9f, 0.5f), FLinearColor(0.22f * A, 0.22f * A, 0.22f * A, 1.f)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It); }
	// the man: L.Sc sticker units a portrait pixel (of a 280-wide portrait), his middle on L.Cx, row L.TopV at the window's top
	UTexture2D* Po = P.Portrait.IsEmpty() ? nullptr : Fl->GetTex((Ws * L.Sc / 0.957f > 330.f ? P.Portrait + TEXT("#n") : P.Portrait) + (bGrey ? TEXT("#g") : TEXT("")));
	if (Po) { const float Pw = 280.f * L.Sc, Ph = Pw * Po->GetSizeY() / FMath::Max(1, Po->GetSizeX()); Cut(Po, L.Cx - Pw * 0.5f, Y0 - L.TopV * L.Sc, Pw, Ph, bGrey ? FLinearColor(0.50f, 0.51f, 0.55f, A) : Wt); }
	else if (UTexture2D* Bu = Fl->GetTex(FString::Printf(TEXT("GameData/Nations/busts/%s_%s.png"), *N.Id, P.P.Role == EPFRole::GK ? TEXT("keeper") : TEXT("player")))) { const float Bw = W0 * 1.23f; Cut(Bu, L.Cx - Bw * 0.5f, Y0 + H0 - Bw * 270.f / 330.f, Bw, Bw * 270.f / 330.f, bGrey ? FLinearColor(0.42f, 0.42f, 0.45f, A) : Wt); }

	// ---- the caption strips
	const bool bLight = Pr == 1 || Pr >= 5;
	const FLinearColor CapInk = bGrey ? (Pr == 7 || bLight ? PFHex(0xD4D8E2, A) : PFHex(0x050A1E, A)) : Pr == 7 ? PFHex(0xFFD23C, A) : bLight ? PFHex(0xFBF8EE, A) : PFHex(0x050A1E, A);
	auto StripAt = [&](const FR& R, bool bDark)
	{
		if (!R.Ok()) return;
		Bx(R.X0 - 2, R.Y0 - 2, R.W() + 4, R.H() + 4, Ink);
		Br(R, bDark ? Hx(0x0A1230, A) : Hx(Strip[Pr], A));
		if (!bDark && Pr == 4) Bx(R.X0, R.Y0 + 4, R.W(), 2, Ink);
	};
	StripAt(L.Cap, false); StripAt(L.CapTop, false); StripAt(L.Cap2, true);

	// ---- the panels, rules and shapes the things sit on
	for (const FDeco& D : L.Deco)
	{
		FLinearColor Col;
		switch (D.K)
		{
		case DPanel: Col = Hx(0x0A1230, 0.92f * A); break;
		case DPlate: Col = Hx(0x050A1E, 0.80f * A); break;
		case DRule: Col = Rule; break;
		case DRole: Col = Hx(RoleCol[Role], A); break;
		case DInk: Col = Ink; break;
		case DTierFill: Col = bRated ? Rule : Hx(0xFBF8EE, A); break;
		case DRim: Col = bRated ? Rule : Hx(0xC9CEDA, A); break;
		case DSeal: Col = Hx(0x0A1230, A); break;
		default: Col = Hx(0x8E0E26, A); break;
		}
		Br(D.R, Col);
	}
	if (L.bTable && L.Cap2.Ok()) for (float x : { 83.f, 150.f, 217.f }) Br(FR(x - 1, L.Cap2.Y0, x + 1, L.Cap2.Y1), Hx(0x2A3C80, A));
	// the PROMO stripe along the picture's foot (its words go where the nation's name was, when there is room)
	if (bSpec) { Bx(X0, Y0 + H0 - 6, W0, 2, Hx(0xFFD86A, A)); Bx(X0, Y0 + H0 - 4, W0, 4, Hx(0x8E0E26, A)); }
	if (Sq < 0.6f) return;

	// ---- the things
	auto Tx = [&](const FR& R, const FString& S, float Pxs, FLinearColor Col, EPFAlign Al, bool bDisp, float Pad = 0.f, bool bEdge = false)
	{
		if (!R.Ok() || S.IsEmpty()) return;
		const float Ax = Al == EPFAlign::Left ? R.X0 + Pad : Al == EPFAlign::Right ? R.X1 - Pad : R.Cx(), Mw = FMath::Max(4.f, R.W() - 2 * Pad) * K * Sq;
		if (bEdge) for (const FVector2D& o : { FVector2D(-2, 0), FVector2D(2, 0), FVector2D(0, -2), FVector2D(0, 2), FVector2D(2, 2) }) Fl->CTxV(C, S, Px(Ax + o.X), Y + (R.Y0 + o.Y) * K, R.H() * K, Pxs * K, Hx(0x050A1E, 0.9f * Col.A), Al, bDisp, Mw);
		Fl->CTxV(C, S, Px(Ax), Y + R.Y0 * K, R.H() * K, Pxs * K, Col, Al, bDisp, Mw);
	};
	// a word or number whose seen ink is centred in the box as the box lands on whole screen pixels, at most MaxInk units wide
	auto Ti = [&](const FR& R, const FString& S, float Pxs, FLinearColor Col, bool bDisp, float MaxInk)
	{
		if (!R.Ok() || S.IsEmpty()) return;
		const FPFFont& Fo = bDisp ? Fl->FontDisp : Fl->FontCond; float Lo = 0.f, Hi = 0.f;
		if (!L.bInkMid || !Fo.Tex || !InkSpan(Fo, S, Lo, Hi)) { Tx(R, S, Pxs, Col, EPFAlign::Center, bDisp); return; }
		float Sc = Pxs * K * 1.172f / Fo.Line;   // design units a texel (CTx's EmK)
		const float Fit = MaxInk * K * Sq / FMath::Max(0.01f, (Hi - Lo) * Sc); if (Fit < 1.f) { Sc *= Fit; Pxs *= Fit; }
		const float E0 = FMath::RoundToFloat(Fl->DP(Px(R.X0), 0).X), E1 = FMath::RoundToFloat(Fl->DP(Px(R.X1), 0).X), Mid = Px(R.Cx()) + ((E0 + E1) * 0.5f - Fl->DP(Px(R.Cx()), 0).X) / Fl->MU;
		Fl->CTxV(C, S, Mid - (Lo + Hi) * 0.5f * Sc + Fo.Measure(S, Sc) * 0.5f, Y + R.Y0 * K, R.H() * K, Pxs * K, Col, EPFAlign::Center, bDisp);
	};
	const FString Cap = (P.St.Caption.IsEmpty() ? PFWorld::ShirtName(P.P.Name, FString()) : P.St.Caption).ToUpper();
	const FString Num = bRec ? FString::FromInt(P.P.Stats.Overall(P.P.Role == EPFRole::GK)) : bRated ? FString::FromInt(Ovr(Person * 8 + Tier)) : FString::FromInt(P.P.Number);
	const int32 Ag = bRec ? P.P.Age : AgeOf(Person); const bool bLast = !bRec && LastYear(Person);
	const FLinearColor AgeCol = bLast ? Hx(0xFF5A5A, A) : Wt;
	// his flag (hard pixels, as v0.18)
	if (L.Flag.Ok())
	{
		const FR& R = L.Flag;
		static const bool bPxFlags = PF::Ship(TEXT("albumflags"));
		if (bPxFlags && Sq > 0.95f) Fl->CFlagPx(C, N.Id, Px(R.X0), Y + R.Y0 * K, R.W() * K * Sq, R.H() * K, A, bGrey, Style == 2 ? FMath::Max(1.f / Fl->MU, 2.f * K) : 3.f);   // on the rail's caption the ink line is the picture's (2 units)
		else Fl->CFlag(C, N.Id, Px(R.X0), Y + R.Y0 * K, R.W() * K * Sq, R.H() * K, false, A);
	}
	// his name, the nation (or the PROMO's group), the album number
	{
		const FLinearColor NameCol = CapInk;   // every layout's name sits on a strip in the print's colour
		const bool bOne = bSmall || !L.Nat.Ok();
		// v0.19.5: a name of more than 15 letters takes two lines (the flag beside it already says the nation); on a small
		// sticker its first parts are initials
		static const bool bTwo = PF::Ship(TEXT("fitname")); FString Ca, Cb; const bool bLong = bTwo && Cap.Len() > 15 && !bOne && !bSpec && L.Nat.Y0 >= L.Name.Y1 - 1 && L.Nat.X0 <= L.Name.X0 + 1 && PFWorld::TwoLines(Cap, Ca, Cb);
		if (bLong)
		{
			const float Hl = (L.Nat.Y1 - L.Name.Y0) * 0.5f, Lw = FMath::Max(Fl->CMeasure(Ca, 23.f), Fl->CMeasure(Cb, 23.f)) * 0.72f, Lp = 23.f * FMath::Min(1.f, L.Name.W() / FMath::Max(1.f, Lw));   // both lines at one height
			Tx(FR(L.Name.X0, L.Name.Y0, L.Name.X1, L.Name.Y0 + Hl), Ca, Lp, NameCol, EPFAlign::Left, false); Tx(FR(L.Name.X0, L.Name.Y0 + Hl, L.Name.X1, L.Nat.Y1), Cb, Lp, NameCol, EPFAlign::Left, false);
		}
		else Tx(PF::Ship(TEXT("name32")) && !bOne && L.NamePx <= 0.f ? FR(L.Name.X0, L.Name.Y0 + 1.5f, L.Name.X1, L.Name.Y1 + 0.5f) : L.Name, bTwo && bSmall ? PFWorld::FitName(Cap, 14) : Cap, L.NamePx > 0.f ? L.NamePx : bOne ? FMath::Min(40.f, L.Name.H() * 0.8f) : PF::Ship(TEXT("name32")) ? 28.f : 32.f, NameCol, EPFAlign::Left, false, 0.f);
		const FLinearColor Soft(CapInk.R, CapInk.G, CapInk.B, A * 0.75f);
		const FLinearColor DarkRowSoft = PFHex(0xA9B0D0, A);
		const bool bNatOnDark = L.Cap2.Ok() && L.Nat.Y0 >= L.Cap2.Y0;
		if (L.Nat.Ok() && !bLong)
		{
			if (bSpec) { Br(L.Nat, Hx(0x8E0E26, A)); Tx(L.Nat, N.Group.IsEmpty() ? FString(TEXT("PROMO")) : TEXT("PROMO ") + N.Group.ToUpper(), 18.f, Hx(0xFFD86A, A), EPFAlign::Center, true, 2.f); }
			else Tx(L.Nat, N.Name.ToUpper(), 18.f, bNatOnDark ? DarkRowSoft : Soft, bNatOnDark ? EPFAlign::Center : EPFAlign::Left, false);
		}
		if (L.NoL.Ok()) { if (!bTiny) Ti(L.NoL, TEXT("No"), 22.f, PFHex(0xA9B0D0, A), false, 40.f); Ti(L.No, FString::FromInt(N.FirstSticker + P.Idx), 36.f, bGrey ? PFHex(0xC9CEDA, A) : Wt, false, 41.f); }
		else if (L.No.Ok() && !L.bTable && !bLong) Tx(L.No, FString::Printf(TEXT("No %d"), N.FirstSticker + P.Idx), 18.f, bNatOnDark ? DarkRowSoft : Soft, EPFAlign::Right, false);
	}
	// the rating (or, unrated, his shirt number)
	if (L.Ovr.Ok())
	{
		// on the dark panels his print's colour (as v0.18); on paper dark ink (light on the PROMO's crimson); on a pennant
		// in his print's colour, dark ink or white, whichever reads
		FLinearColor NumCol = Rc;
		if (Style == 7) NumCol = bRated && Lum(Rule) < 0.5f ? Wt : Ink;
		else if (Style == 9) NumCol = bRated ? Wt : PFHex(0xC9CEDA, A);
		else if (Style == 8) NumCol = bPaperDark ? Hx(0xFFD86A, A) : Ink;
		else if (!bRated) NumCol = PFHex(0xC9CEDA, A);
		if (L.bTable) { const float Ly = L.bLabels ? 18.f : 0.f; if (L.bLabels) Tx(FR(L.Ovr.X0, L.Ovr.Y0 + 2, L.Ovr.X1, L.Ovr.Y0 + 18), bRated ? TEXT("OVR") : TEXT("SHIRT"), 14.f, PFHex(0xA9B0D0, A), EPFAlign::Center, false); Tx(FR(L.Ovr.X0, L.Ovr.Y0 + Ly, L.Ovr.X1, L.Ovr.Y1), Num, L.OvrPx, NumCol, EPFAlign::Center, true); }
		else
		{
			if (L.bInkMid) Ti(L.Ovr, Num, L.OvrPx, NumCol, true, 46.f);
			else Tx(L.Ovr, Num, L.OvrPx, NumCol, Style == 9 ? EPFAlign::Left : EPFAlign::Center, true, 0.f, L.bOutline);
		}
	}
	// his place
	if (L.Pos.Ok())
	{
		if (L.bTable)
		{
			if (L.bLabels) Tx(FR(L.Pos.X0, L.Pos.Y0 + 2, L.Pos.X1, L.Pos.Y0 + 18), TEXT("POS"), 14.f, PFHex(0xA9B0D0, A), EPFAlign::Center, false);
			const float Th = L.bLabels ? 26.f : 32.f, Ty = L.bLabels ? L.Pos.Y0 + 22.f : L.Pos.Y0 + (L.Pos.H() - Th) * 0.5f;
			Fl->CTag(C, Role, Px(L.Pos.Cx() - Th * 0.75f), Y + Ty * K, Th * K);
		}
		else if (L.bPosText) Tx(L.Pos, RoleName[Role], L.Pos.H() * 0.95f, Wt, Style == 7 ? EPFAlign::Center : EPFAlign::Left, true, 0.f, L.bOutline);
		else Fl->CTag(C, Role, Px(L.Pos.Cx() - L.Pos.H() * 0.75f), Y + L.Pos.Y0 * K, L.Pos.H() * K);   // the tag is 1.5 times as wide as tall, centred in its box
	}
	// his age (red in his last year)
	if (L.Age.Ok())
	{
		if (L.bTable) { const float Ly = L.bLabels ? 18.f : 0.f; if (L.bLabels) Tx(FR(L.Age.X0, L.Age.Y0 + 2, L.Age.X1, L.Age.Y0 + 18), TEXT("AGE"), 14.f, PFHex(0xA9B0D0, A), EPFAlign::Center, false); Tx(FR(L.Age.X0, L.Age.Y0 + Ly, L.Age.X1, L.Age.Y1), FString::FromInt(Ag), L.AgePx, AgeCol, EPFAlign::Center, true); }
		else if (L.bAgeNum)
		{
			const FLinearColor C8 = Style == 8 ? (bLast ? Hx(0xC01828, A) : (bPaperDark ? Wt : Ink)) : AgeCol;
			Ti(L.Age, FString::FromInt(Ag), L.AgePx, C8, true, 42.f);
			Ti(L.AgeL, bLast ? TEXT("LAST") : TEXT("YRS"), 15.f, Style == 8 ? C8 : PFHex(0xA9B0D0, A), false, 42.f);
		}
		else
		{
			const FLinearColor Ac = L.bAgeOnPaper ? (bLast ? Hx(0xC01828, A) : FLinearColor(CapInk.R, CapInk.G, CapInk.B, A)) : AgeCol;
			Tx(L.Age, (bLast ? FString::Printf(TEXT("%d LAST"), Ag) : FString::Printf(TEXT("%d YRS"), Ag)), L.AgePx, Ac, Style == 9 ? EPFAlign::Right : Style == 3 || Style == 6 ? EPFAlign::Center : EPFAlign::Left, true, Style == 1 ? 0.f : 2.f, L.bOutline);
		}
	}
	// his shirt number
	if (L.Shirt.Ok() && bRated && !bTiny) Tx(L.Shirt, Style == 8 ? FString::Printf(TEXT("#%d"), P.P.Number) : FString::FromInt(P.P.Number), Style == 8 ? 20.f : 22.f, Style == 8 ? (bPaperDark ? Wt : Ink) : Wt, EPFAlign::Center, Style != 8);
	// the album number in the split's table
	if (L.bTable && L.No.Ok()) { const float Ly = L.bLabels ? 18.f : 0.f; if (L.bLabels) Tx(FR(L.No.X0, L.No.Y0 + 2, L.No.X1, L.No.Y0 + 18), TEXT("No"), 14.f, PFHex(0xA9B0D0, A), EPFAlign::Center, false); Tx(FR(L.No.X0, L.No.Y0 + Ly, L.No.X1, L.No.Y1), FString::FromInt(N.FirstSticker + P.Idx), L.bLabels ? 30.f : 36.f, Wt, EPFAlign::Center, true); }
}

// -pfstickertest (headless): for every layout, every box over the picture against every man's head. His head is the opaque
// pixels of his portrait from the top down to the neck (the narrowest row between rows 250 and 300); a pixel is touched
// when its middle lies in a box, cut when it falls outside the picture window. Pass: no layout touches or cuts more than 2%
// of any man's head (a hair tip of the widest afro), and none touches or cuts more than 1 man in 100.
void UPFNation::StickerTest()
{
	Load();
	struct FAcc { int32 Touched = 0, Cut = 0; float MaxT = 0.f, MaxC = 0.f; int32 WorstT = -1, WorstC = -1; };
	const int32 NL = 22; FAcc Acc[NL];   // 0 v0.18 pulled card, 1 v0.18 team screens, 2..11 the layouts, 12..21 the same small (the team screen)
	TArray<FLay> Ls; Ls.Add(LayV18(2)); Ls.Add(LayV18(1)); for (int32 s = 1; s <= 10; ++s) Ls.Add(Lay(s, true, false, false)); for (int32 s = 1; s <= 10; ++s) Ls.Add(Lay(s, true, true, false));
	int32 Men = 0;
	for (int32 p = 0; p < People.Num(); ++p)
	{
		TArray<uint8> Raw; int32 Tw = 0, Th = 0;
		if (!PF::LoadPngRaw(People[p].Portrait, Raw, Tw, Th) || Tw < 8 || Th < 8) continue;
		++Men;
		auto Al = [&](int32 u, int32 v) { return Raw[(v * Tw + u) * 4 + 3] > 128; };
		const float Fs = 280.f / Tw;   // portrait pixels to the 280-wide frame
		int32 Neck = Th - 1, Narrow = 1 << 30;
		for (int32 v = FMath::RoundToInt(250 / Fs); v <= FMath::Min(Th - 1, FMath::RoundToInt(300 / Fs)); ++v)
		{
			int32 a = -1, b = -1; for (int32 u = 0; u < Tw; ++u) if (Al(u, v)) { if (a < 0) a = u; b = u; }
			if (a >= 0 && b - a < Narrow) { Narrow = b - a; Neck = v; }
		}
		TArray<FVector2f> Hd;
		for (int32 v = 0; v <= Neck; ++v) for (int32 u = 0; u < Tw; ++u) if (Al(u, v)) Hd.Add(FVector2f((u + 0.5f) * Fs, (v + 0.5f) * Fs));
		if (!Hd.Num()) continue;
		for (int32 l = 0; l < NL; ++l)
		{
			const FLay& L = Ls[l]; int32 Nt = 0, Nc = 0;
			for (const FVector2f& h : Hd)
			{
				const float x = L.Cx + (h.X - 140.f) * L.Sc, y = L.Pic.Y0 + (h.Y - L.TopV) * L.Sc;
				if (!L.Pic.In(x, y)) { ++Nc; continue; }
				for (const FR& R : L.Over) if (R.In(x, y)) { ++Nt; break; }
			}
			const float Ft = Nt / float(Hd.Num()), Fc = Nc / float(Hd.Num());
			FAcc& A = Acc[l];
			if (Nt > 0) ++A.Touched;
			if (Fc > 0.002f) ++A.Cut;
			if (Ft > A.MaxT) { A.MaxT = Ft; A.WorstT = p; }
			if (Fc > A.MaxC) { A.MaxC = Fc; A.WorstC = p; }
		}
	}
	int32 Failed = 0;
	auto Nm = [this](int32 p) { return p < 0 ? FString(TEXT("-")) : FString::Printf(TEXT("%s_%d"), *PFWorld::Nations()[People[p].Nation].Id, People[p].Idx + 1); };
	static const TCHAR* Names[NL] = { TEXT("v0.18 pulled card"), TEXT("v0.18 team screens"), TEXT("1 caption deck"), TEXT("2 left rail"), TEXT("3 top bar"), TEXT("4 medal"), TEXT("5 split"), TEXT("6 shoulder plate"), TEXT("7 corner pennants"), TEXT("8 paper column"), TEXT("9 clean line"), TEXT("10 tidy"),
		TEXT("1 small"), TEXT("2 small"), TEXT("3 small"), TEXT("4 small"), TEXT("5 small"), TEXT("6 small"), TEXT("7 small"), TEXT("8 small"), TEXT("9 small"), TEXT("10 small") };
	for (int32 l = 0; l < NL; ++l)
	{
		const FAcc& A = Acc[l];
		const bool bBad = l >= 2 && (A.MaxT > 0.02f || A.MaxC > 0.02f || A.Touched * 100 > Men || A.Cut * 100 > Men);
		if (bBad) ++Failed;
		UE_LOG(LogTemp, Display, TEXT("PF sticker %-20s heads touched %3d of %d (most %.1f%% %s)  heads cut %3d (most %.1f%% %s)%s"), Names[l], A.Touched, Men, A.MaxT * 100.f, *Nm(A.WorstT), A.Cut, A.MaxC * 100.f, *Nm(A.WorstC), bBad ? TEXT("  FAIL") : TEXT(""));
	}
	UE_LOG(LogTemp, Display, TEXT("PF sticker self test: %d failed (10 layouts, %d men)"), Failed, Men);
}
