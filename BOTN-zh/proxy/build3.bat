@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "D:\GAMES\botn_localization_probe\proxy"
set MH=D:\GAMES\botn_localization_probe\minhook\minhook-master
cl /nologo /LD /EHsc /O2 /I"%MH%\include" /I"%MH%\src" /Fe:xinput1_3.dll ^
   xinput_proxy.cpp ^
   "%MH%\src\hook.c" "%MH%\src\buffer.c" "%MH%\src\trampoline.c" "%MH%\src\hde\hde64.c" ^
   xinput1_3.def /link dbghelp.lib
echo EXITCODE=%ERRORLEVEL%
