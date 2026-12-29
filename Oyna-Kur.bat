@echo off
rem Ortak oyunu kurar. Windows guvenlik duvari sorarsa yalnizca "Ozel aglar" yeterlidir.
set /p AD=Adin: 
start "" "%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0KiyiDefteri.uproject" /Game/Maps/EskiRihtim?listen -game -windowed -ResX=1600 -ResY=900 "-Ad=%AD%" -log=Kuran.log
