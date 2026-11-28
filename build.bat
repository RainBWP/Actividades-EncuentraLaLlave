@echo off
rem build.bat - Compila "Busca la Llave" en un solo .exe estático (gcc MinGW-w64)
setlocal enabledelayedexpansion
cd /d "%~dp0"

where gcc >nul 2>nul
if errorlevel 1 (
    echo [X] No se encontro gcc. Instala MSYS2 ^(https://www.msys2.org^) y ejecuta:
    echo     pacman -S mingw-w64-ucrt-x86_64-gcc
    echo     y agrega C:\msys64\ucrt64\bin al PATH. Tambien sirve WinLibs ^(https://winlibs.com^).
    exit /b 1
)

rem Fuentes opcionales: empotra fonts\SofiaSans*.ttf (sin cursivas) si existen.
rem Se generan desde los .woff2 con fonts\convertir.py (ver README).
> fuentes_gen.rc echo /* Generado por build.bat: fuentes Sofia Sans empotradas */
set /a ID=300
set /a NFUENTES=0
for %%f in (fonts\SofiaSans*.ttf) do (
    echo %%~nf | findstr /i "Italic" >nul
    if errorlevel 1 (
        set /a ID+=1
        set /a NFUENTES+=1
        >> fuentes_gen.rc echo !ID! FUENTE "fonts/%%~nxf"
    )
)
if !NFUENTES! gtr 0 (
    echo Fuentes empotradas: !NFUENTES!
) else (
    echo No hay fonts\SofiaSans*.ttf: se usara Segoe UI.
)

windres -i recursos.rc -o recursos.o
if errorlevel 1 (
    echo [X] Error al compilar recursos.rc
    exit /b 1
)

gcc -municode -mwindows -static -O2 -s -Wall -DUNICODE -D_UNICODE ^
    main.c niveles.c ui.c util.c recursos.o ^
    -o BuscaLaLlave.exe ^
    -lshell32 -lole32 -luuid -lcomctl32 -lgdi32 -lbcrypt -lshlwapi
if errorlevel 1 (
    echo [X] Error al compilar
    exit /b 1
)

del recursos.o >nul 2>nul
echo Listo: BuscaLaLlave.exe
exit /b 0
