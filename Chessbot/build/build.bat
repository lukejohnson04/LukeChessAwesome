@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set DebugCompilerFlags= /Zo /EHa /Z7 /FC /F4194304 /DDEBUG /DNDEBUG_EVAL /DNPROFILE_EVAL
set ReleaseCompilerFlags= /O2 /DNDEBUG /Gr /Oi
set CommonCompilerFlags= %ReleaseCompilerFlags% /std:c++17 /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /wd4996
set LinkerFlags= -incremental:no winmm.lib user32.lib gdi32.lib
cl %CommonCompilerFlags% /I "../" "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../c_array.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c" -c /link %LinkerFlags%
cl %CommonCompilerFlags% /Fe: chessbot.exe Bitboard.obj Position.obj Evaluate.obj Magic.obj Main.obj Perft.obj c_array.obj FindBestMove.obj Transposition.obj Types.obj xoshiro256plusplus.obj Zoborist.obj /link %LinkerFlags%
popd