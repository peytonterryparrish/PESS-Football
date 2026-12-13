// Sprite sets: one atlas per base character, built offline from PixelLab static poses (Tools/pipeline/build_atlas.py).
// The animation itself is assembled here in code from those stills.
#pragma once

#include "CoreMinimal.h"

class UTexture2D;
class FJsonObject;

// Screen-space facing in 24 slots of 15 degrees, clockwise from "south" (facing the camera). v0.9.8: atlases may be drawn
// in 8 directions (south, south-east, ... every 45 degrees) or 12 (south, a030, a060, east, a120, ... every 30); a sprite
// set resolves any slot to the nearest direction it actually has for that pose.
enum class EPFDir : uint8 { S = 0, SE = 3, E = 6, NE = 9, N = 12, NW = 15, W = 18, SW = 21, Count = 24 };

struct FPFFrame
{
	FVector2D UV0 = FVector2D::ZeroVector;   // atlas UV of the cell's top-left
	FVector2D UV1 = FVector2D::ZeroVector;   // bottom-right
	bool bFlip = false;
	bool bValid = false;
	// v0.10.3 (play test S08): sprite pixels the drawn feet sit above the pivot in a locomotion frame (the referee's
	// run frames were baked up to 16 px high); Draw lowers the frame by this much so the feet meet the shadow
	int8 Lift = 0;
	// v0.14.1 the owner's approved takes (W98A): each frame is its own rectangle of the atlas (Px, texels), placed Off texels
	// from the feet (top-left of the rectangle as shown, flips included)
	bool bRect = false;
	FVector2D Off = FVector2D::ZeroVector, Px = FVector2D::ZeroVector;
	// v0.17 heads (-pfheads only, Tools/coupe/heads.py): the drawn head's facing (0..7 = south, south-east, east, north-east,
	// north, north-west, west, south-west; -1: no anchor, the drawn head stays), its tilt (degrees clockwise) and its neck
	// point (texels in the unflipped rectangle)
	int8 HeadDir = -1; int16 HeadAng = 0; FVector2D HeadP = FVector2D::ZeroVector;
	// v0.17 heads_keepers: HeadFlags bit 0 the head is drawn after the body (the drawn head lay over his torso or arm), bit 1 the
	// hanging hair before it; HeadOrig* the box round the erased pixels (texels in the unflipped rectangle) and its UVs in the
	// set's drawn-head overlay (FPFSpriteSet::HeadOrig): a man on the France head is drawn with it, as drawn (Fable audit H12)
	uint8 HeadFlags = 0; FVector2D HeadOrigOff = FVector2D::ZeroVector, HeadOrigPx = FVector2D::ZeroVector, HeadOrigUV0 = FVector2D::ZeroVector, HeadOrigUV1 = FVector2D::ZeroVector;
	int16 Num[6] = { -1, 0, 0, 0, 0, 0 };   // v0.22.1 number23: this drawing's piece of the number map (x, y, w, h) and where it lies in the unflipped rectangle; x -1: no number in sight
};

// v0.9.9: an approved animation (Tools/pipeline/build_anim_atlas.py): frames "<anim>_fNN", played at Dt a frame,
// Ev = the contact frame (ball struck / reached), lined up with the game's own clip timing
struct FPFAnim
{
	int32 N = 0;
	float Dt = 0.1f;
	bool bLoop = false;
	int32 Ev = -1;
	// v0.10.1 (fable_sprite_diagnosis P3/P4): the contact frame per direction drawn ("ev_dir") and the directions the take
	// may be drawn in ("dirs_ok", mirrors included; empty = all). Filled per slot after resolving: EvAt[k] = the contact
	// frame of the direction slot k draws, OffAt[k] = degrees between slot k and that direction.
	TMap<int32, int32> EvDir;
	TSet<int32> OkSlots;
	TArray<int32> EvAt;
	TArray<int32> OffAt;
	int32 Ground[3] = { -1, -1, -1 };   // v0.14.1: a dive's take-off, landing and last frames (W98A: found from the drawings)
	FName Cat;                          // v0.16: the drawing's own move ("src" without side, view, number: gk_dramatic, gk_long, gk_short ...)
	// v0.17 -pfgkdive2 (Tools/coupe/gkdive2.py anchor_pass, "gkdive2_path"): the ground point under his body, frame by frame from
	// the take-off (Ground[0]) to the landing (Ground[1]), in sprite texels from the take-off feet, as drawn to screen-left; the
	// drawings are anchored on it, so the game moves him (and his shadow) along it. D2Ext: four ground points of the lying body,
	// texels from the landing's: furthest toward / away from the net (by world x) to screen-left, then to screen-right.
	// D2MeetR: screen-right only, where the ball is met (gkdive2.py --meet): screen texels he is moved over the flight so his
	// glove is no more than 4 texels further from the ball at the save than today's screen-right (0 for most takes)
	TArray<FVector2D> D2Path;
	// v0.21 gkdive22 (Tools/coupe/gk22_atlas.py "d22"): a take drawn for this camera, each side its own drawing (_dl, _dr; no mirror).
	// Sx: metres his pelvis has gone along the goal line at each frame, as drawn; Off22: the frame his feet leave the grass (-1: not one)
	TArray<float> Sx; int32 Off22 = -1;
	TMap<FName, FVector2D> Meet22;   // a get-up: "<dive>_dl" / "_dr" -> texels its first drawing is moved to lie exactly where that dive's last one lies (gk22_atlas.py meet)
	FVector2D D2Ext[4] = { FVector2D(0, 0), FVector2D(0, 0), FVector2D(0, 0), FVector2D(0, 0) };
	FVector2D D2MeetR = FVector2D::ZeroVector;
	FName Src;                          // v0.17: the drawing it was made from (takes of several actions may share one: PFAnimPicks)
	bool bHoldLast = false;             // v0.17 (owner's picks): stops on its last frame instead of looping (frozen celebrations)
};

struct FPFSpriteSet
{
	FString Id;
	FString Kind;                 // outfield / keeper / official / coach
	TObjectPtr<UTexture2D> Atlas = nullptr;
	int32 Cell = 96;
	FVector2D Pivot = FVector2D(48, 88);   // feet, in cell pixels
	FVector2D AtlasPx = FVector2D(1, 1);
	float Texels = 1.f;           // v0.12: atlas texels per old sprite pixel (the man is 64 * Texels tall); > 1 = the owner's hi-res art
	bool bStatic = false;         // v0.12: one still pose, no approved animation yet: drawn as it is, never turned, tilted or posed
	bool bKitKeyed = false;       // kit pixels carry key colours that the sprite material recolours
	bool bTakes = false;          // v0.14.1 (W98A): every action's "_NN" takes are its variety, even beside a plain name
	bool bRects = false;          // v0.14.1 (W98A): frames are rectangles placed from the feet (FPFFrame::bRect)
	TArray<uint8> Raw; int32 RawW = 0, RawH = 0;   // v0.10.3: officials keep their decoded atlas (the referee's change kit)
	UTexture2D* Looks = nullptr;  // v0.17 looks (-pflooks only): the atlas's look map, mipped as the atlas (rooted, shared by every set of the role)
	// v0.17 heads_keepers (-pfheads only): the drawn heads before the erase, box by box (<role>_heads.json "orig"), as the
	// atlas (this nation's colours) and its look map; and the role's head scale (a keeper's drawn head is bigger)
	UTexture2D* HeadOrig = nullptr; UTexture2D* HeadOrigLook = nullptr; float HeadScale = 1.f;
	// v0.22.1 number23 (PFNumber23.cpp): the atlas's number map (rooted, shared by every set of the role; null: the drawn 10 stays), and
	// the colours of this kit's number, sRGB as drawn: shirt, its edge (alpha 0: none), shorts, its edge
	UTexture2D* NumMap = nullptr; FLinearColor NumInk[4];
	TMap<FName, FPFFrame> Frames; // "dir/pose"
	TSet<FName> Poses;
	TMap<FName, FVector2D> Hands; // v0.8: "dir/pose" -> ball centre in cell pixels for ball-in-hands frames (<id>_hands.json)
	TMap<FName, bool> HandsBehind; // v0.17 (-pfgkhold): a hands.json entry's third value: the held ball is drawn before the body (behind him)
	// v0.18 match-keepers (PFGkCatch.cpp; ship state, -pfnogkgloves: none): a keeper's gloves as drawn in each frame he can hold
	// the ball in (<role>_gloves.json, Tools/coupe/gk_gloves.py): the glove point (the held ball's centre when the frame has no
	// hand anchor) and each glove (centre x, y, radius), atlas pixels from the feet point, the frame before the game's mirror
	TMap<FName, FVector2D> Gloves;
	TMap<FName, TArray<FVector3f>> GloveBlobs;
	TMap<FName, TArray<FName>> Resolved;   // v0.9.8: pose -> the "dir/pose" key drawn for each of the 24 slots (nearest direction it has)
	TMap<FName, TArray<uint8>> ResolvedSlot; // pose -> the slot that key's direction sits in
	float DirStep = 45.f;         // degrees between the directions this set is drawn in (45 or 30)
	TMap<FName, FPFAnim> Anims;   // v0.9.9: approved animations by name ("run", "header_02", ...)
	// v0.17 -pfgkdive2 ("gkdive2_feet", Tools/coupe/gkdive2.py --feet): where each set / ready stance frame and each dive
	// take-off frame stands, in texels from the feet point as drawn: his lowest row, the body's centre, standing (on his feet,
	// 72+ texels tall), and the planted foot's columns (the runs of columns drawn within 3 rows of the lowest)
	struct FFeet { float Bottom = 0.f; FVector2D Cen = FVector2D::ZeroVector; bool bStand = false; TArray<float, TInlineAllocator<4>> Cx; };
	TMap<FName, FFeet> D2Feet;
	// the hand-over from drawing From to drawing To, both drawn from the same feet point: To's planted foot less From's (the
	// nearest pair) when both stand, else To's centre less From's (texels, screen x right, y down); false without both entries
	bool D2Handover(FName From, FName To, FVector2D& OutTex) const;
	TMap<FName, TArray<FName>> AnimTakes;   // several approved takes of one action: "header" -> header_02, header_16

	bool bLegacy = true;          // v0.10.1: an atlas built before per-direction contact frames (the v0.10.0 copy for the A/B)
	// v0.10.1: the contact frame of Anim as drawn for slot Slot (0..23), and how far (degrees) that drawn direction is
	// from the slot (0 when the take is drawn in it or a direction next to it)
	int32 EvFor(FName Anim, int32 Slot) const;
	int32 DirOff(FName Anim, int32 Slot) const;
	// the approved animation for an action (one of its takes, chosen by Seed), or null
	const FPFAnim* FindAnim(FName Action, int32 Seed, FName* OutName) const;
	static FName AnimFrame(FName Anim, int32 I) { return FName(*FString::Printf(TEXT("%s_f%02d"), *Anim.ToString(), I)); }

	bool Load(const FString& InId);
	// Frame for a direction + pose; falls back to the same pose in the nearest direction, then the idle.
	const FPFFrame& Get(EPFDir Dir, FName Pose, uint8* OutSlot = nullptr) const;
	bool Has(FName Pose) const { return Poses.Contains(Pose); }
	// Where the hands are (cell pixels) for the frame Get() would return; null if not measured.
	const FVector2D* HandAt(EPFDir Dir, FName Pose) const;
	const bool* HandBehindAt(EPFDir Dir, FName Pose) const;   // v0.17: null when the frame does not say (PFMatch: behind him facing away)
	const FVector2D* GloveAt(EPFDir Dir, FName Pose) const;   // v0.18: the glove point of the frame Get() would return; null if none drawn
	const TArray<FVector3f>* GloveBlobsAt(EPFDir Dir, FName Pose) const;
	static const TCHAR* DirName(EPFDir D);
	static int32 SlotOf(const FString& DirName);   // -1 if unknown
};

// A timed clip of still poses (shots, passes, tackles, dives...). Locomotion cycles are distance-driven instead (PFMatch).
struct FPFClip
{
	TArray<FName> Poses;
	TArray<float> Times;   // seconds each pose is held (scaled by the player's animation rate)
	int32 EventIndex = -1; // pose index where the contact happens (ball struck)
	float Length() const { float L = 0; for (float T : Times) L += T; return L; }
	// Pose at time T; returns the index too.
	FName At(float T, int32* OutIndex = nullptr) const;
};

namespace PFClips
{
	const FPFClip& Get(FName Name);
}

struct FPFKit;
namespace PFKitParts
{
	// v0.15: every kit pixel of a France take (Parts: part * 16 + source, Tools/coupe/kit_parts.py) moved to this kit's
	// part colour, shaded; Px is BGRA. bOnlyKit clears everything else (skin, hair, boots): the Name & Kit picker's cut-out.
	void Recolour(uint8* Px, const uint8* Parts, int32 Num, const FPFKit& K, bool bOnlyKit = false);
	// v0.17 kits2 (-pfkits2): every kit pixel (Uv: U, V, garment * 16 + source per pixel, Tools/coupe/kits2.py) takes its
	// colour from the nation's 64 x 64 kit strip (BGRA), shaded as Recolour does; other pixels are never written
	void RecolourStrip(uint8* Px, const uint8* Uv, int32 Num, const uint8* Strip);
	// the Name & Kit picker: the man's kit, front and back side by side, in this kit (BGRA); false when the files are missing
	bool KitModel(const FPFKit& K, TArray<uint8>& OutBGRA, int32& OutW, int32& OutH);
	// v0.18 kits3: the nation's 64 x 64 kit strip (BGRA) the match draws (kits3's redrawn strip first, then kits2's);
	// Kind home, away or keeper; From, if given, says which file
	bool AwayKits23();   // v0.22.1: the away kits from the owner's away sheets (-pfnoawaykits23: the older ones)
	bool LoadStrip(const FString& Nation, const FString& Kind, TArray<uint8>& OutBGRA, FString* From = nullptr);
	// v0.18 kitcards: KitModel in the nation's own strip, exactly as the match draws it (kit_model3.png, kit_model3_uv.png,
	// Tools/kits3/kit_model3.py): front and back (or the front alone, cut close), the kit alone (or the whole man); false
	// when a file is missing
	bool KitModelStrip(const FString& Nation, const FString& Kind, TArray<uint8>& OutBGRA, int32& OutW, int32& OutH, bool bFrontOnly = false, bool bKitOnly = true);
}

// v0.22.1 number23 (PFNumber23.cpp; -pfnonumber23: every man the drawn 10): each man his own number on back, chest and shorts
class UMaterialInstanceDynamic;
namespace PFNum23
{
	bool On();
	// the cloth under the drawn 10 put into the role's atlas (BGRA) and into its UV map (3 channels) or part map (1)
	void PatchAtlas(const FString& Role, TArray<uint8>& Px, int32 W, int32 H);
	void PatchMap(const FString& Role, TArray<uint8>& M, int32 Channels, int32 W, int32 H);
	void Bind(FPFSpriteSet& S, const FString& Role, const FString& Nation, const FString& Kind);   // the set's number map, its frames' pieces, its colours
	UMaterialInstanceDynamic* Make(const FPFSpriteSet& S);   // what writes the numbers of a kit
	FLinearColor Say(int32 Number);                          // the tile's colour: which number
	// the tile over a drawing: its corner and size in texels from the rectangle's corner as shown, and its UVs; false: no number in sight
	bool Tile(const FPFSpriteSet& S, const FPFFrame& F, bool bMirrored, FVector2D& At, FVector2D& Size, FVector2D& UV0, FVector2D& UV1);
}

// v0.17 looks (-pflooks; off until the owner approves it. Owner: "more skin tones and hairstyles"): each match player
// with his own skin tone and hair colour, read off his own portrait (GameData/Sprites/W98A/looks.json,
// Tools/coupe/looks.py), drawn by /Game/PF/M_PFSpriteLooks through the atlas's look map. Without the switch nothing of
// it is read or made.
namespace PFLooks
{
	bool On();
	// his ramps for the material: Out[0..4] skin S0..S4, Out[5..9] hair H0..H4 (his colours, linear light); false if
	// there is no look data. Portrait "<nation>_<place>" picks his own; any other (an edited picture) a squad mate's by name.
	bool Ramps(const FString& Portrait, const FString& Nation, const FString& Name, FLinearColor Out[10], int32* OutSkin = nullptr, int32* OutHair = nullptr);
	// the look map of a W98A role, made once (mips weighted by the atlas's alpha as PF::MakeTexture weights the atlas's)
	UTexture2D* LookTexture(const FString& Role, const TArray<uint8>& AtlasBGRA, int32 W, int32 H, bool bMips);
}

// v0.17 heads (-pfheads; off until the owner approves it. Owner: "draw a bunch of new heads ... and then you just attach
// them to the animations ... All the arms and the legs and the cleats all stay the same"): each match player wears the
// head of his portrait's hairstyle (GameData/Sprites/W98A/heads_players.json: a few shared basic heads, recoloured by his
// looks, and one head per distinctive hairstyle). Every drawing's drawn head is erased from the atlas at load
// (<role>_hdops.png) and the head type's sprite for the drawing's facing and tilt (heads.png, heads.json) is drawn at the
// drawing's neck point (<role>_heads.json): its upper part before the body, its hanging hair after it. Without the switch
// nothing of it is read or made.
namespace PFHeads
{
	bool On();
	// erase the drawn heads of a W98A role's atlas (or of its look map: the same ops, so a copied pixel keeps its look)
	void ApplyOps(const FString& Role, TArray<uint8>& BGRA, int32 W, int32 H);
	// each frame's head anchor (FPFFrame::HeadDir, HeadAng, HeadP, HeadFlags, HeadOrig*) from <role>_heads.json; the role's head scale
	void ReadAnchors(const FString& Role, TMap<FName, FPFFrame>& Frames, float* OutScale = nullptr);
	// v0.17 heads_keepers (H12): the drawn-head overlay of a role's atlas (or look map) before its ops: every erased pixel and
	// the ring round it copied to its box (<role>_heads.json "orig"); false: no overlay data
	bool BuildOrig(const FString& Role, const TSharedPtr<FJsonObject>& RoleJson, const TArray<uint8>& BGRA, int32 W, int32 H, TArray<uint8>& Out, int32& OW, int32& OH);
	void MakeOrigLook(const FString& Role, const TArray<uint8>& LookBGRA, int32 W, int32 H, bool bMips);   // PFLooks::LookTexture, before the ops
	UTexture2D* OrigLook(const FString& Role);   // the overlay of the role's look map (made with PFLooks::LookTexture), or null
	// the France head ("mullet"): the drawing's own head, kept as drawn (no head cell, the overlay over the erase)
	bool KeepsDrawn(int32 Head);
	// his head type: his portrait's, or (an edited picture) a squad mate's by name; -1 none
	int32 HeadOf(const FString& Portrait, const FString& Nation, const FString& Name);
	FString HeadName(int32 Head);
	// a shared basic head (any number of men); false: a distinctive head, which belongs to its one man
	bool IsBasic(int32 Head);
	struct FCell { FVector2D UV0 = FVector2D::ZeroVector, UV1 = FVector2D::ZeroVector, Px = FVector2D::ZeroVector, P = FVector2D::ZeroVector; bool bValid = false; };
	// a head type's sprite for a facing (0..7) and tilt (degrees, nearest 15): upper (before the body) or lower (after)
	bool Cell(int32 Head, int32 Dir, float Ang, bool bLower, FCell& Out);
	UTexture2D* Atlas();     // heads.png (made once, rooted)
	UTexture2D* AtlasSharp();   // v0.20: the same with hard pixels (the store)
	UTexture2D* Look();      // heads_looks.png, mipped as the heads atlas
}

namespace PFGkDive2
{
	// v0.17 candidate (-pfgkdive2, off until the owner approves): the keeper's dives redrawn lying along the goal line, a
	// drawing for each side (PFGkDive2.cpp, Tools/coupe/gkdive2.py)
	bool On();
	// PFSprites Load: "keeper" / "keeper_back" become their gkdive2 sets (the approved set with the redrawn frames added)
	void Role(FString& Role);
}

namespace PFGkCatch
{
	// v0.18 match-keepers (owner: "When the goalkeepers make a catching save, the ball ends up in the actual hands and stays
	// there"; PFGkCatch.cpp): the held ball drawn in his drawn gloves. Ship state on; -pfnogkgloves: as v0.17
	bool On();
	// PFSprites Load: the final keeper role's <role>_gloves.json (read once per role)
	void Load(const FString& Role, TMap<FName, FVector2D>& Gloves, TMap<FName, TArray<FVector3f>>& Blobs);
}
