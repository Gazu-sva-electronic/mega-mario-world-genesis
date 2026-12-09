@echo off
setlocal

set "SGDK=C:\sgdk"
if defined GDK set "SGDK=%GDK%"

if not exist "%SGDK%\makefile.gen" (
    echo SGDK no encontrado en "%SGDK%".
    echo Define GDK con la ruta a la carpeta de SGDK.
    exit /b 1
)

"%SGDK%\bin\make" -f "%SGDK%\makefile.gen" %*
exit /b %ERRORLEVEL%
