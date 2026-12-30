@echo off
rem Hazir atmosfer sahnesini acar. Kayit yapmaz. Sahneler: yagmurlu_gece, acik_gun, firtina, sisli_sabah
set SAHNE=%1
if "%SAHNE%"=="" set SAHNE=yagmurlu_gece
start "" "%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0KiyiDefteri.uproject" /Game/Maps/EskiRihtim -game -windowed -ResX=1600 -ResY=900 -Sahne=%SAHNE% -KayitYok -log=Sahne.log
