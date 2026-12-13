@echo off
chcp 65001 >nul
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
title Destruction Visuals - публикация на GitHub

echo ==== Destruction Visuals: публикация на GitHub ====
echo.

where git >nul 2>&1
if errorlevel 1 goto nogit

if not exist ".git" (
  git init
  if errorlevel 1 goto fail
)

rem --- имя и почта для коммитов, если Git ещё не настроен ---
set "GNAME="
for /f "delims=" %%i in ('git config user.name 2^>nul') do set "GNAME=%%i"
if not defined GNAME (
  set /p GNAME=Твоё имя для коммитов: 
  if not defined GNAME goto fail
  git config user.name "!GNAME!"
)
set "GMAIL="
for /f "delims=" %%i in ('git config user.email 2^>nul') do set "GMAIL=%%i"
if not defined GMAIL (
  set /p GMAIL=Твоя почта для коммитов: 
  if not defined GMAIL goto fail
  git config user.email "!GMAIL!"
)

rem --- коммит ---
git add -A
git commit -m "Destruction Visuals"
git branch -M main

rem --- удалённый репозиторий ---
git remote get-url origin >nul 2>&1
if not errorlevel 1 goto push

where gh >nul 2>&1
if errorlevel 1 goto manual

gh auth status >nul 2>&1
if errorlevel 1 (
  echo Нужно войти в GitHub. Сейчас откроется браузер.
  gh auth login
  if errorlevel 1 goto fail
)

set "REPO=DestructionVisuals"
set /p REPO=Название репозитория, Enter = DestructionVisuals: 
set "VIS=--public"
set "PRIV="
set /p PRIV=Сделать приватным? y или Enter = нет: 
if /i "!PRIV!"=="y" set "VIS=--private"

gh repo create "!REPO!" !VIS! --source=. --remote=origin --push
if errorlevel 1 goto fail
goto tag

:manual
echo Утилита gh не найдена, поэтому репозиторий создаём вручную.
echo 1. Открой https://github.com/new и создай ПУСТОЙ репозиторий без README.
echo 2. Скопируй его адрес, он заканчивается на .git
set "URL="
set /p URL=Адрес репозитория: 
if not defined URL goto fail
git remote add origin "!URL!"
if errorlevel 1 goto fail

:push
git push -u origin main
if errorlevel 1 goto fail

:tag
echo.
set "TAG="
set /p TAG=Версия для релиза, например v0.3.0. Enter = пропустить: 
if not defined TAG goto done
git tag "!TAG!"
git push origin "!TAG!"
if errorlevel 1 goto fail

:done
echo.
echo Готово! Сборка запустится сама на вкладке Actions твоего репозитория:
for /f "delims=" %%u in ('git remote get-url origin') do echo %%u
echo.
pause
exit /b 0

:nogit
echo Git не найден. Установи его отсюда: https://git-scm.com/download/win
echo После установки запусти этот файл снова.
echo.
pause
exit /b 1

:fail
echo.
echo Что-то пошло не так, смотри сообщение выше.
echo.
pause
exit /b 1
