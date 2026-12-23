# Afrora Launcher

**Afrora Launcher** — ребрендированный форк [PineconeMC](https://github.com/ElyPrismLauncher/Launcher) 12.0.0,
который сам является форком [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher).
Добавляет поддержку аккаунтов и скинов Ely.by, офлайн-аккаунты и улучшенный сборщик мусора.

- Исходный код PineconeMC заморожен (последний релиз 12.0.0), этот форк — только смена бренда:
  название, иконка, `afroralauncher.exe`, `afroralauncher.cfg`, сообщение о прекращении поддержки убрано, автообновление отключено.
- Бэкенды (метаданные, Ely.by OAuth, CurseForge/Modrinth) остались прежними, поэтому аккаунты и инстансы работают как раньше.
- Конфиг `pineconemc.cfg` и данные из портативной установки подхватываются автоматически.

## Лицензия

GPL-3.0-only. Оригинальные копирайты PineconeMC, Prism Launcher, PolyMC и MultiMC Contributors сохранены.
Проект не аффилирован с Prism Launcher, PineconeMC или Ely.by.

## Сборка (Windows, MSVC + Qt 6.11.2 + vcpkg)

```powershell
git submodule update --init --depth 1 cmake/vcpkg libraries/libnbtplusplus
cmake\vcpkg\bootstrap-vcpkg.bat -disableMetrics
cmake\vcpkg\vcpkg.exe install --triplet x64-windows

cmake -S . -B build -G "Ninja Multi-Config" `
  -DCMAKE_TOOLCHAIN_FILE=cmake/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64 `
  -DLauncher_BUILD_PLATFORM=official
cmake --build build --config Release
cmake --install build --config Release --prefix install
```

Готовый портативный набор: `install/afroralauncher.exe`; положите рядом пустой `portable.txt`, чтобы хранить данные в папке лаунчера.

Примечания для сборки на Windows: Java-библиотеки собираются с `-source 7`, поэтому `javac` нужен JDK 8 (не 21); `vcpkg` требует `rc.exe`/`mt.exe` из Windows SDK — путь к ним прописан в `cmake/vcpkg-triplets/x64-windows.cmake` под SDK 10.0.26100.0.
