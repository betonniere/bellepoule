@echo OFF

echo Stopping LightTPD...
taskkill /F /IM lighttpd.exe >nul 2>&1

echo Starting LightTPD...
start /B /D "webserver\LightTPD" lighttpd.exe
