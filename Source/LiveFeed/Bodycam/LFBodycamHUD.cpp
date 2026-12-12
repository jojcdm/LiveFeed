#include "Bodycam/LFBodycamHUD.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "CanvasItem.h"
#include "Range/LFRangeManager.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UObject/ConstructorHelpers.h"

ALFBodycamHUD::ALFBodycamHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Mono(TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono"));
	MonoFont = Mono.Object;
}

void ALFBodycamHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const ALFBodycamCharacter* Char = PlayerOwner ? Cast<ALFBodycamCharacter>(PlayerOwner->GetPawn()) : nullptr;
	const ULFBodycamSettings* S = Char ? Char->GetBodycamSettings() : GetDefault<ULFBodycamSettings>();
	if (Char && Char->IsRangeReadoutOn())
	{
		DrawRangeReadout(*Char);
	}
	ULFBodycamRigComponent* Rig = Char ? Char->FindComponentByClass<ULFBodycamRigComponent>() : nullptr;
	if (!S->bShowOverlay)
	{
		if (Rig)
		{
			Rig->SetOverlayTexture(nullptr);
		}
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float LineH = H * S->OverlayTextHeight;
	const float Margin = H * S->OverlayMargin;

	float FontH = 16.f;
	if (MonoFont)
	{
		FontH = FMath::Max(MonoFont->GetMaxCharHeight(), 1.f);
	}
	const float Scale = LineH / FontH;

	// Top-right, laid out like real bodycam footage: date, time and UTC offset, then camera model and serial.
	const double Seconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const FDateTime Now = S->ClockStart + FTimespan::FromSeconds(Seconds);
	const FString Line1 = Now.ToString(TEXT("%Y-%m-%d %H:%M:%S ")) + S->UtcOffset;
	const FString Line2 = FString::Printf(TEXT("%s  %s"), *S->CameraId, *S->UnitId);
	if (Rig && Rig->DrawsOverlayInVideo())
	{
		// Burned into the recorded 720p picture by the footage material, so the lens, the blur and the encoder's noise are
		// the same for the text as for everything round it.
		Rig->SetOverlayTexture(UpdateOverlayTexture(Line1, Line2, 720.f * S->OverlayTextHeight, 720.f * S->OverlayMargin));
	}
	else
	{
		DrawOutlinedText(Line1, W - Margin, Margin, Scale, true);
		DrawOutlinedText(Line2, W - Margin, Margin + LineH * 1.15f, Scale, true);
	}

	if (!S->bShowRecIndicator)
	{
		return;
	}

	// Top-left: blinking red REC dot, "REC", battery.
	const bool bDotOn = FMath::Fmod(Seconds, 1.0) < 0.6;
	const FLinearColor RecRed(0.85f, 0.03f, 0.02f);
	const float DotR = LineH * 0.32f;
	const FVector2D DotC(Margin + DotR, Margin + LineH * 0.5f);
	if (bDotOn)
	{
		DrawDot(DotC, DotR + 1.5f, FLinearColor::Black);
		DrawDot(DotC, DotR, RecRed);
	}
	const float RecX = Margin + DotR * 2.f + LineH * 0.35f;
	DrawOutlinedText(TEXT("REC"), RecX, Margin, Scale, false, RecRed);

	const float BatX = RecX + LineH * 2.6f;
	const float BatY = Margin + LineH * 0.18f;
	const float BatW = LineH * 1.5f;
	const float BatH = LineH * 0.64f;
	const float T = FMath::Max(1.f, LineH * 0.07f);
	const FLinearColor White(0.92f, 0.92f, 0.92f);
	const FLinearColor Black = FLinearColor::Black;
	DrawBox(BatX - 1.f, BatY - 1.f, BatW + 2.f, BatH + 2.f, Black);
	DrawBox(BatX, BatY, BatW, BatH, White);
	DrawBox(BatX + T, BatY + T, BatW - 2.f * T, BatH - 2.f * T, Black);
	DrawBox(BatX + BatW, BatY + BatH * 0.3f, T * 1.8f, BatH * 0.4f, White);
	// Single charge bar at ~70%, as in ArtRef/textures_and_ui/ui_bodycam_overlay_mockup.jpg.
	const float Gap = T;
	DrawBox(BatX + T + Gap, BatY + T + Gap, (BatW - 2.f * (T + Gap)) * 0.7f, BatH - 2.f * (T + Gap), White);
}

UTextureRenderTarget2D* ALFBodycamHUD::UpdateOverlayTexture(const FString& Line1, const FString& Line2, float LineH, float Margin)
{
	if (!MonoFont)
	{
		return nullptr;
	}
	// The top right 640x96 of a 1280x720 frame; M_FootageLook maps it the same way.
	constexpr int32 TexW = 640, TexH = 96;
	if (!OverlayRT)
	{
		OverlayRT = UKismetRenderingLibrary::CreateRenderTarget2D(this, TexW, TexH, RTF_RGBA8, FLinearColor::Black);
	}
	const FString Key = FString::Printf(TEXT("%s|%s|%.1f|%.1f"), *Line1, *Line2, LineH, Margin);
	if (!OverlayRT || Key == OverlayDrawn)
	{
		return OverlayRT;
	}
	UKismetRenderingLibrary::ClearRenderTarget2D(this, OverlayRT, FLinearColor::Black);
	UCanvas* C = nullptr;
	FVector2D Size;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, OverlayRT, C, Size, Context);
	if (C)
	{
		const float Scale = LineH / FMath::Max(MonoFont->GetMaxCharHeight(), 1.f);
		const FString* Lines[2] = { &Line1, &Line2 };
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			for (int32 i = 0; i < 2; ++i)
			{
				float TW = 0.f, TH = 0.f;
				C->TextSize(MonoFont, *Lines[i], TW, TH, Scale, Scale);
				const FVector2D At(TexW - Margin - TW, Margin + i * LineH * 1.15f);
				// A thick face (two strikes) with a thin dark edge, like the cameras' bitmap font.
				for (float dx = Pass == 0 ? -1.2f : 0.f; dx <= (Pass == 0 ? 2.f : 0.8f); dx += 0.7f)
				{
					for (float dy = Pass == 0 ? -1.2f : 0.f; dy <= (Pass == 0 ? 1.3f : 0.f); dy += 1.2f)
					{
						FCanvasTextItem Item(At + FVector2D(dx, dy), FText::FromString(*Lines[i]), MonoFont,
							Pass == 0 ? FLinearColor(1.f, 0.f, 0.f) : FLinearColor(1.f, 1.f, 0.f));
						Item.Scale = FVector2D(Scale, Scale);
						C->DrawItem(Item);
					}
				}
			}
		}
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
	OverlayDrawn = Key;
	return OverlayRT;
}

void ALFBodycamHUD::DrawOutlinedText(const FString& Text, float X, float Y, float Scale, bool bRightAlign, const FLinearColor& Color)
{
	if (!MonoFont)
	{
		return;
	}
	float TW = 0.f, TH = 0.f;
	Canvas->TextSize(MonoFont, Text, TW, TH, Scale, Scale);
	const float DrawX = bRightAlign ? X - TW : X;

	FCanvasTextItem Item(FVector2D(DrawX, Y), FText::FromString(Text), MonoFont, Color);
	Item.Scale = FVector2D(Scale, Scale);
	Item.bOutlined = true;
	Item.OutlineColor = FLinearColor::Black;
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.6f), FVector2D(1.f, 1.f));
	Canvas->DrawItem(Item);
}

void ALFBodycamHUD::DrawDot(const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	constexpr int32 Segments = 20;
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve(Segments);
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments;
		const float A1 = 2.f * PI * (i + 1) / Segments;
		FCanvasUVTri Tri;
		Tri.V0_Pos = Center;
		Tri.V1_Pos = Center + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * Radius;
		Tri.V2_Pos = Center + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * Radius;
		Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = Color;
		Tris.Add(Tri);
	}
	FCanvasTriangleItem Item(Tris, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ALFBodycamHUD::DrawBox(float X, float Y, float W, float H, const FLinearColor& Color)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void ALFBodycamHUD::DrawRangeReadout(const ALFBodycamCharacter& Char)
{
	// Plain debug text, deliberately unlike the burned-in bodycam overlay: small yellow on a dark box, bottom left.
	const ALFRangeTarget* Target = nullptr;
	for (TActorIterator<ALFRangeTarget> It(GetWorld()); It; ++It)
	{
		if (It->GetLastHitTime() >= 0.0 && (!Target || It->GetLastHitTime() > Target->GetLastHitTime()))
		{
			Target = *It;
		}
	}
	TArray<FString> Lines;
	Lines.Add(TEXT("RANGE DEBUG  (F1 hide, T reset, L lights)"));
	Lines.Add(FString::Printf(TEXT("Shots %d   last split %.2f s"), Char.GetShotCount(), Char.GetLastSplit()));
	if (Target && Target->GetHoles().Num() > 0)
	{
		const TArray<FVector2D>& Holes = Target->GetHoles();
		Lines.Add(FString::Printf(TEXT("Target %.0f m   holes %d   group %.1f cm   last zone %d"), Target->DistanceM, Holes.Num(),
			ALFRangeTarget::ExtremeSpread(Holes), ALFRangeTarget::ScoreAt(Holes.Last())));
	}
	else
	{
		Lines.Add(TEXT("Target -   no holes yet"));
	}
	if (const ULFWeaponDynamicsComponent* WD = Char.GetWeaponDynamics())
	{
		Lines.Add(FString::Printf(TEXT("Rounds %d+%d   spare magazines %s"), WD->GetRoundsInMagazine(), WD->IsChambered() ? 1 : 0,
			WD->HasInfiniteMagazines() ? TEXT("infinite (range)") : *FString::FromInt(WD->GetSpareMagazineCount())));
	}
	float NoticeAge = -1.f;
	const FString& Notice = Char.GetReloadNotice(NoticeAge);
	if (NoticeAge >= 0.f && NoticeAge < 3.f)
	{
		Lines.Add(FString::Printf(TEXT("Can't reload: %s"), *Notice));
	}
	const ALFRangeManager* Range = ALFRangeManager::Find(GetWorld());
	Lines.Add(FString::Printf(TEXT("Lights %s"), Range ? (Range->IsNight() ? TEXT("night") : TEXT("range")) : TEXT("(no range)")));

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!Font)
	{
		return;
	}
	const float LineH = Font->GetMaxCharHeight() + 2.f;
	const float X = 12.f, Y = Canvas->ClipY - 12.f - LineH * Lines.Num() - 8.f;
	DrawBox(X - 6.f, Y - 4.f, 360.f, LineH * Lines.Num() + 8.f, FLinearColor(0.f, 0.f, 0.f, 0.65f));
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		FCanvasTextItem Item(FVector2D(X, Y + i * LineH), FText::FromString(Lines[i]), Font, FLinearColor(1.f, 0.85f, 0.2f));
		Canvas->DrawItem(Item);
	}
}
