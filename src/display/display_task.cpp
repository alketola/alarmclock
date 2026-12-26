#include "display_task.h"
#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "../bus/bus.h"
#include "../config.h"

void displayTask(void*) {
  static LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);
  Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);
  lcd.init();
  lcd.backlight();

  Screen shown{};
  shown.backlight = true;
  Msg msg;
  for (;;) {
    if (!bus_receive(ACT_DISPLAY, msg) || msg.type != MSG_SCREEN) continue;
    const Screen& next = msg.u.screen;
    if (next.backlight != shown.backlight) {
      if (next.backlight) lcd.backlight();
      else lcd.noBacklight();
    }
    lcd.noBlink();
    lcd.noCursor();
    // Rewrite only changed lines to avoid flicker.
    for (int row = 0; row < LCD_ROWS; row++) {
      if (strcmp(shown.line[row], next.line[row]) == 0) continue;
      lcd.setCursor(0, row);
      lcd.print(next.line[row]);
    }
    if (next.cursor) {
      lcd.setCursor(next.cursorCol, next.cursorRow);
      lcd.cursor();
      lcd.blink();
    }
    shown = next;
  }
}
