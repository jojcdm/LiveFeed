# LIVE FEED - VB_ik_hand_l on the LF-9: where the support palm sits on the left grip panel (2026-12-09, Jack's list 2).
# The body's two-bone IK puts the support palm on this socket (ALFBodycamCharacter::GetLF9SupportSocket); without it
# the code falls back to ULFBodycamSettings::LF9SupportPalmCm, which this socket starts at, so the grip only moves
# when someone moves the socket in the mesh editor.
# Run: UnrealEditor-Cmd.exe LiveFeed.uproject -run=pythonscript -script=Scripts/add_lf9_support_socket.py
import unreal

PATH = "/Game/LiveFeed/Weapon/LF9/SKM_LF9/SkeletalMeshes/SKM_LF9"
NAME = "VB_ik_hand_l"
PALM = unreal.Vector(1.5, 0.5, -3.3)

skm = unreal.EditorAssetLibrary.load_asset(PATH)
if not skm:
    unreal.log_error("LF9SOCKET: mesh not found")
else:
    existing = skm.find_socket(NAME) if hasattr(skm, "find_socket") else None
    if existing:
        unreal.log("LF9SOCKET: socket already there; left as is")
    else:
        pose = unreal.AnimPoseExtensions.get_reference_pose(skm.skeleton)
        bone = unreal.AnimPoseExtensions.get_bone_names(pose)[0]
        root = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        local = root.inverse_transform_location(PALM)
        if unreal.LFEditorScripting.add_skeletal_mesh_socket(skm, NAME, bone, local):
            unreal.EditorAssetLibrary.save_loaded_asset(skm)
            unreal.log("LF9SOCKET: added %s on bone %s at %s" % (NAME, bone, local))
        else:
            unreal.log_error("LF9SOCKET: could not add the socket")
