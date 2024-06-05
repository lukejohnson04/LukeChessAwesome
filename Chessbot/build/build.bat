@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set CommonCompilerFlags=/O2 /MTd /std:c++17 /fp:fast /Gm- /GR- /EHa /Zo /Oi /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /Z7 /FC /F4194304 /wd4996
set LinkerFlags= -incremental:no winmm.lib user32.lib gdi32.lib
cl %CommonCompilerFlags% /I "../" "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../c_array.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c" /link %LinkerFlags%
cl %CommonCompilerFlags% /I %LinkerFlags% Bitboard.obj Position.obj Evaluate.obj Magic.obj Main.obj Perft.obj c_array.obj FindBestMove.obj Transposition.obj Types.obj xoshiro256plusplus.obj Zoborist.obj /link /OUT:chessbot2.exe
popd