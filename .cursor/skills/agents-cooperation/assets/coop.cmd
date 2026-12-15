@echo off
setlocal EnableExtensions DisableDelayedExpansion

rem Windows 启动器：把子命令转给 Git for Windows 自带的 Git Bash。
rem 用法：coop.cmd <命令> [参数...]
rem 例：  coop.cmd lint
rem       coop.cmd new -f search -t "标题" -a cursor-agent

set "HERE=%~dp0"
set "BASH="

rem 允许用 GIT_BASH 指定 bash.exe；不要带引号。
if defined GIT_BASH if exist "%GIT_BASH%" set "BASH=%GIT_BASH%"
if not defined BASH if exist "%ProgramFiles%\Git\bin\bash.exe" set "BASH=%ProgramFiles%\Git\bin\bash.exe"
if not defined BASH if exist "%ProgramFiles(x86)%\Git\bin\bash.exe" set "BASH=%ProgramFiles(x86)%\Git\bin\bash.exe"
if not defined BASH if exist "%LOCALAPPDATA%\Programs\Git\bin\bash.exe" set "BASH=%LOCALAPPDATA%\Programs\Git\bin\bash.exe"
if not defined BASH if exist "%ProgramFiles%\Git\usr\bin\bash.exe" set "BASH=%ProgramFiles%\Git\usr\bin\bash.exe"

if not defined BASH (
  echo 找不到 Git Bash。请安装 Git for Windows，或设置 GIT_BASH 指向 bash.exe。 1>&2
  exit /b 1
)

if "%~1"=="" (
  echo 用法: coop.cmd ^<命令^> [参数...]
  echo 命令: index find new close cancel log brief lint selftest check-msg history done scope
  echo 例:   coop.cmd lint
  exit /b 2
)

set "CMD=%~1"
shift
set "SCRIPT="

if /I "%CMD%"=="index"     set "SCRIPT=get-index.sh"
if /I "%CMD%"=="find"      set "SCRIPT=coop-find.sh"
if /I "%CMD%"=="new"       set "SCRIPT=coop-new-block.sh"
if /I "%CMD%"=="new-block" set "SCRIPT=coop-new-block.sh"
if /I "%CMD%"=="close"     set "SCRIPT=coop-close.sh"
if /I "%CMD%"=="cancel"    set "SCRIPT=coop-cancel.sh"
if /I "%CMD%"=="log"       set "SCRIPT=coop-log.sh"
if /I "%CMD%"=="brief"     set "SCRIPT=coop-brief.sh"
if /I "%CMD%"=="lint"      set "SCRIPT=coop-lint.sh"
if /I "%CMD%"=="selftest"  set "SCRIPT=coop-selftest.sh"
if /I "%CMD%"=="check-msg" set "SCRIPT=coop-check-commit-msg.sh"
if /I "%CMD%"=="history"   set "SCRIPT=coop-check-history.sh"
if /I "%CMD%"=="check-history" set "SCRIPT=coop-check-history.sh"
if /I "%CMD%"=="done"      set "SCRIPT=coop-check-done.sh"
if /I "%CMD%"=="scope"     set "SCRIPT=coop-check-scope.sh"
if /I "%CMD%"=="check-done" set "SCRIPT=coop-check-done.sh"

if not defined SCRIPT (
  echo 未知命令: %CMD% 1>&2
  echo 命令: index find new close cancel log brief lint selftest check-msg history done scope 1>&2
  exit /b 2
)

rem shift 不影响 %*，只能逐个重新拼参数。
set "ARGS="
:loop
if "%~1"=="" goto run
set "ARGS=%ARGS% "%~1""
shift
goto loop

:run
"%BASH%" "%HERE%%SCRIPT%" %ARGS%
exit /b %ERRORLEVEL%
