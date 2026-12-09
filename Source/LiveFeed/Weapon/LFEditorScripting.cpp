#include "Weapon/LFEditorScripting.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"

bool ULFEditorScripting::AddSkeletalMeshSocket(USkeletalMesh* Mesh, FName Socket, FName Bone, FVector Location)
{
#if WITH_EDITOR
	if (!Mesh || Mesh->GetRefSkeleton().FindBoneIndex(Bone) == INDEX_NONE)
	{
		return false;
	}
	USkeletalMeshSocket* S = Mesh->FindSocket(Socket);
	if (!S)
	{
		S = NewObject<USkeletalMeshSocket>(Mesh);
		S->SocketName = Socket;
		Mesh->AddSocket(S, false);
	}
	S->BoneName = Bone;
	S->RelativeLocation = Location;
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
