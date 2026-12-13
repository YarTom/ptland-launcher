# PTLand Launcher (на базе Prism Launcher)

Кастомный лаунчер для сервера **Create+ Ptland** (`Minecraft 1.21.1` / `NeoForge 21.1.233`), построенный на базе исходного кода **Prism Launcher**.

## Что изменено относительно оригинального Prism Launcher

1. **Упрощённый главный экран PTLand** (`launcher/ptland/PtlandHomeWidget.*`, `launcher/ui/MainWindow.*`):
   - Кнопка **«ИГРАТЬ»** автоматически проверяет обновления сборки, скачивает/удаляет моды и конфиги, а затем запускает игру с автоподключением к серверу.
   - Быстрый выбор и добавление аккаунта прямо на главном экране (**оффлайн-ник** или **Microsoft**).
   - Кнопка **«Расширенный режим»** при необходимости открывает классический интерфейс Prism Launcher (и обратно).
2. **Автосинхронизация сборки с сервера** (`launcher/ptland/PtlandSyncTask.*`):
   - Читает `manifest.json` по URL (`PtlandManifestUrl`, по умолчанию `BuildConfig.PTLAND_MANIFEST_URL`).
   - Автоматически создаёт и обновляет инстанс `PTLand` (Minecraft `1.21.1` + NeoForge `21.1.233`, выделение 6 ГБ RAM по умолчанию).
   - Проверяет SHA-1 файлов, докачивает недостающие/обновлённые моды и конфиги, удаляет устаревшие файлы в управляемых папках (`mods`, `config` и т.д.), не затрагивая `options.txt`, `saves/` и `screenshots/`.
3. **Поддержка оффлайн-аккаунтов без ограничений** (`AccountList.cpp`, `AccountListPage.cpp`, `LaunchController.cpp`):
   - Игроки могут добавлять оффлайн-ник без предварительной привязки Microsoft-аккаунта и запускать игру в обычном онлайн-режиме загрузки библиотек/ресурсов.

---

## Настройка раздачи сборки на сервере (`CreatePlusPtland`)

В `/home/yartom/Downloads/CreatePlusPtland/` добавлен генератор манифеста и раздача через nginx (порт `8080`):

1. В `.env` сервера укажите публичный IP или домен в `RESOURCE_PACK_HOST`:
   ```env
   RESOURCE_PACK_HOST=your.server.ip
   RESOURCE_PACK_PORT=8080
   ```
2. Сгенерируйте `modpack_dist/manifest.json` и файлы оверрайдов:
   ```bash
   cd /home/yartom/Downloads/CreatePlusPtland
   make modpack
   ```
3. Перезапустите контейнеры (или поднимите `resourcepack`):
   ```bash
   make up
   ```
   После этого манифест будет доступен по адресу `http://your.server.ip:8080/modpack/manifest.json`.
   При каждом обновлении сборки или конфигов достаточно снова выполнить `make modpack`.

---

## Сборка для Windows (GitHub Actions)

В `launcher-src/.github/workflows/ptland-windows.yml` подготовлен готовый workflow для сборки под Windows (MSVC + Qt6 + vcpkg):

1. Запушьте содержимое `launcher-src/` в ваш GitHub-репозиторий.
2. В настройках репозитория (**Settings → Secrets and variables → Actions → Variables**) добавьте переменную `PTLAND_MANIFEST_URL` со значением `http://your.server.ip:8080/modpack/manifest.json` (либо передайте её вручную при запуске `workflow_dispatch`).
3. Запустите workflow **Build PTLand Launcher (Windows)** и скачайте готовый Windows-архив из Artifacts.
