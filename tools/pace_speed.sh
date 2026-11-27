#!/bin/sh
# Game pace at a game speed setting (menu Speeds) on the test Amiga 2: sets GameSpeed in the
# preferences of the test install, runs tools/amiga/run-pace and prints the measured pace.
# Usage: sh tools/pace_speed.sh <speed 0..100> [cycles]      (take the amiga2 lock first)
cd "$(dirname "$0")/.." || exit 1
export PYTHONIOENCODING=utf-8
R2="python ../Settlers/tools/amiga_remote.py --config C:/amiga-dev/amiagent-2.cfg"
D=WorkSD:Games/AmiWargus-test
SPEED=$1
CYCLES=${2:-1500}
TMP=build/probe/preferences.lua
$R2 get RAM:amiwuser/wc2/preferences.lua $TMP >/dev/null || exit 1
sed -i "s/^wc2.preferences.GameSpeed = .*/wc2.preferences.GameSpeed = $SPEED/" $TMP
$R2 put $TMP RAM:amiwuser/wc2/preferences.lua >/dev/null
$R2 start "Execute $D/run-pace $D/ $D/data $CYCLES 1 nosound=NOSOUND" >/dev/null
sleep 50
for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24; do
    $R2 key esc --window "AmiWargus" >/dev/null 2>&1
    sleep 5
    [ "$($R2 run Status | grep -c stratagus)" = 0 ] && break
done
$R2 stop stratagus >/dev/null
sleep 3
echo "game speed $SPEED:"
$R2 run "Type RAM:amiw-out.txt" | grep "video sync\|measured pace" | tail -3 | cut -c1-200
