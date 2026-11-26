#!/bin/bash
# Which C-library symbols does libstdc++.a of the toolchain use, and does libnix define them as the
# same kind of thing? libstdc++ here was built for another C library: ___errno is called as a
# function while libnix has a variable (found 26.11.2026). This lists every undefined symbol of
# libstdc++.a that libnix defines as DATA (D/B/C/R) - each one is suspect - and the ctype symbols.
# Run inside the Docker image: bash check_stdcxx_libc.sh
F="-m68040 -mhard-float -mcrt=nix20"
STD=$(m68k-amigaos-g++ $F -print-file-name=libstdc++.a)
echo "libstdc++: $STD"
m68k-amigaos-nm "$STD" 2>/dev/null | awk '$1 == "U" {print $2}' | sort -u > /tmp/und.txt
echo "undefined symbols of libstdc++: $(wc -l < /tmp/und.txt)"
: > /tmp/nixsyms.txt
for lib in libc.a libnix.a libnix20.a libm.a libstubs.a libamiga.a libsocket.a; do
  P=$(m68k-amigaos-gcc $F -print-file-name=$lib)
  [ -f "$P" ] && m68k-amigaos-nm "$P" 2>/dev/null | awk -v l=$lib 'NF == 3 && $2 != "U" {print $3, $2, l}' >> /tmp/nixsyms.txt
done
echo "--- libstdc++ undefined symbols that libnix defines as data:"
sort -u /tmp/nixsyms.txt | awk 'NR == FNR {u[$1] = 1; next} ($1 in u) && $2 ~ /^[DdBbCcRr]$/' /tmp/und.txt - | sort -u
echo "--- libstdc++ undefined symbols not found in libnix at all (first 60):"
awk '{print $1}' /tmp/nixsyms.txt | sort -u > /tmp/nixnames.txt
comm -23 /tmp/und.txt /tmp/nixnames.txt | grep -vE "^__Z|^___cxa|^__Unwind|^___gxx|^___divdi|^___udivdi|^___moddi|^___umoddi|^___muldi|^__GLOBAL|^___gcc|^___emutls|^___dynamic_cast" | head -60 | tr '\n' ' '
echo
echo "--- ctype / locale related:"
grep -iE "ctype|locale|__sF|_impure|_reent|__srget|__swbuf" /tmp/und.txt | tr '\n' ' '
echo
