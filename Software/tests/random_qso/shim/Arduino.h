// Host stand-in for <Arduino.h>: just what qso_content and MorseQsoGen use.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdio>

long random(long howBig);                   // 0 .. howBig-1, as Arduino
long random(long howSmall, long howBig);    // howSmall .. howBig-1
