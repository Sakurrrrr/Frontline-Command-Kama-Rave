@echo off
cd /d "%~dp0"
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /codepage:65001 /optimize+ /target:winexe /out:FrontlineCommand-KamaRave.exe Scene.cs Camera.cs Game.cs Link.cs Map.cs Window.cs Deck.cs Preview.cs Roster.cs Models.cs Catalog.cs Finish.cs Sectors.cs Hud.cs Fields.cs Lobby.cs Effects.cs Sculpture.cs Fleet.cs Woods.cs /resource:hangar-background.png,hangar.png /resource:oak.png,oak.png /resource:field.png,field.png Gpu.cs Forest.cs
exit /b %errorlevel%
