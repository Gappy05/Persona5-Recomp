cd /home/claude/recomp_check/ps3recomp-ce; P=/home/claude/recomp_check/p5
F="--target=x86_64-w64-mingw32 -O1 -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000006 -include $P/mingw_compat.h -isystem ../DirectX-Headers/include/directx -isystem ../DirectX-Headers/include -isystem $P/shim -Iinclude -Ilibs/video"
mkdir -p /tmp/rpl; for f in rsx_replay host_stubs; do clang $F -c runtime/host/$f.c -o /tmp/rpl/$f.o || exit 1; done; clang $F -c $P/port/mingw_threads.c -o /tmp/rpl/mt.o
L=$(grep -n "LINK_LIBRARIES = " $P/win/build.ninja | grep -m1 ps3recomp_runtime | sed 's/.*LINK_LIBRARIES = //')
cd $P/win; eval clang++ --target=x86_64-w64-mingw32 -static /tmp/rpl/rsx_replay.o /tmp/rpl/host_stubs.o /tmp/rpl/mt.o /tmp/rpl/x_*.o -o /tmp/rpl/rsx_replay.exe "$L" -ldbghelp -Wl,--allow-multiple-definition -Wl,--stack,16777216 2>&1 | tail -20; ls -la /tmp/rpl
