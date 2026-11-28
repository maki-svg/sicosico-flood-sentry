#include "Keyboard.h"
#include "UITheme.h"

SentryKeyboard Kbd;

void SentryKeyboard::begin(int x, int y) { _x = x; _y = y; _mode = KB_LOWER; }
void SentryKeyboard::setPos(int x, int y) { _x = x; _y = y; }
void SentryKeyboard::setMode(KbMode m) { _mode = m; }

// Explicit 10-column layouts. Flow order must never let a span cross
// a row boundary (each row below sums to exactly COLS=10).
//
// Letter mode:
//   row0: q w e r t y u i o p
//   row1: a s d f g h j k l SHF
//   row2: z x c v b n m . , <
//   row3: 123 SPACE(7) OK X
//
// Symbol page 1 (KB_SYM):
//   row0: 1..0   row1: !@#$%^&*()   row2: -=_+[]{};:
//   row3: ABC(2) SPACE(4) < OK X >>(to page2)
//
// Symbol page 2 (KB_SYM2):
//   row0: ,./?\|~`'"   row1: <>+-*/=@#$   row2: 1234567890
//   row3: same actions, << returns to page1

static const char* L0 = "qwertyuiop";
static const char* L1 = "asdfghjkl";
static const char* L2 = "zxcvbnm";

static const char* SYM0 = "1234567890";
static const char* SYM1 = "!@#$%^&*()";
static const char* SYM2 = "-_=+[]{};:";
static const char* SYM3 = ",./?\\|~`'\"";
static const char* SYM4 = "<>+-*/=@#$";
static const char* SYM5 = "1234567890";

int SentryKeyboard::buildKeys(KeyDef* out) {
  int n = 0;
  auto put = [&](const char* lbl, uint8_t span, KbAction a, char c) {
    if (n >= MAX_KEYS) return;
    strlcpy(out[n].label, lbl, sizeof(out[n].label));
    out[n].span = span;
    out[n].act = a;
    out[n].ch = c;
    n++;
  };
  auto putCh = [&](char c) {
    char up = c;
    if (_mode == KB_UPPER && up >= 'a' && up <= 'z') up -= 32;
    char tmp[2] = {up, 0};
    put(tmp, 1, KB_ACT_CHAR, up);
  };
  auto putStr = [&](const char* row) {
    for (const char* p = row; *p; p++) putCh(*p);
  };
  auto actionRow = [&](KbAction symAct) {
    // 10 cols: ABC(2) SPACE(4) <(1) OK(1) X(1) << / >>(1)
    put("ABC", 2, KB_ACT_ABC, 0);
    put("SPACE", 4, KB_ACT_SPACE, 0);
    put("<", 1, KB_ACT_BACK, 0);
    put("OK", 1, KB_ACT_DONE, 0);
    put("X", 1, KB_ACT_CANCEL, 0);
    put(_mode == KB_SYM2 ? "<<" : ">>", 1, symAct, 0);
  };

  if (_mode == KB_SYM || _mode == KB_SYM2) {
    if (_mode == KB_SYM) { putStr(SYM0); putStr(SYM1); putStr(SYM2); }
    else { putStr(SYM3); putStr(SYM4); putStr(SYM5); }
    actionRow(KB_ACT_SHIFT);   // toggles SYM<->SYM2 in caller
    return n;
  }

  // Letter modes
  putStr(L0);                 // row0: 10
  putStr(L1);                 // row1: 9
  put("SHF", 1, KB_ACT_SHIFT, 0);    // row1 col9
  putStr(L2);                 // row2: 7 -> cols0-6
  putCh('.'); putCh(',');     // row2 cols7-8
  put("<", 1, KB_ACT_BACK, 0);       // row2 col9
  // row3: 10 cols
  put("123", 1, KB_ACT_SYMB, 0);
  put("SPACE", 7, KB_ACT_SPACE, 0);
  put("OK", 1, KB_ACT_DONE, 0);
  put("X", 1, KB_ACT_CANCEL, 0);
  return n;
}

void SentryKeyboard::draw(TFT_eSprite &c) {
  _keyCount = buildKeys(_keys);
  int col = 0, row = 0;
  uiSetFont(c, FT_BODY);
  for (int i = 0; i < _keyCount && row < ROWS; i++) {
    int w = _keys[i].span * KEY_W;
    int x = _x + col * KEY_W;
    int y = _y + row * KEY_H;
    bool shiftActive = (_keys[i].act == KB_ACT_SHIFT && _mode == KB_UPPER);
    uint16_t bg = shiftActive ? COL_ACCENT2 : ((_keys[i].act == KB_ACT_CHAR) ? COL_ELEV : COL_BTN);
    uint16_t fg = (shiftActive || _keys[i].act == KB_ACT_CHAR || _keys[i].act == KB_ACT_SPACE)
                      ? COL_TEXT : COL_ACCENT;
    c.fillRoundRect(x + 1, y + 1, w - 2, KEY_H - 2, 4, bg);
    c.drawRoundRect(x + 1, y + 1, w - 2, KEY_H - 2, 4, shiftActive ? COL_ACCENT : COL_BORDER);
    c.setTextColor(fg, bg);
    int lw = c.textWidth(_keys[i].label);
    c.drawString(_keys[i].label, x + (w - lw) / 2, y + 8);
    col += _keys[i].span;
    if (col >= COLS) { col = 0; row++; }
  }
}

bool SentryKeyboard::hit(int x, int y, KbAction &act, char &ch) {
  if (x < _x || x >= _x + COLS * KEY_W) return false;
  if (y < _y || y >= _y + ROWS * KEY_H) return false;
  _keyCount = buildKeys(_keys);
  int col = 0, row = 0;
  for (int i = 0; i < _keyCount && row < ROWS; i++) {
    int w = _keys[i].span * KEY_W;
    int kx = _x + col * KEY_W;
    int ky = _y + row * KEY_H;
    if (x >= kx && x < kx + w && y >= ky && y < ky + KEY_H) {
      act = _keys[i].act;
      ch = _keys[i].ch;
      return true;
    }
    col += _keys[i].span;
    if (col >= COLS) { col = 0; row++; }
  }
  return false;
}
