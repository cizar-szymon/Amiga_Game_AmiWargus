#!/bin/bash
# Prints libnix's start-up list of an Amiga program: every (function, priority) pair of ___INIT_LIST__
# with the symbol name, and the number of C++ static constructors in ___CTOR_LIST__.
# Run inside the Docker image: bash dump_init_list.sh /out/stratagus.debug
BIN=$1
nm_out=$(m68k-amigaos-nm "$BIN")
addr() { echo "$nm_out" | awk -v s="$1" '$3 == s {print $1}'; }
INIT=$(addr ___INIT_LIST__)
EXITL=$(addr ___EXIT_LIST__)
CTOR=$(addr ___CTOR_LIST__)
echo "INIT_LIST at $INIT, EXIT_LIST at $EXITL, CTOR_LIST at $CTOR"
# section contents as one hex string per address
dump() { # start(hex) length(bytes)
  m68k-amigaos-objdump -s --start-address=0x$1 --stop-address=$(printf '0x%x' $((0x$1 + $2))) "$BIN" \
    | awk '/^ [0-9a-f]+ /{for (i = 2; i <= 5; i++) if ($i ~ /^[0-9a-f]+$/) printf "%s", $i}'
}
hex=$(dump "$INIT" 400)
echo "INIT_LIST words: ${hex:0:8} (count*2?)"
i=8
while [ $i -lt ${#hex} ]; do
  f=${hex:$i:8}; p=${hex:$((i + 8)):8}
  [ "$f" = "00000000" ] && break
  name=$(echo "$nm_out" | awk -v a="$f" '$1 == a {print $3; exit}')
  echo "  prio $((16#$p))  $f  $name"
  i=$((i + 16))
done
chex=$(dump "$CTOR" 16)
echo "CTOR_LIST first words: ${chex:0:8} ${chex:8:8} ${chex:16:8}"
