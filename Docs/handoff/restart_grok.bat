@echo off
rem Nov 3 (Claude): close and restart the Grok Bot app (Evan 21:53)
taskkill /IM "Grok Bot.exe" /F
timeout /t 3 /nobreak >nul
start "" "%LOCALAPPDATA%\Programs\Grok Bot\Grok Bot.exe"
