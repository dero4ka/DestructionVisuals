# Destruction Visuals

Установщик паков (датапак с частицами + ресурспак) для Minecraft Java Edition с окном на WinAPI/GDI+.
Работает с любой сборкой игры: папку игры и лаунчер можно указать вручную. Сам Minecraft не скачивает.

## Автосборка

GitHub Actions собирает `DestructionVisuals.exe` при каждом push и pull request.

- Готовый zip: вкладка **Actions** -> последний запуск -> **Artifacts**.
- Релиз: создай тег `v0.3.0` (`git tag v0.3.0 && git push origin v0.3.0`), и zip появится в **Releases**.
- Вручную: Actions -> build -> **Run workflow**.

## Публикация одним кликом

Запусти `publish.bat`: он создаст репозиторий (через GitHub CLI или по адресу, который ты вставишь), отправит код и при желании поставит тег релиза. Нужен установленный [Git](https://git-scm.com/download/win).

## Локальная сборка

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -static -mwindows -o DestructionVisuals.exe launcher/launcher.cpp \
    -lgdiplus -lgdi32 -lshell32 -lole32 -lcomdlg32 -luuid
```

Версия Minecraft задаётся `DATA_PACK_FORMAT` и `RESOURCE_PACK_FORMAT` в начале `launcher/launcher.cpp`.
