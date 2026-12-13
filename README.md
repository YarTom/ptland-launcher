# PTLand Launcher

Лаунчер для сервера Create+ Ptland (Minecraft 1.21.1, NeoForge 21.1.233) на базе Prism Launcher.

## Отличия от стандартного Prism Launcher

- Упрощённый главный экран (`launcher-src/launcher/ptland/PtlandHomeWidget.*`): выбор аккаунта, кнопка «ИГРАТЬ» и переключатель обратно в обычный интерфейс Prism Launcher.
- Автосинхронизация сборки (`launcher-src/launcher/ptland/PtlandSyncTask.*`): при запуске сверяет локальные файлы с `manifest.json` по SHA-1, докачивает недостающие моды и конфиги, удаляет лишние в управляемых папках (`mods`, `config` и т.д.), не трогая `options.txt`, `saves/` и `screenshots/`. Инстанс `PTLand` создаётся автоматически с 6 ГБ RAM по умолчанию.
- Оффлайн-аккаунты: можно добавить ник и играть без предварительного входа через Microsoft.

## Структура

- `launcher-src/` — исходный код лаунчера (форк Prism Launcher).
- `scripts/` — `Dockerfile.linux-build` и скрипт сборки под Linux.
- `dist/` — собранные артефакты (в git не попадают).

## Сборка под Linux

Для сборки нужен Docker. По умолчанию используется `http://localhost:8080/modpack/manifest.json`, свой URL можно передать первым аргументом или через `PTLAND_MANIFEST_URL`:

```bash
./scripts/build-linux.sh https://example.com/modpack/manifest.json
```

Готовый лаунчер появится в `dist/linux/`, запуск:

```bash
./dist/linux/run.sh
```

## Сборка под Windows

В `launcher-src/.github/workflows/ptland-windows.yml` лежит workflow для GitHub Actions (MSVC + Qt6 + vcpkg). Чтобы он подхватывался на GitHub, его нужно перенести в `.github/workflows/` в корне репозитория (или пушить `launcher-src/` отдельным корнем).

Адрес манифеста задаётся через переменную репозитория `PTLAND_MANIFEST_URL` (Settings → Secrets and variables → Actions → Variables) либо вручную при запуске через `workflow_dispatch`.
