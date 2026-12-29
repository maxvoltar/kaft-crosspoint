#pragma once
#include <string>

struct MD5Builder {
  void begin() {}
  void add(const char*) {}
  void calculate() {}
  std::string toString() { return ""; }
};
