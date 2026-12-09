@echo OFF

echo Stopping LightTPD...
taskkill /F /IM lighttpd.exe >nul 2>&1
