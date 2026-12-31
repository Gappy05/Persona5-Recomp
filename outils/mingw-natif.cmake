# Compilation native sous Windows avec clang et MinGW-w64 (par exemple WinLibs GCC+LLVM, UCRT).
# Le dossier bin de la chaîne doit être dans le PATH :
#   cmake -S port -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=outils/mingw-natif.cmake ...
# Pour compiler depuis Linux, voir mingw.cmake.
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)

# MinGW vise Windows 7 par défaut : sans ces versions, des fonctions de Windows 8 et 10
# (GetCurrentThreadStackLimits, GetProcessMitigationPolicy) ne sont pas déclarées.
set(_p5_flags "-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000006")
# Ce qui manque aux en-têtes MinGW par rapport au SDK Windows (WriteRelease, ReadAcquire...).
string(APPEND _p5_flags " -include \"${CMAKE_CURRENT_LIST_DIR}/mingw_compat.h\"")
set(CMAKE_C_FLAGS_INIT "${_p5_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_p5_flags}")
# Sans -static, l'exe dépendrait de libstdc++-6.dll et libwinpthread-1.dll.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
unset(_p5_flags)
