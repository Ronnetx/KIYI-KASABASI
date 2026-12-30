@echo off
rem Ana menuyu acar: tek oyunculu, ortak oyun kur, oyuna katil, kayit yukle.
start "" "%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0KiyiDefteri.uproject" -game -windowed -ResX=1600 -ResY=900 -log=Oyun.log
