// Character-by-character text input with the encoder.
#pragma once
#include <string.h>

class TextEntry {
public:
  static constexpr char FIRST = 0x20, LAST = 0x7E;  // printable ASCII

  void begin(int maxLength) {
    max_ = maxLength;
    len_ = 0;
    text_[0] = 0;
    candidate_ = 'a';
  }
  void turn(int steps) {
    const int range = LAST - FIRST + 1;
    candidate_ = FIRST + (((candidate_ - FIRST + steps) % range) + range) % range;
  }
  void accept() {
    if (len_ >= max_) return;
    text_[len_++] = candidate_;
    text_[len_] = 0;
  }
  void erase() {
    if (len_ > 0) text_[--len_] = 0;
  }
  // a-z -> A-Z -> 0-9 -> symbols -> a-z
  void nextClass() {
    char c = candidate_;
    if (c >= 'a' && c <= 'z') candidate_ = 'A';
    else if (c >= 'A' && c <= 'Z') candidate_ = '0';
    else if (c >= '0' && c <= '9') candidate_ = '!';
    else candidate_ = 'a';
  }
  const char* text() const { return text_; }
  int length() const { return len_; }
  int maxLength() const { return max_; }
  char candidate() const { return candidate_; }

private:
  char text_[64] = "";
  int len_ = 0, max_ = 63;
  char candidate_ = 'a';
};
