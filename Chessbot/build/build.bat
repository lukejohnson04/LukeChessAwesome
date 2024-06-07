@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
REM DebugCompilerFlags = /Zo /EHa /GR- /Z7 /FC /F4194304
set CommonCompilerFlags=/O2 /DNDEBUG /std:c++17 /Gr /Oi /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /wd4996
set LinkerFlags= -incremental:no winmm.lib user32.lib gdi32.lib
cl %CommonCompilerFlags% /I "../" "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../c_array.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c" -c /link %LinkerFlags%
cl %CommonCompilerFlags% /Fe: chessbot2.exe Bitboard.obj Position.obj Evaluate.obj Magic.obj Main.obj Perft.obj c_array.obj FindBestMove.obj Transposition.obj Types.obj xoshiro256plusplus.obj Zoborist.obj /link %LinkerFlags%
popd