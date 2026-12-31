#!/bin/bash
# pack.sh <label>: strips, zips, splits the exe and writes both launchers
set -e
W=/home/claude/recomp_check/p5; O=/mnt/user-data/outputs/P5
x86_64-w64-mingw32-strip -o /tmp/z/Persona5Recomp.exe $W/win/MyGameRecomp.exe
cp $W/win/MyGameRecomp.exe $W/win/P5_cur_sym.exe
(cd /tmp/z && zip -6 -q /tmp/p5cur.zip Persona5Recomp.exe)
for i in 0 1 2 3 4 5; do [ -e /mnt/user-data/outputs/P5/p5_part$i ] && : > /mnt/user-data/outputs/P5/p5_part$i; done
split -b 23M -d -a 1 /tmp/p5cur.zip $O/p5_part
python3 -I - "$1" "$2" <<'P'
import sys
s=open('/home/claude/recomp_check/p5/LANCER_v5.bat').read().replace('Version 5','Version '+sys.argv[1])
open('/mnt/user-data/outputs/P5/LANCER.bat','w',newline='').write(s.replace('\n','\r\n'))
x=''.join('set "%s"\n'%v for v in sys.argv[2].replace("~","%~dp0").split()) if len(sys.argv)>2 and sys.argv[2] else ''
t=s.replace('pause >nul','').replace('\npause\n','\n').replace('set "PS3_VERBOSE=0"\n','set "PS3_VERBOSE=0"\n'+x).replace('Version','TRACE version')
open('/mnt/user-data/outputs/P5/0_TEST.bat','w',newline='').write(t.replace('\n','\r\n'))
P
ls -la $O; sleep 6
