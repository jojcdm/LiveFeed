// LIVE FEED - burned-in bodycam overlay: REC dot + battery top-left, camera ID and ticking clock top-right.
// Drawn with the HUD canvas so the text is live; all layout values live in DA_Bodycam (9 Overlay).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LFBodycamHUD.generated.h"

class UFont;
class UTextureRenderTarget2D;

UCLASS()
class LIVEFEED_API ALFBodycamHUD : public AHUD
{
	GENERATED_BODY()

public:
	ALFBodycamHUD();

	virtual void DrawHUD() override;

private:
	void DrawRangeReadout(const class ALFBodycamCharacter& Char);
	void DrawOutlinedText(const FString& Text, float X, float Y, float Scale, bool bRightAlign, const FLinearColor& Color = FLinearColor(0.95f, 0.95f, 0.95f));
	void DrawDot(const FVector2D& Center, float Radius, const FLinearColor& Color);
	void DrawBox(float X, float Y, float W, float H, const FLinearColor& Color);

	/** Draws the two lines into a small texture for the footage material (red = outline and text, green = text). */
	UTextureRenderTarget2D* UpdateOverlayTexture(const FString& Line1, const FString& Line2, float LineH, float Margin);

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> OverlayRT;
	FString OverlayDrawn;

	UPROPERTY(Transient)
	TObjectPtr<UFont> MonoFont;
};
