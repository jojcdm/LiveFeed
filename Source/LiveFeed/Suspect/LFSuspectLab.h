// LIVE FEED - editor-only bench for the test suspect: drops him in a small physics world, without a window, and writes
// down where the parts go; and runs one automation test by name. Called from Python (Scripts/lf_tool.sh py).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LFSuspectLab.generated.h"

UCLASS()
class ULFSuspectLab : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Kills a suspect facing +X with a shot to Bone along -X and simulates Seconds. One line per 0.1 s: time, then
	 *  "bone x y z" for a stick figure; the first line is a summary. bOldWay: the plain ragdoll of round 0. */
	UFUNCTION(BlueprintCallable, Category="LiveFeed|Suspect")
	static FString DropTest(FName Bone, float Seconds, int32 Variant, bool bOldWay);

	/** Runs an automation test and returns its errors (empty = passed). */
	UFUNCTION(BlueprintCallable, Category="LiveFeed|Suspect")
	static FString RunTest(const FString& Name);
};
