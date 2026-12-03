# Модели, текстуры и HDRI: как пополнить игру

## Что подготовлено

- `tools/fetch_assets.py` — поиск и скачивание исходников с проверкой лицензии.
- `tools/asset_sources.json` — запросы Sketchfab и отобранные материалы Poly Haven.
- Файлы попадают в `incoming/` и **не меняют игру**. В `assets/` переносится только
  проверенное: это защита готовой сборки от случайной замены моделей и текстур.

## Sketchfab: только некоммерческие

Разрешены `CC BY-NC` и `CC BY-NC-SA`. Лицензии `ND` исключены: игра упрощает сетки,
перекрашивает модели и пересобирает текстуры, а `ND` не разрешает производные.
`NC-SA` требует распространять изменённую модель на тех же условиях — это нужно
учесть перед переносом в общий `assets/`.

Ключ не записывается в проект, командную строку или отчёты. Нужна переменная
окружения `SKETCHFAB_API_KEY` (понимается и прежнее имя `SKETCHFAB_TOKEN`):

```bat
set SKETCHFAB_API_KEY=ваш_ключ
python tools\fetch_assets.py sketchfab
python tools\fetch_assets.py sketchfab --download --limit 5
```

```bash
export SKETCHFAB_API_KEY='ваш_ключ'
python3 tools/fetch_assets.py sketchfab
python3 tools/fetch_assets.py sketchfab --download --limit 5
```

Можно задать свой запрос, несколько раз:

```bash
python3 tools/fetch_assets.py sketchfab --query "low poly ginkgo tree" --query "chinese shop front" --download
```

Результат:

- `incoming/sketchfab/search.json` — что нашлось, до скачивания;
- `incoming/sketchfab/manifest.json` — только скачанное: UID, автор, лицензия, SHA-256;
- `incoming/sketchfab/SKETCHFAB_LICENSES.md` — заготовка атрибуций для `LICENSES.md`;
- рядом лежат `.glb`/`.gltf`/`.usdz` с UID в имени файла.

Перед скачиванием скрипт повторно запрашивает карточку модели и проверяет её
лицензию: поисковая выдача сама по себе не считается доказательством.

## Poly Haven: текстуры и HDRI

В `asset_sources.json` отобраны CC0-материалы: асфальт, тротуар, кирпич, кровля,
гофрированный металл, кора, трава, а также дневное, ночное и закатное HDRI-небо.

```bash
python3 tools/fetch_assets.py polyhaven
python3 tools/fetch_assets.py polyhaven --download
```

Скачиваются `Diffuse`, `nor_gl`, `Displacement` в 1K, для HDRI — `.hdr` и
tonemapped-превью. Ключ не нужен. Итог: `incoming/polyhaven/manifest.json`.

В игре уже есть приём этих материалов:

```bash
python3 tools/make_citytex.py <папка assets/textures> <кэш>
```

Он берёт материалы Poly Haven (CC0) и делает `sky_pano.jpg` из верхней
полусферы HDRI `kloofendal_48d_partly_cloudy_puresky`. Для PBR-карт высот есть
`tools/make_pbr.py`, для остальных фототекстур — `tools/make_textures.py`.

## Ограничение этой песочницы

Сейчас исходящий доступ разрешён только к GitHub, PyPI и NPM. Проверка
`api.sketchfab.com` и `api.polyhaven.com` даёт обрыв TLS, поэтому скачать
исходники из этой сессии нельзя даже при наличии ключа. Команды выше нужно
запустить там, где доступны:

- `api.sketchfab.com` и адреса скачивания Sketchfab;
- `api.polyhaven.com` и `dl.polyhaven.org`.

Скрипт не обходит это ограничение и не подменяет ассеты: он остановится с
понятным сообщением. Если сеть появится, загрузка выполняется теми же командами.
