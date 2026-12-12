// COUPE 98 v0.19 - see PFFans19.h
#include "PFFans19.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Engine/Texture2D.h"

namespace PFFans19
{
	static const FColor Clear(0, 0, 0, 0);
	static bool Skin(const FColor& C)
	{
		const int32 Mx = FMath::Max3(C.R, C.G, C.B), Mn = FMath::Min3(C.R, C.G, C.B);
		const float S = float(Mx - Mn) / FMath::Max(Mx, 1);
		return C.R > C.G && C.G >= C.B && C.R - C.B > 35 && Mx > 70 && S > 0.18f && S < 0.8f;
	}
	static FColor Mul(const FColor& C, float K) { return FColor(uint8(FMath::Clamp(C.R * K, 0.f, 255.f)), uint8(FMath::Clamp(C.G * K, 0.f, 255.f)), uint8(FMath::Clamp(C.B * K, 0.f, 255.f)), C.A); }
	static float Lum(const FColor& C) { return C.R * 0.3f + C.G * 0.59f + C.B * 0.11f; }

	bool OldEnds() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfoldends")); return b; }
	bool On() { static const bool b = PF::NewLook(TEXT("fans19")); return b; }

	void Turn(const FColor* F, int32 Sf, const FColor* B, int32 Sb, FColor* Out, int32 So, float Deg, bool bLeft, bool bSeated)
	{
		auto Fp = [&](int32 x, int32 y) -> const FColor& { return F[y * Sf + x]; };
		auto Bp = [&](int32 x, int32 y) -> const FColor& { return B[y * Sb + x]; };
		auto Op = [&](int32 x, int32 y) { return x >= 0 && x < CW && Fp(x, y).A > 128; };
		for (int32 y = 0; y < CH; ++y) for (int32 x = 0; x < CW; ++x) Out[y * So + x] = Clear;
		// the top of his head and the line of his spine
		int32 HTop = -1;
		for (int32 y = 0; y < CH && HTop < 0; ++y) for (int32 x = 26; x < 38; ++x) if (Op(x, y)) { HTop = y; break; }
		if (HTop < 0) return;
		int32 Hx0 = 64, Hx1 = -1;
		for (int32 y = HTop + 3; y < FMath::Min(HTop + 10, CH); ++y) for (int32 x = 20; x < 44; ++x) if (Op(x, y)) { Hx0 = FMath::Min(Hx0, x); Hx1 = FMath::Max(Hx1, x); }
		const float Ax = Hx1 >= Hx0 ? (Hx0 + Hx1) * 0.5f : 31.5f;
		const float Th = FMath::DegreesToRadians(Deg), C = FMath::Cos(Th), S = FMath::Sin(Th), Sg = bLeft ? -1.f : 1.f;
		const int32 HipY = 62, Lim = bSeated ? HipY : CH, HeadBot = HTop + 12;
		float Zb[CW];
		struct FPart { int32 X0, X1, Kind, R0, R1; };
		for (int32 y = 0; y < Lim; ++y)
		{
			for (float& Z : Zb) Z = -1e9f;
			TArray<FPart, TInlineAllocator<12>> Parts;
			for (int32 x = 0; x < CW;)
			{
				if (!Op(x, y)) { ++x; continue; }
				const int32 X0 = x; while (x < CW && Op(x, y)) ++x;
				const int32 X1 = x - 1;
				if (!(X0 <= Ax + 2 && X1 >= Ax - 2)) { Parts.Add({ X0, X1, 0, X0, X1 }); continue; }   // an arm or a leg
				// the head or the chest, and what sticks out of it (arms level with the head or held out) as limbs
				const float Core = y < HeadBot ? 7.5f : 11.5f;
				int32 L = FMath::Max(X0, FMath::CeilToInt(Ax - Core)), R = FMath::Min(X1, FMath::FloorToInt(Ax + Core));
				if (L - X0 < 3) L = X0;
				if (X1 - R < 3) R = X1;
				if (L > X0) Parts.Add({ X0, L - 1, 0, X0, X1 });
				if (R < X1) Parts.Add({ R + 1, X1, 0, X0, X1 });
				Parts.Add({ L, R, y < HeadBot ? 1 : 2, X0, X1 });
			}
			for (const FPart& P : Parts)
			{
				const float A = (P.X1 - P.X0 + 1) * 0.5f, Mid = (P.X0 + P.X1) * 0.5f, Cx = Mid - Ax;
				float Bd = FMath::Min(A, 2.3f), D0 = 0.f;
				if (P.Kind == 1) { Bd = FMath::Min(A * 1.12f, 8.5f); D0 = 0.6f; }
				else if (P.Kind == 2) Bd = FMath::Min(FMath::Max(A * 0.62f, 3.2f), 7.5f);
				if (!bSeated && y >= CH - 4) { Bd = FMath::Max(Bd, 3.4f); D0 = 1.6f; }   // his shoes point where he faces
				const int32 N = FMath::Max(60, int32(A * 16.f)), Ins = P.X1 - P.X0 >= 4 ? 1 : 0;
				const int32 Ua = P.X0 + (P.X0 == P.R0 ? Ins : 0), Ub = P.X1 - (P.X1 == P.R1 ? Ins : 0);
				for (int32 i = 0; i < N; ++i)
				{
					const float Al = -PI + 2.f * PI * (i + 0.5f) / N, Sa = FMath::Sin(Al), Ca = FMath::Cos(Al);
					if (-Sg * (Sa / FMath::Max(A, 0.1f)) * S + (Ca / FMath::Max(Bd, 0.1f)) * C <= 0.f) continue;
					const float Sx = A * Sa, Sz = Bd * Ca + D0;
					const float Px = (Cx + Sx) * C + Sg * Sz * S, Pz = -Sg * (Cx + Sx) * S + Sz * C;
					const int32 X = FMath::RoundToInt(Ax + Px);
					if (X < 0 || X >= CW || Pz <= Zb[X]) continue;
					const int32 U = FMath::Clamp(FMath::RoundToInt(Mid + Sx), Ua, Ub);
					FColor Cc = Ca >= 0.f ? Fp(U, y) : Bp(U, y);
					if (Cc.A <= 128) Cc = Fp(U, y);
					Zb[X] = Pz; Cc.A = 255; Out[y * So + X] = Cc;
				}
			}
		}
		// the dark rim every figure in these sheets has down its sides
		for (int32 y = 0; y < Lim; ++y)
		{
			bool bWas = false;
			for (int32 x = 0; x < CW; ++x)
			{
				const bool bIs = Out[y * So + x].A > 0, bNext = x + 1 < CW && Out[y * So + x + 1].A > 0;
				if (bIs && (!bWas || !bNext)) Out[y * So + x] = Mul(Out[y * So + x], 0.5f);
				bWas = bIs;
			}
		}
		if (!bSeated) return;
		// a seated man's legs: the colours of his own trousers and shoes, the thigh along the seat, the shin down to the step
		TArray<FColor, TInlineAllocator<512>> Tr, All, Sh;
		for (int32 y = 68; y < 77; ++y) for (int32 x = 0; x < CW; ++x) if (Op(x, y)) { const FColor& K = Fp(x, y); All.Add(K); if (!Skin(K)) Tr.Add(K); }
		for (int32 y = 77; y < CH; ++y) for (int32 x = 0; x < CW; ++x) if (Op(x, y)) Sh.Add(Fp(x, y));
		if (Tr.Num() < 12) Tr = All;
		if (Tr.Num() < 8) return;
		auto ByL = [](const FColor& P, const FColor& Q) { return Lum(P) < Lum(Q); };
		Tr.Sort(ByL); Sh.Sort(ByL);
		const FColor Dk = Tr[int32(0.15f * (Tr.Num() - 1))], Md = Mul(Tr[int32(0.6f * (Tr.Num() - 1))], 1.15f), Lt = Mul(Tr[int32(0.9f * (Tr.Num() - 1))], 1.15f), Shoe = Sh.Num() ? Sh[int32(0.75f * (Sh.Num() - 1))] : Dk;
		auto Put = [&](int32 x, int32 y, const FColor& K) { if (x >= 0 && x < CW && y >= 0 && y < CH) { FColor Q = K; Q.A = 255; Out[y * So + x] = Q; } };
		const float KneeX = Ax + Sg * 12.f * S, HipX = Ax - Sg * 3.f;
		const int32 Drop = FMath::RoundToInt(6.f * C);   // toward the camera a thigh runs down the screen
		for (int32 Leg = 1; Leg >= 0; --Leg)             // the far leg first
		{
			const int32 Oy = Leg ? -2 : 0, Kx = FMath::RoundToInt(KneeX - (Leg ? Sg : 0.f)), Ky = 61 + Drop + Oy;
			const int32 N = FMath::Max(1, FMath::Abs(FMath::RoundToInt(Kx - HipX)));
			for (int32 i = 0; i <= N; ++i)
			{
				const int32 X = FMath::RoundToInt(HipX + (Kx - HipX) * i / N);
				const float Y = 61.f + Oy + float(Drop) * i / N;
				for (int32 t = -4; t < 4; ++t) Put(X, FMath::RoundToInt(Y + t), t == -4 || t == 3 ? Dk : (!Leg && (t == -3 || t == -2)) ? Lt : Leg ? Mul(Md, 0.8f) : Md);
			}
			const int32 Fy = 78 - (Leg ? 1 : 0);
			for (int32 y = Ky - 2; y < Fy; ++y) for (int32 t = -3; t < 3; ++t) Put(Kx + t, y, t == -3 || t == 2 ? Dk : (!Leg && t == -int32(Sg)) ? Lt : Leg ? Mul(Md, 0.8f) : Md);
			for (int32 t = -3; t < 6; ++t)
			{
				const int32 X = Kx + int32(Sg) * t;
				Put(X, Fy, Shoe); Put(X, Fy + 1, Mul(Shoe, 0.4f));
				if (t < 4) Put(X, Fy - 1, Shoe);
			}
		}
	}

	int32 CleanBacks(TArray<FColor>& Px, int32 Stride, int32 FrontRows, uint32* Cleaned)
	{
		if (FrontRows < 8) return 0;
		int32 Fixed = 0;
		for (int32 f = 0; f < 20; ++f)
		{
			auto At = [&](int32 Row, int32 x, int32 y) -> FColor& { return Px[(Row * CH + y) * Stride + f * CW + x]; };
			auto Same = [&](int32 r, int32 x, int32 y) { const FColor &A = At(r, x, y), &B = At(FrontRows + r, x, y); return A.A > 128 && B.A > 128 && FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B) < 9; };
			// his belt, from the arms-up row whose jacket was repainted whole: the first row under the shoulders whose middle is
			// the same from both sides (trousers are)
			auto Top = [&](int32 Row) { for (int32 y = 0; y < CH; ++y) for (int32 x = 28; x < 36; ++x) if (At(Row, x, y).A > 128) return y; return 0; };
			const int32 T2 = Top(2);
			int32 Belt = -1;
			for (int32 y = T2 + 20; y < CH - 14 && Belt < 0; ++y) { int32 N = 0; for (int32 x = 27; x < 37; ++x) N += Same(2, x, y); if (N >= 8) Belt = y; }
			if (Belt < 0) continue;
			for (const int32 r : { 1, 4, 5, 6, 7 })
			{
				const int32 Dy = Top(r) - T2;
				// only where he really shows his front: skin or leftover front art in the middle of his back, between shoulders and belt
				int32 Bad = 0;
				for (int32 y = T2 + 14; y < Belt - 1; ++y) for (int32 x = 26; x < 38; ++x) if (y + Dy >= 0 && y + Dy < CH) Bad += Same(r, x, y + Dy);
				if (Bad < 14) continue;
				++Fixed;
				if (Cleaned) Cleaned[f] |= 1u << r;
				for (int32 y = T2 + 14; y < FMath::Min(Belt + 12, CH - 4); ++y)
				{
					const int32 Yt = y + Dy; if (Yt < 0 || Yt >= CH) continue;
					for (int32 x = 21; x < 43; ++x)
					{
						const FColor S = At(FrontRows + 2, x, y); FColor& D = At(FrontRows + r, x, Yt);
						if (S.A <= 128) { continue; }
						if (D.A <= 128) continue;
						// keep his own outline; everything inside it comes from the clean back
						const bool bEdge = x == 0 || x == 63 || At(FrontRows + r, x - 1, Yt).A <= 128 || At(FrontRows + r, x + 1, Yt).A <= 128;
						if (!bEdge) D = S;
					}
				}
			}
		}
		return Fixed;
	}

	void Walk(const FColor* In, int32 Si, FColor* Out, int32 So, int32 Frame)
	{
		static const int32 K[4] = { 0, 5, 0, -5 };
		const int32 Hip = 56, Bob = (Frame & 1) ? 1 : 0;
		for (int32 y = 0; y < CH; ++y) for (int32 x = 0; x < CW; ++x) Out[y * So + x] = Clear;
		auto Leg = [&](int32 Sg, float Shade)
		{
			for (int32 y = Hip; y < CH; ++y)
			{
				const int32 Dx = FMath::RoundToInt(float(Sg * K[Frame & 3]) * (y - Hip) / float(CH - Hip));
				for (int32 x = 0; x < CW; ++x) { const FColor& C = In[y * Si + x]; const int32 X = x + Dx; if (C.A > 128 && X >= 0 && X < CW) Out[y * So + X] = Mul(C, Shade); }
			}
		};
		Leg(-1, 0.72f); Leg(1, 1.f);
		for (int32 y = 0; y < Hip; ++y) for (int32 x = 0; x < CW; ++x) if (In[y * Si + x].A > 128) Out[FMath::Min(CH - 1, y + Bob) * So + x] = In[y * Si + x];
	}

	// the people round the pitch, from the supporters' own drawings
	void CrewCell(const TArray<FColor>& Sheet, int32 Sw, int32 Fan, int32 Kind, int32 View, FColor* Out, int32 So)
	{
		TArray<FColor> F, B, T; F.SetNumZeroed(CW * CH); B.SetNumZeroed(CW * CH); T.SetNumZeroed(CW * CH);
		const int32 X0 = (Fan % 20) * CW;
		for (int32 y = 0; y < CH; ++y) for (int32 x = 0; x < CW; ++x) { F[y * CW + x] = Sheet[(CH + y) * Sw + X0 + x]; B[y * CW + x] = Sheet[(9 * CH + y) * Sw + X0 + x]; }
		// a bib over his jacket (yellow for the press, orange for a steward, the ball boys' light blue), shaded by the cloth under it
		static const FColor Bib[4] = { FColor(236, 208, 52), FColor(96, 176, 232), FColor(240, 124, 36), FColor(52, 62, 92) };
		int32 Top = 0;
		for (int32 y = 0; y < CH && !Top; ++y) for (int32 x = 26; x < 38; ++x) if (F[y * CW + x].A > 128) { Top = y; break; }
		const int32 Sh = Top + 13, Wst = Top + 31;
		for (TArray<FColor>* P : { &F, &B })
		{
			float Ref = 0.f; int32 Nr = 0;
			for (int32 y = Sh; y < Wst; ++y) for (int32 x = 24; x < 40; ++x) { const FColor& C = (*P)[y * CW + x]; if (C.A > 128 && !Skin(C)) { Ref += Lum(C); ++Nr; } }
			Ref = Nr ? Ref / Nr : 90.f;
			for (int32 y = Sh; y < Wst; ++y)
			{
				int32 L = 64, R = -1; for (int32 x = 0; x < CW; ++x) if ((*P)[y * CW + x].A > 128) { L = FMath::Min(L, x); R = FMath::Max(R, x); }
				const int32 In = Kind == 1 ? 1 : View >= 2 ? 0 : 5;   // a bib leaves the sleeves; side on it goes right round him; the ball boys' tracksuit tops are whole
				for (int32 x = FMath::Max(L + In, 22); x <= FMath::Min(R - In, 42); ++x)
				{
					FColor& C = (*P)[y * CW + x]; if (C.A <= 128) continue;
					const float K = FMath::Clamp(0.8f + 0.35f * (Lum(C) - Ref) / 90.f, 0.62f, 1.08f) * (x > 34 ? 0.9f : 1.f);
					C = Mul(Bib[Kind & 3], K);
				}
			}
			if (Kind == 0 || Kind == 2) for (int32 x = 26; x <= 38; ++x) for (int32 y = Sh + 7; y <= Sh + 8; ++y) if ((*P)[y * CW + x].A > 128) (*P)[y * CW + x] = Kind == 0 ? FColor(40, 44, 60) : FColor(232, 236, 228);   // the printed band
		}
		if (View == 0) T = F; else if (View == 1) T = B;
		else Turn(F.GetData(), CW, B.GetData(), CW, T.GetData(), CW, View == 2 ? 64.f : 115.f, View == 2, false);
		for (int32 y = 0; y < CH; ++y) for (int32 x = 0; x < CW; ++x) Out[y * So + x] = T[y * CW + x];
		auto Put = [&](int32 x, int32 y, const FColor& C) { if (x >= 0 && x < CW && y >= 0 && y < CH) Out[y * So + x] = C; };
		auto Rect = [&](int32 x0, int32 y0, int32 x1, int32 y1, const FColor& C) { for (int32 y = y0; y < y1; ++y) for (int32 x = x0; x < x1; ++x) Put(x, y, C); };
		const int32 Dir = View == 2 ? -1 : 1;
		const FColor Blk(26, 28, 34), Gr(74, 80, 92), Lt(150, 158, 170);
		if (Kind == 0 && View != 1)
		{
			// a long lens at his eye, both hands to it
			const int32 Cy = Top + 8, Cx = View == 0 ? 32 : 32 + Dir * 7;
			if (View == 0) { Rect(27, Cy - 2, 38, Cy + 4, Blk); Rect(28, Cy - 3, 33, Cy - 2, Gr); Rect(30, Cy - 1, 36, Cy + 5, Gr); Rect(31, Cy, 35, Cy + 4, FColor(52, 74, 110)); Put(32, Cy + 1, FColor(190, 214, 240)); }
			else
			{
				// a camera body at his eye and a short pale lens: a long dark tube at the shoulder looked like a weapon
				auto Bar = [&](int32 a, int32 b, int32 y0, int32 y1, const FColor& Col) { const int32 P0 = Cx + Dir * a, P1 = Cx + Dir * b; Rect(FMath::Min(P0, P1), y0, FMath::Max(P0, P1) + 1, y1, Col); };
				Bar(0, 4, Cy - 2, Cy + 4, Blk); Bar(1, 3, Cy - 4, Cy - 2, Blk); Bar(1, 3, Cy - 1, Cy, Gr);
				Bar(5, 8, Cy - 1, Cy + 3, FColor(222, 222, 214)); Bar(5, 8, Cy + 2, Cy + 3, Lt); Bar(9, 9, Cy - 2, Cy + 4, Blk);
				const FColor Sk(214, 146, 104); Rect(Cx + Dir * 5 - 1, Cy + 3, Cx + Dir * 5 + 3, Cy + 6, Sk);
				for (int32 i = 0; i < 9; ++i) Rect(Cx + Dir * 5 - 1 - Dir * i / 2, Cy + 6 + i, Cx + Dir * 5 + 2 - Dir * i / 2, Cy + 7 + i, i < 3 ? Sk : Mul(Bib[0], 0.75f));
			}
		}
		else if (Kind == 3)
		{
			// the TV camera on its tripod in front of him
			const int32 Cx = View == 0 ? 46 : 32 + Dir * 15, Cy = Top + 9;
			for (int32 y = Cy + 8; y < CH; ++y) { const int32 D = (y - Cy - 8) * 8 / (CH - Cy - 8); Put(Cx - D, y, Blk); Put(Cx - D + 1, y, Gr); Put(Cx + D, y, Blk); Put(Cx, y, Gr); Put(Cx + 1, y, Blk); }
			Rect(Cx - 8, Cy - 2, Cx + 8, Cy + 8, Blk); Rect(Cx - 7, Cy - 1, Cx + 7, Cy + 3, Gr); Rect(Cx - 7, Cy - 1, Cx + 7, Cy, Lt); Rect(Cx - 4, Cy - 6, Cx + 3, Cy - 2, Blk); Rect(Cx - 3, Cy - 5, Cx + 2, Cy - 3, Gr);
			const int32 Lx = Cx + Dir * 8; Rect(FMath::Min(Lx, Lx + Dir * 5), Cy, FMath::Max(Lx, Lx + Dir * 5) + 1, Cy + 6, Blk); Put(Lx + Dir * 5, Cy + 2, FColor(120, 170, 220)); Put(Lx + Dir * 5, Cy + 3, FColor(120, 170, 220));
			Put(Cx - Dir * 6, Cy + 5, FColor(236, 60, 50));   // the red light
		}
		else if (Kind == 1)
		{
			// a ball at his feet
			const int32 Cx = 32 + (View == 0 ? 13 : Dir * 12), Cy = CH - 6;
			for (int32 y = -5; y <= 5; ++y) for (int32 x = -5; x <= 5; ++x)
			{
				const int32 D = x * x + y * y; if (D > 28) continue;
				FColor C = D > 20 ? FColor(64, 68, 78) : (x + y > 3) ? FColor(186, 190, 198) : FColor(246, 246, 240);
				if ((FMath::Abs(x) <= 1 && FMath::Abs(y) <= 1) || (D > 9 && D <= 20 && ((x + 7) % 4 == 0) && ((y + 8) % 5 == 0))) C = FColor(40, 42, 50);
				Put(Cx + x, Cy + y, C);
			}
		}
	}

	UTexture2D* CrewTexture(const FString& SheetRel, int32 Fan, int32 Kind, int32 View)
	{
		TArray<uint8> Raw; int32 W = 0, H = 0;
		if (!PF::LoadPngRaw(SheetRel, Raw, W, H) || W < 1280 || H < CH * 10) return nullptr;
		TArray<FColor> Px; Px.SetNumUninitialized(W * H); FMemory::Memcpy(Px.GetData(), Raw.GetData(), Raw.Num());
		TArray<uint8> Out; Out.SetNumZeroed(CW * CH * 4);
		CrewCell(Px, W, Fan, Kind, View, reinterpret_cast<FColor*>(Out.GetData()), CW);
		return PF::MakeTexture(Out, CW, CH, true, false);
	}

	UTexture2D* CrewFor(int32 I)
	{
		// behind the west goal, the near track, behind the east goal; far left, far right, near left, near right
		static const int32 View[7] = { 3, 1, 2, 3, 2, 3, 2 }, Fan[7] = { 3, 9, 12, 6, 0, 15, 10 };
		return I >= 0 && I < 7 ? CrewTexture(TEXT("GameData/Fans2/france.png"), Fan[I], I < 3 ? 3 : 1, View[I]) : nullptr;
	}
}
