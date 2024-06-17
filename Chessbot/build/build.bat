@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set ProfileCompilerFlags= /Zo /FC /O2 /Zi
set DebugCompilerFlags= /Zo /FC /F4194304 /DDEBUG /DNDEBUG_EVAL /DNPROFILE_EVAL
set ReleaseCompilerFlags= /O2 /Ob3 /GA /Gr /GL /Gw /favor:AMD64 /DNDEBUG
set CommonCompilerFlags= %ProfileCompilerFlags% /std:c11 /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /wd4996
cl %CommonCompilerFlags% /Tc "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../c_array.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c"
cl %CommonCompilerFlags% /Fe:chessbot.exe Bitboard.obj Position.obj Evaluate.obj Magic.obj Main.obj Perft.obj c_array.obj FindBestMove.obj Transposition.obj Types.obj xoshiro256plusplus.obj Zoborist.obj
popd