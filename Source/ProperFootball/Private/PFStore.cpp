// v0.15 the CARD STORE (owner: "a pixel card store that feels alive, and there's a man that says, what can I help you
// with? ... Make it 2.5D. Basically, it's a side scroller ... when you hit open packs, it'll literally be the card store").
// Your own man (the match sprite in your kit) walks through a pixel shop three screens wide with parallax layers; at a
// shelf A buys that pack, at the wall of 32 national packs A picks a nation first, at the counter the shopkeeper sells any
// pack from a list and buys your doubles. The art is GameData/UI/store/ (store.json: layers, shopkeeper, display spots);
// without it a plain shop is drawn so the screen always works. Shop pixels are drawn 2x (960 x 540 a screen).
#include "PFNation.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

namespace PFStoreArt
{
	constexpr float S = 2.f;                 // design units per shop pixel
	constexpr float ViewW = 960.f;           // shop pixels across the screen
	const TCHAR* const StoreDir = TEXT("GameData/UI/store/");
	FBox2D Bx(const TArray<TSharedPtr<FJsonValue>>& A) { return A.Num() >= 4 ? FBox2D(FVector2D(A[0]->AsNumber(), A[1]->AsNumber()), FVector2D(A[0]->AsNumber() + A[2]->AsNumber(), A[1]->AsNumber() + A[3]->AsNumber())) : FBox2D(FVector2D(0, 0), FVector2D(1, 1)); }
}

using namespace PFStoreArt;

void UPFNation::StoreLoad()
{
	if (bStoreLoaded) return;
	bStoreLoaded = true;
	StorePack.Reset(); StoreNat.Reset(); StoreLayers.Reset(); StoreAmb.Reset(); KeeperIdle.Reset(); KeeperTalk.Reset();
	if (TSharedPtr<FJsonObject> J = PF::LoadJson(FString(PFStoreArt::StoreDir) + TEXT("store.json")))
	{
		bStoreArt = true;
		double V = 0; if (J->TryGetNumberField(TEXT("width"), V)) StoreW = V; if (J->TryGetNumberField(TEXT("floor_y"), V)) StoreFloor = V; if (J->TryGetNumberField(TEXT("counter_x"), V)) CounterX = V;
		const TArray<TSharedPtr<FJsonValue>>* A;
		if (J->TryGetArrayField(TEXT("walk"), A) && A->Num() == 2) { StoreX0 = (*A)[0]->AsNumber(); StoreX1 = (*A)[1]->AsNumber(); }
		if (J->TryGetArrayField(TEXT("layers"), A)) for (const TSharedPtr<FJsonValue>& L : *A)
		{
			const TSharedPtr<FJsonObject>& O = L->AsObject(); FStoreLayer Ly; Ly.Tex = FString(PFStoreArt::StoreDir) + O->GetStringField(TEXT("tex"));
			if (O->TryGetNumberField(TEXT("parallax"), V)) Ly.Par = V; Ly.X = O->HasField(TEXT("x")) ? O->GetNumberField(TEXT("x")) : 0.; Ly.Y = O->HasField(TEXT("y")) ? O->GetNumberField(TEXT("y")) : 0.;
			StoreLayers.Add(Ly);
		}
		const TSharedPtr<FJsonObject>* K;
		if (J->TryGetObjectField(TEXT("keeper"), K))
		{
			KeeperX = (*K)->GetNumberField(TEXT("x")); KeeperY = (*K)->GetNumberField(TEXT("y")); if ((*K)->TryGetNumberField(TEXT("dt"), V)) KeeperDt = V;
			if ((*K)->TryGetArrayField(TEXT("idle"), A)) for (const TSharedPtr<FJsonValue>& F : *A) KeeperIdle.Add(FString(PFStoreArt::StoreDir) + F->AsString());
			if ((*K)->TryGetArrayField(TEXT("talk"), A)) for (const TSharedPtr<FJsonValue>& F : *A) KeeperTalk.Add(FString(PFStoreArt::StoreDir) + F->AsString());
		}
		if (J->TryGetArrayField(TEXT("ambient"), A)) for (const TSharedPtr<FJsonValue>& L : *A)
		{
			const TSharedPtr<FJsonObject>& O = L->AsObject(); FStoreAmb Am; const TArray<TSharedPtr<FJsonValue>>* Fr;
			if (O->TryGetArrayField(TEXT("frames"), Fr)) for (const TSharedPtr<FJsonValue>& F : *Fr) Am.Frames.Add(FString(PFStoreArt::StoreDir) + F->AsString());
			if (O->TryGetNumberField(TEXT("dt"), V)) Am.Dt = V; Am.X = O->GetNumberField(TEXT("x")); Am.Y = O->GetNumberField(TEXT("y")); if (O->TryGetNumberField(TEXT("parallax"), V)) Am.Par = V;
			if (Am.Frames.Num()) StoreAmb.Add(Am);
		}
		if (J->TryGetArrayField(TEXT("packs"), A)) for (const TSharedPtr<FJsonValue>& B : *A) StorePack.Add(PFStoreArt::Bx(B->AsArray()));
		if (J->TryGetArrayField(TEXT("nations"), A)) for (const TSharedPtr<FJsonValue>& B : *A) StoreNat.Add(PFStoreArt::Bx(B->AsArray()));
		if (J->TryGetArrayField(TEXT("promo"), A) && A->Num() == 4) StorePromo = PFStoreArt::Bx(*A);
	}
	// a plain shop when the art is not there (or is missing spots)
	if (StorePack.Num() < 5) { StorePack.Reset(); for (int32 i = 0; i < 5; ++i) StorePack.Add(FBox2D(FVector2D(560 + i * 190, 236), FVector2D(560 + i * 190 + 80, 236 + 112))); }
	if (StoreNat.Num() < 32) { StoreNat.Reset(); for (int32 i = 0; i < 32; ++i) StoreNat.Add(FBox2D(FVector2D(1600 + (i % 8) * 70, 110 + (i / 8) * 80), FVector2D(1600 + (i % 8) * 70 + 52, 110 + (i / 8) * 80 + 70))); }
	if (!bStoreArt) { StoreW = 2880; StoreFloor = 470; StoreX0 = 60; StoreX1 = 2820; CounterX = 2420; KeeperX = 2520; KeeperY = 250; }
}

void UPFNation::StoreEnter()
{
	Load(); StoreLoad(); PromoRefresh();
	StoreX = StoreX0 + 120.f; StoreTarget = -1.f; StoreFace = 1; StoreWalk = 0.f; bWallPick = false; bCounterMenu = false; StoreT = 0.f;
	TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 3.5f;
	// your man, in your kit (the match's recoloured set, kept for the next time)
	if (!Walker.IsValid() || WalkerKit != KitNation)
	{
		Walker = MakeShared<FPFSpriteSet>(); WalkerKit = KitNation;
		if (!Walker->Load(FString::Printf(TEXT("W98/%s_player"), *KitNation))) Walker.Reset();
	}
}

void UPFNation::StoreTick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	StoreT += Dt; TalkT = FMath::Max(0.f, TalkT - Dt);
	auto Pick = [Fl]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); }; auto Move = [Fl]() { Fl->PlaySfx(TEXT("ui_move"), 0.5f); };
	auto Buy = [&](int32 Pack)
	{
		if (BuyPack(Pack, false)) { Pick(); Screen = EPFNScreen::Open; bWallPick = bCounterMenu = false; }
		else if (Pack == PackPromoIdx && PromoLeft() <= 0) { TalkLine = TEXT("THAT'S YOUR FIVE PROMO PACKS THIS WEEK. A NEW GROUP ON MONDAY!"); TalkT = 3.5f; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
		else { TalkLine = FString::Printf(TEXT("THAT ONE IS %d FRANCS. WIN SOME MATCHES!"), PackPrice[Pack]); TalkT = 3.f; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
	};
	// the counter's list: every pack, then selling the doubles
	if (bCounterMenu)
	{
		const int32 N = NumPacks + 1;
		if (Pad.pDown) { CounterSel = (CounterSel + 1) % N; Move(); }
		if (Pad.pUp) { CounterSel = (CounterSel + N - 1) % N; Move(); }
		if (CounterSel == PackNationIdx && (Pad.pLeft || Pad.pRight)) { PackNation = (PackNation + (Pad.pRight ? 1 : 31)) % 32; Move(); }
		if (Pad.pA)
		{
			if (CounterSel < NumPacks) Buy(CounterSel);
			else { const int64 V = SellDoubles(true); Pick(); TalkLine = V > 0 ? FString::Printf(TEXT("YOUR DOUBLES? %lld FRANCS. DEAL!"), V) : FString(TEXT("YOU HAVE NO DOUBLES TO SELL.")); TalkT = 3.5f; }
		}
		else if (Pad.pB) { bCounterMenu = false; Move(); }
		return;
	}
	// the wall of nations: pick one, A buys its pack
	if (bWallPick)
	{
		const int32 Was = PackNation;
		if (Pad.pRight) PackNation = FMath::Min(31, PackNation + 1); if (Pad.pLeft) PackNation = FMath::Max(0, PackNation - 1);
		if (Pad.pDown && PackNation + 8 < 32) PackNation += 8; if (Pad.pUp && PackNation >= 8) PackNation -= 8;
		if (Was != PackNation) Move();
		if (Pad.pA) Buy(PackNationIdx);
		else if (Pad.pB) { bWallPick = false; Move(); }
		return;
	}
	// walking: the stick or the arrows, or a click on a shelf walks him there
	const float Cam = StoreCam;
	if (Pad.pClick && Fl->MouseU.X >= 0.f)
	{
		const FVector2D M(Cam + Fl->MouseU.X / S, Fl->MouseU.Y / S);
		StoreTarget = FMath::Clamp(M.X, StoreX0, StoreX1);
		for (int32 i = 0; i < 5; ++i) if (StorePack[i].ExpandBy(10).IsInside(M)) StoreTarget = StorePack[i].GetCenter().X;
		for (int32 i = 0; i < 32; ++i) if (StoreNat[i].IsInside(M)) { StoreTarget = (StoreNat[0].Min.X + StoreNat[31].Max.X) * 0.5f; PackNation = i; }
		if (StorePromo.ExpandBy(20).IsInside(M)) StoreTarget = StorePromo.GetCenter().X;
	}
	float Mx = FMath::Abs(Pad.Move.X) > 0.25f ? FMath::Sign(Pad.Move.X) : 0.f;
	if (Mx != 0.f) StoreTarget = -1.f;
	else if (StoreTarget >= 0.f) { const float D = StoreTarget - StoreX; if (FMath::Abs(D) < 4.f) StoreTarget = -1.f; else Mx = FMath::Sign(D); }
	const float Speed = Pad.bSprint ? 300.f : 190.f;   // shop pixels a second
	if (Mx != 0.f) { StoreFace = Mx > 0 ? 1 : -1; StoreX = FMath::Clamp(StoreX + Mx * Speed * Dt, StoreX0, StoreX1); StoreWalk += Dt * Speed / 120.f; } else StoreWalk = 0.f;
	StoreCam = FMath::Clamp(StoreX - ViewW * 0.5f, 0.f, FMath::Max(0.f, StoreW - ViewW));
	// what he stands at
	StoreNear = -1;
	for (int32 i = 0; i < 5; ++i) if (FMath::Abs(StorePack[i].GetCenter().X - StoreX) < FMath::Max(48.f, StorePack[i].GetSize().X * 0.7f)) StoreNear = i;
	if (StoreNear < 0 && StoreX > StoreNat[0].Min.X - 30 && StoreX < StoreNat[31].Max.X + 30) StoreNear = 5;
	if (StoreNear < 0 && FMath::Abs(StoreX - CounterX) < 90.f) StoreNear = 6;
	if (StoreNear < 0 && FMath::Abs(StoreX - StorePromo.GetCenter().X) < 64.f) StoreNear = 7;   // v0.15.1 the promo stand
	static int32 WasNear = -1;
	if (StoreNear == 6 && WasNear != 6) { TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 3.f; }
	if (StoreNear == 7 && WasNear != 7) { TalkLine = PromoLeft() > 0 ? FString::Printf(TEXT("THIS WEEK'S PROMO: %s! FIVE PACKS A CUSTOMER."), *PromoGroupName()) : FString(TEXT("NO MORE PROMO FOR YOU THIS WEEK. A NEW GROUP ON MONDAY!")); TalkT = 3.5f; }
	WasNear = StoreNear;
	if (Pad.pA && Mx == 0.f)
	{
		static const int32 Shelf[5] = { 0, 1, 2, 3, 4 };   // the shelf spots run ROOKIE .. ICON
		if (StoreNear >= 0 && StoreNear < 5) Buy(Shelf[StoreNear]);
		else if (StoreNear == 5) { bWallPick = true; Pick(); TalkLine = TEXT("EVERY NATION HAS ITS OWN PACK."); TalkT = 2.5f; }
		else if (StoreNear == 6) { bCounterMenu = true; CounterSel = 1; Pick(); TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 4.f; }
		else if (StoreNear == 7) Buy(PackPromoIdx);
	}
	else if (Pad.pY) { const int64 V = SellDoubles(true); Pick(); TalkLine = V > 0 ? FString::Printf(TEXT("YOUR DOUBLES? %lld FRANCS. DEAL!"), V) : FString(TEXT("YOU HAVE NO DOUBLES TO SELL.")); TalkT = 3.5f; }
	else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 2; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
}

void UPFNation::StoreDraw(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	StoreLoad();
	const FLinearColor Wt = FLinearColor::White, Gold = PFHex(0xFFD23C), Soft = PFHex(0xA9B0D0);
	const float Cam = StoreCam;
	auto ToD = [&](float X, float Y, float Par = 1.f) { return FVector2D((X - Cam * Par) * S, Y * S); };   // shop pixels to design units
	auto Layer = [&](const FStoreLayer& L)
	{
		UTexture2D* T = Fl->GetTex(L.Tex + TEXT("#n")); if (!T) return;
		const float Tw = T->GetSizeX(), Th = T->GetSizeY(), U0 = FMath::Max(0.f, Cam * L.Par - L.X), U1 = FMath::Min(Tw, U0 + ViewW);
		if (U1 <= U0) return;
		const FVector2D A = Fl->DP((L.X + U0 - Cam * L.Par) * S, L.Y * S), B = Fl->DP((L.X + U1 - Cam * L.Par) * S, (L.Y + Th) * S);
		Fl->TexUV(C, T, A.X, A.Y, B.X - A.X, B.Y - A.Y, U0, 0, U1, Th, Wt);
	};
	auto Sprite = [&](const FString& Path, float X, float Y, float Par, float A = 1.f)
	{
		UTexture2D* T = Fl->GetTex(Path + TEXT("#n")); if (!T) return;
		const FVector2D P = ToD(X, Y, Par); Fl->DTex(C, Path + TEXT("#n"), P.X, P.Y, T->GetSizeX() * S, T->GetSizeY() * S, FLinearColor(1, 1, 1, A));
	};
	Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x120A08));
	Fl->BeginLayout(C);
	// the back of the shop
	if (bStoreArt) { for (const FStoreLayer& L : StoreLayers) if (L.Par <= 1.f) Layer(L); }
	else
	{
		// the plain shop: a papered wall with a dado rail, a tiled floor, shelves, a counter
		const FVector2D W0 = ToD(0, 0); const float Ww = StoreW * S;
		Fl->DBox(C, W0.X, 0, Ww, 330 * S, PFHex(0x6B3A24)); for (float x = 0; x < StoreW; x += 24) Fl->DBox(C, ToD(x, 0).X, 0, 8 * S, 330 * S, PFHex(0x5E3220));
		Fl->DBox(C, W0.X, 320 * S, Ww, 14 * S, PFHex(0x3A1E12)); Fl->DBox(C, W0.X, 334 * S, Ww, (StoreFloor - 334) * S, PFHex(0x8A5A34));
		for (float x = 0; x < StoreW; x += 40) for (float y = 0; y < 3; ++y) Fl->DBox(C, ToD(x + (int32(y) % 2) * 20, 0).X, (334 + y * 46) * S, 20 * S, 46 * S, PFHex(0x7A4C2C));
		Fl->DBox(C, W0.X, StoreFloor * S, Ww, (540 - StoreFloor) * S, PFHex(0x3E2A1C)); for (float x = 0; x < StoreW; x += 32) Fl->DBox(C, ToD(x, 0).X, StoreFloor * S, 16 * S, (540 - StoreFloor) * S, PFHex(0x4A3222));
		for (int32 i = 0; i < 5; ++i) { const FBox2D& B = StorePack[i]; const FVector2D P = ToD(B.Min.X - 16, B.Max.Y); Fl->DBox(C, P.X, P.Y, (B.GetSize().X + 32) * S, 8 * S, PFHex(0x2A160C)); Fl->DBox(C, P.X, P.Y - 150 * S, 4 * S, 158 * S, PFHex(0x2A160C)); }
		{ const FVector2D P = ToD(StoreNat[0].Min.X - 20, StoreNat[0].Min.Y - 20); Fl->DBox(C, P.X, P.Y, (StoreNat[31].Max.X - StoreNat[0].Min.X + 40) * S, (StoreNat[31].Max.Y - StoreNat[0].Min.Y + 40) * S, PFHex(0x2E3A5A)); }
		{ const FVector2D P = ToD(KeeperX - 40, KeeperY - 10); Fl->DBox(C, P.X + 40 * S, P.Y + 20 * S, 60 * S, 90 * S, PFHex(0x2C2C3A)); Fl->DBox(C, P.X + 52 * S, P.Y - 10 * S, 36 * S, 36 * S, PFHex(0xE0A070)); }
		{ const FVector2D P = ToD(KeeperX - 140, 330); Fl->DBox(C, P.X, P.Y, 320 * S, (StoreFloor - 330) * S, PFHex(0x4A2614)); Fl->DBox(C, P.X, P.Y, 320 * S, 12 * S, PFHex(0x8A5030)); }
		const FVector2D Sg = ToD(150, 40); Fl->CPx(C, TEXT("LE COIN DES CARTES"), Sg.X + 300, Sg.Y, 2.f, EPFAlign::Center);
	}
	for (const FStoreAmb& Am : StoreAmb) Sprite(Am.Frames[int32(StoreT / FMath::Max(0.03f, Am.Dt)) % Am.Frames.Num()], Am.X, Am.Y, Am.Par);
	// the shopkeeper: breathing, talking while he has something to say
	{
		const TArray<FString>& Fr = TalkT > 0.f && KeeperTalk.Num() ? KeeperTalk : KeeperIdle;
		if (Fr.Num()) Sprite(Fr[int32(StoreT / FMath::Max(0.05f, KeeperDt)) % Fr.Num()], KeeperX, KeeperY, 1.f);
	}
	// v0.15.1 the promo stand in the shop window: this week's group, five pips for the five packs you may buy
	{
		const FBox2D& B = StorePromo; const bool bNear = StoreNear == 7; const int32 Left = PromoLeft();
		auto Rect = [&](float X, float Y, float W, float H, FLinearColor Col) { const FVector2D P = ToD(X, Y); Fl->DBox(C, P.X, P.Y, W * S, H * S, Col); };
		const float L = B.Min.X - 20, R = B.Max.X + 20, Top = B.Min.Y - 30, Bot = B.Max.Y + 40;
		Rect(L + 8, Bot, 4, 10, PFHex(0x2A160C)); Rect(R - 12, Bot, 4, 10, PFHex(0x2A160C));
		Rect(L, Top, R - L, Bot - Top, PFHex(0x2A0410)); Rect(L + 2, Top + 2, R - L - 4, Bot - Top - 4, PFHex(0xFFD86A)); Rect(L + 4, Top + 4, R - L - 8, Bot - Top - 8, PFHex(0x8E0E26));
		{ const FVector2D H = ToD(B.GetCenter().X, Top + 4); Fl->CTxV(C, TEXT("PROMO"), H.X, H.Y, 24 * S, 20 * S, PFHex(0xFFD86A), EPFAlign::Center, true); }
		const FVector2D P = ToD(B.Min.X, B.Min.Y + (bNear ? -3.f - 2.f * FMath::Sin(StoreT * 4.f) : 0.f)), Sz = B.GetSize() * S;
		if (bNear) Fl->DBox(C, P.X - 8, P.Y - 8, Sz.X + 16, Sz.Y + 16, PFHex(0xF6B91C, 0.35f + 0.2f * FMath::Sin(StoreT * 6.f)));
		Fl->DTexFit(C, PackArt(PackPromoIdx), P.X, P.Y, Sz.X, Sz.Y, Left > 0 ? PackTint(PackPromoIdx) : FLinearColor(0.45f, 0.45f, 0.5f));
		if (Left <= 0) { const FVector2D M = ToD(B.GetCenter().X, B.GetCenter().Y - 8); Fl->DBox(C, M.X - Sz.X * 0.5f - 6, M.Y, Sz.X + 12, 34, PFHex(0x050A1E)); Fl->CTxV(C, TEXT("COMPLET"), M.X, M.Y, 34, 24, PFHex(0xFFD86A), EPFAlign::Center, true); }
		const FVector2D T = ToD(B.GetCenter().X, B.Max.Y + 8); Fl->DBox(C, T.X - 60, T.Y, 120, 30, PFHex(0xF4F1E6)); Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[PackPromoIdx]), T.X, T.Y, 30, 22, PFHex(0x8A1420), EPFAlign::Center, true);
		for (int32 i = 0; i < PromoPerWeek; ++i) Rect(B.GetCenter().X - 23 + i * 10, B.Max.Y + 26, 6, 6, i < Left ? PFHex(0xFFD86A) : PFHex(0x3A0410));
	}
	// the packs on their shelves: a little bob and a light that runs over them
	for (int32 i = 0; i < 5; ++i)
	{
		const FBox2D& B = StorePack[i]; const bool bNear = StoreNear == i;
		const FVector2D P = ToD(B.Min.X, B.Min.Y + (bNear ? -4.f - 2.f * FMath::Sin(StoreT * 4.f) : 0.f)), Sz = B.GetSize() * S;
		if (bNear) Fl->DBox(C, P.X - 8, P.Y - 8, Sz.X + 16, Sz.Y + 16, PFHex(0xF6B91C, 0.35f + 0.2f * FMath::Sin(StoreT * 6.f)));
		Fl->DTexFit(C, PackArt(i), P.X, P.Y, Sz.X, Sz.Y, PackTint(i));
		const FVector2D T = ToD(B.GetCenter().X, B.Max.Y + 10); Fl->DBox(C, T.X - 52, T.Y, 104, 30, PFHex(0xF4F1E6)); Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[i]), T.X, T.Y, 30, 22, PFHex(0x8A1420), EPFAlign::Center, true);
	}
	// the wall of nations
	for (int32 k = 0; k < 32 && k < PFWorld::Nations().Num(); ++k)
	{
		const FBox2D& B = StoreNat[k]; const FVector2D P = ToD(B.Min.X, B.Min.Y), Sz = B.GetSize() * S; const bool bSel = bWallPick && k == PackNation;
		if (bSel) Fl->DBox(C, P.X - 6, P.Y - 6, Sz.X + 12, Sz.Y + 12, PFHex(0xF6B91C));
		const int32 Was = PackNation; PackNation = k; const FString Art = PackArt(PackNationIdx); PackNation = Was;
		if (Art.Contains(TEXT("/packs/nation_"))) Fl->DTexFit(C, Art, P.X, P.Y, Sz.X, Sz.Y);
		else { Fl->DBox(C, P.X, P.Y, Sz.X, Sz.Y, PFHex(0x050A1E)); Fl->CFlag(C, PFWorld::Nations()[k].Id, P.X + 4, P.Y + Sz.Y * 0.25f, Sz.X - 8, (Sz.X - 8) * 2.f / 3.f, false); }
	}
	// your man: walking, facing the shelf he browses, or the shopkeeper
	if (Walker.IsValid() && Walker->Atlas)
	{
		const bool bWalking = StoreWalk > 0.f;
		const EPFDir D = bWalking ? (StoreFace > 0 ? EPFDir::E : EPFDir::W) : (StoreNear >= 0 && StoreNear <= 5) || StoreNear == 7 ? EPFDir::N : StoreNear == 6 ? EPFDir::E : EPFDir::S;
		FName Tk; const FPFAnim* A = Walker->FindAnim(bWalking ? TEXT("walk") : TEXT("idle"), 0, &Tk);
		const FName Pose = A ? FPFSpriteSet::AnimFrame(Tk, bWalking ? int32(StoreWalk * A->N) % A->N : int32(StoreT / FMath::Max(0.05f, A->Dt)) % A->N) : FName(TEXT("idle"));
		const FPFFrame& Fr = Walker->Get(D, Pose);
		if (Fr.bValid && Fr.bRect)
		{
			const FVector2D Feet = ToD(StoreX, StoreFloor); const float K = S;
			Fl->DBox(C, Feet.X - 34, Feet.Y - 6, 68, 12, PFHex(0x000000, 0.35f));
			const FVector2D P0 = Fl->DP(Feet.X + Fr.Off.X * K, Feet.Y + Fr.Off.Y * K), P1 = Fl->DP(Feet.X + (Fr.Off.X + Fr.Px.X) * K, Feet.Y + (Fr.Off.Y + Fr.Px.Y) * K);
			const float U0 = Fr.UV0.X * Walker->AtlasPx.X, U1 = Fr.UV1.X * Walker->AtlasPx.X, V0 = Fr.UV0.Y * Walker->AtlasPx.Y, V1 = Fr.UV1.Y * Walker->AtlasPx.Y;
			Fl->TexUV(C, Walker->Atlas, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, Fr.bFlip ? U1 : U0, V0, Fr.bFlip ? U0 : U1, V1, Wt);
		}
	}
	if (bStoreArt) for (const FStoreLayer& L : StoreLayers) if (L.Par > 1.f) Layer(L);
	// the shopkeeper's words
	if (TalkT > 0.f && !TalkLine.IsEmpty())
	{
		const FVector2D K = ToD(KeeperX, KeeperY); const float Bw = FMath::Min(760.f, Fl->CMeasure(TalkLine, 30) + 60.f);
		// over his head; while the counter's list is open, left of it; when he is off screen, from the edge he is beyond
		const bool bOff = K.X < -40.f || K.X > 1960.f;
		const float Left = bCounterMenu ? 790.f : 20.f, Right = 1900.f;
		const float Bx0 = bOff ? (K.X < 0.f ? Left : Right - Bw) : FMath::Clamp(K.X - Bw * 0.5f, Left, Right - Bw), By0 = bOff ? 160.f : FMath::Max(160.f, K.Y - 110.f);
		Fl->DBox(C, Bx0 - 4, By0 - 4, Bw + 8, 72, PFHex(0x050A1E)); Fl->DBox(C, Bx0, By0, Bw, 64, PFHex(0xFBF8EE));
		if (!bOff) Fl->DBox(C, FMath::Clamp(K.X, Bx0 + 20, Bx0 + Bw - 40), By0 + 64, 20, 18, PFHex(0xFBF8EE));
		Fl->CTxV(C, TalkLine, Bx0 + Bw * 0.5f, By0, 64, 30, PFHex(0x0B1638), EPFAlign::Center, true, Bw - 20);
	}
	// the top line: the shop's name, your purse; what A does here
	Fl->DBox(C, 0, 0, 1920, 86, PFHex(0x050A1E, 0.78f));
	Fl->CPx(C, TEXT("CARD STORE"), 40, 18, 2.6f);
	Fl->CTxV(C, FString::Printf(TEXT("%lld F"), Francs), 1880, 14, 58, 46, Gold, EPFAlign::Right, true);
	FString What;
	if (StoreNear >= 0 && StoreNear < 5) What = FString::Printf(TEXT("%s - %d F - %s"), *PackTitle(StoreNear), PackPrice[StoreNear], PackLine[StoreNear]);
	else if (StoreNear == 5) What = bWallPick ? FString::Printf(TEXT("%s - %d F - FIVE OF HIS NATION'S MEN"), *PackTitle(PackNationIdx), PackPrice[PackNationIdx]) : FString(TEXT("THE NATIONS: A PACK FOR EACH OF THE 32"));
	else if (StoreNear == 6) What = TEXT("THE COUNTER - EVERY PACK, AND HE BUYS YOUR DOUBLES");
	else if (StoreNear == 7)
	{
		FString Nn; for (int32 n : PromoNations()) Nn += (Nn.IsEmpty() ? TEXT("") : TEXT(", ")) + PFWorld::Nations()[n].Name.ToUpper();
		What = FString::Printf(TEXT("%s - %d F - %d OF %d LEFT THIS WEEK - %s"), *PackTitle(PackPromoIdx), PackPrice[PackPromoIdx], PromoLeft(), int32(PromoPerWeek), *Nn);
	}
	if (!What.IsEmpty()) { Fl->DBox(C, 360, 92, 1200, 52, PFHex(0x050A1E, 0.75f)); Fl->CTxV(C, What, 960, 92, 52, 28, Wt, EPFAlign::Center, false, 1170); }
	// the counter's list
	if (bCounterMenu)
	{
		Fl->CWin(C, 40, 160, 720, 690, TEXT("AT THE COUNTER"), true);
		for (int32 i = 0; i <= NumPacks; ++i)
		{
			const float Y = 226 + i * 66; const bool bSel = i == CounterSel; Fl->CRow(C, 70, Y, 660, 58, bSel); Fl->Hot(70, Y, 660, 58, &CounterSel, i);
			if (i < NumPacks)
			{
				const bool bOut = i == PackPromoIdx && PromoLeft() <= 0;
				Fl->DTexFit(C, PackArt(i), 84, Y + 3, 37, 52, bOut ? FLinearColor(0.45f, 0.45f, 0.5f) : PackTint(i));
				const FString Ti = i == PackPromoIdx ? FString::Printf(TEXT("%s (%d LEFT)"), *PackTitle(i), PromoLeft()) : PackTitle(i);
				Fl->CTxV(C, i == PackNationIdx ? (bSel ? TEXT("<  ") + Ti + TEXT("  >") : Ti) : Ti, 136, Y, 58, 26, bOut ? Soft : Wt, EPFAlign::Left, true, 440);
				Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[i]), 710, Y, 58, 28, Francs >= PackPrice[i] && !bOut ? Gold : PFHex(0xC01828), EPFAlign::Right, true);
			}
			else Fl->CTxV(C, FString::Printf(TEXT("SELL YOUR DOUBLES  +%lld F"), SellDoubles(false)), 100, Y, 58, 26, Wt, EPFAlign::Left, true, 600);
		}
		Fl->CTxV(C, CounterSel < NumPacks ? FString(PackLine[CounterSel]) : FString(TEXT("ONE OF EACH STAYS IN YOUR ALBUM")), 400, 790, 30, 22, Soft, EPFAlign::Center, false, 680);
		if (CounterSel == PackNationIdx) Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("LR:NATION"), TEXT("A:BUY"), TEXT("B:BACK") }); else Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:BUY"), TEXT("B:BACK") });
		return;
	}
	if (bWallPick) { Fl->CHints(C, { TEXT("UD:NATION"), TEXT("A:BUY THIS PACK"), TEXT("B:BACK") }); return; }
	if (StoreNear < 0) Fl->CHints(C, { TEXT("LR:WALK TO A SHELF"), TEXT("Y:SELL DOUBLES"), TEXT("B:LEAVE") });
	else Fl->CHints(C, { TEXT("LR:WALK"), StoreNear == 6 ? TEXT("A:TALK") : StoreNear == 5 ? TEXT("A:CHOOSE A NATION") : StoreNear == 7 ? TEXT("A:BUY A PROMO PACK") : TEXT("A:BUY"), TEXT("Y:SELL DOUBLES"), TEXT("B:LEAVE") });
}
