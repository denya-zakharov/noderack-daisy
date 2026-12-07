# toolchains: Arm GNU 13.3.rel1 + emsdk (latest), installed under $NR_TOOLS (default ~/tools); GNU make on PATH
NR_TOOLS="${NR_TOOLS:-$HOME/tools}"
export PATH="$NR_TOOLS/arm-gnu-toolchain-13.3.rel1-mingw-w64-i686-arm-none-eabi/bin:$(cygpath -u "$LOCALAPPDATA")/Microsoft/WinGet/Packages/ezwinports.make_Microsoft.Winget.Source_8wekyb3d8bbwe/bin:$PATH"
export EMSDK="$NR_TOOLS/emsdk"
export PATH="$EMSDK/upstream/emscripten:$EMSDK/python/3.13.3_64bit:$PATH"
