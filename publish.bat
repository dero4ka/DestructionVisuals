@echo off
chcp 65001 >nul
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
title Destruction Visuals - публикация на GitHub

echo ==== Destruction Visuals: публикация на GitHub ====
echo Папка: %CD%
echo.

rem --- 0. проверка, что архив распакован целиком ---
if not exist "launcher\launcher.cpp" (
  echo Не найден файл launcher\launcher.cpp.
  echo Распакуй архив ПОЛНОСТЬЮ в обычную папку и запусти publish.bat оттуда,
  echo а не из окна архива.
  goto fail
)

where git >nul 2>&1
if errorlevel 1 goto nogit
for /f "delims=" %%v in ('git --version') do echo %%v

rem --- 1. проверка связи с GitHub ---
set "CODE=000"
for /f %%c in ('curl.exe -s -o nul -m 10 -w "%%{http_code}" https://github.com 2^>nul') do set "CODE=%%c"
echo Ответ github.com: !CODE!
if "!CODE!"=="200" goto netok
if "!CODE!"=="301" goto netok
if "!CODE!"=="302" goto netok
echo.
echo GitHub сейчас не отвечает. Проверь интернет и открывается ли github.com в браузере.
echo Если доступ ограничен, включи VPN или укажи прокси.
set "PX="
set /p PX=Прокси, например http://127.0.0.1:7890. Enter = без прокси: 
if defined PX (
  git config --local http.proxy "!PX!"
  set "HTTPS_PROXY=!PX!"
  set "HTTP_PROXY=!PX!"
)
:netok

if not exist ".git" (
  git init
  if errorlevel 1 goto fail
)

rem --- устойчивые к сбоям настройки сети ---
git config --local http.version HTTP/1.1
git config --local http.postBuffer 524288000
git config --local http.lowSpeedLimit 0
git config --local http.lowSpeedTime 999999

rem --- 2. имя и почта для коммитов ---
set "GNAME="
for /f "delims=" %%i in ('git config user.name 2^>nul') do set "GNAME=%%i"
if not defined GNAME (
  set /p GNAME=Твоё имя для коммитов: 
  if not defined GNAME goto fail
  git config --local user.name "!GNAME!"
)
set "GMAIL="
for /f "delims=" %%i in ('git config user.email 2^>nul') do set "GMAIL=%%i"
if not defined GMAIL (
  set /p GMAIL=Твоя почта для коммитов: 
  if not defined GMAIL goto fail
  git config --local user.email "!GMAIL!"
)

rem --- 3. коммит ---
git add -A
git commit -m "Destruction Visuals"
git branch -M main
git rev-parse --verify HEAD >nul 2>&1
if errorlevel 1 (
  echo Коммит не создался, файлы не добавлены. Смотри сообщения выше.
  goto fail
)
for /f %%n in ('git ls-files ^| find /c /v ""') do echo Файлов в коммите: %%n
echo.

rem --- 4. удалённый репозиторий ---
git remote get-url origin >nul 2>&1
if not errorlevel 1 goto pushloop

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
if not errorlevel 1 goto tag
rem репозиторий мог создаться, а отправка сорваться из-за сети - пробуем ещё раз
git remote get-url origin >nul 2>&1
if not errorlevel 1 goto pushloop
goto fail

:manual
echo Утилита gh не найдена, поэтому репозиторий создаём вручную.
echo 1. Открой https://github.com/new и создай ПУСТОЙ репозиторий без README.
echo 2. Скопируй его адрес, он заканчивается на .git
set "URL="
set /p URL=Адрес репозитория: 
if not defined URL goto fail
git remote add origin "!URL!"
if errorlevel 1 goto fail

rem --- 5. отправка с повторами ---
:pushloop
set "TRY=0"
:pushtry
set /a TRY+=1
echo Отправка на GitHub, попытка !TRY! из 3...
git push -u origin main > push_log.txt 2>&1
if not errorlevel 1 (
  type push_log.txt
  goto tag
)
type push_log.txt
if !TRY! lss 3 (
  timeout /t 4 >nul
  goto pushtry
)
goto pushfail

:tag
echo.
set "TAG="
set /p TAG=Версия для релиза, например v0.3.0. Enter = пропустить: 
if not defined TAG goto done
git tag "!TAG!"
git push origin "!TAG!"
if errorlevel 1 goto pushfail

:done
echo.
echo Готово! Сборка запустится сама на вкладке Actions твоего репозитория:
for /f "delims=" %%u in ('git remote get-url origin') do echo %%u
echo.
pause
exit /b 0

:pushfail
echo.
echo Не удалось отправить файлы на GitHub. Что проверить:
echo - открывается ли github.com в браузере, при блокировке включи VPN или укажи прокси,
echo   запусти скрипт снова, он спросит про прокси
echo - если в логе Authentication failed или 403, удали старые записи github
echo   в Диспетчере учётных данных Windows или выполни gh auth login
echo - если в логе есть слово timeout или RPC failed, просто запусти скрипт ещё раз
echo Полный лог отправки сохранён в файле push_log.txt рядом со скриптом.
echo.
pause
exit /b 1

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
