"""Make C:/amiga-dev/winuae/AmiWargus_A1200_OS32_net.uae from the C&C config.

Volumes: AMIW: = build/amiga (the program), AMIWDATA: = build/pc-ref/data (extracted game data,
read only), WOW: = the empty folder that S:User-Startup checks before it starts AmiAgent.
"""
import re

SRC = r"C:\amiga-dev\winuae\CommandConquer_A1200_OS32_net.uae"
DST = r"C:\amiga-dev\winuae\AmiWargus_A1200_OS32_net.uae"
ROOT = r"C:\Workprojects\AmigaGAMES\AmiWargus"

out = []
for line in open(SRC, encoding="latin-1").read().splitlines():
    if line.startswith("config_description="):
        line = ("config_description=AmiWargus (Stratagus) port - A1200 68060 OS3.2 RTG "
                "+ bsdsocket emulation (AmiAgent test)")
    m = re.match(r"(filesystem2=|uaehf\d=dir,)(rw|ro),(CNC|CNCDATA):[^:]+:.*?(,-?\d+)$", line)
    if m:
        if m.group(3) == "CNC":
            line = "%srw,AMIW:AmiWargus:%s\\build\\amiga%s" % (m.group(1), ROOT, m.group(4))
        else:
            line = "%sro,AMIWDATA:AmiWargusData:%s\\build\\pc-ref\\data%s" % (m.group(1), ROOT, m.group(4))
    out.append(line)
open(DST, "w", encoding="latin-1", newline="\r\n").write("\n".join(out) + "\n")
for line in out:
    if "AMIW" in line or "WOW" in line:
        print(line)
