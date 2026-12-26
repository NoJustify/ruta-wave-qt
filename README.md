# RutaWave (Qt)

Клієнт YouTube Music на Qt 6 для Linux і Windows. Це порт застосунку
[RutaWave для macOS](https://github.com/AratKruglik/ruta-wave) (автор Oleksii Kruhlyk, ліцензія MIT).
Застосунок неофіційний і не пов’язаний із Google чи YouTube.

Пісні грає власний плеєр music.youtube.com у прихованій вебсторінці, а весь інтерфейс нативний (QML).
Реклама для безкоштовних акаунтів лишається. Без входу працюють головна, огляд, чарти, пошук і програвання;
медіатека, вподобання та плейлисти потребують акаунта Google.

Готові файли для Windows та Arch Linux: [сторінка релізів](https://github.com/NoJustify/ruta-wave-qt/releases).

**Відоме обмеження.** Без входу YouTube віддає деякі треки (зазвичай офіційне аудіо) лише до 60-ї секунди.
Так само поводиться і звичайна сторінка music.youtube.com у Qt WebEngine. Чи знімає це вхід в акаунт, не перевірено.

## Збірка на Linux

Потрібні Qt 6.8 або новіший, CMake, Ninja та компілятор із C++20. В Arch:

```bash
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-svg qt6-webchannel qt6-webengine
```

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
./build/rutawave
```

В Arch зручніше зібрати пакет і поставити його через pacman:

```bash
cd packaging/arch && makepkg -si
```

Установлення без пакета, для поточного користувача, разом зі значком і пунктом меню:

```bash
cmake --install build --prefix ~/.local
```

## Збірка на Windows

Потрібні Visual Studio 2022 (C++), Qt 6.8+ **для MSVC** з модулями WebEngine, WebChannel і Positioning, CMake та Ninja.
MinGW не підходить: для нього немає Qt WebEngine. У «x64 Native Tools Command Prompt»:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build
cd build && cpack
```

`cpack` створює ZIP та інсталятор (для інсталятора потрібен NSIS). Те саме робить GitHub Actions
(`.github/workflows/build.yml`), готові файли лежать в артефакті `RutaWave-windows`.

## Чого немає порівняно з оригіналом

- пауза на час дзвінків;
- автоматичні оновлення;
- вибір кількох пісень і перетягування їх на плейлист;
- скасування та повтор дій.

## Будова

| Тека | Що там |
| --- | --- |
| `src/parser` | розбір відповідей InnerTube |
| `src/innertube`, `src/apirequest` | запити до music.youtube.com |
| `src/session` | вебпрофіль, вхід і вихід; куки зберігає лише цей профіль |
| `src/player`, `js/` | керування плеєром сайту |
| `src/mediacontrols_*` | MPRIS у Linux, SMTC у Windows |
| `src/app` | акаунт, плейлисти, налаштування, посилання |
| `qml/` | інтерфейс |
| `tests/` | тести розбору на збережених відповідях |
