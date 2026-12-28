"use strict";
const TCI18n = (() => {
  // Russian forms for a number: 1 знак, 2 знака, 5 знаков.
  const plural = (n, one, few, many) => { const d = n % 10, h = n % 100; return d === 1 && h !== 11 ? one : d >= 2 && d <= 4 && (h < 12 || h > 14) ? few : many; };
  const count = (n, ...forms) => n + " " + plural(n, ...forms);
  const T = {
    "title": ["Tiny9", "Tiny9"],
    "lang.aria": ["Language", "Язык"],
    "tagline": ["A free, open-source engine for black-and-white games written in Lua or C, playable on ESP32 boards and in the browser.", "Бесплатный движок с открытым кодом для чёрно-белых игр на Lua или C. Игры работают на ESP32 и в браузере."],
    "add.title": ["Add a game", "Добавить игру"], "add.file": ["Choose a file", "Выбрать файл"],
    "add.hint": ["Or drop a file on the console.", "Или перетащи файл на консоль."],
    "view.btn": ["Display settings", "Настройки экрана"],
    "help.aria": ["What can I paste here?", "Что сюда вставить?"],
    "help.code": ["Code.", "Код."], "help.code.text": ["The whole game in Lua, for example from a chatbot's reply.", "Весь код игры на Lua, например из ответа чат-бота."], "help.example": ["Insert an example", "Вставить пример"],
    "help.link": ["Link.", "Ссылка."], "help.link.text": ["To a game someone shared with you:", "На игру, которой с тобой поделились:"], "help.file.text": ["Or to a .lua or .t9 file:", "Или на файл .lua или .t9:"],
    "add.formats": ["All formats", "Все форматы"],
    "share.title": ["Share this game", "Поделиться игрой"], "share.link": ["Copy link", "Скопировать ссылку"], "share.text": ["Copy as text", "Скопировать как текст"],
    "row.ai": ["Make a game with AI", "Как сделать игру с помощью ИИ"], "ai.copy": ["Copy", "Скопировать"], "game.clear": ["Clear", "Очистить"],
    "ai.prompt": [(url, idea) => `Read ${url}\n\n${idea}`, (url, idea) => `Прочитай ${url}\n\n${idea}`], "ai.roll": ["New idea", "Другая идея"],
    "ai.graphics": ["Advanced graphics", "Продвинутая графика"], "ai.graphics.note": ["(usually takes 3-5 times more time and tokens)", "(обычно требует в 3-5 раз больше времени и токенов)"],
    "ai.graphics.prompt": [url => `Make the graphics advanced: use everything the engine can do that fits this game. What it can do and where it is described: ${url}\n\nDo not simplify and do not stop at a minimal version.`,
      url => `Сделай продвинутую графику: используй всё, что умеет движок и что подходит этой игре. Что он умеет и где это описано: ${url}\n\nНе упрощай и не останавливайся на минимальной версии.`],
    "link.docs": ["Docs", "Документация"],
    "link.github": ["GitHub", "GitHub"],
    "link.flash": ["Flash a board", "Прошить плату"], "board.screen": ["Screen", "Экран"], "board.color": ["color", "цвет"],
                    "report.aria": ["Report of the ?run= script", "Отчёт скрипта ?run="],
    "screen.aria": ["Screen", "Экран"],
    "dpad.aria": ["D-pad", "Крестовина"],
    "face.aria": ["Buttons", "Кнопки"],
    "menu.aria": ["Menu (Esc key)", "Меню (клавиша Esc)"],
        "panel.aria": ["Page menu", "Меню страницы"],
    "dbg.summary": ["Debug (?debug=1)", "Отладка (?debug=1)"],
    "dbg.pause": ["Pause", "Пауза"], "dbg.resume": ["Resume", "Продолжить"],
    "dbg.step": ["Next frame", "Следующий кадр"], "dbg.save": ["Save", "Сохранить"], "dbg.restore": ["Restore", "Восстановить"],
    "dbg.cmd.aria": ["Command", "Команда"], "dbg.cmd.ph": ["command (try help), ↑ for the previous one", "команда (например, help), ↑: предыдущая"],
    "dbg.out.aria": ["Command output", "Вывод команд"],
    "dbg.watch.aria": ["Expression to watch", "За чем следить"], "dbg.watch.ph": ["watch: player.x", "например, player.x"],
    "dbg.watch.add": ["Watch", "Следить"], "dbg.watch.out.aria": ["Watched values", "Отслеживаемые значения"],
    "dbg.text": ["Screen as text", "Экран в виде текста"], "dbg.screen.aria": ["Screen as text", "Экран в виде текста"], "dbg.shot.alt": ["Screenshot", "Снимок экрана"],
        "board.aria": ["Board", "Плата"],
    "drop.here": ["Drop the file here\nto open it", "Отпусти файл,\nи он откроется"],
    "colors.label": ["Colors", "Цвета"], "pic.label": ["Dithering", "Дизеринг"], "pic.none": ["none", "нет"], "pic.none.why": ["There are no shades of gray on the screen now", "Сейчас на экране нет оттенков серого"],
    "board.file": ["Load a board file…", "Загрузить файл платы…"],
    "check.report.aria": ["Report", "Отчёт"],
    "err.ai.aria": ["Message for the AI", "Сообщение для ИИ"], "err.copy": ["Copy for the AI", "Скопировать для ИИ"],
        "game.ph": ["Paste Lua code or a game link", "Код Lua или ссылка на игру"],
        "game.run": ["Run", "Запустить"],     "game.share.aria": ["Link or text", "Ссылка или текст"],
    "image.summary": ["Image converter", "Конвертер изображений"],
    "image.pick": ["Choose an image", "Выбрать изображение"], "image.hint": ["PNG, JPEG, GIF or WebP", "PNG, JPEG, GIF или WebP"],
    "image.name": ["name", "имя"], "image.name.aria": ["Image name", "Имя изображения"],
    "image.w": ["width", "ширина"], "image.w.aria": ["Width", "Ширина"], "image.h": ["height", "высота"], "image.h.aria": ["Height", "Высота"],
    "image.fit": ["fit", "размещение"], "image.fit.aria": ["How the image fits", "Размещение изображения"],
    "image.fit.contain": ["whole image", "целиком"], "image.fit.cover": ["fill", "заполнить"], "image.fit.stretch": ["stretch", "растянуть"],
    "image.method": ["dithering", "дизеринг"], "image.method.aria": ["Dithering method", "Метод дизеринга"],
    "image.method.fs": ["Floyd-Steinberg", "Флойд-Стейнберг"], "image.method.bayer": ["ordered (backgrounds)", "упорядоченный (фоны)"],
    "image.method.outline": ["outline (sprites)", "контур (спрайты)"], "image.method.thresh": ["threshold", "порог"],
    "image.matrix": ["matrix", "матрица"], "image.matrix.aria": ["Matrix", "Матрица"],
    "image.contrast": ["contrast", "контраст"], "image.gamma": ["gamma", "гамма"], "image.invert": ["invert", "инверсия"],
    "image.trans": ["transparent", "прозрачность"], "image.trans.aria": ["Transparency", "Прозрачность"],
    "image.trans.auto": ["as in the file", "как в файле"], "image.trans.none": ["none", "нет"], "image.trans.alpha": ["from alpha", "по альфа-каналу"],
    "image.trans.white": ["white around the edges", "белое по краям"], "image.trans.paper": ["all white", "всё белое"],
    "image.tile": ["tile", "тайл"], "image.tile.w.aria": ["Tile width", "Ширина тайла"], "image.tile.h.aria": ["Tile height", "Высота тайла"],
    "image.grid": ["grid", "сетка"], "image.grid.c.aria": ["Columns", "Столбцы"], "image.grid.r.aria": ["Rows", "Строки"],
    "image.preview.aria": ["Preview", "Предпросмотр"],
    "image.more": ["More settings", "Другие настройки"], "image.about": ["Converts an image to black and white for use in a game. It is saved in this browser, and the game reads it with data(\"name\").", "Делает изображение чёрно-белым, чтобы вставить его в игру. Оно хранится в этом браузере, а в коде игры загружается через data(\"name\"), где name - имя изображения."],
    "image.add": ["Save image", "Сохранить изображение"], "image.insert": ["Insert into code", "Вставить в код"], "image.copy": ["Copy for the AI", "Скопировать для ИИ"],
    "image.snippet.aria": ["Text for the AI", "Текст для ИИ"],

    "hib.lost": ["The game started over after the reload. Its state is not kept with the debug console or a custom board file, and some browsers cannot restore it.", "После перезагрузки игра началась заново. Её состояние не сохраняется, если включена отладочная консоль или загружен свой файл платы, а некоторые браузеры не могут его восстановить."],
    "full.on": ["Full screen", "На весь экран"], "full.keys": ["Esc exits full screen, Backspace opens the menu", "Esc: выйти из полноэкранного режима, Backspace: меню"], "full.off": ["Exit full screen", "Выйти из полноэкранного режима"],
    "note.buttons": ["Use the console buttons to play.", "Управляй игрой кнопками консоли."],
    "host.nofeatures": [m => `Tiny9 needs a newer browser: Chrome 112, Firefox 121, Safari 18.2 or later (missing: ${m})`, m => `Для Tiny9 нужен браузер поновее: Chrome 112, Firefox 121, Safari 18.2 или новее (не поддерживается: ${m})`],
    "host.nomemory": [n => `Not enough memory for this program (${n} bytes)`, n => `Для этой программы не хватает памяти (${count(n, "байт", "байта", "байт")})`],
    "embed.summary": ["Embed on a website", "Встроить на сайт"], "embed.copy": ["Copy code", "Скопировать код"], "embed.copied": ["Copied", "Скопировано"], "embed.copyfail": ["Could not copy. The code is selected, copy it manually.", "Не удалось скопировать. Код выделен, скопируй его вручную."],
    "embed.about": ["Paste this code into a blog post or an itch.io page to play the game there.", "Вставь этот код в блог или на страницу itch.io, и играть можно будет прямо там."],
    "embed.aria": ["Embed code", "Код для встраивания"], "embed.open": ["open in Tiny9", "открыть в Tiny9"],
    "host.nocart": [k => "Game not found: " + k, k => "Игра не найдена: " + k],
    "boot.load": ["Loading", "Загрузка"], "boot.start": ["Starting", "Запуск"], "boot.stall": ["Waiting for data", "Ожидание данных"],
    "boot.cut": [p => `The page loaded only partly (${p}%). Reload it.`, p => `Страница загрузилась не полностью (${p}%). Обнови её.`],
    "host.failed": [m => "Could not start: " + m, m => "Не удалось запустить: " + m],
    "host.chip": [(ms, parts, rate, fps) => `chip: ${ms} ms/frame${parts ? " (" + parts + ")" : ""}, ${rate} fps of ${fps}`, (ms, parts, rate, fps) => `чип: ${ms} мс/кадр${parts ? " (" + parts + ")" : ""}, ${rate} к/с из ${fps}`],
    "host.chip.native": ["No estimate: in the browser this program runs as native WebAssembly", "Оценки нет: в браузере эта программа выполняется как обычный WebAssembly"],
    "host.chip.faster": ["No estimate for emulators", "Для эмуляторов оценки нет"],
    "chip.summary": ["Speed on the chip", "Скорость на плате"],
    "host.chip.draw": ["drawing", "рисование"], "host.chip.audio": ["sound", "звук"], "host.chip.modem": ["modem", "модем"],
    "host.board": [(w, h, lua, code, cart, store, save, nowasm, norx, chip, bus) =>
      `screen ${w}×${h}, 1 bit | chip ${chip} | Lua heap ${lua}, code ${code}, cartridge up to ${cart}, storage ${store}, save ${save}` + (bus ? ` | panel bus: a full frame ${bus} ms` : "") + (nowasm ? "" : " | no WASM") + (norx ? "" : " | no receiving by sound"),
      (w, h, lua, code, cart, store, save, nowasm, norx, chip, bus) =>
      `экран ${w}×${h}, 1 бит; чип ${chip}; куча Lua ${lua}, код ${code}, картридж до ${cart}, хранилище ${store}, сохранение ${save}` + (bus ? `; шина экрана: полный кадр ${bus} мс` : "") + (nowasm ? "" : "; без WASM") + (norx ? "" : "; без приёма по звуку")],
    "host.board.bad": [(name, why) => `Could not load the board file ${name}: ${why}`, (name, why) => `Не удалось загрузить файл платы ${name}: ${why}`],
    "unit.b": ["B", "Б"], "unit.kb": ["KB", "КБ"], "unit.mb": ["MB", "МБ"],

    "pad.on": [id => "Gamepad: " + id, id => "Геймпад: " + id],
    "pad.other": [id => `Gamepad "${id}" is not supported: it has no standard button layout`, id => `Геймпад «${id}» не поддерживается: у него нестандартная раскладка кнопок`],

    "dbg.frame": [(n, paused) => "frame " + n + (paused ? " (paused)" : ""), (n, paused) => "кадр " + n + (paused ? " (пауза)" : "")],
    "dbg.download": [n => "Download " + n, n => "Скачать " + n],

    "err.line": [n => `Error on line ${n}`, n => `Ошибка в строке ${n}`], "err.plain": ["Error", "Ошибка"],
    "err.slow": ["Too slow for the chip", "Слишком медленно для платы"],
    "err.slow.body": [(ms, budget, fps) => `A frame takes about ${ms} ms on the chip. At ${fps} fps it has ${budget} ms.`, (ms, budget, fps) => `На плате кадр занимает около ${ms} мс, а при ${fps} к/с на него отводится ${budget} мс.`],
    "copied": ["Copied", "Скопировано"], "copy.manual": ["Could not copy. The text is selected, copy it manually.", "Не удалось скопировать. Текст выделен, скопируй его вручную."],

    "check.running": ["Checking the game…", "Проверяю игру…"], "check.ready": ["✓ No problems found", "✓ Проблем не найдено"],
    "check.time": [s => `checked in ${s} s`, s => `проверено за ${s.replace(".", ",")} с`],
    "check.notes": [n => `⚠ Playable · ${n} ${n === 1 ? "warning" : "warnings"}`, n => `⚠ Можно играть · ${count(n, "предупреждение", "предупреждения", "предупреждений")}`],
    "check.problems": [n => `⚠ ${n} ${n === 1 ? "problem" : "problems"} found`, n => `⚠ ${plural(n, "Найдена", "Найдены", "Найдено")} ${count(n, "проблема", "проблемы", "проблем")}`],
    "check.play": ["Play anyway", "Всё равно запустить"], "check.copy": ["Copy the report for the AI", "Скопировать отчёт для ИИ"],
    "check.noworker": [why => `Could not check the game in this browser (${why})`, why => `Не удалось проверить игру в этом браузере (${why})`],
    "check.debug": ["Games are not checked on the ?debug=1 page. Type `report` in the console.", "На странице ?debug=1 игры не проверяются. Введи `report` в консоли."],
    "check.held": ["Game not launched. See the report below.", "Игра не запущена. Подробности в отчёте ниже."],
    "check.received": [n => `Received by sound: "${n}"`, n => `Игра принята по звуку: «${n}»`],

    "game.default.name": [h => "My game " + h, h => "Моя игра " + h],
    "game.toonew": ["This game needs a newer version of Tiny9.", "Для этой игры нужна более новая версия Tiny9."],
    "game.notinstalled": [m => "Could not install: " + m, m => "Не удалось установить: " + m],
    "game.installed": ["Installed", "Установлено"], "game.started": ["Started", "Запущено"],
    "game.done": [(verb, name, id, size) => `${verb}: "${name}" (id ${id}, ${size})`, (verb, name, id, size) => `${verb}: «${name}» (id ${id}, ${size})`],
    "game.notstored": [". The browser could not save the game, so it won't be in the game list", ". Браузер не смог сохранить игру, поэтому в списке игр её не будет"],
    "game.replaced": [". It replaced your previous game without `-- id:`", ". Она заменила предыдущую игру без `-- id:`"],
    "game.waiting": ["Choose an answer: A, B or a button below", "Ответь: нажми A, B или кнопку ниже"],
    "game.yes": ["A: Yes", "A: Да"], "game.no": ["B: No", "B: Нет"],
    "game.clash": [(n, v) => `You already have "${n}" (version ${v}). Replace it or install the new one as a copy?`, (n, v) => `У тебя уже есть «${n}» (версия ${v}). Заменить её или оставить обе?`],
    "game.replace": ["A: Replace", "A: Заменить"], "game.copy": ["Install as a copy", "Оставить обе"], "game.cancel": ["B: Cancel", "B: Отмена"],
    "game.copysuffix": [" (copy)", " (копия)"],
    "game.askinstall": [n => `Install "${n}"?`, n => `Установить «${n}»?`],
    "game.canceled": ["Installation canceled", "Установка отменена"],
    "game.loading": [u => "Loading " + u + "…", u => "Загрузка " + u + "…"],
    "game.nothing": ["Nothing to share yet: run your game or paste its code", "Пока нечем поделиться: запусти свою игру или вставь её код"],
    "game.toolong": [(size, room) => `The game is too big for a link: ${size} B, and a link holds up to ${room} B. Use "${t("share.text")}" instead.`, (size, room) => `Игра слишком большая для ссылки: ${size} Б, а помещается до ${room} Б. Нажми «${t("share.text")}».`],
    "game.link.done": [n => `Link copied (${n} characters)`, n => `Ссылка скопирована (${count(n, "знак", "знака", "знаков")})`],
    "game.link.manual": [n => `The link is ready (${n} characters). Copy it from the box.`, n => `Ссылка готова (${count(n, "знак", "знака", "знаков")}). Скопируй её из поля.`],
    "game.text.done": [n => `Text copied (${n} characters)`, n => `Текст скопирован (${count(n, "знак", "знака", "знаков")})`],
    "game.text.manual": [n => `The text is ready (${n} characters). Copy it from the box.`, n => `Текст готов (${count(n, "знак", "знака", "знаков")}). Скопируй его из поля.`],

    "paste.wanted": ["paste Lua code, a game link, or a game copied as text", "вставь код Lua, ссылку на игру или игру в виде текста"],
    "paste.notlink": [w => "This is not a link: " + w + ".", w => "Это не ссылка: " + w + "."],
    "paste.brokenlink": ["There is no complete game in this link. It may have been cut off when copied.", "В ссылке не хватает части игры. Возможно, ссылка обрезалась при копировании."],
    "paste.srcbad": ["The address after ?src= must start with http:// or https://.", "Адрес после ?src= должен начинаться с http:// или https://."],
    "paste.linkbad": ["This link is not supported. Use a Tiny9 game link or an http(s):// address of a game file.", "Такая ссылка не подходит. Нужна ссылка на игру Tiny9 или адрес файла игры, который начинается с http:// или https://."],
    "paste.empty": [w => "Nothing to run: " + w + ".", w => "Запускать нечего: " + w + "."],
    "paste.b32": ["This looks like a Tiny9 game copied as text, but part of it is missing or changed. Copy it again.", "Похоже на игру Tiny9 в виде текста, но часть её потерялась или изменилась. Скопируй её ещё раз."],
    "paste.b64": ["This looks like a Tiny9 game in base64, but part of it is missing or changed. Copy it again.", "Похоже на игру Tiny9 в base64, но часть её потерялась или изменилась. Скопируй её ещё раз."],
    "paste.unknown": ["This is not a game. Paste Lua code, a game link, or a game copied as text.", "Это не игра. Вставь код Lua, ссылку на игру или игру в виде текста."],
    "paste.filebad": ["The game file is damaged. Download or copy it again.", "Файл игры повреждён. Скачай или скопируй его ещё раз."],
    "paste.onlylink": ["This file contains only a link. Paste the link into the box to load the game.", "В этом файле только ссылка. Вставь её в поле, чтобы загрузить игру."],
    "paste.fetch.net": ["Could not load the file: you are offline, or the site does not allow other pages to read it.", "Не удалось загрузить файл: нет сети или сайт запрещает доступ к нему с других страниц."],
    "paste.fetch.status": [s => `Could not load the file: the site returned error ${s}.`, s => `Не удалось загрузить файл: сайт вернул ошибку ${s}.`],
    "paste.fetch.big": ["This file is too big.", "Этот файл слишком большой."],

    "image.info": [(w, h, mask, bytes, tw, th, tiles) => `${w}×${h} pixels, ${mask ? "with a mask" : "no mask"}, ${bytes} B, ${tiles} ${tiles === 1 ? "tile" : "tiles"} of ${tw}×${th}`, (w, h, mask, bytes, tw, th, tiles) => `${w}×${h} пикселей, ${mask ? "с маской" : "без маски"}, ${bytes} Б, ${count(tiles, "тайл", "тайла", "тайлов")} ${tw}×${th}`],
    "image.unreadable": ["Could not read the image. Use a PNG, JPEG, GIF or WebP file.", "Не удалось прочитать изображение. Подойдёт файл PNG, JPEG, GIF или WebP."],
    "image.delete": ["Delete", "Удалить"], "image.line": ["Show code", "Показать код"],
    "image.first": ["Choose an image first", "Сначала выбери изображение"],
    "image.badname": ["The name can have up to 32 characters: Latin letters, digits, _ . -", "В имени может быть до 32 знаков: латинские буквы, цифры, _ . -"],
    "image.nospace": ["Could not save the image: the browser storage is full", "Не удалось сохранить изображение: в хранилище браузера нет места"],
    "image.added": [n => `Image "${n}" is saved. Use data("${n}") in the game code, as shown below.`, n => `Изображение «${n}» сохранено. В коде игры используй data("${n}"), как показано ниже.`],
    "image.addfirst": ["Save the image first", "Сначала сохрани изображение"],
    "image.copied": ["Copied. Paste it into your message to the AI.", "Скопировано. Вставь в сообщение для ИИ."],
    "image.manual": ["Copy the text from the box", "Скопируй текст из поля"],

    "rx.noogg": ["This browser cannot read .ogg. Use a .wav file.", "Этот браузер не читает .ogg. Используй файл .wav."],
    "rx.unreadable": ["Could not read the sound file", "Не удалось прочитать звуковой файл"],
    "rx.filelen": [s => `Sound file: ${s} s`, s => `Звуковой файл: ${s.replace(".", ",")} с`],
    "rx.progress": [(s, at) => `Receiving: ${at} of ${s} s`, (s, at) => `Приём: ${at} из ${s.replace(".", ",")} с`],
    "rx.canceled": ["Receiving canceled", "Приём отменён"], "rx.filedone": ["Game received from the file", "Игра из файла принята"],
    "rx.fileend": ["The file ended before the whole game was received", "Файл закончился раньше, чем игра была принята целиком"],
    "pick.tap": ["Tap the page to choose a file", "Нажми на страницу, чтобы выбрать файл"],
    "rx.nomic": ["The microphone is not available. The page must be opened over https.", "Микрофон недоступен. Открой страницу по https."],
    "rx.denied": [e => "No access to the microphone: " + e, e => "Нет доступа к микрофону: " + e],
    "rx.micfail": [e => "Could not start the microphone: " + e, e => "Не удалось включить микрофон: " + e],
    "rx.micwarn": [on => `The microphone is on, but the browser did not turn off ${on}. The game may not be received.`, on => `Микрофон включён, но браузер не отключил ${on}. Возможно, принять игру не получится.`],
    "rx.miclive": ["Listening for a game", "Микрофон включён, жду игру"], "rx.stopped": ["Receiving stopped", "Приём остановлен"], "rx.cartdone": ["Game received", "Игра принята"],
  };
  // Console languages in the order of core/lang.inc. The host stores the index into this list.
  const CONSOLE = ["en", "ru", "uk", "zh", "es", "pt", "de", "fr", "ja"];
  // Uses the same language tag mapping as tc_lang_find.
  const consoleIndex = tag => {
    const p = String(tag || "").toLowerCase().split(/[-_]/);
    const at = CONSOLE.indexOf(p[0]);
    if (at < 0 || (p[0] === "zh" && (p.includes("hant") || ["tw", "hk", "mo"].includes(p[1])))) return 0;
    return at;
  };
  const NAMES = ["English", "Русский", "Українська", "简体中文", "Español", "Português", "Deutsch", "Français", "日本語"];
  const idx = l => l === "ru" ? 1 : 0;
  function readDevice() {
    const v = TCUtil.settings().lang;
    return typeof v === "number" && v >= 0 && v < CONSOLE.length ? v : consoleIndex(navigator.language);
  }
  let device = readDevice(), current = device === 1 ? "ru" : "en", engine = null, consoleSeen = null;
  const live = new Map(), listeners = [];

  function t(key, ...args) {
    const row = T[key];
    if (!row) throw new Error("no text " + key);
    const v = row[idx(current)];
    return typeof v === "function" ? v(...args) : v;
  }
  function text(el, fn) {
    if (fn === null) { live.delete(el); el.textContent = ""; return; }
    const f = typeof fn === "string" ? () => fn : fn;
    live.set(el, f);
    el.textContent = f();
  }
  function applyStatic() {
    document.documentElement.lang = current;
    document.title = t("title");
    for (const el of document.querySelectorAll("[data-i18n]")) el.textContent = t(el.dataset.i18n);
    for (const el of document.querySelectorAll("[data-i18n-attr]"))
      for (const pair of el.dataset.i18nAttr.split(";")) { const [attr, key] = pair.split(":"); el.setAttribute(attr, t(key)); }
    for (const b of document.querySelectorAll("[data-lang]")) b.setAttribute("aria-pressed", String(idx(b.dataset.lang) === device));
    const other = document.getElementById("lang-other");
    other.hidden = device < 2;
    other.textContent = NAMES[device];
    other.lang = CONSOLE[device];
  }
  function render() {
    applyStatic();
    for (const [el, f] of live) el.textContent = f();
    for (const f of listeners) f();
  }
  function setDevice(i, fromEngine = false) {
    if (i === device) return;
    device = i;
    current = i === 1 ? "ru" : "en";
    if (!fromEngine) {
      TCUtil.storeSetting("lang", i);
      engine?.lang_set(i);
      if (engine) consoleSeen = i;
    }
    render();
  }
  const set = l => setDevice(idx(l));
  function follow(exp) {
    engine = exp;
    consoleSeen = exp.lang_get();
    setDevice(consoleSeen, true);
    return () => { const now = exp.lang_get(); if (now !== consoleSeen) { consoleSeen = now; setDevice(now, true); } };
  }
  function bind() {
    for (const b of document.querySelectorAll("[data-lang]")) b.addEventListener("click", () => set(b.dataset.lang));
    render();
  }
  const onChange = f => listeners.push(f);
  const has = key => key in T;
  const decimal = v => (current === "ru" ? String(v).replace(".", ",") : String(v));
  const size = n => n < 1024 ? n + " " + t("unit.b") : decimal((n / 1024).toFixed(1)) + " " + t("unit.kb");
  const strings = () => Object.fromEntries(Object.entries(T).filter(([, v]) => typeof v[0] === "string").map(([k, v]) => [k, { en: v[0], ru: v[1] }]));
  return { t, text, bind, set, follow, onChange, lang: () => current, size, decimal, strings, has, consoleIndex };
})();
