@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
set CommonCompilerFlags=/O2 /MTd /std:c++17 /fp:fast /Gm- /GR- /EHa /Zo /Oi /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /Z7 /FC /F4194304
set LinkerFlags= -incremental:no winmm.lib user32.lib gdi32.lib
cl %CommonCompilerFlags% /I "../" /Fe: chessbot.exe "../Main.cpp" /link %LinkerFlags%
popd