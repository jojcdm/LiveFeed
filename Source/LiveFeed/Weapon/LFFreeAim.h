// LIVE FEED - free aim's window: the gun takes the look input first, inside +-Limit degrees, with a soft edge where the
// view starts to take a share. Used by ALFBodycamCharacter::Input_Look; tested in LiveFeed.Weapon.FreeAimWindow.
#pragma once

#include "CoreMinimal.h"

namespace LFFreeAim
{
	/** Moves the gun's lead Lead by the look input In inside a window of +-Limit (per axis), with a soft edge: over the
	 *  window's outer Bleed fraction a growing share of outward movement goes to the view instead (all of it at the
	 *  limit). Movement back towards the centre all goes to the gun. Returns the new lead; ToView gets the rest. */
	inline FVector2D Take(const FVector2D& Lead, const FVector2D& In, const FVector2D& Limit, float Bleed, FVector2D& ToView)
	{
		FVector2D Out = Lead;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const float L = Limit[Axis];
			const float Inner = L * (1.f - FMath::Clamp(Bleed, 0.f, 0.9f));
			float Pos = Lead[Axis];
			float Left = In[Axis];
			float View = 0.f;
			// Integrate in small pieces so a big mouse step crosses the soft band correctly.
			const int32 N = FMath::Clamp(FMath::CeilToInt(FMath::Abs(Left) / FMath::Max(0.05f * L, 0.01f)), 1, 64);
			const float Piece = Left / N;
			for (int32 k = 0; k < N; ++k)
			{
				const bool bOut = Piece * Pos >= 0.f;
				const float Share = !bOut || L - Inner <= 1e-4f ? 1.f : FMath::Clamp((L - FMath::Abs(Pos)) / (L - Inner), 0.f, 1.f);
				const float G = Piece * Share;
				const float NewPos = FMath::Clamp(Pos + G, -L, L);
				View += Piece - (NewPos - Pos);
				Pos = NewPos;
			}
			Out[Axis] = Pos;
			ToView[Axis] = View;
		}
		return Out;
	}
}
