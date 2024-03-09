@echo off
pushd "B:\dev\Chessbot\Chessbot\build"
REM Optimization switches /O2 /Oi /fp:fast
REM set CommonLinkerFlags= -incremental:no -opt:ref  user32.lib gdi32.lib winmm.lib
REM SET CommonCompilerFlags= /MP /GR- /Zi /Zo /Oi /WX /EHsc
set CommonCompilerFlags=/O2 /MTd /std:c++17 /fp:fast /Gm- /GR- /EHa /Zo /Oi /WX /W4 /wd4201 /wd4100 /wd4189 /wd4505 /wd4127 /Z7 /FC /F4194304
set LinkerFlags= -incremental:no winmm.lib user32.lib gdi32.lib
@REM %date:~-4,4%%date:~-10,2%%date:~-7,2%_%time:~0,2%%time:~3,2%%time:~6,2%
@REM cl %CommonCompilerFlags% %ImguiSources% %Includes% -LD /link %LinkerFlags%
cl %CommonCompilerFlags% /I "../" /Fe: chessbot.exe "../Main.cpp" /link %LinkerFlags%
popd