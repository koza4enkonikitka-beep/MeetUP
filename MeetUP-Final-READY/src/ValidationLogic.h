#pragma once

#include "Entities.h"

class ValidationLogic
{
public:
    enum class Direction { Enter, Exit };

    static ScanDecision evaluate(int currentStatus, Direction direction);
};

