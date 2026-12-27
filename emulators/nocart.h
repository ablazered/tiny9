/* Localized texts for emulator programs. Include after plat.h. */
#ifndef NOCART_H
#define NOCART_H

/* Rows follow the TC_LANG_* order. */
static const char *const NOCART_TEXT[9][4] = {
    { "No game loaded.", "Open a game file:", "Add a game > Game file", "B: back" },
    { "Игра не загружена.", "Открой файл игры:", "Добавить игру > Файл игры", "B: назад" },
    { "Гру не завантажено.", "Відкрий файл гри:", "Додати гру > Файл гри", "B: назад" },
    { "未载入游戏。", "打开游戏文件：", "添加游戏 > 游戏文件", "B：返回" },
    { "No hay juego cargado.", "Abre un archivo de juego:", "Añadir juego > Archivo de juego", "B: volver" },
    { "Nenhum jogo carregado.", "Abra um arquivo de jogo:", "Adicionar jogo > Arquivo de jogo", "B: voltar" },
    { "Kein Spiel geladen.", "Spieldatei öffnen:", "Spiel hinzufügen > Spieldatei", "B: zurück" },
    { "Aucun jeu chargé.", "Ouvre un fichier de jeu :", "Ajouter un jeu > Fichier de jeu", "B : retour" },
    { "ゲームが読み込まれていません。", "ゲームファイルを開く：", "ゲームを追加 > ゲームファイル", "B：戻る" },
};
enum { NOCART_LINES = 4 };

/* Line under the first page of a program's notices (machine name and license). The license text and source are on the next pages. */
static const char *const NOTES_MORE[9] = {
    "A: play   DOWN: license, source",
    "A: играть   ВНИЗ: лицензия, исходники",
    "A: грати   ВНИЗ: ліцензія, джерела",
    "A：开始   下：许可证、来源",
    "A: jugar   ABAJO: licencia, fuente",
    "A: jogar   BAIXO: licença, fonte",
    "A: spielen   UNTEN: Lizenz, Quelle",
    "A : jouer   BAS : licence, source",
    "A：開始   下：ライセンス、出典",
};

/* Hint strip labels: at most 2 words and 23 bytes each. Rows follow the TC_LANG_* order. */
enum { HL_BACK, HL_SCROLL, HL_PLAY, HL_START, HL_SELECT, HL_FIRE, HL_KEY1, HL_KEY2, HL_KEYBOARD, HL_PRESS, HL_CLOSE, HL_COUNT };
static const char *const HINT_TEXT[9][HL_COUNT] = {
    { "back", "scroll", "play", "start", "select", "fire", "key 1", "key 2", "keyboard", "press", "close" },
    { "назад", "листать", "играть", "старт", "выбор", "огонь", "клавиша 1", "клавиша 2", "клавиатура", "нажать", "закрыть" },
    { "назад", "гортати", "грати", "старт", "вибір", "вогонь", "клавіша 1", "клавіша 2", "клавіатура", "натиснути", "закрити" },
    { "返回", "翻页", "游玩", "开始", "选择", "开火", "按键1", "按键2", "键盘", "输入", "关闭" },
    { "atrás", "desplazar", "jugar", "inicio", "elegir", "fuego", "tecla 1", "tecla 2", "teclado", "pulsar", "cerrar" },
    { "voltar", "rolar", "jogar", "iniciar", "escolher", "fogo", "tecla 1", "tecla 2", "teclado", "pulsar", "fechar" },
    { "zurück", "blättern", "spielen", "Start", "wählen", "Feuer", "Taste 1", "Taste 2", "Tastatur", "drücken", "schließen" },
    { "retour", "défiler", "jouer", "start", "choisir", "tir", "touche 1", "touche 2", "clavier", "appuyer", "fermer" },
    { "戻る", "スクロール", "遊ぶ", "スタート", "セレクト", "発射", "キー1", "キー2", "キーボード", "入力", "閉じる" },
};

static inline int nocart_lang(void) {
    static const char CODES[9][3] = { "en", "ru", "uk", "zh", "es", "pt", "de", "fr", "ja" };
#ifdef __wasm__
    char code[12];
    if (lang(code, (int)sizeof code) < 2) return 0;
    for (int i = 0; i < 9; i++) if (code[0] == CODES[i][0] && code[1] == CODES[i][1]) return i;
    return 0;
#else
    (void)CODES;
    return tc_lang();
#endif
}

static inline void nocart_leave(void) {
#ifdef __wasm__
    exit();
#else
    tc_request_exit();
#endif
}

static inline void nocart_draw(void (*text)(const char *s, int x, int y), const char *system, int x, int y, int step) {
    const char *const *t = NOCART_TEXT[nocart_lang()];
    text(system, x, y);
    for (int i = 0; i < NOCART_LINES; i++) text(t[i], x, y + (i + 1) * step + (i == NOCART_LINES - 1 ? step / 2 : 0));
}
static inline const char *hint_label(int id) { return HINT_TEXT[nocart_lang()][id]; }
#endif
