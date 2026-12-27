struct Note { u8 at; short hz, slide, ms; u8 wave, vol; };          /* at: delay in updates, slide: Hz per second */
static void note(int at, int hz, int slide, int ms, int wave, int vol) {
    u8 b[12] = {(u8)wave, (u8)vol, (u8)hz, (u8)(hz >> 8), (u8)slide, (u8)((unsigned)slide >> 8), 1, (u8)(ms / 4), 0, 0, 3, 0};
    sfx_at(at, b);
}
enum { S_MOVE, S_PICK, S_ROAD, S_DOZE, S_BUILD, S_BIG, S_NO, S_OPEN, S_CLOSE, S_BOOM, S_BIGBOOM, S_SIREN, S_MONSTER, S_HORN, S_FOG, S_GOOD, S_BAD, S_QUAKE };
static void sound(int s) {
    switch (s) {
        case S_MOVE: note(0, 660, 0, 24, WAVE_TRI, 50); break;
        case S_PICK: note(0, 520, 900, 60, WAVE_TRI, 110); break;
        case S_ROAD: note(0, 1800, -9000, 40, WAVE_NOISE, 90); note(0, 180, -400, 50, WAVE_TRI, 120); break;
        case S_DOZE: note(0, 900, -3000, 110, WAVE_NOISE, 110); note(0, 90, 0, 90, WAVE_SAW, 50); break;
        case S_BUILD: note(0, 150, -300, 70, WAVE_TRI, 170); note(0, 2400, -9000, 50, WAVE_NOISE, 90); note(4, 392, 0, 80, WAVE_TRI, 100); note(7, 523, 0, 120, WAVE_TRI, 110); break;
        case S_BIG: note(0, 110, -100, 160, WAVE_TRI, 190); note(0, 1500, -5000, 120, WAVE_NOISE, 100); note(5, 262, 0, 100, WAVE_TRI, 110); note(8, 392, 0, 100, WAVE_TRI, 110); note(11, 523, 0, 260, WAVE_TRI, 120); break;
        case S_NO: note(0, 170, 0, 80, WAVE_SQ25, 60); note(4, 130, 0, 130, WAVE_SQ25, 60); break;
        case S_OPEN: note(0, 440, 1200, 60, WAVE_TRI, 80); break;
        case S_CLOSE: note(0, 520, -1200, 60, WAVE_TRI, 80); break;
        case S_BOOM: note(0, 1400, -3000, 380, WAVE_NOISE, 150); note(0, 120, -200, 260, WAVE_TRI, 160); break;
        case S_BIGBOOM: note(0, 700, -900, 800, WAVE_NOISE, 180); note(0, 70, -40, 700, WAVE_TRI, 200); break;
        case S_SIREN: for (int i = 0; i < 3; i++) { note(i * 16, 620, 900, 260, WAVE_SQ25, 40); note(i * 16 + 8, 860, -900, 260, WAVE_SQ25, 40); } break;
        case S_MONSTER: note(0, 90, 120, 420, WAVE_SAW, 120); note(9, 130, -160, 520, WAVE_SAW, 120); break;
        case S_HORN: note(0, 330, 0, 90, WAVE_SQ50, 25); note(5, 330, 0, 140, WAVE_SQ50, 25); break;
        case S_FOG: note(0, 98, 0, 700, WAVE_SAW, 40); note(0, 123, 0, 700, WAVE_TRI, 60); break;
        case S_GOOD: note(0, 523, 0, 120, WAVE_TRI, 120); note(4, 659, 0, 120, WAVE_TRI, 120); note(8, 784, 0, 120, WAVE_TRI, 120); note(12, 1047, 0, 380, WAVE_TRI, 130); break;
        case S_BAD: note(0, 392, 0, 160, WAVE_TRI, 120); note(6, 311, 0, 160, WAVE_TRI, 120); note(12, 262, 0, 420, WAVE_TRI, 130); break;
        case S_QUAKE: for (int i = 0; i < 5; i++) note(i * 7, 300 + i * 40, -200, 300, WAVE_NOISE, 170); break;
    }
}
