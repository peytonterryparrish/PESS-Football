// COUPE 98 v0.19 - the pixel materials of the host towns, the new grounds and the weather, painted into the stadium's sheet the
// way PFStadium3DArt.cpp paints the old ones: 48 texels a metre along x, 32 along y and up, short ramps, ordered dithering,
// a 2-texel wrapped border. Only painted when a v0.19 look is on (FPFStadium3D::AnyNew). All drawn here: no art file.
#include "PFStadium3D.h"
#include "PFStadiumKit.h"
#include "PFFans19.h"

using namespace PFArt;

namespace
{
	using FPaint = FPFPaint;
	const FColor Clear(0, 0, 0, 0);
	// flat stone or render with a soft stain
	void Render(FPaint& P, const TArray<FColor>& Pal, float V, int32 Seed, float Rough = 0.22f)
	{
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
			P.Set(x, y, Ramp(Pal, V + Rough * (Value(x, y, 24, P.W, P.H, Seed) - 0.5f) + 0.10f * (N(x, y, Seed + 1) - 0.5f), x, y));
	}
	void Courses(FPaint& P, int32 Ch, int32 Bw, float K)
	{
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
		{
			const int32 R = y / Ch;
			if (y % Ch == Ch - 1 || (x + (R & 1) * Bw / 2) % Bw == 0) P.Set(x, y, Scale(P.Get(x, y), K));
			else if (y % Ch == 0) P.Set(x, y, Scale(P.Get(x, y), 1.05f));
		}
	}
	// a tall window: stone surround, frame, panes with a bit of sky in them, optional shutters and iron balcony
	void Window(FPaint& P, int32 x0, int32 y0, int32 w, int32 h, const FColor& Frame, const FColor* Shutter, bool bBalcony, int32 Seed)
	{
		const FColor Gd(38, 50, 66), Gm(58, 76, 96), Gl(116, 144, 166);
		P.Rect(x0 - 2, y0 - 3, x0 + w + 2, y0 + h + 2, Scale(P.Get(x0 - 4, y0 + h / 2), 1.12f));
		P.Rect(x0 + w, y0 - 1, x0 + w + 2, y0 + h + 2, Scale(P.Get(x0 + w + 4, y0 + h / 2), 0.78f));
		P.Rect(x0, y0, x0 + w, y0 + h, Frame);
		const int32 Mid = x0 + w / 2;
		for (int32 y = y0 + 2; y < y0 + h - 1; ++y) for (int32 x = x0 + 2; x < x0 + w - 2; ++x)
		{
			if (x == Mid || x == Mid - 1 || (y - y0) % 14 == 0) continue;
			const float V = (float(y - y0) / h) * 0.6f + 0.25f * N((x - x0) / 5, (y - y0) / 14, Seed);
			P.Set(x, y, ((x - x0) + (y - y0)) % 17 < 3 ? Gl : Bayer(x, y) > V ? Gm : Gd);
		}
		P.Rect(x0, y0, x0 + w, y0 + 2, Scale(Frame, 0.6f));
		if (Shutter)
			for (int32 s = 0; s < 2; ++s)
			{
				const int32 a = s ? x0 + w + 1 : x0 - 11;
				for (int32 y = y0; y < y0 + h; ++y) for (int32 x = a; x < a + 10; ++x) P.Set(x, y, x == a || x == a + 9 || y == y0 || y == y0 + h - 1 ? Scale(*Shutter, 1.12f) : (y - y0) % 3 == 2 ? Scale(*Shutter, 0.72f) : *Shutter);
			}
		if (bBalcony)
		{
			const FColor Ir(40, 42, 50), Il(74, 78, 90);
			const int32 b0 = x0 - 8, b1 = x0 + w + 8, t = y0 + h - 16;
			P.Rect(b0 - 2, y0 + h, b1 + 2, y0 + h + 4, FColor(204, 192, 164)); P.Rect(b0 - 2, y0 + h + 4, b1 + 2, y0 + h + 6, FColor(120, 108, 88));
			P.Rect(b0, t, b1, t + 2, Il); P.Rect(b0, y0 + h - 2, b1, y0 + h, Ir);
			for (int32 x = b0; x < b1; ++x) for (int32 y = t + 2; y < y0 + h - 2; ++y) { const int32 q = (x - b0) % 8, r = (y - t) % 14; if (q == 0 || (q == 4 && (r == 5 || r == 8)) || ((q == 3 || q == 5) && r > 4 && r < 9)) P.Set(x, y, Ir); }
		}
	}
	// a shop: base course, sign band with a word, awning, window with things in it, door
	void Shop(FPaint& P, int32 x0, int32 w, const TCHAR* Word, const FColor& Sign, const FColor& Awn, const FColor& Awn2, int32 Seed)
	{
		const int32 H = P.H;
		const FColor Dark(30, 34, 44);
		P.Rect(x0, 18, x0 + w, H - 4, Sign); P.Rect(x0 + w - 2, 18, x0 + w, H - 4, Scale(Sign, 0.6f));
		P.Rect(x0 + 2, 20, x0 + w - 2, 37, Scale(Sign, 0.8f)); P.Rect(x0, 18, x0 + w, 20, Scale(Sign, 1.35f));
		P.Text(Word, x0 + (w - P.TextWidth(Word, 2)) / 2, 22, 2, 2, FColor(250, 236, 190), FColor(20, 20, 26), true);
		for (int32 y = 56; y < H - 16; ++y) for (int32 x = x0 + 5; x < x0 + w - 5; ++x)
		{
			const int32 lx = x - x0 - 5; const bool bDoor = lx > w - 46 && lx < w - 18;
			FColor C = Ramp({ Dark, FColor(66, 70, 78), FColor(130, 116, 84), FColor(198, 168, 104) }, 0.25f + 0.5f * (float(H - y) / H) * Value(x, y, 12, P.W, P.H, Seed), x, y);
			if (y > H - 46 && !bDoor) { const int32 k = lx / 11; const FColor Goods[5] = { FColor(190, 60, 46), FColor(226, 190, 80), FColor(90, 130, 70), FColor(210, 200, 180), FColor(70, 90, 150) }; if (lx % 11 < 8 && y > H - 46 + int32(Hash(k, 3, Seed) % 12)) C = Goods[Hash(k, 1, Seed) % 5]; }
			if (bDoor && (lx == w - 45 || lx == w - 19 || lx == w - 32)) C = Scale(Sign, 1.2f);
			if (!bDoor && lx % 44 == 0) C = Scale(Sign, 1.2f);
			P.Set(x, y, C);
		}
		// the awning
		for (int32 y = 38; y < 60; ++y) for (int32 x = x0 - 2; x < x0 + w + 2; ++x)
		{
			const bool bA = ((x - x0 + 400) / 10) & 1; const int32 Scal = y > 54 ? ((x - x0 + 400) % 10 < 2 || (x - x0 + 400) % 10 > 7 ? 1 : 0) : 0;
			if (y >= 59 - Scal * 2) continue;
			P.Set(x, y, Scale(bA ? Awn : Awn2, y < 40 ? 1.15f : y > 54 ? 0.72f : 1.02f - (y - 40) * 0.012f));
		}
		for (int32 y = 60; y < 64; ++y) for (int32 x = x0; x < x0 + w; ++x) P.Set(x, y, Scale(P.Get(x, y), 0.6f));
	}
	// a round-headed tree or pine on a clear tile, lit from the upper left
	void Leaves(FPaint& P, float Cx, float Cy, float Rx, float Ry, const TArray<FColor>& Pal, int32 Seed, float Bite = 0.28f)
	{
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
		{
			const float dx = (x - Cx) / Rx, dy = (y - Cy) / Ry, R = FMath::Sqrt(dx * dx + dy * dy);
			const float Cl = Value(x, y, 7, 256, 256, Seed), Fi = N(x / 2, y / 2, Seed + 5);
			if (R > 1.f - Bite * Cl - 0.06f * Fi) continue;
			const float L = 0.56f - 0.36f * dx - 0.44f * dy + 0.75f * (Cl - 0.5f) + 0.25f * (Fi - 0.5f);
			P.Set(x, y, Ramp(Pal, L, x, y));
		}
	}
	void Outline(FPaint& P, const FColor& C)
	{
		TArray<int32> E;
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
			if (P.Get(x, y).A < 128 && ((x > 0 && P.Get(x - 1, y).A > 128) || (x < P.W - 1 && P.Get(x + 1, y).A > 128) || (y > 0 && P.Get(x, y - 1).A > 128) || (y < P.H - 1 && P.Get(x, y + 1).A > 128))) E.Add(y * P.W + x);
		for (int32 i : E) P.Set(i % P.W, i / P.W, C);
	}
	// trees, flags and the rest of the cut-outs: a clear border, not a wrapped one
	void PadClear(FPaint& P) { for (int32 y = -2; y < P.H + 2; ++y) for (int32 x = -2; x < P.W + 2; ++x) if (x < 0 || y < 0 || x >= P.W || y >= P.H) P.Px[(P.Y + y) * P.SW + P.X + x] = Clear; }
}

void FPFStadium3D::PaintMaterials19(TArray<FColor>& Px, const TFunctionRef<FPFPaint(int32, int32, int32)>& Alloc, const FColor& Seat, const FColor& SeatTrim, bool bNight, bool bSunset)
{
	const TArray<FColor> Cream = { FColor(128, 112, 86), FColor(164, 148, 116), FColor(194, 178, 144), FColor(214, 200, 166), FColor(230, 218, 188) };
	const TArray<FColor> White = { FColor(150, 146, 138), FColor(184, 180, 170), FColor(210, 206, 196), FColor(230, 227, 218), FColor(244, 242, 234) };
	const TArray<FColor> Grey = { FColor(84, 86, 88), FColor(112, 113, 112), FColor(138, 138, 134), FColor(162, 160, 154), FColor(184, 182, 174) };
	const TArray<FColor> Brick = { FColor(92, 44, 34), FColor(122, 58, 42), FColor(148, 74, 52), FColor(170, 92, 64), FColor(190, 112, 80) };
	const TArray<FColor> Zinc = { FColor(62, 72, 86), FColor(82, 94, 108), FColor(104, 116, 130), FColor(128, 140, 152), FColor(156, 166, 176) };
	const FColor Wh(238, 236, 228);

	// the walkers first (the widest tile): 8 people, 4 steps from the front and 4 from behind, out of the two sheets in hand
	{
		FPaint P = Alloc(MWalkers, 1024, 320);
		if (P.W == 1024)
		{
			P.Fill(Clear);
			static const int32 Who[8] = { 0, 3, 5, 7, 9, 12, 15, 18 };
			TArray<FColor> A; A.SetNumZeroed(64 * 80);
			for (int32 w = 0; w < 8; ++w)
				for (int32 b = 0; b < 2; ++b)
				{
					const FColor* Cell = &Px[((b ? FrontRows : 0) + FMath::Min(1, FrontRows - 1)) * CellH * SheetW + Who[w] * 64];
					if (bTurned) Cell = &Px[((b ? 8 : 0) + 1) * CellH * SheetW + 2048 + Who[w] * 64];
					for (int32 f = 0; f < 4; ++f)
					{
						PFFans19::Walk(Cell, SheetW, A.GetData(), 64, f);
						for (int32 y = 0; y < 80; ++y) for (int32 x = 0; x < 64; ++x) P.Set(((w % 4) * 4 + f) * 64 + x, ((w / 4) * 2 + b) * 80 + y, A[y * 64 + x]);
					}
				}
			PadClear(P);
		}
	}
	// ------------------------------------------------------------------------ house fronts
	{
		// the tall stone house of the capital: two floors, balconies on the upper one
		FPaint P = Alloc(MFacA, 288, 192); Render(P, Cream, 0.66f, 901); Courses(P, 24, 96, 0.93f);
		for (int32 f = 0; f < 2; ++f)
			for (int32 b = 0; b < 3; ++b) Window(P, b * 96 + 34, f * 96 + 18, 28, 62, Wh, nullptr, f == 0 || b == 1, 910 + f * 3 + b);
		for (int32 x = 0; x < P.W; ++x) { P.Set(x, 0, Cream[4]); P.Set(x, 1, Cream[3]); P.Set(x, 2, Cream[0]); P.Set(x, 96, Cream[4]); P.Set(x, 97, Cream[0]); }
		P.Pad();
	}
	{ FPaint P = Alloc(MFacAShop, 288, 128); Render(P, Cream, 0.55f, 920); Courses(P, 16, 64, 0.85f); Shop(P, 8, 128, TEXT("CAFE"), FColor(126, 36, 36), FColor(186, 48, 44), FColor(236, 228, 208), 921); Shop(P, 152, 128, TEXT("TABAC"), FColor(34, 70, 58), FColor(40, 104, 78), FColor(228, 224, 204), 922); for (int32 x = 0; x < P.W; ++x) { P.Set(x, 0, Cream[4]); P.Set(x, 1, Cream[4]); P.Set(x, 2, Cream[1]); P.Set(x, 3, Cream[0]); } P.Pad(); }
	{ FPaint P = Alloc(MFacAShop2, 288, 128); Render(P, Cream, 0.55f, 923); Courses(P, 16, 64, 0.85f); Shop(P, 8, 164, TEXT("BRASSERIE"), FColor(38, 48, 92), FColor(56, 76, 150), FColor(236, 232, 214), 924); Shop(P, 184, 96, TEXT("PAIN"), FColor(150, 104, 46), FColor(222, 160, 62), FColor(244, 232, 200), 925); for (int32 x = 0; x < P.W; ++x) { P.Set(x, 0, Cream[4]); P.Set(x, 1, Cream[4]); P.Set(x, 2, Cream[1]); P.Set(x, 3, Cream[0]); } P.Pad(); }
	{
		// the steep zinc roof with its round-headed dormers
		FPaint P = Alloc(MMansard, 144, 92);
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x) P.Set(x, y, x % 24 == 0 ? Zinc[4] : x % 24 == 1 ? Zinc[0] : Ramp(Zinc, 0.46f + 0.3f * (Value(x, y, 20, P.W, P.H, 931) - 0.5f) - 0.15f * y / P.H, x, y));
		P.Rect(50, 22, 94, 84, Cream[3]); P.Rect(50, 22, 52, 84, Cream[4]); P.Rect(92, 22, 96, 84, Zinc[0]);
		for (int32 y = 8; y < 22; ++y) { const int32 h = int32(FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square((22 - y) / 14.f))) * 25); P.Rect(72 - h, y, 72 + h, y + 1, y < 11 ? Zinc[4] : Zinc[3]); }
		Window(P, 60, 30, 24, 46, Wh, nullptr, false, 933);
		P.Rect(0, 86, P.W, 89, Cream[4]); P.Rect(0, 89, P.W, 92, Cream[0]); P.Pad();
	}
	{
		// a rendered house with shutters (the tint gives it its colour): one floor, two windows
		FPaint P = Alloc(MFacB, 192, 96); Render(P, White, 0.72f, 940, 0.3f);
		const FColor Sh(96, 132, 150); for (int32 b = 0; b < 2; ++b) Window(P, b * 96 + 36, 22, 24, 52, Wh, &Sh, false, 941 + b);
		for (int32 i = 0; i < 5; ++i) P.Set(90 + i, 74 + i % 2, White[1]);
		P.Pad();
	}
	{
		FPaint P = Alloc(MFacBShop, 288, 112); Render(P, White, 0.6f, 945, 0.3f);
		P.Rect(0, 96, P.W, 112, White[0]); Shop(P, 10, 150, TEXT("PIZZA"), FColor(40, 92, 70), FColor(50, 130, 84), FColor(240, 236, 220), 946);
		const FColor Dr(96, 62, 40); P.Rect(190, 34, 222, 112, White[4]); P.Rect(194, 38, 218, 112, Dr); P.Rect(194, 38, 218, 40, Scale(Dr, 0.5f)); for (int32 y = 46; y < 108; y += 20) { P.Rect(198, y, 204, y + 14, Scale(Dr, 0.75f)); P.Rect(208, y, 214, y + 14, Scale(Dr, 0.75f)); }
		const FColor Sh(96, 132, 150); Window(P, 246, 40, 24, 44, Wh, &Sh, false, 947); P.Pad();
	}
	auto BrickWall = [&](FPaint& P, float V, int32 Sd)
	{
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
		{
			const int32 r = y / 4, o = (r & 1) * 5, bx = (x + o) / 10; const bool bM = y % 4 == 3 || (x + o) % 10 == 9;
			P.Set(x, y, bM ? FColor(146, 126, 108) : Scale(Ramp(Brick, V + 0.45f * (N(bx, r, Sd) - 0.5f) + 0.2f * (Value(x, y, 32, P.W, P.H, Sd + 1) - 0.5f), x, y), y % 4 == 0 ? 1.06f : 1.f));
		}
	};
	{
		// the miners' brick row: upper floor
		FPaint P = Alloc(MFacD, 240, 88); BrickWall(P, 0.5f, 950);
		for (int32 b = 0; b < 2; ++b) { const int32 x = b * 120 + 46; P.Rect(x - 5, 14, x + 33, 22, Cream[3]); P.Rect(x - 5, 21, x + 33, 22, Cream[0]); Window(P, x, 22, 28, 44, Wh, nullptr, false, 951 + b); P.Rect(x - 4, 68, x + 32, 72, Cream[2]); }
		P.Rect(0, 0, P.W, 5, Brick[4]); P.Rect(0, 5, P.W, 6, Brick[0]); P.Pad();
	}
	{
		FPaint P = Alloc(MFacDDoor, 240, 96); BrickWall(P, 0.45f, 955);
		const FColor Doors[2] = { FColor(44, 84, 120), FColor(110, 44, 40) };
		for (int32 b = 0; b < 2; ++b)
		{
			const int32 x = b * 120; const FColor D = Doors[b];
			P.Rect(x + 12, 18, x + 42, 96, Cream[3]); P.Rect(x + 16, 24, x + 38, 96, D); P.Rect(x + 16, 24, x + 38, 34, FColor(70, 90, 108)); P.Rect(x + 16, 34, x + 38, 36, Scale(D, 0.5f));
			for (int32 y = 42; y < 90; y += 24) { P.Rect(x + 19, y, x + 25, y + 18, Scale(D, 0.76f)); P.Rect(x + 29, y, x + 35, y + 18, Scale(D, 0.76f)); } P.Rect(x + 34, 64, x + 36, 66, FColor(230, 200, 100));
			P.Rect(x + 59, 20, x + 97, 27, Cream[3]); Window(P, x + 64, 27, 28, 42, Wh, nullptr, false, 956 + b); P.Rect(x + 60, 71, x + 96, 75, Cream[2]);
		}
		P.Rect(0, 90, 12, 96, Grey[1]); P.Pad();
	}
	// ------------------------------------------------------------------------ roofs and stone
	{
		FPaint P = Alloc(MTileRoof, 96, 64);
		const TArray<FColor> T = { FColor(116, 52, 34), FColor(152, 72, 44), FColor(184, 94, 56), FColor(208, 120, 76), FColor(228, 150, 104) };
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
		{
			const int32 r = y / 8, q = x % 8; const float Rnd = FMath::Sin((q + 0.5f) / 8.f * PI);
			P.Set(x, y, Ramp(T, 0.18f + 0.5f * Rnd - (y % 8 == 7 ? 0.35f : 0.f) + 0.4f * (N(x / 8, r, 960) - 0.5f) + 0.2f * (Value(x, y, 32, P.W, P.H, 961) - 0.5f), x, y));
		}
		P.Pad();
	}
	{ FPaint P = Alloc(MZinc, 96, 64); for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x) P.Set(x, y, x % 24 == 0 ? Zinc[4] : x % 24 == 1 ? Zinc[0] : y == 40 ? Zinc[1] : Ramp(Zinc, 0.56f + 0.35f * (Value(x, y, 16, P.W, P.H, 965) - 0.5f), x, y)); P.Pad(); }
	{ FPaint P = Alloc(MGravel, 64, 64); for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x) P.Set(x, y, Ramp(Grey, 0.42f + 0.5f * (N(x, y, 967) - 0.5f), x, y)); P.Pad(); }
	{ FPaint P = Alloc(MStone, 96, 64); Render(P, Cream, 0.6f, 970, 0.4f); Courses(P, 16, 48, 0.82f); P.Pad(); }
	{
		FPaint P = Alloc(MChurchWin, 48, 112); P.Fill(Clear); Render(P, Cream, 0.55f, 972, 0.3f); Courses(P, 16, 48, 0.82f);
		for (int32 y = 8; y < 104; ++y)
		{
			const float h = y < 36 ? 15.f * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square((36 - y) / 28.f))) : 15.f; const int32 a = int32(24 - h), b = int32(24 + h);
			P.Rect(a - 3, y, b + 3, y + 1, Cream[4]); P.Rect(b, y, b + 3, y + 1, Cream[1]);
			for (int32 x = a; x < b; ++x) { const FColor G[4] = { FColor(34, 50, 96), FColor(120, 34, 50), FColor(46, 92, 104), FColor(170, 130, 60) }; P.Set(x, y, x == 24 || x == 23 || y % 16 == 0 ? Cream[0] : Scale(G[Hash(x / 5, y / 6, 973) % 4], 0.75f + 0.3f * Bayer(x, y))); }
		}
		P.Pad();
	}
	{
		FPaint P = Alloc(MRose, 72, 72); Render(P, Cream, 0.55f, 975, 0.3f);
		for (int32 y = 0; y < 72; ++y) for (int32 x = 0; x < 72; ++x)
		{
			const float dx = x - 35.5f, dy = y - 35.5f, R = FMath::Sqrt(dx * dx + dy * dy), A = FMath::Atan2(dy, dx) / (2 * PI) * 12.f;
			if (R > 34) continue;
			const FColor G[4] = { FColor(40, 60, 130), FColor(150, 40, 60), FColor(60, 120, 130), FColor(200, 160, 70) };
			P.Set(x, y, R > 30 || FMath::Abs(R - 15) < 1.2f || (R > 8 && FMath::Abs(A - FMath::RoundToFloat(A)) < 0.07f * 24 / R) ? (dy + dx < 0 ? Cream[4] : Cream[1]) : G[Hash(int32(A + 24), R > 15, 976) % 4]);
		}
		P.Pad();
	}
	{
		FPaint P = Alloc(MClock, 48, 48); Render(P, Cream, 0.6f, 978, 0.2f);
		for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 48; ++x) { const float R = FMath::Sqrt(FMath::Square(x - 23.5f) + FMath::Square(y - 23.5f)); if (R < 23) P.Set(x, y, R > 20 ? FColor(56, 46, 40) : R > 18.6f ? FColor(190, 160, 90) : FColor(244, 240, 226)); }
		for (int32 h = 0; h < 12; ++h) { const float A = h * PI / 6; P.Rect(int32(23 + FMath::Sin(A) * 15.5f), int32(23 - FMath::Cos(A) * 15.5f), int32(25 + FMath::Sin(A) * 15.5f), int32(25 - FMath::Cos(A) * 15.5f), FColor(40, 36, 40)); }
		for (int32 i = 0; i < 13; ++i) P.Rect(23, 24 - i, 25, 25 - i, FColor(30, 28, 34)); for (int32 i = 0; i < 9; ++i) P.Rect(23 + i, 23 + i / 2, 25 + i, 25 + i / 2, FColor(30, 28, 34));
		P.Pad();
	}
	{
		FPaint P = Alloc(MSpireSlate, 64, 64); const TArray<FColor> T = { FColor(44, 50, 62), FColor(60, 68, 82), FColor(80, 90, 104), FColor(104, 114, 128) };
		for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 64; ++x) { const int32 r = y / 6, o = (r & 1) * 4; P.Set(x, y, y % 6 == 5 || (x + o) % 8 == 0 ? T[0] : Ramp(T, 0.5f + 0.6f * (N((x + o) / 8, r, 980) - 0.5f), x, y)); }
		P.Pad();
	}
	// ------------------------------------------------------------------------ water, sand, green
	{
		// four frames under each other, each with its own border
		FPaint All = Alloc(MWater, 128, 68 * 4 - 4);
		if (All.W == 128)
		{
			const TArray<FColor> T = { FColor(22, 66, 98), FColor(30, 86, 120), FColor(44, 108, 142), FColor(74, 140, 166), FColor(150, 196, 206) };
			for (int32 f = 0; f < 4; ++f)
			{
				FPaint P{ Px, SheetW, All.X, All.Y + f * 68, 128, 64 };
				for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 128; ++x)
				{
					const float Ph = f * PI * 0.5f;
					const float W1 = FMath::Sin((x * 2 * PI * 2 / 128.f) + (y * 2 * PI * 5 / 64.f) + Ph + 3.f * Value(x, y, 16, 128, 64, 985)), W2 = FMath::Sin((x * 2 * PI * 3 / 128.f) - (y * 2 * PI * 4 / 64.f) - Ph + 4.f * Value(x, y, 32, 128, 64, 986));
					const float V = 0.32f + 0.17f * W1 + 0.14f * W2; P.Set(x, y, W1 + W2 > 1.62f ? T[4] : Ramp(T, FMath::Min(V, 0.74f), x, y));
				}
				P.Pad();
			}
			Tiles[MWater].H = 64;
		}
	}
	{ FPaint P = Alloc(MSand, 96, 64); const TArray<FColor> T = { FColor(176, 146, 98), FColor(204, 176, 124), FColor(222, 198, 148), FColor(236, 216, 170) }; for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 96; ++x) P.Set(x, y, Ramp(T, 0.6f + 0.5f * (Value(x, y, 8, 96, 64, 990) - 0.5f) + 0.25f * (N(x, y, 991) - 0.5f), x, y)); P.Pad(); }
	{ FPaint P = Alloc(MTurf, 96, 64); const TArray<FColor> T = { FColor(38, 66, 28), FColor(54, 88, 34), FColor(74, 110, 42), FColor(98, 134, 54), FColor(126, 156, 70) }; for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 96; ++x) P.Set(x, y, Ramp(T, 0.46f + 0.6f * (Value(x, y, 16, 96, 64, 993) - 0.5f) + 0.5f * (N(x, y / 2, 994) - 0.5f), x, y)); P.Pad(); }
	const TArray<FColor> Lf = { FColor(26, 48, 24), FColor(40, 70, 30), FColor(58, 94, 38), FColor(82, 122, 48), FColor(118, 152, 64) };
	const TArray<FColor> Pn = { FColor(18, 40, 32), FColor(28, 56, 40), FColor(42, 76, 48), FColor(62, 98, 58), FColor(90, 124, 72) };
	const FColor Trunk(92, 68, 48), TrunkD(58, 42, 32), TrunkL(124, 98, 70);
	auto Bole = [&](FPaint& P, int32 Cx, int32 y0, int32 y1, int32 Hw) { for (int32 y = y0; y < y1; ++y) for (int32 x = -Hw; x <= Hw; ++x) P.Set(Cx + x, y, x == -Hw ? TrunkL : x == Hw ? TrunkD : N(x, y, 5) > 0.7f ? TrunkD : Trunk); };
	{ FPaint P = Alloc(MPine, 72, 96); P.Fill(Clear); Bole(P, 36, 30, 95, 2); for (int32 i = 0; i < 12; ++i) { P.Set(36 + i, 46 - i, TrunkD); P.Set(36 - i, 52 - i, Trunk); } Leaves(P, 36, 22, 33, 15, Pn, 1001); Leaves(P, 22, 30, 20, 10, Pn, 1002); Leaves(P, 54, 32, 16, 9, Pn, 1003); Outline(P, FColor(12, 26, 24)); PadClear(P); }
	{ FPaint P = Alloc(MPlaneTree, 72, 88); P.Fill(Clear); Bole(P, 36, 46, 87, 2); for (int32 y = 50; y < 86; y += 7) P.Rect(35, y, 38, y + 3, FColor(176, 168, 140)); Leaves(P, 36, 30, 33, 28, Lf, 1005); Outline(P, FColor(16, 30, 20)); PadClear(P); }
	{ FPaint P = Alloc(MCypress, 28, 88); P.Fill(Clear); Bole(P, 14, 78, 87, 1); Leaves(P, 14, 44, 12, 42, Pn, 1007, 0.4f); Outline(P, FColor(12, 26, 24)); PadClear(P); }
	{ FPaint P = Alloc(MHedge, 64, 28); P.Fill(Clear); for (int32 k = 0; k < 4; ++k) Leaves(P, 8 + k * 16, 16, 13, 13, Lf, 1010 + k, 0.2f); P.Rect(0, 24, 64, 28, Lf[0]); PadClear(P); }
	{
		FPaint P = Alloc(MPalm, 72, 100); P.Fill(Clear);
		for (int32 y = 26; y < 99; ++y) { const int32 c = 36 + int32(4.f * FMath::Sin((y - 26) / 46.f)); for (int32 x = -2; x <= 2; ++x) P.Set(c + x, y, y % 5 == 0 ? TrunkD : x < 0 ? FColor(170, 142, 104) : FColor(126, 100, 72)); }
		for (int32 k = 0; k < 9; ++k)
		{
			const float A = -PI + k * PI / 8.f;
			for (float t = 0; t < 33; t += 0.5f) { const float x = 36 + FMath::Cos(A) * t, y = 24 + FMath::Sin(A) * t * 0.75f + t * t * 0.022f; for (int32 w = -3; w <= 5; ++w) { const float Wd = 4.5f * (1.f - t / 34.f) + 0.6f; if (FMath::Abs(w) > Wd || (int32(t) % 3 == 0 && w > 1)) continue; P.Set(int32(x), int32(y) + w, w < 0 ? Lf[4] : w < 2 ? Lf[3] : Lf[1]); } }
		}
		Outline(P, FColor(16, 30, 20)); PadClear(P);
	}
	{ FPaint P = Alloc(MCobble, 96, 64); for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 96; ++x) { const int32 r = y / 6, o = (r & 1) * 4, c = (x + o) / 8; P.Set(x, y, y % 6 == 5 || (x + o) % 8 == 7 || r == 10 ? Grey[0] : Ramp(Grey, 0.45f + 0.6f * (N(c, r, 1015) - 0.5f) + (y % 6 == 0 ? 0.12f : 0.f), x, y)); } P.Pad(); }
	{ FPaint P = Alloc(MRails, 64, 48); for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 64; ++x) { FColor C = Ramp(Grey, 0.3f + 0.6f * (N(x, y, 1017) - 0.5f), x, y); if (x % 32 < 12 && y > 4 && y < 44) C = Scale(FColor(96, 74, 56), 0.8f + 0.3f * N(x / 3, y, 1018)); for (int32 r : { 12, 33 }) { if (y == r || y == r + 1) C = FColor(184, 178, 168); if (y == r + 2) C = FColor(70, 54, 46); } P.Set(x, y, C); } P.Pad(); }
	// ------------------------------------------------------------------------ things that move
	{
		// the side of a tram: cream over the town's colour, doors, a row of windows with heads in them
		FPaint P = Alloc(MTramSide, 384, 92);
		const FColor Bd(196, 60, 48), Cr(236, 228, 206);
		for (int32 y = 0; y < 92; ++y) for (int32 x = 0; x < 384; ++x) P.Set(x, y, y < 6 ? FColor(150, 152, 156) : y < 50 ? Scale(Cr, y < 9 ? 1.05f : 0.96f) : y < 54 ? FColor(246, 206, 92) : y < 80 ? Scale(Bd, y > 74 ? 0.78f : 1.f) : FColor(40, 42, 48));
		for (int32 x = 12; x < 372; x += 45)
		{
			const bool bDr = (x / 45) % 3 == 1; P.Rect(x, 14, x + 36, bDr ? 76 : 44, FColor(40, 52, 68)); for (int32 k = 0; k < 10; ++k) P.Rect(x + 4 + k, 14 + k * 2, x + 8 + k, 16 + k * 2, FColor(110, 140, 160));
			if (bDr) { P.Rect(x + 17, 14, x + 19, 76, Cr); P.Rect(x, 14, x + 1, 76, Cr); P.Rect(x + 35, 14, x + 36, 76, Cr); }
			else for (int32 h = 0; h < 2; ++h) if (Hash(x, h, 1021) % 3) { const int32 Hx = x + 6 + h * 16; P.Rect(Hx, 28, Hx + 9, 38, FColor(196, 146, 110)); P.Rect(Hx, 26, Hx + 9, 30, FColor(60, 42, 34)); P.Rect(Hx - 3, 38, Hx + 12, 44, FColor(70, 90, 140)); }
		}
		for (int32 x : { 40, 70, 310, 340 }) P.Rect(x - 9, 80, x + 9, 91, FColor(24, 24, 28)); P.Pad();
	}
	{ FPaint P = Alloc(MTramFront, 72, 92); for (int32 y = 0; y < 92; ++y) for (int32 x = 0; x < 72; ++x) P.Set(x, y, y < 6 ? FColor(150, 152, 156) : y < 50 ? FColor(228, 220, 198) : y < 54 ? FColor(246, 206, 92) : y < 80 ? FColor(186, 56, 46) : FColor(40, 42, 48)); P.Rect(8, 16, 64, 46, FColor(40, 52, 68)); for (int32 k = 0; k < 14; ++k) P.Rect(14 + k, 16 + k * 2, 20 + k, 18 + k * 2, FColor(110, 140, 160)); P.Rect(22, 8, 50, 14, FColor(30, 30, 30)); P.Rect(26, 10, 46, 12, FColor(250, 190, 60)); P.Rect(10, 62, 20, 70, FColor(255, 244, 190)); P.Rect(52, 62, 62, 70, FColor(255, 244, 190)); P.Pad(); }
	{ FPaint P = Alloc(MBusSide, 288, 88); for (int32 y = 0; y < 88; ++y) for (int32 x = 0; x < 288; ++x) P.Set(x, y, y < 4 ? FColor(220, 220, 212) : y < 46 ? FColor(226, 226, 214) : y < 72 ? FColor(54, 128, 104) : y < 76 ? FColor(30, 78, 64) : FColor(34, 36, 42)); for (int32 x = 10; x < 276; x += 34) { P.Rect(x, 10, x + 30, (x == 10 || x == 146) ? 72 : 42, FColor(42, 54, 68)); P.Rect(x + 4, 12, x + 9, 40, FColor(104, 132, 150)); } for (int32 c : { 52, 226 }) for (int32 y = 62; y < 88; ++y) for (int32 x = c - 14; x < c + 14; ++x) { const float R = FMath::Sqrt(FMath::Square(x - c + 0.5f) + FMath::Square(y - 75.f)); if (R < 13) P.Set(x, y, R < 5 ? FColor(150, 150, 150) : FColor(24, 24, 28)); } P.Pad(); }
	{
		// a car from the side (the tint is its paint): glass, wheels, a light at each end
		FPaint P = Alloc(MCarSide, 192, 46); P.Fill(Clear);
		for (int32 y = 0; y < 40; ++y) for (int32 x = 0; x < 192; ++x)
		{
			const float Top = x < 34 ? 18 - x * 0.05f : x < 58 ? 17 - (x - 34) * 0.65f : x < 128 ? 1 : x < 158 ? 1 + (x - 128) * 0.52f : 17 + (x - 158) * 0.06f;
			if (y < Top) continue;
			const bool bGl = y > Top + 3 && y < 17 && x > 42 && x < 150; const bool bPl = x == 92 || x == 93;
			P.Set(x, y, bGl && !bPl ? (((x + y) % 40) < 6 ? FColor(150, 176, 190) : FColor(44, 56, 70)) : y < Top + 2 ? FColor(250, 250, 250) : y > 34 ? FColor(130, 130, 130) : y == 25 ? FColor(150, 150, 150) : y < 22 ? FColor(236, 236, 236) : FColor(206, 206, 206));
		}
		P.Rect(0, 20, 5, 26, FColor(255, 240, 180)); P.Rect(187, 20, 192, 27, FColor(220, 60, 50)); P.Rect(74, 24, 82, 26, FColor(80, 80, 80)); P.Rect(114, 24, 122, 26, FColor(80, 80, 80));
		for (int32 c : { 38, 152 }) for (int32 y = 24; y < 46; ++y) for (int32 x = c - 13; x < c + 13; ++x) { const float R = FMath::Sqrt(FMath::Square(x - c + 0.5f) + FMath::Square(y - 34.5f)); if (R < 11.5f) P.Set(x, y, R < 5 ? FColor(176, 178, 182) : FColor(24, 24, 28)); else if (R < 13 && y < 36) P.Set(x, y, FColor(60, 60, 60)); }
		PadClear(P);
	}
	{ FPaint P = Alloc(MCarFront, 56, 46); P.Fill(Clear); for (int32 y = 0; y < 42; ++y) for (int32 x = 0; x < 56; ++x) { const int32 In = y < 18 ? 8 - y / 3 : 0; if (x < In || x >= 56 - In) continue; P.Set(x, y, y > 4 && y < 17 && x > In + 2 && x < 53 - In ? ((x + y) % 24 < 4 ? FColor(150, 176, 190) : FColor(44, 56, 70)) : y < 2 ? FColor(250, 250, 250) : y > 34 ? FColor(110, 110, 110) : FColor(216, 216, 216)); } P.Rect(3, 22, 13, 29, FColor(255, 246, 196)); P.Rect(43, 22, 53, 29, FColor(255, 246, 196)); P.Rect(18, 24, 38, 29, FColor(50, 50, 54)); P.Rect(20, 31, 36, 35, FColor(240, 226, 120)); P.Rect(3, 40, 13, 46, FColor(24, 24, 28)); P.Rect(43, 40, 53, 46, FColor(24, 24, 28)); PadClear(P); }
	{ FPaint P = Alloc(MHull, 96, 64); for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 96; ++x) { float V = 0.6f + 0.4f * (Value(x, y * 0.4f, 16, 96, 64, 1030) - 0.5f) - (x % 32 == 0 ? 0.2f : 0.f); const FColor Up(226, 226, 222), Lw(168, 52, 44); P.Set(x, y, Scale(y < 44 ? Up : y < 47 ? FColor(40, 44, 54) : Lw, 0.8f + 0.28f * V - (N(x / 2, y / 6, 1031) > 0.94f ? 0.2f : 0.f))); } P.Pad(); }
	{ FPaint P = Alloc(MContainer, 72, 48); for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 72; ++x) P.Set(x, y, Scale(FColor(232, 232, 232), (y < 3 || y > 44 || x < 3 || x > 68 ? 0.72f : x % 6 < 3 ? 1.f : 0.8f) - (N(x, y / 4, 1033) > 0.95f ? 0.12f : 0.f))); P.Pad(); }
	{ FPaint P = Alloc(MCraneLat, 32, 32); P.Fill(Clear); const FColor C(232, 170, 44), D(168, 112, 28); P.Rect(0, 0, 32, 3, C); P.Rect(0, 29, 32, 32, D); for (int32 i = 0; i < 32; ++i) { const int32 a = i < 16 ? i * 2 : 63 - i * 2; P.Rect(i, FMath::Clamp(a, 0, 30), i + 1, FMath::Clamp(a, 0, 30) + 3, i < 16 ? C : D); } P.Rect(0, 0, 2, 32, D); P.Pad(); }
	// ------------------------------------------------------------------------ light, smoke, birds, flags
	{ FPaint P = Alloc(MLitWin, 24, 48); for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 24; ++x) { const bool bBar = x == 11 || x == 12 || y % 14 == 13; P.Set(x, y, bBar ? FColor(120, 84, 50) : Ramp({ FColor(212, 142, 60), FColor(240, 184, 92), FColor(255, 222, 140), FColor(255, 240, 190) }, 0.75f - 0.5f * FMath::Abs(y - 16) / 32.f + (x < 4 || x > 19 ? -0.3f : 0.f), x, y)); } P.Pad(); }
	{ FPaint P = Alloc(MLitShop, 64, 48); for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 64; ++x) { FColor C = Ramp({ FColor(206, 136, 56), FColor(242, 190, 100), FColor(255, 230, 160), FColor(255, 246, 210) }, 0.85f - 0.6f * y / 48.f, x, y); if (y > 26 && x % 11 < 8 && y > 28 + int32(Hash(x / 11, 0, 1040) % 10)) C = Scale(C, 0.6f); P.Set(x, y, C); } P.Pad(); }
	{
		// a puff in four ages: round and whole, then more and more holes
		FPaint P = Alloc(MSmokeA, 96, 24); P.Fill(Clear);
		for (int32 f = 0; f < 4; ++f) for (int32 y = 0; y < 24; ++y) for (int32 x = 0; x < 24; ++x)
		{
			const float dx = x - 11.5f, dy = y - 11.5f, R = FMath::Sqrt(dx * dx + dy * dy) / (11.5f - 2.f * Value(x + f * 24, y, 6, 96, 24, 1045));
			const float Full = 1.12f - 0.24f * f - 0.35f * R * R;
			if (R > 1.f || Full < Bayer(x, y)) continue;
			P.Set(f * 24 + x, y, Ramp({ FColor(150, 150, 154), FColor(186, 186, 190), FColor(218, 218, 220), FColor(244, 244, 242) }, 0.62f - 0.035f * dx - 0.045f * dy, x, y));
		}
		PadClear(P);
	}
	{
		FPaint P = Alloc(MBird, 56, 10); P.Fill(Clear); const FColor C(236, 236, 232), D(70, 74, 84);
		static const int32 Up[4] = { -3, 0, 3, 0 };
		for (int32 f = 0; f < 4; ++f) for (int32 i = -6; i <= 6; ++i) { const int32 a = FMath::Abs(i), y = 5 + (a < 2 ? 0 : (Up[f] * (a - 1)) / 5); P.Set(f * 14 + 7 + i, y, a > 4 ? D : C); if (a < 3) P.Set(f * 14 + 7 + i, y + 1, FColor(170, 172, 176)); }
		PadClear(P);
	}
	{
		// the national flag on its mast, 4 frames: blue, white, red in hard folds
		FPaint P = Alloc(MTricolore, 160, 26); P.Fill(Clear);
		for (int32 f = 0; f < 4; ++f) for (int32 x = 0; x < 38; ++x)
		{
			const float W = FMath::Sin(x * 0.28f - f * PI * 0.5f) * FMath::Min(1.f, x / 10.f); const int32 Dy = FMath::RoundToInt(W * 2.f) + 2;
			for (int32 y = 0; y < 22; ++y) P.Set(f * 40 + x, y + Dy, Scale(x < 13 ? FColor(36, 60, 150) : x < 26 ? FColor(240, 240, 236) : FColor(206, 44, 48), FMath::Cos(x * 0.28f - f * PI * 0.5f) > 0.3f ? 1.05f : FMath::Cos(x * 0.28f - f * PI * 0.5f) < -0.4f ? 0.78f : 0.93f));
		}
		PadClear(P);
	}
	// ------------------------------------------------------------------------ the new grounds
	{ FPaint P = Alloc(MRibs, 32, 64); for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 32; ++x) P.Set(x, y, x < 4 ? FColor(242, 242, 238) : x < 22 ? Ramp(White, 0.75f + 0.2f * (N(x, y, 1050) - 0.5f), x, y) : x < 28 ? White[1] : White[0]); P.Pad(); }
	{
		// grey concrete panels with a board-marked grain, joints, bolt holes, streaks under the top joint
		FPaint P = Alloc(MPanel, 144, 96); const TArray<FColor> Cc = { FColor(98, 96, 92), FColor(124, 122, 116), FColor(148, 146, 138), FColor(170, 167, 158), FColor(190, 187, 177) };
		for (int32 y = 0; y < 96; ++y) for (int32 x = 0; x < 144; ++x)
		{
			const bool bJ = x % 72 == 0 || y % 48 == 0; const int32 lx = x % 72, ly = y % 48;
			const float St = FMath::Max(0.f, Value(x, 0, 6, 144, 96, 1052) - 0.62f) * FMath::Max(0.f, 1.f - ly / 36.f);
			P.Set(x, y, bJ ? Cc[0] : ((lx == 8 || lx == 64) && (ly == 8 || ly == 40)) ? Cc[0] : Ramp(Cc, 0.58f + 0.3f * (Value(x, y, 24, 144, 96, 1053) - 0.5f) - 0.9f * St + 0.12f * (N(x, y / 4, 1054) - 0.5f) + (ly == 1 ? 0.2f : 0.f), x, y));
		}
		P.Pad();
	}
	{ FPaint P = Alloc(MGlass, 96, 64); for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 96; ++x) { const int32 a = x % 48, b = y % 32; const bool bM = a < 2 || b < 2; const float V = 0.3f + 0.35f * N(x / 48, y / 32, 1056) + ((a + b) % 46 < 8 ? 0.35f : 0.f); P.Set(x, y, bM ? (a == 0 || b == 0 ? FColor(210, 214, 216) : FColor(140, 148, 154)) : Ramp({ FColor(36, 56, 76), FColor(54, 82, 106), FColor(82, 116, 138), FColor(134, 170, 186) }, V, x, y)); } P.Pad(); }
	{ FPaint P = Alloc(MTerraceStep, 128, 32); for (int32 y = 0; y < 32; ++y) for (int32 x = 0; x < 128; ++x) P.Set(x, y, y < 2 ? FColor(206, 190, 110) : Ramp(Grey, 0.5f + 0.4f * (Value(x, y, 12, 128, 32, 1058) - 0.5f) + 0.2f * (N(x, y, 1059) - 0.5f), x, y)); P.Pad(); }
	{ FPaint P = Alloc(MRailing, 64, 38); P.Fill(Clear); const FColor C(206, 208, 206), D(120, 124, 128); P.Rect(0, 0, 64, 2, C); P.Rect(0, 2, 64, 3, D); P.Rect(0, 18, 64, 20, D); P.Rect(0, 0, 3, 38, C); P.Rect(3, 0, 4, 38, D); for (int32 x = 12; x < 64; x += 8) P.Rect(x, 3, x + 1, 36, D); P.Rect(0, 35, 64, 37, D); for (int32 y = -2; y < 40; ++y) for (int32 x = -2; x < 66; ++x) if (x < 0 || x >= 64) P.Px[(P.Y + y) * P.SW + P.X + x] = y < 0 || y >= 38 ? Clear : P.Get(x, y); else if (y < 0 || y >= 38) P.Px[(P.Y + y) * P.SW + P.X + x] = Clear; }
	{ FPaint P = Alloc(MRoofWhite, 96, 96); for (int32 y = 0; y < 96; ++y) for (int32 x = 0; x < 96; ++x) P.Set(x, y, x % 48 == 0 ? FColor(250, 250, 250) : x % 48 == 1 ? White[0] : y % 48 == 47 ? White[1] : Ramp(White, 0.78f + 0.25f * (Value(x, y, 24, 96, 96, 1062) - 0.5f), x, y)); P.Pad(); }
	{ FPaint P = Alloc(MBrickPale, 96, 48); for (int32 y = 0; y < 48; ++y) for (int32 x = 0; x < 96; ++x) { const int32 r = y / 4, o = (r & 1) * 6; const TArray<FColor> T = { FColor(150, 116, 86), FColor(178, 142, 104), FColor(202, 168, 126), FColor(220, 190, 150) }; P.Set(x, y, y % 4 == 3 || (x + o) % 12 == 11 ? FColor(196, 184, 162) : Ramp(T, 0.5f + 0.6f * (N((x + o) / 12, r, 1065) - 0.5f), x, y)); } P.Pad(); }
	{ FPaint P = Alloc(MStall, 64, 72); P.Fill(Clear); const FColor A(204, 52, 48), B(240, 236, 222); for (int32 y = 0; y < 22; ++y) for (int32 x = 0; x < 64; ++x) { const int32 In = FMath::Max(0, 6 - y / 2); if (x < In || x >= 64 - In || (y > 17 && (x % 8 < 1 || x % 8 > 6))) continue; P.Set(x, y, Scale((x / 8) & 1 ? A : B, y < 2 ? 1.1f : y > 16 ? 0.76f : 1.f)); } P.Rect(4, 22, 7, 71, FColor(150, 150, 152)); P.Rect(57, 22, 60, 71, FColor(150, 150, 152)); P.Rect(2, 46, 62, 70, FColor(120, 84, 54)); P.Rect(2, 46, 62, 49, FColor(170, 126, 84)); for (int32 k = 0; k < 7; ++k) P.Rect(6 + k * 8, 40 + (k & 1), 11 + k * 8, 46, FColor(uint8(120 + 37 * (k % 4)), uint8(90 + 50 * (k % 3)), 60)); P.Rect(26, 26, 36, 36, FColor(206, 156, 120)); P.Rect(26, 24, 36, 28, FColor(60, 40, 30)); P.Rect(23, 36, 39, 46, FColor(236, 236, 236)); PadClear(P); }
	{
		// umbrellas: four colours, a dome of ribs
		FPaint P = Alloc(MUmbrella, 160, 26); P.Fill(Clear);
		const FColor Cs[4] = { FColor(44, 56, 96), FColor(150, 40, 44), FColor(52, 52, 58), Seat };
		for (int32 u = 0; u < 4; ++u)
		{
			for (int32 y = 1; y < 15; ++y) { const int32 h = int32(19.f * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Square((15 - y) / 14.5f)))); for (int32 x = -h; x <= h; ++x) { if (y > 12 && FMath::Abs(x) % 10 > 6) continue; const int32 q = int32(FMath::Abs(x) * 19 / FMath::Max(1, h)); P.Set(u * 40 + 20 + x, y, Scale(Cs[u], (q % 10 == 0 ? 0.65f : 1.f) * (x < -4 && y < 8 ? 1.35f : x > 6 ? 0.75f : 1.05f))); } }
			P.Rect(u * 40 + 20, 14, u * 40 + 21, 26, FColor(180, 180, 184)); P.Set(u * 40 + 20, 0, FColor(180, 180, 184));
		}
		PadClear(P);
	}
	// the press (three men, facing screen-left then screen-right) and the stewards (the same), out of the supporters' own art
	if (FrontRows >= 8)
		for (int32 k = 0; k < 12; ++k)
		{
			static const int32 Press[3] = { 3, 9, 12 }, Guard[3] = { 6, 0, 15 };
			FPaint P = Alloc(MCrew0 + k, 64, 80); if (P.W != 64) continue;
			TArray<FColor> A; A.SetNumZeroed(64 * 80);
			const bool bPress = k < 6;
			PFFans19::CrewCell(Px, SheetW, (bPress ? Press : Guard)[(k % 6) / 2], bPress ? 0 : 2, 2 + (k & 1), A.GetData(), 64);
			for (int32 y = 0; y < 80; ++y) for (int32 x = 0; x < 64; ++x) P.Set(x, y, A[y * 64 + x]);
			PadClear(P);
		}

	// the light of a lamp in the evening: five hard steps, added to what is there
	{
		UTexture2D* T = UTexture2D::CreateTransient(64, 64, PF_B8G8R8A8);
		if (T)
		{
			TArray<FColor> G; G.SetNum(64 * 64);
			for (int32 y = 0; y < 64; ++y) for (int32 x = 0; x < 64; ++x)
			{
				const float R = FMath::Sqrt(FMath::Square(x - 31.5f) + FMath::Square(y - 31.5f)) / 32.f;
				const float V = FMath::Square(FMath::Max(0.f, 1.f - R)) * 5.f; int32 I = FMath::FloorToInt(V); if (V - I > Bayer(x, y)) ++I;
				const uint8 L = uint8(FMath::Min(I, 5) * 255 / 5); G[y * 64 + x] = FColor(L, L, L, L);
			}
			T->Filter = TF_Nearest; T->SRGB = true; T->NeverStream = true; T->LODGroup = TEXTUREGROUP_Pixels2D;
			FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), G.GetData(), G.Num() * 4);
			T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); GlowTex = T;
		}
	}
}

// ------------------------------------------------------------------------------------------------ weather on the materials
// weather19. Snow (2): it lies on every surface that looks up, thick on the roofs, trodden through on the aisles, a line along
// the top of every board and wall. Rain (1): concrete and tar go dark, with a broken shine. Only the sheet changes, so it
// costs nothing to draw.
void FPFStadium3D::DressWeather(TArray<FColor>& Px)
{
	static const bool bOn = PF::NewLook(TEXT("weather19"));
	if (!bOn || (Weather != 1 && Weather != 2)) return;
	auto Tile = [&](int32 M) { const FTile& T = Tiles[M]; return FPaint{ Px, SheetW, T.X, T.Y, T.W, T.H }; };
	if (Weather == 1)
	{
		for (int32 M : { MTread, MAisle, MCoping, MTarmac, MPaving, MRunoff, MTileRoof, MZinc, MGravel, MCobble, MRoof, MSlate, MRoofWhite, MTerraceStep, MPanel, MRiser, MSpireSlate, MSand, MMansard })
		{
			if (!Tiles.IsValidIndex(M) || Tiles[M].W < 8) continue;
			FPaint P = Tile(M);
			const bool bFlat = M == MTarmac || M == MPaving || M == MTread || M == MAisle || M == MCobble || M == MTerraceStep || M == MGravel;
			for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
			{
				const FColor C = P.Get(x, y); if (C.A < 128) continue;
				const float W = Value(x, y, 20, P.W, P.H, 1101);
				FColor D = Mix(Scale(C, bFlat ? 0.66f : 0.78f), FColor(52, 66, 88), 0.16f);
				if (bFlat && W > 0.62f) D = Mix(D, FColor(150, 168, 188), W + 0.12f * (Bayer(x, y) - 0.5f) > 0.70f ? 0.42f : 0.2f);
				P.Set(x, y, D);
			}
			P.Pad();
		}
		return;
	}
	const TArray<FColor> Sn = { FColor(150, 164, 190), FColor(186, 198, 216), FColor(214, 222, 234), FColor(236, 241, 247), FColor(250, 252, 255) };
	struct FLie { int32 M; float Cover; };   // how much of it is white
	for (const FLie& L : { FLie{ MRoof, 0.94f }, FLie{ MSlate, 0.9f }, FLie{ MTileRoof, 0.88f }, FLie{ MZinc, 0.9f }, FLie{ MGravel, 0.96f }, FLie{ MSpireSlate, 0.62f }, FLie{ MRoofWhite, 0.97f }, FLie{ MCoping, 0.9f }, FLie{ MPaving, 0.72f },
		FLie{ MTarmac, 0.58f }, FLie{ MCobble, 0.62f }, FLie{ MRunoff, 0.8f }, FLie{ MSand, 0.8f }, FLie{ MTurf, 0.85f }, FLie{ MTread, 0.36f }, FLie{ MAisle, 0.3f }, FLie{ MTerraceStep, 0.34f }, FLie{ MSeatPan, 0.45f }, FLie{ MPerspex, 0.6f }, FLie{ MRails, 0.5f }, FLie{ MMansard, 0.4f } })
	{
		if (!Tiles.IsValidIndex(L.M) || Tiles[L.M].W < 8) continue;
		FPaint P = Tile(L.M);
		for (int32 y = 0; y < P.H; ++y) for (int32 x = 0; x < P.W; ++x)
		{
			const FColor C = P.Get(x, y); if (C.A < 128) continue;
			const float H = 0.75f * Value(x, y, FMath::Min(24, P.W / 2), P.W, P.H, 1110 + L.M) + 0.25f * Value(x, y, 6, P.W, P.H, 1111 + L.M);
			const float Lum = (C.R + C.G + C.B) / 765.f;
			if (H + 0.10f * (Bayer(x, y) - 0.5f) < 1.f - L.Cover + 0.02f) { P.Set(x, y, Mix(Scale(C, 0.8f), FColor(96, 110, 134), 0.2f)); continue; }
			P.Set(x, y, Ramp(Sn, 0.52f + 0.5f * (H - 0.5f) + 0.5f * (Lum - 0.5f), x, y));
		}
		P.Pad();
	}
	// a cap along the top edge of what stands up, uneven by a texel or two
	auto Cap = [&](int32 M, int32 Deep)
	{
		if (!Tiles.IsValidIndex(M) || Tiles[M].W < 8) return;
		FPaint P = Tile(M);
		for (int32 x = 0; x < P.W; ++x) { const int32 d = Deep - 1 + int32(2.4f * Value(x, 0, 6, P.W, 8, 1120 + M)); for (int32 y = 0; y < d && y < P.H; ++y) if (P.Get(x, y).A > 128) P.Set(x, y, y == d - 1 ? Sn[1] : y == 0 ? Sn[4] : Sn[3]); }
		P.Pad();
	};
	for (int32 b = 0; b < NBoards; ++b) Cap(MBoard0 + b, 4);
	for (int32 M : { MWallGreen, MBoardBack, MSeatBack, MSeatRear, MCar, MTramSide, MBusSide, MContainer }) Cap(M, 3);
	// trees: white where a leaf has nothing over it
	for (int32 M : { MTree, MPine, MPlaneTree, MCypress, MHedge, MPalm, MCarSide, MCarFront, MStall, MUmbrella, MRailing })
	{
		if (!Tiles.IsValidIndex(M) || Tiles[M].W < 8) continue;
		FPaint P = Tile(M);
		for (int32 x = 0; x < P.W; ++x)
		{
			int32 Run = 0;
			for (int32 y = 0; y < P.H; ++y)
			{
				const FColor C = P.Get(x, y); if (C.A < 128) { Run = 0; continue; }
				const int32 Deep = M == MCarSide || M == MCarFront || M == MRailing ? 2 : 3 + int32(5.f * Value(x, y, 8, 256, 256, 1130 + M));
				if (Run < Deep || (M <= MTree && N(x / 2, y / 2, 1131) > 0.7f)) P.Set(x, y, Run == 0 ? Sn[4] : Sn[FMath::Max(1, 3 - Run / 3)]);
				++Run;
			}
		}
	}
}
