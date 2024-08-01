@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set ProfileCompilerFlags= /Zo /FC /O2 /Zi
set DebugCompilerFlags= /Zo /FC /Zi /F4194304 /DDEBUG /DNDEBUG_EVAL /DNPROFILE_EVAL
set ReleaseCompilerFlags= /O2 /Ob3 /GA /Gr /GL /Gw /favor:AMD64 /DNDEBUG
set CommonCompilerFlags= %ReleaseCompilerFlags% /INCREMENTAL:NO /std:c11 /WX /W4 /wd4100 /wd4189 /wd4996
cl %CommonCompilerFlags% /Fe:chessbot.exe "../Bitboard.c" "../Position.c" "../Evaluate.c" "../Magic.c" "../FindBestmove.c" "../Perft.c" "../Transposition.c" "../Types.c" "../Zoborist.c" "../xoshiro256plusplus.c" "../Main.c"
@REM cl %CommonCompilerFlags% /Fe:chessbot.exe Bitboard.obj Position.obj Evaluate.obj Magic.obj Main.obj Perft.obj FindBestMove.obj Transposition.obj Types.obj xoshiro256plusplus.obj Zoborist.obj
popd