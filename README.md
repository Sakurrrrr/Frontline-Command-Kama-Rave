# Frontline Command: Kama Rave

## Ветка rust-rewrite

[Новая версия на Rust и инструкции](rust/README.md). Для сборки запустите `cargo build --release --locked --manifest-path rust/Cargo.toml`. Готовый файл появится в `rust/target/release/FrontlineCommand-KamaRave-Rust.exe`. Клиенты Rust и C# используют разные сетевые протоколы.

## Предыдущая версия на C#

Тактическая 3D-стратегия для Windows с одиночными боями, сетевыми матчами 1 на 1 и редактором колод для семи армий.

![Поле боя](docs/screenshots/overview.png)

## Запуск

Распакуйте FrontlineCommand-KamaRave-Windows.zip и запустите FrontlineCommand-KamaRave.exe. Для игры по сети у обоих участников должна быть одинаковая версия.

## Сборка

В Windows 10 или 11 x64 с .NET Framework 4.8 запустите build.cmd из папки проекта. Готовая игра появится в `dist/FrontlineCommand-KamaRave.exe`. Текстуры встроены в EXE.

| Команда из корня проекта | Результат |
| --- | --- |
| `.\build.cmd` | Сборка игры |
| `.\build.cmd package` | Сборка игры и ZIP для публикации в `dist/` |
| `.\build.cmd test` | Проверка правил игры, карт, интерфейса и одиночного матча |
| `.\build.cmd net` | Те же проверки и сетевой матч на одном ПК |
| `.\build.cmd gpu` | Проверка OpenGL и сохранение кадров |
| `.\build.cmd bench` или `.\build.cmd frame` | Замеры производительности |
| `.\build.cmd gallery` | Галерея моделей |

## Структура проекта

- `src/` — игровая логика (Gameplay), интерфейс (Interface), сеть (Network), карта (World), модели (Models) и отрисовка (Rendering).
- `assets/` — текстуры и фон меню.
- `docs/` — руководство, каталог юнитов, источники и снимки игры.
- `tests/` — проверки и замеры производительности.
- `tools/` — генератор галереи моделей и упаковщик ZIP.
- `artifacts/` — временные файлы тестов и галереи. Каждая команда пишет в свою папку.
- `dist/` — локальные сборки. Для GitHub Releases используйте `FrontlineCommand-KamaRave-Windows.zip`.

Git исключает `dist/` и `artifacts/`. При ручной загрузке через сайт пропустите обе папки.

## Управление

WASD перемещает камеру, колесо меняет масштаб, Tab открывает общий план. ЛКМ выбирает отряд, ПКМ отдаёт приказ, U высаживает пехоту. Секторы захватывают командные машины.

[Все команды и правила игры](docs/README.txt) · [Каталог отрядов](docs/NewNames.txt) · [Визуальные ориентиры](docs/References.txt)

![Гарнизон в деревне](docs/screenshots/garrison.png)

![Лес](docs/screenshots/gpu-cover.png)
