// ================================================================
//  Keyboard.h — On-screen QWERTY / symbol / numeric keyboard
//  Draws onto the shared TFT_eSprite canvas; caller owns input field
//  and Connect/Cancel buttons.
// ================================================================
#ifndef SENTRY_KEYBOARD_H
#define SENTRY_KEYBOARD_H

#include <Arduino.h>
#include <TFT_eSPI.h>

enum KbMode : uint8_t { KB_LOWER = 0, KB_UPPER = 1, KB_SYM = 2, KB_SYM2 = 3 };
enum KbAction : uint8_t {
  KB_ACT_CHAR = 0,   // ch valid
  KB_ACT_BACK,       // backspace
  KB_ACT_SHIFT,      // toggle case
  KB_ACT_SYMB,       // switch to symbol layout
  KB_ACT_ABC,        // switch back to letters
  KB_ACT_SPACE,
  KB_ACT_DONE,
  KB_ACT_CANCEL
};

class SentryKeyboard {
public:
  static const int COLS = 10;
  static const int KEY_W = 48;   // 10 * 48 = 480
  static const int KEY_H = 30;
  static const int ROWS = 4;
  static const int KB_H  = ROWS * KEY_H;  // 120
  static const int MAX_KEYS = 40;         // letter mode=34, symbol mode=36

  void begin(int x, int y);      // initializes position and resets to KB_LOWER
  void setPos(int x, int y);     // updates position without resetting current mode
  void setMode(KbMode m);
  KbMode mode() { return _mode; }

  void draw(TFT_eSprite &c);

  // Returns true if (x,y) hit a key. Fills action/ch.
  bool hit(int x, int y, KbAction &act, char &ch);

private:
  int _x = 0, _y = 0;
  KbMode _mode = KB_LOWER;

  struct KeyDef {
    char     label[8]; // owned string buffer (avoids dangling pointers)
    uint8_t  span;     // columns occupied
    KbAction act;
    char     ch;
  };

  // Builds the key list for current mode into _keys
  int buildKeys(KeyDef* out);
  KeyDef _keys[MAX_KEYS];
  int _keyCount = 0;
};

extern SentryKeyboard Kbd;

#endif
