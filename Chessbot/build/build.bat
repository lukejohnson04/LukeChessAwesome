@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set ProfileCompilerFlags= /Zo /FC /O2 /Zi
set DebugCompilerFlags= /Zo /FC /F4194304 /DDEBUG /DNDEBUG_EVAL /DNPROFILE_EVAL
set ReleaseCompilerFlags= /O2 /Ob3 /GA /Gr /GL /Gw /favor:AMD64 /DNDEBUG
set CommonCompilerFlags= %ReleaseCompilerFlags% /std:c11 /WX /W4 /wd4100 /wd4189 /wd4996
@REM cl %CommonCompilerFlags% /I "../" "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c"
cl %CommonCompilerFlags%  /Fe:chessbot.exe "../Main.c" /I "../" "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c"
popd