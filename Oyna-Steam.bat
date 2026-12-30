@echo off
rem Ayni oyun, Steam arkadas daveti acik. Steam calisiyor ve oturum acik olmali. Steam yoksa yerel agla devam eder.
rem Deneme numarasi (480) kullanilir, Steam seni "Spacewar" oynuyor gosterir.
start "" "%USERPROFILE%\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0KiyiDefteri.uproject" -game -windowed -ResX=1600 -ResY=900 -log=Steam.log -EnablePlugins=OnlineSubsystemSteam,SocketSubsystemSteamIP "-ini:Engine:[OnlineSubsystem]:DefaultPlatformService=Steam"
