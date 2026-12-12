# LIVE FEED - the test suspects' street clothes: copies the garments of the Game Animation Sample's MetaHuman (Epic sample
# content that is already on this machine, C:\Dev\GASP or LF_GASP_DIR) into Content/MetaHumans, which git ignores.
#   python Scripts/suspect_wardrobe.py          plain Python, no Unreal needed
# Only packages this project does not have are copied; nothing is overwritten. The same approach as migrate_gasp.py.
import os
import re
import shutil
import sys

CONTENT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Content")
GASP = os.path.join(os.environ.get("LF_GASP_DIR", r"C:\Dev\GASP"), "Content")
MALE = "/Game/MetaHumans/Common/Male/Medium/NormalWeight/"
KELLAN = "/Game/MetaHumans/Kellan/"
SEEDS = [
    MALE + "Bottoms/Cargopants/m_med_nrw_btm_cargopants_High",
    MALE + "Shoes/RunningShoes/m_med_nrw_shs_runningshoes_High",
    MALE + "Tops/Hoodie/Meshes/m_med_nrw_top_hoodie_nrm_High",
    KELLAN + "Male/Medium/NormalWeight/Body/m_med_nrw_body",
    KELLAN + "Face/Kellan_FaceMesh",
    KELLAN + "MaleHair/Hair/Eyebrows_M_Full",
    KELLAN + "MaleHair/Hair/Mustache_S_Stubble",
    KELLAN + "MaleHair/Hair/Hair_S_360Waves",
]
KELLAN_TEXTURES = ["MaleHair/GroomBinding", "Body/Textures", "Face/Textures", "Face/Materials", "Body/Materials", "Materials"]
NAME = re.compile(rb"/Game/[A-Za-z0-9_/\-]+")


def path_of(root, pkg):
    return os.path.join(root, *pkg[len("/Game/"):].split("/")) + ".uasset"


def closure():
    todo = list(SEEDS)
    for folder in KELLAN_TEXTURES:
        d = os.path.join(GASP, "MetaHumans", "Kellan", *folder.split("/"))
        if os.path.isdir(d):
            todo += [KELLAN + folder + "/" + f[:-7] for f in os.listdir(d) if f.endswith(".uasset")]
    seen = []
    while todo:
        p = todo.pop()
        src = path_of(GASP, p)
        if p in seen or not os.path.exists(src) or os.path.exists(path_of(CONTENT, p)):
            continue
        seen.append(p)
        with open(src, "rb") as f:
            todo += [m.decode() for m in set(NAME.findall(f.read()))]
    return seen


def main():
    if not os.path.isdir(GASP):
        sys.exit(f"Game Animation Sample content not found at {GASP} (set LF_GASP_DIR)")
    new = closure()
    size = 0
    for p in new:
        dst = path_of(CONTENT, p)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(path_of(GASP, p), dst)
        size += os.path.getsize(dst)
    print(f"suspect wardrobe: {len(new)} packages copied, {size / 1e6:.0f} MB")
    outside = [p for p in new if not p.startswith("/Game/MetaHumans/")]
    if outside:
        print("outside Content/MetaHumans (check .gitignore):", outside)


if __name__ == "__main__":
    main()
