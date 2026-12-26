# RutaWave (Qt)

[English](README.md) · **Українська**

![Головна сторінка RutaWave](docs/screenshot.webp)

Клієнт YouTube Music на Qt 6 для Linux і Windows. Це порт застосунку
[RutaWave для macOS](https://github.com/AratKruglik/ruta-wave) (автор Oleksii Kruhlyk, ліцензія MIT).
Застосунок неофіційний і не пов’язаний із Google чи YouTube.

Пісні грає власний плеєр music.youtube.com у прихованій вебсторінці, а весь інтерфейс нативний (QML).
Реклама для безкоштовних акаунтів лишається. Без входу працюють головна, огляд, чарти, пошук і програвання;
медіатека, вподобання та плейлисти потребують акаунта Google.

Google не дозволяє входити всередині інших застосунків, тому RutaWave відкриває маленьке вікно вашого браузера (Chrome, Chromium,
Brave, Edge або Vivaldi) з окремим чистим профілем. Увійдіть там; вікно закриється само, або закрийте його власноруч
(на Windows це може бути потрібно). Застосунок забере з цього профілю
сесію YouTube і видалить його. Пароля й вашого звичайного профілю він не бачить. Сесія зберігається незашифрованою
в теці даних застосунку, доступ до файлу маєте лише ви.

Готові файли для Windows та Arch Linux: [сторінка релізів](https://github.com/NoJustify/ruta-wave-qt/releases).

## Навіщо, якщо є вебдодаток

Музику тут грає той самий сайт, але його сторінка існує лише тоді, коли потрібна: не завантажується, доки
ви не натиснете «Відтворити», і зникає після 10 хвилин паузи, а трек, місце й черга лишаються.

| | RutaWave | Вебдодаток у Chrome |
| --- | --- | --- |
| Відкрито, нічого не грає | ≈ 175 МБ | ≈ 290–460 МБ |
| Грає | ≈ 400 МБ, 5 % ядра | ≈ 490 МБ, 10 % ядра |
| Після довгої паузи | ≈ 235 МБ | не вимірювали |

Arch Linux, Qt 6.12, вікно 1280×800, той самий трек, чистий профіль без входу; анонімна та спільна пам’ять
усіх процесів за даними cgroup, у першу хвилину після запуску. З часом обидва займають більше, тож ваші числа будуть вищі. На додачу: медіаклавіші, трей,
мініплеєр, тексти пісень і караоке, український інтерфейс.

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

## Тести

```bash
ctest --test-dir build --output-on-failure
```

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
| `src/session`, `src/browsersignin` | вебпрофіль і куки сесії; вхід через браузер |
| `src/player`, `js/` | керування плеєром сайту |
| `src/mediacontrols_*` | MPRIS у Linux, SMTC у Windows |
| `src/app`, `src/settings` | акаунт, плейлисти, посилання; налаштування |
| `qml/` | інтерфейс |
| `tests/` | тести розбору на збережених і зіпсованих відповідях, стану програвача, посилань і налаштувань |

Зміни у версіях: [CHANGELOG.md](CHANGELOG.md). Ліцензія: [MIT](LICENSE).
