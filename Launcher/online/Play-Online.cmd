@echo off
rem Two games in two homes play together (docs/8-player/130-rollback.md section 8). Put this beside WiiCompiled.exe, on both PCs.
rem Both PCs must be on one private network (Tailscale and the like) or at home on the same one. "dry" as the third word only prints.
rem   Play-Online.cmd               asks
rem   Play-Online.cmd host          this game is called
rem   Play-Online.cmd join <address> this game calls the host's address
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
set "WHO=%~1"
set "ADDRESS=%~2"
if not defined WHO (
  echo.
  echo   1  Host: you set the rules
  echo   2  Join: you have the host's address
  echo.
  choice /c 12 /n /m "  1 or 2? "
  if errorlevel 2 (set "WHO=join") else set "WHO=host"
)
if /i "%WHO%"=="host" goto host
if /i "%WHO%"=="join" goto join
echo host or join, please.
exit /b 2

:host
set "MINE="
where tailscale >nul 2>nul && for /f "delims=" %%a in ('tailscale ip -4 2^>nul') do if not defined MINE set "MINE=%%a"
echo.
if defined MINE (echo   Your address: %MINE%) else echo   Your address is the one your private network app shows for this PC.
echo   The other side types it in. If Windows asks about the network, allow it.
echo.
set "MKW_ROLLBACK_LINK=side=0,port=47110,host=any,own=1,agree=1,delay=auto"
goto start

:join
if not defined ADDRESS set /p "ADDRESS=  The host's address: "
if not defined ADDRESS goto badaddress
set "ADDRESS=%ADDRESS: =%"
set "ADDRESS=%ADDRESS:"=%"
set ADDRESS|findstr /r /x /c:"ADDRESS=[0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*" >nul || goto badaddress
set "MKW_ROLLBACK_LINK=side=1,port=47111,peer=47110,host=%ADDRESS%,own=1,agree=1,delay=auto"
goto start

:badaddress
echo   That isn't an address. It looks like 100.101.102.103.
if "%~1"=="" pause
exit /b 2

:start
if /i "%~3"=="dry" (echo MKW_ROLLBACK_LINK=%MKW_ROLLBACK_LINK%& exit /b 0)
if not exist "WiiCompiled.exe" (
  echo   Put this file beside WiiCompiled.exe first.
  if "%~1"=="" pause
  exit /b 2
)
start "" "WiiCompiled.exe"
