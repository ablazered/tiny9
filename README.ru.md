<p align="center"><img src="docs/img/logo.png" width="400" alt="Tiny9"></p>

<p align="center"><sub>Автоматический перевод. <a href="README.md">Оригинал на английском</a></sub></p>

<p align="center"><b>Бесплатный движок с открытым исходным кодом для 1-битных игр на ESP32 и в браузере.</b></p>

<p align="center">
<a href="https://ablazered.github.io/tiny9/">Играть</a> ·
<a href="ai/README.md">Сделать игру</a> ·
<a href="docs/README.md">Документация</a> ·
<a href="https://github.com/ablazered/tiny9/releases">Релизы</a>
</p>

<p align="center">
<a href="https://github.com/ablazered/tiny9/actions/workflows/ci.yml"><img src="https://github.com/ablazered/tiny9/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-1e1c1c" alt="Лицензия MIT"></a>
<a href="#sloppify"><img src="https://img.shields.io/badge/slop-100%25-1e1c1c" alt="slop: 100%"></a>
</p>

<p align="center"><a href="https://ablazered.github.io/tiny9/"><img src="docs/img/trailer.gif" width="640" alt="Игры Tiny9 на устройстве: Kerbal Space Program, Lidslide, The Binding of Isaac, Doom с Freedoom, Sundial Isles, Night Shift"></a></p>

<p align="center"><a href="https://ablazered.github.io/tiny9/"><img src="docs/img/play.png" width="320" alt="Играть в браузере"></a></p>

Tiny9 - небольшой движок для чёрно-белых игр на ESP32. Такие дешёвые чипы можно встретить в какой-нибудь умной розетке, но, как выяснилось, их вполне хватает и для 3D-игр, и для эмуляции старых приставок.

Игры можно писать на Lua или C, а можно попросить нейросеть написать их за вас. API во многом похож на PICO-8 (правда, Tiny9 бесплатный), так что многие функции уже знакомы языковым моделям.

Если ESP32 под рукой нет, тот же движок можно попробовать в браузере. Чтобы поиграть, нажмите на любую картинку ниже.

<p align="center">
<a href="https://ablazered.github.io/tiny9/?cart=night-shift"><img src="docs/img/games/night-shift.png" width="32%" alt="Night Shift"></a>
<a href="https://ablazered.github.io/tiny9/?cart=captcha-the-flak"><img src="docs/img/games/captcha-the-flak.png" width="32%" alt="Captcha the Flak"></a>
<a href="https://ablazered.github.io/tiny9/?cart=ksp"><img src="docs/img/games/ksp.png" width="32%" alt="Kerbal Space Program"></a>
<a href="https://ablazered.github.io/tiny9/?cart=rogue"><img src="docs/img/games/rogue.png" width="32%" alt="Rogue"></a>
<a href="https://ablazered.github.io/tiny9/?cart=sundial-isles"><img src="docs/img/games/sundial-isles.png" width="32%" alt="Sundial Isles"></a>
<a href="https://ablazered.github.io/tiny9/?cart=lidslide"><img src="docs/img/games/lidslide.png" width="32%" alt="Lidslide"></a>
<a href="https://ablazered.github.io/tiny9/?cart=isaac"><img src="docs/img/games/isaac.png" width="32%" alt="The Binding of Isaac"></a>
<a href="https://ablazered.github.io/tiny9/?cart=pole-chudes"><img src="docs/img/games/pole-chudes.png" width="32%" alt="Поле чудес"></a>
<a href="https://ablazered.github.io/tiny9/?cart=reversi"><img src="docs/img/games/reversi.png" width="32%" alt="Reversi"></a>
<a href="https://ablazered.github.io/tiny9/?cart=vlak"><img src="docs/img/games/vlak.png" width="32%" alt="Vlak"></a>
<a href="https://ablazered.github.io/tiny9/?cart=ballerburg"><img src="docs/img/games/ballerburg.png" width="32%" alt="Ballerburg"></a>
<a href="https://ablazered.github.io/tiny9/?cart=freecell"><img src="docs/img/games/freecell.png" width="32%" alt="FreeCell"></a>
</p>

<p align="center"><sub><a href="games/">Другие игры</a></sub></p>

Попробуйте сделать игру вместе с ребёнком или другом: он придумывает правила, вы описываете их чат-боту, а через несколько минут уже можно играть. А если любите паять, можно ещё и [собрать настоящую приставку](docs/device.md#what-you-need).

## Возможности

- **Графика:** спрайты, тайловые карты, частицы, рейкастинг (как в Wolfenstein 3D), ландшафт по карте высот, 3D-модели с текстурами, дизеринг для имитации оттенков серого
- **Движение:** интерполяция (tweening), коллизии, поиск пути
- **Звук:** 8 голосов для звуковых эффектов, до 16 музыкальных дорожек, трекерные модули (MOD, XM, S3M), MML и 50 встроенных инструментов
- **Языки:** Lua 5.4, C (компиляция в WebAssembly)
- **Эмуляторы:** Game Boy, NES, Sega Master System и Game Gear, Neo Geo Pocket, ZX Spectrum и CHIP-8. В браузере ещё и Sega Mega Drive (Genesis), которую ESP32 уже не тянет
- **Экран:** 1 бит, любое разрешение от 128×64 пикселей. Для [некоторых дисплеев](docs/boards.md#example-boards) драйверы уже есть, для остальных можно [добавить свой](docs/boards.md#adding-a-display-type)
- **Управление:** крестовина, A, B, X, Y, START и SELECT, на некоторых платах ещё MENU
- **Микроконтроллеры:** ESP32, ESP32-S3 и ESP32-C3 ([проверенные платы](docs/device.md#what-has-been-tested))
- **Doom:** запускается

## Как сделать игру

Для начала можно отправить чат-боту или ИИ-агенту такой запрос, заменив идею игры на свою:

```
Прочитай https://raw.githubusercontent.com/ablazered/tiny9/main/ai/skill/make-tiny9-game/SKILL.md
и сделай мне игру для Tiny9: ты играешь за кота, которому надо успеть
скинуть всё с полок, пока его человек не проснулся.
```

Если пользуетесь чат-ботом, скопируйте Lua-код из его ответа в [веб-плеер](https://ablazered.github.io/tiny9/) и нажмите «Запустить». Tiny9 проверяет код перед запуском игры. Если что-то не так, нажмите «Скопировать отчёт для ИИ» и отправьте его обратно в чат.

ИИ-агент может сам установить консольную утилиту `tiny9`, проверять игру и делать скриншоты по ходу работы, так что копировать код из чата в браузер и обратно не придётся.

Tiny9 с самого начала рассчитан на такую работу. По ссылке из запроса лежат [подробные инструкции для ИИ](ai/skill/make-tiny9-game/SKILL.md), и проверял я их на моделях, которые о Tiny9 ничего не знали. Функции, которых хватает для большинства игр, описаны в [одном коротком файле](ai/ai.md): его можно целиком включить в промпт. Движок прощает довольно много ошибок в коде: например, `x++` и `&&` здесь работают, хотя в Lua такого синтаксиса нет. Игра может запуститься, даже если ответ чат-бота оборвался перед последним `end`. Если в коде есть вызов несуществующей функции, он пропускается, а в отчёте будет подсказка, чем его заменить.

Ну а интересно ли в это играть, проверять уже вам.

Подробнее о процессе в [руководстве по созданию игр с ИИ](ai/README.md), а в [docs/make-a-game.md](docs/make-a-game.md) есть пример для тех, кто хочет писать игры сам.

## Запуск на ESP32

Для тяжёлых игр понадобится плата на ESP32-S3 с 16 МБ флеш-памяти и 8 МБ PSRAM (её можно купить за несколько долларов), небольшой дисплей и несколько кнопок. Для простых игр на Lua хватит платы попроще. Вот [что понадобится для сборки](docs/device.md#what-you-need). Если драйвера для выбранного экрана ещё нет, его можно [добавить](docs/boards.md#adding-a-display-type) самостоятельно или попросить об этом ИИ-агента.

Скачайте прошивку для своей платы [со страницы релизов](https://github.com/ablazered/tiny9/releases) и [прошейте её](docs/device.md#flash-a-release) через Chrome или Edge. **Всё, что было на плате, при этом будет стёрто.** Затем свои игры можно будет загружать [по Wi-Fi](docs/device.md#files-over-wi-fi).

Веб-версия не эмулирует ESP32: в браузере работает сам движок, скомпилированный в WebAssembly, и по умолчанию скорость игр не ограничена производительностью чипа. Чтобы прикинуть, с какой скоростью игра на Lua будет работать на плате, откройте меню приставки, «Настройки», и поставьте для пункта «Загрузка процессора» значение «как плата».

## Сборка из исходников

Для сборки понадобятся `sh`, Git и Python 3 с `venv` и `pip`.

```sh
git clone https://github.com/ablazered/tiny9
cd tiny9 && ./t9 build
```

После сборки откройте `web/dist/index.html` в браузере. Консольная утилита `tiny9` будет в `cli/dist/`. Сборка прошивки описана [здесь](docs/device.md#build-it-yourself).

## Трейлер

https://github.com/user-attachments/assets/33e02ef4-712c-4799-8ec8-ef43d2834029

## Sloppify!

Tiny9 - маленький движок, устроенный так, чтобы языковым моделям было проще писать для него игры. А LLM, как известно, всего лишь распиаренный T9. Отсюда и название.

Писать сам движок я, естественно, тоже поручил нейросети. Я решал, что и как должно работать, играл в то, что получалось, и от сборки к сборке дорабатывал задуманное. При этом так и не прочитал ни строчки кода.

## Отдельное спасибо

- [Вадиму Башурову](https://bashurov.net), автору DOS-игры «Поле чудес», в которую в девяностых играли по всему бывшему СССР. [Порт](games/ports/pole-chudes/) выложен с его благословения
- [Денису Ширяеву](https://shir-man.com), чей [pole-chudes-2](https://github.com/DenisSergeevitch/pole-chudes-2) вдохновил меня на этот порт
- [Экхарду Крузе](https://www.eckhardkruse.net), автору [Ballerburg](https://www.eckhardkruse.net/atari_st/baller.html) (1987), культовой в Германии игры для Atari ST. Он любезно разрешил выложить здесь её [порт](games/ports/ballerburg/)
- Джозефу Уайту, создателю [PICO-8](https://www.lexaloffle.com/pico-8.php)
- [Мирославу Немечеку](https://www.breatharian.eu/sw/vlak/index.html), автору Vlak, который разрешает делиться своими играми и портировать их
- Всем, чей код попал в обучающие данные

Авторы остальных игр, эмуляторов, шрифтов и библиотек перечислены в [THIRD-PARTY.md](THIRD-PARTY.md).

## Как помочь проекту

Если хотите помочь с разработкой, начните с [CONTRIBUTING.md](CONTRIBUTING.md). Как сообщать об уязвимостях, описано в [SECURITY.md](SECURITY.md).

## Лицензия

Tiny9 распространяется под лицензией [MIT](LICENSE). У стороннего кода и данных [свои лицензии](THIRD-PARTY.md).

- **Эмуляторы.** В репозитории нет ROM-образов коммерческих игр. Для эмуляторов в веб-плеере собраны homebrew-игры, которые разрешено распространять бесплатно.
- **Порты** (`games/ports/`) основаны на коде и данных, которые авторы выложили сами или разрешили использовать.
- **Демейки** (`games/demakes/`) - бесплатные неофициальные фанатские версии коммерческих игр. Названия, персонажи и музыка оригиналов принадлежат правообладателям.
