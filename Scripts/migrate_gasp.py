# LIVE FEED - bring the Game Animation Sample's full-body character into this project (gasp branch), or take it out.
#
#   python Scripts/migrate_gasp.py in    copies the 2,030 packages listed in Scripts/gasp_packages.txt from the GASP
#                                         project (default C:\Dev\GASP) into Content/ (from the stash if they were
#                                         taken out before, which is faster)
#   python Scripts/migrate_gasp.py out   moves them out of Content/ into the stash (C:\Dev\LiveFeed_GASPContent), so
#                                         the main branch opens without them
#
# The copied files are Epic sample content: they are git-ignored on the gasp branch (see .gitignore) and never
# committed. Plain Python, no Unreal needed. Keep the editor closed while it runs.
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
CONTENT = os.path.join(PROJECT, "Content")
GASP = os.environ.get("LF_GASP_DIR", r"C:\Dev\GASP")
STASH = os.environ.get("LF_GASP_STASH", os.path.join(os.path.dirname(PROJECT), "LiveFeed_GASPContent"))
EXTS = (".uasset", ".umap", ".uexp", ".ubulk", ".uptnl")


def packages():
    with open(os.path.join(HERE, "gasp_packages.txt"), encoding="utf-8") as f:
        return [l.strip() for l in f if l.strip().startswith("/Game/")]


def files_of(root, pkg):
    base = os.path.join(root, *pkg[len("/Game/"):].split("/"))
    return [(base + e, e) for e in EXTS if os.path.exists(base + e)]


def move_or_copy(src_root, dst_root, move):
    n = 0
    missing = 0
    for pkg in packages():
        found = files_of(src_root, pkg)
        if not found:
            missing += 1
            continue
        rel = pkg[len("/Game/"):].split("/")
        for src, ext in found:
            dst = os.path.join(dst_root, *rel) + ext
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if move:
                shutil.move(src, dst)
            elif not os.path.exists(dst) or os.path.getsize(dst) != os.path.getsize(src):
                shutil.copy2(src, dst)
            n += 1
    return n, missing


# Made on this machine from the sample (Scripts/create_gasp_officer.py): goes out and in with the sample's content.
MADE_DIRS = [os.path.join("LiveFeed", "GASP")]


def move_made(src_root, dst_root):
    for d in MADE_DIRS:
        src = os.path.join(src_root, d)
        if os.path.isdir(src):
            dst = os.path.join(dst_root, d)
            if os.path.isdir(dst):
                shutil.rmtree(dst)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.move(src, dst)


def prune_empty(root):
    # Only the folders the sample's packages live in (LiveFeed's own empty folders, such as Collections, stay).
    tops = {p[len("/Game/"):].split("/")[0] for p in packages()} | {d.split(os.sep)[0] for d in MADE_DIRS}
    for top in tops:
        base = os.path.join(root, top)
        if not os.path.isdir(base):
            continue
        for d, subs, files in os.walk(base, topdown=False):
            if not os.listdir(d):
                try:
                    os.rmdir(d)
                except OSError:
                    pass


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "in"
    if mode == "out":
        n, _ = move_or_copy(CONTENT, os.path.join(STASH, "Content"), True)
        move_made(CONTENT, os.path.join(STASH, "Content"))
        prune_empty(CONTENT)
        print(f"moved {n} GASP files out of Content to {STASH}")
    elif mode == "in":
        stash = os.path.join(STASH, "Content")
        n, missing = (0, len(packages()))
        if os.path.isdir(stash):
            n, missing = move_or_copy(stash, CONTENT, True)
            move_made(stash, CONTENT)
            prune_empty(stash)
        if missing:
            src = os.path.join(GASP, "Content")
            if not os.path.isdir(src):
                sys.exit(f"GASP content not found at {src} (set LF_GASP_DIR)")
            n2, missing = move_or_copy(src, CONTENT, False)
            n += n2
        print(f"GASP content in place: {n} files" + (f", {missing} packages not found" if missing else ""))
    else:
        sys.exit("usage: migrate_gasp.py in|out")


if __name__ == "__main__":
    main()
