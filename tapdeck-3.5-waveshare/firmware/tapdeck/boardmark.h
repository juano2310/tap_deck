// Finds a short text in a stream that arrives in pieces: used to tell which board a firmware file is for.
#pragma once
#include <stddef.h>
#include <stdint.h>

class MarkFinder {
 public:
  explicit MarkFinder(const char* mark) : mark_(mark) {}
  void reset() { at_ = 0; found_ = false; }
  void feed(const uint8_t* d, size_t n) {
    for (size_t i = 0; i < n && !found_; i++) {
      // the text's first letter appears only once in it, so a miss can only restart at the beginning
      if ((char)d[i] == mark_[at_]) at_++;
      else at_ = ((char)d[i] == mark_[0]) ? 1 : 0;
      if (!mark_[at_]) found_ = true;
    }
  }
  bool found() const { return found_; }

 private:
  const char* mark_;
  size_t at_ = 0;
  bool found_ = false;
};
