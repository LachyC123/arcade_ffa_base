@echo off
rem The same as film.sh, on Windows with Visual Studio 2022: film.bat <folder>
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist "%1" mkdir "%1"
cl /nologo /std:c++20 /O2 /MP8 /EHsc /w /bigobj /Fo"%1\\" /Fe"%1\film.exe" film.cpp ..\..\Source\HaldenWorks\Core\*.cpp >"%1\cl.txt" || (type "%1\cl.txt" & exit /b 1)
python mesh.py ..\..\..\bodycam\assets\chars\soldier1.glb "%1\soldier1.bin"
"%1\film.exe" 1 ..\..\Import\data\moves.hwb "%1\soldier1.bin" "%1" 2>"%1\film.json"
for %%i in (0 1 2 3) do python -c "from PIL import Image; Image.open(r'%1\walk%%i.ppm').save(r'%1\walk%%i.png')"
python film.py "%1\film.json" "%1\pistol.png" "pistol stand,pistol fwd,pistol fwd left,pistol left,pistol back,pistol right,pistol calm,pistol crouch"
python film.py "%1\film.json" "%1\rifle.png" "rifle stand,rifle fwd,rifle left,rifle back,rifle right,rifle calm,rifle run,rifle crouch" >nul
