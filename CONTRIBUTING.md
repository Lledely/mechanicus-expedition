# Совместная работа над MECHANICUS: EXPEDITION

## Первый запуск

1. Установите Unreal Engine **5.9.0**, Git LFS, Visual Studio с набором инструментов C++ и Windows SDK.
2. Выполните `git lfs install`, затем клонируйте репозиторий и откройте `MechanicusExpedition.uproject` в Unreal Editor.
3. Нажмите **Play**. Карта комплекса создаётся при запуске. Инструкции по игре и упаковке Windows-билда находятся в [README.md](README.md).

## Ветки и pull requests

- Рабочая базовая ветка — `main`. Для каждой задачи создавайте отдельную ветку из актуальной `main`.
- Пушьте рабочую ветку и открывайте pull request в `main`. В описании укажите игровые изменения и проверки. Для правок интерфейса приложите кадр из игры.
- Карты `.umap` и ассеты `.uasset` хранятся через Git LFS. Перед изменением общего бинарного ассета выполните `git lfs lock "Content/путь/к/файлу.uasset"`. После слияния снимите блокировку командой `git lfs unlock "Content/путь/к/файлу.uasset"`.
- Коммитьте исходники, конфигурацию и игровые ассеты. Сборки, кэш, файлы IDE и сохранения исключены из репозитория.

## Проверка изменений

Для изменений в бою, эвакуации, способностях или прогрессии запустите в собранной версии `MechanicusExpedition.exe -ExpeditionSmoke -nullrhi -unattended`. В журнале игры должна появиться строка `EXPEDITION_SMOKE ALL PASSED`.

Для проверки рендера и интерфейса запустите `MechanicusExpedition.exe -ExpeditionRenderCheck -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended`. Кадры появятся в `MechanicusExpedition/Saved/RenderCheck/` внутри папки билда.
