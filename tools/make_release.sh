#!/bin/sh
# The release of the Amiga port (after tools/build_amiga.sh), number from port/amiga/VERSION:
#   releases/amiga/AmiWargus/...        the public release, in git: the program and its icon,
#   releases/amiga/AmiWargus.info       doc/ (descriptions PL/EN, history, Install, COPYING), data/
#   releases/amiga/AmiWargus-<v>.zip    with the scripts of the game only (Wargus, GPL, changed for the
#                                       Amiga) and a ReadMe: NO Blizzard data
#   private/AmiWargus-<v>-full.zip      the same + the extracted game data (graphics, sounds, campaigns,
#                                       maps), the fonts with Polish letters and the music: runs at once;
#                                       only on this PC (private/ is not in git) and the private WARP HUB server
# The archives unpack on the Amiga with UnZip:  UnZip AmiWargus-<v>.zip -d Work:Games
#   tools/make_release.sh [--no-full]
set -e
cd "$(dirname "$0")/.."
V=$(cat port/amiga/VERSION)
D=docs/release/amiga
R=releases/amiga
G=AmiWargus
FULL=1
for a in "$@"; do
	case "$a" in
		--no-full) FULL=0 ;;
	esac
done

# The campaign lists of the expansion have names longer than 30 characters (FFS on Work:); the menu takes
# the title from the name (guichan.lua RunModCampaignGameMenu), so it reads "Beyond Dark Portal"
short_lists() {
	for side in Alliance Horde; do
		[ -e "$1/scripts/lists/campaigns/Beyond the Dark Portal ($side)" ] && 			mv "$1/scripts/lists/campaigns/Beyond the Dark Portal ($side)" "$1/scripts/lists/campaigns/Beyond Dark Portal ($side)"
	done
	return 0
}

grep -a -q "\$VER: $G $V " build/amiga/stratagus || { echo "build/amiga/stratagus is not $V: tools/build_amiga.sh first" >&2; exit 1; }

# the public tree
rm -rf "$R/$G"
mkdir -p "$R/$G/data" "$R/$G/doc"
cp build/amiga/stratagus "$R/$G/$G"
cp tools/release/icon/AmiWargus.info "$R/$G/$G.info"	# the program: the orc of the cover, stack 1 000 000
cp tools/release/icon/warp-drawer.info "$R/$G.info"	# the game drawer: the WARP logo (../WARP-drawer.info)

# the scripts of the game: Wargus (GPL) with the Amiga changes laid over (tools/make_scripts_amiga.py)
python tools/make_scripts_amiga.py >/dev/null
SRC=build/pc-ref/data/scripts
[ -d "$SRC" ] || { echo "$SRC missing: the PC reference data (tools/build_pc_ref.sh, wartool) first" >&2; exit 1; }
cp -r "$SRC" "$R/$G/data/scripts"
rm -f "$R/$G/data/scripts/amibench.lua" "$R/$G/data/scripts/amibench-fog.lua"	# test scenes
cp -r build/scripts-amiga/scripts/. "$R/$G/data/scripts/"
short_lists "$R/$G/data"
cp "$D/data_ReadMe.txt" "$R/$G/data/ReadMe.txt"

# ALL texts in one drawer doc (the user's rule for every port, 3.11.2026)
cp "$D/Install.txt" "$D/$G.txt" "$D/${G}_en.txt" "$D/${G}_release.txt" "$D/${G}_release_en.txt" "$D/${G}_release_de.txt" "$R/$G/doc/"
cp upstream/stratagus/COPYING "$R/$G/doc/COPYING"	# GPL-2.0, goes with the program
python tools/make_doc_icon.py "$R/$G/doc.info" --frame tools/release/icon/drawer.png --crop 0 0 46 40 --transparent --drawer --window 430 300 --pos 230 12 >/dev/null 2>&1
for t in Install.txt:doc_i:72:10 $G.txt:doc_pl:72:80 ${G}_en.txt:doc_en:282:80 ${G}_release.txt:doc_pl:72:150 ${G}_release_en.txt:doc_en:282:150 ${G}_release_de.txt:doc_en:177:220; do
	IFS=: read -r f pic x y <<EOT
$t
EOT
	python tools/make_doc_icon.py "$R/$G/doc/$f.info" --frame "tools/release/icon/$pic.png" --crop 0 0 36 44 --transparent --project SYS:Utilities/MultiView --pos "$x" "$y" >/dev/null 2>&1
done

# names: at most 30 characters with .info (FFS, PORTING_PLAN)
find "$R/$G" -type f | while read -r f; do
	n=$(basename "$f")
	[ ${#n} -le 30 ] || { echo "name longer than 30 characters: $f" >&2; exit 1; }
done
# never Blizzard data in the public tree
for d in graphics sounds campaigns maps music; do
	[ ! -e "$R/$G/data/$d" ] || { echo "game data in the public tree: $R/$G/data/$d" >&2; exit 1; }
done

# the archives: older public ones out of git into private/old (kept)
mkdir -p private/old
for f in "$R"/$G-*.zip; do
	[ -e "$f" ] && [ "$f" != "$R/$G-$V.zip" ] && { git rm -q --cached "$f" 2>/dev/null || true; mv "$f" private/old/; }
done
python tools/make_zip.py "$R/$G-$V.zip" "$R" $G $G.info

if [ "$FULL" = 1 ]; then
	for f in private/$G-*-full.zip; do
		[ -e "$f" ] && [ "$f" != "private/$G-$V-full.zip" ] && mv "$f" private/old/
	done
	# the game data with the Amiga overlays and the music (tools/make_data_zip.py -> build/amiga/amiw-data.zip)
	python tools/make_data_zip.py >/dev/null
	rm -rf build/release-full
	mkdir -p build/release-full
	cp -r "$R/$G" "$R/$G.info" build/release-full/
	rm -rf build/release-full/$G/data
	python -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" build/amiga/amiw-data.zip build/release-full/$G
	rm -f build/release-full/$G/data/scripts/amibench.lua build/release-full/$G/data/scripts/amibench-fog.lua
	short_lists build/release-full/$G/data
	python tools/shorten_names.py build/release-full/$G/data	# at most 30 characters (FFS, WARP HUB)
cp "$D/data_ReadMe.txt" build/release-full/$G/data/ReadMe.txt
	python tools/make_zip.py "private/$G-$V-full.zip" build/release-full $G $G.info
fi
ls -l "$R/$G-$V.zip" private/$G-$V-full.zip 2>/dev/null
