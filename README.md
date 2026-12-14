# Frontline Command: Kama Rave

Тактическая 3D-стратегия для Windows x64 на Rust и Bevy. В игре есть одиночный бой против ИИ, сетевые матчи 1 на 1 и редактор колод для семи армий.

[Запуск, управление и сборка](rust/README.md) · [Источники](docs/References.txt)

![Взрыв в тестовой сцене версии 0.3.0](docs/screenshots/burst.png)

## Версия 0.3.0

В бою появились [вспышки и трассеры](docs/screenshots/tracer.png), искры, пыль от движения и [дым над обгоревшей техникой](docs/screenshots/smoke.png). Клавиша F8 меняет детализацию, F9 показывает частоту кадров. Для сетевого матча обоим игрокам нужна версия 0.3.0.

## Сборка из корня проекта

```powershell
cargo build --release --locked --manifest-path rust/Cargo.toml
```

Готовая игра находится в `rust/target/release/FrontlineCommand-KamaRave-Rust.exe`. Все игровые ресурсы встроены в EXE.
