#pragma once
#include <Arduino.h>

#include "Types.h"
bool engineMove(const Position &position, unsigned long thinkTimeMs, Ply &move);
