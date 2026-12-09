#pragma once
#include "../config.h"

class Storage {
public:
  static void loadDefaults(AppSettings &cfg);
  static void load(AppSettings &cfg);
  static void markDirty();
  static void service(const AppSettings &cfg);
  static void saveNow(const AppSettings &cfg);
};
