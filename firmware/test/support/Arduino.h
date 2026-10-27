#pragma once

// Just enough of the Arduino API for the host unit tests.

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#if defined(__GLIBC__) && !__GLIBC_PREREQ(2, 38)
inline size_t strlcpy(char *dst, const char *src, size_t size) {
  size_t length = strlen(src);
  if (size) {
    size_t copy = length < size - 1 ? length : size - 1;
    memcpy(dst, src, copy);
    dst[copy] = '\0';
  }
  return length;
}
#endif

inline uint32_t testMillis = 0;
inline uint32_t millis() { return testMillis; }
inline void testSetMillis(uint32_t value) { testMillis = value; }

class String {
 public:
  String() {}
  String(const char *text) : s_(text ? text : "") {}
  String(const std::string &text) : s_(text) {}
  String(int value) : s_(std::to_string(value)) {}
  String(unsigned int value) : s_(std::to_string(value)) {}
  String(long value) : s_(std::to_string(value)) {}
  String(unsigned long value) : s_(std::to_string(value)) {}

  size_t length() const { return s_.size(); }
  const char *c_str() const { return s_.c_str(); }
  bool isEmpty() const { return s_.empty(); }
  bool startsWith(const char *prefix) const { return s_.compare(0, strlen(prefix), prefix) == 0; }
  void reserve(size_t size) { s_.reserve(size); }

  char operator[](size_t index) const { return s_[index]; }
  void setCharAt(size_t index, char c) { if (index < s_.size()) s_[index] = c; }
  void remove(size_t index) { if (index < s_.size()) s_.erase(index); }

  bool concat(const char *text, unsigned int length) { s_.append(text, length); return true; }
  String &operator+=(const String &other) { s_ += other.s_; return *this; }
  String &operator+=(const char *text) { s_ += text; return *this; }
  String &operator+=(char c) { s_ += c; return *this; }

  bool operator==(const String &other) const { return s_ == other.s_; }
  bool operator==(const char *text) const { return s_ == text; }
  bool operator!=(const String &other) const { return s_ != other.s_; }
  bool operator!=(const char *text) const { return s_ != text; }

  int indexOf(char c, size_t from = 0) const {
    size_t at = s_.find(c, from);
    return at == std::string::npos ? -1 : (int)at;
  }
  String substring(size_t from) const { return String(s_.substr(from)); }
  String substring(size_t from, size_t to) const { return String(s_.substr(from, to - from)); }

  void trim() {
    size_t begin = s_.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) { s_.clear(); return; }
    size_t end = s_.find_last_not_of(" \t\r\n");
    s_ = s_.substr(begin, end - begin + 1);
  }
  void toLowerCase() { for (char &c : s_) c = (char)tolower((unsigned char)c); }
  bool equalsIgnoreCase(const String &other) const {
    if (s_.size() != other.s_.size()) return false;
    for (size_t i = 0; i < s_.size(); i++) {
      if (tolower((unsigned char)s_[i]) != tolower((unsigned char)other.s_[i])) return false;
    }
    return true;
  }

  friend String operator+(const String &a, const String &b) { return String(a.s_ + b.s_); }
  friend String operator+(const char *a, const String &b) { return String(std::string(a) + b.s_); }
  friend String operator+(const String &a, const char *b) { return String(a.s_ + b); }

 private:
  std::string s_;
};
