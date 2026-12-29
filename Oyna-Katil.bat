@echo off
rem Kurulmus oyuna katilir. Ayni bilgisayarda deneme icin adrese 127.0.0.1 yaz.
set /p AD=Adin: 
set /p IP=Kuran bilgisayarin adresi (bos birakirsan 127.0.0.1): 
if "%IP%"=="" set IP=127.0.0.1
start "" "%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0KiyiDefteri.uproject" "%IP%?Ad=%AD%" -game -windowed -ResX=1280 -ResY=720 -log=Katilan.log
