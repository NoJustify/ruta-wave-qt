# RutaWave (Qt)

[English](README.md) · **Українська**

[![Build](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml/badge.svg)](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/NoJustify/ruta-wave-qt)](https://github.com/NoJustify/ruta-wave-qt/releases)
[![AUR](https://img.shields.io/aur/version/rutawave-qt-bin?label=AUR)](https://aur.archlinux.org/packages/rutawave-qt-bin)

Клієнт YouTube Music для Linux і Windows з нативним інтерфейсом на Qt 6. Це порт застосунку
[RutaWave для macOS](https://github.com/AratKruglik/ruta-wave) (автор Oleksii Kruhlyk, ліцензія MIT).
Qt-версію створив Bohdan Shtoiko.
Застосунок неофіційний і не пов’язаний із Google чи YouTube.

![Головна сторінка RutaWave](docs/screenshot.webp)

## Навіщо, якщо є вебдодаток

Музику грає власний плеєр сайту, але його сторінка існує лише тоді, коли потрібна: не завантажується, доки
ви не натиснете «Відтворити», і зникає після десяти хвилин паузи. Трек, місце й черга лишаються.

| | RutaWave | Вебдодаток в окремому Chrome |
| --- | --- | --- |
| Відкрито, нічого не грає | ≈ 150 МБ, 0 % CPU | ≈ 460 МБ, 5 % CPU |
| Грає | ≈ 350 МБ, 3–4 % CPU | ≈ 505 МБ, 10 % CPU |
| Грає, після перегляду восьми сторінок | ≈ 405 МБ, 3–7 % CPU | ≈ 630 МБ, 16 % CPU |
| На паузі | ≈ 185 МБ, 0 % CPU (через десять хвилин) | ≈ 485 МБ, 1 % CPU |

Arch Linux, Qt 6.12, вікно 1280×800, той самий трек, чистий профіль без входу; анонімна та спільна пам’ять
усіх процесів за даними cgroup без віртуального композитора, у якому вони працювали, у першу хвилину після
запуску; CPU у відсотках одного ядра. Обидва проходили скриптом ті самі вісім сторінок; десять хвилин паузи RutaWave для
заміру скорочено, а Chrome міряли через пів хвилини після паузи. Версія 0.0.6 з типовою темою, середнє з двох
прогонів RutaWave і одного–двох Chrome (без тих, де його сторінка не завантажилася), ноутбук Ryzen із графікою Radeon 680M;
повторити можна через `tests/measure/measure.sh`. У справжньому використанні, з акаунтом, застосунок на тому
самому ноутбуці за кілька хвилин програвання займав близько 640 МБ (за PSS, куди входять і спільні бібліотеки,
тому напряму з таблицею це число не порівнюється).

Це порівняння з браузером, відкритим лише заради музики. Якщо браузер на Chromium і так працює, ще одна
вкладка з YouTube Music коштує менше, ніж RutaWave: близько 460 МБ на тому самому комп’ютері.

На додачу: медіаклавіші (MPRIS, медіакерування Windows), значок у треї, мініплеєр, тексти пісень із караоке,
англійський та український інтерфейс і теми: колір обкладинки, кольори вашої системи, вісім сталих або власні кольори
чи картинка. Реклама для безкоштовних акаунтів лишається.

## Віджет для Plasma

У KDE Plasma на панелі видно поточну пісню. Клік відкриває керування, лайк і дизлайк та чергу, клік середньою кнопкою
ставить на паузу. Віджет уже є в пакетах для Linux: клацніть правою кнопкою на панелі, виберіть «Додати віджети» і
знайдіть RutaWave.

![Віджет у темній і світлій темах Breeze](docs/widget.webp)

Віджет може брати тему додатка, зокрема з власною картинкою чи світлим фоном:

![Додаток і віджет разом міняють теми](docs/themes.gif)

## Установлення

Файли лежать на [сторінці релізів](https://github.com/NoJustify/ruta-wave-qt/releases).

- **Windows 10/11 (64 біти):** інсталятор або ZIP. Файли не підписані, тому SmartScreen може показати попередження.
- **Arch Linux:** з [AUR](https://aur.archlinux.org/packages/rutawave-qt-bin), `paru -S rutawave-qt-bin` (готовий пакет) або `paru -S rutawave-qt` (збирається на вашому
  комп’ютері); чи файлом: `sudo pacman -U rutawave-qt-*.pkg.tar.zst`
- **Debian 13 і новіші:** `sudo apt install ./rutawave-qt_*.deb`
- **Fedora 43:** `sudo dnf install ./rutawave-qt-*.rpm`
- **Інші дистрибутиви:** збірка з коду. Пакети користуються системним Qt, який має бути 6.8 або новішим;
  deb зібрано в Debian 13, rpm у Fedora 43, інші випуски можуть їх не прийняти.

Без входу працюють головна, огляд, чарти, пошук і програвання. Медіатека, вподобання та плейлисти
потребують акаунта Google.

## Вхід

Google не дозволяє входити всередині інших застосунків. RutaWave відкриває маленьке вікно вашого браузера
(Chrome, Chromium, Brave, Edge або Vivaldi) з окремим чистим профілем. Увійдіть там; вікно закриється само
(на Windows його, можливо, доведеться закрити вручну). Застосунок забирає з цього профілю сесію YouTube
і видаляє профіль. Пароля й вашого звичайного профілю браузера він не бачить.

Сесія зберігається незашифрованою в теці даних застосунку, у файлі, який можете читати лише ви.
Вихід з акаунта в застосунку видаляє її.

## Відомі обмеження

- Без входу YouTube віддає деякі треки (зазвичай офіційне аудіо) лише до 60-ї секунди. Так само поводиться
  і звичайна сторінка music.youtube.com у Qt WebEngine.
- Вхід перевірено зі справжнім акаунтом у Linux. Редагування плейлистів, вподобання й підписки зі справжнім
  акаунтом не перевірено.
- У Windows автоматична збірка перевіряє лише те, що зібраний застосунок запускається й відкриває вікно.
  Вхід, звук, медіаклавіші та інсталятор там не перевірено.
- Порівняно із застосунком для macOS немає паузи на час дзвінків, автоматичних оновлень, вибору кількох
  пісень і скасування дій.

## Збірка

Потрібні Qt 6.8 або новіший (Base, Declarative, Svg, WebChannel, WebEngine; у Windows ще WebSockets
і Positioning), CMake, Ninja та компілятор із C++20. В Arch:

```bash
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-svg qt6-webchannel qt6-webengine
```

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

```bash
./build/rutawave
```

Пакети: `cd packaging/arch && makepkg -si` в Arch (збирає закомічений стан), `cd build && cpack -G DEB`
у Debian, `cd build && cpack -G RPM` у Fedora. Без пакета `cmake --install build --prefix ~/.local`
установлює застосунок для поточного користувача разом зі значком і пунктом меню.

У Windows потрібні Visual Studio 2022 і Qt **для MSVC** (для MinGW немає WebEngine). У «x64 Native Tools
Command Prompt»:

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build
cd build && cpack
```

`cpack` створює ZIP та інсталятор (для інсталятора потрібен NSIS).

## Будова

| Тека | Що там |
| --- | --- |
| `src/parser`, `src/innertube`, `src/apirequest` | запити InnerTube та розбір відповідей |
| `src/session`, `src/browsersignin` | вебпрофіль і куки сесії; вхід через браузер |
| `src/player`, `js/` | керування плеєром сайту в прихованій сторінці |
| `src/mediacontrols_*`, `src/tray` | MPRIS, медіакерування Windows, трей |
| `plasmoid/` | віджет KDE Plasma: керування, оцінки та черга (додається через «Додати віджети») |
| `src/app`, `src/settings` | акаунт, плейлисти, посилання; налаштування |
| `qml/` | інтерфейс |
| `tests/` | тести розбору на збережених і зіпсованих відповідях; стан програвача, посилання, налаштування |

Помилки та ідеї: [issues](https://github.com/NoJustify/ruta-wave-qt/issues). Зміни:
[CHANGELOG.md](CHANGELOG.md). Ліцензія: [MIT](LICENSE).
