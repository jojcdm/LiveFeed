#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LFEditorScripting.generated.h"

class USkeletalMesh;

/** Small asset edits the editor's Python can't make itself (its socket properties are read-only there). */
UCLASS()
class ULFEditorScripting : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Adds a socket to a skeletal mesh (not its skeleton), or moves it if it is already there. Editor only. */
	UFUNCTION(BlueprintCallable, Category="LiveFeed|Editor")
	static bool AddSkeletalMeshSocket(USkeletalMesh* Mesh, FName Socket, FName Bone, FVector Location);
};
