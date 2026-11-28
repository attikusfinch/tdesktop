# Перенос Telegram Desktop на Rust

Базовый коммит `f799b4f5261d82b36e64f1984f9527d305ec0f79` совпал у веток `dev` форка и upstream. В таблице учтены файлы, отслеживаемые Git внутри `Telegram/SourceFiles`. Библиотеки за пределами этого каталога и внешние зависимости учитываются отдельно. Число файлов описывает объём исходников. Трудоёмкость переноса у них разная.

## Текущая партия

Ориентир — 12 часов с начала этой партии, до 29 ноября 2026 года 11:42 по Ташкенту. Это желаемый срок. Прогноза завершения всего клиента пока нет.

| Направление | Объём | Проверка в этой партии |
|---|---|---|
| Хранилище сообщений | SparseIdsList: подсчёт элементов и удалений, границы окна выборки, пропуски, условия подсчёта хвоста | Подключено в исходниках · без сборки |
| Настройки аккаунта | 57 методов PremiumLimits и 13 методов LevelLimits: ключи конфигурации, значения по умолчанию и выбор режима | Подключено в исходниках · без сборки |
| Редактор Instant View | Нумерация, маркеры, слияние, вставка и нормализация списков | Подключено в исходниках · без сборки |
| Диалоги | Порядок и лимит закреплённых чатов, изменения при откреплении, локальные и облачные счётчики основного списка | Подключено в исходниках · без сборки |
| Фотографии профиля | Хранилище по пользователям, резервные идентификаторы, счётчики, объединение и обрезка выборок | Подключено в исходниках · без сборки |
| Непрочитанные | Счётчики и пропуски, упоминания, реакции и голоса, очередность запросов и отметок о прочтении | Подключено в исходниках · без сборки |
| Общие медиа | Индексы и формирование выборок сообщений | В работе |
| Медиаальбомы | Расчёт геометрии раскладки | В работе |

Новые результаты считаются отдельно от предыдущего Windows-пилота. Перенос засчитывается как подключённый на уровне исходников после проверки точек вызова и публикации в форке. Исполнение и линковка отмечаются только после отдельной проверки.

## Проверенный пилот

| Показатель | Состояние |
|---|---|
| Исходная база | 1 655 файлов реализации клиентского кода |
| Полностью заменены и проверены в штатной сборке | 0 |
| Подтверждённые функциональные переносы | 1 — построение сетки Instant View, обе перегрузки BuildTableGrid |
| Пилот | Расчёт сетки таблиц Instant View |
| Исходная C++-реализация | 28 из 28 проверок upstream прошли в изолированной сборке с подстановкой типов |
| Rust-реализация | Обе перегрузки BuildTableGrid используют Rust. Отдельные вспомогательные функции и шаблоны выбора остаются в C++. Прошли 5 тестов Rust |
| C++ с Rust через адаптер | На Windows x64 прошли 28 из 28 исходных проверок в изолированной сборке с подстановкой типов |
| Интеграция CMake | В ветке `rust/iv-table-grid` библиотека подключена к `td_iv` и `test_iv_editor_table_grid`. Изолированные проверки CMake прошли в Debug и RelWithDebInfo |
| Штатный тест | 28 из 28 проверок прошли через Rust на коммите `fab94b3` |
| Штатная Windows-сборка | Telegram.exe собран и слинкован в Debug x64 с Qt 6.11.2 и MSVC 14.44.35207. Для штатной сборки Windows код сетки включён в общий архив tdesktop_rust.lib |
| Граница проверки | Подтверждена линковка клиента. Ручной запуск интерфейса и сборки на других платформах не проверялись |

Модуль засчитывается, когда клиент использует Rust в рабочей сборке и исходные тесты проходят через этот путь. При переполнении суммы ширин Rust ограничивает ширину значением `i32::MAX`. Такое переполнение знакового целого в C++ имеет неопределённое поведение.

## Исходные файлы по каталогам

I — реализации, T — тестовые реализации, H — заголовки, TH — тестовые заголовки, O — остальные файлы. Правила по расширениям и путям приведены в коде ниже. Строка codegen учитывается по тем же правилам.

| Каталог | I | T | H | TH | O |
|---|---:|---:|---:|---:|---:|
| (root) | 9 | 0 | 9 | 0 | 1 |
| _other | 14 | 0 | 4 | 0 | 0 |
| api | 62 | 0 | 63 | 0 | 1 |
| boxes | 126 | 0 | 127 | 0 | 14 |
| calls | 41 | 0 | 41 | 0 | 1 |
| chat_helpers | 28 | 0 | 29 | 0 | 2 |
| codegen | 0 | 0 | 0 | 0 | 1 |
| core | 36 | 0 | 42 | 0 | 0 |
| countries | 2 | 0 | 2 | 0 | 0 |
| data | 107 | 0 | 126 | 0 | 0 |
| dialogs | 47 | 0 | 41 | 0 | 3 |
| editor | 58 | 0 | 60 | 0 | 1 |
| export | 18 | 0 | 19 | 0 | 1 |
| ffmpeg | 2 | 0 | 3 | 0 | 0 |
| gram | 7 | 7 | 8 | 1 | 47 |
| history | 150 | 0 | 157 | 0 | 2 |
| info | 116 | 0 | 121 | 0 | 9 |
| inline_bots | 10 | 0 | 10 | 0 | 0 |
| intro | 10 | 0 | 10 | 0 | 1 |
| iv | 74 | 11 | 75 | 2 | 1 |
| lang | 11 | 0 | 14 | 0 | 0 |
| layout | 6 | 0 | 6 | 0 | 0 |
| main | 8 | 0 | 8 | 0 | 0 |
| media | 73 | 0 | 78 | 0 | 3 |
| menu | 17 | 0 | 18 | 0 | 0 |
| mtproto | 35 | 0 | 39 | 0 | 2 |
| overview | 3 | 0 | 3 | 0 | 1 |
| passport | 12 | 0 | 12 | 0 | 1 |
| payments | 22 | 0 | 30 | 0 | 1 |
| platform | 73 | 0 | 84 | 0 | 5 |
| poll | 3 | 0 | 3 | 0 | 0 |
| profile | 3 | 0 | 3 | 0 | 1 |
| settings | 56 | 0 | 60 | 0 | 5 |
| statistics | 20 | 0 | 22 | 0 | 1 |
| storage | 22 | 0 | 22 | 0 | 0 |
| support | 5 | 0 | 5 | 0 | 0 |
| tde2e | 2 | 0 | 2 | 0 | 0 |
| test | 0 | 96 | 0 | 89 | 94 |
| tests | 0 | 18 | 0 | 7 | 0 |
| tgw | 32 | 0 | 31 | 0 | 1 |
| ui | 219 | 0 | 226 | 0 | 22 |
| wallet | 67 | 0 | 67 | 0 | 1 |
| webauthn | 7 | 0 | 5 | 0 | 1 |
| window | 42 | 0 | 43 | 0 | 3 |
| **Всего** | 1655 | 132 | 1728 | 99 | 227 |

## Воспроизведение подсчёта

Скрипт запрашивает дерево указанного коммита и проверяет, что GitHub вернул его полностью. Для пилота отдельно подсчитывает определения функций в исходнике и именованные проверки upstream.

```python
import requests, collections, pathlib, re
sha = "f799b4f5261d82b36e64f1984f9527d305ec0f79"
r = requests.get(f"https://api.github.com/repos/telegramdesktop/tdesktop/git/trees/{sha}?recursive=1")
r.raise_for_status()
j = r.json()
assert not j.get("truncated")
rows = collections.defaultdict(collections.Counter)
for x in j["tree"]:
    p = x["path"]
    if x["type"] != "blob" or not p.startswith("Telegram/SourceFiles/"): continue
    q = p.removeprefix("Telegram/SourceFiles/")
    parts = q.split("/")
    ext = pathlib.PurePosixPath(p).suffix
    cat = "H" if ext in (".h", ".hpp") else "I" if ext in (".cpp", ".cc", ".c", ".mm", ".m") else "O"
    test = bool(set(parts[:-1]) & {"test", "tests"}) or pathlib.PurePosixPath(p).stem.startswith("test_") or pathlib.PurePosixPath(p).stem.endswith("_tests")
    if test and cat in ("I", "H"): cat = "T" if cat == "I" else "TH"
    rows[parts[0] if len(parts)>1 else "(root)"][cat] += 1
for name, counts in sorted(rows.items()): print(name, dict(counts))
print("TOTAL", dict(sum(rows.values(), collections.Counter())))
base = f"https://raw.githubusercontent.com/telegramdesktop/tdesktop/{sha}/Telegram/SourceFiles/"
for file in ("iv/editor/iv_editor_page_table_grid.cpp", "iv/editor/iv_editor_page_table_grid.h", "tests/test_iv_editor_table_grid.cpp"):
    r = requests.get(base + file); r.raise_for_status(); s = r.text
    if file.endswith(".cpp") and "/editor/" in file:
        print("cpp definitions", re.findall(r"^(?:int|bool|void|TableGrid) (\w+)\(", s, re.M))
    elif file.endswith(".h"):
        print("templates", len(re.findall(r"^template <", s, re.M)))
    else:
        block = s.split("std::vector<Check> Checks()", 1)[1].split("} // namespace", 1)[0]
        print("named checks", len(re.findall(r'^\s*\{ "[^"\n]+",', block, re.M)))
```
